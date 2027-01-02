"""Check real worker output from synthetic launches, including file rotation."""
from pathlib import Path
import stat
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from health import availability, analyse


def load(name):
    path = Path(sys.argv[1]) / f"suprapro-{name}.tsv"
    assert stat.S_IMODE(path.stat().st_mode) == 0o600
    report = analyse(path.read_bytes())
    m, sensors = report["metrics"], report["sensors"]
    if name == "idle":
        boost = report["pages"]["overview"]["sensors"]["boost"]
        assert boost["valid"] == sensors["boost"]["valid"]
        assert boost["hz"] and boost["max_gap_ms"]
    assert m["ended"] and m["worker_started"]
    assert len(sensors) == 21
    if name not in ("idle", "independent"):
        assert m["most.engine_requests"] and not m["background.attempts"]
    assert all(m["changes." + key] <= max(0, row["valid"] - 1)
               for key, row in sensors.items())
    return m, sensors


idle, overview = load("idle")
assert idle["diag.manager_only"] and not idle["most.engine_requests"]
assert not idle["page.cooling_ms"] and not idle["page.fuel_ms"]
assert idle["background.attempts"] == idle["background.valid"] == 1
assert idle["afr.zero"] == idle["afr.out_of_range"] == overview["afr"]["invalid"] > 0
assert availability("afr", overview["afr"], idle) == "temporarily_unavailable"
assert availability("radiator", overview["radiator"], idle) == "observed"
assert availability("manifold", overview["manifold"], idle) == "untested"
(Path(sys.argv[1]) / "suprapro-idle.tsv").unlink()

blocked, _ = load("independent")
assert blocked["diag.manager_only"] and not blocked["most.engine_requests"]
assert blocked["tyres.requested"] == blocked["tyres.failed"] == 2
assert blocked["tyres.cds_units"] == 1 and blocked["tyres.wheels_seen"] == 8
assert blocked["feed.accelerator"] == 2
assert blocked["feed.accelerator.cds_frames"] == 2
assert blocked["feed.accelerator.engine_frames"] == blocked["feed.accelerator.missing_frames"] == 0
assert blocked["feed.rpm.missing_frames"] == blocked["feed.speed.missing_frames"] == 2
assert not blocked["group.gateway_trial"]
(Path(sys.argv[1]) / "suprapro-independent.tsv").unlink()

latest, singles = load("health")
older, grouped = load("previous")
assert latest["group.single"] and not latest["group.success"]
assert not older["group.single"] and older["group.success"] == 1
assert older["group.failed"] == 1 and older["group.fallback"]
assert older["page.cooling_ms"] and older["page.fuel_ms"]
for name in ["radiator", "fan_request", "turbo_pump_actual", "turbo_pump_current",
             "turbo_pump_target", "rail_target", "rail_actual", "manifold", "fuel_temp", "pre_throttle"]:
    assert grouped[name]["attempts"] and not singles[name]["attempts"], name
print("Validated private reports against the offline analyser")
