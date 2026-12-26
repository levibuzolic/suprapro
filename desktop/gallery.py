"""Sync only dashboard PNGs linked from the gallery, after capture checks pass."""
from pathlib import Path
import re
import shutil
import sys

from PIL import Image


def sync(source, gallery, check):
    # The Markdown links are the selection list. Keep paths local to the gallery.
    markdown = (gallery / "README.md").read_text(encoding="utf-8")
    names = set(re.findall(r"\]\(([a-z0-9-]+\.png)\)", markdown))
    if not names:
        raise SystemExit("No dashboard PNGs linked in the gallery")
    failures = []
    for name in sorted(names):
        src, dst = source / name, gallery / name
        with Image.open(src) as image:
            if image.size != (1280, 480):
                raise SystemExit(f"Unexpected image size for {name}")
            if dst.exists():
                with Image.open(dst) as old:
                    if old.size == image.size and old.mode == image.mode and old.tobytes() == image.tobytes():
                        continue
        if check:
            failures.append(name)
        else:
            shutil.copyfile(src, dst)
            print(f"Updated {name}")
    if failures:
        raise SystemExit("Run ./tools/preview.sh --gallery to refresh " + ", ".join(failures))
    print(f"Gallery matches all {len(names)} selected frames")


if __name__ == "__main__":
    sync(Path(sys.argv[1]), Path("docs/gallery"), sys.argv[2] == "--check-gallery")
