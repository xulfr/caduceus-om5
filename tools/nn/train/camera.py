"""What the network gets on the camera, made from a photo: Live View's picture of 640 x 480, and FRONT.DSP's way (../front.py)
from there to 512 x 384, for the whole picture or for the closer look at a half of it across and down.

FRONT.DSP adds two rows and four pixels a sample and takes the nearest sample. The conversion between Y Cb Cr and R G B is
linear, so the same sums on R G B are the same but for rounding."""
import functools

import cv2
import numpy as np

LIVE = 640, 480
NEAR = 320, 240


def _places(n, size):
    """The two source rows of each picture row (front_rows)"""
    y = np.arange(size)
    return ((4 * y + 2) * n - n) // (4 * size), ((4 * y + 2) * n + n) // (4 * size)


@functools.lru_cache(8)
def _maps(h, w, width, height):
    i = np.clip(((2 * np.arange(width) + 1) * (w // 2) + width) // (2 * width), 1, w // 2 - 1) * 2
    return [np.stack(np.broadcast_arrays(i[None], r[:, None]), -1).astype(np.int16) for r in _places(h, height)]


def front(im, width=512, height=384):
    """im: rows x columns x 3 bytes, 4:3"""
    upper, lower = _maps(*im.shape[:2], width, height)
    four = cv2.boxFilter(im, cv2.CV_16U, (4, 1), anchor=(2, 0), normalize=False)      # columns 2 i - 2 .. 2 i + 1
    rows = [cv2.remap(four, m, None, cv2.INTER_NEAREST) for m in (upper, lower)]
    return cv2.convertScaleAbs((cv2.add(*rows) + 4) >> 3)


def look(im, rng, much=1.0):
    """Live View's sharpening, hard contrast, and now and then the stripes of a screen. im: B G R bytes"""
    if rng.random() < 0.6 * much:                              # sharpened: light and dark seams along the edges
        soft = cv2.GaussianBlur(im, (0, 0), float(rng.uniform(0.6, 1.5)))
        k = float(rng.uniform(0.3, 2.0))
        im = cv2.addWeighted(im, 1 + k, soft, -k, 0)
    if rng.random() < 0.4 * much:                              # contrast: an S curve about a middle
        x = np.arange(256) / 255
        mid, k = rng.uniform(0.35, 0.6), rng.uniform(2, 5.5)
        s = 1 / (1 + np.exp(-k * (x - mid)))
        s = (s - s[0]) / (s[-1] - s[0])
        im = cv2.LUT(im, (s * 255).round().astype(np.uint8))
    if rng.random() < 0.15 * much:
        im = stripes(im, rng)
    return im


def stripes(im, rng):
    """A photographed screen: bands a few pixels wide, bent a little, not the same in the three colours"""
    h, w = im.shape[:2]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    period = float(np.exp(rng.uniform(np.log(3), np.log(24))))
    turn = float(rng.normal(0, 0.15)) + (np.pi / 2 if rng.random() < 0.25 else 0)
    u = (y * np.cos(turn) + x * np.sin(turn)) / period
    bend = (((x - w * rng.uniform(0, 1)) / w) ** 2 * rng.uniform(-4, 4) + ((y - h * rng.uniform(0, 1)) / h) ** 2 * rng.uniform(-4, 4))
    phase = 2 * np.pi * (u + bend.astype(np.float32))
    shift = rng.uniform(0, 2 * np.pi) + rng.normal(0, 1.2, 3)
    deep = rng.uniform(0.04, 0.3)
    c, s = np.cos(phase), np.sin(phase)
    part = [(float(np.cos(q)), float(-np.sin(q)), float(deep * rng.uniform(0.5, 1))) for q in shift]
    wave = cv2.merge([cv2.addWeighted(c, x * k, s, y * k, 1) for x, y, k in part])
    return cv2.multiply(im, wave, dtype=cv2.CV_8U)
