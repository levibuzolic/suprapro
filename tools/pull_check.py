#!/usr/bin/env python3
"""Archive and analyse one parked SupraPro check from a local file or a pinned SSH connection."""
import argparse
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import threading

if __package__:
    from . import health
else:
    import health

REPORT = "suprapro-check.tsv"
RESULTS = ("running", "complete", "cancelled", "interrupted", "motion or lost stationary evidence")
ARCHIVE = re.compile(r"run-([1-9][0-9]{0,19})-([0-4])-([a-f0-9]{64})")
PROJECT = Path(__file__).resolve().parents[1]


def require(value, reason):
    if not value:
        raise ValueError(reason)


def private_path(path):
    path = Path(path).expanduser()
    resolved = path.resolve()
    require(resolved != PROJECT and (PROJECT not in resolved.parents or (PROJECT / "local-inputs") in resolved.parents),
            "Keep private files outside the checkout or inside local-inputs.")
    require(not path.is_symlink(), "Do not use links for private files or directories.")
    return path


def read_file(path, limit, private=False):
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= limit, "Invalid file type or size.")
    if private and os.name == "posix":
        require(info.st_uid == os.geteuid() and not info.st_mode & 0o077,
                "Use an owner-only configuration file (mode 600).")
    with path.open("rb") as stream:
        data = stream.read(limit + 1)
    require(len(data) == info.st_size, "File length changed. Retry after the write finishes.")
    return data


def settings(path):
    def unique(pairs):
        require(len(dict(pairs)) == len(pairs), "Duplicate configuration key.")
        return dict(pairs)
    config = json.loads(read_file(private_path(path), 8192, True).decode("utf-8-sig"),
                        object_pairs_hook=unique)
    keys = {"host", "user", "known_hosts", "data_dir", "out"}
    require(type(config) is dict and set(config) == keys and
            all(type(v) is str and v for v in config.values()), "Invalid configuration fields.")
    host = config["host"]
    try:
        valid_ip = str(ipaddress.IPv4Address(host)) == host
    except ValueError:
        valid_ip = False
    require(valid_ip and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_-]{0,31}", config["user"]),
            "Expected a verified IPv4 address and SSH user.")
    require(len(config["data_dir"]) < 448 and
            re.fullmatch(r"(?:/[A-Za-z0-9_-][A-Za-z0-9_.-]*)*/data/suprapro-live", config["data_dir"]),
            "Expected an absolute SupraPro Live data directory.")
    for key in ("out", "known_hosts"):
        config[key] = private_path(config[key])
        require(config[key].is_absolute(), "Specify absolute paths for output and known hosts.")
    return config


def remote(config):
    host = config["host"]
    fields = read_file(config["known_hosts"], 8192).decode("ascii").split()
    require(len(fields) == 3 and fields[0] == host and
            re.fullmatch(r"ssh-ed25519|ssh-rsa|ecdsa-sha2-nistp(?:256|384|521)", fields[1]) and
            re.fullmatch(r"[A-Za-z0-9+/]{32,}={0,2}", fields[2]), "Expected a single matching pinned public key.")
    # The application processor is distinct from other nodes on this platform.
    # No listing, arbitrary remote command or filename. Cap both ends of the pipe.
    path = config["data_dir"] + "/" + REPORT
    read = (f'test "$(uname -n)" = hu-omap || exit 41; '
            f'test -f {path} && test ! -L {path} || exit 42; '
            f'dd if={path} bs=1024 count=65 2>/dev/null')
    command = ["ssh", "-F", "none", "-T", "-a", "-x", "-oBatchMode=yes",
               "-oStrictHostKeyChecking=yes", "-oUpdateHostKeys=no",
               "-oGlobalKnownHostsFile=none", "-oUserKnownHostsFile=trusted",
               "-oPreferredAuthentications=publickey", "-oConnectTimeout=8",
               "-oClearAllForwardings=yes", "-l", config["user"], host, read]
    with tempfile.TemporaryDirectory() as temp:
        (Path(temp) / "trusted").write_bytes((" ".join(fields) + "\n").encode("ascii"))
        with subprocess.Popen(command, cwd=temp, stdin=subprocess.DEVNULL,
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as proc:
            timer = threading.Timer(30, proc.kill)
            timer.start()
            try:
                data = proc.stdout.read(health.MAX_BYTES + 1)
                require(len(data) <= health.MAX_BYTES, "Remote check exceeds 64 KiB.")
                code = proc.wait(timeout=5)
                require(code != 41, "Unexpected processor. Verify the application processor.")
                require(code != 42, "No regular parked check at the selected path.")
                require(code == 0, "SSH read failed. Verify the approved connection, host pin and app folder.")
                return data
            finally:
                timer.cancel()
                if proc.poll() is None:
                    proc.kill()


def output_folder(path):
    path = private_path(path)
    path.mkdir(mode=0o700, exist_ok=True)
    info = path.lstat()
    require(stat.S_ISDIR(info.st_mode), "Use a private output directory.")
    if os.name == "posix":
        require(info.st_uid == os.geteuid() and not info.st_mode & 0o077,
                "Use an owner-only output directory (mode 700).")
    return path


def analyse(raw):
    report = health.analyse(raw)
    m = report["metrics"]
    require(m.get("check.version") == 1 and m.get("check.run", 0) > 0 and
            "check.build" in m and m.get("check.result") in range(len(RESULTS)),
            "Expected a dedicated parked check v1. A general health snapshot is not a check.")
    return report


def archive(raw, out, expected=None):
    report = analyse(raw)
    m = report["metrics"]
    run, result, build = m["check.run"], m["check.result"], m["check.build"]
    digest = hashlib.sha256(raw).hexdigest()
    name = f"run-{run}-{result}-{digest}"
    dest = out / name
    newest = 0
    duplicate = terminal = prior = False
    for item in out.iterdir():
        match = ARCHIVE.fullmatch(item.name)
        if not match:
            continue
        number = int(match[1])
        newest = max(number, newest)
        if number == run:
            prior = True
            terminal |= match[2] != "0"
            duplicate |= item.name == name
    warnings = []
    if expected is not None and run != expected:
        warnings.append(f"RUN MISMATCH. Expected {expected}, received {run}.")
    if run < newest:
        warnings.append(f"STALE OR RESET. Highest archived run is {newest}.")
    if duplicate:
        warnings.append("DUPLICATE. No new check data. Previous files kept.")
    elif terminal:
        warnings.append("RUN NUMBER REUSED. A final report already exists for this run.")
    first = f"Parked check    Run {run}    Build {build}    {RESULTS[result].upper()}"
    detail = "Compare the run and build with the car. Retrieval time cannot establish freshness."
    if prior and not terminal and not duplicate:
        detail = "Updated checkpoint for this run. " + detail
    lines = [first, *warnings, detail, "Check result and the dashboard exit flag are separate.", "",
             *health.render(report)]
    text = "\n".join(lines) + "\n"
    if duplicate:
        require(not dest.is_symlink() and dest.is_dir() and
                read_file(dest / REPORT, health.MAX_BYTES) == raw and
                all(stat.S_ISREG((dest / file).lstat().st_mode) for file in ("report.txt", "report.json")),
                "Existing archive is incomplete or changed. Check local storage.")
    else:
        report["archive"] = {"run": run, "build": build, "result": RESULTS[result], "sha256": digest,
                           "warnings": warnings}
        payload = json.dumps(report, indent=2, sort_keys=True).encode("utf-8") + b"\n"
        # Publish a complete bundle from private same-volume staging.
        with tempfile.TemporaryDirectory(dir=out, prefix=".checking-") as staging:
            bundle = Path(staging) / "bundle"
            bundle.mkdir(mode=0o700)
            for file, data in ((REPORT, raw), ("report.txt", text.encode("utf-8")), ("report.json", payload)):
                with os.fdopen(os.open(bundle / file, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as f:
                    require(f.write(data) == len(data), "Short archive write.")
                    f.flush()
                    os.fsync(f.fileno())
            require(not dest.exists() and not dest.is_symlink(), "Concurrent import. Check the archive.")
            bundle.rename(dest)
    return (3 if warnings else 0 if result == 1 else 1), dest, text


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--config", type=Path, help="Private SSH profile JSON")
    source.add_argument("--file", type=Path, help="Read an existing local report without SSH")
    parser.add_argument("--out", type=Path, help="Private archive directory for --file")
    parser.add_argument("--expect-run", type=int, help="Warn if the car shows a different run")
    args = parser.parse_args(argv)
    if bool(args.file) != bool(args.out):
        parser.error("Use --out only with --file. Remote profiles include out.")
    if args.expect_run is not None and not 0 < args.expect_run <= health.MAX_UINT:
        parser.error("Expected a positive run number.")
    try:
        if args.config:
            config = settings(args.config)
            out = output_folder(config["out"])
            raw = remote(config)
        else:
            out = output_folder(args.out)
            raw = read_file(args.file, health.MAX_BYTES)
        code, dest, text = archive(raw, out, args.expect_run)
        print(text, end="")
        print("Archive", dest.name)
        return code
    except UnicodeError:
        parser.exit(2, "Invalid configuration or key file encoding.\n")
    except (OSError, subprocess.SubprocessError):
        parser.exit(2, "Check unavailable. Verify file access, private destination and SSH client.\n")
    except ValueError as exc:
        parser.exit(2, f"Check unavailable. {exc}\n")


if __name__ == "__main__":
    sys.exit(main())
