#!/usr/bin/env python3
r"""Pack an omkit3/build.py camera card as a trial ZIP: the card folder, an OMKIT.INI for the trial, the trial note
(omkit3/CAMERA-TRIAL.md) and SHA256SUMS.txt. Card files only: OMKit 0.3.0's loader stub is the 0.2.0 one, so the
flashed loader stays as it is.

    python3 omkit3/pack-card.py OUT card.zip [--debug] [--studio on|off] [--effects on|off]
                                 [--bird left|right|sweep] [--nnt DIR] [--find DIR]

OUT is an omkit3/build.py output. With Studio on, STUDIO.BIN is the legacy release's starter set (as on the 0.2.0 line). --debug packs OUT/card-camera-debug (debug core, CADDRV and modules) and sets
[core] log_level = debug and [debug] enabled = on; otherwise OUT/card-camera. Every built file must match OUT/manifest.json.
--studio (default on; off leaves Studio's screens out, DECISIONS.md D21, D25).
--effects (default off, the owner's round 28 on the 0.2.0 line): on - Studio's glow, halation, clarity, Star Light, Soft
Focus and Blur on the profiles' stills ([CADCOLOR] effects = on, [optics] effects = on, OMKit's image engine programs in
OMKIT\DSP and its lens tables in OMKIT\LENS, checked by OMKit's
tools/dspset.py; DECISIONS.md D43-D45). Grain on the profiles' stills needs neither.
--bird: a test card for subject autofocus (omkit3/ext/cadbird): CADBIRD on, with a stand-in box at that place instead of a
detector; its note is omkit3/BIRD-TRIAL.md. Studio stays as --studio says.
--nnt: a test card for the image engine (omkit3/modules/cadnnt): CADNNT on, with the files tools/nn/camera_test.py made in DIR;
its note is omkit3/NNT-TRIAL.md.
--find: Subject Detection (omkit3/ext/cadfind): CADFIND on, with FRONT.DSP (tools/nn/front.py) and every detector, NAME.DSP and
NAME.BIN, of DIR; CADBIRD beside it, for C-AF on the subject. No detector is chosen until the camera's own controls choose one."""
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
ap.add_argument('--effects', choices=('on', 'off'), default='off')
ap.add_argument('--bird', choices=('left', 'right', 'sweep'))
ap.add_argument('--nnt', type=Path)
ap.add_argument('--find', type=Path)
args = ap.parse_args()

manifest = json.loads((args.out / 'manifest.json').read_text())
# D67 (2026-12-18: the 0027 cards carried a CADCOLOR built before its last edits): a build older than the sources
# (patches, ext, modules) is refused - its build id is theirs, worked out again here
import importlib.util
_spec = importlib.util.spec_from_file_location('omkit3_build', HERE / 'build.py')
_build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_build)
_now = _build.build_id((HERE / 'OMKIT_PIN').read_text().strip())
if manifest.get('build_id') != _now:
    ap.error(f'{args.out} is build {manifest.get("build_id")}, the sources are {_now}: build again first')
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
if args.effects == 'on':
    ini, n = re.subn(r'(?ms)^(\[optics\]\n(?:;[^\n]*\n)*)effects = off$', r'\1effects = on', ini)
    if n != 1:
        ap.error('OMKIT.INI has no [optics] effects = off to turn on')
    import subprocess, sys, tempfile
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([sys.executable, str(args.out / 'OMKit/tools/dspset.py'), 'copy', 'dsp', d], check=True,
                       stdout=subprocess.DEVNULL)
        for path in sorted(Path(d).glob('*.DSP')):
            files['OMKIT/DSP/' + path.name] = path.read_bytes()
    with tempfile.TemporaryDirectory() as d:  # the lens tables: Soft Focus (soft), Blur (blur), and FXO for Star Light
        subprocess.run([sys.executable, str(args.out / 'OMKit/tools/dspset.py'), 'copy', 'lens', d], check=True,
                       stdout=subprocess.DEVNULL)
        for path in sorted(Path(d).glob('*.LNS')):
            files['OMKIT/LENS/' + path.name] = path.read_bytes()
if '[CADCOLOR]' in ini:
    ap.error('OMKIT.INI already has a [CADCOLOR] section')
ini = ini.rstrip('\n') + (
    '\n\n[CADCOLOR]\n'
    '; on: Studio over the picture mode screen (core 0017 draws it, CADDRV keeps the visits). off leaves Studio out:\n'
    '; the recipes last applied keep applying from CURRENT.DAT\n'
    f'studio = {args.studio}\n')
ini += ('; on: a photo opened in Studio is also developed from its own RAW when the dial rests. Off until photos taken\n'
        '; meanwhile have been checked on a camera (DECISIONS.md D183)\n'
        'photo_raw = off\n')
if args.effects == 'on':                    # without the key: grain alone (an explicit off would leave out the grain too)
    ini += ('; on: glow, halation, clarity, Star Light, Soft Focus and Blur of a recipe on the profiles\' stills too\n'
            '; (core.stills_fx, [optics] effects)\n'
            'effects = on\n')
if args.debug and args.studio == 'on':
    ini += ('; debug card: each Studio key, its page and control, to the log (WARN lines "trace:")\n'
            'trace = on\n')


def built(name):
    """A file of the build that is on no card by itself"""
    data = (args.out / ('debug/modules' if args.debug else 'modules') / name).read_bytes()
    w = want[('debug/' if args.debug else '') + name]
    if w['size'] != len(data) or w['sha256'] != sha256(data).hexdigest():
        ap.error(f'{name} does not match the manifest')
    return data


if args.nnt:
    files['OMKIT/MODULES/CADNNT.OMM'] = built('CADNNT.OMM')
    for n in ('NN1', 'NN2', 'NN3'):
        for kind in ('DSP', 'NNT'):
            files[f'OMKIT/CADNNT/{n}.{kind}'] = (args.nnt / f'{n}.{kind}').read_bytes()
    ini, n = re.subn(r'(?m)^CADNNT = off$', 'CADNNT = on', ini)
    if n != 1:
        ap.error('OMKIT.INI has no [modules] CADNNT = off')
    ini += ('\n[CADNNT]\n; the engine test: seconds from power-on to the first run, runs of each network. run = off: nothing is loaded\n'
            'run = on\nafter = 20\npasses = 20\n')
if args.bird:
    files['OMKIT/EXT/CADBIRD.OMX'] = built('CADBIRD.OMX')
    ini, n = re.subn(r'(?m)^CADDRV = on$', 'CADDRV = on\nCADBIRD = on', ini)
    if n != 1:
        ap.error('OMKIT.INI has no [extensions] CADDRV = on')
    ini += ('\n[CADBIRD]\n; subject autofocus test, C-AF only. There is no detector: the box is a stand-in\n'
            f'follow = on\n; off, left, right or sweep\ntest_box = {args.bird}\n')
if args.find:
    detectors = sorted(f.stem for f in args.find.glob('*.BIN'))
    if args.bird or not detectors:
        ap.error('--find: not with --bird, and DIR needs a detector (NAME.BIN and NAME.DSP)')
    for name in ('CADBIRD', 'CADFIND'):
        files[f'OMKIT/EXT/{name}.OMX'] = built(f'{name}.OMX')
    for name in ['FRONT.DSP'] + [f'{n}.{k}' for n in detectors for k in ('BIN', 'DSP')]:
        files[f'OMKIT/CADFIND/{name}'] = (args.find / name).read_bytes()
    ini, n = re.subn(r'(?m)^CADDRV = on$', 'CADDRV = on\nCADBIRD = on\nCADFIND = on', ini)
    if n != 1:
        ap.error('OMKIT.INI has no [extensions] CADDRV = on')
    ini += ('\n[CADFIND]\n; Subject Detection: the detectors are the files of OMKIT\\CADFIND. off: nothing runs and nothing is changed\n'
            '; subject: the detector looking from the first start on; none until one is chosen in the camera\n'
            'detect = on\nsubject = none\n'
            '; the frame round the subject\nbox = on\n'
            "; Subject Detection in Button Settings, and in the Super Control Panel in Face & Eye Detection's place\n"
            'controls = on\npanel = on\n'
            '; the first N pictures the detector gets, as SEENn.BMP in OMKIT\\CADFIND (0 to 9)\nsave = 2\n'
            '\n[CADBIRD]\n; C-AF goes to the subject that CADFIND has found; without one it does as always\nfollow = on\ntest_box = off\n')
# core refuses an extension whole when the sites that all of them declare do not fit its list (patch 0082)
room = int(re.search(r'(?m)^#define HOOK_DECLS (\d+)', (args.out / 'OMKit/src/core/include/omk_hook.h').read_text())[1])
sites = sum(len(re.findall(r'(?m)^(?:jump|word|region)\b', (HERE / 'ext' / Path(n).stem.lower() / 'res/claims.txt').read_text()))
            for n in files if n.endswith('.OMX'))
if sites > room:
    ap.error(f'the extensions declare {sites} sites, core has room for {room}')
files['OMKIT/OMKIT.INI'] = ini.replace('\n', '\r\n').encode()
if args.studio == 'on':
    # Studio's library to start from, as the 0.2.0 line's trial cards (tools/profile-studio/pack-card.py)
    files['OMKIT/CADCOLOR/STUDIO.BIN'] = (HERE.parent / 'releases/v0.4.0-dev3/LOOKS.BIN').read_bytes()
files['CAMERA-TRIAL.md'] = (HERE / ('NNT-TRIAL.md' if args.nnt else 'BIRD-TRIAL.md' if args.bird else 'CAMERA-TRIAL.md')).read_bytes()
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
