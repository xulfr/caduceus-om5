#!/usr/bin/env python3
"""A trained detector to whole numbers, measured as such, and to the files the engine takes.

    python export.py DATA RUN [--fenykl FENYKL]

Writes RUN/bird.npz (whole-number weights and the heads' scales) and, with a checkout of github.com/atx/fenykl (branch
feat-dsp), RUN/BIRD.DSP (the program), RUN/BIRD.BIN (list, weights, room for the maps) and RUN/BIRD.TXT.

Every map channel has a scale of its own: its largest value (or running sum) over the calibration pictures becomes CAP.
A leaky ReLU keeps scales, and the next layer's weights take them back, so this costs nothing on the engine (D173)."""
import argparse
import sys
from pathlib import Path

import numpy as np
import torch
from torch.nn import functional as F
from torch.utils.data import DataLoader, Subset

import model as m
import train as t
from model import net

CAP = 16000                                  # of 32767: unseen pictures go further than the calibration's


def folded(conv):
    """(weights, bias) with the normalisation folded in"""
    w, n = conv.conv.weight.detach().double(), conv.norm
    if n is None:
        return w, conv.conv.bias.detach().double()
    k = n.weight.detach().double() / torch.sqrt(n.running_var.double() + n.eps)
    return w * k[:, None, None, None], n.bias.detach().double() - n.running_mean.double() * k


def ordered(kind, w):
    """(out, terms) in the engine's order"""
    return w.permute(0, 2, 1, 3).reshape(len(w), -1) if kind == 'stem' else w.reshape(len(w), -1)


class Integer:
    """The engine's arithmetic on the graphics card: net.py's `total`, a batch at a time"""

    def __init__(self, layers, weights, device):
        self.layers, self.device = layers, device
        self.weights = {k: [self._put(c) for c in (v if isinstance(v, tuple) else (v,))] for k, v in weights.items()}
        self.over = 0                        # sums that passed 16 bits

    def _put(self, c):
        return torch.tensor(c.w, dtype=torch.int32, device=self.device), torch.tensor(c.bias, dtype=torch.int32,
                                                                                     device=self.device), c.shift, c.leak

    def total(self, c, xs):
        w, bias, shift, leak = c
        acc = bias[None, :, None, None]
        half = (1 << shift) >> 1
        for i, x in enumerate(xs):
            p = w[:, i][None, :, None, None] * x
            if shift:
                q = p >> shift
                rem = p - (q << shift)
                p = q + ((rem > half) | ((rem == half) & (q & 1 == 1))).int()
            acc = acc + p
            self.over = self.over + (acc.abs() > 32767).sum()
            acc = acc.clamp(-32768, 32767)
        return torch.maximum(acc, acc >> leak)

    @staticmethod
    def taps(x, step):
        h, w = x.shape[-2:]
        p = F.pad(x, (1, 1, 1, 1))
        return [p[..., r:r + h:step, c:c + w:step] for r in range(3) for c in range(3)]

    @torch.no_grad()
    def __call__(self, image):
        out = {'image': image.int()}
        for n in self.layers:
            xs = [out[i[:-1]].repeat_interleave(2, 2).repeat_interleave(2, 3) if i.endswith('^') else out[i] for i in n.inputs]
            x, c = torch.cat(xs, 1), self.weights[n.name]
            if n.kind == 'stem':
                a = self.taps(x, 2)
                y = self.total(c[0], [a[3 * r + k][:, p:p + 1] for r in range(3) for p in range(3) for k in range(3)])
            elif n.kind == 'dsc':
                y = self.total(c[0], self.taps(x, n.step))
                y = self.total(c[1], [y[:, i:i + 1] for i in range(y.shape[1])])
            else:
                y = self.total(c[0], [x[:, i:i + 1] for i in range(x.shape[1])])
            out[n.name] = y
        return out


@torch.no_grad()
def peaks(net_, loader, device):
    """name -> per convolution, each output channel's largest running sum, in the network's own units"""
    top = {}

    def note(key, conv, xs, kind):
        w, b = folded(conv)
        w = ordered(kind, w).float()
        acc = b.float()[None, :, None, None]
        most = acc.abs().amax((0, 2, 3))
        for i, x in enumerate(xs):
            acc = acc + w[:, i][None, :, None, None] * x
            most = torch.maximum(most, acc.abs().amax((0, 2, 3)))
        top[key] = torch.maximum(top[key], most) if key in top else most
        return acc if conv.norm is None else F.leaky_relu(acc, m.SLOPE)
    for im, *_ in loader:
        out = {'image': im.to(device).float() / 256}
        for n in net_.layers:
            xs = [out[i[:-1]].repeat_interleave(2, 2).repeat_interleave(2, 3) if i.endswith('^') else out[i] for i in n.inputs]
            x, p = torch.cat(xs, 1), net_.parts[n.name]
            if n.kind == 'stem':
                a = Integer.taps(x, 2)
                y = note((n.name, 0), p, [a[3 * r + k][:, q:q + 1] for r in range(3) for q in range(3) for k in range(3)], n.kind)
            elif n.kind == 'dsc':
                y = note((n.name, 0), p[0], Integer.taps(x, n.step), n.kind)
                y = note((n.name, 1), p[1], [y[:, i:i + 1] for i in range(y.shape[1])], n.kind)
            else:
                y = note((n.name, 0), p, [x[:, i:i + 1] for i in range(x.shape[1])], n.kind)
            out[n.name] = y
    return {k: v.double().cpu().numpy() for k, v in top.items()}


def whole(w, bias, scale_in, peak, act):
    """One convolution to int16. w: (out, terms); scale_in: a scale a term, (terms,) or (out, terms). Gives it and the
    outputs' scales"""
    scale = CAP / np.maximum(peak, 1e-6)
    size = np.abs(w / scale_in).max(axis=1)                 # the largest weight a unit of output scale
    need = np.maximum(size * scale, 1e-12)
    # one shift a layer: as fine as a typical channel allows; a channel with larger weights gets a smaller scale
    shift = int(np.clip(np.floor(np.log2(32767 / (4 * np.median(need)))), 0, 15))
    scale = np.minimum(scale, 32767 / (size * 2.0 ** shift + 1e-12))
    ints = np.rint(w / scale_in * scale[:, None] * 2.0 ** shift).astype(np.int64)
    assert np.abs(ints).max() <= 32767
    b = np.rint(bias * scale)
    assert np.abs(b).max() <= 32767
    return net.Conv(ints, b.astype(np.int64), shift, net.LEAK if act else 0), scale


def quantise(net_, top):
    """name -> Conv or (Conv, Conv), and name -> the scales of its channels"""
    out, scale = {}, {'image': np.full(3, 256.0)}
    for n in net_.layers:
        s, p = np.concatenate([scale[i.rstrip('^')] for i in n.inputs]), net_.parts[n.name]

        def one(conv, scale_in, k):
            w, b = folded(conv)
            return whole(ordered(n.kind, w).cpu().numpy(), b.cpu().numpy(), scale_in, top[n.name, k], conv.norm is not None)
        if n.kind == 'stem':
            out[n.name], scale[n.name] = one(p, np.tile(np.repeat(s, 3), 3), 0)
        elif n.kind == 'dsc':
            a, mid = one(p[0], s[:, None], 0)
            b, scale[n.name] = one(p[1], mid, 1)
            out[n.name] = a, b
        else:
            out[n.name], scale[n.name] = one(p, s, 0)
    return out, scale


def save(path, weights, scale):
    flat = {}
    for name, c in weights.items():
        for i, c in enumerate(c if isinstance(c, tuple) else (c,)):
            flat |= {f'{name}.{i}.w': c.w.astype(np.int16), f'{name}.{i}.bias': c.bias.astype(np.int16),
                     f'{name}.{i}.shift': c.shift, f'{name}.{i}.leak': c.leak}
    np.savez(path, **flat, **{f'{h}.scale': scale[h] for h in net.HEADS})


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('data')
    a.add_argument('run', type=Path)
    a.add_argument('--fenykl', type=Path, help='a checkout of fenykl, branch feat-dsp')
    a.add_argument('--split', default='test', help='the pictures to measure on')
    a.add_argument('--calibrate', type=int, default=1024, help='training pictures that set the scales')
    a.add_argument('--pictures', type=int, help='measure on the first so many only')
    a.add_argument('--batch', type=int, default=32)
    a.add_argument('--workers', type=int, default=8)
    a = a.parse_args()
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    net_ = m.Detector().to(device).eval()
    net_.load_state_dict(torch.load(a.run / 'best.pt', map_location=device, weights_only=True))
    kw = dict(batch_size=a.batch, num_workers=a.workers)
    views = t.Pictures(a.data, 'train', True)
    pick = np.random.default_rng(1).permutation(len(views))[:a.calibrate]
    weights, scale = quantise(net_, peaks(net_, DataLoader(Subset(views, pick.tolist()), **kw), device))
    for old in a.run.glob('BIRD.*'):          # never beside weights they were not made from
        old.unlink()
    save(a.run / 'bird.npz', weights, scale)
    views = t.Pictures(a.data, a.split, False)
    held = DataLoader(Subset(views, range(min(len(views), a.pictures or len(views)))), **kw)
    engine = Integer(net_.layers, weights, device)
    by = {h: torch.tensor(1 / scale[h], device=device, dtype=torch.float32)[None, :, None, None] for h in net.HEADS}

    def as_engine(im):
        out = engine(im)
        return {h: out[h] * by[h] for h in net.HEADS}
    print('floating point: ', t.show(t.measure(net_, held, device)))
    print('whole numbers:  ', t.show(t.measure(as_engine, held, device)))
    print(f'sums that passed 16 bits and were cut: {int(engine.over)}')
    # the same picture through net.py, the model the engine program is checked against
    im = next(iter(held))[0][:1]
    want = net.run(net_.layers, weights, im[0].permute(1, 2, 0).numpy())
    got = engine(im.to(device))
    same = all((got[n.name][0].cpu().numpy() == want[n.name]).all() for n in net_.layers)
    print('the two whole-number models agree' if same else 'THE TWO WHOLE-NUMBER MODELS DIFFER')
    if a.fenykl and same:
        sys.path.insert(0, str(a.fenykl / 'py'))
        import package
        print(package.write(a.run, weights, scale, *((Path(a.data) / f'train-{x}.json').exists() for x in ('eyes', 'heads'))))
    sys.exit(not same)


if __name__ == '__main__':
    main()
