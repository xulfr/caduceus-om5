#!/usr/bin/env python3
"""Train the bird detector: python train.py DATA RUN [--epochs 60]. Goes on from RUN/last.pt if it is there.

With SPLIT-eyes.json (eyes.py) beside the lists of boxes it learns the eyes too."""
import argparse
import json
import math
import time
from pathlib import Path

import cv2
import numpy as np
import torch
from PIL import Image
from torch.utils.data import DataLoader, Dataset

import model as m
from model import net

MOST = 32                                    # boxes a picture
LEAST = 6                                    # a bird under this many pixels (after scaling) is not judged
EYE_LEAST = 24                               # nor the eye of a bird under this size: it is not a pixel wide


class Pictures(Dataset):
    """Training: a random view of a picture, or of four side by side. Else the whole picture, scaled into the frame"""

    def __init__(self, data, split, train):
        self.folder, self.train = Path(data) / split, train
        self.items = sorted(json.loads((Path(data) / f'{split}.json').read_text()).items())
        path = Path(data) / f'{split}-eyes.json'
        self.eyes = json.loads(path.read_text()) if path.exists() else {}
        self.close = -1                      # set for the last epochs: single pictures only

    def __len__(self):
        return len(self.items)

    def read(self, i, need=1e9):
        """need: the length of the longer side that is of use. A JPEG at half its size decodes several times faster"""
        name, boxes = self.items[i]
        path, how = str(self.folder / f'{name}.jpg'), cv2.IMREAD_COLOR
        if need <= 512:
            with Image.open(path) as f:      # reads the size only
                if max(f.size) >= 2 * need:
                    how = cv2.IMREAD_REDUCED_COLOR_2
        im = cv2.imread(path, how | cv2.IMREAD_IGNORE_ORIENTATION)
        known = self.eyes.get(name) or [None] * len(boxes)
        # x0 y0 x1 y1, not judged, eyes known, a number the eyes refer to
        b = np.array([[*x, e is not None, k] for k, (x, e) in enumerate(zip(boxes, known))], np.float32).reshape(-1, 7)
        e = np.array([[*p, 0, k] for k, ps in enumerate(known) for p in ps or ()], np.float32).reshape(-1, 4)
        b[:, [0, 2]] *= im.shape[1]
        b[:, [1, 3]] *= im.shape[0]
        e[:, :2] *= [im.shape[1], im.shape[0]]
        return im, b, e

    @staticmethod
    def view(im, b, e, width, height, scale, x, y, flip=False):
        """The picture times `scale` with its point (x, y) at the frame's corner"""
        a = np.float32([[scale, 0, -x * scale], [0, scale, -y * scale]])
        if scale < 0.6:                      # without this, thin lines alias
            k = max(0.5, scale)
            small = cv2.resize(im, None, fx=k, fy=k, interpolation=cv2.INTER_AREA)
            a[0, 0] /= small.shape[1] / im.shape[1]
            a[1, 1] /= small.shape[0] / im.shape[0]
            im = small
        out = cv2.warpAffine(im, a, (width, height), flags=cv2.INTER_LINEAR)
        full = (b[:, :4] - [x, y, x, y]) * scale
        area = (full[:, 2] - full[:, 0]) * (full[:, 3] - full[:, 1])
        c = full.clip(0, [width, height, width, height])
        left = (c[:, 2] - c[:, 0]) * (c[:, 3] - c[:, 1]) / np.maximum(area, 1e-6)
        keep = left > 0.02
        c, ign = c[keep], (b[keep, 4] > 0) | (left[keep] < 0.3)
        ign |= np.minimum(c[:, 2] - c[:, 0], c[:, 3] - c[:, 1]) < LEAST
        size = np.sqrt(np.maximum(area[keep], 0))
        known = (b[keep, 5] > 0) & (size >= EYE_LEAST)
        e = e.copy()
        e[:, :2] = (e[:, :2] - [x, y]) * scale
        sizes = dict(zip(b[keep, 6][known], size[known]))
        e = e[[k in sizes for k in e[:, 3]]]
        e[:, 2] = [sizes[k] for k in e[:, 3]]
        e = e[(e[:, 0] >= 0) & (e[:, 0] < width) & (e[:, 1] >= 0) & (e[:, 1] < height)]
        if flip:
            out, c = out[:, ::-1], np.stack([width - c[:, 2], c[:, 1], width - c[:, 0], c[:, 3]], 1)
            e[:, 0] = width - e[:, 0]
        return out, np.concatenate([c, ign[:, None], known[:, None], b[keep, 6:]], 1).astype(np.float32), e.astype(np.float32)

    def random_view(self, i, width, height, rng):
        zoom = math.exp(rng.uniform(math.log(0.5), math.log(2.5)))
        im, b, e = self.read(i, max(width, height) * zoom)
        h, w = im.shape[:2]
        fit = min(width / w, height / h)
        birds = b[b[:, 4] == 0]
        scale = fit * zoom
        if len(birds) and rng.random() < 0.8:                 # keep a bird in the frame
            t = birds[rng.integers(len(birds))]
            px, py = rng.uniform(t[0], t[2]), rng.uniform(t[1], t[3])
        else:
            px, py = rng.uniform(0, w), rng.uniform(0, h)
        spot = rng.uniform(0.15, 0.85, 2)
        return self.view(im, b, e, width, height, scale, px - spot[0] * width / scale, py - spot[1] * height / scale,
                         rng.random() < 0.5)

    def __getitem__(self, i):
        w, h = net.WIDTH, net.HEIGHT
        if not self.train:
            im, b, e = self.read(i)
            s = min(w / im.shape[1], h / im.shape[0])
            im, b, e = self.view(im, b, e, w, h, s, (im.shape[1] - w / s) / 2, (im.shape[0] - h / s) / 2)
        else:
            rng = np.random.default_rng()
            if self.close < 0 and rng.random() < 0.5:
                im, parts, eyes = np.zeros((h, w, 3), np.uint8), [], []
                for q in range(4):
                    x, y = q % 2 * w // 2, q // 2 * h // 2
                    a, b, e = self.random_view(i if q == 0 else int(rng.integers(len(self))), w // 2, h // 2, rng)
                    im[y:y + h // 2, x:x + w // 2] = a
                    parts.append(b + np.float32([x, y, x, y, 0, 0, 1000 * q]))
                    eyes.append(e + np.float32([x, y, 0, 1000 * q]))
                b, e = np.concatenate(parts), np.concatenate(eyes)
            else:
                im, b, e = self.random_view(i, w, h, rng)
            im = colours(im, rng)
        b = b[np.argsort(b[:, 4], kind='stable')][:MOST]
        boxes, eyes = np.zeros((MOST, 7), np.float32), np.zeros((MOST, 4), np.float32)
        boxes[:len(b)] = b
        e = e[np.isin(e[:, 3], b[:, 6])][:MOST]
        eyes[:len(e)] = e
        return (torch.from_numpy(np.ascontiguousarray(im[:, :, ::-1].transpose(2, 0, 1))), torch.from_numpy(boxes),
                torch.from_numpy(eyes))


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


@torch.no_grad()
def measure(run, loader, device):
    """`run`: pictures -> heads"""
    r = m.Measure()
    for im, b, e in loader:
        heads = run(im.to(device, non_blocking=True).float())
        s, box, _, _ = m.decode(heads)
        s, box = s.sigmoid(), box.clamp(min=0)
        eye, place, mid = (t.cpu() for t in m.eye_cells(heads))
        eye = eye.sigmoid()
        for k in range(len(im)):
            real = b[k][:, 2] > b[k][:, 0]
            ign = b[k][:, 4] > 0
            found = [t.cpu() for t in m.nms(s[k], box[k])]
            r.add(*found, b[k][real & ~ign, :4], b[k][real & ign, :4])
            birds = b[k][real & ~ign & (b[k][:, 5] > 0)]
            r.add_eyes(*found, eye[k], place[k], mid, birds[:, :4],
                       [e[k][(e[k][:, 2] > 0) & (e[k][:, 3] == j), :2] for j in birds[:, 6]])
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
    a.add_argument('--start', type=Path, help="a trained network's best.pt to begin with")
    a = a.parse_args()
    a.run.mkdir(parents=True, exist_ok=True)
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    if device == 'cpu':
        print('No graphics card found by PyTorch: this will take days. See README.md, step 1.')
    torch.backends.cudnn.benchmark = True
    torch.set_float32_matmul_precision('high')
    cv2.setNumThreads(0)
    train, held = Pictures(a.data, 'train', True), Pictures(a.data, 'validation', False)
    kw = dict(num_workers=a.workers, pin_memory=device == 'cuda', persistent_workers=False)
    held = DataLoader(held, a.batch, **kw)
    net_ = m.Detector().to(device, memory_format=torch.channels_last)
    decay = [p for p in net_.parameters() if p.ndim > 1]
    rest = [p for p in net_.parameters() if p.ndim <= 1]
    best = torch.optim.AdamW([{'params': decay, 'weight_decay': 0.02}, {'params': rest, 'weight_decay': 0}], a.rate)
    mean = torch.optim.swa_utils.AveragedModel(
        net_, avg_fn=lambda old, new, n: old + (new - old) * (1 - min(0.9998, (1 + n) / (10 + n))), use_buffers=True)
    per = len(train) // a.batch
    if not per:
        raise SystemExit(f'{len(train)} training pictures, fewer than one batch of {a.batch}')
    first, steps, top = 0, per * a.epochs, 0.0
    if a.start:
        net_.load_state_dict(torch.load(a.start, map_location=device, weights_only=True))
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
        loader = DataLoader(train, a.batch, shuffle=True, drop_last=True, **kw)
        net_.train()
        seen, begin = torch.zeros(4, device=device), time.time()
        for i, (im, b, e) in enumerate(loader):
            step = epoch * per + i
            rate = a.rate * min(1, (step + 1) / min(1000, steps // 10 + 1)) * (0.01 + 0.99 * (1 + math.cos(math.pi * step / steps)) / 2)
            for g in best.param_groups:
                g['lr'] = rate
            im = im.to(device, non_blocking=True).float().to(memory_format=torch.channels_last)
            b, e = b.to(device, non_blocking=True), e.to(device, non_blocking=True)
            with torch.autocast(device, torch.bfloat16, enabled=device == 'cuda'):
                heads = net_(im)
            parts = m.loss(heads, b[..., :4], b[..., 4] > 0)
            eye = m.eye_loss(heads, e[..., :3], b[..., :4] * (b[..., 5:6] == 0))
            total = parts[0] + a.eye * eye
            best.zero_grad(set_to_none=True)
            total.backward()
            torch.nn.utils.clip_grad_norm_(net_.parameters(), 10.0)
            best.step()
            mean.update_parameters(net_)
            seen += torch.stack([total.detach(), *parts[1:], eye.detach()])
            if i % 100 == 99:
                t = time.time() - begin
                print(f'\r  epoch {epoch + 1}: {i + 1}/{per}, {(i + 1) * a.batch / t:.0f} pictures/s ', end='', flush=True)
        line = f'\repoch {epoch + 1}/{a.epochs}: loss {" ".join(f"{x:.3f}" for x in (seen / per).tolist())}'
        if epoch % 5 == 4 or epoch + 1 == a.epochs:
            r = measure(mean.module.eval(), held, device)
            line += '  held out: ' + show(r)
            good = r['all'] + r.get('eye', 0)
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
