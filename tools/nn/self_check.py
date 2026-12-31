#!/usr/bin/env python3
"""A detector's own check (CHK1) as the camera runs it, from its two files alone, with the engine emulator for the engine.

    PYTHONPATH=FENYKL/py python3 tools/nn/self_check.py BIRD.BIN BIRD.DSP

About 12 minutes. Exit 0: the engine's program gives the number that the file holds."""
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
    blob = file[256:256 + blob]
    assert (tag, check, zlib.crc32(blob)) == (b'BIRD', b'CHK1', crc)
    boot = Boot()
    boot.put(emulate.MEMORY, blob, 'blob')
    boot.put(emulate.MEMORY + picture, package.picture(seed, w, h), 'picture')
    with emulate.any_size(True):
        job = boot.run(code, request=[(at, struct.pack('<II', emulate.MEMORY, 0)), (consts_at, dsp[head + words * row:][:consts])], limit=20_000_000)
    out = b''
    for i in range(heads):
        place, cols, rows, _, c, per = struct.unpack_from('<I5H', file, 32 + 36 * i)
        v = np.frombuffer(bytes(boot.read(emulate.MEMORY + place, rows * c * per * 64).data), '<i2')
        out += v.reshape(rows, c, per * 32)[..., :cols].tobytes()
    got = package.hashed(out)
    ok = str(job.flow.stop) == 'Stop.HALT' and got == want
    print(f'{job.flow.stop}, {got:08x}, the file has {want:08x}: {"right" if ok else "WRONG"}')
    sys.exit(not ok)


if __name__ == '__main__':
    main()
