#!/usr/bin/env python3
"""Make OM5MOD/CADUCEUS.BIN, the card block, for one strict E148 build.

    python3 tools/mkcardblock.py --build generated/strict --out CADUCEUS.BIN

The block is firmware/om5ii/cardblock/*.s linked at a fixed address (cardblock/block.ld) against the flashed build's
symbols (BUILD/assembly/hsl/patch.elf). boot.s (cb_load) reads it at the first chance after arming and runs it only if:
  - it is whole: magic 'CADB', ABI 1, length and a CRC-32 of the body;
  - every flashed function the block calls is where this block expects it: for each such symbol the header holds
    {4-aligned address, the word the build has there}, read from BUILD/decoded/0100.bin.
A block made for another build therefore fails its checks and is not run. Writes nothing but OUT."""
import argparse
import json
import re
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'firmware/om5ii/cardblock'
MAGIC, ABI, HDR, BODY, MAX, NCHK = 0x42444143, 1, 256, 0x63700100, 0x10000, 29
BASE = 0x60021020                     # the expanded main image's address
ALWAYS = ('cb_find', 'hp_entry')      # boot.s itself: the build the block belongs to


def tool(name):
    path = shutil.which('mn10300-elf-' + name)
    if not path:
        sys.exit(f'mn10300-elf-{name} not found (see docs/OM5_PREALPHA.md for the assembler)')
    return path


def symbols(elf):
    out = {}
    for line in subprocess.run([tool('nm'), str(elf)], capture_output=True, text=True, check=True).stdout.splitlines():
        parts = line.split()
        if len(parts) == 3:
            out[parts[2]] = (int(parts[0], 16), parts[1])
    return out


def code_ranges():
    spec = json.loads((ROOT / 'firmware/om5ii/patch.json').read_text())
    names = set()
    for group in spec['assembly']:
        names.update(group['sections'])
    return [(int(r['address'], 16), int(r['address'], 16) + r['bytes']) for r in spec['ranges']
            if r['name'] in names and 'address' in r]


def absolute_targets(source):
    """Calls, jumps and branches in a block source to a symbol the file sets with `=` to a main-image address. GAS
    assembles such a call's displacement as the address itself (no PC-relative fix-up), so the block would jump
    to garbage; found on the OM-Emu bench of the GPU wheel (2026-11-29). Firmware entries come from layout.ld."""
    text = source.read_text()
    equates = {m.group(1) for m in re.finditer(r'^\s*(\w+)\s*=\s*(0x[0-9a-fA-F]+)', text, re.M)
               if BASE <= int(m.group(2), 16) < 0x617e1020}
    return [f'{source.name}:{n}: {line.strip()}' for n, line in enumerate(text.splitlines(), 1)
            if (m := re.match(r'\s*(?:call|calls|jmp|b[a-z]+|l[a-z]+)\s+(\w+)', line)) and m.group(1) in equates]


# ---- Card format 2 (the card-only loader, firmware/om5ii/loader.s; research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §4.3)
F2_ABI, F2_HDR, F2_BUF_C, F2_MAX = 2, 64, 0x63600000, 0x80000
IMG_LO, IMG_HI = 0x60021020, 0x617e1020
KIND_DATA, KIND_HOOK = 0, 1
FLAG_CPU1 = 1                         # a site that CPU 1 runs (c3d_hook); informational, the loader treats it alike


def card2(entries, body, *, base_id, init, start, release='', build_id=0, align=64):
    """Format 2: a 64-byte header, the patch table, padding to `align`, then the body (linked at F2_BUF_C + the
    header's length). entries: [(address, kind, flags, stock bytes, new bytes)], data entries first is not required
    (the loader writes all data entries, then all hooks). Returns the file's bytes."""
    table = b''
    for address, kind, flags, stock, new in entries:
        assert len(stock) == len(new) and 1 <= len(new) <= 255, hex(address)
        assert IMG_LO <= address and address + len(new) <= IMG_HI, hex(address)
        assert kind in (KIND_DATA, KIND_HOOK)
        if kind == KIND_HOOK:
            assert address // 16 == (address + len(new) - 1) // 16, f'hook {address:#x} crosses a 16-byte line'
        row = struct.pack('<IHBB', address, len(new), kind, flags) + bytes(stock) + bytes(new)
        table += row + bytes(-len(row) % 4)
    hlen = F2_HDR + len(table)
    hlen += -hlen % align
    body_addr = F2_BUF_C + hlen
    assert body_addr <= init < body_addr + len(body) and body_addr <= start < body_addr + len(body)
    rel = release.encode('ascii')[:16].ljust(16, b'\0')
    tail = struct.pack('<IIII', body_addr, init, start, len(entries)) + rel + struct.pack('<II', build_id, 0)
    head = struct.pack('<IIIII', MAGIC, F2_ABI, base_id, hlen, len(body))
    data = bytearray(head + struct.pack('<I', 0) + tail + table)
    data += bytes(hlen - len(data))
    data += body
    assert len(data) <= F2_MAX, f'{len(data)} bytes; the loader reads at most {F2_MAX}'
    struct.pack_into('<I', data, 20, zlib.crc32(bytes(data[24:])))
    return bytes(data)


def parse2(data):
    """The fields of a format-2 file (for tests and tools), with the checks the loader makes on the file itself."""
    magic, abi, base_id, hlen, blen, crc, body_addr, init, start, count = struct.unpack_from('<10I', data)
    assert magic == MAGIC and abi == F2_ABI, 'not format 2'
    assert hlen % 64 == 0 and F2_HDR <= hlen <= len(data) and blen == len(data) - hlen
    assert crc == zlib.crc32(data[24:]) and body_addr == F2_BUF_C + hlen
    entries, at = [], F2_HDR
    for _ in range(count):
        address, length, kind, flags = struct.unpack_from('<IHBB', data, at)
        stock, new = data[at + 8:at + 8 + length], data[at + 8 + length:at + 8 + 2 * length]
        entries.append(dict(address=address, kind=kind, flags=flags, stock=bytes(stock), new=bytes(new)))
        at += 8 + 2 * length
        at += -at % 4
    assert at <= hlen
    return dict(base_id=base_id, header_length=hlen, body_length=blen, body_address=body_addr, init=init,
                start=start, release=data[40:56].rstrip(b'\0').decode('ascii'),
                build_id=struct.unpack_from('<I', data, 56)[0], entries=entries, body=bytes(data[hlen:]))


def build(build_dir, out):
    elf = build_dir / 'assembly/hsl/patch.elf'
    image = (build_dir / 'decoded/0100.bin').read_bytes()
    flashed = symbols(elf)
    ranges = code_ranges()
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        objects = []
        for source in sorted(SRC.glob('*.s')):
            bad = absolute_targets(source)
            if bad:
                sys.exit('a call / jump to an `=` firmware address (give it in layout.ld): ' + '; '.join(bad[:8]))
            obj = tmp / (source.stem + '.o')
            subprocess.run([tool('as'), '-o', str(obj), str(source)], check=True)
            objects.append(obj)
        blk = tmp / 'block.elf'
        subprocess.run([tool('ld'), '--no-relax', '-T', str(SRC / 'block.ld'), '--just-symbols=' + str(elf),
                        '-o', str(blk), *map(str, objects)], check=True)
        body_file = tmp / 'body.bin'
        subprocess.run([tool('objcopy'), '-O', 'binary', '--only-section=.text', str(blk), str(body_file)], check=True)
        body = body_file.read_bytes()
        undefined, defined = set(), set()
        for obj in objects:
            for line in subprocess.run([tool('nm'), '-u', str(obj)], capture_output=True, text=True,
                                       check=True).stdout.splitlines():
                undefined.add(line.split()[-1])
            defined.update(symbols(obj))
        undefined -= defined              # another block file's symbol, not the flashed build's
        own = symbols(blk)
    if own.get('cb_entries', (0,))[0] != BODY:
        sys.exit('cb_entries must be the first thing in the block')
    checks = []
    for name in sorted(undefined | set(ALWAYS)):
        if name not in flashed:
            sys.exit(f'{name}: not in the flashed build')
        addr = flashed[name][0]
        if not any(lo <= addr < hi for lo, hi in ranges):
            continue                      # stock code or data: fixed for E148 1.1
        aligned = addr & ~3
        word = struct.unpack_from('<I', image, aligned - BASE)[0]
        checks.append((aligned, word, name))
    checks = sorted(set(checks))
    if len(checks) > NCHK:
        sys.exit(f'{len(checks)} checks, at most {NCHK} fit the header')
    header = struct.pack('<5I', MAGIC, ABI, len(body), zlib.crc32(body), len(checks))
    header += b''.join(struct.pack('<II', a, w) for a, w, _ in checks)
    header = header.ljust(HDR, b'\0')
    data = header + body
    if len(data) > MAX:
        sys.exit(f'{len(data)} bytes; boot.s reads at most {MAX}')
    out.write_bytes(data)
    return dict(bytes=len(data), body=len(body), checks=[(hex(a), n) for a, _, n in checks],
                symbols={k: v[0] for k, v in own.items()})


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()
    print(json.dumps(build(a.build, a.out), indent=1))


if __name__ == '__main__':
    main()
