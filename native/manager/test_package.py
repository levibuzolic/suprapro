"""Offline package checks. No SSH, signing keys or Manager connection."""
import unittest
from package_policy import LIVE_SETTINGS, TYRE_SETTINGS, check_inventory, manifest_fields

DEMO = b"APPS\t1\nsuprapro\tdemo-2\t2\t0\n"
BOTH = DEMO.replace(b"APPS\t1", b"APPS\t2") + b"suprapro-live\tlive-1\t1\t0\n"
LIVE = b"""app=suprapro-live
version=live-1
sequence=1
platform=qnx6.5-armv7le
compat=suprapro-live-evo-1
bridge=1.8
bridge-uses=show,controller,diag
bridge-optional=
bridge-diag=12:read
"""


class PackageTest(unittest.TestCase):
    def test_permissions(self):
        manifest_fields(LIVE, "live", 1)
        for original, other in [(b"12:read", b"12:read+clear"), (b"12:read", b"29:read"),
                                (b"diag\n", b"diag,runner\n"), (b"show,", b""),
                                (b"app=suprapro-live", b"app=suprapro"),
                                (b"bridge-optional=", b"bridge-optional=files"),
                                (b"live-evo-1", b"evo-1")]:
            with self.subTest(other=other), self.assertRaises(ValueError):
                manifest_fields(LIVE.replace(original, other), "live", 1)
        with self.assertRaises(ValueError):
            manifest_fields(LIVE + b"bridge-diag=12:read\n", "live", 1)
        with self.assertRaises(ValueError):
            manifest_fields(LIVE, "demo", 1)

    def test_most_scope(self):
        most = LIVE.replace(b"live-1", b"live-2").replace(b"sequence=1", b"sequence=2")
        most = most.replace(b"controller,diag", b"controller,most").replace(
            b"bridge-diag=12:read", b"bridge-most=rx:06.F0.050,tx:06.F0.050,ctl:06.F0")
        manifest_fields(most, "live", 2)
        five = most.replace(b"live-2", b"live-5").replace(b"sequence=2", b"sequence=5")
        settings = b"".join(f"setting={line}\n".encode() for line in LIVE_SETTINGS)
        manifest_fields(five + settings, "live", 5)
        eight = five.replace(b"live-5", b"build-8").replace(b"sequence=5", b"sequence=8")
        manifest_fields(eight + settings, "live", 8)
        with self.assertRaises(ValueError):
            manifest_fields(eight.replace(b"build-8", b"live-8") + settings, "live", 8)
        nine = eight.replace(b"build-8", b"build-9").replace(b"sequence=8", b"sequence=9")
        nine = nine.replace(b"controller,most", b"controller,most,car-data")
        pedal = b"bridge-cds=driving.acceleratorPedal\n"
        manifest_fields(nine + pedal + settings, "live", 9)
        for wrong in (b"", pedal + pedal, pedal.replace(b"Pedal", b"Pedal,driving.speedActual")):
            with self.assertRaises(ValueError):
                manifest_fields(nine + wrong + settings, "live", 9)
        ten = nine.replace(b"build-9", b"build-10").replace(b"sequence=9", b"sequence=10")
        events = b"bridge-cds=driving.acceleratorPedal,engine.RPMSpeed,driving.speedActual,driving.acceleration,driving.brakeContact\n"
        manifest_fields(ten + events + settings, "live", 10)
        for wrong in (pedal, events + events, events.replace(b"brakeContact", b"clutchPedal")):
            with self.assertRaises(ValueError):
                manifest_fields(ten + wrong + settings, "live", 10)
        batch = ten.replace(b"build-10", b"build-13").replace(b"sequence=10", b"sequence=13")
        batch = batch.replace(b"ctl:06.F0", b"ctl:06.F0,rx:05.00.C1F,rx:05.00.C01,rx:05.00.C02,rx:05.00.C09,sub:05.00.C1F,sub:05.00.C01,sub:05.00.C02,sub:05.00.C09")
        batch += events + settings + b"".join(("setting=" + s + "\n").encode() for s in TYRE_SETTINGS)
        manifest_fields(batch, "live", 13)
        for wrong in (b"tx:05.00.C02", b"rx:05.00.*", b"sub:05.00.C00"):
            with self.assertRaises(ValueError):
                manifest_fields(batch.replace(b"sub:05.00.C02", wrong), "live", 13)
        manual = batch.replace(b"build-13",b"build-14").replace(b"sequence=13",b"sequence=14")
        manual = manual.replace(b"driving.brakeContact", b"driving.brakeContact,driving.clutchPedal,driving.gear")
        manifest_fields(manual, "live", 14)
        for other in (b"", b",driving.shiftIndicator", b",driving.gear,driving.gear"):
            with self.assertRaises(ValueError):
                manifest_fields(manual.replace(b",driving.gear", other), "live", 14)
        direct = manual.replace(b"build-14", b"build-15").replace(b"sequence=14", b"sequence=15")
        direct = direct.replace(b"ctl:06.F0", b"ctl:06.F0,ctl:05.00").replace(b"sub:05.", b"tx:05.")
        manifest_fields(direct, "live", 15)
        detail = direct.replace(b"build-15", b"build-16").replace(b"sequence=15", b"sequence=16")
        detail = detail.replace(b"signals,session", b"signals,session,cooling,fuel")
        detail += b"setting=requests|Engine requests|auto|auto,single\nsetting=diagnostics|Diagnostics|standard|standard,extended\n"
        manifest_fields(detail, "live", 16)
        health = detail.replace(b"build-16", b"build-17").replace(b"sequence=16", b"sequence=17")
        manifest_fields(health + b"setting=reports|Health reports|local|local,off\n", "live", 17)
        with self.assertRaises(ValueError):
            manifest_fields(health, "live", 17)
        route = health.replace(b"build-17", b"build-18").replace(b"sequence=17", b"sequence=18")
        route += b"setting=reports|Health reports|local|local,off\n"
        manifest_fields(route, "live", 18)
        engine = route.replace(b"build-18", b"build-19").replace(b"sequence=18", b"sequence=19")
        engine = engine.replace(b"most,car-data", b"most,car-data,diag")
        engine += b"bridge-diag=12:read\nsetting=transport|Engine connection|most|most,fallback,manager\n"
        manifest_fields(engine, "live", 19)
        faster = engine.replace(b"build-19", b"build-20").replace(b"sequence=19", b"sequence=20")
        faster = faster.replace(b"driving.gear", b"driving.gear,vehicle.units")
        faster = faster.replace(b"|most|most,", b"|manager|most,")
        manifest_fields(faster, "live", 20)
        adaptive = faster.replace(b"build-20", b"build-24").replace(b"sequence=20", b"sequence=24")
        with self.assertRaises(ValueError):
            manifest_fields(adaptive, "live", 24)
        current = adaptive.replace(b"|30|20,25", b"|15|15,20,25")
        manifest_fields(current, "live", 24)
        trial = current.replace(b"build-24", b"build-25").replace(b"sequence=24", b"sequence=25")
        with self.assertRaises(ValueError):
            manifest_fields(trial, "live", 25)
        trial = trial.replace(b"auto,single", b"auto,single,trial")
        manifest_fields(trial, "live", 25)
        focused = trial.replace(b"build-25", b"build-26").replace(b"sequence=25", b"sequence=26")
        with self.assertRaises(ValueError):
            manifest_fields(focused, "live", 26)
        manifest_fields(focused.replace(b"first|Opening page|overview|overview,sprint,signals,session,cooling,fuel", b"first|Opening page|daily|daily,sport,track,overview,sprint,signals"), "live", 26)
        with self.assertRaises(ValueError):
            manifest_fields(trial.replace(b"|auto|auto,", b"|trial|auto,"), "live", 25)
        with self.assertRaises(ValueError):
            manifest_fields(current.replace(b"auto,single", b"auto,single,trial"), "live", 24)
        for bad in (b"", b",vehicle.*", b",vehicle.units,vehicle.units"):
            with self.assertRaises(ValueError):
                manifest_fields(faster.replace(b",vehicle.units", bad), "live", 20)
        with self.assertRaises(ValueError):
            manifest_fields(faster.replace(b"|manager|most,", b"|most|most,"), "live", 20)
        for bad in (b"", b"12:read,29:read", b"12:read+control"):
            with self.assertRaises(ValueError):
                manifest_fields(engine.replace(b"12:read", bad), "live", 19)
        with self.assertRaises(ValueError):
            manifest_fields(engine.replace(b"|most|most,", b"|fallback|most,"), "live", 19)
        for wrong in (b"standard|standard", b"extended|standard,extended"):
            with self.assertRaises(ValueError):
                manifest_fields(detail.replace(b"standard|standard,extended", wrong), "live", 16)
        for wrong in (b"", b",sub:05.00.C02", b",tx:05.00.*", b",tx:05.00.C03", b",tx:05.00.C02,tx:05.00.C03"):
            with self.assertRaises(ValueError):
                manifest_fields(direct.replace(b",tx:05.00.C02", wrong), "live", 15)
        with self.assertRaises(ValueError):
            manifest_fields(direct.replace(b",ctl:05.00", b""), "live", 15)
        for invalid in (b"", settings + settings, settings.replace(b"kmh", b"mph")):
            with self.assertRaises(ValueError):
                manifest_fields(five + invalid, "live", 5)
        for grant in (b"tx:*.*.*", b"tx:06.F0.*", b"tx:06.F0.050,tx:01.00.111"):
            with self.assertRaises(ValueError):
                manifest_fields(most.replace(b"tx:06.F0.050", grant), "live", 2)

    def test_independent_versions(self):
        check_inventory(DEMO, "live", 1, first_install=True)
        check_inventory(BOTH, "demo", 3)
        check_inventory(BOTH, "live", 2)
        with self.assertRaises(ValueError):
            check_inventory(BOTH, "live", 2, first_install=True)
        with self.assertRaises(ValueError):
            check_inventory(DEMO, "live", 2)
        with self.assertRaises(ValueError):
            check_inventory(BOTH, "live", 1)

    def test_running_or_incomplete(self):
        for rows in (BOTH.replace(b"2\t0\n", b"2\t1\n"), BOTH[:-2],
                     BOTH.replace(b"1\t0\n", b"1\t1\n"), BOTH.replace(b"APPS\t2", b"APPS\t3")):
            with self.assertRaises(ValueError):
                check_inventory(rows, "live", 2)


if __name__ == "__main__":
    unittest.main()
