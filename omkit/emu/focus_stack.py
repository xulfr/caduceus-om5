#!/usr/bin/env python3
"""OM-Emu runs of focus stacking with lenses off the camera's list (omkit3/DECISIONS.md D250; omkit3/ext/caddrv/stack.c), the whole card
started as raw_edit.py does.

    OM_FW_DIR=FOLDER_OF_THE_FIRMWARE_FILE python3 omkit/emu/focus_stack.py --emu EMU --build BUILD --out NEW_DIR [--case NAME ...]

EMU is OM-Emu's main (7b8ada8b) with E148's firmware; BUILD is omkit3/build.py's output (OMKit/ and card-camera-debug/). The lens is
one of OM-Emu's lens models: the firmware asks it for its name and fills its own lens record. OM-Emu's lens does not answer everything a
Panasonic is asked, so those are not run. These runs show the camera's rule, the setting its menus go by and the switch; no
stack is taken: focus steps, the merge and its quality are for the camera."""
import argparse
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

RULE = 'call:0x606d550e:space=runtime'       # the camera's rule: may this lens stack
LISTED = 'call:0x60223174:space=runtime'     # its flag for the breathing table, which stays as it is
SWITCH = 'call:0x608555d5:d0=0x54c,d1=1,space=runtime'     # the UI asks whether Focus Stacking (1356) may be put on
MENUS = 'setting:1355'                       # what the menus go by
WORD = 'read:0x606d5524:4'
LENS_IN, LENS_ID = 'write:0xa26d98be=%s', 'write:0xa25e7284=%s'       # the mounted flag, the name in the lens record
START = ('write:0x61e43b88=00f00000 write:0xa26e2694=ff030000 write:0xa26e2698=ff030000 write:0x6084417a=ca77 '
         'call:0x605af510:space=runtime wait:3000').split()
EARLY, LATE = ['wait:1500'] + START, ['wait:4000', MENUS] + START      # the camera's first shooting state is at 4.6 s here
NEW, STOCK = 'cbcb8a01', 'c9048a01'
L17, L60 = 'olympus-17-1.8', 'olympus-60-2.8-macro'                 # off the camera's list, on it

# name: (lens, focus_stack = off, start, [(step, what it gives)])
CASES = {
    'off-list': (L17, 0, EARLY, [(WORD, NEW), (MENUS, 1), (RULE, 1), (LISTED, 0), (SWITCH, 1), ('menu', None), (MENUS, 1)]),
    # the camera's own first answer came before the core: right already in the first menu
    'late-core': (L17, 0, LATE, [(MENUS, 1), ('menu', None), (MENUS, 1), ('menu', None), ('wait:500', None), (MENUS, 1)]),
    'listed': (L60, 0, EARLY, [(WORD, NEW), (MENUS, 1), (RULE, 1), (LISTED, 1), (SWITCH, 1)]),
    'switched-off': (L17, 1, EARLY, [(WORD, STOCK), (MENUS, 0), (RULE, 0), (LISTED, 0), (SWITCH, 0)]),
    # what the camera leaves out stays out: no lens; the two Panasonic names its own rule has (and back)
    'left-out': (L17, 0, EARLY, [(LENS_IN % '00', None), (RULE, 0), (LENS_IN % '01', None), (LENS_ID % '02001110', None), (RULE, 0),
                                 (LENS_ID % '06000110', None), (RULE, 0), (LENS_ID % '00001610', None), (RULE, 1)]),
}


def given(r):
    if 'setting' in r:
        return r['setting']['value']
    return r['hex'] if 'hex' in r else int(r['d0'], 16) & 0xff


def run(a, name):
    lens, off, start, steps = CASES[name]
    out = a.out / name
    folder = Path(shutil.copytree(a.build / 'card-camera-debug', out / 'card'))
    if off:
        with (folder / 'OMKIT/OMKIT.INI').open('a') as f:
            f.write('\n[CADDRV]\nfocus_stack = off\n')
    card = out / 'card.omsd'
    subprocess.run(['node', 'emu/bin/card.mjs', 'new', card, '--model', 'E148'], cwd=a.emu, check=True, capture_output=True)
    r = subprocess.run(
        ['node', 'emu/bin/session.mjs', '--model', 'E148', '--patch', a.build / 'OMKit/release/platforms/om5m2/fw1100/patch.json',
         '--card', card, '--card-dir', folder, '--nand', 'bin', '--mod-code', '0x6345a000-0x6375a000', '--out', out / 'session',
         '--card-get', f'OMKIT/LOG/CORE.LOG={out / "CORE.LOG"}', *start, *(s for s, _ in steps)],
        cwd=a.emu, capture_output=True, text=True, timeout=600, env={**os.environ, 'OM_EMU_LENS_MODEL': lens})
    (out / 'session.log').write_text(r.stdout + r.stderr)
    if r.returncode:
        return name, [f'OM-Emu: {(r.stderr.strip() or r.stdout.strip())[-300:]}']
    got = [json.loads(line) for line in r.stdout.splitlines() if line.startswith('{"step"')][1:]
    bad = [f'{s}: {given(g)}, not {want}' for (s, want), g in zip(steps, got[len(start):]) if want is not None and given(g) != want]
    if name == 'late-core' and given(got[1]) != 0:
        bad.append('the camera\'s own answer was not 0 before the core: the case shows nothing')
    if len(got) != len(start) + len(steps):
        bad.append(f'{len(got)} of {len(start) + len(steps)} steps ran')
    return name, bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for k in ('emu', 'build', 'out'):
        ap.add_argument('--' + k, type=lambda p: Path(p).resolve(), required=True)
    ap.add_argument('--case', action='append', choices=CASES)
    ap.add_argument('--jobs', type=int, default=3)
    a = ap.parse_args()
    a.out.mkdir(parents=True)
    with ThreadPoolExecutor(a.jobs) as pool:
        results = list(pool.map(lambda n: run(a, n), a.case or CASES))
    for name, bad in results:
        print(f'{name}: {"; ".join(bad) if bad else "ok"}')
    sys.exit(any(bad for _, bad in results))


if __name__ == '__main__':
    main()
