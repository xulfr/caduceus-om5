#!/usr/bin/env python3
"""Make the film roll's font for the GPU renderer: firmware/om5ii/cardblock/c/roll_font.h.

    python3 tools/mkrollfont.py            write the header (DejaVu Sans Bold, narrowed)
    python3 tools/mkrollfont.py --check    compare with the committed header (exit 1 if they differ)

The film roll on the Picture Mode row (v0.3.0-dev13, cardblock/c/gpu_wheel.c draw_roll) writes the look's name, the
look's number and the INFO hint with the camera's OpenVG fill, so it needs glyph outlines. This reads the printable
ASCII glyphs (32..126) of DejaVu Sans Bold from a TrueType file, narrows them to 85 % (as DejaVu's own Condensed
faces do), flattens each quadratic curve into straight segments and stores the points as signed bytes in units of
1/EM of the em, y up (the renderer's OpenVG space). Contours keep TrueType's winding, so the renderer's non-zero fill
leaves the holes of "o", "e", "8" open.

DejaVu fonts: Bitstream Vera / DejaVu licence (free to use and embed; see https://dejavu-fonts.github.io/License.html).
Only outlines derived from the font are stored, not the font file. The font file is looked for at
/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf or given with --font."""
import argparse
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'firmware/om5ii/cardblock/c/roll_font.h'
FONT = Path('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf')
EM = 112                      # font units -> 1/EM of the em: descender about -27, cap height 82, widest advance ~100
NARROW = 0.85
STEPS = 3                     # straight segments per quadratic curve


class TTF:
    def __init__(self, data):
        self.d = data
        n = struct.unpack_from('>H', data, 4)[0]
        self.t = {}
        for i in range(n):
            tag, _, off, ln = struct.unpack_from('>4sIII', data, 12 + 16 * i)
            self.t[tag.decode()] = (off, ln)
        self.upm = struct.unpack_from('>H', data, self.t['head'][0] + 18)[0]
        self.long_loca = struct.unpack_from('>h', data, self.t['head'][0] + 50)[0] == 1
        self.nglyph = struct.unpack_from('>H', data, self.t['maxp'][0] + 4)[0]
        self.nhm = struct.unpack_from('>H', data, self.t['hhea'][0] + 34)[0]
        self.cmap = self._cmap()

    def _cmap(self):
        base = self.t['cmap'][0]
        n = struct.unpack_from('>H', self.d, base + 2)[0]
        for i in range(n):
            pid, eid, off = struct.unpack_from('>HHI', self.d, base + 4 + 8 * i)
            if (pid, eid) in ((3, 1), (0, 3)) and struct.unpack_from('>H', self.d, base + off)[0] == 4:
                return self._fmt4(base + off)
        sys.exit('no Unicode BMP cmap (format 4)')

    def _fmt4(self, at):
        seg = struct.unpack_from('>H', self.d, at + 6)[0] // 2
        ends = struct.unpack_from(f'>{seg}H', self.d, at + 14)
        starts = struct.unpack_from(f'>{seg}H', self.d, at + 16 + 2 * seg)
        deltas = struct.unpack_from(f'>{seg}h', self.d, at + 16 + 4 * seg)
        ro_at = at + 16 + 6 * seg
        ros = struct.unpack_from(f'>{seg}H', self.d, ro_at)
        out = {}
        for k in range(seg):
            for c in range(starts[k], ends[k] + 1):
                if c > 127:
                    break
                if ros[k] == 0:
                    g = (c + deltas[k]) & 0xffff
                else:
                    g = struct.unpack_from('>H', self.d, ro_at + 2 * k + ros[k] + 2 * (c - starts[k]))[0]
                    g = (g + deltas[k]) & 0xffff if g else 0
                out[c] = g
        return out

    def advance(self, g):
        at = self.t['hmtx'][0] + 4 * min(g, self.nhm - 1)
        return struct.unpack_from('>H', self.d, at)[0]

    def _loca(self, g):
        base = self.t['loca'][0]
        if self.long_loca:
            a, b = struct.unpack_from('>II', self.d, base + 4 * g)
        else:
            a, b = (2 * v for v in struct.unpack_from('>HH', self.d, base + 2 * g))
        return self.t['glyf'][0] + a, b - a

    def contours(self, g, dx=0, dy=0):
        at, ln = self._loca(g)
        if ln == 0:
            return []
        nc = struct.unpack_from('>h', self.d, at)[0]
        if nc < 0:
            return self._composite(at + 10, dx, dy)
        ends = struct.unpack_from(f'>{nc}H', self.d, at + 10)
        npts = ends[-1] + 1
        p = at + 10 + 2 * nc
        ilen = struct.unpack_from('>H', self.d, p)[0]
        p += 2 + ilen
        flags = []
        while len(flags) < npts:
            f = self.d[p]
            p += 1
            flags.append(f)
            if f & 8:
                r = self.d[p]
                p += 1
                flags += [f] * r
        xs, ys = [], []
        for coords, short, same in ((xs, 2, 16), (ys, 4, 32)):
            v = 0
            for f in flags:
                if f & short:
                    d = self.d[p]
                    p += 1
                    v += d if f & same else -d
                elif not f & same:
                    v += struct.unpack_from('>h', self.d, p)[0]
                    p += 2
                coords.append(v)
        out, s = [], 0
        for e in ends:
            out.append([(xs[i] + dx, ys[i] + dy, flags[i] & 1) for i in range(s, e + 1)])
            s = e + 1
        return out

    def _composite(self, p, dx, dy):
        out = []
        while True:
            fl, g = struct.unpack_from('>HH', self.d, p)
            p += 4
            if fl & 1:
                a1, a2 = struct.unpack_from('>hh', self.d, p)
                p += 4
            else:
                a1, a2 = struct.unpack_from('>bb', self.d, p)
                p += 2
            if not fl & 2:
                sys.exit('composite glyph with point matching: not supported')
            if fl & 8:
                p += 2
            elif fl & 0x40:
                p += 4
            elif fl & 0x80:
                p += 8
            if fl & 0x48 or fl & 0x80:
                sys.exit('scaled composite glyph: not supported')
            out += self.contours(g, dx + a1, dy + a2)
            if not fl & 0x20:
                return out


def flatten(contour):
    pts = list(contour)
    if not any(p[2] for p in pts):
        a, z = pts[0], pts[-1]
        pts.insert(0, ((a[0] + z[0]) / 2, (a[1] + z[1]) / 2, 1))
    k = next(i for i, p in enumerate(pts) if p[2])
    pts = pts[k:] + pts[:k]
    out = [pts[0][:2]]
    cur, j, m = pts[0], 1, len(pts)
    while j <= m:
        p = pts[j % m]
        if p[2]:
            out.append(p[:2])
            cur = p
            j += 1
            continue
        n = pts[(j + 1) % m]
        end = n if n[2] else ((p[0] + n[0]) / 2, (p[1] + n[1]) / 2, 1)
        for s in range(1, STEPS + 1):
            t = s / STEPS
            out.append(((1 - t) ** 2 * cur[0] + 2 * (1 - t) * t * p[0] + t * t * end[0],
                        (1 - t) ** 2 * cur[1] + 2 * (1 - t) * t * p[1] + t * t * end[1]))
        cur = end
        j += 2 if n[2] else 1
    if out[0] == out[-1]:
        out.pop()
    return out


def build(font):
    f = TTF(font.read_bytes())
    k = EM / f.upm
    data, offsets, advances = [], [], []
    for c in range(32, 127):
        g = f.cmap.get(c, 0)
        offsets.append(len(data))
        advances.append(round(f.advance(g) * k * NARROW))
        polys = []
        for cont in f.contours(g):
            poly, last = [], None
            for x, y in flatten(cont):
                q = (round(x * k * NARROW), round(y * k))
                if q != last:
                    poly.append(q)
                last = q
            if len(poly) > 1 and poly[0] == poly[-1]:
                poly.pop()
            if len(poly) >= 3:
                polys.append(poly)
        data.append(len(polys))
        for poly in polys:
            if len(poly) > 255:
                sys.exit(f'{chr(c)!r}: a contour of {len(poly)} points')
            data.append(len(poly))
            for x, y in poly:
                if not (-128 <= x <= 127 and -128 <= y <= 127):
                    sys.exit(f'{chr(c)!r}: point {x, y} outside a signed byte (lower EM)')
                data += [x & 0xff, y & 0xff]
    if len(data) > 0xffff:
        sys.exit('font data larger than 64 KiB')
    lines = ['/* GENERATED by tools/mkrollfont.py from DejaVu Sans Bold (Bitstream Vera / DejaVu licence), narrowed to',
             f' * {round(NARROW * 100)} %, curves flattened in {STEPS} segments. Do not edit: run the tool. Printable ASCII 32..126:',
             ' * rf_off[c - 32] indexes rf_data: a contour count, then per contour its point count and the points as',
             f' * signed (x, y) bytes, 1/{EM} of the em, y up, x from the glyph origin. rf_adv[c - 32]: the advance. */',
             f'#define RF_EM {EM}',
             f'#define RF_CAP {round(f_cap(f) * k)}                         /* the cap height of "H" in the same units */',
             'static const u16 rf_off[95] = {']
    for i in range(0, 95, 12):
        lines.append('    ' + ', '.join(str(v) for v in offsets[i:i + 12]) + ',')
    lines.append('};')
    lines.append('static const u8 rf_adv[95] = {')
    for i in range(0, 95, 19):
        lines.append('    ' + ', '.join(str(v) for v in advances[i:i + 19]) + ',')
    lines.append('};')
    lines.append(f'static const u8 rf_data[{len(data)}] = {{')
    for i in range(0, len(data), 20):
        lines.append('    ' + ', '.join(str(v) for v in data[i:i + 20]) + ',')
    lines.append('};')
    return '\n'.join(lines) + '\n'


def f_cap(f):
    return max(y for cont in f.contours(f.cmap[ord('H')]) for _, y, _ in cont)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--font', type=Path, default=FONT)
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    text = build(a.font)
    if a.check:
        if OUT.read_text() != text:
            sys.exit(f'{OUT.relative_to(ROOT)} differs from the font; run tools/mkrollfont.py')
        print('roll font up to date')
        return
    OUT.write_text(text)
    print(f'wrote {OUT.relative_to(ROOT)}')


if __name__ == '__main__':
    main()
