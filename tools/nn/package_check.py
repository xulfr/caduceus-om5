#!/usr/bin/env python3
"""BIRD.DSP and BIRD.BIN as the camera would use them, in the engine emulator, against the exact model.

    PYTHONPATH=FENYKL/py python3 tools/nn/package_check.py RUN PICTURE

RUN is export.py's folder. PICTURE is any image file, cut to 4:3 and scaled to the network's size. Everything the run
needs is taken from the two files alone; only what is expected comes from RUN/bird.npz. About 12 minutes."""
import argparse
import math
import struct
import sys
import zlib
from pathlib import Path

import cv2
import numpy as np
from fenykl.dsp import Boot, Program, Word

import emulate
import net
import package


def weights(path):
    f, out = np.load(path), {}
    for n in net.BIRD:
        c = [net.Conv(f[f'{n.name}.{i}.w'].astype(np.int64), f[f'{n.name}.{i}.bias'].astype(np.int64),
                      int(f[f'{n.name}.{i}.shift']), int(f[f'{n.name}.{i}.leak'])) for i in range(1 + (n.kind == 'dsc'))]
        out[n.name] = tuple(c) if n.kind == 'dsc' else c[0]
    return out


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('run', type=Path)
    a.add_argument('picture')
    a = a.parse_args()
    dsp, file = (a.run / 'BIRD.DSP').read_bytes(), (a.run / 'BIRD.BIN').read_bytes()
    magic, version, head, words, row, size, _, at, consts, consts_at = struct.unpack_from('<IHHI6H', dsp)
    assert (magic, version, len(dsp)) == (0x444b4d4f, 1, head + words * row + consts)
    code = Program(tuple(Word.from_bytes(dsp[head + i * row:][:size]) for i in range(words)))
    tag, version, heads, blob, memory, picture, w, h, crc = struct.unpack_from('<4sHHIIIHHI', file)
    blob, pieces = file[256:256 + blob], package.pieces(file)
    assert (tag, zlib.crc32(blob)) == (b'BIRD', crc) and version in (1, 2)
    im = cv2.imread(a.picture)[..., ::-1]
    k = min(im.shape[1] / 4, im.shape[0] / 3)
    y, x = int(im.shape[0] - 3 * k) // 2, int(im.shape[1] - 4 * k) // 2
    im = cv2.resize(im[y:y + int(3 * k), x:x + int(4 * k)], (w, h), interpolation=cv2.INTER_AREA)
    want = net.run(net.BIRD, weights(a.run / 'bird.npz'), im)
    boot = Boot()
    boot.put(emulate.MEMORY, blob, 'blob')
    boot.put(emulate.MEMORY + picture, np.concatenate([im, np.zeros((h, w, 1), np.uint8)], axis=2).tobytes(), 'picture')
    with emulate.any_size(True):
        job = emulate.pieces(boot, code, pieces, at, (consts_at, dsp[head + words * row:]))
    ok = str(job.flow.stop) == 'Stop.HALT'
    print(f'{len(pieces)} pieces, {len(job.flow.steps)} words run in the last, {job.flow.stop}')
    for i, name in enumerate(net.HEADS):
        place, cols, rows, cell, c, per, _, *scale = struct.unpack_from('<I6H5i', file, 32 + 36 * i)
        got = boot.read(emulate.MEMORY + place, rows * c * per * 64)
        v = np.frombuffer(bytes(got.data), '<i2').reshape(rows, c, per * 32).transpose(1, 0, 2)[..., :cols]
        known = np.frombuffer(bytes(got.known), np.uint8).reshape(rows, c, -1, 2).all(axis=3).transpose(1, 0, 2)[..., :cols]
        bad = int((v != want[name]).sum() + (~known).sum())
        ok &= not bad
        print(f'{name}: {v.size} values, {bad} wrong or unknown, best score {1 / (1 + math.exp(-int(v[0].max()) * scale[0] / (1 << 24))):.3f}')
    print('exact' if ok else 'WRONG')
    sys.exit(not ok)


if __name__ == '__main__':
    main()
