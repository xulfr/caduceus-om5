#!/usr/bin/env python3
"""The core of a 1 x 1 convolution, written for the image engine and checked bit for bit against numpy.

    PYTHONPATH=ATX/fenykl/py python3 tools/nn/pointwise_check.py

ATX is a checkout of fenykl's atx, branch feat-dsp (MIT; nothing of it is copied here). Its emulator models the E-M10
Mark II's engine; that the OM-5 II's behaves alike is not checked here. Arithmetic: nsud-dev's published contract
(docs/features/nn-engine-program.md): out = sat16(bias + sum of round_half_even(w * x / 2^SHIFT)), all int16.
One job: 8 input channels from DRAM to lane memory, two output vectors (64 pixels) a pass, the result back to DRAM."""
import numpy as np

from fenykl.dsp import (A, B, G, L0, L1, L2, F2, LOAD, NOP, O, OP, R, S0, S1, S2, X0, Boot, Bundle, Label, assemble,
                        hand, lane_block, li, stream_load, stream_store, to, wait)
from fenykl.dsp.asm import S2_HI

SRC, DST = 0xA0000000, 0xA1000000
CHANNELS, PAIRS, SHIFT = 8, 4, 12
LANES, VEC = 32, 64
IN, OUT = 0x000, 0x080                      # lane-memory vectors
BIAS, ACC = 15, 13                          # L0: the bias in every lane; ACC, ACC + 1 the two running sums


def lane_block16(channel, nbytes):
    """lane_block for 16-bit elements: 32 a vector, 8 a DRAM line (its r3 vectors, r5 the element format)"""
    v = lane_block(channel, nbytes)
    v[4], v[6] = nbytes // VEC, 8
    return v


def body():
    """One pass, 64 pixels. A term is started every word: load, +5 multiply, +7 round, +9 add, +11 the sum is there;
    the two outputs take turns, so each sum is ready when its next term comes"""
    words = {}

    def at(t, part):
        words[t] = words[t] | part if t in words else part

    for i in range(CHANNELS * 2):
        c, v, r = i // 2, i % 2, i % 8
        at(i, X0.load(A[1], k=i))
        at(i + 4, to(L2[r], LOAD))
        at(i + 5, S2.mul_t(L2[r], F2[c]))
        at(i + 6, to(L1[r], S2) | to(L1[8 + r], S2_HI))
        at(i + 7, S1.frnd_imm_ss(L1[8 + r], L1[r], SHIFT))
        at(i + 8, to(L0[r], S1))
        at(i + 9, S0.add_ss(L0[BIAS if c == 0 else ACC + v], L0[r]))
        at(i + 10, to(L0[ACC + v], S0) | (to(O[1 + v], S0) if c == CHANNELS - 1 else NOP))
    last = CHANNELS * 2 + 9
    for v in range(2):
        at(last + v, X0.store(A[2], k=v, o=O[1 + v]))
    at(last - 6, OP.add_imm(G[9], CHANNELS * 2) | to(G[9], OP) | to(A[1], OP))
    at(last + 2, OP.add_imm(G[10], 2) | to(G[10], OP) | to(A[2], OP))
    n = max(words) + 1
    return [words.get(t, NOP) for t in range(n)]


def program():
    nin, nout = PAIRS * CHANNELS * 2 * VEC, PAIRS * 2 * VEC
    w = [*hand(*lane_block16(0, nin), *lane_block16(1, nout)), *hand(*stream_load(0, B[3], IN)), wait(),
         li(G[9], IN), li(A[1], IN), li(G[10], OUT), li(A[2], OUT), li(G[8], PAIRS - 1), NOP, NOP]
    b = body()
    w += [Label('top') | b[0], *b[1:], OP.loop(G[8], 'top', rr=R[0]) | to(G[8], OP), *[NOP] * 4]
    w += [*hand(*stream_store(1, OUT, B[2])), wait(), OP.halt(), *[NOP] * 4]
    return assemble(w), len(b) + 5


def model(x, w, bias):
    p = x.astype(np.int64) * w[:, None]
    q, rem, half = p >> SHIFT, p & ((1 << SHIFT) - 1), 1 << (SHIFT - 1)
    term = q + ((rem > half) | ((rem == half) & (q & 1 == 1)))
    return np.clip(bias + term.sum(axis=0), -32768, 32767).astype(np.int16)


def main():
    rng = np.random.default_rng(1)
    prog, words = program()
    n = PAIRS * 2 * LANES
    for case in range(6):
        top = 1400 if case < 5 else 32767   # the contract: running sums stay inside int16; one case of large inputs, small w
        x = rng.integers(-top, top + 1, (CHANNELS, n))
        w = rng.integers(-8192, 8192, CHANNELS) if case < 5 else rng.integers(-500, 500, CHANNELS)
        if case == 1:                       # exact halves, to pin the rounding of ties
            x, w = x | 1, np.array([2048, -2048, 6144, -6144, 2048, 2048, -2048, 6144])
        bias = int(rng.integers(-2000, 2000))
        planes = x.reshape(CHANNELS, PAIRS, 2, LANES).transpose(1, 0, 2, 3).astype('<i2').tobytes()
        boot = Boot()
        boot.put(SRC, planes, 'src')
        r = boot.run(prog, regs={'B': {3: SRC, 2: DST}, 'F2': {i: int(v) for i, v in enumerate(w)},
                                 'L0': {BIAS: [bias & 0xffff] * LANES}})
        got = boot.read(DST, n * 2)
        want = model(x, w, bias)
        bad = int((np.frombuffer(bytes(got.data), '<i2') != want).sum())
        print(f'case {case}: {n} outputs, {bad} wrong, all known {all(got.known)}, weakest rule {got.weakest().name}')
        if bad or not all(got.known):
            raise SystemExit(1)
    print(f'{CHANNELS * 64} multiply-adds in {words} words: {CHANNELS * 64 / words:.1f} a word of 32; '
          f'job estimate {r.estimate.us} us ({r.estimate.tier.name})')


if __name__ == '__main__':
    main()
