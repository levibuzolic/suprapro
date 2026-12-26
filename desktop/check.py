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


# At full boost the live endpoint and peak coincide. The peak triangle must
# remain outside the sweep, and disappear without fresh data.
def amber_pixels(scene):
    pixels = frame("sport", 1, scene)
    amber = bytes.fromhex("ffba50")
    count = 0
    for y in range(35, 330):
        for x in range(16, 413):
            i = (y * 1280 + x) * 4
            if pixels[i:i+3] == amber:
                assert 180**2 < (x - 213)**2 + (y - 231)**2 < 196**2
                count += 1
    return count


assert 45 <= amber_pixels(1) <= 90
assert amber_pixels(2) == amber_pixels(3) == 0


def extra(name):
    with Image.open(Path(sys.argv[1]) / (name + ".png")) as image:
        assert image.size == (1280, 480)
        return image.tobytes()


# Check actual ink bounds, including narrow digits and the missing-data dash.
def check_boost_peak(pixels):
    for top, bottom in [(333, 368), (370, 390)]:
        columns = [x for x in range(150, 276)
                   if any(pixels[(1280 * y + x) * 4] > 100 for y in range(top, bottom))]
        assert columns and abs((columns[0] + columns[-1] + 1) / 2 - 213) <= 1


for page in (1, 2):
    for scene in range(4):
        check_boost_peak(frame("sport", page, scene))
for name in ("units-1", "units-2"):
    check_boost_peak(extra(name))


styles = [extra(f"sweep-{i}") for i in range(3)]
assert len(set(styles)) == 3 and styles[1] == frame("sport", 1, 0)
assert extra("units-1") != extra("units-2")

# The outer line is optional in all units. Compare the same drive at 20 PSI.
def arc_pixel(pixels, angle, radius=178):
    from math import cos, radians, sin
    x = int(213 + radius * cos(radians(angle)))
    y = int(231 + radius * sin(radians(angle)))
    i = (y * 1280 + x) * 4
    return pixels[i:i+3].hex()


for pixels in (overview, extra("units-1"), extra("units-2")):
    assert arc_pixel(pixels, 310) == "07080a"
    assert arc_pixel(pixels, 320) == "07080a"
    assert arc_pixel(pixels, 380) == "07080a"
    assert arc_pixel(pixels, 390, 164) == "2c3038"
marked = extra("boost-mark")
assert arc_pixel(marked, 340) == "07080a"
assert arc_pixel(marked, 380) == "ff3934"
custom = extra("boost-custom")
assert arc_pixel(custom, 320) == "07080a"
assert arc_pixel(custom, 330) == "ff3934"

# The three pages should agree on panels, separators and unlit instruments.
for page in (1, 2, 3):
    with Image.open(Path(sys.argv[1]) / f"sport-{page}-0.png") as image:
        pixel = image.getpixel
        panel = pixel((442, 62))
        divider = pixel((80, 426))
        unlit = pixel((1014, 22))
        assert panel == pixel((340, 462))
        assert all(0 < a-b <= 10 for a, b in zip(panel[:3], pixel((0, 0))[:3]))
        assert divider == pixel((500, 109) if page == 1 else (520, 275))
        assert all(a < b < c for a, b, c in zip(panel[:3], divider[:3], unlit[:3]))
        if page != 2:
            assert panel == pixel((851, 69)) == pixel((850, 318))
            assert divider == pixel((947, 94))
            assert unlit == pixel((1100, 375))
        if page != 3:
            assert unlit == pixel((49, 231))


# Compare antialias coverage, independent of foreground and background colour.
def corner(pixels, x, y, direction):
    def red(x, y):
        return pixels[(y * 1280 + x) * 4]
    base = red(x - direction, y)
    solid = red(x + 4 * direction, y)
    return [(red(x + dx * direction, y + dy) - base) / (solid - base)
            for dy in range(3) for dx in range(3)]


pedal_left, pedal_right = 932, 1152
partial_end = pedal_left + round((pedal_right - pedal_left) * .86)
track = corner(overview, pedal_left, 370, 1)
braking = extra("pedals")
for shape in (corner(overview, pedal_left, 324, 1), corner(overview, partial_end - 1, 324, -1),
              corner(frame("sport", 1, 1), pedal_right - 1, 324, -1),
              corner(braking, pedal_left, 370, 1), corner(overview, 166, 17, 1)):
    assert max(abs(a-b) for a, b in zip(shape, track)) < .08

# At 1% the fill is just two pixels wide and must stay within the track.
start = (329 * 1280 + pedal_left) * 4
assert braking[start] == braking[start+4] > braking[start+8]
assert braking[start+8] == braking[start+12]

def tyre_colours(pixels):
    colours = []
    for y in (141, 233):
        for x in (860, 1062):
            start = (y * 1280 + x + 2) * 4
            colour = pixels[start:start+3]
            colours.append(colour)
            # A fully covered pixel in the temperature must match its marker.
            assert any(pixels[i:i+3] == colour for row in range(y-10, y+11)
                       for i in range((row*1280+x+120)*4, (row*1280+x+175)*4, 4))
    return colours


assert tyre_colours(overview) == tyre_colours(frame("sport", 3, 0))
for state in ("cool", "warm", "hot"):
    colours = tyre_colours(extra("tyres-" + state))
    assert len(set(colours)) == 4
    if state == "warm":
        assert all(g > max(r, b) for r, g, b in colours)
    if state == "hot":
        assert colours[-1] == bytes.fromhex("ff3934")
assert tyre_colours(frame("sport", 1, 2)) == [bytes.fromhex("788290")] * 4
print("PASS: 83 frames, boost scales, tyre colours, bar corners, sweep caps, mixed units, stock sampling")
