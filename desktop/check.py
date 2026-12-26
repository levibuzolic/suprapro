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
print("PASS: 60 dashboard frames, distinct pages and layouts, stock sampling")
