#!/usr/bin/env python3
"""Apply OMKit's own loader patch (release/platforms/om5m2/fw1100/patch.json of the pinned OMKit checkout) to the stock
E148 1.1 main component, for OM-Emu only. Checks the official file's SHA-256, the payload before, every edited range's
size, and the payload after, exactly as OMKit records them. Writes nothing a camera can install (no container, no
checksum): the output is a decoded payload for tools/dev/sess.mjs.

    python3 spike/omkit/apply_loader.py OMKIT_DIR STOCK.BIN OUT_DIR
"""
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from oly_container import parse  # noqa: E402


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    omkit, stock_path, out = (Path(a) for a in sys.argv[1:])
    spec = json.loads((omkit / 'release/platforms/om5m2/fw1100/patch.json').read_text())
    stock = stock_path.read_bytes()
    if hashlib.sha256(stock).hexdigest() != spec['input']['sha256']:
        sys.exit('not the official E148 1.1 file')
    out.mkdir(parents=True, exist_ok=True)
    blocks = {b.kind: b.payload for b in parse(stock)}
    (out / 'stock_0100.bin').write_bytes(blocks[0x100])   # the stock baseline for the same runs
    (out / 'stock_0101.bin').write_bytes(blocks[0x101])
    for comp in spec['components']:
        kind = int(comp['kind'], 16)
        data = bytearray(blocks[kind])
        assert hashlib.sha256(data).hexdigest() == comp['payload_sha256_before'], comp['name']
        for e in comp['edits']:
            new = bytes.fromhex(' '.join(e['bytes']))
            off = int(e['offset'], 16)
            assert len(new) == e['size'] and int(e['address'], 16) - off == 0x60021020, e['name']
            data[off:off + len(new)] = new
        assert hashlib.sha256(data).hexdigest() == comp['payload_sha256_after'], comp['name']
        (out / ('omkit_%04x.bin' % kind)).write_bytes(data)
        print(f'{comp["name"]}: {len(comp["edits"])} edits, payload after {comp["payload_sha256_after"][:12]}... OK')


if __name__ == '__main__':
    main()
