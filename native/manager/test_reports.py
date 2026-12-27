"""Check real worker output from synthetic launches, including file rotation."""
from pathlib import Path
import stat
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from health import availability, parse


def load(name):
    path = Path(sys.argv[1]) / f"suprapro-{name}.tsv"
    assert stat.S_IMODE(path.stat().st_mode) == 0o600
    m, sensors = parse(path.read_bytes())
    assert m["ended"] and m["worker_started"]
    assert len(sensors) == 21
    if name != "idle":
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
