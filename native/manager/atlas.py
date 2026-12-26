"""Build alpha masks for the standalone demo. No Apple fonts are embedded."""
import hashlib
from pathlib import Path
import sys
from urllib.request import urlopen

from PIL import Image, ImageDraw, ImageFont

out = Path(sys.argv[1])
base = "https://raw.githubusercontent.com/google/fonts/e727fafe8e8a5d518972286d9763a32fdfbe2b91/ofl/ibmplexsanscondensed/"
font = "IBMPlexSansCondensed-SemiBold.ttf"
for name, digest in [(font, "a081ca60548aea14100757a2d6fe71ca60fd90ebce779c9a8ae5a0c8fb4526d4"),
                     ("OFL.txt", "7e6b2818edbd8f6a01ae80641cc8f16a51080d08fb4e532be3a0b6f74adb07da")]:
    path = out / name
    data = path.read_bytes() if path.exists() else urlopen(base + name, timeout=30).read()
    if hashlib.sha256(data).hexdigest() != digest:
        sys.exit(f"Unexpected digest for {path}")
    if not path.exists():
        path.write_bytes(data)

# Large sizes only need the digits, punctuation and missing-value marker.
sizes = [*range(13, 26), 26, 27, 28, 29, 30, 32, 34, 35, 36, 38, 40, 42, 46,
         53, 75, 76, 82, 95, 106, 114, 118, 134, 188]
masks = bytearray()
rows = []
for size in sizes:
    face = ImageFont.truetype(out / font, size)
    assert len({face.getlength(d) for d in '0123456789'}) == 1
    for ch in (''.join(map(chr, range(32,127)))+'°×–−' if size <= 30 else '0123456789.-°×–−'):
        l, t, r, b = face.getbbox(ch, anchor='ls')
        mask = Image.new('L', (r-l, b-t))
        ImageDraw.Draw(mask).text((-l,-t), ch, font=face, fill=255, anchor='ls')
        advance = round(face.getlength(ch)) + (1 if size <= 19 else 0)
        rows.append((size*65536 + ord(ch), len(masks), l, t+round(.35*size), r-l, b-t, advance))
        masks.extend(mask.tobytes())

with (out / 'glyphs.inc').open('w') as dst:
    print('static const Glyph glyphs[]={', file=dst)
    for row in sorted(rows):
        print('{'+','.join(map(str,row))+'},', file=dst)
    print('};\nstatic const unsigned char masks[]={', file=dst)
    for i in range(0, len(masks), 64):
        print(','.join(map(str,masks[i:i+64]))+',', file=dst)
    print('};', file=dst)
