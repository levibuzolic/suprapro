"""Validate the exported images, including the AppKit encoding path."""
from collections import Counter
from pathlib import Path
import sys

from PIL import Image


def frame(mode, page, scene):
    path = Path(sys.argv[1]) / f"{mode}-{page}-{scene}.png"
    with Image.open(path) as image:
        assert image.size == (1280, 480), path
        return image.tobytes()


pages = set()
for page in range(1, 6):
    scenes = set()
    for scene in range(4):
        native = frame("native", page, scene)
        centred = frame("centred", page, scene)
        stock = frame("stock", page, scene)
        assert len({native, centred, stock}) == 3
        scenes.add(native)
        if scene == 0:
            pages.add(native)
        # Moving complete panels preserves every non-black pixel.
        source = memoryview(centred).cast("I")
        assert Counter(memoryview(native).cast("I")) == Counter(source)
        target = memoryview(stock).cast("I")
        for y in range(480):
            start = (17 + y * 446 // 480) * 1280 + 54
            for x in range(1280):
                assert target[y * 1280 + x] == source[start + x * 1172 // 1280]
    assert len(scenes) >= 3
assert len(pages) == 5

sport = {frame("sport", page, scene) for page in range(1, 4) for scene in range(4)}
assert len(sport) == 12
# Sample the diagonal edge of the boost ring. Intermediate shades must remain
# between the red arc and the dark background after PNG export.
overview = frame("sport", 1, 0)
reds = {overview[(y * 1280 + x) * 4] for x in range(120, 140) for y in range(75, 110)}
assert len(reds) > 10
def extra(name):
    with Image.open(Path(sys.argv[1]) / (name + ".png")) as image:
        assert image.size == (1280, 480)
        return image.tobytes()


styles = [extra(f"sweep-{i}") for i in range(3)]
assert len(set(styles)) == 3 and styles[1] == frame("sport", 1, 0)
assert extra("units-1") != extra("units-2")
print("PASS: 77 frames, Sport views, sweep caps, mixed units, stock sampling")
