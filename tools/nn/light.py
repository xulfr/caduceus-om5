#!/usr/bin/env python3
"""A detector that needs no training: the bird network's own program with weights set by hand, which finds the brightest small
thing against its surroundings (a lamp). For trying the whole chain on a camera, Live View to frame, before BIRD exists.

    PYTHONPATH=FENYKL/py python3 tools/nn/light.py OUT

OUT gets LIGHT.DSP and LIGHT.BIN, in the same form as a trained detector's. One channel carries brightness down to the
16-pixel head, halved by 2 x 2 averages, so that nothing outside the picture counts; a second comes back from the 32-pixel maps
as the brightness around it. Their difference is the score, the box is always 48 x 48 pixels of the 512 x 384."""
import sys
from pathlib import Path

import numpy as np

import net
import package
from compile import Plan

FULL = 12000                                 # white
NEED = 2400                                  # a fifth of the range brighter than around it: a score of one half
STEP = 500                                   # units a logit
SIZE = 48                                    # the box
SCALE = {h: [STEP, 16384, 16384, 8192, 8192] for h in net.HEADS}


def weights():
    s, out = net.shapes(net.BIRD), {}

    def conv(o, terms, ones, act=True, bias=None):
        """ones: (output, term) -> factor"""
        w = np.zeros((o, terms), np.int64)
        for at, v in ones.items():
            w[at] = round(v * 8192)
        return net.Conv(w, np.zeros(o, np.int64) if bias is None else bias, 13, net.LEAK if act else 0)
    for n in net.BIRD:
        c = net.inputs(n, s)
        if n.kind == 'stem':
            out[n.name] = conv(n.out, 27, {(0, 9 * r + 3 * p + k): FULL / (12 * 255) for r in (1, 2) for p in range(3) for k in (1, 2)})
        elif n.kind == 'dsc':
            two = 2 if n.name == 'd11' else 1
            square = (4, 5, 7, 8) if n.step == 2 else (4,)
            mean = {(ch, t): 1 / len(square) for ch in range(two) for t in square}
            out[n.name] = conv(c, 9, mean), conv(n.out, c, {(ch, ch): 1 for ch in range(two)})
        elif n.name == 'mix':                # 'd7' and, after its channels, 'far^'
            out[n.name] = conv(n.out, c, {(0, 0): 1, (1, s['d7'][0]): 1})
        elif n.name in net.HEADS:
            bias = np.zeros(n.out, np.int64)
            bias[net.SCORE] = -NEED if n.name == 'h16' else -FULL
            bias[[net.BW, net.BH]] = round(8192 * (SIZE / net.HEADS[n.name]) ** 0.5)
            out[n.name] = conv(n.out, c, {(net.SCORE, 0): 1, (net.SCORE, 1): -1} if n.name == 'h16' else {}, False, bias)
        else:
            out[n.name] = conv(n.out, c, {(0, 0): 1})
    return out


def best(heads):
    """(score, x, y, w, h) of the best cell, as the camera's code has it"""
    out = []
    for h, cell in net.HEADS.items():
        v, k = heads[h].astype(float), SCALE[h]
        j, i = np.unravel_index(v[net.SCORE].argmax(), v[net.SCORE].shape)
        s, dx, dy, w, hh = (v[c, j, i] / k[c] for c in range(5))
        out.append((1 / (1 + np.exp(-s)), (i + 0.5 + dx) * cell, (j + 0.5 + dy) * cell, w * w * cell, hh * hh * cell))
    return max(out)


def check(w):
    """A lamp in a room, lamps at the edges, a grey wall and a white one"""
    y, x = np.mgrid[:net.HEIGHT, :net.WIDTH]
    for cx, cy, r in ((256, 192, 14), (300, 100, 20), (60, 330, 16), (480, 40, 24), (411, 263, 10)):
        room = np.random.default_rng(1).integers(20, 90, (net.HEIGHT, net.WIDTH, 3)).astype(np.uint8)
        room[(x - cx) ** 2 + (y - cy) ** 2 < r * r] = 255
        b = best(net.run(net.BIRD, w, room))
        print(f'lamp {r:2} at {cx},{cy}: score {b[0]:.3f} at {b[1]:.0f},{b[2]:.0f}, {b[3]:.0f} x {b[4]:.0f}')
        assert b[0] > 0.6 and abs(b[1] - cx) <= 16 and abs(b[2] - cy) <= 16 and abs(b[3] - SIZE) < 1
    for v in (128, 255):
        b = best(net.run(net.BIRD, w, np.full((net.HEIGHT, net.WIDTH, 3), v, np.uint8)))
        print(f'wall {v}: score {b[0]:.3f}')
        assert b[0] < 0.2


def main():
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    w = weights()
    check(w)
    plan = Plan(net.BIRD, w)
    (out / 'LIGHT.DSP').write_bytes(package.image(plan, 'LIGHT'))
    (out / 'LIGHT.BIN').write_bytes(package.blob(plan, SCALE, w))


if __name__ == '__main__':
    main()
