"""Deterministic offline recording tests. No SSH, SFTP, USB drive or vehicle."""
import csv
import io
from pathlib import Path
import stat
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, patch
import zlib

import recordings as rec


def fixture():
    body = rec.HEADER + rec.ROW.pack(2, 15, 1, 1, 3200, 2, 1, 1, 0, 0, 255, 0, 0)
    body += rec.END.pack(b"END1", 1, 0, 15, 0, 0, 0, 0)[:-4]
    return body + struct.pack("<I", zlib.crc32(body))


class Recordings(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.key = self.root / "known_hosts"
        self.key.write_text("192.0.2.1 ssh-ed25519 " + "A" * 48, encoding="ascii")
        self.params = dict(host="192.0.2.1", user="owner", known_hosts=self.key,
                           data_dir="/test/data/suprapro-live", slot=1, transport="ssh")

    def test_cpp_to_csv(self):
        # Compile against a previously prepared local SDK. No downloads.
        base = Path(__file__).resolve().parents[2]
        binary = self.root / "test-recording"
        includes = ("build/manager/sdk/include", "build/manager", "native/telemetry",
                    "native/sport", "assets/generated")
        subprocess.run(["c++", "-std=c++11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
                        *["-I" + name for name in includes], "native/manager/test_recording.cpp",
                        "-o", binary], cwd=base, check=True, timeout=60)
        subprocess.run([binary, self.root], check=True, timeout=30)
        data = rec.read(self.root / "suprapro-1.spr")
        result = rec.scan(data)
        self.assertEqual((result.rows, result.drops, result.markers, result.duration_ms), (14, 0, 1, 175))
        path = self.root / "drive.csv"
        rec.export_csv(data, path)
        with path.open(newline="") as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual([row["packet"] for row in rows[:3]], ["1", "1", "1"])
        self.assertEqual(rows[3]["issue"], "out_of_range")
        self.assertEqual(rows[3]["value"], "")
        self.assertEqual(rows[5]["value"], "")
        self.assertAlmostEqual(float(rows[6]["value"]), 80.4672)
        self.assertEqual(rows[7]["dashboard_cds"], "1")
        self.assertEqual(rows[8]["signal"], "fl_psi")
        self.assertEqual(rows[-2]["signal"], "speed_kmh")
        self.assertEqual(rows[-2]["source"], "cds")
        self.assertEqual(rows[-2]["value"], "84.0")
        self.assertEqual(rows[-2]["observed_ms"], "120")
        self.assertEqual(rows[-2]["dashboard_cds"], "1")
        self.assertEqual(rows[-1]["signal"], "marker")
        with self.assertRaises(FileExistsError):
            rec.export_csv(data, path)

    def test_closed_only(self):
        data = fixture()
        self.assertEqual(rec.scan(data).rows, 1)
        for length in range(len(data)):
            with self.assertRaises(ValueError):
                rec.scan(data[:length])
            damaged = bytearray(data)
            damaged[length] ^= 1
            with self.assertRaises(ValueError):
                rec.scan(damaged)
        path = self.root / "open.part"
        path.write_bytes(data)
        with self.assertRaises(ValueError):
            rec.read(path)

    def test_semantics(self):
        for index, value in ((20, 17), (24, 0), (28, 3), (40, 36), (41, 9), (42, 5), (43, 1)):
            changed = bytearray(fixture()[:-4])
            changed[index] = value
            with self.assertRaises(ValueError):
                rec.scan(changed + struct.pack("<I", zlib.crc32(changed)))

    def test_gap_interrupt(self):
        changed = bytearray(fixture()[:-4])
        changed[24] = 3
        changed[56] = 2
        changed[68] = 1
        result = rec.scan(changed + struct.pack("<I", zlib.crc32(changed)))
        self.assertEqual((result.reason, result.drops), ("interrupted", 2))

    def test_local_usb(self):
        data = fixture()
        for usb in (False, True):
            path = rec.save(data, self.root, usb)
            self.assertEqual(rec.read(path), data)
            if usb:
                proof = (path.parent / "READY.TXT").read_text()
                self.assertEqual(proof, rec.scan(data).sha256 + "  DATA.spr\n")
            with self.assertRaises(FileExistsError):
                rec.save(data, self.root, usb)
        with patch("recordings.os.fsync", side_effect=OSError("Unplugged")):
            folder = self.root / "drive"
            folder.mkdir()
            with self.assertRaises(OSError):
                rec.save(data, folder, True)
            self.assertFalse(list(folder.glob("*/READY.TXT")))

    def test_refuse_before_transport(self):
        with patch("recordings.fetch_ssh") as ssh, patch("recordings.fetch_sftp") as sftp:
            for key, value in (("host", "192.0.2.2"), ("host", "-localhost"),
                               ("user", "-F"), ("slot", 0), ("slot", 9),
                               ("data_dir", "/tmp/../data/suprapro-live"),
                               ("data_dir", "/tmp;cmd/data/suprapro-live"),
                               ("data_dir", "/abc/data/another-app"), ("transport", "other")):
                with self.subTest(key=key), self.assertRaises(ValueError):
                    rec.pull(**dict(self.params, **{key: value}))
            self.key.write_text("* ssh-ed25519 " + "A" * 48, encoding="ascii")
            with self.assertRaises(ValueError):
                rec.pull(**self.params)
            ssh.assert_not_called()
            sftp.assert_not_called()

    def test_ssh_contract(self):
        with patch("recordings.subprocess.Popen") as popen:
            proc = popen.return_value.__enter__.return_value
            proc.wait.return_value = 0
            proc.stdout = io.BytesIO(fixture())
            self.assertEqual(rec.pull(**self.params), fixture())
            args = popen.call_args.args[0]
            self.assertIn("-oStrictHostKeyChecking=yes", args)
            self.assertIn("-oUserKnownHostsFile=trusted", args)
            self.assertIn("-oGlobalKnownHostsFile=none", args)
            self.assertIn("-oBatchMode=yes", args)
            self.assertTrue(args[-1].endswith("cat /test/data/suprapro-live/suprapro-1.spr"))
            self.assertFalse(popen.call_args.kwargs.get("shell"))
            proc.wait.return_value = 1
            proc.stdout = io.BytesIO(fixture())
            with self.assertRaises(ValueError):
                rec.pull(**self.params)
            proc.wait.return_value = 0
            proc.stdout = io.BytesIO(fixture()[:-1])
            with self.assertRaises(ValueError):
                rec.pull(**self.params)

    def test_sftp_contract(self):
        module = MagicMock()
        module.SSHException = RuntimeError
        with patch.dict(sys.modules, {"paramiko": module}), patch("recordings.fetch_ssh") as ssh:
            client = module.SSHClient.return_value.__enter__.return_value
            remote = client.open_sftp.return_value.__enter__.return_value
            remote.lstat.return_value = SimpleNamespace(st_mode=stat.S_IFREG, st_size=len(fixture()))
            remote.open.return_value.__enter__.return_value.read.return_value = fixture()
            params = dict(self.params, transport="sftp")
            self.assertEqual(rec.pull(**params), fixture())
            client.set_missing_host_key_policy.assert_called_once_with(module.RejectPolicy.return_value)
            self.assertFalse(client.connect.call_args.kwargs["look_for_keys"])
            remote.lstat.return_value.st_mode = stat.S_IFLNK
            with self.assertRaises(ValueError):
                rec.pull(**params)
            client.connect.side_effect = RuntimeError("Unverified identity")
            with self.assertRaises(ValueError):
                rec.pull(**params)
            ssh.assert_not_called()


if __name__ == "__main__":
    unittest.main()
