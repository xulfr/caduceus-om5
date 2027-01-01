#!/usr/bin/env python3
"""Every layer of the detector, then the whole network, in the engine emulator against net.py's exact model.

    PYTHONPATH=FENYKL/py python3 tools/nn/detector_check.py [--rows N]

FENYKL is a checkout of github.com/atx/fenykl, branch feat-dsp. The network runs at its full width with N picture rows
(default 64, a multiple of 64; 384 is the full picture, about 12 minutes). The emulator models the E-M10 Mark II's engine:
an exact result here is not a result on an OM-5 Mark II."""
import argparse
import sys
import time
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import emulate
import net
from compile import Plan
from net import Layer as L

S = L('s', 'stem', ('image',), 8, 2)
NARROW = [S, L('a', 'dsc', ('s',), 12, 2), L('b', 'dsc', ('a',), 16, 2), L('c', 'dsc', ('b',), 16), L('d', 'dsc', ('c',), 16, 2),
          L('e', 'dsc', ('d',), 20), L('f', 'pw', ('e',), 8, act=False), L('g', 'pw', ('e',), 8),
          L('h', 'pw', ('c', 'g^'), 16)]
WIDE = [S, L('a', 'dsc', ('s',), 8), L('b', 'dsc', ('a',), 12, 2), L('c', 'dsc', ('b',), 12), L('d', 'dsc', ('c',), 16, 2),
        L('e', 'pw', ('d',), 8), L('f', 'pw', ('c', 'e^'), 16)]
# name, layers, width, height, seed, outputs' size (30000: many sums pass 16 bits), every map kept
CASES = [('narrow maps', NARROW, 256, 64, 1, 6000, True), ('narrow maps, sums past 16 bits', NARROW, 256, 64, 2, 30000, True),
         ('narrow maps, written in place', NARROW, 256, 64, 3, 6000, False),
         ('wide maps', WIDE, 512, 32, 4, 6000, True), ('wide maps, larger values', WIDE, 512, 32, 5, 30000, True)]


def case(name, layers, width, height, seed, size, keep, split=()):
    rng, begin = np.random.default_rng(seed), time.time()
    image = rng.integers(0, 256, (height, width, 3), dtype=np.uint8)
    weights = net.random_weights(layers, seed, size)
    plan = Plan(layers, weights, width, height, keep=keep, split=split)
    want = net.run(layers, weights, image)
    job, maps = emulate.run(plan, image, sizes=True)
    got = emulate.compare(maps, want)
    peak = max(c.peak for w in weights.values() for c in (w if isinstance(w, tuple) else (w,)))
    ok = str(job.flow.stop) == 'Stop.HALT' and not any(w or u for _, w, u, _ in got.values())
    lines = [f'{"exact" if ok else "WRONG"}: {name}, {width} x {height}: {sum(v[0] for v in got.values())} values of '
             f'{len(got)} maps, {len(plan.pieces)} pieces, {len(job.flow.steps)} words run in the last, largest sum {peak}, weakest rule '
             f'{min(v[3] for v in got.values())}, {time.time() - begin:.0f} s']
    if not ok:
        lines += [f'  {n}: {v[1]} wrong, {v[2]} unknown of {v[0]}' for n, v in got.items() if v[1] or v[2]]
    return ok, '\n'.join(lines)


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('--rows', type=int, default=64)
    rows = a.parse_args().rows
    cases = [('the bird network', net.BIRD, net.WIDTH, rows, 6, 6000, True),
             ('the bird network, written in place', net.BIRD, net.WIDTH, rows, 7, 6000, False),
             ('the bird network, in pieces', net.BIRD, net.WIDTH, rows, 8, 6000, False,
              ('d2', 'd4', 'd6', 'd8', 'mix', 'join', 'd12')),
             ('narrow maps, a piece a layer', NARROW, 256, 64, 9, 6000, False, tuple(n.name for n in NARROW[1:]))] + CASES
    ok = True
    with ProcessPoolExecutor(4) as pool:
        for f in [pool.submit(case, *c) for c in cases]:
            good, text = f.result()
            print(text, flush=True)
            ok &= good
    sys.exit(not ok)


if __name__ == '__main__':
    main()
