#!/usr/bin/env python3
"""PROBE.DSP: the engine asked one small question at a time, before the detector's own programs run on a camera (D276).

    PYTHONPATH=FENYKL/py python3 tools/nn/probe.py OUT_DIR [--header omkit3/ext/cadfind/probe_at.h]

One program with a routine a step. The CPU names the routine's word in the parameters, runs the steps in STEPS' order and logs
every result; it stops at the first that does not end. No step uses anything unproven that an earlier step did not ask about,
but for what it asks itself. The header has the routines' places and what fenykl's emulator gives, which is what a camera should.

Parameters: the picture block's address (main memory), the routine's word, a seed. Results: 16 words, the first DONE at the
end and STARTED before. The CPU fills the block first (`source`), and compares OUT for the steps that write there."""
import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from fenykl.dsp import A, B, G, L0, L1, L2, L3, LOAD, NOP, O, OP, R, S0, S1, S3, X0, X1, Boot, Label, assemble, li, to
from fenykl.dsp import F1, U

import emulate                               # the camera's own rule for the stream engine (D279)
import routines as r

STARTED = 0x4e4e5354
PAR_BYTES, RES_WORDS = 12, 16
AT, SEED, RES, BLOCK = G[4], G[5], G[6], B[5]
SOURCE_BYTES, OUT = 0x400, 0x1000            # of the block: what the CPU writes, and where the engine writes
LOCAL = 0x800                                # local memory a step loads to
LANE = 0x100                                 # first lane vector the steps use
NAMES = ('alive', 'registers', 'load', 'wait', 'lanes', 'address31', 'operations', 'shared', 'chunk')
STEPS = {'alive': 0, 'registers': 0, 'load': 0, 'wait': 0, 'lanes': 0x200, 'address31': 0x80, 'operations': 0x200, 'shared': 0, 'chunk': 0}

# What the later steps and the detector rest on: a bit a result word, then a bit a vector written (from bit 16). Without these
# right the CPU goes no further: a wrong address register would have the engine write anywhere
NEED = {'alive': 0x3, 'registers': 0xb3, 'load': 0x3, 'wait': 0x7, 'lanes': 0xff0001, 'address31': 0x10001, 'operations': 0x1, 'shared': 0x1, 'chunk': 0x1}


def source(seed):
    """What the CPU writes: words that differ everywhere, small enough for no sum to saturate"""
    v = (np.arange(SOURCE_BYTES // 2, dtype=np.int64) * 1103 + seed * 77 + 5) % 16001 - 8000
    return v.astype('<i2').tobytes()


def put(g, word):
    """RESULT[word] = g"""
    return [OP.mov(g) | to(R[1], OP), OP.stw(RES, word, rr=R[1])]


def done():
    return [li(G[2], r.DONE & 0xffff), OP.orhi(G[2], r.DONE >> 16) | to(G[2], OP), *put(G[2], 0), OP.ret(G[1], rr=R[0]), *[NOP] * 4]


def set_up():
    w = [li(reg, v) for v, reg in r.K.items()]
    return w + [li(reg, v) for n in r.KEYS for reg, v in zip(r.KEY_REGS[n], r.KEYS[n]) if reg not in r.K.values()]


def hand(kind, n, lines, main, here):
    """A transfer of n vectors (local: words); main: offset in the block, here: the lane or local byte address"""
    block, key = r.KEY_REGS[kind]
    local, store = kind == 'local', kind == 'out16'
    unit, fmt = (r.K[4], r.K[16]) if local else (r.K[0x20], r.K[8])
    dram, mem = (r.LAST, B[4]) if store else (B[4], r.LAST)
    w = [li(B[1], n), li(B[2], lines), li(B[3], main), li(mem, here), X1.add(B[3], BLOCK) | to(dram, X1)]
    regs = [block, r.K[2] if local else r.K[1], r.K[0], unit, B[1], r.K[0], fmt, B[2], r.K[1], key]
    return w + [X1.hand(x) for x in regs + ([mem, dram] if store else [dram, mem])]


def alive():
    return put(SEED, 1) + done()


def registers():
    """Each register read through the way the first card's programs used it, 7000 + its question's number expected"""
    w = [li(G[7], LOCAL), li(G[31], LOCAL)]
    for i in range(3):                       # three words in local memory, the middle one is asked for
        w += [li(G[8], 7000 + i), OP.mov(G[8]) | to(R[1], OP), OP.stw(G[7], i, rr=R[1])]
    w += [li(B[6], 3000), li(B[7], 4001), li(B[31], 4002), li(B[22], 4004), NOP]
    asks = [[X1.add(B[6], B[7]) | to(G[9], X1)],             # 7001: two plain registers
            [X1.add(B[6], B[31]) | to(G[9], X1)],            # 7002: B31, the detector's base address until now
            [X1.add(B[31], B[6]) | to(G[9], X1)],            # 7002: B31 as the first one
            [X1.add(B[6], B[22]) | to(G[9], X1)],            # 7004: a third plain one (B0 before: it is not ours to write, D279)
            [OP.ldw(G[7], 1), NOP, NOP, to(G[9], OP)],       # 7001: local memory through a plain register
            [OP.ldw(G[31], 1), NOP, NOP, to(G[9], OP)],      # 7001: through G31, the list's pointer until now
            [li(G[10], LOCAL + 8), OP.ldw(G[10], 0), NOP, NOP, to(G[9], OP)],                        # 7002
            [li(G[10], LOCAL + 8), OP.ldh(G[10], -2), NOP, NOP, to(G[9], OP)]]                       # 7001: a step back
    for i, a in enumerate(asks):
        w += [li(G[9], 1), *a, NOP, *put(G[9], 1 + i)]
    return w + done()


def load(moves=True):
    """A load to local memory, looked for without a wait: the word that came, and the turns it took. The emulator says nothing of
    a word that a transfer may still write, so there the loop is run without one (`moves`)"""
    w = set_up() + [li(G[7], LOCAL), li(G[8], 0), OP.mov(G[8]) | to(R[1], OP), OP.stw(G[7], 0, rr=R[1]), li(G[10], 4000), li(G[11], 0)]
    if moves:
        w += hand('local', 16, 4, 0, LOCAL)
    w += [Label('again') | OP.ldw(G[7], 0), NOP, NOP, to(G[9], OP),
          OP.bnz(G[9], 'came', rr=R[0]), OP.add_imm(G[11], 1) | to(G[11], OP), OP.sub_imm(G[10], 1) | to(G[10], OP), NOP, NOP,
          OP.bnz(G[10], 'again', rr=R[0]), NOP, NOP, NOP, NOP]
    return w + [Label('came') | NOP] + put(G[9], 1) + put(G[11], 2) + done()


def wait():
    """The same with the wait. The turns are gone; the last of 512 words tells whether it waited to the end"""
    w = set_up() + [li(G[7], LOCAL), li(G[8], 0), OP.mov(G[8]) | to(R[1], OP), OP.stw(G[7], 255, rr=R[1])]
    w += hand('local', 256, 64, 0, LOCAL) + [r.wait(), OP.ldw(G[7], 0), NOP, NOP, to(G[9], OP), *put(G[9], 1)]
    return w + [OP.ldw(G[7], 255), NOP, NOP, to(G[9], OP), *put(G[9], 2)] + done()


def lanes():
    """Eight vectors to the lanes and from there back to main memory"""
    w = set_up() + hand('in16', 8, 32, 0, LANE * 64) + [r.wait()] + hand('out16', 8, 32, OUT, LANE * 64) + [r.wait()]
    return w + done()


def address31():
    """Two vectors: read through A28, which the detector uses now, and through A31, which it used"""
    w = set_up() + hand('in16', 2, 8, 0x40, LANE * 64) + [r.wait(), li(A[28], LANE), li(A[31], LANE), li(A[1], LANE + 16), NOP]
    for i, a in enumerate((A[28], A[31])):
        w += [X0.load(a, k=0), NOP, NOP, NOP, to(L0[0], LOAD), NOP, S0.max(L0[0], L0[0]), to(O[1], S0), NOP,
              X0.store(A[1], k=i, o=O[1]), NOP]
    return w + hand('out16', 2, 8, OUT, (LANE + 16) * 64) + [r.wait()] + done()


def operations():
    """The lane operations that no program known to run on the camera has, a vector each"""
    w = set_up() + hand('in16', 4, 16, 0, LANE * 64) + [r.wait(), li(A[2], LANE), li(A[1], LANE + 16), li(F1[1], 3), NOP]
    for i, regs in enumerate(((L0[1], L1[1], L3[1]), (L0[2], L1[2], L3[2]))):
        for reg in regs:                     # a load to one register at a time: nothing in flight together
            w += [X0.load(A[2], k=i), NOP, NOP, NOP, to(reg, LOAD), NOP]
    w += [S3.lane() | to(L3[3], S3), NOP, S1.sar_t(L1[1], F1[1]), to(O[1], S1), S1.frnd_t_ss(L1[1], L1[2], F1[1]), to(O[2], S1),
          S1.shl_imm(L1[1], 1), to(O[3], S1), S3.blk16(L3[3], L3[1]), to(O[4], S3), S3.perm(L3[3], L3[1]), to(O[5], S3),
          S3.zero(), NOP, S3.zero() | to(O[6], S3), S3.lane(), NOP, S3.lane() | to(O[7], S3), S0.add_ss(L0[1], L0[2]), to(O[0], S0), NOP]
    for i in range(8):
        w += [X0.store(A[1], k=i, o=O[i]), NOP]
    return w + hand('out16', 8, 32, OUT, (LANE + 16) * 64) + [r.wait()] + done()


def shared():
    """Registers set beside a lane operation, as the start of the detectors' programs did until D278: what they hold after"""
    w = [li(b, 7) for b in (B[1], B[2], r.LAST)] + [li(B[3], 0x140), NOP]
    w += [S3.zero() | li(B[1], 0x100), to(L3[15], S3) | li(B[2], 0x40), S3.save_hi(L3[15]) | to(U[15], S3) | li(r.LAST, r.LIST), NOP]
    for i, b in enumerate((B[1], B[2], r.LAST, B[3])):
        w += [X1.mov(b) | to(G[9], X1), NOP, *put(G[9], 1 + i)]
    return w + done()


def chunk():
    """The start's own load (routines.first_chunk) to its own place; then the same with the address worked out after the first
    hand, as it was until D278. The first and the last word of each; before each load the place is cleared"""
    w = set_up() + [li(G[7], r.LIST), li(G[8], 0)]
    clear = [OP.mov(G[8]) | to(R[1], OP), OP.stw(G[7], 0, rr=R[1]), OP.stw(G[7], 255, rr=R[1])]
    base = [li(B[3], 0), X1.add(B[3], BLOCK) | to(r.BASE, X1), li(B[3], 0)]
    new = r.first_chunk()
    old = new[:3] + [new[4], new[3]] + new[5:]                  # new[3] is the add
    for i, body in enumerate((new, old)):
        w += clear + base + body
        for k, word in enumerate((0, 255)):
            w += [OP.ldw(G[7], word), NOP, NOP, to(G[9], OP), *put(G[9], 1 + 2 * i + k)]
    return w + done()


class Probe:
    def __init__(self, moves=True):
        from fenykl.dsp.asm import bundle
        w = r.preamble()
        w += [li(RES, r.RESULT), li(G[2], STARTED & 0xffff), OP.orhi(G[2], STARTED >> 16) | to(G[2], OP), *put(G[2], 0)]
        w += [li(G[3], r.PARAM), OP.ldw(G[3], 0), OP.ldw(G[3], 1), OP.ldw(G[3], 2), to(BLOCK, OP), to(AT, OP), to(SEED, OP), NOP]
        w += [OP.ret(AT, rr=R[0]), *[NOP] * 4]
        self.words, self.at = [bundle(x) for x in w], {}
        for n in NAMES:
            self.at[n] = len(self.words)
            self.words += [bundle(x) for x in (load(moves) if n == 'load' else globals()[n]())]

    def assemble(self):
        return assemble(self.words)

    def constants(self):
        return bytes(64)


def run(p, name, seed=1):
    """(its results' words, what it wrote) in fenykl's emulator"""
    boot = Boot()
    boot.put(0xA0000000, source(seed) + bytes(OUT + 0x400 - SOURCE_BYTES), 'block')
    emulate.DROPPED.clear()
    job = boot.run(p.assemble(), request=[(r.PARAM, struct.pack('<III', 0xA0000000, p.at[name], seed))], limit=200000)
    assert str(job.flow.stop) == 'Stop.HALT' and not emulate.DROPPED, (name, job.flow, emulate.DROPPED)
    res = [boot.u32(r.RESULT + 4 * i) for i in range(RES_WORDS)]
    return job, res, bytes(boot.read(0xA0000000 + OUT, STEPS[name]).data) if STEPS[name] else b''


def hashed(data):
    """FNV-1a over 32-bit words, as probe.h's"""
    h = 0x811c9dc5
    for v, in struct.iter_unpack('<I', data):
        h = (h ^ v) * 0x01000193 & 0xffffffff
    return h


def ask(name):
    """The result words that a step says something in"""
    return {'alive': 0x3, 'registers': 0x1ff, 'load': 0x3, 'wait': 0x7, 'shared': 0x1f, 'chunk': 0x1f}.get(name, 1)


def header(p):
    """Per step: its routine, the result's words asked for (0: not said beforehand) and a hash a vector of what it writes"""
    lines = ['/* Made by tools/nn/probe.py: PROBE.DSP, its steps and what the engine should answer to seed 1 */', '#ifndef PROBE_AT_H',
             '#define PROBE_AT_H', f'#define PROBE_WORDS {len(p.words)}u', f'#define PROBE_SOURCE {SOURCE_BYTES}u', f'#define PROBE_OUT {OUT}u',
             f'#define PROBE_STEPS {len(NAMES)}u',
             'typedef struct { const char *name; unsigned int at, vectors, ask, need, word[9], hash[8]; } probe_step;', 'static const probe_step probe_at[PROBE_STEPS] = {']
    for n in NAMES:
        res, out = ([r.DONE, *struct.unpack_from('<I', source(1)), 0], b'') if n == 'load' else run(p, n)[1:]
        res += [0] * (9 - len(res))
        words = [0 if n == 'load' and i == 2 else res[i] or 0 for i in range(9)]
        hashes = [hashed(out[i:i + 64]) for i in range(0, len(out), 64)]
        lines.append(f'    {{"{n}", {p.at[n]}, {len(hashes)}, {ask(n):#x}, {NEED[n]:#x}, {{{", ".join(f"{w:#x}" for w in words)}}},\n     '
                     f'{{{", ".join(f"{h:#x}" for h in hashes) or 0}}}}},')
        print(n, [hex(w) for w in words], len(hashes))
    return '\n'.join(lines + ['};', '#endif', ''])


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('out', type=Path)
    a.add_argument('--header', type=Path)
    a = a.parse_args()
    p = Probe()
    a.out.mkdir(parents=True, exist_ok=True)
    (a.out / 'PROBE.DSP').write_bytes(r.image(p, PAR_BYTES, 1000, 'PROBE'))
    text = header(p)
    q = Probe(moves=False)                   # the loop of 'load' ends by itself when nothing comes
    assert run(q, 'load')[1][:3] == [r.DONE, 0, 4000]
    if a.header:
        a.header.write_text(text)


if __name__ == '__main__':
    main()
