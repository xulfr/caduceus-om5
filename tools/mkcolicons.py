#!/usr/bin/env python3
"""Draw the Picture Mode column's graphic row icons (OM-3 parity roadmap: Split toning, RGB curves, Color Mix) as
pixel art in the style of OM's own column icons, for patch.json's artwork sprites ("art").

    python3 tools/mkcolicons.py            print each icon's "art" rows as JSON (66 x 50)
    python3 tools/mkcolicons.py --show     print them as text pictures

OM's icons (e.g. 0x2c85 "Color", 66 x 50) use value 0 for clear, 10 for white, 11 / 12 for the white's anti-aliased
edge and 7 for a dark outline two pixels wide; nothing else. The shapes here are drawn 4 x 4 supersampled, the
coverage mapped to 10 / 11 / 12, then outlined with 7 as oly_ui_bitmap.compose_glyphs outlines glyphs. Only those
values are used, so the icons need no colour from the palette."""
import json
import math
import sys

W, H, S = 66, 50, 4          # canvas, supersampling
CX, CY = 33, 26              # the drawing's centre (OM's icons sit a little below the middle)
CHARS = {0: '.', 7: 'o', 10: '#', 11: '+', 12: '-'}


class Canvas:
    def __init__(self):
        self.cov = [[0.0] * (W * S) for _ in range(H * S)]

    def disc(self, x, y, r):
        """A filled disc, centre (x, y) and radius r in pixels."""
        for sy in range(max(0, int((y - r) * S) - 1), min(H * S, int((y + r) * S) + 2)):
            for sx in range(max(0, int((x - r) * S) - 1), min(W * S, int((x + r) * S) + 2)):
                if math.hypot((sx + 0.5) / S - x, (sy + 0.5) / S - y) <= r:
                    self.cov[sy][sx] = 1.0

    def line(self, x0, y0, x1, y1, width):
        n = max(2, int(math.hypot(x1 - x0, y1 - y0) * S * 2))
        for i in range(n + 1):
            t = i / n
            self.disc(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, width / 2)

    def poly(self, pts, width, closed=True):
        for a, b in zip(pts, pts[1:] + (pts[:1] if closed else [])):
            self.line(*a, *b, width)

    def rows(self):
        out = []
        for y in range(H):
            row = []
            for x in range(W):
                c = sum(self.cov[y * S + j][x * S + i] for j in range(S) for i in range(S)) / (S * S)
                row.append(10 if c >= 0.7 else 11 if c >= 0.4 else 12 if c >= 0.15 else 0)
            out.append(row)
        lit = [(x, y) for y in range(H) for x in range(W) if out[y][x]]
        for x, y in lit:                    # OM's dark outline, two pixels
            for yy in range(max(0, y - 2), min(H, y + 3)):
                for xx in range(max(0, x - 2), min(W, x + 3)):
                    if out[yy][xx] == 0:
                        out[yy][xx] = 7
        return out


def polar(r, deg):
    a = math.radians(deg)
    return CX + r * math.sin(a), CY - r * math.cos(a)


def split_icon():
    """Split toning: the 12-gon of the colours, the tint point out toward a colour, a small centre."""
    c = Canvas()
    c.poly([polar(17, 30 * i) for i in range(12)], 2.0)
    c.line(CX, CY, *polar(9, 300), 1.2)
    c.disc(*polar(9, 300), 3.6)
    c.disc(CX, CY, 1.6)
    return c.rows()


def rgb_icon():
    """RGB curves: a box with a centre grid line each way and an S-shaped curve with its two points."""
    c = Canvas()
    x0, y0, x1, y1 = CX - 16, CY - 16, CX + 16, CY + 16
    c.poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], 1.0)
    pts = []
    for i in range(33):
        t = i / 32
        y = t + 0.22 * math.sin(2 * math.pi * t)          # an S round the diagonal
        pts.append((x0 + 32 * t, y1 - 32 * min(1, max(0, y))))
    c.poly(pts, 2.2, closed=False)
    for t in (0.25, 0.75):
        y = t + 0.22 * math.sin(2 * math.pi * t)
        c.disc(x0 + 32 * t, y1 - 32 * y, 2.8)
    return c.rows()


def mix_icon():
    """Color Mix: the strength-0 circle and three spokes to handles, one out, one in, one turned."""
    c = Canvas()
    pts = [polar(14, a) for a in range(0, 360, 10)]
    c.poly(pts, 1.4)
    for deg, r, big in ((10, 19, 3.6), (120, 10, 2.6), (240, 15, 2.6)):
        x, y = polar(r, deg)
        c.line(CX, CY, x, y, 1.6)
        c.disc(x, y, big)
    return c.rows()


ICONS = {'split': split_icon, 'rgb': rgb_icon, 'mix': mix_icon}


def art(rows):
    return [''.join(CHARS[v] for v in row) for row in rows]


def main():
    out = {name: art(f()) for name, f in ICONS.items()}
    if '--show' in sys.argv:
        for name, rows in out.items():
            print(name)
            print('\n'.join(rows))
    else:
        print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
