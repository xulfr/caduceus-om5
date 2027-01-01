"""Run a compiled network in fenykl's engine emulator and read its maps back.

The emulator marks what a program did beside a transfer it has not seen measured as a hypothesis. Ours loads weights and
lists into local memory beside its arithmetic; fenykl measured that for one size only (2 KB, `LOCAL_LOAD_BESIDE`), nsud-dev
reports the same method exact on an E-M5 Mark III. `sizes=True` takes other sizes of that load as inferred, so that any
other hypothesis would still show.

One rule of the camera's is added (`stream_select`): the stream engine takes a value or a wait only while B0 holds 1 (D279)."""
import struct
from collections import Counter
from contextlib import contextmanager

import numpy as np
from fenykl.dsp import Boot

import net
import routines as r
from compile import LANES, VEC, vectors

MEMORY = 0xA0000000
DROPPED = Counter()                          # values and waits the stream engine did not take, by B0's value


def stream_select():
    """fenykl's emulator takes X1's transfers whatever B0 holds. The OM-5 Mark II does not (card 9c5a2235: the same load right with B0
    left alone, nothing loaded and the wait at once over with an address in B0). B0 not set by a program holds what the
    job before left: 1, as every program of the camera's sets it"""
    from fenykl.dsp.fields import STREAM_SELECT, TRANSFER_HEADS
    from fenykl.dsp.machine import HEAD_IDS, Machine
    if getattr(Machine, 'stream_select', False):
        return
    old = Machine._x

    def _x(self, index, word, unit, t):
        if unit == 'x1' and word[HEAD_IDS[unit]] in TRANSFER_HEADS and word['f110_114'] == STREAM_SELECT:
            v = self._rd('B', STREAM_SELECT).value
            if v not in (None, r.STREAM):
                DROPPED[v] += 1
                return None
        return old(self, index, word, unit, t)
    Machine._x, Machine.stream_select = _x, True


stream_select()


def picture(plan, image):
    h, w, _ = image.shape
    return np.concatenate([image, np.zeros((h, w, 1), np.uint8)], axis=2).tobytes()


@contextmanager
def any_size(on):
    from fenykl.dsp import Confidence
    from fenykl.dsp.stream import Engine
    old = Engine._span

    def span(self, cmd):
        r0 = cmd.regs[0]
        return (frozenset(), Confidence.INFERRED) if r0.value == 2 and cmd.kind == 0 else old(self, cmd)
    if on:
        Engine._span = span
    try:
        yield
    finally:
        Engine._span = old


def pieces(boot, code, at, param, constants, limit=20_000_000):
    """One run of the program a piece of its list, each with an engine that knows nothing of the one before. The last, or the
    first that did not come to its end"""
    for k in at:
        job = boot.run(code, request=[(param, struct.pack('<II', MEMORY, k)), constants], limit=limit)
        if str(job.flow.stop) != 'Stop.HALT':
            break
    return job


def run(plan, image, limit=20_000_000, sizes=False):
    """(fenykl's Run of the last piece that did not end well, or of the last, name -> (map, known, weakest rule)) for every map still in memory at the end"""
    boot = Boot()
    boot.put(MEMORY, plan.blob, 'blob')
    boot.put(MEMORY + plan.address('image'), picture(plan, image), 'picture')
    with any_size(sizes):
        job = pieces(boot, plan.program.assemble(), [k * r.LIST_CHUNK for k in plan.pieces], r.PARAM, (r.LIST, plan.program.constants()), limit)
    maps = {}
    for n in plan.layers:
        if not plan.keep and n.name not in net.HEADS and n is not plan.layers[-1]:
            continue
        c, h, w = plan.shape[n.name]
        got = boot.read(MEMORY + plan.address(n.name), plan.bytes_of(n.name))
        v = np.frombuffer(bytes(got.data), '<i2').reshape(h, c, vectors(w) * LANES)
        known = np.frombuffer(bytes(got.known), np.uint8).reshape(h, c, -1, 2).all(axis=3)
        maps[n.name] = v.transpose(1, 0, 2)[..., :w], known.transpose(1, 0, 2)[..., :w], got.weakest().name
    return job, maps


def compare(maps, want):
    """name -> (values, wrong, unknown, weakest rule)"""
    return {n: (v.size, int((v != want[n]).sum()), int((~k).sum()), tier) for n, (v, k, tier) in maps.items()}
