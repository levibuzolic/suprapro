"""Export simulated software-renderer frames from the host tests."""
from pathlib import Path
import sys

from PIL import Image

out, mode = Path(sys.argv[1]), sys.argv[2]
gallery = Path("docs/gallery/manager")
live = "--live" in sys.argv
prefix = "live-" if live else ""
badge = Image.frombytes("RGB", (256, 256), (out / f"{prefix}badge.bgra").read_bytes(), "raw", "BGRX")
badge.convert("RGBA").save(out / f"{prefix}icon.png")
if live:
    pages = ["live", "live-partial", "live-signals", "live-busy", "live-afr", "live-sprint", "live-session", "live-units"]
else:
    pages = ["overview", "sprint", "grip", "apex", "orbit", "shift", "trace", "vector"]
for i, name in enumerate(pages, start=1):
    source = name if live else f"manager-{i}"
    raw = (out / f"{source}.bgra").read_bytes()
    assert len(raw) == 1280 * 480 * 4
    frame = Image.frombytes("RGB", (1280, 480), raw, "raw", "BGRX")
    frame.save(out / f"{name}.png")
    path = gallery / f"{name}.png"
    if mode == "--gallery":
        gallery.mkdir(exist_ok=True)
        frame.save(path)
    elif mode == "--check-gallery":
        with Image.open(path) as reference:
            if reference.size != frame.size or reference.tobytes() != frame.tobytes():
                sys.exit(f"{path} differs. Inspect and refresh with tools/build-manager.sh {'--live ' if live else ''}--gallery")
if mode == "--check-gallery":
    print(f"Matched {len(pages)} Manager reference frames")
