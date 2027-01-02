#!/usr/bin/env python3
"""Read one local SupraPro sensor health snapshot. No network or vehicle access."""
import argparse
import json
import os
import re
import stat
import sys

MAX_BYTES = 65536
# Up to 21 pages x (1 duration + 4 measurements x 4 counters), plus
# launch, transport and sensor counters. The total byte cap stays 64 KiB.
MAX_METRICS = 640
REFRESH = ("boost", "rpm", "accelerator", "oil_pressure")
COUNTERS = ("valid", "intervals", "span_ms", "max_gap_ms")
MAX_UINT = (1 << 64) - 1
FIELDS = ("attempts valid timeouts no_match rejected last_nrc invalid late other "
          "mean_ms max_ms first_valid_ms last_valid_ms max_gap_ms").split()
MISSES = ("timeouts", "no_match", "rejected", "invalid", "late", "other")
PAGES = {
    "cooling": "radiator fan_request turbo_pump_actual turbo_pump_target turbo_pump_current".split(),
    "fuel": "manifold rail_actual rail_target pre_throttle fuel_temp".split(),
}
WHEELS = ("units", "status", "pressure", "temperature")


class InvalidReport(ValueError):
    """Static messages only. A rejected file may contain private data."""


def number(token):
    if not re.fullmatch(r"[0-9]{1,20}", token) or int(token) > MAX_UINT:
        raise InvalidReport("expected an unsigned decimal integer")
    return int(token)


def parse(raw):
    if len(raw) > MAX_BYTES:
        raise InvalidReport("report exceeds 64 KiB")
    if not raw.isascii() or not raw.startswith(b"suprapro-health\t1\n") or not raw.endswith(b"\nend\n"):
        raise InvalidReport("expected a complete SupraPro health v1 report")
    metrics, sensors = {}, {}
    for line in raw.decode("ascii").split("\n")[1:-2]:
        parts = line.split("\t")
        if len(parts) == 3 and parts[0] == "metric":
            key = parts[1]
            if (len(metrics) >= MAX_METRICS or key in metrics or
                    not re.fullmatch(r"[a-z][a-z0-9_.]{0,62}", key)):
                raise InvalidReport("bad metric key, duplicate or too many metrics")
            metrics[key] = number(parts[2])
        elif len(parts) == 2 + len(FIELDS) and parts[0] == "sensor":
            name = parts[1]
            if (len(sensors) >= 128 or name in sensors or
                    not re.fullmatch(r"[a-z][a-z0-9_]{0,47}", name)):
                raise InvalidReport("bad sensor name, duplicate or too many sensors")
            row = dict(zip(FIELDS, map(number, parts[2:])))
            if (row["attempts"] != row["valid"] + sum(row[k] for k in MISSES) or
                    row["last_nrc"] > 255 or row["mean_ms"] > row["max_ms"] or
                    row["first_valid_ms"] > row["last_valid_ms"]):
                raise InvalidReport("inconsistent sensor counters")
            sensors[name] = row
        else:
            raise InvalidReport("bad record or column count")
    if "elapsed_ms" not in metrics or metrics.get("ended") not in (0, 1) or not sensors:
        raise InvalidReport("missing elapsed time, valid end flag or sensor data")
    for key in ("worker_started", "car_data_open", "group.fallback", "group.single"):
        if key in metrics and metrics[key] not in (0, 1):
            raise InvalidReport("invalid status flag")
    if metrics.get("tyres.wheels_seen", 0) > 8:
        raise InvalidReport("invalid tyre measurement count")
    for row in sensors.values():
        span = row["last_valid_ms"] - row["first_valid_ms"]
        if (row["last_valid_ms"] > metrics["elapsed_ms"] or row["max_gap_ms"] > span or
                (row["valid"] < 2 and span) or (not row["valid"] and row["last_valid_ms"])):
            raise InvalidReport("inconsistent sensor times")
    return metrics, sensors


def availability(name, row, metrics):
    if row["valid"]:
        return "observed"
    if not row["attempts"]:
        return "untested"
    # Legacy reports only retain the last rejection. One attempt is unambiguous.
    refused = metrics.get("unsupported_service." + name, int(row["attempts"] == 1))
    if (row["attempts"] == row["rejected"] == refused and row["last_nrc"] == 0x11):
        return "unsupported"
    return "temporarily_unavailable"


def outcome(row):
    if not row["attempts"]:
        return "Not tested"
    if row["valid"]:
        return "Observed" if row["valid"] == row["attempts"] else "Intermittent"
    if row["rejected"]:
        code = row["last_nrc"]
        if row["availability"] == "unsupported":
            return "Service unsupported in this session"
        if code == 0x31:
            return "Request out of range in this session"
        if code == 0x22:
            return "Conditions not met"
        return "Explicit rejection"
    if row["timeouts"] == row["attempts"]:
        return "Timeout, support unknown"
    return "Unverified"


def feed_hints(m):
    if m.get("car_data_open") == 0:
        yield "Manager car data did not open. Check feed permissions before interpreting missing events."
        return
    if m.get("feed.accelerator") == 0 and m.get("feed.rpm"):
        yield "No accelerator events. Check Feeds separately from engine pedal samples."
    levels = m.get("clutch.distinct")
    if levels == 1:
        yield "Only one clutch state observed. A changing input remains unverified."
    elif levels == 2:
        yield "Two clutch states observed. Treat as a switch until more positions are verified."
    elif levels and levels > 2:
        yield "Multiple clutch levels observed. Verify the scale before displaying a percentage."
    if m.get("feed.gear") and m.get("gear.changes") == 0:
        yield "Gear events arrived without code changes. The selected gear remains unverified."
    elif m.get("gear.changes"):
        yield "Gear codes changed. Their mapping remains unverified."


def hints(m, sensors):
    if not m["ended"]:
        yield "Snapshot taken before normal exit. Counts may still change."
    yield from feed_hints(m)
    if m.get("worker_started") == 0:
        yield "Engine worker did not start. Check Manager access and relaunch before testing sensors."
        return
    lost, recovered = m.get("signals.lost"), m.get("signals.recovered")
    if lost and recovered is not None:
        if recovered < lost:
            yield "Fresh engine count dropped to zero. No recovery recorded for the last outage."
        else:
            yield "At least one engine reading recovered after each outage. Check individual gaps."
    for page, names in PAGES.items():
        duration = m.get("page." + page + "_ms")
        if all(sensors.get(name, {}).get("attempts") for name in names):
            continue
        if not duration:
            yield f"Open {page.title()} for a parked check. No page time was recorded."
        else:
            yield f"Coverage incomplete on {page.title()}. Wait there with engine signals fresh."
    if m.get("diag.manager_only") or m.get("diag.fallback_enabled"):
        if m.get("diag.available") == 0:
            yield "Manager diagnostics unavailable. Check engine read access."
        elif m.get("diag.fallback_enabled") and not m.get("diag.switched"):
            yield "Fallback did not activate. Select Manager to test its route directly."
        elif m.get("diag.valid_gateway"):
            yield "Valid engine readings arrived over Manager’s Ethernet gateway."
        elif m.get("diag.valid_most"):
            yield "Manager returned valid engine data via MOST. Ethernet is still unconfirmed."
        elif m.get("diag.requests"):
            yield "Manager returned no valid engine samples. Compare gateway, MOST and no-route counts."
    if m.get("diag.gaps_under_50ms"):
        yield "Fast gateway polling active during this session. Compare per-sensor Hz and maximum gaps."
    if m.get("group.gateway_trial"):
        yield "Manager gateway trial selected. Check group successes before attributing gains to grouping."
    if m.get("group.rerouted"):
        yield "Manager returned a trial group via MOST. Group discarded and trial stopped."
    if m.get("group.slow"):
        yield "Group timing triggered a return to single requests."
    if m.get("group.recovered"):
        yield "Direct MOST grouping resumed after a cost cooldown."
    if m.get("group.fallback"):
        yield "Grouped reads fell back to singles. Compare Session gaps with singles selected."
    if m.get("lease.busy"):
        yield "Gateway contention recorded. Close other diagnostic dashboards before retrying."
    if m.get("lease.error"):
        yield "Failed to reserve the local gateway. Check the app session before testing sensors."
    if m.get("most.link_comm_lost") or m.get("most.link_refused") or m.get("most.host_dropped"):
        yield "MOST interruptions or drops recorded. Recheck readings after the link settles."
    if m.get("most.engine_not_up") or m.get("most.engine_no_destination"):
        yield "Engine route unavailable on some attempts. Check link and registry before judging sensor support."
    if m.get("most.engine_ack_timeout"):
        yield "Engine send acknowledgement missing. Check Manager transport first."
    if m.get("most.engine_reply_timeout"):
        yield "Engine reply timeout. Check Signals after the MOST connection settles."
    if m.get("most.vehicle_gateway") and m.get("most.tyre_no_destination"):
        yield "Vehicle gateway listed but a destination was refused. Manager 0.43 lacks gateway tyre Gets."
    elif m.get("most.tyre_not_allowed") or m.get("most.tyre_no_destination"):
        yield "Review tyre permissions and the Vehicle route on Tyres."
    if m.get("tyres.other_source") or m.get("most.tyre_other_source"):
        yield "Tyre traffic from another source was ignored. Check the registered Vehicle address."
    sent = m.get("tyres.sent", m.get("most.tyre_sent"))
    if m.get("tyres.requested", m.get("most.tyre_requests")) == 0:
        if m.get("most.registry_updates") == 0:
            yield "No tyre requests. No MOST registry received."
        elif m.get("most.vehicle_unusable"):
            yield "No tyre requests. Vehicle 05.00 listed with no usable address."
        elif m.get("most.vehicle_other_instance"):
            yield "No tyre requests. Another Vehicle instance was listed without 05.00."
        elif m.get("most.vehicle_missing"):
            yield "No tyre requests. Vehicle absent from a MOST registry snapshot."
        else:
            yield "No tyre requests. Check the Vehicle route on Tyres while engine data is fresh."
    elif sent and all(m.get("tyres." + key) == 0 for key in WHEELS):
        yield "Tyre sends recorded with zero reports. Check Tyres after Signals recovers."
    elif "tyres.cds_units" in m and (m.get("tyres.pressure") or m.get("tyres.temperature")):
        if m.get("tyres.cds_active"):
            yield "Using iDrive units. Compare all four pressures and temperatures with the factory display."
        elif not m.get("tyres.units"):
            if m["tyres.cds_units"]:
                yield "iDrive units arrived but were unusable. Wheel values need verified units."
            else:
                yield "No unit reports from iDrive or MOST. Check vehicle.units access."
        if m.get("tyres.status_available") and not m.get("tyres.status_fresh"):
            yield "Wheel status held within the 30-second window. Check the longest report gaps."
        elif not m.get("tyres.status_fresh"):
            yield "Wheel status unavailable at capture. New pressure or temperature alone cannot refresh it."
        elif m.get("tyres.wheels_seen", 8) < 8:
            yield "Wheel data incomplete. Check Units, Pressure and Temperature on Tyres."
    elif (m.get("most.vehicle_gateway") and (m.get("tyres.pressure") or m.get("tyres.temperature"))
          and (m.get("tyres.units") == 0 or m.get("tyres.status") == 0)):
        yield "Wheel reports received without Units or Status. Gateway Gets cannot request this metadata."
    elif m.get("tyres.wheels_seen", 8) < 8:
        yield "Wheel data incomplete. Compare Units, Status, Pressure and Temperature on Tyres."
    if m.get("pump.current_unavailable"):
        yield "Pump feedback contained 0xFF for current. Check speed separately and retry when the pump runs."
    if m.get("pump.feedback_bad_length") or m.get("pump.target_bad_length"):
        yield "Check pump reply lengths against the decoder before interpreting missing values."
    if m.get("afr.bad_length"):
        yield "AFR reply length mismatch. Verify the signal format."
    if m.get("afr.zero") or m.get("afr.all_ones"):
        yield "AFR returned zero or all ones. Compare with a warm idle session before interpreting these codes."
    if m.get("afr.out_of_range"):
        yield "AFR replies outside the accepted range arrived. Check Signals to distinguish them from timeouts."
    elif sensors.get("afr", {}).get("invalid"):
        yield "Check AFR on Signals for range or length errors. Invalid samples do not prove a timeout."


def rate(count, ms):
    return round(1000 * count / ms, 3) if ms else None


def page_refresh(metrics, sensors):
    """Pool intervals within each visit. Older reports have only page durations."""
    if "refresh.version" not in metrics:
        return {}
    if metrics["refresh.version"] != 1:
        raise InvalidReport("unknown refresh version")
    pages = {}
    totals = dict.fromkeys(REFRESH, 0)
    for key, ms in metrics.items():
        if key.startswith("page.") and key.endswith("_ms"):
            pages[key[5:-3]] = {"duration_ms": ms, "sensors": {}}
    if sum(page["duration_ms"] for page in pages.values()) > metrics["elapsed_ms"]:
        raise InvalidReport("inconsistent page duration")
    for key, value in metrics.items():
        if key.startswith("refresh.") and key != "refresh.version":
            parts = key.split(".")
            if (len(parts) != 4 or parts[1] not in pages or parts[2] not in REFRESH or
                    parts[3] not in COUNTERS):
                raise InvalidReport("invalid page refresh field")
            pages[parts[1]]["sensors"].setdefault(parts[2], {})[parts[3]] = value
    for page in pages.values():
        for name in REFRESH:
            row = page["sensors"].setdefault(name, dict.fromkeys(COUNTERS, 0))
            if len(row) != len(COUNTERS):
                raise InvalidReport("missing page refresh field")
            n, intervals, span, gap = (row[k] for k in COUNTERS)
            totals[name] += n
            if (totals[name] > sensors.get(name, {}).get("valid", 0) or
                    intervals > max(0, n - 1) or span > page["duration_ms"] or
                    gap > span or span < intervals or span > gap * intervals):
                raise InvalidReport("inconsistent page refresh counters")
            row["hz"] = rate(intervals, span)
    return {k: v for k, v in pages.items() if v["duration_ms"]}


def analyse(raw):
    metrics, sensors = parse(raw)
    for name, row in sensors.items():
        row["availability"] = availability(name, row, metrics)
        row["outcome"] = outcome(row)
        row["valid_pct"] = round(100 * row["valid"] / row["attempts"], 1) if row["attempts"] else None
        row["hz"] = rate(row["valid"] - 1, row["last_valid_ms"] - row["first_valid_ms"])
    valid = sum(row["valid"] for row in sensors.values())
    summary = {
        **{key: sum(row["availability"] == key for row in sensors.values())
           for key in ("observed", "untested", "temporarily_unavailable", "unsupported")},
        "sensor_count": len(sensors),
        "valid_samples": valid,
        "samples_per_second": rate(valid, metrics["elapsed_ms"]),
        "misses": {k: sum(row[k] for row in sensors.values()) for k in MISSES},
    }
    return {"metrics": metrics, "sensors": sensors, "summary": summary,
            "pages": page_refresh(metrics, sensors), "hints": list(hints(metrics, sensors))}


def show(value):
    return "–" if value is None else str(value)


def render(report):
    m, sensors, total = report["metrics"], report["sensors"], report["summary"]
    yield f"SupraPro    {m['elapsed_ms']/1000:.1f} s    {'Final' if m['ended'] else 'Snapshot'}"
    yield (f"{total['observed']}/{len(sensors)} sensors observed    {total['untested']} not tested"
           f"    {show(total['samples_per_second'])} valid sensor samples/s")
    yield (f"{total['temporarily_unavailable']} temporarily unavailable    "
           f"{total['unsupported']} service unsupported this session")
    yield "Sensor counts include shared replies. Calibration and current freshness remain unverified."
    yield "Hz uses first to last valid sample. Gaps include time away from a page."
    yield ""
    yield "Sensor                   Valid/tries     %     Hz   Mean/max ms  Max gap   Result"
    for name, row in sensors.items():
        ratio = f"{row['valid']}/{row['attempts']}"
        latency = f"{row['mean_ms']}/{row['max_ms']}" if row["attempts"] else "–"
        gap = row["max_gap_ms"] if row["valid"] >= 2 else None
        detail = [f"{k} {row[k]}" for k in MISSES if row[k]]
        if row["availability"] == "temporarily_unavailable":
            detail.insert(0, "Temporarily unavailable")
        changes = m.get("changes." + name)
        if changes is not None and row["valid"] >= 2:
            detail.append(f"{changes} changes" if changes else "unchanged")
        if row["rejected"]:
            detail.append(f"NRC 0x{row['last_nrc']:02X}" if row["last_nrc"] else "NRC unknown")
        yield (f"{name:23} {ratio:>11} {show(row['valid_pct']):>6} {show(row['hz']):>6} "
               f"{latency:>13} {show(gap):>8}   {row['outcome']}" + ("    " + ", ".join(detail) if detail else ""))
    yield ""
    if report["pages"]:
        yield "Engine refresh by screen    Hz / longest gap in ms    Separate visits exclude time away."
        yield f"{'Screen':12} {'Seconds':>8}" + "".join(f"{k:>17}" for k in ("Boost", "RPM", "Accelerator", "Oil pressure"))
        for page, stats in report["pages"].items():
            label = "Sources" if page == "feeds" else page.title()
            line = f"{label:12} {stats['duration_ms']/1000:>8.2f}"
            for name in REFRESH:
                row = stats["sensors"][name]
                pair = f"{row['hz']:.2f} / {row['max_gap_ms']}" if row["intervals"] else "–"
                line += f"{pair:>17}"
            yield line
        yield ""
    # Count decisions per dashboard frame separately from unique samples.
    sources = ("accelerator", "rpm", "speed")
    if any(f"feed.{name}.engine_frames" in m for name in sources):
        yield "Source selection by frame    Counts include repeated display frames."
        yield f"{'Signal':14} {'Engine':>10} {'CDS':>10} {'Missing':>10} {'Max age (ms)':>14}"
        for name in sources:
            fields = [m.get(f"feed.{name}.{key}") for key in
                      ("engine_frames", "cds_frames", "missing_frames", "max_age_ms")]
            if not any(fields[:2]):
                fields[3] = None
            yield f"{name.upper() if name == 'rpm' else name.title():14} " + " ".join(
                f"{show(value):>10}" for value in fields[:3]) + f" {show(fields[3]):>14}"
        yield ""
    ranked = sorted(total["misses"].items(), key=lambda p: -p[1])
    yield "Misses    " + (", ".join(f"{key} {n}" for key, n in ranked if n) or "none recorded")
    for prefix in ("signals", "page", "group", "lease", "most", "diag", "tyres", "feed", "clutch", "gear",
                   "afr", "pump", "background", "unsupported_service"):
        fields = [f"{k.split('.',1)[1]} {v}" for k, v in m.items()
                  if k.startswith(prefix + ".") and (prefix not in ("most", "unsupported_service") or v)
                  and (prefix != "feed" or k.count(".") == 1)]
        for i in range(0, len(fields), 4):
            yield f"{prefix.upper():<6}   " + "    ".join(fields[i:i + 4])
    for hint in report["hints"]:
        yield "- " + hint


def load(path):
    fd = os.open(path, os.O_RDONLY | getattr(os, "O_NONBLOCK", 0))
    with os.fdopen(fd, "rb") as stream:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise InvalidReport("expected a regular file")
        return analyse(stream.read(MAX_BYTES + 1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", metavar="PATH")
    parser.add_argument("--json", action="store_true", help="emit structured metrics, sensor results and hints")
    args = parser.parse_args()
    try:
        report = load(args.path)
    except InvalidReport as error:
        parser.exit(2, f"Invalid health report. {error}.\n")
    except OSError:
        parser.exit(2, "Unable to read health report. Check file access.\n")
    print(json.dumps(report, sort_keys=True, indent=2) if args.json else "\n".join(render(report)))


if __name__ == "__main__":
    main()
