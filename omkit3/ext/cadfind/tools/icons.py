#!/usr/bin/env python3
"""The subjects' signs for the camera's own controls (icons.h): drawn here as shapes, 32 x 28, two bits a pixel (0 clear,
1..3 a third, two thirds, full). Nothing of the camera's is in them. Run from this folder: python3 tools/icons.py [preview.png]"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw
W, H, S = 32, 28, 16


def bird(d):
    d.poly([(1, 8.5), (5, 6.6), (6.5, 4.4), (9, 3.4), (11.6, 4.2), (13, 6.6), (14, 9.4), (18, 11), (31, 19), (25.5, 19.4),
            (28, 23), (21, 20.6), (15.5, 21.4), (10.5, 19.6), (7, 16), (6, 11.4), (5.2, 9.2)])
    d.line([(14.6, 20.6), (14.6, 26)], 1.5)
    d.line([(18, 20.6), (18, 26)], 1.5)
    d.line([(12, 26), (20.5, 26)], 1.5)
    d.dot(8.7, 7, 1.15, 0)
    d.line([(12, 13), (16, 16.2), (22, 17.2)], 1.3, 0)


def dog(d):
    d.poly([(6, 3), (11, 6.6), (21, 6.6), (26, 3), (28, 13), (26, 20), (21, 25.6), (11, 25.6), (6, 20), (4, 13)])
    d.dot(11.6, 13.6, 1.7, 0)
    d.dot(20.4, 13.6, 1.7, 0)
    d.poly([(13.4, 18), (18.6, 18), (16, 20.8)], 0)
    d.line([(16, 20), (16, 23)], 1.2, 0)


def motor(d):
    d.poly([(1, 18), (2, 13.4), (8, 12), (12, 7), (22, 7), (27, 12.4), (31, 14), (31, 20), (1, 20)])
    d.poly([(10.8, 12), (13.2, 9), (16, 9), (16, 12)], 0)
    d.poly([(17.8, 9), (21, 9), (24, 12), (17.8, 12)], 0)
    for x in (8, 24):
        d.dot(x, 20, 4.7, 0)
        d.dot(x, 20, 3.6, 1)
        d.dot(x, 20, 1.3, 0)


def plane(d):
    d.poly([(16, 1), (17.8, 3.4), (18.2, 10), (31, 17), (31, 19.8), (18.2, 16.4), (17.7, 22.4), (22, 25.2), (22, 27), (16, 25.6),
            (10, 27), (10, 25.2), (14.3, 22.4), (13.8, 16.4), (1, 19.8), (1, 17), (13.8, 10), (14.2, 3.4)])


def train(d):
    d.poly([(7, 4), (9, 2), (23, 2), (25, 4), (25, 19), (22.4, 21.6), (9.6, 21.6), (7, 19)])
    d.poly([(9.6, 6), (22.4, 6), (22.4, 12.4), (9.6, 12.4)], 0)
    d.dot(11.6, 17, 1.6, 0)
    d.dot(20.4, 17, 1.6, 0)
    d.line([(10.6, 21), (6.6, 27)], 1.8)
    d.line([(21.4, 21), (25.4, 27)], 1.8)
    d.line([(9, 24.4), (23, 24.4)], 1.5)


def subject(d):                             # any other: a frame round something
    for x, a in ((2, 1), (30, -1)):
        for y, b in ((2, 1), (26, -1)):
            d.line([(x, y + 7 * b), (x, y), (x + 7 * a, y)], 2.2)
    d.dot(16, 11, 3.9)
    d.poly([(8.6, 22.4), (9.6, 18.4), (13, 16.2), (19, 16.2), (22.4, 18.4), (23.4, 22.4)])


def corners(d):
    for x, a in ((2, 1), (30, -1)):
        for y, b in ((2, 1), (26, -1)):
            d.line([(x, y + 6 * b), (x, y), (x + 6 * a, y)], 2.2)


class Draw:
    def __init__(self):
        self.im = Image.new('L', (W * S, H * S))
        self.d = ImageDraw.Draw(self.im)

    def poly(self, p, on=1):
        self.d.polygon([(x * S, y * S) for x, y in p], fill=255 * on)

    def dot(self, x, y, r, on=1):
        self.d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=255 * on)

    def line(self, p, w, on=1):
        self.d.line([(x * S, y * S) for x, y in p], fill=255 * on, width=int(w * S), joint='curve')
        for x, y in p:
            self.dot(x, y, w / 2, on)


def framed(f):                              # a subject at 0.72 in a frame's corners
    d, part = Draw(), Draw()
    corners(d)
    f(part)
    w, h = int(W * S * 0.72), int(H * S * 0.72)
    small = part.im.resize((w, h), Image.BOX)
    d.im.paste(small, ((W * S - w) // 2, (H * S - h) // 2), small)
    return d


def main():
    out, pics = [], []
    kinds = (subject, motor, plane, train, bird, dog)       # in the order of the values of 1712 (panel.h)
    for i, f in enumerate(kinds + kinds[1:]):
        d = Draw()
        if i < len(kinds):
            f(d)
        else:
            d = framed(f)
        im = d.im.resize((W, H), Image.BOX)
        px = [(v * 3 + 127) // 255 for v in im.tobytes()]
        rows = []
        for y in range(H):
            q = px[y * W:y * W + W]
            rows += [sum(q[x + k] << 2 * k for k in range(4)) for x in range(0, W, 4)]
        out.append('    {' + ',\n     '.join(', '.join(f'0x{v:02x}' for v in rows[i:i + 16]) for i in range(0, len(rows), 16)) +
                   f'}},   /* {f.__name__} */')
        pics.append(Image.frombytes('L', (W, H), bytes(v * 85 for v in px)))
    Path(__file__).resolve().parent.parent.joinpath('icons.h').write_text(
        '/* Made by tools/icons.py: the subjects\' signs, 32 x 28, two bits a pixel, the first pixel lowest */\n'
        f'#define ICON_W {W}u\n#define ICON_H_ {H}u\n#define ICONS {len(kinds)}u\n'
        'static const u8 icons[ICONS][ICON_W * ICON_H_ / 4] = {\n' + '\n'.join(out[:len(kinds)]) + '\n};\n'
        "/* The same but the first, smaller and in a frame's corners: the shooting screen's */\n"
        'static const u8 signs_framed[ICONS - 1][ICON_W * ICON_H_ / 4] = {\n' + '\n'.join(out[len(kinds):]) + '\n};\n')
    if len(sys.argv) > 1:
        im = Image.new('L', (len(pics) * 40, 36))
        for i, p in enumerate(pics):
            im.paste(p, (4 + 40 * i, 4))
        im.resize((im.width * 5, im.height * 5), Image.NEAREST).save(sys.argv[1])


main()
