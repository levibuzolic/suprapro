"""One SupraPro mark for NBT Manager and the macOS app bundle."""
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter

SCALE = 4
SIZE = (256 * SCALE,) * 2


def tile(inset):
    """Continuous corners, with the straight sides tangent to the curve."""
    mask = Image.new("L", SIZE)
    draw = ImageDraw.Draw(mask)
    radius = (128 - inset) * SCALE
    for y in range(128 * SCALE):
        dy = (128 * SCALE - y - .5) / radius
        if dy < 1:
            edge = round(128 * SCALE - radius * (1 - dy**5)**.2)
            for row in (y, SIZE[1] - 1 - y):
                draw.line((edge, row, SIZE[0] - 1 - edge, row), fill=255)
    return mask


def letter(*contours):
    mask = Image.new("L", SIZE)
    draw = ImageDraw.Draw(mask)
    for path, fill in zip(contours, (255, 0)):
        draw.polygon([(round((132 + .84*(x-124) + .22*(111-y))*SCALE),
                       round((130 + 1.02*(y-111))*SCALE)) for x, y in path], fill)
    return mask.filter(ImageFilter.GaussianBlur(1.1*SCALE)).point(lambda v: 255 if v >= 128 else 0)


def artwork():
    image = Image.new("RGBA", SIZE)

    def layer(mask, top, bottom, offset=0, opacity=255):
        ramp = Image.new("RGB", (1, 2))
        ramp.putdata([top, bottom])
        face = ramp.resize(SIZE, Image.Resampling.BILINEAR)
        if opacity != 255:
            mask = mask.point(lambda v: v*opacity//255)
        face.putalpha(mask)
        image.alpha_composite(face, (0, round(offset*SCALE)))

    black = (0, 0, 0)
    base = tile(15)
    layer(base.filter(ImageFilter.GaussianBlur(4*SCALE)), black, black, 5, 90)
    layer(base, (126, 136, 154), (7, 9, 14))
    layer(tile(16), (65, 73, 88), (23, 27, 35))
    layer(tile(18), (45, 52, 64), (10, 13, 19))
    # Soft light along the inside of the top edge.
    edge = ImageChops.subtract(tile(18), tile(22)).filter(ImageFilter.GaussianBlur(6*SCALE))
    layer(edge, (176, 198, 232), (22, 27, 36), opacity=95)

    s = letter([(40,60),(119,60),(119,83),(54,83),(54,99),(102,99),
                (119,115),(119,145),(102,162),(23,162),(23,139),(90,139),
                (90,122),(42,122),(25,105),(25,75)])
    p = letter([(128,60),(209,60),(224,75),(224,108),(207,125),(157,125),
                (157,162),(128,162)], [(157,83),(195,83),(195,102),(157,102)])
    for mask in (s, p):
        layer(mask.filter(ImageFilter.GaussianBlur(4*SCALE)), black, black, 6, 175)
    for mask, light, dark, side in (
        (s, (255,255,255), (192,203,219), (106,118,137)),
        (p, (255,94,75), (232,9,32), (136,6,17)),
    ):
        layer(mask, side, side, 2)
        layer(mask, light, dark)
        rim = ImageChops.subtract(mask, ImageChops.offset(mask, 0, SCALE))
        layer(rim, (255,255,255), light, opacity=140)
    return image


def badge():
    return artwork().resize((256, 256), Image.Resampling.LANCZOS)


if __name__ == "__main__":
    # Render the Dock icon directly at Retina resolution.
    artwork().save(sys.argv[1], format="ICNS")
