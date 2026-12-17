#!/usr/bin/env python3
"""Pack an omkit3/build.py camera card as a trial ZIP: the card folder, an OMKIT.INI for the trial, the trial note
(omkit3/CAMERA-TRIAL.md) and SHA256SUMS.txt. Card files only: OMKit 0.3.0's loader stub is the 0.2.0 one, so the
flashed loader stays as it is.

    python3 omkit3/pack-card.py OUT card.zip [--debug] [--studio on|off]

OUT is an omkit3/build.py output. With Studio on, STUDIO.BIN is the legacy release's starter set (as on the 0.2.0 line). --debug packs OUT/card-camera-debug (debug core, CADDRV and modules) and sets
[core] log_level = debug and [debug] enabled = on; otherwise OUT/card-camera. Every built file must match OUT/manifest.json.
--studio (default on; off leaves Studio's screens out, DECISIONS.md D21, D25)."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
from zipfile import ZIP_DEFLATED, ZipFile

HERE = Path(__file__).resolve().parent
ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('out', type=Path)
ap.add_argument('output', type=Path)
ap.add_argument('--debug', action='store_true')
ap.add_argument('--studio', choices=('on', 'off'), default='on')
args = ap.parse_args()

manifest = json.loads((args.out / 'manifest.json').read_text())
want = manifest['files']
card = args.out / ('card-camera-debug' if args.debug else 'card-camera')
files = {}
for path in sorted((card / 'OMKIT').rglob('*')):
    if not path.is_file() or path.name == 'OMKIT.INI':
        continue
    name = path.relative_to(card).as_posix()
    data = path.read_bytes()
    if path.suffix in ('.BIN', '.OMM', '.OMX') and path.parent.name != 'CADCOLOR':
        key = ('debug/' if args.debug else '') + path.name
        w = want.get(key)
        if not w or w['size'] != len(data) or w['sha256'] != sha256(data).hexdigest():
            ap.error(f'{name} does not match {args.out}/manifest.json ({key})')
    files[name] = data

ini = (card / 'OMKIT' / 'OMKIT.INI').read_text().replace('\r\n', '\n')
if args.debug:
    ini = re.sub(r'(?m)^log_level = \w+$', 'log_level = debug', ini)
    if '[debug]' not in ini:
        ini = ini.rstrip('\n') + ('\n\n[debug]\n'
                                  '; a RAM log that outlives a restart: the next start logs the run before (debug core only)\n'
                                  'enabled = on\n')
if '[CADCOLOR]' in ini:
    ap.error('OMKIT.INI already has a [CADCOLOR] section')
ini = ini.rstrip('\n') + (
    '\n\n[CADCOLOR]\n'
    '; on: Studio over the picture mode screen (core 0017 draws it, CADDRV keeps the visits). off leaves Studio out:\n'
    '; the recipes last applied keep applying from CURRENT.DAT\n'
    f'studio = {args.studio}\n')
if args.debug and args.studio == 'on':
    ini += ('; debug card: each Studio key, its page and control, to the log (WARN lines "trace:")\n'
            'trace = on\n')
files['OMKIT/OMKIT.INI'] = ini.replace('\n', '\r\n').encode()
if args.studio == 'on':
    # Studio's library to start from, as the 0.2.0 line's trial cards (tools/profile-studio/pack-card.py)
    files['OMKIT/CADCOLOR/STUDIO.BIN'] = (HERE.parent / 'releases/v0.4.0-dev3/LOOKS.BIN').read_bytes()
files['CAMERA-TRIAL.md'] = (HERE / 'CAMERA-TRIAL.md').read_bytes()
files['SHA256SUMS.txt'] = ''.join(f'{sha256(d).hexdigest()}  {n}\n' for n, d in sorted(files.items())).encode()

with ZipFile(args.output, 'w', compression=ZIP_DEFLATED) as z:
    for name, data in sorted(files.items()):
        z.writestr(name, data)
with ZipFile(args.output) as z:
    for name, data in files.items():
        if z.read(name) != data:
            raise ValueError(f'archive verification failed for {name}')
print(f"{args.output}: {len(files)} files, build {manifest['build_id']}")
print(files['SHA256SUMS.txt'].decode(), end='')
