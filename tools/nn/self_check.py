#!/usr/bin/env python3
"""A detector's own check (CHK1) as the camera runs it, from its two files alone, with the engine emulator for the engine.

    PYTHONPATH=FENYKL/py python3 tools/nn/self_check.py BIRD.BIN BIRD.DSP [LAYER...]

About 16 minutes. Exit 0: the engine's program gives the number that the file holds. With layers' names (s1 d1 ...): the list ended after
each of them, as CADFIND does when the check was wrong, against the file's own number for the layer."""
import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from fenykl.dsp import Boot, Program, Word

import emulate
import package


def main():
    file, dsp = (Path(p).read_bytes() for p in sys.argv[1:3])
    _, _, head, words, row, size, _, at, consts, consts_at = struct.unpack_from('<IHHI6H', dsp)
    code = Program(tuple(Word.from_bytes(dsp[head + i * row:][:size]) for i in range(words)))
    tag, _, heads, blob, _, picture, w, h, crc = struct.unpack_from('<4sHHIIIHHI', file)
    check, seed, want = struct.unpack_from('<4s2I', file, 196)
    blob, pieces = file[256:256 + blob], package.pieces(file)
    assert (tag, check, zlib.crc32(blob)) == (b'BIRD', b'CHK1', crc)
    records = struct.iter_unpack('<6I2HII4s', Path(sys.argv[1]).read_bytes()[256 + len(blob):])
    layers = {rec[-1].rstrip(b'\0').decode(): rec for rec in records}
    ok = [run(code, blob, pieces, picture, (seed, w, h), (at, consts_at, dsp[head + words * row:][:consts]), layers[n]) for n in sys.argv[3:]]
    if ok:
        sys.exit(not all(ok))
    maps = [struct.unpack_from('<I5H', file, 32 + 36 * i) for i in range(heads)]
    maps = [(place, rows * c, cols, per) for place, cols, rows, _, c, per in maps]
    sys.exit(not run(code, blob, pieces, picture, (seed, w, h), (at, consts_at, dsp[head + words * row:][:consts]), None, maps, want))


def run(code, blob, pieces, picture, how, const, layer, maps=(), want=0):
    at, consts_at, consts = const
    name = 'the network'
    if layer:
        cut, *words, place, cols, per, lines, want, name = layer
        words = [w for w in words if w]
        blob = blob[:cut] + struct.pack(f'<{len(words)}I', *words) + blob[cut + 4 * len(words):]
        pieces = [k for k in pieces if k <= cut]
        maps, name = [(place, lines, cols, per)], name.rstrip(b'\0').decode()
    boot = Boot()
    boot.put(emulate.MEMORY, blob, 'blob')
    boot.put(emulate.MEMORY + picture, package.picture(*how), 'picture')
    with emulate.any_size(True):
        job = emulate.pieces(boot, code, pieces, at, (consts_at, consts))
    out = b''
    for place, lines, cols, per in maps:
        v = np.frombuffer(bytes(boot.read(emulate.MEMORY + place, lines * per * 64).data), '<i2')
        out += v.reshape(lines, per * 32)[:, :cols].tobytes()
    got = package.hashed(out)
    ok = str(job.flow.stop) == 'Stop.HALT' and got == want
    print(f'{name}: {job.flow.stop}, {got:08x}, the file has {want:08x}: {"right" if ok else "WRONG"}', flush=True)
    return ok


if __name__ == '__main__':
    main()
