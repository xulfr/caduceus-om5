"""The detector's layer routines for the image engine, and the sequencer that runs them from a list.

Encoding: fenykl's description of the instruction word (branch feat-dsp of github.com/atx/fenykl, MIT). Method: nsud-dev's
public notes (docs/features/nn-engine-program.md, CC BY 4.0). The code here is our own.

The arithmetic of every layer (DECISIONS D170), all int16:
    sum = bias;  for each input: sum = sat16(sum + round_half_even(w * x / 2^shift))
    out = max(sum, sum >> leak)                     leak 3: a leaky ReLU of slope 1/8; leak 0: no activation

One job runs a list of entries from local memory. An entry starts with the word index of its routine; the routine reads
the rest, does its work and goes to the next entry. All planning (rows, buffers, transfers, waits) is done on the
computer by compile.py; the engine only follows the list."""
import struct
import zlib
from dataclasses import dataclass

from fenykl.dsp import (A, B, F0, F1, F2, G, L0, L1, L2, L3, LOAD, NOP, O, OP, R, S0, S1, S2, S3, S2_HI, U, X0, X1, Label,
                        assemble, li, to)

from kernel import Kernel, V, phys

# B0 holds 1 in every program known to run on the camera, set in its first word and left alone: the stream engine takes a value or a wait
# only then, and drops it without a sign otherwise (D279). A0 and G0 are set in the same place (the ends of the lane and the local
# memory). `start` does all three, and nothing of ours writes them again (kernel.py, encoding_check.py)
LP = G[28]                                   # the list pointer, a byte address in local memory
NEXT = G[30]
BASE = B[31]                                 # the blob's address in main memory
MARK, CHUNKS = G[27], G[26]                  # the address of the trail (MARKS), the list's chunks begun
LAST = B[15]                                 # the value handed to the stream engine last: what a wait has to name (D274)
SHIFT, LEAK = F1[15], F1[14]
ZERO_U, ZERO_L3, HALF_L3 = U[15], L3[15], L3[14]
PARAM = 0x1600                               # local memory: the job's parameters (address of the blob, list, its first bytes)
WEIGHTS, WEIGHTS_SIZE = 0x0000, 0x1400
LIST, LIST_CHUNK = 0x1400, 0x400             # two chunks
RESULT = 0x1f00
MARKS = RESULT + 4                           # the trail: the entry begun last (its local address), the list's chunks begun
STREAM, LANE_TOP, LOCAL_TOP = 1, 0x400, 0x2000          # B0, A0 and G0 of every program
DONE = 0x4e4e4f4b
EARLY = 0x4e4e4557                           # the result when the list was not there after the first wait (`early`)
# constants of the transfers, set once
K = {0: B[24], 1: B[25], 0x20: B[26], 8: B[27], 16: B[28], 2: B[29], 4: B[30]}
KEYS = {'in16': (0x20, 0x00), 'out16': (0x60, 0x46), 'local': (0xa0, 0x80), 'in8': (0xe0, 0xc0)}
KEY_REGS = {'in16': (K[0x20], K[0]), 'out16': (B[16], B[17]), 'local': (B[18], B[19]), 'in8': (B[20], B[21])}
GAP = 4


def tail(size):
    """Go to the next entry; this one has `size` words. Nothing but the load uses the ALU bus in the first three words:
    loads the loop began too much of are still arriving there"""
    return [OP.ldw(LP, size), NOP, NOP, to(NEXT, OP), OP.ret(NEXT, rr=R[0]), OP.add_imm(LP, 4 * size) | to(LP, OP),
            OP.mov(LP) | to(R[1], OP), OP.stw(MARK, 0, rr=R[1]), NOP]      # the trail, for a run that does not end


def params(*dsts, first=1):
    """Read the entry's words from `first` on into registers (None: skip)"""
    n = len(dsts)
    out = [NOP] * (n + 3)
    for i, d in enumerate(dsts):
        if d is None:
            continue
        out[i] = out[i] | OP.ldw(LP, first + i)
        for r in d if isinstance(d, tuple) else (d,):
            out[i + 3] = out[i + 3] | to(r, OP)
    return out


# transfers --------------------------------------------------------------------------------------------------

def transfer(kind, base=BASE):
    """Entry: vectors (or local words), 16-byte lines, main-memory offset from `base`, lane or local byte address"""
    block, key = KEY_REGS[kind]
    lane, store = kind != 'local', kind == 'out16'
    n, lines, at = B[1], B[2], B[3]          # at: the entry's main-memory offset
    dram, mem = (LAST, B[4]) if store else (B[3], LAST)
    unit, fmt = {'in16': (K[0x20], K[8]), 'out16': (K[0x20], K[8]), 'local': (K[4], K[16]), 'in8': (K[0x20], K[16])}[kind]
    regs = [block, K[1] if lane else K[2], K[0], unit, n, K[0], fmt, lines, K[1]]
    regs += [key, mem, dram] if store else [key, dram, mem]
    assert regs[-1] is LAST
    w = params(n, lines, at, mem)
    w += [X1.add(at, base) | to(dram, X1)]
    return w + [X1.hand(r) for r in regs] + tail(5)     # one after another, as the camera has run them (D278)


def wait():
    """Until the oldest transfer is over. It names the register handed last, as the waits of the camera's own programs and of
    OMKit's do. The idle register in its place was the one thing our transfers had that none of those has, and on the OM-5
    Mark II the program did not end (D274); nsud-dev's E-M5 Mark III did not wait with a wrong one either. fenykl's emulator
    does not read the field, so encoding_check.py looks at it"""
    return X1.wait(b=LAST)


def waits(n):
    return [wait()] * n + tail(1)


def reserved():
    """What every loop leaves alone"""
    return (G[1], SHIFT, LEAK, LP, NEXT, MARK, CHUNKS, BASE, LAST, ZERO_U, ZERO_L3, HALF_L3, *K.values(), *(r for p in KEY_REGS.values() for r in p))


def term(k, m, x, w, before, after):
    """One product of 32 lanes, its multiply in word m: rounded and added to a sum that is read in m + 4 and written at
    the end of m + 5; so two sums can take turns"""
    lo, hi, r = V(L1), V(L1), V(L0)
    k.put('S2', lambda _: S2.mul_t(phys(x), phys(w)), m, results=((lo, S2, 1), (hi, S2_HI, 1)), uses=(x, w))
    k.put('S1', lambda _: S1.frnd_t_ss(phys(hi), phys(lo), SHIFT), m + 2, results=((r, S1, 1),), uses=(lo, hi))
    k.put('S0', lambda _: S0.add_ss(phys(before), phys(r)), m + 4, results=[(a, S0, 1) for a in after], uses=(before, r))


def activate(k, t, acc0, acc1, out):
    """out = max(sum, sum >> LEAK), begun in word t (the sum's last add was in t - 2), in the store file at the end of
    t + 3"""
    s = V(L0)
    k.put('S1', lambda _: S1.sar_t(phys(acc1), LEAK), t, results=((s, S1, 1),), uses=(acc1,))
    k.put('S0', lambda _: S0.max(phys(acc0), phys(s)), t + 2, results=((out, S0, 1),), uses=(acc0, s))


def pointer(k, regs, step, reads):
    """A pointer that steps once a pass, kept in all of `regs`; `step(b)` computes it. `reads`: the words it is read in, all
    placed. Gives word -> how many steps too far the pointer is there, for the offset to take back"""
    t = k.put('X1', lambda _: step(regs[0]), min(reads), min(reads) + k.length - 1, results=[(r, X1, 0) for r in regs],
              late=False)
    return lambda word: (word - t - 1) // k.length + 1


def countdown(k, count, end):
    """The loop's branch five words before the window's end, and its counter"""
    cnt = V(G)
    k.put('OP', lambda _: OP.bnz(phys(cnt), 'LOOP', rr=R[0]), end - 5, uses=(cnt,))
    return lambda: k.put('X1', lambda _: X1.sub_imm(count, 1), end - k.length, end - 6,
                         results=((count, X1, 0), (cnt, X1, 0)))


def finish(k, setup, end, size):
    lead, loop = k.words(end)
    loop[0] = Label('LOOP') | loop[0]
    return Routine(setup + lead + loop + tail(size), len(loop), len(setup) + len(lead))


@dataclass
class Routine:
    words: list
    loop: int                                # words a pass
    before: int                              # words before the first pass


# 1 x 1 ------------------------------------------------------------------------------------------------------

def pointwise(channels, stride, pair):
    """Sums over `channels` input vectors, `stride` vectors apart. pair 'vectors': a pass is two vectors of one output
    channel; 'outputs': one vector of two output channels (maps one vector wide).

    Entry: passes, table (local), weights (local), output offset, shift, leak.
    Table, one row of 16-bit values a pass, then around: in, out (vectors; the second of the pair is the next one), table
    step, weight step (bytes), output step (vectors). Weights: 'vectors': bias, w...; 'outputs': bias0, bias1, then w0, w1
    a channel."""
    two = pair == 'outputs'
    c2 = 2 * channels
    length = c2 + (12 if two else GAP)
    count, st, sw, sq = B[8], B[9], B[10], B[11]
    k = Kernel(length, fixed=(*reserved(), count, st, sw, sq))
    m0 = 0                                   # the word of the first multiply
    end = m0 + c2 + 10
    close = countdown(k, count, end)
    x = [V(L2) for _ in range(channels if two else c2)]
    w = [V(F2) for _ in range(c2 if two else channels)]
    bias = [V(L0) for _ in range(2 if two else 1)]
    acc0, acc1 = [V(L0), V(L0)], [V(L1), V(L1)]
    out = [V(O), V(O)]
    for i in range(c2):
        c, j = divmod(i, 2)
        term(k, m0 + i, *((x[c], w[i]) if two else (x[i], w[c])), bias[j if two else 0] if c == 0 else acc0[j],
             [acc0[j]] + ([acc1[j]] if c == channels - 1 else []))
    for j in range(2):
        activate(k, m0 + c2 + 4 + j, acc0[j], acc1[j], out[j])
    at = V(A)
    for j in range(2):
        k.put('X0', lambda _, j=j: X0.store(phys(at), k=j, o=phys(out[j])), m0 + c2 + 8 + j, uses=(at, out[j]), store=True)
    for j, b in reversed(list(enumerate(bias))):
        s = V(F0)
        t = k.put('S0', lambda _, s=s: S0.mov_r(phys(s)), m0 - 12, b.first - 1, results=((b, S0, 0),), uses=(s,))
        s.use(t)
        b.src = s
    # weights: each as late as it can be
    vw = [V(G), V(G)]
    half = c2 // 2 if two else channels // 2
    head = 2 if two else 1

    def weight(i, dst):
        g = vw[1] if i >= half + head else vw[0]
        k.put('OP', lambda _, g=g: OP.ldh(phys(g), i), m0 - 40, dst.first - 4, results=((dst, OP, 3),), uses=(g,))
    for i in reversed(range(len(w))):
        weight(head + i, w[i])
    for j in reversed(range(len(bias))):
        weight(j, bias[j].src)
    # loads: after the stores have their words, each as late as it can be
    p = V(A)
    for i in reversed(range(len(x))):
        c, j = (i, 0) if two else divmod(i, 2)
        k.put('X0', lambda _, c=c, j=j: X0.load(phys(p), k=c * stride + j), m0 - 40, x[i].first - 5,
              results=((x[i], LOAD, 4),), uses=(p,))
    # state for the next pass: each read before its update, and updated before the next pass reads it
    tp = [V(G), V(G)]
    q, dt, dw, dq = V(B), V(B), V(B), V(B)

    def row(i, dst, hi, g):
        k.put('OP', lambda _: OP.ldh(phys(g), i), m0 - 80, hi - 3, results=((dst, OP, 3),), uses=(g,))
    late = m0 + c2 + 9
    qo_t = k.put('X1', lambda _: X1.add(sq, phys(q)), m0, at.first - 1, results=((at, X1, 0),), uses=(q,))
    tw = [k.put('X1', lambda _, g=g: X1.mov(sw), m0 - 60, g.first - 1, results=((g, X1, 0),)) for g in vw]
    tsq = k.put('X1', lambda _: X1.add(sq, phys(dq)), qo_t + 1, late, results=((sq, X1, 0),), uses=(dq,))
    tsw = k.put('X1', lambda _: X1.add(sw, phys(dw)), tw[1] + 1, min(late, tw[0] + length - 1), results=((sw, X1, 0),), uses=(dw,))
    row(0, p, p.first - 1, tp[0])
    t0 = k.put('X1', lambda _: X1.mov(st), m0 - 90, tp[0].first - 1, results=((tp[0], X1, 0),))
    tst = k.put('X1', lambda _: X1.add(st, phys(dt)), t0 + length // 2, min(late, t0 + length - 1), results=((st, X1, 0),), uses=(dt,))
    row(2, dt, tst - 1, tp[1])
    row(1, q, qo_t - 1, tp[1])
    row(3, dw, tsw - 1, tp[1])
    row(4, dq, tsq - 1, tp[1])
    k.put('X1', lambda _: X1.mov(st), max(t0, tst - length) + 1, min(tp[1].first, tst) - 1, results=((tp[1], X1, 0),))
    close()
    return finish(k, params(count, st, sw, sq, SHIFT, LEAK), end, 7)


# depthwise 3 x 3 --------------------------------------------------------------------------------------------

ZERO_BEFORE = 2                              # a pointer to a row of zeros may be read this many steps early


def depthwise(step, across, rows, half=False):
    """One output band of `rows` rows, `across` vectors wide, a channel a pass; `step` 1 or 2. `half`: the output is 16
    pixels wide: at step 1 lanes 16..31 of the input are masked, at step 2 the input is one vector wide.

    Entry: channels, weights (local), shift, leak, then per input row its first vector and its step a channel (0 for a
    row of zeros), then per output row its first vector. Weights a channel: bias, w[3][3], 16-bit."""
    nin = rows + 2 if step == 1 else 2 * rows + 1
    wide = across * step if not (half and step == 2) else 1
    outs = [(r, x) for r in range(rows) for x in range(across)]
    assert len(outs) % 2 == 0 and nin <= 5 and rows <= 2
    pairs = [outs[i:i + 2] for i in range(0, len(outs), 2)]
    seg = 18 + GAP
    count, wp = B[1], (B[2], G[29])
    rp, rs = [(B[3 + i], A[30 - i]) for i in range(nin)], [B[8 + i] for i in range(nin)]
    op = [(B[13 + i], A[25 - i]) for i in range(rows)]
    k = Kernel(seg * len(pairs), fixed=(*reserved(), count, *rs, *wp, *(r for p in rp + op for r in p)))
    end = seg * (len(pairs) - 1) + 28
    close = countdown(k, count, end)
    weights, bias, bias_s = [V(F2) for _ in range(9)], V(L0), V(F0)
    val = {}                                 # (column of the tap, input row, x): the vector multiplied

    steps = {}
    stores = []
    for n, pair in enumerate(pairs):
        m0 = seg * n
        acc0, acc1, out = [V(L0), V(L0)], [V(L1), V(L1)], [V(O), V(O)]
        for i in range(18):
            tap, j = divmod(i, 2)
            r, x = pair[j]
            v = val.setdefault((tap % 3, r * step + tap // 3, x), V(L2))
            term(k, m0 + i, v, weights[tap], bias if tap == 0 else acc0[j], [acc0[j]] + ([acc1[j]] if tap == 8 else []))
        for j, (r, x) in enumerate(pair):
            activate(k, m0 + 22 + j, acc0[j], acc1[j], out[j])
            stores.append(k.put('X0', lambda t, r=r, x=x, o=out[j]: X0.store(
                op[r][1], k=(x - across * steps['o', r](t)) & 0x7ff, o=phys(o)), m0 + 26 + j, uses=(out[j],), store=True))
            stores[-1] = (stores[-1], r)
    raw, save_hi, save_lo, odd = {}, {}, {}, {}

    def s3(build, hi, results, uses):
        return k.put('S3', build, hi - 70, hi, results=results, uses=uses)

    def left(src, r, x):
        """lane - 1; keeps the row's last lanes for the vector after it"""
        v, u, keep = val[0, r, x], ZERO_U if x == 0 else save_hi.setdefault((r, x), V(U)), save_hi.get((r, x + 1))
        hi = min(v.first, keep.first) - 1 if keep else v.first - 1
        head = S3.shift_save_hi if keep else S3.shift
        s3(lambda _: head(phys(src), phys(u), 15), hi, [(v, S3, 0)] + ([(keep, S3, 0)] if keep else []), (src, u))
    rows_x = sorted(((r, x) for c, r, x in val if c == 0), key=lambda i: (-i[1], -val[0, *i].first))
    if step == 1:
        for r, x in rows_x:
            src = raw.setdefault((r, x), V(L3))
            v, u = val[2, r, x], ZERO_U if x == across - 1 else save_lo.setdefault((r, x + 1), V(U))
            s3(lambda _, src=src, u=u: S3.shift(phys(src), phys(u), 1), v.first - 1, ((v, S3, 0),), (src, u))
        for r, x in rows_x:
            left(raw[r, x], r, x)
        for (r, x), u in save_lo.items():
            s3(lambda _, src=raw[r, x]: S3.save_lo(phys(src)), u.first - 1, ((u, S3, 0),), (raw[r, x],))
        loads = []
        for (r, x), v in raw.items():
            c = val[1, r, x]
            if half:
                m = V(L3)
                s3(lambda _, m=m: S3.blk16(HALF_L3, phys(m)), min(c.first, v.first) - 2, ((c, S3, 1), (v, S3, 1)), (m,))
                c, v = m, m
            loads.append((r, x, {c, v}))
    else:
        for r, x in rows_x:
            left(odd.setdefault((r, x), V(L3)), r, x)
        for r, x in rows_x:
            lo = raw.setdefault((r, 2 * x), V(L3))
            hi = ZERO_L3 if half else raw.setdefault((r, 2 * x + 1), V(L3))
            e, d, o = val[1, r, x], val[2, r, x], odd[r, x]
            s3(lambda _, lo=lo, hi=hi: S3.unzip_even(phys(hi), phys(lo)), e.first - 2, ((e, S3, 1),), (lo, hi))
            s3(lambda _, lo=lo, hi=hi: S3.unzip_odd(phys(hi), phys(lo)), min(d.first, o.first) - 2,
               ((d, S3, 1), (o, S3, 1)), (lo, hi))
        loads = [(r, x, {v}) for (r, x), v in raw.items()]
    reads = {}
    for r, x, dst in sorted(loads, key=lambda i: -min(v.first for v in i[2])):
        hi = min(v.first for v in dst) - 5
        t = k.put('X0', lambda t, r=r, x=x: X0.load(rp[r][1], k=(x - wide * steps['i', r](t)) & 0x7ff), hi - 70, hi,
                  results=[(v, LOAD, 4) for v in dst])
        reads.setdefault(r, []).append(t)
    k.put('S0', lambda _: S0.mov_r(phys(bias_s)), bias.first - 40, bias.first - 1, results=((bias, S0, 0),), uses=(bias_s,))
    ws = []
    for i, v in reversed(list(enumerate([bias_s, *weights]))):
        ws.append(k.put('OP', lambda t, i=i: OP.ldh(wp[1], i - 10 * steps['w'](t)), v.first - 60, v.first - 4,
                        results=((v, OP, 3),)))
    steps['w'] = pointer(k, wp, lambda b: X1.add_imm(b, 20), ws)
    for r in range(nin):
        steps['i', r] = pointer(k, rp[r], lambda b, r=r: X1.add(b, rs[r]), reads[r])
    for r in range(rows):
        steps['o', r] = pointer(k, op[r], lambda b: X1.add_imm(b, across), [t for t, q in stores if q == r])
    close()
    entry = [count, wp, SHIFT, LEAK, *(x for p in zip(rp, rs) for x in p), *op]
    return finish(k, params(*entry), end, 1 + len(entry))


# the picture and the first layer ----------------------------------------------------------------------------

def split_rgb0(width):
    """One picture row of R G B 0 bytes (8 pixels a vector, as loaded) to the nine vectors a 3 x 3 kernel of step 2 needs
    for every 32 output pixels: for R, G, B the even pixels' left neighbours, the even pixels, the odd pixels; `out`
    vectors: 9 runs of width / 64.

    Entry: input vector, output vector."""
    across = width // 64
    count, src, dst = B[1], (B[2], A[28]), (B[3], A[30])
    carry = [U[12], U[13], U[14]]
    k = Kernel(26, fixed=(*reserved(), count, *src, *dst, *carry))
    byte = [V(L3) for _ in range(8)]
    for i, v in enumerate(byte):
        k.put('X0', lambda t, i=i: X0.load(src[1], k=(i - 8 * ahead(t)) & 0x7ff), i, results=((v, LOAD, 4),))

    def unzip(odd, a, b, *dst):
        t = max(a.t, b.t) + 1
        head = S3.unzip_odd if odd else S3.unzip_even
        k.put('S3', lambda _: head(phys(b), phys(a)), t, t + 30, results=[(d, S3, 1) for d in dst], uses=(a, b), late=False)
        return dst[0]
    rb = [unzip(0, byte[2 * i], byte[2 * i + 1], V(L3)) for i in range(4)]
    g0 = [unzip(1, byte[2 * i], byte[2 * i + 1], V(L3)) for i in range(4)]
    planes = [[unzip(h, s[0], s[1], V(L3)), unzip(h, s[2], s[3], V(L3))] for s, h in ((rb, 0), (g0, 0), (rb, 1))]
    stores = []
    for p, (a, b) in enumerate(planes):
        even, oe, oo, left, ol = V(O), V(O), V(L3), V(O), None
        unzip(0, a, b, even)
        unzip(1, a, b, oo, oe)
        t = oo.t + 1
        k.put('S3', lambda _, p=p, oo=oo: S3.shift_save_hi(phys(oo), carry[p], 15), t, t + 30,
              results=((left, S3, 0), (carry[p], S3, 0)), uses=(oo,), late=False)
        for i, o in enumerate((left, even, oe)):
            run = (3 * p + i) * across
            stores.append(k.put('X0', lambda t, run=run, o=o: X0.store(dst[1], k=(run - back(t)) & 0x7ff, o=phys(o)),
                                o.t + 1, o.t + 40, uses=(o,), late=False, store=True))
    ahead = pointer(k, src, lambda b: X1.add_imm(b, 8), range(8))
    back = pointer(k, dst, lambda b: X1.add_imm(b, 1), stores)
    end = max(stores) + 1
    countdown(k, count, end)()
    clear = [li(count, across), *[S3.save_hi(ZERO_L3) | to(c, S3) for c in carry]]
    return finish(k, params(src, dst) + clear, end, 3)


def upsample(half):
    """Every pixel twice along the row. half: a map 16 wide in, 32 out (one vector to one); else 32 to 64 (one to two).

    Entry: vectors, input vector, output vector."""
    count, src, dst = B[1], (B[2], A[28]), (B[3], A[30])
    n = 4
    outs = n if half else 2 * n
    k = Kernel(n + outs, fixed=(*reserved(), count, *src, *dst))
    loads, stores = [], []
    for i in range(n):
        v = V(L3)
        loads.append(k.put('X0', lambda t, i=i: X0.load(src[1], k=(i - n * ahead(t)) & 0x7ff), i, i + 9,
                           results=((v, LOAD, 4),), late=False))
        for h in range(1 if half else 2):
            o, head = V(O), S3.zip_hi if h else S3.zip_lo
            k.put('S3', lambda _, v=v, head=head: head(phys(v), phys(v)), v.t + 1, v.t + 20, results=((o, S3, 1),),
                  uses=(v,), late=False)
            at = i if half else 2 * i + h
            stores.append(k.put('X0', lambda t, at=at, o=o: X0.store(dst[1], k=(at - outs * back(t)) & 0x7ff, o=phys(o)),
                                o.t + 1, o.t + 20, uses=(o,), late=False, store=True))
    ahead = pointer(k, src, lambda b: X1.add_imm(b, n), loads)
    back = pointer(k, dst, lambda b: X1.add_imm(b, outs), stores)
    end = max(stores) + 1
    countdown(k, count, end)()
    return finish(k, params(count, src, dst), end, 4)


# the program ------------------------------------------------------------------------------------------------

def preamble():
    """The first ten words of every program: the camera's own and OMKit's, 34 looked at, all have these"""
    first = OP.jump(10, rr=R[4]) | X0.mov_imm_u(LANE_TOP) | to(A[0], X0) | X1.mov_imm(STREAM) | to(B[0], X1)
    return [first, li(G[1], 5), li(G[0], LOCAL_TOP), NOP, NOP, OP.halt(), NOP, NOP, NOP, NOP]


def start(extra=()):
    """The frame every program of the engine has (word 5 stops), then the constants and the list's first chunk.
    `extra`: registers for parameters after the first two"""
    w = preamble()
    w += [li(LP, PARAM - 4)] + [li(r, v) for v, r in K.items()]
    w += [li(r, v) for name in KEYS for r, v in zip(KEY_REGS[name], KEYS[name]) if r not in K.values()]
    w += [li(MARK, MARKS), li(CHUNKS, 1), OP.mov(CHUNKS) | to(R[1], OP), OP.stw(MARK, 1, rr=R[1])]
    w += params(BASE, B[3], *extra)
    w += [S3.zero(), to(ZERO_L3, S3), S3.save_hi(ZERO_L3) | to(ZERO_U, S3), S3.lane() | to(L1[0], S3), S1.shl_imm(L1[0], 1),
          to(HALF_L3, S1)]
    w += first_chunk() + [li(LP, LIST)]
    return w + [OP.ldw(LP, 0), NOP, NOP, to(NEXT, OP), OP.ret(NEXT, rr=R[0]), NOP, NOP, NOP, NOP]


def first_chunk():
    """The list's first chunk from BASE + B3, waited for. Every register is set in a word that does nothing else, and the values are
    handed one after another: the form of the transfers that a camera has run (PROBE.DSP's `wait`). Written shorter, with
    the lane constants beside and the address worked out between two hands, the chunk was not there after the wait (D278)"""
    w = [li(B[1], LIST_CHUNK // 4), li(B[2], LIST_CHUNK // 16), li(LAST, LIST), X1.add(B[3], BASE) | to(B[3], X1)]
    return w + transfer('local')[8:-9] + [wait()]


def stop(word=DONE):
    """Entry: nothing. Leaves `word` at RESULT and ends the job"""
    return [li(G[2], word & 0xffff), OP.orhi(G[2], word >> 16) | to(G[2], OP), OP.mov(G[2]) | to(R[1], OP), li(G[3], RESULT),
            OP.stw(G[3], 0, rr=R[1]), OP.ret(G[1], rr=R[0]), NOP, NOP, NOP, NOP]


def early():
    """What the first transfer was asked with, and the list's first and last word, after the trail; then the job ends with EARLY"""
    w = [li(G[3], RESULT), li(G[4], LIST)]
    for i, b in enumerate((BASE, B[3], B[1], B[2], LAST)):
        w += [X1.mov(b) | to(G[5], X1), NOP, OP.mov(G[5]) | to(R[1], OP), OP.stw(G[3], 3 + i, rr=R[1])]
    for i, at in enumerate((0, LIST_CHUNK // 4 - 1)):
        w += [OP.ldw(G[4], at), NOP, NOP, to(G[5], OP), OP.mov(G[5]) | to(R[1], OP), OP.stw(G[3], 8 + i, rr=R[1])]
    return w + stop(EARLY)


def goto():
    """Entry: the local address the list goes on at"""
    return [OP.ldw(LP, 1), NOP, NOP, to(LP, OP), OP.ldw(LP, 0), NOP, NOP, to(NEXT, OP), OP.ret(NEXT, rr=R[0]),
            OP.add_imm(CHUNKS, 1) | to(CHUNKS, OP), OP.mov(CHUNKS) | to(R[1], OP), OP.stw(MARK, 1, rr=R[1]), NOP]


class Program:
    """The routines a network uses, and where each starts"""

    def __init__(self, extra=()):
        self.words, self.at, self.routines = [], {}, {}
        self._add('start', start(extra))
        self._add('stop', stop())
        self._add('goto', goto())
        self._add('early', early())
        for kind in KEYS:
            self._add(kind, transfer(kind))
        for n in range(1, 5):
            self._add(('wait', n), waits(n))

    def _add(self, name, words):
        from fenykl.dsp.asm import Label as L, bundle
        self.at[name] = len(self.words)
        out = []
        for w in words:                      # a loop's label is the routine's own
            w = bundle(w)
            out.append(relabel(w, f'L{len(self.at)}'))
        self.words += out

    def routine(self, name, *args):
        """The word index of a routine, made at its first use"""
        key = (name, *args)
        if key not in self.at:
            r = {'pw': pointwise, 'dw': depthwise, 'split': split_rgb0, 'up': upsample}[name](*args)
            self.routines[key] = r
            self._add(key, r.words)
        return self.at[key]

    def constants(self):
        """What the CPU puts at LIST before the program starts: an entry that ends the job with EARLY. The first chunk of the
        list lands over it. If the first wait does not wait, the program ends there, and does not run on into whatever the
        memory held"""
        return struct.pack('<I', self.at['early']).ljust(64, b'\0')

    def assemble(self):
        if len(self.words) > 8192:
            raise RuntimeError(f'{len(self.words)} words, the engine takes 8192')
        return assemble(self.words)


def image(program, par_bytes, est_us, name, result=64):
    """The program as an OMKit image (docs/formats/dsp.md there), with its constants"""
    words, const = program.assemble().words, program.constants()
    body = b''.join(w.to_bytes() + bytes(24) for w in words) + const

    def head(crc):
        return struct.pack('<IHHI8HIII16sHHI', 0x444b4d4f, 1, 64, len(words), 64, 40, par_bytes, PARAM, len(const), LIST, result,
                           RESULT, est_us, 1, crc, name.encode(), 1, 100, 0)
    return head(zlib.crc32(head(0) + body)) + body


def relabel(w, name):
    parts = []
    for p in w.parts:
        if isinstance(p, Label):
            p = Label(name)
        elif p.target == 'LOOP':
            p = OP.bnz(dict(p.args)['ra'], name, rr=R[0])
        parts.append(p)
    return type(w)(tuple(parts))
