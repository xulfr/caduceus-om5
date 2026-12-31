"""Run a compiled network in fenykl's engine emulator and read its maps back.

The emulator marks what a program did beside a transfer it has not seen measured as a hypothesis. Ours loads weights and
lists into local memory beside its arithmetic; fenykl measured that for one size only (2 KB, `LOCAL_LOAD_BESIDE`), nsud-dev
reports the same method exact on an E-M5 Mark III. `sizes=True` takes other sizes of that load as inferred, so that any
other hypothesis would still show."""
import struct
from contextlib import contextmanager

import numpy as np
from fenykl.dsp import Boot

import net
import routines as r
from compile import LANES, VEC, vectors

MEMORY = 0xA0000000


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


def run(plan, image, limit=20_000_000, sizes=False):
    """(fenykl's Run, name -> (map, known, weakest rule)) for every map still in memory at the end"""
    boot = Boot()
    boot.put(MEMORY, plan.blob, 'blob')
    boot.put(MEMORY + plan.address('image'), picture(plan, image), 'picture')
    with any_size(sizes):
        job = boot.run(plan.program.assemble(), request=[(r.PARAM, struct.pack('<II', MEMORY, 0)), (r.LIST, plan.program.constants())], limit=limit)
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
