#!/usr/bin/env python3
"""The Studio strip in OM-Emu, key by key (omkit3/STRIP-TEST-PLAN.md): each step is a token of tools/dev/sess.mjs and what
the module's own record of the strip (stripkeys.h, sk_probe) must hold after it. Cases are JSON files in omkit/emu/strip/:

  {"name": "looks-tabs", "steps": [["info", {"kind": 0}], ["down", {"rail": 1}]]}

A value is a number, a text, or: "$name" / "^name" as / not as at the step that said {"keep": "name"}; "!3" not 3; ">0", "<5"; "=" as after the step before; "+2" / "-1" changed by that;
"~text" a text that contains it. `state` is the camera's state (0x418 the picture mode screen, 0x108 shooting, 0xb02 the
menu). Every case starts with Studio open from the control panel in Natural: Stock, visit 1 (steps from the opening on).
A case may give "card" (default card-studio), "cadcolor" (settings added to the card's [CADCOLOR]) and "open": false to
write its own way in. `set:ID=VALUE` stores a camera setting (no record, like `poke:`). "films": true adds OM Kit's film presets to the card (OMKIT/FILMLOOK, from the build's card-camera, those with an 8.3 name).
Every card has a CAMERA.TXT of look_file.cjs `card`: four colour recipes and six in black and white; "recipes": false leaves it out, and the
release's IMPORT.TXT is there; "loaded": true both (D463). "carried": true a fifth colour recipe on a film that is in the file (D410), "damaged": true a
CAMERA.BAK like it and spoils a line of the CAMERA.TXT (D333), "old": true the file is the RECIPES.TXT of a card from before D463.
"looks": "om3" or "ep7" adds LookLab's library as that camera's file in its own folder, OM3MOD or EP7MOD (D140); its looks are under Add.
`item` is told by list: a recipe's place in Colour or Mono (0..), 1000 and up in Add, 1100 and up its black and white ones, below 0 as in liblist.h. `copies`: how many
recipes there are more than at the opening.
"photos": true puts two photos in the card's DCIM (made up: cadcolor/tests/photo_fixture.h).

  run_strip.py --emu OM-EMU --img IMAGES --build BUILD --out OUT (--case NAME ... | --all) [--jobs 3] [--frames]

pick.py says which cases a change needs. --all is all of them, most of an hour: when most screens are rebuilt, or the owner asks.

--frames keeps the frame drawn after each step as NN-token.bin; tools/dev/strip-frames.cjs makes pictures of them.
No firmware bytes are read into the results. The emulator is not the camera."""
import argparse
import json
import os
import re
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OMK_HOOK = '0x605af510'
MONO_PRESETS = 6
OPEN = 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:900'


def match(want, got, before, kept=None):
    if isinstance(want, str) and want[:1] in ('$', '^'):     # $name: as kept at an earlier step; ^name: not that
        return kept is not None and (got == kept) == (want[0] == '$')
    if isinstance(want, str) and want and want != '=':
        if want[0] == '!':
            return str(got) != want[1:]
        if want[0] == '~':
            return want[1:] in str(got)
        if isinstance(got, int):
            if want[0] in '<>':
                return got < int(want[1:]) if want[0] == '<' else got > int(want[1:])
            if want[0] in '+-':
                return before is not None and got == before + int(want)
            if want.startswith('0x'):
                return got == int(want, 16)
    if want == '=':
        return got == before
    return got == want


def read(log):
    """One dict a step: the record, and the camera's state"""
    out, state, tok = [], None, None
    for line in log.splitlines():
        m = re.match(r'(\S+): (0x[0-9a-f]+) ', line)
        if m:
            tok, state = m.group(1), int(m.group(2), 16)
        elif line.startswith('STRIP ') and tok:
            r = json.loads(line[6:]) or {}
            out.append(dict(r, state=state, token=tok))
            tok = None
    for r in out:
        n = [r.get('copies', 0) & 0xffff, r.get('copies', 0) >> 16]
        colours = r.get('adds', 0) + n[0]
        i = r.get('item', 0)
        if i >= 0:
            r['item'] = 1000 + i if i < r.get('adds', 0) else i - r['adds'] if i < colours else 1100 + i - colours if i < colours + MONO_PRESETS else i - colours - MONO_PRESETS
        r['copies'] = sum(n)
    return out


def one(a, case):
    name, steps = case['name'], case['steps']
    out = a.out / name
    first = OPEN.split() if case.get('open', True) else []
    keys = first + [s[0] for s in steps]
    card = (a.build / case.get('card', 'card-studio')).resolve()
    shutil.copytree(card, a.out / 'cards' / name)
    card = (a.out / 'cards' / name).resolve()
    shutil.rmtree(card / 'OMKIT/RECIPES', ignore_errors=True)
    (card / 'OMKIT/RECIPES').mkdir(parents=True)
    (card / 'OMKIT/CADCOLOR').mkdir(parents=True, exist_ok=True)
    if case.get('loaded', not case.get('recipes', True)):
        shutil.copy(ROOT / 'omkit3/modules/cadcolor/IMPORT.TXT', card / 'OMKIT/RECIPES')
    for what in ['card'] * case.get('recipes', True) + [w for w in ('carried', 'old', 'damaged') if case.get(w)]:
        subprocess.run(['node', str(HERE / 'look_file.cjs'), what, str(card / 'OMKIT')], check=True)
    if case.get('films'):
        shutil.copytree(a.build / 'card-camera/OMKIT/FILMLOOK', card / 'OMKIT/FILMLOOK')  # sess.mjs leaves the long names out
    if case.get('cadcolor'):
        with (card / 'OMKIT' / 'OMKIT.INI').open('a') as ini:
            ini.write('\n[CADCOLOR]\n' + ''.join(f'{k} = {v}\n' for k, v in case['cadcolor'].items()))
    if case.get('looks'):
        folder = card / {'om3': 'OM3MOD', 'ep7': 'EP7MOD'}[case['looks']]
        folder.mkdir(parents=True, exist_ok=True)
        subprocess.run(['node', str(HERE / 'look_file.cjs'), case['looks'], str(folder)], check=True)
    if case.get('photos'):
        text = (ROOT / 'omkit3/modules/cadcolor/tests/photo_fixture.h').read_text(encoding='utf-8')
        data = bytes(int(v) for v in re.search(r'photo_file\[\d+\] = \{([\d,\s]+)\}', text).group(1).replace(',', ' ').split())
        for where in ('100OMSYS/PC260001.JPG', '101OMSYS/PC260002.JPG'):
            f = card / 'DCIM' / where
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(data)
    cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str((a.img / 'omkit_0100.bin').resolve()),
           str((a.img / 'stock_0101.bin').resolve()), str(out), ' '.join(keys), '--ready', '--strip',
           '--card=' + str(card), f'--loader={OMK_HOOK},0,0']
    env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(HERE / 'pm_timer.mjs'), POST=str(HERE / 'pm_timer.mjs'), OMK_START='1')
    run = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=3600)
    log = run.stdout.decode('utf-8', errors='replace')
    out.mkdir(parents=True, exist_ok=True)
    (out / 'session.log').write_text(log, encoding='utf-8')
    bad = [] if run.returncode == 0 and 'ASSERTIONS passed' in log else ['the run stopped: ' + next(
        (l for l in log.splitlines() if l.startswith('STOP')), 'exit %d' % run.returncode)]
    got = read(log)                                          # the start itself has no record
    got = got[len([t for t in first if not t.startswith(('poke:', 'set:'))]) - 1:]    # from the opening
    before = got[0] if got else {}
    for r in got[1:] + got[:1]:
        r['copies'] = r.get('copies', 0) - before.get('copies', 0)
    marks = {}
    asked = [s for s in steps if not s[0].startswith(('poke:', 'set:'))]
    for i, ((tok, *want), r) in enumerate(zip(asked, got[1:])):
        want = dict(want[0]) if want else {}
        keep = want.pop('keep', None)
        for k, w in want.items():
            mark = marks.get(w[1:], {}) if isinstance(w, str) and w[:1] in ('$', '^') else {}
            if not match(w, r.get(k), before.get(k), mark.get(k)):
                was = f' ({mark.get(k)!r})' if mark else ''
                bad.append(f'step {i + 1} {tok}: {k} is {r.get(k)!r}, not {w!r}{was}')
        if keep:
            marks[keep] = r
        if r.get('bytes', 0) >= 65536 + 64:
            bad.append(f'step {i + 1} {tok}: the frame is over its buffer')
        before = r
    if len(got) - 1 < len(asked):
        bad.append(f'{len(got) - 1} of {len(asked)} steps ran')
    if not a.frames:
        for p in out.glob('*.bin'):
            p.unlink()
    return name, bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for k in ('emu', 'img', 'build', 'out'):
        ap.add_argument('--' + k, type=Path, required=True)
    ap.add_argument('--case', action='append')
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--jobs', type=int, default=3)
    ap.add_argument('--frames', action='store_true')
    a = ap.parse_args()
    if bool(a.case) == a.all:
        ap.error('name the cases your change needs (omkit/emu/pick.py prints them), or --all for every one')
    cases = [json.loads(p.read_text()) for p in sorted((HERE / 'strip').glob('*.json'))]
    unknown = set(a.case or []) - {c['name'] for c in cases}
    if unknown:
        raise SystemExit('no such case: ' + ' '.join(sorted(unknown)))
    cases = [c for c in cases if a.all or c['name'] in a.case]
    a.out.mkdir(parents=True, exist_ok=False)
    failed = 0
    with ThreadPoolExecutor(a.jobs) as pool:
        for name, bad in pool.map(lambda c: one(a, c), cases):
            failed += bool(bad)
            print(f'{name}: {"FAILED" if bad else "ok"}', flush=True)
            for b in bad:
                print('    ' + b, flush=True)
    raise SystemExit(1 if failed else 0)


if __name__ == '__main__':
    main()
