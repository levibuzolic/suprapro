"""Synthetic parked checks. Never run SSH or use an actual host or key."""
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import pull_check as pull


def sample(run=4, result=1, build=25):
    keys = ["start_ms", "duration_ms", "tilts", "turns", "pushes", "resumes"]
    keys += [f"{phase}.{field}" for phase in pull.health.CHECK_PHASES for field in pull.health.CHECK_FIELDS]
    extra = "".join(f"metric\tcheck.{key}\t0\n" for key in keys)
    return (f"suprapro-health\t1\nmetric\telapsed_ms\t2000\nmetric\tended\t0\n"
            f"metric\tcheck.version\t1\nmetric\tcheck.run\t{run}\n"
            f"metric\tcheck.result\t{result}\nmetric\tcheck.build\t{build}\n{extra}"
            "sensor\trpm\t2\t2\t0\t0\t0\t0\t0\t0\t0\t20\t25\t10\t1010\t1000\nend\n").encode()


class ParkedChecks(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.out = pull.output_folder(self.root / "checks")
        self.config = self.root / "profile.json"
        self.pin = self.root / "public-host"
        self.pin.write_text("192.0.2.1 ssh-ed25519 " + "A" * 48 + "\n")
        self.fields = dict(host="192.0.2.1", user="synthetic", known_hosts=str(self.pin),
                           data_dir="/example/data/suprapro-live", out=str(self.out))
        self.config.write_text(json.dumps(self.fields))
        self.config.chmod(0o600)

    def test_local_cli(self):
        path = self.root / pull.REPORT
        path.write_bytes(sample())
        output = io.StringIO()
        with patch.object(subprocess, "Popen") as popen, contextlib.redirect_stdout(output):
            code = pull.main(["--file", str(path), "--out", str(self.out), "--expect-run", "4"])
        popen.assert_not_called()
        self.assertEqual(code, 0)
        self.assertIn("COMPLETE", output.getvalue())
        folder, = self.out.iterdir()
        self.assertEqual((folder / pull.REPORT).read_bytes(), sample())
        doc = json.loads((folder / "report.json").read_text())
        self.assertEqual(doc["metrics"]["ended"], 0)
        self.assertEqual(doc["archive"]["result"], "complete")
        self.assertEqual(doc["summary"]["valid_samples"], 2)
        self.assertIn("rpm", (folder / "report.txt").read_text(encoding="utf-8"))
        if os.name == "posix":
            self.assertFalse(folder.stat().st_mode & 0o077)
            self.assertFalse(any(p.stat().st_mode & 0o077 for p in folder.iterdir()))

    def test_refresh_and_reuse(self):
        self.assertEqual(pull.archive(sample(result=0), self.out)[0], 1)
        self.assertEqual(pull.archive(sample(), self.out)[0], 0)
        code, path, text = pull.archive(sample(), self.out)
        self.assertEqual(code, 3)
        self.assertIn("DUPLICATE", text)
        self.assertEqual(len(list(self.out.iterdir())), 2)
        self.assertIn("REUSED", pull.archive(sample(build=26), self.out)[2])
        self.assertIn("STALE", pull.archive(sample(run=2), self.out)[2])
        self.assertIn("MISMATCH", pull.archive(sample(run=8), self.out, 9)[2])
        self.assertEqual((path / pull.REPORT).read_bytes(), sample())

    def test_outcomes(self):
        for run, status in enumerate((0, 2, 3, 4), 1):
            code, _, text = pull.archive(sample(run, status), self.out)
            self.assertEqual(code, 1)
            self.assertIn(pull.RESULTS[status].upper(), text)

    def test_invalid_reports(self):
        for raw in (sample()[:-1], sample(run=0), sample(result=5), sample().replace(b"check.", b"other."),
                    sample().replace(b"check.version\t1", b"check.version\t2"), b"x"*65537):
            with self.assertRaises(ValueError):
                pull.archive(raw, self.out)
        self.assertFalse(list(self.out.iterdir()))

    def test_staging_and_conflict(self):
        with patch.object(os, "fsync", side_effect=OSError("simulated")):
            with self.assertRaises(OSError):
                pull.archive(sample(), self.out)
        self.assertFalse(list(self.out.iterdir()))
        _, folder, _ = pull.archive(sample(), self.out)
        (folder / pull.REPORT).write_bytes(b"different")
        with self.assertRaises(ValueError):
            pull.archive(sample(), self.out)
        self.assertEqual((folder / pull.REPORT).read_bytes(), b"different")

    def test_no_transport_on_untrusted_input(self):
        with patch.object(subprocess, "Popen") as popen:
            for key, value in (("data_dir", "/tmp/../data/suprapro-live"),
                               ("data_dir", "/x;false/data/suprapro-live"), ("user", "-F"),
                               ("host", "192.0.2.2"), ("password", "disallowed"),
                               ("out", "relative")):
                self.config.write_text(json.dumps(dict(self.fields, **{key: value})))
                with self.assertRaises(ValueError):
                    pull.remote(pull.settings(self.config))
            self.config.write_text(json.dumps(self.fields))
            self.pin.write_text("* ssh-ed25519 " + "A" * 48)
            with self.assertRaises(ValueError):
                pull.remote(pull.settings(self.config))
            popen.assert_not_called()

    @unittest.skipUnless(os.name == "posix", "POSIX permissions")
    def test_private_config(self):
        self.config.chmod(0o644)
        with self.assertRaises(ValueError):
            pull.settings(self.config)
        self.out.chmod(0o755)
        with self.assertRaises(ValueError):
            pull.output_folder(self.out)

    def test_fixed_ssh(self):
        with patch.object(subprocess, "Popen") as popen:
            proc = popen.return_value.__enter__.return_value
            proc.stdout = io.BytesIO(sample())
            proc.wait.return_value = 0
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(pull.main(["--config", str(self.config)]), 0)
            args = popen.call_args.args[0]
            self.assertIn("-oStrictHostKeyChecking=yes", args)
            self.assertIn("-oUserKnownHostsFile=trusted", args)
            self.assertIn("-oGlobalKnownHostsFile=none", args)
            self.assertIn("-oBatchMode=yes", args)
            self.assertFalse(popen.call_args.kwargs.get("shell"))
            self.assertIn("hu-omap", args[-1])
            self.assertIn("dd if=/example/data/suprapro-live/suprapro-check.tsv", args[-1])
            self.assertNotIn("suprapro-health.tsv", args[-1])
            self.assertFalse(Path(popen.call_args.kwargs["cwd"]).exists())
            for status, data in ((41, sample()), (42, sample()), (255, b""), (0, b"x"*65537)):
                proc.stdout = io.BytesIO(data)
                proc.wait.return_value = status
                with self.assertRaises(ValueError):
                    pull.remote(pull.settings(self.config))


if __name__ == "__main__":
    unittest.main()
