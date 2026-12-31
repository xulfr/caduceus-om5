#!/usr/bin/env python3
"""Smaller copies of the training pictures in one file, for views that need no more: python small.py DATA

Decoding, and opening a file for each picture, hold up a training more than the graphics card does. Makes DATA/train.pack
(JPEGs one after another) and DATA/train-pack.json (name: place, length). Nothing changes without them."""
import json
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import cv2

from train import SMALL


def one(path):
    im = cv2.imread(str(path), cv2.IMREAD_COLOR | cv2.IMREAD_IGNORE_ORIENTATION)
    k = SMALL / max(im.shape[:2])
    if k > 0.9:
        return path.stem, path.read_bytes()
    im = cv2.resize(im, None, fx=k, fy=k, interpolation=cv2.INTER_AREA)
    return path.stem, cv2.imencode('.jpg', im, [cv2.IMWRITE_JPEG_QUALITY, 92])[1].tobytes()


if __name__ == '__main__':
    data, where, at = Path(sys.argv[1]), {}, 0
    with ProcessPoolExecutor(12) as pool, open(data / 'train.pack', 'wb') as f:
        for name, x in pool.map(one, sorted((data / 'train').glob('*.jpg')), chunksize=64):
            f.write(x)
            where[name] = at, len(x)
            at += len(x)
    (data / 'train-pack.json').write_text(json.dumps(where))
