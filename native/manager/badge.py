"""Original SupraPro launcher monogram. Render from geometry for reproducible builds."""
from PIL import Image, ImageDraw


def badge(live):
    # Manager downsamples a 256px RGBA PNG to 48, 96 and 128px.
    scale = 8
    size = scale * 256
    image = Image.new("RGBA", (size, size))
    draw = ImageDraw.Draw(image)
    accent = "#4dceff" if live else "#ff4137"
    white = "#f5f7fc"
    dark = "#090d14"

    def rect(a, b, radius, color):
        draw.rounded_rectangle(tuple(round(v * scale) for v in (a, a, b, b)),
                               radius * scale, fill=color)

    def shape(points, color, slant=0):
        draw.polygon([(round(((x-124)*.92+128 + slant * (112-y)) * scale), round((y-6) * scale))
                      for x, y in points], fill=color)

    rect(1, 255, 54, "#3b424c")
    rect(3, 253, 52, dark)
    # Align the counters and the baselines of both letters.
    shape([(36, 60), (119, 60), (119, 83), (53, 83), (53, 99), (102, 99),
           (119, 115), (119, 145), (102, 162), (23, 162), (23, 139), (90, 139),
           (90, 122), (42, 122), (25, 105), (25, 71)], white, .25)
    shape([(128, 60), (209, 60), (224, 75), (224, 108), (207, 125), (157, 125),
           (157, 162), (128, 162)], accent, .25)
    shape([(157, 83), (195, 83), (195, 102), (157, 102)], dark, .25)

    # Draw the lettering explicitly so it stays consistent on Mac and Linux.
    letters = {
        "D": (25, [(0,0),(18,0),(25,7),(25,23),(18,30),(0,30)],
              [(8,7),(17,7),(17,23),(8,23)]),
        "E": (23, [(0,0),(23,0),(23,7),(8,7),(8,12),(21,12),(21,18),
                   (8,18),(8,23),(23,23),(23,30),(0,30)]),
        "M": (32, [(0,0),(9,0),(16,13),(23,0),(32,0),(32,30),(24,30),
                   (24,13),(18,25),(14,25),(8,13),(8,30),(0,30)]),
        "O": (26, [(6,0),(20,0),(26,6),(26,24),(20,30),(6,30),(0,24),(0,6)],
              [(8,7),(18,7),(18,23),(8,23)]),
        "L": (21, [(0,0),(8,0),(8,23),(21,23),(21,30),(0,30)]),
        "I": (8, [(0,0),(8,0),(8,30),(0,30)]),
        "V": (29, [(0,0),(9,0),(15,20),(21,0),(30,0),(20,30),(10,30)]),
    }
    word = "LIVE" if live else "DEMO"
    x = 235 - sum(letters[c][0]+5 for c in word)
    for left, right in [(52,x-39),(x-33,x-25),(x-19,x-11)]:
        shape([(left,182),(right,182),(right,212),(left,212)],accent,.23)
    for c in word:
        width, *paths = letters[c]
        for path, color in zip(paths, (white, dark)):
            shape([(x+i,182+j) for i,j in path],color,.23)
        x += width+5
    return image.resize((256, 256), Image.Resampling.LANCZOS)
