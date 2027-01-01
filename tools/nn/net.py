"""The detector's network, and an exact model of its arithmetic on the image engine.

A layer: name, kind, inputs, output channels, step, activation. Maps are 16-bit, channels x height x width.
    stem  3 x 3, step 2, on the picture (R G B 0 bytes)
    dsc   3 x 3 a channel (step 1 or 2), then 1 x 1, both with an activation
    pw    1 x 1 on one or more inputs side by side; an input named 'x^' is x at twice its size (nearest)

Each head cell has 8 outputs: score, dx, dy, w, h of one box, and three more. In the finest head, h8, those are a map of
birds' eyes: how sure it is that the eye is in this cell, and where from the cell's middle; in the others they are spare.
h8 has four more: the same of the birds' heads (the animals'), and how large the head is."""
from dataclasses import dataclass, field

import numpy as np

WIDTH, HEIGHT = 512, 384
LEAK = 3
SCORE, DX, DY, BW, BH, EYE, EX, EY = range(8)
SKULL, SX, SY, SIDE = range(8, 12)           # a bird's head: score, place, the side of a square as large
EYES = 'h8'                                  # the head with the eyes and the birds' heads
HEAD, FINE = 8, 12


@dataclass
class Layer:
    name: str
    kind: str
    inputs: tuple
    out: int
    step: int = 1
    act: bool = True


BIRD = [
    Layer('s1', 'stem', ('image',), 8, 2),
    Layer('d1', 'dsc', ('s1',), 24, 2),
    Layer('d2', 'dsc', ('d1',), 24),
    Layer('d3', 'dsc', ('d2',), 64, 2),
    Layer('d4', 'dsc', ('d3',), 64),
    Layer('d5', 'dsc', ('d4',), 96, 2),
    Layer('d6', 'dsc', ('d5',), 96),
    Layer('d7', 'dsc', ('d6',), 96),
    Layer('d8', 'dsc', ('d7',), 120, 2),
    Layer('d9', 'dsc', ('d8',), 120),
    Layer('d10', 'dsc', ('d9',), 120),
    Layer('far', 'pw', ('d10',), 32),
    Layer('mix', 'pw', ('d7', 'far^'), 96),
    Layer('d11', 'dsc', ('mix',), 96),
    Layer('near', 'pw', ('d11',), 32),
    Layer('join', 'pw', ('d4', 'near^'), 48),
    Layer('d12', 'dsc', ('join',), 48),
    Layer('h8', 'pw', ('d12',), FINE, act=False),
    Layer('h16', 'pw', ('d11',), HEAD, act=False),
    Layer('h32', 'pw', ('d10',), HEAD, act=False),
]
HEADS = {'h8': 8, 'h16': 16, 'h32': 32}      # name -> picture pixels a cell


def shapes(layers, width=WIDTH, height=HEIGHT):
    """name -> (channels, height, width)"""
    s = {'image': (3, height, width)}
    for n in layers:
        ins = [s[i.rstrip('^')] for i in n.inputs]
        ups = [i.endswith('^') for i in n.inputs]
        h, w = {(h * 2, w * 2) if u else (h, w) for (_, h, w), u in zip(ins, ups)}.pop()
        s[n.name] = (n.out, h // n.step, w // n.step)
    return s


def inputs(layer, s):
    return sum(s[i.rstrip('^')][0] for i in layer.inputs)


def cost(layers, width=WIDTH, height=HEIGHT):
    """name -> (multiply-adds, weights)"""
    s, out = shapes(layers, width, height), {}
    for n in layers:
        c, (o, h, w) = inputs(n, s), s[n.name]
        if n.kind == 'stem':
            out[n.name] = 27 * o * h * w, 27 * o
        elif n.kind == 'dsc':
            out[n.name] = (9 * c + c * o) * h * w, 9 * c + c * o
        else:
            out[n.name] = c * o * h * w, c * o
    return out


# the arithmetic ---------------------------------------------------------------------------------------------

@dataclass
class Conv:
    """Whole-number weights of one convolution: w (out, terms) in the order the engine adds them, bias (out), shift"""
    w: np.ndarray
    bias: np.ndarray
    shift: int
    leak: int = LEAK
    peak: int = field(default=0, compare=False)   # the largest partial sum seen by the last run, before saturation


def term(w, x, shift):
    """round_half_even(w * x / 2^shift)"""
    p = w.astype(np.int64) * x
    if not shift:
        return p
    q, rem, half = p >> shift, p & ((1 << shift) - 1), 1 << (shift - 1)
    return q + ((rem > half) | ((rem == half) & (q & 1 == 1)))


def total(conv, xs):
    """xs: per term the input, (height, width) or (out, height, width)"""
    acc = conv.bias.astype(np.int64)[:, None, None]
    conv.peak = 0
    for i, x in enumerate(xs):
        acc = acc + term(conv.w[:, i][:, None, None], x if x.ndim == 3 else x[None], conv.shift)
        conv.peak = max(conv.peak, int(np.abs(acc).max()))
        acc = np.clip(acc, -32768, 32767)
    return np.maximum(acc, acc >> conv.leak).astype(np.int16)


def taps(x, step):
    """The 9 inputs of a 3 x 3 kernel, row by row, zeros around the map: each like x at 1 / step"""
    p = np.pad(x, [(0, 0)] * (x.ndim - 2) + [(1, 1), (1, 1)])
    h, w = x.shape[-2:]
    return [p[..., r:r + h:step, c:c + w:step] for r in range(3) for c in range(3)]


def run(layers, weights, image):
    """image: (height, width, 3) bytes. weights: name -> Conv or (Conv, Conv). Gives every layer's output"""
    out = {'image': image.transpose(2, 0, 1).astype(np.int16)}
    for n in layers:
        xs = [out[i.rstrip('^')] for i in n.inputs]
        xs = [x.repeat(2, axis=1).repeat(2, axis=2) if i.endswith('^') else x for i, x in zip(n.inputs, xs)]
        x, c = np.concatenate(xs), weights[n.name]
        if n.kind == 'stem':                 # the engine's order: kernel row, colour, kernel column
            t = taps(x, 2)
            out[n.name] = total(c, [t[3 * r + k][p] for r in range(3) for p in range(3) for k in range(3)])
        elif n.kind == 'dsc':
            out[n.name] = total(c[1], total(c[0], taps(x, n.step)))
        else:
            out[n.name] = total(c, x)
    return out


def random_weights(layers, seed=0, size=6000):
    """Weights for a check of the engine: every layer's outputs spread over a good part of 16 bits"""
    rng, s, out = np.random.default_rng(seed), shapes(layers), {}

    def conv(o, terms, xmax, act):
        shift = 13
        top = min(32767, int(size * (1 << shift) / (xmax * np.sqrt(terms / 9))))
        while top < 3000 and shift < 15:
            shift, top = shift + 1, min(32767, top * 2)
        return Conv(rng.integers(-top, top + 1, (o, terms)), rng.integers(-500, 500, o), shift, LEAK if act else 0)
    for n in layers:
        c = inputs(n, s)
        if n.kind == 'stem':
            out[n.name] = conv(n.out, 27, 255 * 1.5, n.act)
        elif n.kind == 'dsc':
            out[n.name] = conv(c, 9, size, True), conv(n.out, c, size, n.act)
        else:
            out[n.name] = conv(n.out, c, size, n.act)
    return out
