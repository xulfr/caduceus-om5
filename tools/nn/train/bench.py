#!/usr/bin/env python3
"""Networks side by side on the same pictures, as the camera would see them (camera.py): python bench.py DATA RUN [RUN ...]

Whole: the whole picture. Near: the closer look at small birds, and at the middle of pictures without any. Hard: with Live
View's sharpening, contrast and stripes. `found`: the first box is right, at a score 13 % of the empty pictures pass."""
import argparse
import json
from pathlib import Path

import torch
from torch.utils.data import DataLoader

import model as m
import train as t

SHOW = ('found', 'found at 5 %', 'found under 48', 'all', 'small', 'medium', 'large', 'tight', 'loose', 'eye', 'eye small', 'eye claimed, none shows',
        'head', 'head claimed, none shows', 'least', 'least at 5 %')


def network(path, device):
    state = torch.load(path, map_location=device, weights_only=True)
    n = m.Detector(m.wider(m.times(state))).to(device).eval()
    m.load(n, state)
    if len(state['parts.h8.conv.bias']) <= m.net.SIDE:         # a network without the birds' heads
        run = lambda im: {h: v[:, :m.net.HEAD] for h, v in n(im).items()}     # noqa: E731
        return run
    return n


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('data')
    a.add_argument('runs', nargs='+', type=Path)
    a.add_argument('--split', default='test')
    a.add_argument('--workers', type=int, default=8)
    a = a.parse_args()
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    nets = {r.name: network(r / 'best.pt', device) for r in a.runs if (r / 'best.pt').exists()}
    assert nets, 'no best.pt in any of them'
    for near in (False, True):
        for hard in (False, True):
            held = DataLoader(t.Pictures(a.data, a.split, False, near=near, hard=hard), 64, num_workers=a.workers)
            title = f'{"near" if near else "whole"}{", hard" if hard else ""}'
            out = {k: t.measure(n, held, device) for k, n in nets.items()}
            print(f'\n{title} ({a.split}, {len(held.dataset)} pictures)')
            print(f'{"":28}' + ''.join(f'{k:>14}' for k in out))
            for what in SHOW:
                if any(what in r for r in out.values()):
                    print(f'{what:28}' + ''.join(f'{r[what]:14.3f}' if what in r else f'{"-":>14}' for r in out.values()), flush=True)
            for k, r in out.items():
                with open(a.data + '/../bench.jsonl', 'a') as f:
                    f.write(json.dumps(dict(run=k, split=a.split, view=title, **r)) + '\n')


if __name__ == '__main__':
    main()
