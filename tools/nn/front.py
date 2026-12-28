"""The program in front of a detector: a Live View picture (Y Cb Y Cr, two bytes a pixel, any size) to the R G B 0 picture
the network reads.

The camera works out the geometry and writes the list and the tables (omkit3/ext/cadfind/front.h, which has the numbers of
the routines from `header()`); front_check.py runs that very C code with this program in fenykl's emulator.

A picture row comes from two source rows, one a quarter of a step above its place and one below. In a source row the two
Y of a pair are added, so that Y, Cb and Cr have one sample a pair; two neighbouring pairs are added, and each picture
pixel takes the sum nearest to it. So a pixel is the mean of 2 rows by 4 pixels, about the area it covers. Then full-range
BT.601:
    y8 = 8 Y, cb4 = 4 (Cb - 128), cr4 = 4 (Cr - 128)
    r8 = y8 + round(cr4 * CR_R / 2^13), g8 = y8 - round(cb4 * CB_G / 2^13) - round(cr4 * CR_G / 2^13),
    b8 = y8 + round(cb4 * CB_B / 2^13);  each / 8 rounded, kept in 0..255.     (round: half to even)"""
import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from fenykl.dsp import A, B, F1, F2, G, L0, L1, L2, L3, LOAD, NOP, O, OP, S0, S1, S2, S3, U, X0, X1, assemble, li, to

import routines as r
from kernel import Kernel, V, phys

SRC, DST = B[22], B[23]                      # the source picture's address and the network picture's
CR_R, CB_G, CR_G, CB_B = (round(2 * c * 8192) for c in (1.402, 0.344136, 0.714136, 1.772))
WIDTH = 512
ACROSS = WIDTH // 32
PLANE = 64                                   # vectors from one plane's samples to the next: 32 as they are, 32 with the
                                             # halves changed over
TERMS = 6
PARAM_BYTES = 16
CENTRE = F1[13]                               # 256: two rows of neutral Cb or Cr
SWAP = L3[13]                                # lanes 1, 0: a vector's halves changed over
COEFF = [F2[8 + i] for i in range(4)]
KEPT = (CENTRE, SWAP, *COEFF)                # what 'constants' sets, left alone by the loops


class Pass(Kernel):
    """One loop pass with every op as early as its inputs allow"""

    def op(self, unit, build, uses, out, lag, lo=0, store=False):
        t = max([lo] + [u.t + 1 for u in uses if isinstance(u, V) and u.t is not None])
        src = {'S0': S0, 'S1': S1, 'S2': S2, 'S3': S3}.get(unit)
        out = out if isinstance(out, (list, tuple)) else [out]
        return self.put(unit, build, t, t + 60, results=[(o, src, lag) for o in out], uses=uses, late=False, store=store)

    def lane_load(self, ptr, k, out, lo, hi):
        out = out if isinstance(out, (list, tuple)) else [out]
        return self.put('X0', lambda t: X0.load(phys(ptr), k=k(t) if callable(k) else k), lo, hi,
                        results=[(o, LOAD, 4) for o in out], uses=(ptr,), late=False)

    def lane_store(self, ptr, k, o):
        return self.put('X0', lambda t: X0.store(phys(ptr), k=k(t) & 0x7ff, o=phys(o)), o.t + 1, o.t + 60, uses=(o, ptr),
                        late=False, store=True)


def spread():
    """Two source rows to Y, Cb and Cr samples. Entry: passes (64 pixels), first row, second row, output (vectors).
    Output: plane by plane PLANE vectors apart, a vector of neighbours' sums, and 32 on the same with its halves changed"""
    count, pa, pb, dst = B[1], (B[2], A[31]), (B[3], A[30]), (B[4], A[29])
    carry = [U[12], U[13], U[14]]
    k = Pass(18, fixed=(*r.reserved(), *KEPT, count, *pa, *pb, *dst, *carry))
    loads, rows = [], []
    for i in range(4):
        a, b, s = V(L0), V(L0), V(L3)
        loads.append((k.lane_load(pa[1], lambda t, i=i: (i - 4 * ahead(t)) & 0x7ff, a, 2 * i, 2 * i + 9), 0))
        loads.append((k.lane_load(pb[1], lambda t, i=i: (i - 4 * behind(t)) & 0x7ff, b, 2 * i + 1, 2 * i + 9), 1))
        k.op('S0', lambda _, a=a, b=b: S0.add_ss(phys(a), phys(b)), (a, b), s, 1)
        rows.append(s)

    def unzip(odd, a, b, out):
        head = S3.unzip_odd if odd else S3.unzip_even
        k.op('S3', lambda _: head(phys(b), phys(a)), (a, b), out, 1)
        return out
    ys = [unzip(0, rows[2 * i], rows[2 * i + 1], V(L3)) for i in range(2)]
    cs = [unzip(1, rows[2 * i], rows[2 * i + 1], V(L3)) for i in range(2)]
    y0, y1 = unzip(0, *ys, V(L0)), unzip(1, *ys, V(L0))
    y, y_ = V(L3), V(L0)
    k.op('S0', lambda _: S0.add_ss(phys(y0), phys(y1)), (y0, y1), (y, y_), 1)
    planes = [(y, y_)]
    for odd in (0, 1):
        c, d, d_ = unzip(odd, *cs, V(L1)), V(L3), V(L0)
        k.op('S1', lambda _, c=c: S1.sub_t_ss(phys(c), CENTRE), (c,), (d, d_), 1)
        planes.append((d, d_))
    stores = []
    for p, (x, x_) in enumerate(planes):
        before, o, s, h = V(L0), V(O), V(L3), V(O)
        k.op('S3', lambda _, p=p, x=x: S3.shift_save_hi(phys(x), carry[p], 15), (x,), (before, carry[p]), 0)
        k.op('S0', lambda _, x_=x_, before=before: S0.add_ss(phys(x_), phys(before)), (x_, before), (o, s), 1)
        k.op('S3', lambda _, s=s: S3.blk16(SWAP, phys(s)), (s,), h, 1)
        for i, v in enumerate((o, h)):
            run = p * PLANE + i * 32
            stores.append(k.lane_store(dst[1], lambda t, run=run: run - back(t), v))
    ahead = r.pointer(k, pa, lambda b: X1.add_imm(b, 4), [t for t, q in loads if q == 0])
    behind = r.pointer(k, pb, lambda b: X1.add_imm(b, 4), [t for t, q in loads if q == 1])
    back = r.pointer(k, dst, lambda b: X1.add_imm(b, 1), stores)
    end = max(stores) + 1
    r.countdown(k, count, end)()
    clear = [S3.save_hi(r.ZERO_L3) | to(c, S3) for c in carry]
    return r.finish(k, r.params(count, pa, pb, dst) + clear, end, 5)


def pick():
    """The samples of ACROSS vectors of 32 pixels. Entry: samples' first vector, lane tables' first vector, output vector,
    list of places (local). A pixel vector is the sum of TERMS picks out of one vector each: a pick's lanes from a lane
    table, its vector from the list (16 bits, counted from the plane's first)"""
    base, tab, dst, places = B[2], (B[3], A[31]), (B[4], A[30]), (B[5], G[29])
    count = B[1]
    k = Pass(3 * TERMS + 3 * TERMS // 3 + 6, fixed=(*r.reserved(), *KEPT, count, base, *tab, *dst, *places))
    acc, loads, tabs, reads = [None] * 3, [], [], []
    for n in range(TERMS):
        lanes, at, off = V(L3), V(A), V(B)
        reads.append(k.put('OP', lambda t, n=n: OP.ldh(places[1], n - TERMS * word(t)), 4 * n, 4 * n + 9,
                           results=((off, OP, 3),), late=False))
        k.put('X1', lambda _, off=off: X1.add(base, phys(off)), off.t + 1, off.t + 20, results=((at, X1, 0),), uses=(off,),
              late=False)
        tabs.append(k.lane_load(tab[1], lambda t, n=n: (n - TERMS * ahead(t)) & 0x7ff, lanes, at.t - 3, at.t + 30))
        for p in range(3):
            v, got = V(L3), V(L0)
            k.lane_load(at, p * PLANE, v, at.t + 1, at.t + 30)
            k.op('S3', lambda _, v=v, lanes=lanes: S3.perm(phys(lanes), phys(v)), (v, lanes), got, 1)
            if acc[p] is None:
                acc[p] = got
                continue
            total = V(O if n == TERMS - 1 else L0)
            k.op('S0', lambda _, a=acc[p], got=got: S0.add_ss(phys(a), phys(got)), (acc[p], got), total, 1)
            acc[p] = total
    stores = [k.lane_store(dst[1], lambda t, p=p: p * ACROSS - back(t), acc[p]) for p in range(3)]
    ahead = r.pointer(k, tab, lambda b: X1.add_imm(b, TERMS), tabs)
    word = r.pointer(k, places, lambda b: X1.add_imm(b, 2 * TERMS), reads)
    back = r.pointer(k, dst, lambda b: X1.add_imm(b, 1), stores)
    end = max(stores) + 1
    r.countdown(k, count, end)()
    return r.finish(k, r.params(base, tab, dst, places) + [li(count, ACROSS)], end, 5)


def colour():
    """Samples to R G B 0 bytes. Entry: samples' first vector (Y, then Cb and Cr ACROSS vectors on each), output vector"""
    count, src, dst = B[1], (B[2], A[31]), (B[3], A[30])
    k = Pass(12, fixed=(*r.reserved(), *KEPT, count, *src, *dst))
    y, cb, cr = V(L0), V(L2), V(L2)
    loads = [k.lane_load(src[1], lambda t, p=p: (p * ACROSS - ahead(t)) & 0x7ff, v, p, p + 9) for p, v in enumerate((y, cb, cr))]

    def part(c, coeff):
        lo, hi, out = V(L1), V(L1), V(L0)
        k.put('S2', lambda _: S2.mul_t(phys(c), COEFF[coeff]), c.t + 1, c.t + 20,
              results=((lo, S2, 1), (hi, r.S2_HI, 1)), uses=(c,), late=False)
        k.op('S1', lambda _: S1.frnd_t_ss(phys(hi), phys(lo), r.SHIFT), (hi, lo), out, 1)
        return out

    def level(x8):
        x, out = V(L0), V(L1)
        k.op('S1', lambda _: S1.rnd_imm(phys(x8), 3), (x8,), x, 1)
        k.op('S0', lambda _: S0.clamp0_imm(phys(x), 255), (x,), out, 1)
        return out
    red, green, blue, half = V(L1), V(L1), V(L1), V(L0)
    a = part(cr, 0)
    k.op('S0', lambda _: S0.add_ss(phys(y), phys(a)), (y, a), red, 1)
    b = part(cb, 1)
    k.op('S0', lambda _: S0.sub_ss(phys(y), phys(b)), (y, b), half, 1)
    c = part(cr, 2)
    k.op('S0', lambda _: S0.sub_ss(phys(half), phys(c)), (half, c), green, 1)
    d = part(cb, 3)
    k.op('S0', lambda _: S0.add_ss(phys(y), phys(d)), (y, d), blue, 1)
    red, green = level(red), level(green)
    high, rg, b0, x = V(L1), V(L3), V(L3), V(L0)
    k.op('S1', lambda _: S1.shl_imm(phys(green), 8), (green,), high, 1)
    k.op('S1', lambda _: S1.or_(phys(red), phys(high)), (red, high), rg, 0)
    k.op('S1', lambda _: S1.rnd_imm(phys(blue), 3), (blue,), x, 1)
    k.op('S0', lambda _: S0.clamp0_imm(phys(x), 255), (x,), b0, 1)
    stores = []
    for i, head in enumerate((S3.zip_lo, S3.zip_hi)):
        o = V(O)
        k.op('S3', lambda _, head=head: head(phys(b0), phys(rg)), (b0, rg), o, 1)
        stores.append(k.lane_store(dst[1], lambda t, i=i: i - 2 * back(t), o))
    ahead = r.pointer(k, src, lambda b: X1.add_imm(b, 1), loads)
    back = r.pointer(k, dst, lambda b: X1.add_imm(b, 2), stores)
    end = max(stores) + 1
    r.countdown(k, count, end)()
    return r.finish(k, r.params(src, dst) + [li(count, ACROSS)], end, 3)


def constants():
    """Entry: nothing. What the loops above keep: the factors, their shift, and the lanes that change a vector's halves"""
    w = [li(COEFF[i], c) for i, c in enumerate((CR_R, CB_G, CR_G, CB_B))] + [li(r.SHIFT, 13), li(CENTRE, 256)]
    # lane number < 1: only the first two lanes count for blk16; 1, 0
    w += [S3.lane() | to(L1[0], S3), S1.xor_imm(L1[0], 1) | to(SWAP, S1)]
    return w + r.tail(1)


def program():
    p = r.Program(extra=(SRC, DST))
    p._add('src8', r.transfer('in8', SRC))
    p._add('dst16', r.transfer('out16', DST))
    p._add('constants', constants())
    for name, make in (('spread', spread), ('pick', pick), ('colour', colour)):
        p.routines[name] = make()
        p._add(name, p.routines[name].words)
    return p


ENTRIES = ('stop', 'goto', 'in16', 'local', 'src8', 'dst16', 'constants', 'spread', 'pick', 'colour')


def header(p):
    lines = ['/* Made by tools/nn/front.py: where the routines of FRONT.DSP start (words) */', '#ifndef FRONT_AT_H', '#define FRONT_AT_H',
             f'#define FRONT_WORDS {len(p.words)}u']
    lines += [f'#define FRONT_{n.upper()} {p.at[n]}u' for n in ENTRIES]
    lines += [f'#define FRONT_WAIT{n} {p.at["wait", n]}u' for n in range(1, 5)]
    return '\n'.join(lines + ['#endif', ''])


def image(p, est_us, name='FRONT'):
    words = p.assemble().words
    rows = b''.join(w.to_bytes() + bytes(24) for w in words)

    def head(crc):
        return struct.pack('<IHHI8HIII16sHHI', 0x444b4d4f, 1, 64, len(words), 64, 40, PARAM_BYTES, r.PARAM, 0, 0, 16, r.RESULT,
                           est_us, 1, crc, name.encode(), 1, 100, 0)
    return head(zlib.crc32(head(0) + rows)) + rows


# the exact model --------------------------------------------------------------------------------------------

def half_even(x, shift):
    q, rest, half = x >> shift, x & ((1 << shift) - 1), 1 << (shift - 1)
    return q + ((rest > half) | ((rest == half) & (q & 1 == 1)))


def model(rows_a, rows_b, pixels, source):
    """The picture (512 wide, R G B) from the rows' numbers (-1: black), each pixel's sample (a pair; -1: black) and the
    source bytes (rows, 2 x pixels)"""
    s = source.astype(np.int64)
    out = np.zeros((len(rows_a), WIDTH, 3), np.uint8)
    pixels = np.asarray(pixels)
    for i, (a, b) in enumerate(zip(rows_a, rows_b)):
        if a < 0:
            continue
        t = (s[a] + s[b]).reshape(-1, 4)
        planes = [t[:, 0] + t[:, 2], t[:, 1] - 256, t[:, 3] - 256]
        y, cb, cr = (np.where(pixels < 0, 0, (p + np.concatenate([[0], p[:-1]]))[pixels]) for p in planes)
        r8 = y + half_even(cr * CR_R, 13)
        g8 = y - half_even(cb * CB_G, 13) - half_even(cr * CR_G, 13)
        b8 = y + half_even(cb * CB_B, 13)
        out[i] = np.stack([np.clip(half_even(v, 3), 0, 255) for v in (r8, g8, b8)], axis=1)
    return out


if __name__ == '__main__':
    p = program()
    folder = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    if '--header' in sys.argv:
        sys.stdout.write(header(p))
    else:
        (folder / 'FRONT.DSP').write_bytes(image(p, 2500))
        print({n: (x.before, x.loop) for n, x in p.routines.items()}, len(p.words), 'words')
