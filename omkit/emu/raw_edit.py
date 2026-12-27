#!/usr/bin/env python3
"""OM-Emu runs of the recipes on a RAW in Play (omkit3/DECISIONS.md D120; omkit3/ext/caddrv/raw.c, cadcolor's rawedit.h),
with the whole card started by the camera's own FastEndCb on OM-Emu's main (session.mjs --card-dir), not by sess.mjs.

    git -C EMU apply omkit/emu/om-emu-raw-play.patch      (once: the picture in Play is a RAW, its edit is answered)
    python3 omkit/emu/raw_edit.py --emu EMU --build BUILD --out NEW_DIR [--case NAME ...] [--jobs N]

EMU is OM-Emu's main (7b8ada8b) with E148's firmware; BUILD is omkit3/build.py's output, or a folder with its OMKit/ and
an unpacked trial card as card-camera-debug/ (`effects` needs one packed with --effects on). OM-Emu develops no picture: S, the
shooting parameters of the edit, is read from the firmware's own filling (0x614ce7d9) called on an empty block at each step,
with our hook in it. So these runs show the keys, the calls, the parameters, the tables, the allocator's layout and that
all of it is given back; not a picture, a time or the development itself. Screens (*.png) are for looking at.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
# FastEndCb as OM-Emu's README starts a card's core ("A mod that loads its code from the card")
START = ('wait:1500 write:0x61e43b88=00f00000 write:0xa26e2694=ff030000 write:0xa26e2698=ff030000 write:0x6084417a=ca77 '
         'call:0x605af510:space=runtime wait:3000')
# Play, a RAW, OK, RAW Data Edit: the list Current / Custom1 / ... (the two writes: the wizard's timers off, as `s2` needs)
LIST = 'wait:1500 write:0x60f3f559=00cb write:0x60f3f715=cbcb s2 wait:1500 play wait:1000 ok wait:500 ok wait:800'
FRONT, REAR, OK, MENU = 'main_dial:%+d wait:2500', 'sub_dial:%+d wait:2500', 'ok wait:2500', 'menu wait:1500'
S_AT, S_SIZE = 0x7000, 0x340
FILL = {'fn': '0x614ce7d9', 'space': 'runtime', 'scratch': 36864, 'regs': {'a0': 'scratch'},
        'mem': [['scratch+4', '=scratch+256'], ['scratch+16', '9200']], 'read': [['scratch+%d' % (256 + S_AT), S_SIZE]],
        'limit': 3000000}
ALLOC = 'read:0xa263fbd4:2'
# Studio from the control panel (run_strip.py's OPEN): the Colour list, a recipe, Up, "See it on a photo", OK, a half-press
PHOTO = ('wait:1500 write:0x608442e6=dff01c s1 ok ok wait:1500 sub_dial:+2 wait:1000 main_dial:+1 wait:1000 '
         'up wait:300 main_dial:+4 wait:300 ok wait:8000 shot:%s ok wait:500 s1 wait:1500')
UI_VT, UI_OBJ = 0x60bb6ad0, 0x61e44380      # the UI settings object: its write method (core's), the object

# name: (steps, [(mode, number, layout) at each `look`], requests to Play after the list, what CORE.LOG has, in this order)
LOOK = 'look'                               # S, the allocator's layout and a picture of the screen
CASES = {
    # Colour, Film, Mono by the dials (OM-Emu's rear -1 is a step on, as in Studio); the look's name in the heading (*.png); MENU: all back
    'dials': ([OK, LOOK, FRONT % 1, LOOK, REAR % -1, LOOK, REAR % -1, LOOK, FRONT % 1, LOOK, MENU, LOOK],
              [(2, 0, 2), (11, 1, 2), (11, 1, 2), (12, 1, 1), (12, 1, 1), (2, 0, 2)], [402, 403, 403, 403, 403, 403, 405],
              ['starts with no profile', 'colour tables on', r'colour tables on, film \w+', "the camera's own colour tables"]),
    # Yes: the save; Exit: all back
    'save': ([OK, FRONT % 1, LOOK, 'ok wait:3500', 'down wait:500', 'ok wait:3000', LOOK],
             [(11, 1, 2), (2, 0, 2)], [402, 403, 403, 404, 405],
             ['starts with no profile', 'colour tables on', "the camera's own colour tables"]),
    # a monochrome look saved, then Reset and a new edit: no look left in it
    'again': ([OK, REAR % 1, LOOK, 'ok wait:3500', 'ok wait:2500', OK, LOOK], [(12, 1, 1), (2, 0, 2)],
              [402, 403, 403, 404, 405, 402, 403], ['starts with no profile', r'made with the look \(look 1', 'starts with no profile']),
    # a Colour Profile in force: the edit starts with it, before the first recipe it comes back
    'in-use': (['profile:54', OK, LOOK, FRONT % 1, LOOK, FRONT % -1, LOOK, MENU, LOOK],
               [(11, 1, 2), (11, 1, 2), (11, 1, 2), (2, 0, 2)], [402, 403, 403, 403, 405], ['starts with the profile in force']),
    # recipes with an effect (an OM-3 look file made by look_file.cjs, Clarity +2): core's subject, the large layout
    'effects': ([OK, FRONT % 1, LOOK, FRONT % 1, LOOK, MENU], [(11, 1, 1), (11, 1, 1)], [402, 403, 403, 403, 405],
                ['starts with no profile', r'subject key 11: .* clarity 2', r'made with the look \(look 1', 'no subject']),
    # a saved photo in Studio (D118), left by a half-press, then the RAW edit: colour, and a monochrome one's memory
    'after-photo': ([OK, FRONT % 1, LOOK, REAR % 1, LOOK, MENU, LOOK], [(11, 1, 2), (12, 1, 1), (2, 0, 2)], [402, 403, 403, 403, 405],
                    [r'photo: 101OMSYS.PC260002\.JPG shown', 'starts with the profile in force', r'made with the look \(look 2', r'made with the look \(look 3',
                     r'colour tables on, film \w+']),
    'in-use-mono': (['profile:57', OK, LOOK, MENU, LOOK], [(12, 1, 1), (2, 0, 1)], [402, 403, 405],
                    ['starts with the profile in force', r'made with the look \(look 1']),
}


def session(a, out, steps, folder):
    """steps by OM-Emu's session.mjs in the new directory out, on the card folder: (its lines, CORE.LOG)"""
    out.mkdir(parents=True, exist_ok=True)
    card = out / 'card.omsd'
    log = out / 'CORE.LOG'
    subprocess.run(['node', 'emu/bin/card.mjs', 'new', card, '--model', 'E148'], cwd=a.emu, check=True, capture_output=True)
    (out / 'start.txt').write_text(START.replace(' ', '\n') + '\n')
    r = subprocess.run(
        ['node', 'emu/bin/session.mjs', '--model', 'E148', '--patch', a.build / 'OMKit/release/platforms/om5m2/fw1100/patch.json',
         '--card', card, '--card-dir', folder, '--nand', 'bin', '--mod-code', '0x6345a000-0x6375a000',
         '--out', out / 'session', '--card-get', f'OMKIT/LOG/CORE.LOG={log}', '--script', out / 'start.txt', *steps],
        cwd=a.emu, capture_output=True, text=True, timeout=600, env={**os.environ, 'OMEMU_RAW_PLAY': '1'})
    (out / 'session.log').write_text(r.stdout + r.stderr)
    if r.returncode:
        sys.exit(f'{out.name}: OM-Emu: {(r.stderr.strip() or r.stdout.strip())[-400:]}')
    return ([json.loads(line) for line in r.stdout.splitlines() if line.startswith('{')],
            [int(n) for n in re.findall(r'^PLAY (\d+)$', r.stderr, re.M)], log.read_text(errors='replace'))


def run(a, name, write_at):
    steps, want, requests, said = CASES[name]
    out = a.out / name
    fill = a.out / 'fill.json'
    tokens, n = ((PHOTO % (out / 'photo.png') + ' ' if name == 'after-photo' else '') + LIST).split(), 0
    for s in steps:
        if s == LOOK:
            n += 1
            tokens += [f'shot:{out / f"{n}.png"}', f'call:@{fill}', ALLOC]
        elif s.startswith('profile:'):      # the picture mode as the UI writes it, through core's profile service
            tokens += [f'call:{write_at[0]:#x}:d0=111,d1=0,a0={write_at[1]:#x},a1={s[8:]},space=runtime,frame=0/4,limit=6000000',
                       'wait:3000']
        else:
            tokens += s.split()
    folder = a.build / 'card-camera-debug'
    if name == 'effects':
        folder = Path(shutil.copytree(folder, out / 'card'))
        subprocess.run(['node', HERE / 'look_file.cjs', 'om3', folder / 'OMKIT/CADCOLOR'], check=True)
        ini = folder / 'OMKIT/OMKIT.INI'
        ini.write_text(ini.read_text().replace('effects = off', 'effects = on'))
    if name == 'after-photo':
        folder = Path(shutil.copytree(folder, out / 'card'))
        text = (HERE.parents[1] / 'omkit3/modules/cadcolor/tests/photo_fixture.h').read_text(encoding='utf-8')
        data = bytes(int(v) for v in re.findall(r'\d+', re.search(r'photo_file\[\d+\] = \{([\d,\s]+)\}', text).group(1)))
        for where in ('100OMSYS/PC260001.JPG', '101OMSYS/PC260002.JPG'):
            f = folder / 'DCIM' / where
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(data)
    lines, asked, log = session(a, out, tokens, folder)
    got, bad = [], []
    for d in lines:
        if d.get('reads'):
            s = bytes.fromhex(d['reads'][0]['hex'])
            got.append([s[0x3f], s[0x5d]])
        elif d.get('token') == ALLOC:
            got[-1].append(int.from_bytes(bytes.fromhex(d['hex'])[:2], 'little'))
    got = [tuple(g) for g in got]
    if got != want:
        bad.append(f'(mode, number, layout) {got}, not {want}')
    asked = [i for i in asked if 402 <= i <= 405]
    if asked != requests:
        bad.append(f'requests {asked}, not {requests}')
    at = 0
    for s in said:
        m = re.compile(s).search(log, at)
        if not m:
            bad.append(f'CORE.LOG has no "{s}"')
            break
        at = m.end()
    bad += [f'CORE.LOG: {line.strip()}' for line in log.splitlines() 
            if re.search(r' [EW] (CADDRV|CADCOLOR): (?!trace: )', line)]       # a trial card logs Studio's keys as warnings
    print(f'{name}: {"ok" if not bad else "FAILED: " + "; ".join(bad)}', flush=True)
    return not bad


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--emu', type=Path, required=True)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--case', action='append', choices=CASES)
    p.add_argument('--jobs', type=int, default=2)
    a = p.parse_args()
    a.emu, a.build, a.out = a.emu.resolve(), a.build.resolve(), a.out.resolve()
    if 'OMEMU_RAW_PLAY' not in (a.emu / 'emu/src/lab/camapp.mjs').read_text():
        sys.exit(f'{a.emu}: apply omkit/emu/om-emu-raw-play.patch first')
    a.out.mkdir(parents=True)
    (a.out / 'fill.json').write_text(json.dumps(FILL))
    names, write_at = a.case or list(CASES), None
    if any(s.startswith('profile:') for n in names for s in CASES[n][0]):
        lines, _, _ = session(a, a.out / 'places', [f'read:{UI_VT:#x}:4', f'read:{UI_OBJ:#x}:4'],
                              a.build / 'card-camera-debug')
        write_at = [int.from_bytes(bytes.fromhex(d['hex']), 'little') for d in lines if 'hex' in d][-2:]
    with ThreadPoolExecutor(a.jobs) as pool:
        ok = list(pool.map(lambda n: run(a, n, write_at), names))
    sys.exit(not all(ok))


if __name__ == '__main__':
    main()
