"""Export simulated software-renderer frames from the host tests."""
from pathlib import Path
import sys

from PIL import Image

from badge import badge

out, mode = Path(sys.argv[1]), sys.argv[2]
gallery = Path("docs/gallery/manager")
live = "--live" in sys.argv


def export(name, image):
    path = gallery / name
    image.save(out / name)
    if mode == "--gallery":
        gallery.mkdir(exist_ok=True)
        image.save(path)
    elif mode == "--check-gallery":
        with Image.open(path) as reference:
            if (reference.mode != image.mode or reference.size != image.size or
                    reference.tobytes() != image.tobytes()):
                sys.exit(f"{path} differs. Inspect and refresh with tools/build-manager.sh {'--live ' if live else ''}--gallery")


icon = "icon.png"
export(icon, badge())
if (out / icon).stat().st_size > 128 * 1024:
    sys.exit("Launcher artwork exceeds Manager's 128 KiB limit")
if live:
    pages = ["live-pit","live-actions","live-daily", "live-sport", "live-track", "live", "live-waiting", "live-reconnecting", "live-partial", "live-signals", "live-busy", "live-afr", "live-sprint", "live-session", "live-health", "live-units", "live-bar", "live-kpa"]
    pages += ["live-check", "live-check-done"]
    pages += [f"live-{name}-tiles" for name in ("daily","sport","track","pit")]
    pages += ["live-" + n for n in ("grip", "apex", "orbit", "shift", "trace", "vector", "vector-held", "vector-high", "vacuum", "cooling", "cooling-error", "fuel", "drive", "feeds", "travel", "travel-error", "tyres", "tyres-gateway", "tyres-cds", "tyres-held", "overview-tyres", "manual")]
else:
    pages = ["overview", "sprint", "grip", "apex", "orbit", "shift", "trace", "vector"]
for i, name in enumerate(pages, start=1):
    source = name if live else f"manager-{i}"
    raw = (out / f"{source}.bgra").read_bytes()
    assert len(raw) == 1280 * 480 * 4
    frame = Image.frombytes("RGB", (1280, 480), raw, "raw", "BGRX")
    export(f"{name}.png", frame)
if mode == "--check-gallery":
    print(f"Matched {len(pages)} Manager reference frames and {icon}")
