#!/usr/bin/env python3
"""The files of CADNNT, the module that runs the detector's layers on the camera's own engine and checks every value.

    PYTHONPATH=FENYKL/py python3 tools/nn/camera_test.py OUT [--emulate N]

OUT gets NN1 (narrow maps, sums past 16 bits), NN2 (wide maps), NN3 (the whole bird network, 512 x 384, written in place),
each as .DSP (the program) and .NNT (what it runs on and the hashes of what must come out). The weights are random, not
trained, so that every sum is exercised. The picture is made by the camera from a seed (`picture`).
--emulate N: file N through the engine emulator first, from the two files alone (1 and 2: seconds; 3: about 12 minutes).

NAME.NNT, little-endian: 'NNTT', u16 version 1, u16 maps, u32 blob bytes, memory, picture's place, pixels, seed, estimate (us),
blob's hash, zeros to 64; a map each: char name[8], u32 place, vectors, bytes of a vector that count, hash, 0, 0; zeros to a
multiple of 64; the blob. Places are bytes from the start of the memory."""
import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from fenykl.dsp import Boot, Program, Word

import detector_check as d
import emulate
import net
import package
import routines as r
import timing
from compile import LANES, Plan, vectors

SETS = [('NN1', d.NARROW, 256, 64, 2, 30000, True), ('NN2', d.WIDE, 512, 32, 5, 30000, True),
        ('NN3', net.BIRD, net.WIDTH, net.HEIGHT, 11, 6000, False)]


def counted(raw, valid):
    """The bytes that count: the first `valid` of every vector"""
    return np.frombuffer(raw, np.uint8).reshape(-1, 64)[:, :valid].tobytes()


def make(out, name, layers, width, height, seed, size, keep):
    weights = net.random_weights(layers, seed, size)
    plan = Plan(layers, weights, width, height, keep=keep)
    raw = package.picture(seed, width, height)
    want = net.run(layers, weights, np.frombuffer(raw, np.uint8).reshape(height, width, 4)[..., :3])
    maps = b''
    names = [n.name for n in layers if keep or n.name in net.HEADS]
    for n in names:
        c, h, w = plan.shape[n]
        v = np.zeros((h, c, vectors(w) * LANES), '<i2')
        v[..., :w] = want[n].transpose(1, 0, 2)
        valid = 2 * min(w, LANES)
        maps += struct.pack('<8s6I', n.encode(), plan.address(n), h * c * vectors(w), valid, package.hashed(counted(v.tobytes(), valid)), 0, 0)
    maps += bytes(-len(maps) % 64)
    est = int(timing.estimate(plan)[0] * 1000)
    head = struct.pack('<4sHH7I', b'NNTT', 1, len(names), len(plan.blob), plan.size, plan.address('image'), width * height, seed, est,
                       package.hashed(plan.blob))
    (out / f'{name}.DSP').write_bytes(package.image(plan, name))
    (out / f'{name}.NNT').write_bytes(head.ljust(64, b'\0') + maps + plan.blob)
    print(f'{name}: {len(plan.program.words)} words, {plan.size >> 10} KB, {len(names)} maps, about {est / 1000:.2f} ms', flush=True)


def check(out, name):
    """What CADNNT does, with the emulator for the engine"""
    dsp, f = (out / f'{name}.DSP').read_bytes(), (out / f'{name}.NNT').read_bytes()
    n = struct.unpack_from('<I', dsp, 8)[0]
    code = Program(tuple(Word.from_bytes(dsp[64 + 64 * i:][:40]) for i in range(n)))
    _, _, maps, size, _, place, pixels, seed, _, crc = struct.unpack_from('<4sHH7I', f)
    blob = f[64 + (32 * maps + 63 & ~63):]
    assert len(blob) == size and package.hashed(blob) == crc
    boot = Boot()
    boot.put(emulate.MEMORY, blob, 'blob')
    boot.put(emulate.MEMORY + place, package.picture(seed, pixels, 1), 'picture')
    with emulate.any_size(True):
        job = boot.run(code, request=[(r.PARAM, struct.pack('<II', emulate.MEMORY, 0)), (r.LIST, dsp[64 + 64 * n:])], limit=20_000_000)
    ok = str(job.flow.stop) == 'Stop.HALT'
    for i in range(maps):
        title, at, vecs, valid, want = struct.unpack_from('<8s4I', f, 64 + 32 * i)
        got = boot.read(emulate.MEMORY + at, vecs * 64)
        same = all(counted(bytes(got.known), valid)) and package.hashed(counted(bytes(got.data), valid)) == want
        ok &= same
        print(f'  {title.rstrip(bytes(1)).decode()}: {"right" if same else "WRONG"}')
    print(f'{name}: {"all right" if ok else "WRONG"}, {len(job.flow.steps)} words run', flush=True)
    return ok


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('out', type=Path)
    a.add_argument('--emulate', type=int, choices=(1, 2, 3))
    a = a.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    if a.emulate:
        sys.exit(not check(a.out, f'NN{a.emulate}'))
    for s in SETS:
        make(a.out, *s)


if __name__ == '__main__':
    main()
