#!/usr/bin/env python3
"""The picture program with the camera's own list builder (omkit3/ext/cadfind/front.h) in the engine emulator, against
front.py's exact model.

    PYTHONPATH=FENYKL/py python3 tools/nn/front_check.py [--rows N]

--rows N: the list for the first N rows of the picture alone (default 80); 384 is the whole picture."""
import argparse
import ctypes
import struct
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ProcessPoolExecutor
from math import floor
from fractions import Fraction
from pathlib import Path

import numpy as np
from fenykl.dsp import Boot

import emulate
import front
import routines as r

HERE = Path(__file__).resolve().parent
FIND = HERE.parents[1] / 'omkit3/ext/cadfind'
C = '''typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#include "front.h"
int build(front_geom *g, void *mem, u32 rows) { return front_fit(g) || front_build(g, mem, rows) ? -1 : 0; }
int bytes(void) { return FRONT_BYTES; }
'''
BLOCK, SOURCE, TARGET = 0xA0000000, 0xA1000000, 0xA2000000
# name, picture width and height, the shown part (x, y, w, h), and for the closer look the way from the picture's address to the
# source's: columns (in 32), rows
CASES = [('1280 x 960', 1280, 960, None), ('1920 x 1080', 1920, 1080, None), ('1920 x 1080, middle 4:3', 1920, 1080, (240, 0, 1440, 1080)),
         ('640 x 480', 640, 480, None), ('1024 x 1024, a part off the grid', 1024, 1024, (34, 10, 900, 1000)),
         ('640 x 480, a closer look', 640, 480, (0, 0, 320, 240), (160, 57))]


class Geom(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in 'stride x y w h to_x to_y to_w to_h'.split()]


def library(folder):
    src, lib = Path(folder) / 'f.c', Path(folder) / 'f.so'
    src.write_text(C)
    subprocess.run(['gcc', '-shared', '-fPIC', '-O1', '-Wall', '-Wextra', '-Werror', f'-I{FIND}', src, '-o', lib], check=True)
    return ctypes.CDLL(str(lib))


def want(g, source):
    """The model on places worked out here in fractions, not with the C code"""
    rows_a, rows_b, pixels = [], [], []
    for y in range(384):
        if not g.to_y <= y < g.to_y + g.to_h:
            rows_a.append(-1)
            rows_b.append(-1)
            continue
        step = Fraction(g.h, g.to_h)
        at = (y - g.to_y + Fraction(1, 2)) * step
        rows_a.append(g.y + floor(at - step / 4))
        rows_b.append(g.y + floor(at + step / 4))
    for x in range(512):
        if not g.to_x <= x < g.to_x + g.to_w:
            pixels.append(-1)
            continue
        at = (x - g.to_x + Fraction(1, 2)) * Fraction(g.w // 2, g.to_w)
        pixels.append(g.x // 2 + min(max(floor(at + Fraction(1, 2)), 1), g.w // 2 - 1))
    return front.model(rows_a, rows_b, pixels, source)


def case(name, width, height, part, move, seed, rows):
    begin = time.time()
    with tempfile.TemporaryDirectory() as t:
        lib = library(t)
        mem = ctypes.create_string_buffer(lib.bytes())
        g = Geom((width * 2 + 63) & ~63, *(part or (0, 0, width, height)))
        if lib.build(ctypes.byref(g), mem, rows):
            return False, f'WRONG: {name}: the list builder refuses it'
    rng = np.random.default_rng(seed)
    source = rng.integers(0, 256, (height, g.stride), dtype=np.uint8)
    source[: height // 3] = np.repeat(rng.integers(0, 2, (height // 3, g.stride // 32), dtype=np.uint8) * 255, 32, axis=1)
    block = bytearray(mem.raw)
    p = front.program()
    boot = Boot()
    boot.put(BLOCK, bytes(block), 'block')
    boot.put(SOURCE, source.tobytes(), 'source')
    boot.put(TARGET, bytes([0xee]) * (384 * 2048), 'target')
    with emulate.any_size(True):
        job = boot.run(p.assemble(), request=[(r.PARAM, struct.pack('<4I', BLOCK, 0, SOURCE + move[1] * g.stride + move[0] * 2, TARGET)), (r.LIST, p.constants())], limit=20_000_000)
    got = boot.read(TARGET, 384 * 2048)
    v = np.frombuffer(bytes(got.data), np.uint8).reshape(384, 512, 4)
    known = np.frombuffer(bytes(got.known), np.uint8).reshape(384, 512, 4)
    w = want(g, source[move[1]:, move[0] * 2:])
    n = rows
    wrong = int((v[:n, :, :3] != w[:n]).sum() + (v[:n, :, 3] != 0).sum())
    unknown = int((known[:n] == 0).sum())
    ok = not wrong and not unknown and str(job.flow.stop) == 'Stop.HALT'
    return ok, (f'{"exact" if ok else "WRONG"}: {name} to {g.to_w} x {g.to_h} at {g.to_x},{g.to_y}: {n} rows, {wrong} wrong, '
                f'{unknown} unknown, {len(job.flow.steps)} words run, {job.flow.stop}, {time.time() - begin:.0f} s')


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('--rows', type=int, default=80)
    a.add_argument('--only', type=int)
    o = a.parse_args()
    at = (FIND / 'front_at.h').read_text() == front.header(front.program())
    print('front_at.h', 'fits the program' if at else 'is of ANOTHER program: front.py --header')
    ok = at
    cases = [(*c[:4], c[4] if len(c) > 4 else (0, 0), i) for i, c in enumerate(CASES) if o.only in (None, i)]
    with ProcessPoolExecutor(4) as pool:
        for f in [pool.submit(case, *c, o.rows) for c in cases]:
            good, text = f.result()
            print(text, flush=True)
            ok &= good
    sys.exit(not ok)


if __name__ == '__main__':
    main()
