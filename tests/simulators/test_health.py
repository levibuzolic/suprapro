"""Synthetic, local-only tests for the offline health reader."""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[2] / "tools/health.py"
SPEC = importlib.util.spec_from_file_location("supra_health", SCRIPT)
health = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(health)


def sensor(name, **values):
    # Independent version 1 field order so the tests detect schema drift.
    fields = ("attempts valid timeouts no_match rejected last_nrc invalid late other "
              "mean_ms max_ms first_valid_ms last_valid_ms max_gap_ms").split()
    return "sensor\t" + name + "\t" + "\t".join(str(values.get(k, 0)) for k in fields)


BASE = sensor("rpm", attempts=5, valid=3, timeouts=1, late=1, mean_ms=100,
              max_ms=500, first_valid_ms=100, last_valid_ms=1100, max_gap_ms=600)


def fixture(*rows):
    return ("\n".join(("suprapro-health\t1", "metric\telapsed_ms\t2000",
                       "metric\tended\t1", *rows, "end")) + "\n").encode()


def parked(**overrides):
    values = dict(version=1, run=2, result=1, build=26, start_ms=2500, duration_ms=60120,
                  tilts=0, turns=2, pushes=3, resumes=0)
    values["first.rpm"] = 127
    for phase, seconds in zip("daily sport track cooling fuel tyres".split(), (12, 6, 6, 15, 15, 6)):
        fields = dict(ms=1000 * seconds + 20, frames=120, engine_frames=115, complete_frames=100,
                      tyre_frames=105, fresh_tyre_frames=80, max_frame_ms=75, gateway=29,
                      most=1, busy=0, valid=27, attempts=30)
        values.update({phase + "." + key: value for key, value in fields.items()})
    values.update(overrides)
    return [f"metric\tcheck.{key}\t{value}" for key, value in values.items() if value is not None]


def launch(*rows):
    return fixture(*rows).replace(b"elapsed_ms\t2000", b"elapsed_ms\t66000")


class HealthTest(unittest.TestCase):
    def test_parked_check_scopes(self):
        raw = launch(BASE, sensor("oil"), *parked(test_turns=1, test_tilts=0)).replace(b"ended\t1", b"ended\t0")
        report = health.analyse(raw)
        check = report["check"]
        self.assertEqual(check["status"], "complete")
        self.assertEqual(check["test_turns"], 1)
        self.assertEqual(check["launch"]["turns"], 2)
        self.assertEqual(check["duration_ms"], 60120)
        self.assertEqual(check["launch"]["first_receipt_ms"], {"rpm": 127, "oil": None})
        self.assertEqual(check["phases"]["fuel"]["attempts"], 30)
        self.assertEqual(check["phases"]["daily"]["planned_ms"], 12000)
        self.assertEqual(report["sensors"]["rpm"]["attempts"], 5)
        text = "\n".join(health.render(report))
        for phrase in ("Snapshot", "6 of 6", "Check 2 complete", "held values", "rpm 127",
                       "oil –", "Launch-wide", "Test tilts", "recovery remains unverified"):
            self.assertIn(phrase, text)
        self.assertNotIn("check", health.analyse(fixture(BASE)))
        with tempfile.TemporaryDirectory() as directory:
            file = Path(directory) / "report.tsv"
            file.write_bytes(raw)
            result = subprocess.run([sys.executable, "-B", str(SCRIPT), str(file), "--json"],
                                    capture_output=True, check=True)
            self.assertEqual(json.loads(result.stdout)["check"], check)

    def test_parked_check_gaps(self):
        missing = {"tyres." + k: 0 for k in ("fresh_tyre_frames", "tyre_frames")}
        missing.update({"fuel." + k: 0 for k in ("gateway", "most", "attempts", "valid")})
        missing.update({"sport.valid": 0, "sport.busy": 2, "sport.max_frame_ms": 250,
                        "sport.engine_frames": 0, "sport.complete_frames": 0, "tyres.complete_frames": 0})
        report = health.analyse(launch(BASE, *parked(**missing)))
        hints = " ".join(report["check"]["next_steps"])
        for phrase in ("No fresh engine", "No valid diagnostic replies", "Sport", "contention",
                       "50 ms", "individual corners", "No diagnostic exchanges"):
            self.assertIn(phrase, hints)
        self.assertIn("4 phases", report["check"]["summary"])
        for result, word in ((0, "running"), (2, "cancelled"), (3, "interrupted"), (4, "uncertain speed")):
            counters = {line.split("\t")[1][6:]: 0 for line in parked()
                        if line.startswith("metric\tcheck.tyres.")}
            check = health.analyse(launch(BASE, *parked(result=result, build=0, **counters)))["check"]
            self.assertIn(word, check["summary"])
            self.assertIn("5 of 6", check["summary"])
            self.assertNotIn("individual corners", " ".join(check["next_steps"]))

    def test_parked_missing_frames(self):
        report = health.analyse(launch(BASE, *parked(**{"fuel.missing.rail_target": 9})))
        self.assertEqual(report["check"]["phases"]["fuel"]["missing_frames"], {"rail_target": 9})
        self.assertIn("rail_target 9", "\n".join(health.render(report)))
        with self.assertRaises(health.InvalidReport):
            health.analyse(launch(BASE, *parked(**{"fuel.missing.rail_target": 21})))

    def test_parked_speed_reason(self):
        for code, text in [(2, "movement"), (3, "no valid"), (5, "expired"), (6, "distinct")]:
            check = health.analyse(launch(BASE, *parked(result=4, speed_evidence=code)))["check"]
            self.assertIn(text, check["speed_evidence"])
        with self.assertRaises(health.InvalidReport):
            health.analyse(launch(BASE, *parked(speed_evidence=7)))

    def test_parked_check_validation(self):
        for change in (dict(test_tilts=1), dict(run=0), dict(version=2), dict(result=5), dict(duration_ms=66000),
                       {"first.rpm": 99}, {"first.rpm": 66001}, {"daily.ms": None},
                       {"track.valid": 31}, {"fuel.engine_frames": 121},
                       {"track.complete_frames": 121}, {"tyres.fresh_tyre_frames": 106}):
            with self.subTest(change=change), self.assertRaises(health.InvalidReport):
                health.analyse(launch(BASE, *parked(**change)))

    def test_engine_transport(self):
        metrics = {"ended": 1, "diag.fallback_enabled": 1, "diag.available": 1}
        self.assertIn("did not activate", " ".join(health.hints(metrics, {})))
        metrics.update({"diag.switched": 1, "diag.requests": 5, "diag.gateway": 2})
        self.assertIn("no valid engine", " ".join(health.hints(metrics, {})))
        metrics["diag.valid_most"] = 1
        self.assertIn("still unconfirmed", " ".join(health.hints(metrics, {})))
        metrics["diag.valid_gateway"] = 1
        self.assertIn("Ethernet gateway", " ".join(health.hints(metrics, {})))

    def test_cds_tyre_units(self):
        m = {"ended": 1, "tyres.pressure": 1, "tyres.cds_units": 0, "tyres.units": 0,
             "most.vehicle_gateway": 1, "diag.gaps_under_50ms": 10}
        def hints():
            return " ".join(health.hints(m, {}))
        self.assertIn("Fast gateway polling", hints())
        self.assertIn("No unit reports", hints())
        m["tyres.cds_units"] = 1
        self.assertIn("unusable", hints())
        m["tyres.cds_active"] = 1
        self.assertIn("Using iDrive", hints())
        self.assertIn("status unavailable", hints())
        m["tyres.status_available"] = 1
        self.assertIn("Wheel status held", hints())
        self.assertNotIn("status unavailable", hints())
        m["tyres.status_fresh"] = 1
        self.assertNotIn("without Units", hints())
        self.assertNotIn("status unavailable", hints())

    def test_vehicle_discovery(self):
        for key, message in (("missing", "Vehicle absent"), ("other_instance", "Another Vehicle"),
                             ("unusable", "no usable address")):
            metrics = {"ended": 1, "most.vehicle_" + key: 1, "tyres.requested": 0}
            self.assertIn(message, " ".join(health.hints(metrics, {})))
        metrics = {"ended": 1, "most.vehicle_gateway": 1, "most.tyre_no_destination": 2}
        self.assertIn("Manager 0.43", " ".join(health.hints(metrics, {})))
        metrics = {"ended": 1, "most.vehicle_gateway": 1, "tyres.pressure": 2, "tyres.status": 0}
        self.assertIn("without Units", " ".join(health.hints(metrics, {})))


    def test_reliability_and_active_interval(self):
        report = health.analyse(fixture(BASE, sensor("oil", attempts=1, valid=1),
                                        sensor("coolant"), "metric\tfuture.field\t42"))
        self.assertEqual(report["metrics"]["future.field"], 42)
        self.assertEqual(report["summary"]["observed"], 2)
        self.assertEqual(report["summary"]["untested"], 1)
        self.assertEqual(report["summary"]["samples_per_second"], 2)
        self.assertEqual(report["summary"]["misses"]["late"], 1)
        rpm = report["sensors"]["rpm"]
        self.assertEqual((rpm["valid_pct"], rpm["hz"], rpm["max_gap_ms"]), (60, 2, 600))
        self.assertEqual(rpm["outcome"], "Intermittent")
        self.assertIsNone(report["sensors"]["oil"]["hz"])
        self.assertIsNone(report["sensors"]["coolant"]["valid_pct"])

    def test_refresh_combines_only_intervals_from_same_visit(self):
        durations = ("metric\tpage.overview_ms\t1400", "metric\tpage.fuel_ms\t600")
        self.assertFalse(health.analyse(fixture(BASE, *durations))["pages"])
        def row(page, valid, intervals, span, gap):
            return (f"metric\trefresh.{page}.rpm.valid\t{valid}",
                    f"metric\trefresh.{page}.rpm.intervals\t{intervals}",
                    f"metric\trefresh.{page}.rpm.span_ms\t{span}",
                    f"metric\trefresh.{page}.rpm.max_gap_ms\t{gap}")
        def report(*metrics):
            return health.analyse(fixture(BASE, *durations, "metric\trefresh.version\t1", *metrics))
        # Three samples across two visits, only one same-visit interval.
        result = report(*row("overview", 3, 1, 400, 400))
        overview = result["pages"]["overview"]
        self.assertEqual(overview["duration_ms"], 1400)
        self.assertEqual(overview["sensors"]["rpm"]["hz"], 2.5)
        self.assertEqual(result["sensors"]["rpm"]["hz"], 2)
        self.assertIsNone(result["pages"]["fuel"]["sensors"]["rpm"]["hz"])
        text = "\n".join(health.render(result))
        self.assertIn("Engine refresh by screen", text)
        self.assertIn("2.50 / 400", text)
        self.assertIn("Fuel", text)
        for bad in (row("fuel", 3, 2, 700, 450), row("fuel", 2, 2, 350, 250),
                    row("fuel", 2, 1, 200, 190), row("fuel", 1, 0, 10, 10),
                    row("fuel", 3, 2, 0, 0), row("fuel", 1, 0, 0, 0)[:-1],
                    row("other", 1, 0, 0, 0), ("metric\trefresh.overview.rpm.foo\t1",),
                    (*row("overview", 2, 1, 150, 150), *row("fuel", 2, 1, 180, 180))):
            with self.subTest(metrics=bad), self.assertRaises(health.InvalidReport):
                report(*bad)

    def test_full_refresh_report_fits_reader(self):
        lines = ["metric\trefresh.version\t1"]
        for i in range(200):
            lines.append(f"metric\textra.{i}\t0")
        pages = ("overview sprint grip apex orbit shift trace vector cooling fuel drive feeds "
                 "signals session health tyres manual travel daily sport track").split()
        for name in health.REFRESH:
            lines.append(sensor(name, attempts=42, valid=42, last_valid_ms=1800, max_gap_ms=70))
        for page in pages:
            lines.append(f"metric\tpage.{page}_ms\t90")
            for name in health.REFRESH:
                for key, value in zip(health.COUNTERS, (2, 1, 30, 30)):
                    lines.append(f"metric\trefresh.{page}.{name}.{key}\t{value}")
        raw = launch(*lines, *parked())
        self.assertLess(len(raw), health.MAX_BYTES)
        report = health.analyse(raw)
        self.assertEqual(list(report["pages"]), pages)
        self.assertIn("Sources", "\n".join(health.render(report)))
        with self.assertRaises(health.InvalidReport):
            health.analyse(fixture(BASE, *(f"metric\tf.{i}\t1" for i in range(health.MAX_METRICS))))

    def test_source_decisions_are_separate_from_sample_counts(self):
        raw = fixture(BASE, "metric\tfeed.rpm\t21", "metric\tfeed.rpm.engine_frames\t31",
                      "metric\tfeed.rpm.cds_frames\t52", "metric\tfeed.rpm.missing_frames\t4",
                      "metric\tfeed.rpm.max_age_ms\t120")
        text = "\n".join(health.render(health.analyse(raw)))
        self.assertIn("Source selection by frame", text)
        self.assertRegex(text, r"RPM +31 +52 +4 +120")
        self.assertIn("rpm 21", text)
        self.assertNotIn("engine_frames", text)

    def test_rejection_is_distinct_from_timeout(self):
        data = fixture(sensor("radiator", attempts=1, rejected=1, last_nrc=49),
                       sensor("afr", attempts=1, invalid=1),
                       sensor("rail_target", attempts=1, rejected=1, last_nrc=17),
                       sensor("turbo_pump_target", attempts=1, rejected=1, last_nrc=34),
                       sensor("manifold", attempts=1, timeouts=1), sensor("fuel_temp"))
        text = "\n".join(health.render(health.analyse(data)))
        for marker in ("NRC 0x31", "Service unsupported in this session", "Conditions not met",
                       "Timeout, support unknown", "Not tested", "Unverified", "Check AFR"):
            self.assertIn(marker, text)

    def test_session_availability(self):
        data = fixture(BASE, sensor("afr", attempts=2, invalid=2),
                       sensor("turbo_pump_target"), sensor("turbo_pump_current", attempts=1, invalid=1),
                       sensor("manifold", attempts=2, rejected=2, last_nrc=17),
                       sensor("rail_target", attempts=2, rejected=2, last_nrc=17),
                       sensor("rail_actual", attempts=1, rejected=1, last_nrc=49),
                       sensor("pre_throttle", attempts=1, valid=1),
                       sensor("fuel_temp", attempts=2, rejected=2, last_nrc=17),
                       "metric\tunsupported_service.manifold\t2", "metric\tunsupported_service.rail_target\t1",
                       "metric\tafr.zero\t2", "metric\tpump.current_unavailable\t1",
                       "metric\tbackground.valid\t4")
        report = health.analyse(data)
        for key, n in (("observed", 2), ("untested", 1), ("temporarily_unavailable", 5), ("unsupported", 1)):
            self.assertEqual(report["summary"][key], n)
        self.assertEqual(report["sensors"]["manifold"]["availability"], "unsupported")
        text = "\n".join(health.render(report))
        self.assertNotIn("Open Fuel", text)
        for marker in ("Temporarily unavailable", "0xFF", "zero or all ones", "BACKGROUND", "PUMP"):
            self.assertIn(marker, text)

    def test_advice_and_incomplete_session(self):
        data = fixture(BASE, "metric\tpage.cooling_ms\t1200", "metric\tlease.busy\t1",
                       "metric\tmost.engine_ack_timeout\t2", "metric\tgroup.fallback\t1",
                       "metric\ttyres.sent\t8", "metric\tfeed.clutch\t11",
                       *(f"metric\ttyres.{k}\t0" for k in health.WHEELS))
        text = "\n".join(health.render(health.analyse(data.replace(b"ended\t1", b"ended\t0"))))
        for marker in ("Coverage incomplete on Cooling", "Open Fuel", "contention", "acknowledgement",
                       "fell back", "zero reports", "clutch 11", "before normal exit"):
            self.assertIn(marker, text)

    def test_worker_and_feed_availability(self):
        data = fixture(sensor("rpm"), "metric\tworker_started\t0", "metric\tcar_data_open\t0",
                       "metric\tpage.cooling_ms\t0", "metric\ttyres.requested\t0")
        text = "\n".join(health.analyse(data)["hints"])
        self.assertIn("worker did not start", text)
        self.assertIn("car data did not open", text)
        self.assertNotIn("Open Cooling", text)
        self.assertNotIn("No tyre requests", text)

    def test_outages_and_switch_levels(self):
        data = fixture(BASE, "metric\tsignals.lost\t2", "metric\tsignals.recovered\t1",
                       "metric\tfeed.clutch\t150", "metric\tclutch.distinct\t2",
                       "metric\tfeed.gear\t200", "metric\tgear.changes\t0")
        text = "\n".join(health.render(health.analyse(data)))
        self.assertIn("No recovery recorded", text)
        self.assertIn("Treat as a switch", text)
        self.assertIn("without code changes", text)
        changed = data.replace(b"recovered\t1", b"recovered\t2").replace(b"changes\t0", b"changes\t1")
        hints = "\n".join(health.analyse(changed)["hints"])
        self.assertIn("after each outage", hints)
        self.assertIn("mapping remains unverified", hints)

    def test_reject_bad_records(self):
        base = fixture(BASE)
        for data in (fixture(), base[:-4], base + b"extra\n", base.replace(b"\t1\n", b"\t2\n"),
                     base.replace(b"elapsed_ms", b"other"), base.replace(b"ended", b"other"),
                     fixture(BASE, BASE), fixture(BASE, "metric\tended\t1"),
                     fixture(BASE, "metric\tunsafe key\t1"), fixture(BASE, "metric\tx\t-1"),
                     fixture(BASE, "metric\tx\t18446744073709551616"), fixture(BASE, "bad\tkey"),
                     fixture(BASE, "metric\ttyres.wheels_seen\t9"), fixture(BASE + "\t0"),
                     fixture(sensor("rpm", valid=1)), fixture(sensor("wrong.name")),
                     fixture(sensor("rpm", attempts=1, valid=1, first_valid_ms=1, last_valid_ms=2)),
                     fixture(sensor("rpm", attempts=1, valid=1, first_valid_ms=3000, last_valid_ms=3000)),
                     fixture(sensor("rpm", attempts=1, rejected=1, last_nrc=256)),
                     fixture(*(sensor(f"s{i}") for i in range(129))),
                     b"\xff" + base, base + b"x" * health.MAX_BYTES):
            with self.subTest(size=len(data)):
                with self.assertRaises(health.InvalidReport):
                    health.analyse(data)

    def test_cli_json_and_rejection_privacy(self):
        with tempfile.TemporaryDirectory() as directory:
            file = Path(directory) / "private-name.tsv"
            args = [sys.executable, "-B", str(SCRIPT), str(file), "--json"]
            file.write_bytes(fixture(BASE))
            run = subprocess.run(args, capture_output=True, check=True)
            self.assertEqual(json.loads(run.stdout)["sensors"]["rpm"]["valid"], 3)
            for raw in (fixture(BASE, "metric\tsecret!\t1"), b"secret" * 12000, None):
                if raw is None:
                    file.unlink()
                else:
                    file.write_bytes(raw)
                run = subprocess.run(args, capture_output=True)
                self.assertEqual(run.returncode, 2)
                self.assertFalse(run.stdout)
                self.assertNotIn(b"secret", run.stderr)
                self.assertNotIn(b"private-name", run.stderr)


if __name__ == "__main__":
    unittest.main()
