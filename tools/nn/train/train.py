#!/usr/bin/env python3
"""Train the bird detector: python train.py DATA RUN [--epochs 60]. Goes on from RUN/last.pt if it is there.

With SPLIT-eyes.json (eyes.py) beside the lists of boxes it learns the eyes too."""
import argparse
import json
import math
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import cv2
import numpy as np
import torch
from PIL import Image
from torch.utils.data import DataLoader, Dataset, WeightedRandomSampler

import camera
import model as m
from model import net

MOST = 32                                    # boxes a picture
LEAST = 6                                    # a bird under this many pixels (after scaling) is not judged
EYE_LEAST = 24                               # nor the eye of a bird under this size: it is not a pixel wide
HEAD_LEAST = 16

SMALL = 640          # the longer side of the copies that small.py makes


def bars(im, b, e, d, size, where, flip=False, fine=1.0):
    """The picture with its birds, as Live View or a part of it shows them. size: (width, height) of the part in Live View's
    pixels; where: scale, and the picture's point at the part's corner. b: birds, e: eyes, d: heads (see Pictures.read)"""
    (width, height), (scale, x, y) = size, where
    a = np.float32([[scale, 0, -x * scale], [0, scale, -y * scale]])
    k = scale * fine                         # fine: over 1, thin lines alias, as Live View's
    if k < 0.8:
        small = cv2.resize(im, None, fx=k, fy=k, interpolation=cv2.INTER_AREA)
        a[0, 0] /= small.shape[1] / im.shape[1]
        a[1, 1] /= small.shape[0] / im.shape[0]
        im = small
    out = cv2.warpAffine(im, a, (width, height), flags=cv2.INTER_LINEAR)
    b, e, d = b.copy(), e.copy(), d.copy()
    b[:, :4] = (b[:, :4] - [x, y, x, y]) * scale
    e[:, :2] = (e[:, :2] - [x, y]) * scale
    d[:, :2] = (d[:, :2] - [x, y]) * scale
    d[:, 2] *= scale
    if flip:
        out = out[:, ::-1]
        b[:, [0, 2]] = width - b[:, [2, 0]]
        e[:, 0], d[:, 0] = width - e[:, 0], width - d[:, 0]
    return out, b, e, d


def judged(b, e, d, k, width=net.WIDTH, height=net.HEIGHT, x=0, y=0):
    """Birds, eyes and heads in the network's pixels (times k), cut at the frame, and which of them count"""
    b, e, d = b.copy(), e.copy(), d.copy()
    b[:, :4] *= k
    e[:, :2] *= k
    d[:, :3] *= k
    full = b[:, :4]
    area = (full[:, 2] - full[:, 0]) * (full[:, 3] - full[:, 1])
    c = full.clip(0, [width, height, width, height])
    left = (c[:, 2] - c[:, 0]) * (c[:, 3] - c[:, 1]) / np.maximum(area, 1e-6)
    keep = left > 0.02
    ign = (b[:, 4] > 0) | (left < 0.3) | (np.minimum(c[:, 2] - c[:, 0], c[:, 3] - c[:, 1]) < LEAST)
    size = np.sqrt(np.maximum(area, 0))
    eyes, heads = (b[:, 5] > 0) & (size >= EYE_LEAST) & keep, (b[:, 6] > 0) & (size >= HEAD_LEAST) & keep

    def some(p, known):
        sizes = dict(zip(b[known, 7], size[known]))
        p = p[[j in sizes for j in p[:, 3]]]
        p = p[(p[:, 0] >= 0) & (p[:, 0] < width) & (p[:, 1] >= 0) & (p[:, 1] < height)]
        return p, sizes
    e, sizes = some(e, eyes)
    e[:, 2] = [sizes[j] for j in e[:, 3]]
    d, _ = some(d, heads)
    out = np.concatenate([c, ign[:, None], (eyes * b[:, 5])[:, None], heads[:, None], b[:, 7:]], 1)[keep]
    for p in (out[:, 0], out[:, 2], e[:, 0], d[:, 0]):
        p += x
    for p in (out[:, 1], out[:, 3], e[:, 1], d[:, 1]):
        p += y
    return out.astype(np.float32), e.astype(np.float32), d.astype(np.float32)


def packed(im, b, e, d):
    b = b[np.argsort(b[:, 4], kind='stable')][:MOST]
    out = [np.zeros((MOST, 8), np.float32), np.zeros((MOST, 4), np.float32), np.zeros((MOST, 4), np.float32)]
    out[0][:len(b)] = b
    for to, p in zip(out[1:], (e, d)):
        p = p[np.isin(p[:, 3], b[:, 7])][:MOST]
        to[:len(p)] = p
    return torch.from_numpy(np.ascontiguousarray(im[:, :, ::-1].transpose(2, 0, 1))), *map(torch.from_numpy, out)


class Pictures(Dataset):
    """Pictures as the camera gives them to the network (camera.py). Training: a random view of a picture, or of four side by
    side, or a closer look. Else the whole picture, or (`near`) the closer look at each bird small enough for one and at the
    middle of the pictures without birds; `hard`: with Live View's sharpening, contrast and stripes, the same every time"""

    def __init__(self, data, split, train, near=False, hard=False, share=0.35):
        self.folder, self.train, self.near, self.hard, self.share = Path(data) / split, train, near, hard, share
        self.items = sorted(json.loads((Path(data) / f'{split}.json').read_text()).items())
        self.eyes, self.heads = ({}, {})
        for what in ('eyes', 'heads'):
            path = Path(data) / f'{split}-{what}.json'
            setattr(self, what, json.loads(path.read_text()) if path.exists() else {})
        path = Path(data) / f'{split}-sizes.json'              # so that a view needs to open each file once
        if not path.exists():
            with ThreadPoolExecutor(16) as pool:
                path.write_text(json.dumps(dict(pool.map(self.measured, [n for n, _ in self.items]))))
        self.sizes = json.loads(path.read_text())
        path = Path(data) / f'{split}-pack.json'
        self.pack, self.packed = json.loads(path.read_text()) if train and path.exists() else {}, None
        self.close = -1                      # set for the last epochs: single pictures only
        self.shots = [(i, -1) for i in range(len(self.items))]
        if near and not train:
            self.shots = []
            for i, (name, boxes) in enumerate(self.items):
                if not boxes:
                    self.shots.append((i, -1))
                    continue
                w, h = self.sizes[name]
                s = min(camera.LIVE[0] / w, camera.LIVE[1] / h)
                for k, x in enumerate(boxes):
                    if not x[4] and (x[2] - x[0]) * w * s < camera.LIVE[0] / 4 and (x[3] - x[1]) * h * s < camera.LIVE[1] / 4:
                        self.shots.append((i, k))

    def measured(self, name):
        with Image.open(self.folder / f'{name}.jpg') as f:     # reads the size only
            return name, f.size

    def __len__(self):
        return len(self.shots)

    def read(self, i, need=1e9):
        """need: the length of the longer side that is of use. A JPEG at half its size decodes several times faster.
        Gives the picture; birds x0 y0 x1 y1, not judged, eyes known (0.5: those given, but there may be more), head known, number; eyes x, y, 0, number; heads x, y,
        side, number"""
        name, boxes = self.items[i]
        path, how = str(self.folder / f'{name}.jpg'), cv2.IMREAD_COLOR
        if need <= 1.3 * SMALL and name in self.pack:
            if self.packed is None:          # each worker opens its own
                self.packed = open(self.folder.with_suffix('.pack'), 'rb', buffering=0)
            at, size = self.pack[name]
            self.packed.seek(at)
            how = cv2.IMREAD_REDUCED_COLOR_2 if 2 * need <= SMALL else cv2.IMREAD_COLOR
            im = cv2.imdecode(np.frombuffer(self.packed.read(size), np.uint8), how | cv2.IMREAD_IGNORE_ORIENTATION)
        else:
            if max(self.sizes[name]) >= 2 * need:
                how = cv2.IMREAD_REDUCED_COLOR_2
            im = cv2.imread(path, how | cv2.IMREAD_IGNORE_ORIENTATION)
        h, w = im.shape[:2]
        eyes, heads = (x.get(name) or [None] * len(boxes) for x in (self.eyes, self.heads))
        b = np.array([[*x, 0 if e is None else 0.5 if None in e else 1, d is not None, k] for k, (x, e, d) in enumerate(zip(boxes, eyes, heads))],
                     np.float64).reshape(-1, 8)
        e = np.array([[*p, 0, k] for k, ps in enumerate(eyes) for p in ps or () if p], np.float64).reshape(-1, 4)
        d = np.array([[(q[0] + q[2]) / 2 * w, (q[1] + q[3]) / 2 * h, ((q[2] - q[0]) * w * (q[3] - q[1]) * h) ** 0.5, k]
                      for k, q in enumerate(heads) if q], np.float64).reshape(-1, 4)
        b[:, [0, 2]] *= w
        b[:, [1, 3]] *= h
        e[:, :2] *= [w, h]
        return im, b, e, d

    def random_view(self, i, size, rng, bird=None):
        """A part of the picture that fills `size`: a small bird must not be known by black round it. bird: the sizes (least,
        most) wanted of one, in Live View's pixels; now and then the whole picture with black beside it, as other shapes have"""
        width, height = size
        name, boxes = self.items[i]
        w, h = self.sizes[name]
        cover = max(width / w, height / h)
        scale, flip = cover * math.exp(rng.uniform(0, math.log(2.5))), rng.random() < 0.5
        t = None
        birds = [x for x in boxes if not x[4]]
        if birds and rng.random() < 0.85:                     # keep a bird in the frame
            t = birds[rng.integers(len(birds))]
            t = t[0] * w, t[1] * h, t[2] * w, t[3] * h
            if bird:
                side = math.sqrt(max((t[2] - t[0]) * (t[3] - t[1]), 1))
                scale = math.exp(rng.uniform(*map(math.log, bird))) / side
        if not bird and rng.random() < 0.15:
            scale, t = min(width / w, height / h), None
            x, y = (w - width / scale) / 2, (h - height / scale) / 2
        else:
            scale = max(min(scale, 1.4), cover)
            spot = rng.uniform(0.15, 0.85, 2) if rng.random() < 0.6 else rng.uniform(0.35, 0.65, 2)
            px, py = (rng.uniform(t[0], t[2]), rng.uniform(t[1], t[3])) if t else (rng.uniform(0, w), rng.uniform(0, h))
            x = min(max(px - spot[0] * width / scale, 0), w - width / scale)
            y = min(max(py - spot[1] * height / scale, 0), h - height / scale)
        im, b, e, d = self.read(i, max(w, h) * scale)
        k = im.shape[1] / w                  # read at half its size
        return bars(im, b, e, d, size, (scale / k, x * k, y * k), flip, float(rng.uniform(1, 1.8)))

    def training(self, i):
        rng = np.random.default_rng()
        near = rng.random() < self.share
        w, h = camera.NEAR if near else camera.LIVE
        k = net.WIDTH / w
        if self.close < 0 and rng.random() < (0.3 if near else 0.55):          # pictures side by side: small birds
            n = 2 if near or rng.random() < 0.65 else 3
            xs, ys = [round(w * q / n) for q in range(n + 1)], [round(h * q / n) for q in range(n + 1)]
            im, parts = np.zeros((h, w, 3), np.uint8), []
            for q in range(n * n):
                (x, to), (y, down) = xs[q % n:q % n + 2], ys[q // n:q // n + 2]
                im[y:down, x:to], *part = self.random_view(i if q == 0 else int(rng.integers(len(self))), (to - x, down - y), rng)
                part = judged(*part, k, (to - x) * k, (down - y) * k, x * k, y * k)
                for p in part:
                    p[:, -1] += 1000 * q
                parts.append(part)
            marks = [np.concatenate(p) for p in zip(*parts)]
        else:
            im, *marks = self.random_view(i, (w, h), rng, (12, 200) if near else None)
            marks = judged(*marks, k)
        return packed(camera.front(colours(camera.look(im, rng), rng)), *marks)

    def __getitem__(self, i):
        if self.train:
            return self.training(i)
        i, k = self.shots[i]
        im, b, e, d = self.read(i)
        h, w = im.shape[:2]
        s = min(camera.LIVE[0] / w, camera.LIVE[1] / h)
        size = camera.NEAR if self.near else camera.LIVE
        x, y = ((b[k, 0] + b[k, 2]) / 2, (b[k, 1] + b[k, 3]) / 2) if k >= 0 else (w / 2, h / 2)
        if not self.near:
            x, y = w / 2, h / 2
        x, y = x - size[0] / 2 / s, y - size[1] / 2 / s
        if self.near:                        # kept inside Live View's picture
            lead = (camera.LIVE[0] / s - w) / 2, (camera.LIVE[1] / s - h) / 2
            x = min(max(x, -lead[0]), w + lead[0] - size[0] / s)
            y = min(max(y, -lead[1]), h + lead[1] - size[1] / s)
            x = int((x + lead[0]) * s / 32) * 32 / s - lead[0]
        im, *marks = bars(im, b, e, d, size, (s, x, y))
        if self.hard:
            im = camera.look(np.ascontiguousarray(im), np.random.default_rng(i), 1.6)
        return packed(camera.front(im), *judged(*marks, net.WIDTH / size[0]))


def colours(im, rng):
    """Exposure, contrast, white balance and saturation as a live view changes them, and noise or blur now and then"""
    x = np.arange(256, dtype=np.float32) / 255
    gain = math.exp(rng.normal(0, 0.3))
    gamma = math.exp(rng.normal(0, 0.2))
    t = np.stack([(x * gain * math.exp(rng.normal(0, 0.08))).clip(0, 1) ** gamma * 255 for _ in range(3)], 1)
    im = cv2.LUT(im, t[None].round().astype(np.uint8))
    grey = cv2.cvtColor(cv2.cvtColor(im, cv2.COLOR_BGR2GRAY), cv2.COLOR_GRAY2BGR)
    k = 0.0 if rng.random() < 0.05 else math.exp(rng.normal(0, 0.3))
    im = cv2.addWeighted(im, k, grey, 1 - k, 0)
    if rng.random() < 0.15:
        noise = np.zeros(im.shape, np.int16)
        cv2.randn(noise, 0, float(rng.uniform(2, 16)))
        im = cv2.add(im, noise, dtype=cv2.CV_8U)
    elif rng.random() < 0.15:
        im = cv2.GaussianBlur(im, (0, 0), float(rng.uniform(0.5, 1.8)))
    return im


def again(im, b, e, d):
    """The same batch turned left to right, in another light: a step more for no more decoding"""
    n, wide = len(im), im.shape[3]
    gain = torch.randn(n, 1, 1, 1, device=im.device).mul(0.25).exp() * torch.randn(n, 3, 1, 1, device=im.device).mul(0.06).exp()
    im = (im.flip(3).float().div(255).mul(gain).clamp(0, 1) ** torch.randn(n, 1, 1, 1, device=im.device).mul(0.15).exp() * 255)
    b, e, d = b.clone(), e.clone(), d.clone()
    real = b[..., 2] > b[..., 0]
    b[..., [0, 2]] = torch.where(real[..., None], wide - b[..., [2, 0]], b[..., [0, 2]])
    for p in (e, d):
        p[..., 0] = torch.where(p[..., 2] > 0, wide - p[..., 0], p[..., 0])
    return im.round().to(torch.uint8), b, e, d


def batches(loader, device, echo):
    """Each batch, and `echo` - 1 times one of the last 24 again"""
    kept = []
    for x in loader:
        x = [v.to(device, non_blocking=True) for v in x]
        yield x
        if echo > 1:
            kept = kept[-23:] + [x]
            for _ in range(echo - 1):
                yield again(*kept[int(torch.randint(len(kept), ()))])


@torch.no_grad()
def measure(run, loader, device):
    """`run`: pictures -> heads"""
    r = m.Measure()
    for im, b, e, d in loader:
        heads = run(im.to(device, non_blocking=True).float())
        s, box, _, _ = m.decode(heads)
        raw, box_ = s.cpu(), box.cpu()
        s, box = s.sigmoid(), box.clamp(min=0)
        eye, place, mid = (t.cpu() for t in m.eye_cells(heads))
        eye_raw, eye = eye, eye.sigmoid()
        skull = [t.cpu() for t in m.skull_cells(heads)[:3]] if heads[net.EYES].shape[1] > net.SIDE else None
        for k in range(len(im)):
            real = b[k][:, 2] > b[k][:, 0]
            ign = b[k][:, 4] > 0
            found = [t.cpu() for t in m.nms(s[k], box[k])]
            r.add(*found, b[k][real & ~ign, :4], b[k][real & ign, :4])
            r.camera(raw[k], box_[k], eye_raw[k], place[k], b[k][real & ~ign, :4], b[k][real & ign, :4])
            birds = b[k][real & ~ign & (b[k][:, 5] == 1)]
            r.add_eyes(*found, eye[k], place[k], mid, birds[:, :4],
                       [e[k][(e[k][:, 2] > 0) & (e[k][:, 3] == j), :2] for j in birds[:, 7]])
            if skull:
                birds = b[k][real & ~ign & (b[k][:, 6] > 0)]
                r.add_skulls(*found, skull[0][k].sigmoid(), skull[1][k], skull[2][k], mid, birds[:, :4],
                             [d[k][(d[k][:, 2] > 0) & (d[k][:, 3] == j), :3] for j in birds[:, 7]])
    return r.result()


def show(r):
    return '  '.join(f'{k} {v:.3f}' for k, v in r.items())


def main():
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument('data')
    a.add_argument('run', type=Path)
    a.add_argument('--epochs', type=int, default=60)
    a.add_argument('--batch', type=int, default=64)
    a.add_argument('--rate', type=float, default=2e-3)
    a.add_argument('--workers', type=int, default=12)
    a.add_argument('--eye', type=float, default=0.5, help='weight of the eyes beside the boxes')
    a.add_argument('--head', type=float, default=0.3, help='weight of the heads')
    a.add_argument('--fit', type=float, default=2.5, help='weight of how well the boxes fit')
    a.add_argument('--small', type=float, default=0, help='more weight on small birds: (96 / size) to this power, up to 3')
    a.add_argument('--near', type=float, default=0.35, help='the share of closer looks')
    a.add_argument('--echo', type=int, default=1, help='steps for each batch decoded')
    a.add_argument('--wide', type=int, default=1, help='a network so many times wider, to teach the real one')
    a.add_argument('--teacher', type=Path, help='the best.pt of such a one: learn from it beside the marked pictures')
    a.add_argument('--weights', type=Path, help='how often each picture comes (weigh.py)')
    a.add_argument('--start', type=Path, help="a trained network's best.pt to begin with")
    a = a.parse_args()
    a.run.mkdir(parents=True, exist_ok=True)
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    if device == 'cpu':
        print('No graphics card found by PyTorch: this will take days. See README.md, step 1.')
    torch.backends.cudnn.benchmark = True
    torch.set_float32_matmul_precision('high')
    cv2.setNumThreads(0)
    train = Pictures(a.data, 'train', True, share=a.near)
    held = {k: Pictures(a.data, 'validation', False, near=k == 'near') for k in ('whole', 'near')}
    kw = dict(num_workers=a.workers, pin_memory=device == 'cuda', persistent_workers=False)
    held = {k: DataLoader(v, a.batch, **kw) for k, v in held.items()}
    net_ = m.Detector(m.wider(a.wide)).to(device, memory_format=torch.channels_last)
    teacher = None
    if a.teacher:
        state = torch.load(a.teacher, map_location=device, weights_only=True)
        teacher = m.Detector(m.wider(m.times(state))).to(device, memory_format=torch.channels_last).eval().requires_grad_(False)
        teacher.load_state_dict(state)
    decay = [p for p in net_.parameters() if p.ndim > 1]
    rest = [p for p in net_.parameters() if p.ndim <= 1]
    best = torch.optim.AdamW([{'params': decay, 'weight_decay': 0.02}, {'params': rest, 'weight_decay': 0}], a.rate)
    mean = torch.optim.swa_utils.AveragedModel(
        net_, avg_fn=lambda old, new, n: old + (new - old) * (1 - min(0.9998, (1 + n) / (10 + n))), use_buffers=True)
    per = len(train) // a.batch * a.echo
    if not per:
        raise SystemExit(f'{len(train)} training pictures, fewer than one batch of {a.batch}')
    first, steps, top = 0, per * a.epochs, 0.0
    if a.start:
        m.load(net_, torch.load(a.start, map_location=device, weights_only=True))
        mean.module.load_state_dict(net_.state_dict())
    last = a.run / 'last.pt'
    if last.exists():
        c = torch.load(last, map_location=device, weights_only=True)
        net_.load_state_dict(c['net'])
        mean.load_state_dict(c['mean'])
        best.load_state_dict(c['best'])
        first, top = c['epoch'], c['top']
        print(f'going on after epoch {first}')
    for epoch in range(first, a.epochs):
        train.close = 1 if epoch >= a.epochs * 0.85 else -1
        order = dict(shuffle=True)
        if a.weights:
            w = json.loads(a.weights.read_text())
            order = dict(sampler=WeightedRandomSampler([w.get(n, 1.0) for n, _ in train.items], len(train)))
        loader = DataLoader(train, a.batch, drop_last=True, **order, **kw)
        net_.train()
        seen, begin = torch.zeros(5, device=device), time.time()
        for i, (im, b, e, d) in enumerate(batches(loader, device, a.echo)):
            step = epoch * per + i
            rate = a.rate * min(1, (step + 1) / min(1000, steps // 10 + 1)) * (0.01 + 0.99 * (1 + math.cos(math.pi * step / steps)) / 2)
            for g in best.param_groups:
                g['lr'] = rate
            im = im.float().to(memory_format=torch.channels_last)
            with torch.autocast(device, torch.bfloat16, enabled=device == 'cuda'):
                heads = net_(im)
                shown = teacher(im) if teacher else None
            parts = m.loss(heads, b[..., :4], b[..., 4] > 0, weight=a.fit, small=a.small)
            eye = m.eye_loss(heads, e[..., :3], b[..., :4] * (b[..., 5:6] < 1))
            skull = m.skull_loss(heads, d[..., :3], b[..., :4] * (b[..., 6:7] == 0))
            total = parts[0] + a.eye * eye + a.head * skull
            if teacher:
                total = total + m.taught(heads, shown)
            best.zero_grad(set_to_none=True)
            total.backward()
            torch.nn.utils.clip_grad_norm_(net_.parameters(), 10.0)
            best.step()
            mean.update_parameters(net_)
            seen += torch.stack([total.detach(), *parts[1:], eye.detach(), skull.detach()])
            if i % 100 == 99:
                t = time.time() - begin
                print(f'\r  epoch {epoch + 1}: {i + 1}/{per}, {(i + 1) * a.batch / a.echo / t:.0f} pictures/s ', end='', flush=True)
        line = f'\repoch {epoch + 1}/{a.epochs}: loss {" ".join(f"{x:.3f}" for x in (seen / per).tolist())}'
        if epoch % 5 == 4 or epoch + 1 == a.epochs:
            r = {k: measure(mean.module.eval(), v, device) for k, v in held.items()}
            line += ''.join(f'\n   {k}: {show(v)}' for k, v in r.items())
            good = sum(v['found'] + v['all'] + 0.5 * (v.get('eye', 0) + v.get('head', 0)) for v in r.values())
            if good >= top:
                top = good
                torch.save(mean.module.state_dict(), a.run / 'best.pt')
        line += f'  {(time.time() - begin) / 60:.1f} min'
        print(line, flush=True)
        with open(a.run / 'log.txt', 'a') as f:
            f.write(line.strip() + '\n')
        part = a.run / 'last.part'
        torch.save(dict(net=net_.state_dict(), mean=mean.state_dict(), best=best.state_dict(), epoch=epoch + 1, top=top), part)
        part.replace(last)


if __name__ == '__main__':
    main()
