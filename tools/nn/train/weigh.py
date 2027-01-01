#!/usr/bin/env python3
"""Which training pictures a network gets wrong: python weigh.py DATA RUN OUT.json, for train.py --weights OUT.json

Pictures without a bird that make it react, and birds it misses, come more often in the next training. The few empty
pictures it is surest about are left out: most of those have a bird that nobody marked."""
import argparse
import json
from pathlib import Path

import torch
from torch.utils.data import DataLoader

import bench
import model as m
import train as t


@torch.no_grad()
def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('data')
    a.add_argument('run', type=Path)
    a.add_argument('out', type=Path)
    a.add_argument('--sure', type=Path, nargs='+', default=[], help='lists (SPLIT.json) whose marked pictures are never left out:\n'
                   'an animal network is sure of many a bird, and that is its mistake, not a mark that is missing')
    a.add_argument('--workers', type=int, default=12)
    a = a.parse_args()
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    run, best = bench.network(a.run / 'best.pt', device), {}
    for near in (False, True):
        views = t.Pictures(a.data, 'train', False, near=near, hard=True)
        if near:                             # birds are judged on the whole picture
            views.shots = [x for x in views.shots if x[1] < 0]
        at = 0
        for im, b, *_ in DataLoader(views, 64, num_workers=a.workers):
            s, box, _, _ = m.decode(run(im.to(device).float()))
            for k in range(len(im)):
                name, boxes = views.items[views.shots[at][0]]
                at += 1
                real = (b[k][:, 2] > b[k][:, 0]) & (b[k][:, 4] == 0)
                if boxes and real.any():     # the least sure of its birds, by the best cell that fits it
                    fit = m.overlap(box[k].cpu()[:, None], b[k][real, :4][None])
                    best[name] = 'bird', float(torch.where(fit >= 0.5, s[k].cpu()[:, None], -9.0).amax(0).min())
                elif not boxes:
                    best[name] = 'none', max(float(s[k].max()), best.get(name, ('', -99.0))[1])
    sure = {n for p in a.sure for n, b in json.loads(p.read_text()).items() if b}
    out = {}
    none = sorted((s for w, s in best.values() if w == 'none'), reverse=True)
    if none:
        top, some = none[len(none) // 8], none[len(none) // 3]
    for name, (what, s) in best.items():
        if what == 'bird':
            out[name] = 2.0 if s < -0.4 else 1.0
        else:
            out[name] = 0.0 if s > 1.5 and name not in sure else 3.0 if s > top else 1.5 if s > some else 0.6
    a.out.write_text(json.dumps(out))
    print({w: sum(v == w for v in out.values()) for w in sorted(set(out.values()))})


if __name__ == '__main__':
    main()
