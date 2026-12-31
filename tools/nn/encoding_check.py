#!/usr/bin/env python3
"""What the engine emulator does not look at: does a program write its transfers and jumps as the programs do that are
known to run on the camera?

    python3 tools/nn/encoding_check.py REFERENCE PROGRAM.DSP...

REFERENCE: a folder of .DSP programs that run on the OM-5 Mark II (OMKit's resources/dsp). Three rules (D274, D279):
- every wait for a transfer names the register that was handed to the stream engine last. All 118 waits of OMKit's programs
  do, and no wait of theirs or of the firmware's names a register that was not one the program hands;
- the first word is the reference's, and nothing after it writes B0: it holds 1 there, and the camera's stream engine drops every
  value and wait while it holds anything else (D279).
- a control word's R field (bits 120..122) has a value that it has with the same operation in the reference. A wrong one ran into
  the camera's 100 ms deadline on nsud-dev's E-M5 Mark III.
Exit 0: all hold for every program."""
import struct
import sys
from pathlib import Path

HAND, WAIT = 0x1c, 0x1d
GDST = 0x1f << 224                          # the register of a port that the first word leaves closed
BSRC, BDST = ((267, 268), 3), (211, 215)    # the enable of the main port of B and its idle value; the register it writes


def words(path):
    b = path.read_bytes()
    n = struct.unpack_from('<I', b, 8)[0]
    return [int.from_bytes(b[64 + 64 * i:][:40], 'little') for i in range(n)]


def bits(w, first, last):
    return w >> first & (1 << last - first + 1) - 1


def zero_b(program):
    """The words that write B0"""
    return [i for i, w in enumerate(program) if bits(w, *BSRC[0]) != BSRC[1] and bits(w, *BDST) == 0]


def control(program):
    return {(bits(w, 313, 319), bits(w, 120, 122)) for w in program if bits(w, 313, 319) < 0x7f}


def waits(program):
    """(right, wrong): the words that wait, by whether they name the register handed in the nearest word before"""
    last, out = None, ([], [])
    for i, w in enumerate(program):
        head, a, b = bits(w, 308, 312), bits(w, 110, 114), bits(w, 115, 119)
        if head == HAND and a == 0:
            last = b
        elif head == WAIT:
            out[a != 0 or b != last].append(i)
    return out


def main():
    reference = [words(p) for p in sorted(Path(sys.argv[1]).glob('*.DSP'))]
    assert reference and not any(waits(p)[1] for p in reference), 'the reference itself does not keep the rule'
    known, ok = set().union(*map(control, reference)), True
    for path in map(Path, sys.argv[2:]):
        program = words(path)
        right, wrong = waits(program)
        odd = sorted(control(program) - known)
        first = any(not (program[0] ^ p[0]) & ~GDST for p in reference)
        b0 = [i for i in zero_b(program) if i]
        good = right and not wrong and not odd and first and not b0
        ok &= bool(good)
        print(f'{"right" if good else "WRONG"}: {path.name}: {len(right)} waits name what was handed last'
              + (f', {len(wrong)} do not (words {wrong[:8]})' if wrong else '')
              + ('' if first else '; ANOTHER first word') + (f'; B0 written in words {b0[:8]}' if b0 else '')
              + (f'; operation and R field not in the reference: {odd}' if odd else ''))
    sys.exit(not ok)


if __name__ == '__main__':
    main()
