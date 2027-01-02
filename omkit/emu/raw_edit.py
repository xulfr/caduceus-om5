#!/usr/bin/env python3
"""OM-Emu runs of the recipes on a RAW in Play (omkit3/DECISIONS.md D120; omkit3/ext/caddrv/raw.c, cadcolor's rawedit.h),
and the note of the recipe in a photo (D130), with the whole card started by the camera's own FastEndCb on OM-Emu's main (session.mjs --card-dir), not by sess.mjs.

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
FRONT, REAR, OK, MENU = 'main_dial:%+d wait:600', 'sub_dial:%+d wait:600', 'ok wait:2500', 'menu wait:1500'
TAP = 'touch:%s:60 wait:800'
OPEN, RED = 'main_dial:+1 wait:1000', 'rec wait:2500'
S_AT, S_SIZE = 0x7000, 0x340
NOTE_AT, NOTE_SIZE = 0xf7c, 125             # the EXIF UserComment, D130
FILL = {'fn': '0x614ce7d9', 'space': 'runtime', 'scratch': 36864, 'regs': {'a0': 'scratch'},
        'mem': [['scratch+4', '=scratch+256'], ['scratch+16', '9200']],
        'read': [['scratch+%d' % (256 + S_AT), S_SIZE], ['scratch+%d' % (256 + NOTE_AT), NOTE_SIZE]], 'limit': 3000000}


def carried(text):
    """Our hook alone (0x614ce874), S with what the RAW's own UserComment left in it: the lab's edit has no RAW to read"""
    note = (b'ASCII\0\0\0' + text.encode().ljust(NOTE_SIZE - 8)).hex()
    return {**FILL, 'entry': '0x614ce874', 'stops': ['0x614ce879'], 'regs': {'a2': 'scratch+256', 'a3': 'scratch'},
            'mem': [['scratch+%d' % (256 + NOTE_AT), note]]}


# an older recipe's note, and somebody else's text
OLD, OTHER = 'Caduceus Old: 12345', 'Holiday 2026'
FILLS = {'fill': FILL, 'old': carried(OLD), 'other': carried(OTHER)}
ALLOC = 'read:0xa263fbd4:2'
# Studio from the control panel (run_strip.py's OPEN): the Colour list, a recipe, the front dial to its action Photo (D337), OK, a half-press
PHOTO = ('wait:1500 write:0x608442e6=dff01c s1 ok ok wait:1500 sub_dial:+2 wait:1000 sub_dial:+1 wait:1000 right wait:1000 '
         'main_dial:+1 wait:300 main_dial:+4 wait:300 ok wait:8000 shot:%s ok wait:500 s1 wait:1500')
SHOOT = 'write:0x608442e6=dff01c ok ok wait:1500 sub_dial:+1 wait:600 sub_dial:+1 wait:600 sub_dial:+1 wait:1500'
UI_VT, UI_OBJ = 0x60bb6ad0, 0x61e44380      # the UI settings object: its write method (core's), the object

# name: (steps, [(mode, number, layout) at each `look`], requests to Play after the list, what CORE.LOG has, in this order)
LOOK = 'look'                               # S, the allocator's layout and a picture of the screen
CASES = {
    # Studio over the Yes / No (D390), up by itself once the preview is made (D395), on the first recipe: its dials go through the recipes, Colour and Mono, the red
    # button has the preview made (the strip then in one line; the dials go on); MENU opens the strip, goes back to the Yes / No,
    # then to the list: all back
    'dials': ([OK, LOOK, RED, LOOK, FRONT % 1, RED, LOOK, REAR % -1, RED, LOOK, REAR % 1, RED, LOOK, FRONT % 1, RED, LOOK, MENU, MENU, MENU, LOOK],
              [(2, 0, 2), (11, 1, 2), (11, 1, 2), (12, 1, 1), (11, 1, 2), (11, 1, 2), (2, 0, 2)], [402, 403, 403, 403, 403, 403, 403, 405],
              ['starts with no profile', 'kind 7', 'colour tables on', "the camera's own colour tables", 'kind tables back']),
    # nothing is developed while the lists are gone through; OK takes the recipe: its preview, and the Yes / No. Yes: the save; Exit: all back
    'save': ([OK, FRONT % 1, FRONT % 1, OK, LOOK, 'ok wait:3500', 'down wait:500', 'ok wait:3000', LOOK],
             [(11, 1, 2), (2, 0, 2)], [402, 403, 403, 404, 405],
             ['starts with no profile', 'kind tables back', "the camera's own colour tables"]),
    # its tools: Down, a value changed, seen (red), changed again and taken with OK, then into the tools again, out by MENU; saved. No recipe changes
    'tools': ([OK, 'down wait:600', FRONT % 3, RED, LOOK, FRONT % 1, OK, LOOK, OPEN, MENU, MENU, MENU, MENU, 'ok wait:3500', 'ok wait:2500', OK, LOOK],
              [(11, 1, 2), (11, 1, 2), (2, 0, 2)], [402, 403, 403, 403, 404, 405, 402, 403],
              [r'made with the look \(look 1', r'made with the look \(look 2', 'starts with no profile']),
    # a finger: a recipe, Update preview, the strip whole again, a tool, a slider, Update preview, out to the lists, Use this look, a finger that stirs on the photo: Studio again (D396)
    'touch': ([OK, TAP % '560,320', TAP % '580,24', 'wait:2000', LOOK, TAP % '300,150', TAP % '360,455', 'touch:385,334-520,334 wait:900',
               TAP % '580,24', 'wait:2000', LOOK, MENU, MENU, MENU, TAP % '630,240', 'wait:2000', 'touch:200,200-206,203:700 wait:800', MENU, MENU, LOOK],
              [(11, 1, 2), (11, 1, 2), (2, 0, 2)], [402, 403, 403, 403, 403, 405], ['kind 7', r'made with the look \(look 1', r'made with the look \(look 2', 'kind tables back']),
    # the Play button (D460): a press hides Studio and the next brings it back, held the same until let go, and Play is not left; the first key
    # after it only brings Studio back. Then over the camera's own Yes / No it leaves for shooting, as ever
    'play-key': ([OK, 'play wait:800', LOOK, 'play wait:800', LOOK, 'play:down wait:1500', LOOK, 'play:up wait:800', LOOK, 'play wait:800', RED, FRONT % 1, RED, LOOK,
                  'play:down wait:600', MENU, MENU, MENU, 'play:up wait:1500', LOOK, 'play wait:2500', LOOK],
                 [(2, 0, 2)] * 4 + [(11, 1, 2), (11, 1, 2), (2, 0, 2)], [402, 403, 403, 405], ['starts with no profile', r'made with the look \(look 1']),
    # left by a half-press with Studio up; Studio again from the control panel, in shooting
    'half-press': ([OK, 'down wait:600', FRONT % 1, 's1 wait:3000', LOOK, SHOOT, 's1 wait:2000'],
                   [(2, 0, 2)], [402, 403, 405], ['kind 7', 'kind tables back', 'control panel entry: colour library', 'kind 7', 'kind tables back']),
    # a monochrome look saved, then Reset and a new edit: no look left in it
    'again': ([OK, REAR % -1, OK, LOOK, 'ok wait:3500', 'ok wait:2500', OK, LOOK], [(12, 1, 1), (2, 0, 2)],
              [402, 403, 403, 404, 405, 402, 403], ['starts with no profile', r'made with the look \(look 1', 'starts with no profile']),
    # a Colour Profile in force: the edit starts with it
    'in-use': (['profile:54', OK, LOOK, OK, LOOK, MENU, LOOK],
               [(11, 1, 2), (11, 1, 2), (2, 0, 2)], [402, 403, 403, 405], ['starts with the profile in force']),
    # recipes with an effect (made by look_file.cjs, Clarity +2): core's subject, the large layout
    'effects': ([OK, RED, LOOK, FRONT % 1, RED, LOOK, MENU, MENU, MENU], [(11, 1, 1), (11, 1, 1)], [402, 403, 403, 403, 405],
                ['starts with no profile', r'subject key 11: .* clarity 2', r'made with the look \(look 1', 'no subject']),
    # a saved photo in Studio (D118), left by a half-press, then the RAW edit: colour, and a monochrome one's memory
    'after-photo': ([OK, RED, LOOK, REAR % -1, RED, LOOK, MENU, MENU, MENU, LOOK], [(11, 1, 2), (12, 1, 1), (2, 0, 2)], [402, 403, 403, 403, 405],
                    [r'photo: 101OMSYS.PC260002\.JPG shown', 'starts with the profile in force', r'made with the look \(look 2', r'made with the look \(look 3']),
    'in-use-mono': (['profile:57', OK, LOOK, MENU, MENU, LOOK], [(12, 1, 1), (2, 0, 1)], [402, 403, 405],
                    ['starts with the profile in force', r'made with the look \(look 1']),
}


# the looks (from 0) whose recipe the new JPEG notes (D130): colour ones given by the dials. Not `effects`: those curves
# wait for the camera's gamma, which OM-Emu's edit never tells
NOTED = {'dials': {1, 2, 4, 5}, 'save': {0}, 'tools': {0, 1}, 'touch': {0, 1}, 'play-key': {4, 5}, 'in-use': {1}, 'after-photo': {0}}


# D130, a photo's own way: a recipe put on a Colour Profile in Studio, then the camera's reader of the shooting parameters
# (0x602c8139, past its look-up of the shot's block, with core's hook in it) on an empty block, and the camera's EXIF
# builder (0x6033085c) on what it gave. OM-Emu's own `s2` photo runs neither
APPLY = ('wait:1500 write:0x608442e6=dff01c s1 ok ok wait:1500 sub_dial:+2 wait:1000 sub_dial:+1 wait:1000 right wait:1000 ok wait:3000')
BLOCK, HEAD = 36864, 24576
READER = {'fn': '0x602c8139', 'entry': '0x602c8149', 'space': 'runtime', 'scratch': BLOCK, 'frame': [0xf0, 20],
          'regs': {'d3': 'scratch'}, 'read': [['scratch', BLOCK]], 'limit': 6000000}
BUILDER = {'fn': '0x6033085c', 'entry': '0x6033085c', 'space': 'runtime', 'scratch': BLOCK + 2 * HEAD, 'frame': [0xf0, 48],
           'regs': {'a0': 'scratch', 'a1': 'scratch+%d' % BLOCK}, 'read': [['scratch+%d' % BLOCK, HEAD]], 'limit': 9000000}
# what `shot` gives (its recipe is `noted`'s photo's: a change of the note's format has to change this line too: LookLab's code of it)
NOTE = 'Caduceus Soft Natural: XgCaBCx!)!J5iSe!h]R%Qm@LQQag$[Spf='
OLD = 'Caduceus Fuji C200: }>*1&*eJHg'      # as cards before D240 wrote it: Studio reads both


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
            [int(n) * (-1 if w == 'BUSY' else 1) for w, n in re.findall(r'^(PLAY|BUSY) (\d+)$', r.stderr, re.M)], log.read_text(errors='replace'))


def run(a, name, write_at):
    steps, want, requests, said = CASES[name]
    out = a.out / name
    tokens, n = ((PHOTO % (out / 'photo.png') + ' ' if name == 'after-photo' else '') + LIST).split(), 0
    for s in steps:
        if s == LOOK:
            n += 1
            tokens += [f'shot:{out / f"{n}.png"}', *(f'call:@{a.out / k}.json' for k in FILLS), ALLOC]
        elif s.startswith('profile:'):      # the picture mode as the UI writes it, through core's profile service
            tokens += [f'call:{write_at[0]:#x}:d0=111,d1=0,a0={write_at[1]:#x},a1={s[8:]},space=runtime,frame=0/4,limit=6000000',
                       'wait:3000']
        else:
            tokens += s.split()
    folder = a.build / 'card-camera-debug'
    if name == 'effects':
        folder = Path(shutil.copytree(folder, out / 'card'))
        (folder / 'OMKIT/RECIPES').mkdir(exist_ok=True)
        (folder / 'OMKIT/RECIPES/IMPORT.TXT').unlink(missing_ok=True)      # its recipes would come first
        subprocess.run(['node', HERE / 'look_file.cjs', 'effects', folder / 'OMKIT'], check=True)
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
    got, notes, bad = [], [], []
    for d in lines:
        if d.get('reads'):
            s, c = (bytes.fromhex(r['hex']) for r in d['reads'])
            if len(notes) % len(FILLS) == 0:
                got.append([s[0x3f], s[0x5d]])
            notes.append(c[8:].rstrip(b' \0').decode('ascii', 'replace') if c[:8] in (b'ASCII\0\0\0', bytes(8)) else repr(c))
        elif d.get('token') == ALLOC:
            got[-1].append(int.from_bytes(bytes.fromhex(d['hex'])[:2], 'little'))
    got = [tuple(g) for g in got]
    if got != want:
        bad.append(f'(mode, number, layout) {got}, not {want}')
    for n in range(len(got)):               # a recipe's note takes the place of any other; without one ours goes, others' stay
        none, old, other = notes[n * len(FILLS):][:len(FILLS)]
        ours = none.startswith('Caduceus ')
        if (none, old, other) != ((none,) * 3 if ours else ('', '', OTHER)) or ours != (n in NOTED.get(name, ())):
            bad.append(f'look {n + 1}: comments {none!r}, {old!r}, {other!r}')
    (out / 'notes.txt').write_text('\n'.join(notes) + '\n')
    bad += [f'the camera stays on Busy after request {-i}' for i in asked if i < 0]     # the owner's freeze, 2 January (D397)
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


def shot(a, _):
    """The note in the EXIF of the next photo, by the camera's own code"""
    def call(name, request, steps):
        out = a.out / 'shot' / name
        out.mkdir(parents=True)
        (out / 'call.json').write_text(json.dumps(request))
        lines, _, _ = session(a, out, [*steps.split(), f'call:@{out / "call.json"}'], a.build / 'card-camera-debug')
        return bytes.fromhex(next(d for d in lines if d.get('reads'))['reads'][0]['hex'])

    def entries(at):
        n = int.from_bytes(tiff[at:at + 2], 'little')
        return {int.from_bytes(tiff[i:i + 2], 'little'): (int.from_bytes(tiff[i + 4:i + 8], 'little'), int.from_bytes(tiff[i + 8:i + 12], 'little'))
                for i in range(at + 2, at + 2 + 12 * n, 12)}

    block = call('reader', READER, APPLY)
    tiff = call('builder', {**BUILDER, 'mem': [['scratch', block.hex()]]}, 'wait:100')
    n, at = entries(entries(8)[0x8769][1]).get(0x9286, (0, 0))
    text = tiff[at:at + n]
    ok = n == NOTE_SIZE and text == b'ASCII\0\0\0' + NOTE.encode().ljust(NOTE_SIZE - 8)
    print(f'shot: {"ok" if ok else f"FAILED: UserComment {text!r}"}', flush=True)
    return ok


def noted(a, name):
    """A photo with that note (noted-old: as it was before D240) in Studio: read, its recipe taken off, both said in CORE.LOG and on the screen (photo.png)"""
    out = a.out / name
    folder = Path(shutil.copytree(a.build / 'card-camera-debug', out / 'card'))
    tests = HERE.parents[1] / 'omkit3/modules/cadcolor/tests'
    f = folder / 'DCIM/101OMSYS/PC260002.JPG'
    f.parent.mkdir(parents=True)
    (out / 'make.c').write_text(f'''#include <stdio.h>
#include <string.h>
#include "omk_api.h"
#include "photo_fixture.h"
#include "photo_noted.h"
int main(void) {{ static u8 b[NOTED_MAX]; return !fwrite(b, photo_noted(b, "{OLD if name == 'noted-old' else NOTE}", 9), 1, stdout); }}
''')
    subprocess.run(['gcc', '-I', a.build / 'OMKit/src/sdk/include', '-I', tests, out / 'make.c', '-o', out / 'make'], check=True)
    f.write_bytes(subprocess.run([out / 'make'], check=True, capture_output=True).stdout)
    _, _, log = session(a, out, (PHOTO % (out / 'photo.png')).split(), folder)
    said = re.search(r'photo: 101OMSYS.PC260002.JPG shown.*its recipe taken off', log)
    print(f'{name}: {"ok" if said else "FAILED: " + str(re.findall(r"photo: .*", log))}', flush=True)
    return bool(said)


OWN = {'shot': shot, 'noted': noted, 'noted-old': noted}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--emu', type=Path, required=True)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--case', action='append', choices=[*CASES, *OWN])
    p.add_argument('--jobs', type=int, default=2)
    a = p.parse_args()
    a.emu, a.build, a.out = a.emu.resolve(), a.build.resolve(), a.out.resolve()
    if 'OMEMU_RAW_PLAY' not in (a.emu / 'emu/src/lab/camapp.mjs').read_text():
        sys.exit(f'{a.emu}: apply omkit/emu/om-emu-raw-play.patch first')
    a.out.mkdir(parents=True)
    for k, f in FILLS.items():
        (a.out / f'{k}.json').write_text(json.dumps(f))
    names, write_at = a.case or [*CASES, *OWN], None
    if any(s.startswith('profile:') for n in names if n in CASES for s in CASES[n][0]):
        lines, _, _ = session(a, a.out / 'places', [f'read:{UI_VT:#x}:4', f'read:{UI_OBJ:#x}:4'],
                              a.build / 'card-camera-debug')
        write_at = [int.from_bytes(bytes.fromhex(d['hex']), 'little') for d in lines if 'hex' in d][-2:]
    with ThreadPoolExecutor(a.jobs) as pool:
        ok = list(pool.map(lambda n: OWN[n](a, n) if n in OWN else run(a, n, write_at), names))
    sys.exit(not all(ok))


if __name__ == '__main__':
    main()
