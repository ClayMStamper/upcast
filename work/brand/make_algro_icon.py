"""Draws the Algro shortcut's icon from the site's own pixel mark (its public/favicon.svg).

Usage: python make_algro_icon.py <favicon.svg> <out.ico> [preview.png]
"""
import io, re, struct, sys
from PIL import Image

svg = open(sys.argv[1], encoding='utf-8').read()
n = int(re.search(r'viewBox="0 0 (\d+) \1"', svg)[1])
mark = Image.new('RGBA', (n, n))
for color, d in re.findall(r'<path fill="(#[0-9a-fA-F]+)" d="([^"]+)"', svg):
    c = color[1:]; rgb = tuple(int(c[i:i+2], 16) for i in (0, 2, 4)) if len(c) >= 6 else tuple(int(x * 2, 16) for x in c[:3])
    a = int(c[6:8], 16) if len(c) == 8 else 255
    m = re.fullmatch(r'M(\d+) (\d+)h(\d+)v(\d+)h-(\d+)z', d)
    if m:   # one block
        x, y, w, h, _ = map(int, m.groups()); cells = [(i, j) for i in range(x, x + w) for j in range(y, y + h)]
    else:   # the tile: the full square without its four corners
        assert d == f'M1 0h{n-2}v1h1v{n-2}h-1v1H1v-1H0V1h1z', d
        cells = [(i, j) for i in range(n) for j in range(n) if not (i in (0, n - 1) and j in (0, n - 1))]
    for p in cells:
        b = mark.getpixel(p); mark.putpixel(p, tuple(round(v * a / 255 + u * (255 - a) / 255) for v, u in zip(rgb, b)) + (max(a, b[3]),))

def at(size):
    k = size // n
    if k and size - k * n <= max(2, size // 8):   # whole pixels, centered: perfectly crisp
        im = Image.new('RGBA', (size, size)); o = (size - k * n) // 2
        im.paste(mark.resize((k * n, k * n), Image.NEAREST), (o, o)); return im
    return mark.resize((size * n, size * n), Image.NEAREST).resize((size, size), Image.BOX)

sizes = [16, 20, 24, 28, 32, 40, 48, 64, 72, 96, 128, 256]; pngs = []
for s in sizes:
    f = io.BytesIO(); at(s).save(f, 'PNG'); pngs.append(f.getvalue())
head = struct.pack('<HHH', 0, 1, len(sizes)); pos = 6 + 16 * len(sizes); body = b''
for s, p in zip(sizes, pngs):
    head += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(p), pos + len(body)); body += p
open(sys.argv[2], 'wb').write(head + body)
if len(sys.argv) > 3: at(256).save(sys.argv[3])
