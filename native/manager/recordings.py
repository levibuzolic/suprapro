"""Read closed SupraPro SPR1 recordings. Explicit one-file operations only."""
import argparse
import csv
from dataclasses import dataclass
import hashlib
import ipaddress
import math
from pathlib import Path
import re
import shutil
import stat
import struct
import subprocess
import tempfile
import threading
import os
import zlib

LIMIT = 16 * 1024**2
HEADER = b"SPR1\x01\x20" + bytes(10)
ROW = struct.Struct("<IIIId8B")
END = struct.Struct("<4s7I")
NAMES = ("", "boost_psi", "rpm", "accelerator_pct", "afr", "speed_kmh",
         "oil_pressure_psi", "oil_c", "coolant_c", "transmission_c", "intake_c",
         "outside_c", "radiator_c", "fan_request_pct", "turbo_pump_speed_raw",
         "turbo_pump_current_a", "turbo_pump_target_raw", "manifold_psi",
         "rail_actual_psi", "rail_target_psi", "pre_throttle_c", "fuel_c",
         "lateral_g", "longitudinal_g", "brake_code", "clutch_raw", "gear_raw",
         "fl_psi", "fr_psi", "rl_psi", "rr_psi", "fl_c", "fr_c", "rl_c", "rr_c",
         "group_unavailable", "marker")
ROUTES = ("", "manager_gateway", "manager_most", "direct_most", "manager_unsent",
          "direct_unsent", "cds", "vehicle", "driver")
STATUS = ("ok", "timeout", "refused", "no_route", "not_parked", "busy", "malformed",
          "no_channel", "cancelled")
ISSUES = ("", "invalid", "out_of_range", "bad_length", "rejected", "timeout", "no_match")
REASONS = ("stopped", "interrupted", "quota")
COLUMNS = ("start_ms", "observed_ms", "sequence", "packet", "signal", "value", "source",
           "valid", "background", "group", "dashboard_cds", "transport", "issue", "negative_code",
           "session_drops", "stop_reason")

@dataclass(frozen=True)
class Summary:
    rows: int
    drops: int
    duration_ms: int
    markers: int
    reason: str
    sha256: str


def require(ok, message):
    if not ok:
        raise ValueError(message)


def scan(data, output=None):
    require(80 <= len(data) <= LIMIT and data.startswith(HEADER), "Invalid SPR1 header or size")
    end, rows, lost, elapsed, marks, reason, reserved, crc = END.unpack_from(data, len(data)-32)
    require(end == b"END1" and reason < len(REASONS) and not reserved and
            elapsed <= 86400000 and rows * ROW.size + 48 == len(data), "Invalid footer")
    require(crc == zlib.crc32(memoryview(data)[:-4]), "Invalid recording checksum")
    seq = packet = markers = 0
    pending = ()
    for i in range(rows):
        start, at, number, ref, value, sig, src, flags, status, issue, code, a, b = ROW.unpack_from(
            data, 16 + i * ROW.size)
        valid = flags & 1
        require(0 < sig < len(NAMES) and 0 < src < len(ROUTES) and
                not (a or b or flags & ~15) and status < len(STATUS) and issue < len(ISSUES),
                "Unknown recording field")
        require(start <= at <= elapsed and seq < number <= i + 1 + lost, "Invalid time or sequence")
        require(math.isfinite(value) and (valid or value == 0), "Invalid value")
        require(not valid or not (status or issue or src in (4, 5)), "Conflicting outcome")
        require((src <= 5 and (sig <= 21 or sig == 35)) or
                (src == 6 and sig in (2, 3, 5, 22, 23, 24, 25, 26)) or
                (src == 7 and 27 <= sig <= 34) or (src == 8 and sig == 36), "Wrong source")
        require(src <= 5 or not (status or issue or code != 255 or flags & 6), "Wrong metadata")
        require(not flags & 8 or (src == 6 and sig in (2, 3, 5)), "Invalid CDS selection")
        require(src not in (6, 8) or (valid and start == at), "Invalid local event")
        require(sig != 35 or (flags & 4 and not valid), "Invalid group failure")
        if pending:
            require(sig == pending[0] and ref == packet and number == seq + 1 and
                    (start, at, src, flags & 6) == meta, "Broken packet")
            pending = pending[1:]
        else:
            require(ref == packet + 1, "Unexpected packet ID")
            packet = ref
            meta = start, at, src, flags & 6
            if flags & 4:
                require(sig in (1, 35), "Bad group start")
                pending = (2, 6) if sig == 1 else ()
            elif sig == 14 and valid:
                pending = (15,)
            elif sig == 22:
                pending = (23,)
            elif sig in (27, 31):
                pending = (sig+1, sig+2, sig+3)
            else:
                require(sig not in (15, 23, 28, 29, 30, 32, 33, 34), "Missing packet start")
        require(not flags & 4 or sig == 35 or valid, "Incomplete triplet")
        if sig == 36:
            markers += 1
            require(value == markers, "Wrong marker index")
        if output:
            output.writerow((start, at, number, ref, NAMES[sig], value if valid else "",
                             ROUTES[src], valid, int(bool(flags & 2)), int(bool(flags & 4)),
                             int(bool(flags & 8)), STATUS[status] if src <= 5 else "",
                             ISSUES[issue], code if code != 255 else "", lost, REASONS[reason]))
        seq = number
    require(not pending and markers == marks, "Unfinished packet or marker mismatch")
    return Summary(rows, lost, elapsed, marks, REASONS[reason], hashlib.sha256(data).hexdigest())


def read(path):
    path = Path(path)
    st = path.lstat()
    require(path.suffix == ".spr" and stat.S_ISREG(st.st_mode) and 80 <= st.st_size <= LIMIT,
            "Select a closed, bounded .spr file")
    with path.open("rb") as stream:
        data = stream.read(LIMIT + 1)
    require(len(data) == st.st_size, "Recording size changed")
    return data


def private_output(path):
    return os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb")


def checked_copy(path, data):
    with private_output(path) as stream:
        for pos in range(0, len(data), 65536):
            chunk = data[pos:pos+65536]
            require(stream.write(chunk) == len(chunk), "Short copy")
        stream.flush()
        os.fsync(stream.fileno())
    with path.open("rb") as stream:
        require(stream.read(len(data) + 1) == data, "Copy verification failed")


def save(data, directory, usb=False):
    result = scan(data)
    directory = Path(directory)
    require(directory.is_dir() and not directory.is_symlink(), "Select an existing trusted directory")
    require(shutil.disk_usage(directory).free >= len(data) + 1048576, "Insufficient disk space")
    if usb:
        bundle = directory / ("REC-" + result.sha256[:16])
        bundle.mkdir(mode=0o700)
        path = bundle / "DATA.spr"
        checked_copy(path, data)
        checked_copy(bundle / "READY.TXT", f"{result.sha256}  DATA.spr\n".encode("ascii"))
    else:
        path = directory / (result.sha256 + ".spr")
        checked_copy(path, data)
    return path


def export_csv(data, path):
    scan(data)
    require(path.suffix.lower() == ".csv", "Use a .csv destination")
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600),
                   "w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(COLUMNS)
        scan(data, writer)
        stream.flush()
        os.fsync(stream.fileno())


def fetch_ssh(host, user, pin, path):
    # One fixed read on a previously authorised host. No interactive prompts,
    # user config, arbitrary command, descriptor forwarding or remote writes.
    command = ["ssh", "-F", "none", "-T", "-a", "-x", "-oBatchMode=yes",
               "-oStrictHostKeyChecking=yes", "-oUpdateHostKeys=no",
               "-oGlobalKnownHostsFile=none", "-oUserKnownHostsFile=trusted",
               "-oConnectTimeout=8", "-oPreferredAuthentications=publickey",
               "-oClearAllForwardings=yes", "-l", user, host,
               f"test -f {path} && test ! -L {path} && cat {path}"]
    with subprocess.Popen(command, cwd=pin.parent, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as proc:
        timer = threading.Timer(60, proc.kill)
        timer.start()
        try:
            data = proc.stdout.read(LIMIT + 1)
            require(len(data) <= LIMIT, "Remote file exceeds recording limit")
            require(proc.wait(timeout=10) == 0, "SSH read failed. Check identity and selected slot")
            return data
        finally:
            timer.cancel()
            if proc.poll() is None:
                proc.kill()


def fetch_sftp(host, user, pin, path):
    # Optional adapter. Never silently fall back to a different transport.
    try:
        import paramiko
    except ImportError as exc:
        raise ValueError("SFTP requires Paramiko on the desktop") from exc
    try:
        with paramiko.SSHClient() as client:
            client.load_host_keys(str(pin))
            client.set_missing_host_key_policy(paramiko.RejectPolicy())
            client.connect(host, username=user, timeout=8, auth_timeout=8, banner_timeout=8,
                           channel_timeout=8, allow_agent=True, look_for_keys=False)
            with client.open_sftp() as remote:
                remote.get_channel().settimeout(10)
                st = remote.lstat(path)
                require(stat.S_ISREG(st.st_mode) and 80 <= st.st_size <= LIMIT, "Invalid remote file")
                with remote.open(path, "rb") as stream:
                    data = stream.read(st.st_size + 1)
                require(len(data) == st.st_size, "SFTP read length mismatch")
                return data
    except paramiko.SSHException as exc:
        raise ValueError("SFTP unavailable or identity rejected") from exc


def pull(host, user, known_hosts, data_dir, slot, transport):
    require(str(ipaddress.IPv4Address(host)) == host, "Expected a verified IPv4 address")
    require(re.fullmatch(r"[A-Za-z_][A-Za-z0-9_-]{0,31}", user), "Invalid user")
    require(len(data_dir) < 448 and re.fullmatch(r"(?:/[A-Za-z0-9_-][A-Za-z0-9_.-]*)*/data/suprapro-live",
                                                data_dir), "Expected verified app data directory")
    require(type(slot) is int and 1 <= slot <= 8, "Invalid slot")
    require(transport in ("ssh", "sftp"), "Choose ssh or sftp")
    st = known_hosts.lstat()
    require(stat.S_ISREG(st.st_mode) and st.st_size <= 8192, "Select a dedicated trusted host key")
    fields = known_hosts.read_text(encoding="ascii").strip().split()
    require(len(fields) == 3 and fields[0] == host and
            re.fullmatch(r"ssh-ed25519|ssh-rsa|ecdsa-sha2-nistp(?:256|384|521)", fields[1]) and
            re.fullmatch(r"[A-Za-z0-9+/]{32,}={0,2}", fields[2]), "Expected one matching pinned key")
    path = f"{data_dir}/suprapro-{slot}.spr"
    with tempfile.TemporaryDirectory() as folder:
        pin = Path(folder) / "trusted"
        pin.write_bytes((" ".join(fields) + "\n").encode("ascii"))
        data = (fetch_sftp if transport == "sftp" else fetch_ssh)(host, user, pin, path)
    scan(data)
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    for action in ("inspect", "csv", "import", "usb", "pull"):
        sub = commands.add_parser(action)
        if action == "pull":
            for option in ("host", "user", "data-dir", "known-hosts", "slot", "transport"):
                sub.add_argument("--" + option, required=True,
                                 type={"known-hosts": Path, "slot": int}.get(option, str))
        else:
            sub.add_argument("file", type=Path)
        if action != "inspect":
            sub.add_argument("destination", type=Path)
    args = parser.parse_args()
    try:
        if args.action == "pull":
            data = pull(args.host, args.user, args.known_hosts, args.data_dir, args.slot, args.transport)
        else:
            data = read(args.file)
        if args.action == "csv":
            export_csv(data, args.destination)
        elif args.action != "inspect":
            print("Verified copy", save(data, args.destination, args.action == "usb"))
        print(scan(data))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Unconfirmed. Keep the original. {error}\n")


if __name__ == "__main__":
    main()
