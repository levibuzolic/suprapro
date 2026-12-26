"""Replay local, decoded samples through SupraPro Live's host renderer."""
import argparse
import csv
from pathlib import Path
import subprocess
import tempfile

from PIL import Image

BUILD = Path(__file__).resolve().parents[3] / "build/replay"
HEADER = ["sent_ms", "received_ms", "signal", "value", "route"]
# Bounds protect display geometry. The input uses the dashboard's default units.
LIMITS = {
    "boost_psi": (-15, 60), "rpm": (0, 32767), "pedal_pct": (0, 100),
    "afr": (7.35, 29.4), "speed_kmh": (0, 656), "oil_psi": (0, 951),
    "oil_c": (-48, 200), "coolant_c": (-48, 150), "gearbox_c": (-48, 200),
    "intake_c": (-48, 200), "outside_c": (-40, 87),
}


def timestamp(text):
    if not text.isascii() or not text.isdecimal() or int(text) > 2**32-1:
        raise ValueError("Expected non-negative elapsed milliseconds (32-bit)")
    return int(text)


def commands(source, times):
    rows = csv.reader(source, strict=True)
    if next(rows, None) != HEADER:
        raise ValueError("Expected CSV header " + ",".join(HEADER))
    pending = iter(sorted(set(times)))
    frame = next(pending, None)
    end = None
    for row in rows:
        try:
            start, stop, signal, raw, route = row
            sent, received = timestamp(start), timestamp(stop)
            if sent > received or (end is not None and sent < end):
                raise ValueError("Expected non-overlapping requests in chronological order")
            if signal not in LIMITS or route not in ("gateway", "most"):
                raise ValueError("Unknown signal or route")
            if raw in ("invalid", "busy", "timeout", "out_of_range", "bad_length", "rejected", "no_match"):
                action, value = raw, 0
            else:
                action, value = "sample", float(raw)
                low, high = LIMITS[signal]
                if not low <= value <= high:
                    raise ValueError(f"Invalid value for {signal}")
        except ValueError as exc:
            raise ValueError(f"Line {rows.line_num}: {exc}") from exc
        while frame is not None and frame < received:
            yield f"frame {frame}"
            frame = next(pending, None)
        yield f"{action} {received} {sent} {list(LIMITS).index(signal)} {value} {route}"
        end = received
    if end is None:
        raise ValueError("No samples")
    while frame is not None:
        yield f"frame {frame}"
        frame = next(pending, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("ms", nargs="+", type=timestamp)
    args = parser.parse_args()
    times = sorted(set(args.ms))
    # Keep local data out of command lines, source trees and network services.
    with tempfile.TemporaryFile(dir=BUILD) as stream, tempfile.TemporaryFile(dir=BUILD) as frames:
        try:
            with args.csv.open(encoding="utf-8-sig", newline="") as src:
                for cmd in commands(src, times):
                    stream.write((cmd + "\n").encode("ascii"))
        except (OSError, ValueError, csv.Error) as exc:
            parser.error(str(exc))
        stream.seek(0)
        subprocess.run([BUILD/"render"], stdin=stream, stdout=frames, check=True)
        frames.seek(0)
        for ms in times:
            for page in ("overview", "sprint", "signals", "session"):
                data = frames.read(1280 * 480 * 4)
                image = Image.frombytes("RGB", (1280, 480), data, "raw", "BGRX")
                path = BUILD / f"{page}-{ms}.png"
                image.save(path)
                print(path)


if __name__ == "__main__":
    main()
