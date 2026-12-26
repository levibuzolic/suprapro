"""Offline package checks. No SSH, signing keys or Manager connection."""
import unittest
from package_policy import check_inventory, manifest_fields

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
