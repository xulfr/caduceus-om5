#!/usr/bin/env python3
"""Pictures for the bird detector, from Open Images V7 alone.

    python data.py OUT [--birds 40000] [--without 40000] [--workers 48]
    python data.py OUT --group animals --have BIRDS        four-legged animals instead; BIRDS: folders whose pictures, and the first's
                                                           lists, are used. --local: no training picture but theirs; --with-birds N:
                                                           so many of the pictures without an animal have a bird (D470)

Birds: every picture with a box of Bird or of a kind of bird. Without: pictures a person checked and found no bird in,
then pictures whose labels name no bird, two in three with another animal or something easily taken for a bird. Pictures are shrunk to at most 1024 pixels wide or high as they come and kept as JPEG.

Licences: Open Images lists its annotations as CC BY 4.0 and its pictures as CC BY 2.0. credits.csv keeps each picture's
author, page and licence, and a picture listed with another licence is left out. CUB-200-2011, NABirds (research only)
and COCO (mixed picture licences) are not used (D176)."""
import argparse
import csv
import json
import os
import random
import sys
import threading
import time
import urllib.request
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import cv2
import numpy as np

BASE = 'https://storage.googleapis.com/openimages/'
PICTURE = 'https://open-images-dataset.s3.amazonaws.com/{}/{}.jpg'
FILES = {
    'train': dict(boxes='v6/oidv6-train-annotations-bbox.csv', labels='v5/train-annotations-human-imagelabels-boxable.csv',
                  info='2018_04/train/train-images-boxable-with-rotation.csv'),
    'validation': dict(boxes='v5/validation-annotations-bbox.csv',
                       labels='v5/validation-annotations-human-imagelabels-boxable.csv',
                       info='2018_04/validation/validation-images-with-rotation.csv'),
    'test': dict(boxes='v5/test-annotations-bbox.csv', labels='v5/test-annotations-human-imagelabels-boxable.csv',
                 info='2018_04/test/test-images-with-rotation.csv'),
}
CLASSES = 'v7/oidv7-class-descriptions-boxable.csv'
BIRDS = ['Bird', 'Blue jay', 'Canary', 'Chicken', 'Duck', 'Eagle', 'Falcon', 'Goose', 'Magpie', 'Ostrich', 'Owl', 'Parrot',
         'Penguin', 'Raven', 'Sparrow', 'Swan', 'Turkey', 'Woodpecker']
ANIMALS = ['Animal', 'Cat', 'Dog', 'Squirrel', 'Butterfly', 'Insect', 'Bee', 'Fish', 'Horse', 'Cattle', 'Rabbit', 'Deer', 'Fox',
           'Monkey', 'Lizard', 'Frog', 'Dragonfly', 'Bat (Animal)', 'Airplane', 'Kite', 'Flower', 'Boat', 'Aircraft']

MAMMALS = ['Cat', 'Dog', 'Horse', 'Cattle', 'Bull', 'Sheep', 'Goat', 'Pig', 'Rabbit', 'Squirrel', 'Deer', 'Fox', 'Bear', 'Brown bear',
           'Polar bear', 'Lion', 'Tiger', 'Leopard', 'Cheetah', 'Jaguar (Animal)', 'Lynx', 'Monkey', 'Elephant', 'Giraffe', 'Zebra',
           'Rhinoceros', 'Hippopotamus', 'Kangaroo', 'Koala', 'Panda', 'Raccoon', 'Red panda', 'Otter', 'Mouse', 'Hamster', 'Hedgehog',
           'Camel', 'Alpaca', 'Mule', 'Antelope', 'Skunk', 'Armadillo', 'Porcupine', 'Sea lion', 'Harbor seal']
OTHERS = BIRDS + ['Teddy bear', 'Butterfly', 'Insect', 'Lizard', 'Frog', 'Turtle', 'Tortoise', 'Snake', 'Fish', 'Toy', 'Person', 'Doll',
                  'Flower', 'Tree', 'Furniture', 'Sculpture', 'Bronze sculpture']
VAGUE = ['Animal', 'Mammal', 'Carnivore', 'Marine mammal', 'Whale', 'Dolphin', 'Bat (Animal)', 'Reptile']


class Limit:
    """Megabytes a second for all connections together. From a file: read again every second, so it can be changed as it
    runs; 0 waits. None: no limit"""

    def __init__(self, what=None):
        self.path = Path(what) if what and not what.replace('.', '', 1).isdigit() else None
        self.rate = float(what) if what and not self.path else None
        self.lock, self.next, self.looked = threading.Lock(), 0.0, 0.0

    def take(self, size):
        while True:
            with self.lock:
                now = time.monotonic()
                if self.path and now - self.looked > 1:
                    self.looked = now
                    try:
                        self.rate = float(self.path.read_text())
                    except (OSError, ValueError):
                        pass
                if self.rate is None:
                    return
                if self.rate > 0:
                    self.next = max(self.next, now) + size / self.rate / 1e6
                    wait = self.next - now
                    break
            time.sleep(1)
        time.sleep(wait)

    def read(self, r):
        """The whole answer, no faster than allowed"""
        out = []
        while block := r.read(1 << 16):
            out.append(block)
            self.take(len(block))
        return b''.join(out)


LIMIT = Limit()


def fetch(url, path):
    """A file, once; a broken download starts again"""
    if path.exists():
        return path
    part = path.with_suffix(path.suffix + '.part')
    print(f'  {url}', flush=True)
    for attempt in range(5):
        try:
            with urllib.request.urlopen(url, timeout=60) as r, open(part, 'wb') as f:
                want, got = int(r.headers.get('Content-Length', 0)), 0
                while block := r.read(1 << 20):
                    f.write(block)
                    LIMIT.take(len(block))
                    got += len(block)
            if want and got != want:
                raise OSError(f'{got} of {want} bytes')
            part.replace(path)
            return path
        except OSError as e:
            print(f'    again: {e}', flush=True)
            time.sleep(2 ** attempt)
    raise SystemExit(f'could not download {url}')


def rows(path):
    with open(path, newline='', encoding='utf-8') as f:
        yield from csv.DictReader(f)


def choose(split, lists, names, birds, without, rng, group='birds', local=None, with_birds=0):
    """picture -> its boxes [x0, y0, x1, y1, ignore] in 0..1 (none: no bird), at most as many as asked for"""
    animals = group == 'animals'
    feathered = {names[n] for n in BIRDS}
    flock, beast = defaultdict(list), set()  # pictures' birds; pictures with a label that no bird explains
    bird = {names[n] for n in (MAMMALS if animals else BIRDS)}
    other = {names[n] for n in (OTHERS if animals else ANIMALS) if n in names}
    vague = {names[n] for n in VAGUE if n in names} if animals else set()      # it may be one of ours: neither one nor none
    boxes, unsure = defaultdict(list), defaultdict(list)
    for r in rows(lists['boxes']):
        if with_birds and r['LabelName'] in feathered and r['IsDepiction'] == '0':
            flock[r['ImageID']].append([float(r[k]) for k in ('XMin', 'YMin', 'XMax', 'YMax')])
        if r['LabelName'] in bird:           # a group, a drawing or an inside view is neither a bird nor its absence
            ignore = any(r[k] == '1' for k in ('IsGroupOf', 'IsDepiction', 'IsInside'))
            boxes[r['ImageID']].append([*(float(r[k]) for k in ('XMin', 'YMin', 'XMax', 'YMax')), int(ignore)])
        elif r['LabelName'] in vague:
            unsure[r['ImageID']].append([*(float(r[k]) for k in ('XMin', 'YMin', 'XMax', 'YMax')), 1])
    absent, present, animal, seen = set(), set(), set(), set()
    for r in rows(lists['labels']):
        label, yes = r['LabelName'], float(r['Confidence']) > 0
        seen.add(r['ImageID'])
        if yes and label in vague:
            present.add(r['ImageID'])
        if yes and (label in bird or label in vague and label != names['Animal']):
            beast.add(r['ImageID'])
        if label in bird:
            if yes:
                present.add(r['ImageID'])
            elif label == names['Bird'] or animals:
                absent.add(r['ImageID'])
        elif yes and label in other:
            animal.add(r['ImageID'])
    # most pictures with a bird are labelled Animal too, which says nothing more if each box of Animal is a bird's
    flock = {i for i, b in flock.items() if i not in boxes and i not in beast and (local is None or i in local)
             and all(any(iou(x, y) > 0.5 for y in b) for x in unsure.get(i, []))}
    for i in boxes:                          # a vague box that is one of ours already goes (dedupe), others stay unjudged
        boxes[i] += unsure.get(i, [])
    # a bird confirmed on the picture but not boxed: no use either way
    seen -= present | boxes.keys()
    absent &= seen
    if local is not None and split == 'train':       # the others are the same pictures as ever
        boxes, seen, absent = {i: boxes[i] for i in boxes if i in local}, seen & local, absent & local
    flock = sorted(flock)
    have = sorted(boxes)
    groups = [sorted(absent), sorted((seen - absent) & animal), sorted(seen - absent - animal)]
    for x in (have, *groups):
        rng.shuffle(x)
    empty = groups[0][:without]
    empty += groups[1][:(without - len(empty)) * 2 // 3]
    empty += groups[2][:without - len(empty)]
    if with_birds:                           # after the others, which stay the same with and without them
        rng.shuffle(flock)
        known = set(empty)
        empty += [i for i in flock if i not in known][:with_birds]
    print(f'{split}: {len(have)} pictures with birds; without: {len(groups[0])} checked by a person, {len(groups[1])} with '
          f'another animal and {len(groups[2])} others with no bird named')
    return {**{i: dedupe(boxes[i]) for i in have[:birds]}, **{i: [] for i in empty}}


def dedupe(b):
    """The same bird boxed as Bird and as its kind counts once"""
    out = []
    for x in sorted(b, key=lambda x: x[4]):
        if not any(iou(x, y) > 0.8 for y in out):
            out.append(x)
    return out


def iou(a, b):
    w, h = min(a[2], b[2]) - max(a[0], b[0]), min(a[3], b[3]) - max(a[1], b[1])
    if w <= 0 or h <= 0:
        return 0
    return w * h / ((a[2] - a[0]) * (a[3] - a[1]) + (b[2] - b[0]) * (b[3] - b[1]) - w * h)


def picture(split, name, out, have=None):
    path = out / f'{name}.jpg'
    for h in have or ():
        if not path.exists() and (h / split / path.name).exists():
            os.link(h / split / path.name, path)
    if path.exists():
        return True
    for attempt in range(4):
        try:
            with urllib.request.urlopen(PICTURE.format(split, name), timeout=30) as r:
                data = LIMIT.read(r)
            im = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_COLOR | cv2.IMREAD_IGNORE_ORIENTATION)
            if im is None:
                return False
            k = 1024 / max(im.shape[:2])
            if k < 1:
                im = cv2.resize(im, None, fx=k, fy=k, interpolation=cv2.INTER_AREA)
            part = path.with_suffix('.part')
            part.write_bytes(cv2.imencode('.jpg', im, [cv2.IMWRITE_JPEG_QUALITY, 90])[1].tobytes())
            part.replace(path)
            return True
        except OSError:
            time.sleep(1 + attempt)
    return False


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('out', type=Path)
    a.add_argument('--birds', type=int, default=40000, help='training pictures with birds, at most')
    a.add_argument('--without', type=int, default=40000, help='training pictures without birds, at most')
    a.add_argument('--held-out', type=int, default=3000, help='pictures of each kind for validation and test, at most')
    a.add_argument('--workers', type=int, default=48)
    a.add_argument('--splits', nargs='+', default=['validation', 'test', 'train'], choices=list(FILES))
    a.add_argument('--group', choices=['birds', 'animals'], default='birds')
    a.add_argument('--have', type=Path, nargs='+')
    a.add_argument('--local', action='store_true')
    a.add_argument('--with-birds', type=int, default=0)
    a.add_argument('--limit', help='megabytes a second, or a file that holds the number')
    a = a.parse_args()
    global LIMIT
    LIMIT = Limit(a.limit)
    a.out.mkdir(parents=True, exist_ok=True)
    lists_dir = (a.have[0] if a.have else a.out) / 'lists'
    lists_dir.mkdir(parents=True, exist_ok=True)
    names = {n: m for m, n in csv.reader(open(fetch(BASE + CLASSES, lists_dir / 'classes.csv'), encoding='utf-8'))}
    for split in a.splits:
        lists = {k: fetch(BASE + v, lists_dir / f'{split}-{k}.csv') for k, v in FILES[split].items()}
        n = (a.birds, a.without) if split == 'train' else (a.held_out, a.held_out)
        local = {p.stem for h in a.have for p in (h / split).glob('*.jpg')} if a.local else None
        more = {'train': a.with_birds, 'validation': a.with_birds // 20, 'test': 0}[split]     # the test stays as it was
        want = choose(split, lists, names, *n, random.Random(1), a.group, local, more)
        credit = {r['ImageID']: r for r in rows(lists['info']) if r['ImageID'] in want}
        free = {i for i, r in credit.items() if '/licenses/by/' in r['License']}
        if len(free) < len(want):
            print(f'  {len(want) - len(free)} left out: licence not listed as CC BY')
        folder = a.out / split
        folder.mkdir(exist_ok=True)
        todo, good, begin = sorted(free), {}, time.time()
        with ThreadPoolExecutor(a.workers) as pool:
            for i, (name, ok) in enumerate(zip(todo, pool.map(lambda x: picture(split, x, folder, a.have), todo)), 1):
                if ok:
                    good[name] = want[name]
                if i % 500 == 0 or i == len(todo):
                    left = (time.time() - begin) / i * (len(todo) - i) / 60
                    print(f'\r  {split}: {i} of {len(todo)} pictures, {i - len(good)} failed, {left:.0f} min left ', end='',
                          flush=True)
        print()
        (a.out / f'{split}.json').write_text(json.dumps(good))
        with open(a.out / f'{split}-credits.csv', 'w', newline='', encoding='utf-8') as f:
            w = csv.writer(f)
            w.writerow(['picture', 'author', 'title', 'page', 'licence'])
            w.writerows([i, credit[i]['Author'], credit[i]['Title'], credit[i]['OriginalLandingURL'], credit[i]['License']]
                        for i in sorted(good))


if __name__ == '__main__':
    sys.exit(main())
