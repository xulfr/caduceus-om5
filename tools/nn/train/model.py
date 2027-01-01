"""The detector of ../net.py in PyTorch: the same layers, with batch normalisation while it learns (folded away on export).

Boxes (D171): a cell of a head with `s` picture pixels a cell, in column i and row j, gives
    centre x = (i + 0.5 + dx) * s,  centre y = (j + 0.5 + dy) * s,  width = w^2 * s,  height = h^2 * s,  score = sigmoid"""
import sys
from dataclasses import replace
from pathlib import Path

import torch
from torch import nn
from torch.nn import functional as F

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import net  # noqa: E402

SLOPE = 2 ** -net.LEAK


class Conv(nn.Module):
    def __init__(self, c, o, size, step=1, groups=1, act=True):
        super().__init__()
        self.conv = nn.Conv2d(c, o, size, step, size // 2, groups=groups, bias=not act)
        self.norm = nn.BatchNorm2d(o, momentum=0.03, eps=1e-3) if act else None

    def forward(self, x):
        x = self.conv(x)
        return x if self.norm is None else F.leaky_relu(self.norm(x), SLOPE)


class Detector(nn.Module):
    """Pictures as 0..255 in, a dict head -> (n, 8, rows, columns) out"""

    def __init__(self, layers=net.BIRD):
        super().__init__()
        self.layers, s = layers, net.shapes(layers)
        self.parts = nn.ModuleDict()
        for n in layers:
            c = net.inputs(n, s)
            if n.kind == 'stem':
                m = Conv(3, n.out, 3, 2)
            elif n.kind == 'dsc':
                m = nn.Sequential(Conv(c, c, 3, n.step, groups=c), Conv(c, n.out, 1, act=n.act))
            else:
                m = Conv(c, n.out, 1, act=n.act)
            self.parts[n.name] = m
        for h in net.HEADS:
            conv = self.parts[h].conv
            nn.init.normal_(conv.weight, std=0.01)
            nn.init.zeros_(conv.bias)
            conv.bias.data[[net.SCORE, net.EYE]] = -5.0
            conv.bias.data[[net.BW, net.BH]] = 2.0
            if len(conv.bias) > net.SIDE:
                conv.bias.data[net.SKULL], conv.bias.data[net.SIDE] = -5.0, 2.0

    def forward(self, x):
        out = {'image': x / 256}
        for n in self.layers:
            xs = [F.interpolate(out[i[:-1]], scale_factor=2, mode='nearest') if i.endswith('^') else out[i] for i in n.inputs]
            out[n.name] = self.parts[n.name](torch.cat(xs, 1) if len(xs) > 1 else xs[0])
        return {h: out[h] for h in net.HEADS}


def decode(heads):
    """(n, cells) scores before the sigmoid, (n, cells, 4) boxes x0 y0 x1 y1, (cells, 2) centres, (cells,) cell sizes"""
    scores, boxes, centres, sizes = [], [], [], []
    for name, s in net.HEADS.items():
        h = heads[name].float()
        rows, cols = h.shape[2:]
        y, x = torch.meshgrid(torch.arange(rows, device=h.device) + 0.5, torch.arange(cols, device=h.device) + 0.5,
                              indexing='ij')
        c = torch.stack([x, y], -1).reshape(-1, 2)
        h = h.flatten(2).transpose(1, 2)
        mid = (h[..., [net.DX, net.DY]] + c) * s
        half = h[..., [net.BW, net.BH]].clamp(-12, 12) ** 2 * s / 2
        scores.append(h[..., net.SCORE])
        boxes.append(torch.cat([mid - half, mid + half], -1))
        centres.append(c * s)
        sizes.append(torch.full((len(c),), float(s), device=h.device))
    return torch.cat(scores, 1), torch.cat(boxes, 1), torch.cat(centres), torch.cat(sizes)


def overlap(a, b, complete=False):
    """IoU of boxes that broadcast; complete: CIoU"""
    w = (torch.minimum(a[..., 2], b[..., 2]) - torch.maximum(a[..., 0], b[..., 0])).clamp(0)
    h = (torch.minimum(a[..., 3], b[..., 3]) - torch.maximum(a[..., 1], b[..., 1])).clamp(0)
    wa, ha, wb, hb = a[..., 2] - a[..., 0], a[..., 3] - a[..., 1], b[..., 2] - b[..., 0], b[..., 3] - b[..., 1]
    inter = w * h
    iou = inter / (wa * ha + wb * hb - inter + 1e-6)
    if not complete:
        return iou
    cw = torch.maximum(a[..., 2], b[..., 2]) - torch.minimum(a[..., 0], b[..., 0])
    ch = torch.maximum(a[..., 3], b[..., 3]) - torch.minimum(a[..., 1], b[..., 1])
    far = (a[..., 0] + a[..., 2] - b[..., 0] - b[..., 2]) ** 2 + (a[..., 1] + a[..., 3] - b[..., 1] - b[..., 3]) ** 2
    v = 4 / torch.pi ** 2 * (torch.atan(wb / (hb + 1e-6)) - torch.atan(wa / (ha + 1e-6))) ** 2
    with torch.no_grad():
        alpha = v / (1 - iou + v + 1e-6)
    return iou - far / 4 / (cw ** 2 + ch ** 2 + 1e-6) - alpha * v


def loss(heads, boxes, ignore, top=10, weight=2.5, small=0):
    """boxes: (n, most, 4) pictures' birds, zeros past the last; ignore: (n, most) 1 where a box is neither a bird nor its
    absence. Each bird trains the `top` cells that score and fit it best (task-aligned assignment, TOOD)"""
    scores, got, centres, sizes = decode(heads)
    real = (boxes[..., 2] > boxes[..., 0]) & ~ignore
    with torch.no_grad():
        inside = (centres[None, :, None] > boxes[:, None, :, :2]).all(-1) & (centres[None, :, None] < boxes[:, None, :, 2:]).all(-1)
        mid = (boxes[..., :2] + boxes[..., 2:]) / 2
        near = ((centres[None, :, None] - mid[:, None]).abs() < sizes[None, :, None, None]).all(-1)
        fit = overlap(got[:, :, None], boxes[:, None]).clamp(0)
        rank = scores.sigmoid()[..., None] ** 0.5 * (fit + 1e-3) ** 6
        rank = rank * (inside | near) * real[:, None]
        least = rank.topk(min(top, rank.shape[1]), 1).values[:, -1:]
        rank = rank * (rank >= least)
        best, which = rank.max(-1)           # a cell trains one bird
        chosen = best > 0
        mine = rank * F.one_hot(which, rank.shape[-1])
        share = mine / (mine.amax(1, keepdim=True) + 1e-12) * (fit * (mine > 0)).amax(1, keepdim=True)
        target = share.sum(-1)
        skip = ((inside & (ignore & (boxes[..., 2] > boxes[..., 0]))[:, None]).any(-1)) & ~chosen
    total = target.sum().clamp(1)
    more = torch.ones_like(target)
    if small:                                # each cell by the size of its bird
        size = ((boxes[..., 2] - boxes[..., 0]) * (boxes[..., 3] - boxes[..., 1])).clamp(1) ** 0.5
        more = torch.where(chosen, ((96 / size) ** small).clamp(1, 3).gather(1, which), 1.0)
    bce = F.binary_cross_entropy_with_logits(scores, target, reduction='none')
    focus = torch.where(chosen, 1.0, 0.75 * scores.detach().sigmoid() ** 2 + 0.05)     # easy background counts little
    bce = (bce * focus * more * ~skip).sum() / total
    if chosen.any():
        want = boxes.gather(1, which[..., None].expand(-1, -1, 4))[chosen]
        fit = ((1 - overlap(got[chosen], want, complete=True)) * (target * more)[chosen]).sum() / total
    else:
        fit = got.sum() * 0
    return bce + weight * fit, bce.detach(), fit.detach()


def eye_cells(heads):
    """(n, cells) eye scores before the sigmoid, (n, cells, 2) places in picture pixels, (cells, 2) the cells' middles"""
    h, s = heads[net.EYES].float(), net.HEADS[net.EYES]
    rows, cols = h.shape[2:]
    y, x = torch.meshgrid(torch.arange(rows, device=h.device) + 0.5, torch.arange(cols, device=h.device) + 0.5, indexing='ij')
    c = torch.stack([x, y], -1).reshape(-1, 2) * s
    h = h.flatten(2).transpose(1, 2)
    return h[..., net.EYE], c + h[..., [net.EX, net.EY]] * s, c


def eye_loss(heads, eyes, unknown):
    """eyes: (n, most, 3) x, y and the bird's size, size 0 past the last; unknown: (n, most, 4) boxes in which nobody knows
    where the eyes are. The cell that holds an eye learns 1, those around it count less the nearer they are (CenterNet)"""
    s = net.HEADS[net.EYES]
    scores, places, c = eye_cells(heads)
    real = eyes[..., 2] > 0
    away = (c[None, :, None] - eyes[:, None, :, :2]) / s                     # n, cells, eyes, 2
    wide = (eyes[..., 2] * 0.02 / s).clamp(0.7, 2.0)[:, None]
    near = torch.exp(-(away ** 2).sum(-1) / (2 * wide ** 2)) * real[:, None]
    holds = ((away.abs() <= 0.5).all(-1) & real[:, None]).any(-1)
    soft, which = near.max(-1)
    out = ((c[None, :, None] > unknown[:, None, :, :2]) & (c[None, :, None] < unknown[:, None, :, 2:])).all(-1).any(-1) & ~holds
    p, total = scores.sigmoid(), real.sum().clamp(1)
    yes = (1 - p) ** 2 * F.softplus(-scores) * holds
    no = (1 - soft) ** 4 * p ** 2 * F.softplus(scores) * (~holds & ~out)
    want = eyes[..., :2].gather(1, which[..., None].expand(-1, -1, 2))
    close = ((c[None] - want).abs().amax(-1) < 1.5 * s) & real.any(-1, keepdim=True)
    off = F.smooth_l1_loss(places / s, want / s, reduction='none', beta=0.2).sum(-1) * close * soft
    return (yes + no).sum() / total + off.sum() / total


def skull_cells(heads):
    """The same of the birds' heads: scores, places, sides in picture pixels, the cells' middles"""
    h, s = heads[net.EYES].float(), net.HEADS[net.EYES]
    _, _, c = eye_cells(heads)
    h = h.flatten(2).transpose(1, 2)
    return h[..., net.SKULL], c + h[..., [net.SX, net.SY]] * s, h[..., net.SIDE].clamp(-12, 12) ** 2 * s, c


def skull_loss(heads, skulls, unknown):
    """skulls: (n, most, 3) x, y, side, 0 past the last. As eye_loss, with a wider surrounding: heads are larger"""
    s = net.HEADS[net.EYES]
    scores, places, sides, c = skull_cells(heads)
    real = skulls[..., 2] > 0
    away = (c[None, :, None] - skulls[:, None, :, :2]) / s
    wide = (skulls[..., 2] * 0.12 / s).clamp(0.7, 3.0)[:, None]
    near = torch.exp(-(away ** 2).sum(-1) / (2 * wide ** 2)) * real[:, None]
    holds = ((away.abs() <= 0.5).all(-1) & real[:, None]).any(-1)
    soft, which = near.max(-1)
    out = ((c[None, :, None] > unknown[:, None, :, :2]) & (c[None, :, None] < unknown[:, None, :, 2:])).all(-1).any(-1) & ~holds
    p, total = scores.sigmoid(), real.sum().clamp(1)
    yes = (1 - p) ** 2 * F.softplus(-scores) * holds
    no = (1 - soft) ** 4 * p ** 2 * F.softplus(scores) * (~holds & ~out)
    want = skulls.gather(1, which[..., None].expand(-1, -1, 3))
    close = (soft > 0.3) * soft
    off = F.smooth_l1_loss(places / s, want[..., :2] / s, reduction='none', beta=0.2).sum(-1)
    side = F.smooth_l1_loss((sides + 1e-3).sqrt(), want[..., 2].clamp(1) ** 0.5, reduction='none', beta=0.2)
    return (yes + no).sum() / total + ((off + side * 0.5) * close).sum() / close.sum().clamp(1)


def load(net_, state):
    """A trained network's weights, also one made before the finest head gave the birds' heads"""
    have = net_.state_dict()
    for k, v in state.items():
        if v.ndim:
            have[k][:len(v)] = v
        else:
            have[k] = v
    net_.load_state_dict(have)


def wider(times):
    """The network with more channels, too slow for the camera: a teacher for the one that is not (train.py --teacher)"""
    return [n if n.name in net.HEADS else replace(n, out=n.out * times) for n in net.BIRD]


def times(state):
    """How many times wider than the camera's the network of these weights is"""
    return len(state['parts.s1.conv.weight']) // net.BIRD[0].out


def taught(heads, teacher):
    """How far a network is from its teacher, cell by cell: both have the same cells, so what the teacher says needs no
    matching. Also of use where nobody marked a bird, and on cells that are only nearly right"""
    def sure(mine, its):                     # as the quality focal loss: what is already right counts little
        p = its.sigmoid()
        return (F.binary_cross_entropy_with_logits(mine, p, reduction='none') * (mine.sigmoid() - p).abs() ** 1.5).sum()
    s, b, _, _ = decode(heads)
    ts, tb, _, _ = decode(teacher)
    w = ts.sigmoid() ** 2
    w = w * (w > 0.01)
    total = w.sum().clamp(1)
    out = sure(s, ts) / total + 2 * ((1 - overlap(b, tb, complete=True)) * w).sum() / total
    step = net.HEADS[net.EYES]
    for cells, weight in ((eye_cells, 0.5), (skull_cells, 0.3)):
        (e, at, *more), (te, tat, *tmore) = cells(heads), cells(teacher)
        w = te.sigmoid() ** 2
        w = w * (w > 0.01)
        total = w.sum().clamp(1)
        off = F.smooth_l1_loss(at / step, tat / step, reduction='none', beta=0.2).sum(-1)
        if cells is skull_cells:
            off = off + 0.5 * F.smooth_l1_loss((more[0] + 1e-3).sqrt(), (tmore[0] + 1e-3).sqrt(), reduction='none', beta=0.2)
        out = out + weight * (sure(e, te) + (off * w).sum()) / total
    return out


def nms(scores, boxes, least=0.05, same=0.5, most=100):
    """One picture: the boxes kept, best first"""
    from torchvision.ops import nms as keep
    ok = scores > least
    scores, boxes = scores[ok], boxes[ok]
    k = keep(boxes, scores, same)[:most]
    return scores[k], boxes[k]


def framed(scores, boxes, eyes, places, least=-0.3):
    """find_boxes of omkit3/ext/cadfind/find.h: [(score, box)], the cells that agree on a box averaged by their
    probability squared, and a fifth of what an eye inside has over -3.5, at most 0.9. Scores before the sigmoid"""
    ok = scores >= -2.5
    s, b = scores[ok], boxes[ok]
    s, order = s.sort(descending=True)
    s, b = s[:256], b[order[:256]]
    seen = eyes >= -3.5
    eyes, order = eyes[seen].sort(descending=True)
    eyes, places = eyes[:64], places[seen][order[:64]]
    free, out = torch.ones(len(s), dtype=torch.bool), []
    for _ in range(16):
        if len(out) == 8 or not free.any():
            break
        k = int(free.int().argmax())
        if s[k] < least - 0.9:
            break
        fit = overlap(b[k][None], b)
        same = (fit >= 0.5) & free
        free &= fit < 0.45
        free[k] = False
        w = (s[same].sigmoid() ** 2)[:, None]
        box = (b[same] * w).sum(0) / w.sum() if len(w) else b[k]
        if any(float(overlap(box[None], x[None])) >= 0.45 for _, x in out):
            continue
        value = float(s[k])
        inside = ((places >= box[:2]) & (places <= box[2:])).all(-1)
        if inside.any():
            value += min((float(eyes[inside][0]) + 3.5) / 5, 0.9)
        if value >= least:
            out.append((value, box))
    return out


class Measure:
    """Average precision at IoU 0.5, by size too, and how often a picture without a bird gets one"""

    SIZES = {'all': (0, 1e9), 'small': (0, 32), 'medium': (32, 96), 'large': (96, 1e9)}

    def __init__(self):
        self.hits, self.birds, self.empty, self.eyes = [], {k: 0 for k in self.SIZES}, [], []
        self.skulls, self.first, self.none = [], [], []

    def add(self, scores, boxes, truth, ignore):
        """truth, ignore: (n, 4) boxes of birds and of areas not judged"""
        if not len(truth) and not len(ignore):
            self.empty.append(float(scores.max()) if len(scores) else 0.0)
        side = lambda b: ((b[2] - b[0]) * (b[3] - b[1])) ** 0.5          # noqa: E731
        for k, (lo, hi) in self.SIZES.items():
            self.birds[k] += sum(lo <= side(b) < hi for b in truth.tolist())
        free = set(range(len(truth)))
        for s, b in zip(scores.tolist(), boxes):
            fit = overlap(b[None], truth) if len(truth) else torch.zeros(0)
            j = max(free, key=lambda j: float(fit[j]), default=None)
            if j is not None and fit[j] >= 0.5:
                free.discard(j)
                self.hits.append((s, 1, side(truth[j].tolist())))
            elif len(ignore):
                w = (torch.minimum(b[2], ignore[:, 2]) - torch.maximum(b[0], ignore[:, 0])).clamp(0)
                h = (torch.minimum(b[3], ignore[:, 3]) - torch.maximum(b[1], ignore[:, 1])).clamp(0)
                if float((w * h).max()) < 0.5 * side(b.tolist()) ** 2:
                    self.hits.append((s, 0, side(b.tolist())))
            else:
                self.hits.append((s, 0, side(b.tolist())))

    def camera(self, scores, boxes, eye_scores, places, truth, ignore):
        """The best box as CADFIND makes it (D300). All cells, scores before the sigmoid"""
        best, at = max(framed(scores, boxes, eye_scores, places, -1.6), key=lambda x: x[0], default=(-99.0, None))
        if not len(truth):
            if not len(ignore):
                self.none.append(best)
            return
        size = float(((truth[:, 2] - truth[:, 0]) * (truth[:, 3] - truth[:, 1])).max() ** 0.5)
        fit = float(overlap(at[None], truth).max()) if at is not None else 0.0
        loose = False
        if at is not None and fit < 0.5:     # a frame round much more than a bird
            hold = ((truth[:, 0] + truth[:, 2]) / 2 > at[0]) & ((truth[:, 0] + truth[:, 2]) / 2 < at[2])
            area = (truth[:, 2] - truth[:, 0]) * (truth[:, 3] - truth[:, 1])
            loose = bool((hold & ((at[2] - at[0]) * (at[3] - at[1]) > 2.5 * area)).any())
        self.first.append((best, fit, size, loose))

    def add_skulls(self, scores, boxes, skull_scores, places, sides, middles, truth, skulls):
        """As add_eyes: the head's middle within a quarter of its side, and a side at most half again as large or small"""
        for b, known in zip(truth, skulls):
            fit = overlap(b[None], boxes) if len(boxes) else torch.zeros(0)
            p, good = 0.0, False
            if len(fit) and float(fit.max()) >= 0.5:
                f = boxes[int(fit.argmax())]
                inside = ((places > f[:2] - 4) & (places < f[2:] + 4)).all(-1)
                if inside.any():
                    k = int(torch.where(inside, skull_scores, -1.0).argmax())
                    p = float(skull_scores[k])
                    if len(known):
                        side = float(known[0, 2])
                        good = float((known[0, :2] - places[k]).norm()) < max(4, side / 4) and side / 1.6 < float(sides[k]) < side * 1.6
            self.skulls.append((len(known) > 0, p, good))

    def add_eyes(self, scores, boxes, eye_scores, places, middles, truth, eyes):
        """One picture's birds, each with its known eyes (k, 2), none if no eye shows: where the best eye cell in the box
        found for the bird puts it"""
        for b, known in zip(truth, eyes):
            size = float(((b[2] - b[0]) * (b[3] - b[1])) ** 0.5)
            fit = overlap(b[None], boxes) if len(boxes) else torch.zeros(0)
            if not len(fit) or float(fit.max()) < 0.5:
                self.eyes.append((len(known) > 0, 0.0, 1e9, size))
                continue
            f = boxes[int(fit.argmax())]
            inside = ((middles > f[:2] - 4) & (middles < f[2:] + 4)).all(-1)
            if not inside.any():
                self.eyes.append((len(known) > 0, 0.0, 1e9, size))
                continue
            k = int(torch.where(inside, eye_scores, -1.0).argmax())
            far = float((known - places[k]).norm(dim=-1).min()) if len(known) else 1e9
            self.eyes.append((len(known) > 0, float(eye_scores[k]), far, size))

    def result(self):
        out = {}
        for k, (lo, hi) in self.SIZES.items():
            h = sorted((x for x in self.hits if lo <= x[2] < hi), reverse=True)
            tp = fp = 0
            points = []
            for _, good, _ in h:
                tp, fp = tp + good, fp + 1 - good
                points.append((tp / max(self.birds[k], 1), tp / (tp + fp)))
            ap, best, last = 0.0, 0.0, points[-1][0] if points else 0
            for recall, precision in reversed(points):
                ap += best * (last - recall)
                best, last = max(best, precision), recall
            out[k] = ap + best * last
        for t in (0.3, 0.5):
            out[f'false at {t}'] = sum(s > t for s in self.empty) / max(len(self.empty), 1)
        shown = [(p, far, size) for yes, p, far, size in self.eyes if yes]
        if shown:                                # found: the bird, and its eye within 5 % of the bird's size (or 4 pixels)
            for name, lo, hi in (('eye', 0, 1e9), ('eye small', 0, 96), ('eye large', 96, 1e9)):
                part = [far <= max(4, 0.05 * size) and p > 0.3 for p, far, size in shown if lo <= size < hi]
                out[name] = sum(part) / max(len(part), 1)
            hidden = [p for yes, p, _, _ in self.eyes if not yes]
            out['eye claimed, none shows'] = sum(p > 0.3 for p in hidden) / max(len(hidden), 1)
        if self.none and self.first:         # at the score that 13 % of the pictures without birds pass, as CADFIND's start
            least = sorted(self.none, reverse=True)[int(0.13 * len(self.none))]
            over = [x for x in self.first if x[0] > least]
            out['found'] = sum(f >= 0.5 for _, f, _, _ in over) / len(self.first)
            tiny = [x for x in self.first if x[2] < 48]
            out['found under 48'] = sum(s > least and f >= 0.5 for s, f, _, _ in tiny) / max(len(tiny), 1)
            out['tight'] = sum(f >= 0.75 for _, f, _, _ in over) / max(len(over), 1)
            out['loose'] = sum(x[3] for x in over) / max(len(over), 1)
            out['least'] = least
            out['least at 5 %'] = sorted(self.none, reverse=True)[int(0.05 * len(self.none))]
            out['found at 5 %'] = sum(s > out['least at 5 %'] and f >= 0.5 for s, f, _, _ in self.first) / len(self.first)
        if self.skulls:
            shown = [p > 0.3 and good for yes, p, good in self.skulls if yes]
            hidden = [p > 0.3 for yes, p, _ in self.skulls if not yes]
            out['head'] = sum(shown) / max(len(shown), 1)
            out['head claimed, none shows'] = sum(hidden) / max(len(hidden), 1)
        return out
