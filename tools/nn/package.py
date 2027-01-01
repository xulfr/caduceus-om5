"""The engine's files of a detector: a program image (OMKit's .DSP, docs/formats/dsp.md there) and its blob (.BIN).

BIRD.BIN, little-endian: a head of 256 bytes, then the blob. The camera needs `memory` bytes at a 64-byte boundary, puts
the blob at their start and a picture of R G B 0 bytes at `picture`, and gives the program two words: the address and 0.
    0  'BIRD', u16 version 2 (1: no pieces, 'SEG1'), u16 heads, u32 blob bytes, u32 memory, u32 picture, u16 width, u16 height, u32 crc of the blob
   32  a head, 36 bytes each: u32 place, u16 columns, rows, cell (picture pixels), channels, vectors a row, 0,
       i32 x 5: 2^24 / scale for score, dx, dy, w, h
  176  'EYE1', u32 which head has the map of eyes, i32 x 3: 2^24 / scale of its channels 5 to 7: the eye's score, and its
       place from the cell's middle in cells. Zeros: a detector without eyes
  196  'CHK1', u32 seed, u32 hash: what the heads must be for the picture made from the seed (camera_test.py's `picture`), over
       every row's and channel's columns. CADFIND runs this once after loading; zeros: no check
  208  'LAY1', u32 n: after the blob a record a layer, for a camera that gets the check wrong (D278). 40 bytes: u32 place in the
       list, u32 x 4 words that end the job there (0: none), u32 the layer's map, u16 columns, vectors a row, u32 rows x
       channels, u32 hash, char[4] name
  216  'HED1', u32 which head has the map of the birds' heads, i32 x 4: 2^24 / scale of its channels 8 to 11: score, place from
       the cell's middle in cells, and the root of the side in cells. Zeros: a detector without
  240  'SEG1', u8 x 12: the network in pieces, each a run of the program of its own (D360): for the second and every further one
       where its list begins, in KB from the blob's start, which is the program's second parameter; 0: no more
A head's value (channel c, row y, column x) is the i16 at place + ((y * channels + c) * vectors * 32 + x) * 2."""
import struct
import sys
import zlib
from pathlib import Path

import numpy as np

import net
import routines as r
import timing
from compile import Plan, vectors

NAME = 'BIRD'
PIECE = 2.5                                  # ms, the longest a piece of the network should be by the estimate (D360)
PIECES = 12                                  # further ones the head has room for
SEED = 20261231                              # the self check's picture


def image(plan, name=NAME):
    """The program as an OMKit image"""
    return r.image(plan.program, 8, int(timing.estimate(plan)[0] * 1000), name)


def lcg(seed, n):
    """x = 1103515245 x + 12345, 32 bits"""
    out, x = np.empty(n, np.uint32), seed
    for i in range(n):
        x = (x * 1103515245 + 12345) & 0xffffffff
        out[i] = x
    return out


def picture(seed, width, height):
    """R G B 0 bytes: each pixel bits 8 to 31 of the next word"""
    return (lcg(seed, width * height) >> 8).astype('<u4').tobytes()


def hashed(data):
    h = 2166136261
    for w in np.frombuffer(data, '<u4').tolist():
        h = (((h << 5 | h >> 27) & 0xffffffff) ^ w) * 0x9e3779b1 & 0xffffffff
    return h


def check(weights):
    raw = np.frombuffer(picture(SEED, net.WIDTH, net.HEIGHT), np.uint8).reshape(net.HEIGHT, net.WIDTH, 4)[..., :3]
    maps = net.run(net.BIRD, weights, raw)
    return struct.pack('<4s2I', b'CHK1', SEED, hashed(b''.join(maps[h].transpose(1, 0, 2).astype('<i2').tobytes() for h in net.HEADS)))


CUT_WORDS = 4


def layers(plan, weights):
    """The records of LAY1. The hashes come from the exact model (net.py), like the check's"""
    raw = np.frombuffer(picture(SEED, net.WIDTH, net.HEIGHT), np.uint8).reshape(net.HEIGHT, net.WIDTH, 4)[..., :3]
    maps, out = net.run(plan.layers, weights, raw), b''
    for n in plan.layers:
        at, words = plan.cut(n.name)
        c, h, w = plan.shape[n.name]
        assert len(words) <= CUT_WORDS and w % 2 == 0
        out += struct.pack('<6I2HII4s', at, *words, *[0] * (CUT_WORDS - len(words)), plan.address(n.name), w, vectors(w), h * c,
                           hashed(maps[n.name].transpose(1, 0, 2).astype('<i2').tobytes()), n.name.encode())
    return out


def blob(plan, scale, weights, eyes=False, skulls=False):
    heads = b''
    for h, cell in net.HEADS.items():
        c, rows, cols = plan.shape[h]
        heads += struct.pack('<I6H5i', plan.address(h), cols, rows, cell, c, vectors(cols), 0,
                             *(round((1 << 24) / s) for s in scale[h][:5]))
    _, height, width = plan.shape['image']
    top = struct.pack('<4sHHIIIHHI', b'BIRD', 2 if len(plan.pieces) > 1 else 1, len(net.HEADS), len(plan.blob), plan.size, plan.address('image'), width, height,
                      zlib.crc32(plan.blob))
    out = (top + bytes(32 - len(top)) + heads).ljust(176, b'\0')
    if eyes:
        out += struct.pack('<4sI3i', b'EYE1', list(net.HEADS).index(net.EYES), *(round((1 << 24) / s) for s in scale[net.EYES][5:8]))
    out = out.ljust(196, b'\0') + check(weights) + struct.pack('<4sI', b'LAY1', len(plan.layers))
    if skulls:
        out += struct.pack('<4sI4i', b'HED1', list(net.HEADS).index(net.EYES), *(round((1 << 24) / s) for s in scale[net.EYES][8:12]))
    if len(plan.pieces) > 1:
        assert len(plan.pieces) <= PIECES + 1 and r.LIST_CHUNK == 1024 and plan.pieces[-1] < 256
        out = out.ljust(240, b'\0') + b'SEG1' + bytes(plan.pieces[1:])
    return out.ljust(256, b'\0') + plan.blob + layers(plan, weights)


def pieces(file):
    """The program's second parameter for each run of it that the network takes, from the detector's file"""
    return [0] + [1024 * k for k in file[244:256] if k and file[240:244] == b'SEG1']


def plan_of(weights):
    """The detector's list, in pieces"""
    return Plan(net.BIRD, weights, split=timing.split(Plan(net.BIRD, weights), PIECE))


def write(folder, weights, scale, eyes=False, skulls=False):
    plan = plan_of(weights)
    folder = Path(folder)
    text = timing.report(plan)
    (folder / f'{NAME}.DSP').write_bytes(image(plan))
    (folder / f'{NAME}.BIN').write_bytes(blob(plan, scale, weights, eyes, skulls))
    (folder / f'{NAME}.TXT').write_text(text + '\n')
    return text


if __name__ == '__main__':
    sys.exit('see train/export.py')
