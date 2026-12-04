#!/usr/bin/env python3
"""Make releases/NAME from a strict build of the base (tools/oly_patch.py --decoded) and the stock update file.

    python3 tools/mkrelease.py NAME BUILD_DIR STOCK.BIN [--camera-tested] [--gpu=1|2] [--card-only]

Since the card-only loader (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §4.4) a release is one of two kinds:
  - a base release: the flashed base (FastEndCb's hook, the loader, the settings schema, the resource aliases) as the
    changed byte runs of the expanded main program, the resource-ID aliases and the hashes patch.py checks, plus the
    card file OM5MOD/CADUCEUS.BIN made for it. Made when no release in releases/ has this build's base;
  - a card-only release: the card file alone, for a base already released (same base id and package SHA-256). The
    user keeps the base they flashed; patch.py writes no update file.
--card-only refuses to make a base release (a card file for an unknown base is refused either way: the release names
its base). Both kinds record the base id, the base package's SHA-256 and the card file's SHA-256. The card file is
made here (tools/mkcardblock.py) with the release name in its header.

--gpu: patch.py also writes OM5MOD/GPU.TXT with that switch (2: the GPU drawings alone, 1: diagnostic, under the CPU
drawings, with calibration marks and the status line; research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md).

patch.py needs no assembler to apply a release."""
import json, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))
from card.mklooks import looks_bin
from oly_container import parse, sha256
from oly_compress import expand_image

SRC = ROOT / 'firmware' / 'om5ii'


def runs(a, b, gap=8):
    out, i, n = [], 0, len(a)
    diff = [k for k in range(n) if a[k] != b[k]] if n < 1 << 16 else None
    if diff is None:
        import itertools
        diff = [k for k, (x, y) in enumerate(zip(a, b)) if x != y]
    start = prev = None
    for k in diff:
        if start is None:
            start = prev = k
        elif k - prev > gap:
            out.append((start, prev + 1)); start = prev = k
        else:
            prev = k
    if start is not None:
        out.append((start, prev + 1))
    return out


def main():
    name, build, stock = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
    spec = json.loads((SRC / 'patch.json').read_text())
    report = json.loads((build / 'build.json').read_text())
    data = stock.read_bytes()
    blocks = {b.kind: b for b in parse(data)}
    base = int(spec['components']['0x100']['cpu_base'], 16)
    before = expand_image(blocks[0x100].payload)
    after = (build / 'decoded' / '0100.bin').read_bytes()
    edits = [{'address': hex(base + s), 'before_sha256': sha256(before[s:e]), 'bytes': after[s:e].hex()}
             for s, e in runs(before, after)]
    release = {
        'schema': 'caduceus-om5-release/1', 'name': name, 'model': 'OM-5 Mark II', 'model_code': 'E148',
        'firmware': '1.1', 'camera_tested': '--camera-tested' in sys.argv,
        'stock': {'file': 'OLY_E_148_1100_0000_0000.BIN', 'bytes': len(data), 'sha256': sha256(data)},
        'main': {'cpu_base': hex(base), 'expanded_before_sha256': sha256(before),
                 'expanded_after_sha256': sha256(after), 'stored_after_sha256': report['components']['0x100']['sha256'],
                 'edits': edits},
        'resource': {'aliases': spec['resource_aliases'][0]['aliases'],
                     'after_sha256': report['components']['0x101']['sha256']},
        'package': {'file': 'DCOLYMP/E1489999.BIN', 'bytes': report['package_bytes'], 'sha256': report['package_sha256']},
    }
    if spec['components']['0x100'].get('stream_length'):
        release['main']['stream_length'] = spec['components']['0x100']['stream_length']
    for key in ('lz4_recipe', 'artwork'):
        if key in spec['resource_aliases'][0]:
            release['resource'][key] = spec['resource_aliases'][0][key]
    import mkcardblock
    base_id = mkcardblock.symbols(build / 'assembly/base/patch.elf')['BASE_ID'][0]
    release['base_id'] = f'{base_id:#010x}'
    known = None                 # a released base with this id and package
    for other in sorted((ROOT / 'releases').glob('*/patch.json')):
        rel = json.loads(other.read_text())
        if other.parent.name != name and rel.get('base_id') == release['base_id'] and 'main' in rel:
            # The base id leaves out the loader (tools/base_id.py), so a loader change keeps the id: another package
            # with this id is a new base release (its card files and the older base's take each other), never a
            # card-only release for the older one
            if rel['package']['sha256'] == release['package']['sha256']:
                known = other.parent.name
    out = ROOT / 'releases' / name
    if known:
        release = {'schema': 'caduceus-om5-release/2', 'name': name, 'model': 'OM-5 Mark II', 'model_code': 'E148',
                   'firmware': '1.1', 'camera_tested': '--camera-tested' in sys.argv, 'card_only': True,
                   'base_id': release['base_id'], 'base': {'release': known, 'package_sha256': release['package']['sha256']}}
    elif '--card-only' in sys.argv:
        sys.exit(f'no release in releases/ has base id {release["base_id"]}: a card file for an unknown base is refused')
    else:
        release['schema'] = 'caduceus-om5-release/2'
        release['base'] = {'release': name, 'package_sha256': release['package']['sha256']}
    library = json.loads((ROOT / 'looklab/films.json').read_text(encoding='utf-8'))['films']
    by_name = {film['name']: film for film in library}
    starter = json.loads((ROOT / 'card/starter.json').read_text(encoding='utf-8'))
    bank = looks_bin([by_name[film] for film in starter])
    out.mkdir(parents=True, exist_ok=True)
    (out / 'LOOKS.BIN').write_bytes(bank)
    # The card file (format 2): every hook, UI word and code body, made for exactly this base (its base id); the
    # loader checks the id, the CRC-32 and every patched site's stock bytes before it writes anything
    report = mkcardblock.build(build, name[:16])
    data = (build / report['file']).read_bytes()
    (out / 'CADUCEUS.BIN').write_bytes(data)
    release['card_block'] = {'file': 'OM5MOD/CADUCEUS.BIN', 'format': 2, 'sha256': sha256(data), 'bytes': len(data),
                             'base_id': report['base_id']}
    gpu = [o[6:] for o in sys.argv if o.startswith('--gpu=')]
    if gpu:
        if gpu[0] not in ('1', '2'):
            sys.exit('--gpu takes 1 or 2')
        release['gpu_switch'] = {'file': 'OM5MOD/GPU.TXT', 'text': gpu[0]}
    (out / 'patch.json').write_text(json.dumps(release, indent=1) + '\n')
    if release.get('card_only'):
        print(f'{out}/patch.json: card-only release for base {release["base"]["release"]} ({release["base_id"]}), '
              f'card file {release["card_block"]["sha256"]}')
    else:
        print(f'{out}/patch.json: base release {release["base_id"]}, {len(edits)} runs, '
              f'{sum(len(e["bytes"]) // 2 for e in edits)} bytes, package {release["package"]["sha256"]}')


if __name__ == '__main__':
    main()
