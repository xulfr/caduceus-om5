#!/usr/bin/env python3
"""Where the birds' eyes are, for pictures data.py has fetched: SPLIT-eyes.json beside SPLIT.json.

    python eyes.py point DATA --model allenai/Molmo3-4B       one opinion, kept in DATA/eyes/MODEL-SPLIT.jsonl
    python eyes.py join DATA                                  the opinions to SPLIT-eyes.json

Open Images has no labels of birds' eyes, and the data sets that have them may not be used for weights that are published
(D176). So two vision models with open weights (Apache 2.0), of different makers, each point at the eyes in a cut-out of every
bird. Where they agree the eye is known, where they do not it is unknown and trains nothing. SPLIT-eyes.json: picture -> for
each box of SPLIT.json null (unknown) or the list of its eyes [x, y] in 0..1 (empty: no eye shows). A null at the list's end:
these eyes are right, and there may be another.

Animals (--of animal): point at the heads before `join` joins the eyes, which looks for them in the head (D471).

Both can be stopped and started again."""
import argparse
import json
import os
import re
import threading
import time
from pathlib import Path
from queue import Queue

import cv2
import numpy as np

LEAST = 28                                   # a bird under this size in the stored picture has no eye one can see
MOST = 4                                     # birds a picture; the others' eyes stay unknown
SIDE = 448                                   # of a cut-out
ASK = {
    'molmo': "Point to the bird's eye.",
    'qwen': "Locate the visible eye(s) of the bird in the middle of this picture. Answer with JSON only: a list like "
            "[{\"point_2d\": [x, y]}], or [] if no eye of the bird can be seen (seen from behind, hidden, cut off).",
}

HEADS = {
    'molmo': "Point to the bird's head.",
    'qwen': "Locate the head of the bird in the middle of this picture, with its beak and crest but without the neck. Answer with "
            "JSON only: [{\"bbox_2d\": [x1, y1, x2, y2]}], or [] if the head cannot be seen (hidden or cut off).",
}


OF_ANIMALS = {
    'eyes': {
        'molmo': "Point to the animal's eyes.",
        'qwen': "Locate every visible eye of the animal in the middle of this picture. Answer with JSON only: a list like "
                "[{\"point_2d\": [x, y]}] with one entry for each eye, or [] if no eye of the animal can be seen (seen from behind, hidden, cut off).",
    },
    'heads': {
        'molmo': "Point to the animal's head.",
        'qwen': "Locate the head of the animal in the middle of this picture, with its muzzle, but without the neck, the ears, horns or antlers. "
                "Answer with JSON only: [{\"bbox_2d\": [x1, y1, x2, y2]}], or [] if the head cannot be seen (hidden or cut off).",
    },
}


def birds(data, split):
    """(picture, number of the box, box in 0..1) of the birds that are judged, the MOST largest of a picture"""
    for name, boxes in sorted(json.loads((data / f'{split}.json').read_text()).items()):
        some = sorted((k for k, b in enumerate(boxes) if not b[4]),
                      key=lambda k: -(boxes[k][2] - boxes[k][0]) * (boxes[k][3] - boxes[k][1]))[:MOST]
        for k in sorted(some):
            yield name, k, boxes[k][:4]


def cut(data, split, name, box):
    """The bird with some room around it, at most SIDE a side, and (x0, y0, scale, width, height); None: too small"""
    im = cv2.imread(str(data / split / f'{name}.jpg'), cv2.IMREAD_COLOR | cv2.IMREAD_IGNORE_ORIENTATION)
    h, w = im.shape[:2]
    x0, y0, x1, y1 = box[0] * w, box[1] * h, box[2] * w, box[3] * h
    if ((x1 - x0) * (y1 - y0)) ** 0.5 < LEAST:
        return None
    room = 0.08 * max(x1 - x0, y1 - y0) + 4
    a, b = int(max(0, x0 - room)), int(max(0, y0 - room))
    c, d = int(min(w, x1 + room)), int(min(h, y1 + room))
    k = min(SIDE / max(c - a, d - b), 6)
    out = cv2.resize(im[b:d, a:c], None, fx=k, fy=k, interpolation=cv2.INTER_AREA if k < 1 else cv2.INTER_CUBIC)
    return out[:, :, ::-1], (a, b, k, w, h)


class Teacher:
    def __init__(self, name, heads=False, of='bird'):
        os.environ.setdefault('USE_HUB_KERNELS', '0')      # or transformers fetches and runs compiled code from the hub
        import torch
        from transformers import AutoModelForImageTextToText, AutoProcessor
        self.heads = heads
        self.words = OF_ANIMALS['heads' if heads else 'eyes'] if of == 'animal' else HEADS if heads else ASK
        self.torch, self.kind = torch, 'molmo' if 'molmo' in name.lower() else 'qwen'
        # Windows lends a full card main memory, and all runs ten times slower: better to run out and halve the batch
        torch.cuda.set_per_process_memory_fraction(0.8)
        self.proc = AutoProcessor.from_pretrained(name)
        self.proc.tokenizer.padding_side = 'left'
        self.model = AutoModelForImageTextToText.from_pretrained(name, dtype=torch.bfloat16, device_map='cuda').eval()

    def __call__(self, pictures):
        try:
            return self.ask(pictures)
        except self.torch.OutOfMemoryError:
            if len(pictures) == 1:
                raise
        self.torch.cuda.empty_cache()
        k = len(pictures) // 2
        a, b = self(pictures[:k]), self(pictures[k:])
        return a[0] + b[0], a[1] + b[1]

    def ask(self, pictures):
        """For each picture its points [x, y] in its own pixels, or None if the answer cannot be read; and the texts"""
        from PIL import Image
        ims = [Image.fromarray(np.ascontiguousarray(p)) for p in pictures]
        chats = [[{'role': 'user', 'content': [{'type': 'image', 'image': i}, {'type': 'text', 'text': self.words[self.kind]}]}]
                 for i in ims]
        kw = {'return_metadata': True} if self.kind == 'molmo' else {}
        x = self.proc.apply_chat_template(chats, add_generation_prompt=True, tokenize=True, return_dict=True,
                                          return_tensors='pt', processor_kwargs={'padding': True, **kw})
        x.pop('video_metadata', None)
        x = x.to('cuda')
        with self.torch.inference_mode():
            out = self.model.generate(**x, max_new_tokens=48, do_sample=False, return_dict_in_generate=True)
        ids = out.sequences[:, x['input_ids'].shape[1]:]
        texts = self.proc.batch_decode(ids, skip_special_tokens=True)
        if self.kind == 'molmo':
            got = self.proc.post_process_grounding(ids, out.grounding, x, target_sizes=[[(i.height, i.width)] for i in ims])
            return [[p for e in g if e['type'] == 'points' for p in e['points'].tolist()] for g in got], texts
        if self.heads:                       # boxes x0 y0 x1 y1
            got = [re.findall(r'\[\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\]', t) for t in texts]
            return [[[float(v) / 1000 * (i.height if k % 2 else i.width) for k, v in enumerate(b)] for b in g]
                    if g or re.search(r'\[\s*\]', t) else None for g, t, i in zip(got, texts, ims)], texts
        points = []
        for t, i in zip(texts, ims):
            pairs = re.findall(r'\[\s*(\d+(?:\.\d+)?)\s*,\s*(\d+(?:\.\d+)?)\s*\]', t)
            points.append([[float(u) / 1000 * i.width, float(v) / 1000 * i.height] for u, v in pairs]
                          if pairs or re.search(r'\[\s*\]', t) else None)
        return points, texts


def point(a):
    folder = a.data / ('heads' if a.what == 'heads' else 'eyes')
    folder.mkdir(exist_ok=True)
    ask = Teacher(a.model, a.what == 'heads', a.of)
    for split in a.splits:
        path = folder / f'{a.model.split("/")[-1]}-{split}.jsonl'
        done = {tuple(json.loads(x)[:2]) for x in path.read_text().splitlines()} if path.exists() else set()
        todo = [b for b in birds(a.data, split) if (b[0], b[1]) not in done]
        if a.doubt:                          # an eye both models saw is proof enough of a head: ask about the others
            known = json.loads((a.data / f'{split}-eyes.json').read_text())
            todo = [b for b in todo if not known[b[0]][b[1]]]
        if a.most:
            todo = [todo[i] for i in np.random.default_rng(1).permutation(len(todo))[:a.most]]
        queue, begin, count = Queue(8 * a.batch), time.time(), 0

        def read(part):
            for b in part:
                queue.put((b, cut(a.data, split, *b[::2])))
            queue.put(None)
        for i in range(a.workers):
            threading.Thread(target=read, args=(todo[i::a.workers],), daemon=True).start()
        left, batch = a.workers, []
        with open(path, 'a') as f:
            while left or batch:
                while left and len(batch) < a.batch:
                    x = queue.get()
                    if x is None:
                        left -= 1
                    elif x[1] is None:
                        f.write(json.dumps([*x[0][:2], None]) + '\n')
                        count += 1
                    else:
                        batch.append(x)
                if not batch:
                    break
                points, texts = ask([x[1][0] for x in batch])
                for (b, (_, (x0, y0, k, w, h))), ps in zip(batch, points):
                    ps = None if ps is None else [[round((y0 + v / k) / h if i % 2 else (x0 + v / k) / w, 5) for i, v in enumerate(p)] for p in ps]
                    f.write(json.dumps([*b[:2], ps]) + '\n')
                f.flush()
                count, batch = count + len(batch), []
                speed = count / (time.time() - begin)
                if count % (50 * a.batch) < a.batch:
                    print(f'{split}: {count} of {len(todo)}, {speed:.1f} a second, {(len(todo) - count) / speed / 60:.0f} min left',
                          flush=True)
        print(f'{split}: done, {count} in {(time.time() - begin) / 60:.1f} min; the last answer: {texts[-1] if count else ""!r}')


def agree(box, w, h, first, second, others=()):
    """The eyes both found, where the first (the finer one) puts them; [] if both saw none; None if they differ. The first
    may name eyes of the birds beside it (others: their boxes), the second was asked for the middle one alone"""
    if first is None or second is None:
        return None
    room = 0.03
    ok = lambda p: box[0] - room <= p[0] <= box[2] + room and box[1] - room <= p[1] <= box[3] + room     # noqa: E731
    first, second = [p for p in first if ok(p)], [p for p in second if ok(p)]
    if not first and not second:
        return []
    size = (((box[2] - box[0]) * w) * ((box[3] - box[1]) * h)) ** 0.5
    near, left, out = max(3.0, 0.07 * size), list(second), []
    beside = lambda p: any(b[0] <= p[0] <= b[2] and b[1] <= p[1] <= b[3] for b in others)     # noqa: E731
    for p in first:
        q = min(left, key=lambda q: np.hypot((p[0] - q[0]) * w, (p[1] - q[1]) * h), default=None)
        if q is None or np.hypot((p[0] - q[0]) * w, (p[1] - q[1]) * h) > near:
            if second and beside(p):
                continue
            return None
        left.remove(q)
        out.append(p)
    return None if left or not out else out


def agree_in(head, w, h, first, second):
    """As agree, for an animal whose head (a box) is known: one turned to us has two eyes, and the second model often names one
    of them. Those both found are right; a further one of either leaves the rest of the animal unknown (a null at the end)"""
    if first is None or second is None:
        return None
    wide, high = head[2] - head[0], head[3] - head[1]
    ok = lambda p: head[0] - 0.1 * wide <= p[0] <= head[2] + 0.1 * wide and head[1] - 0.1 * high <= p[1] <= head[3] + 0.1 * high    # noqa: E731
    first, second = [p for p in first if ok(p)], [p for p in second if ok(p)]
    if not first and not second:
        return []
    near, left, out = max(3.0, 0.12 * (wide * w * high * h) ** 0.5), list(second), []
    for p in first:
        q = min(left, key=lambda q: np.hypot((p[0] - q[0]) * w, (p[1] - q[1]) * h), default=None)
        if q is not None and np.hypot((p[0] - q[0]) * w, (p[1] - q[1]) * h) <= near:
            left.remove(q)
            out.append(p)
    if not out or len(out) > 2:
        return None
    return out if len(out) == len(first) and not left else out + [None]


def join(a):
    for split in a.splits:
        said = []
        for name in a.models:
            path = a.data / 'eyes' / f'{name}-{split}.jsonl'
            said.append({(n, k): p for n, k, p in map(json.loads, path.read_text().splitlines())})
        skulls = {}
        if a.of == 'animal':
            lines = (a.data / 'heads' / f'{a.models[1]}-{split}.jsonl').read_text().splitlines()
            skulls = {(n, k): p[0] for n, k, p in map(json.loads, lines) if p and len(p) == 1}
        out, count = {}, dict(eyes=0, some=0, none=0, unknown=0)
        boxes = json.loads((a.data / f'{split}.json').read_text())
        for name, k, box in birds(a.data, split):
            h, w = cv2.imread(str(a.data / split / f'{name}.jpg'), cv2.IMREAD_REDUCED_GRAYSCALE_8).shape
            others = [b for j, b in enumerate(boxes[name]) if j != k]
            two = [s.get((name, k)) for s in said]
            if (name, k) in skulls:
                e = agree_in(skulls[name, k], w * 8, h * 8, *two)
            else:
                e = agree(box, w * 8, h * 8, *two, others)
            out.setdefault(name, {})[k] = e
            count['unknown' if e is None else 'some' if None in e else 'eyes' if e else 'none'] += 1
        (a.data / f'{split}-eyes.json').write_text(json.dumps({n: [e.get(k) for k in range(len(boxes[n]))] for n, e in out.items()}))
        print(split, count)


def head(eyes, boxes, points):
    """The head's box [x0, y0, x1, y1] by the first model, if an eye both see lies in it, or, without one, the head's place by
    the second; [] if both saw none; None: not known"""
    near = lambda b, p: all(b[i] - 0.1 * (b[i + 2] - b[i]) <= p[i] <= b[i + 2] + 0.1 * (b[i + 2] - b[i]) for i in (0, 1))     # noqa: E731
    if boxes is None or (not eyes and points is None):
        return None
    if not boxes:
        return [] if not eyes and not points else None
    good = [b for b in boxes if b[2] > b[0] and b[3] > b[1] and all(near(b, p) for p in eyes or points[:1])] if eyes or points else []
    return good[0] if len(good) == 1 else None


def join_heads(a):
    for split in a.splits:
        said = []
        for name in reversed(a.models):      # boxes by Qwen, points by Molmo
            path = a.data / 'heads' / f'{name}-{split}.jsonl'
            said.append({(n, k): p for n, k, p in map(json.loads, path.read_text().splitlines())})
        eyes = json.loads((a.data / f'{split}-eyes.json').read_text())
        out, count = {}, dict(heads=0, none=0, unknown=0)
        boxes = json.loads((a.data / f'{split}.json').read_text())
        for name, k, _ in birds(a.data, split):
            h = head([p for p in eyes[name][k] or () if p], *(s.get((name, k)) for s in said))
            out.setdefault(name, {})[k] = h
            count['unknown' if h is None else 'heads' if h else 'none'] += 1
        (a.data / f'{split}-heads.json').write_text(json.dumps({n: [e.get(k) for k in range(len(boxes[n]))] for n, e in out.items()}))
        print(split, count)


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('do', choices=['point', 'join'])
    a.add_argument('data', type=Path)
    a.add_argument('--model', default='allenai/Molmo3-4B')
    a.add_argument('--models', nargs=2, default=['Molmo3-4B', 'Qwen3-VL-4B-Instruct'])
    a.add_argument('--splits', nargs='+', default=['test', 'validation', 'train'])
    a.add_argument('--what', choices=['eyes', 'heads'], default='eyes')
    a.add_argument('--of', choices=['bird', 'animal'], default='bird')
    a.add_argument('--doubt', action='store_true', help='only the birds without an eye both models agree on')
    a.add_argument('--batch', type=int, default=32)
    a.add_argument('--workers', type=int, default=4)
    a.add_argument('--most', type=int, help='only so many birds, picked at random')
    a = a.parse_args()
    (point if a.do == 'point' else join_heads if a.what == 'heads' else join)(a)


if __name__ == '__main__':
    main()
