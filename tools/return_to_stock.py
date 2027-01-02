#!/usr/bin/env python3
"""What removing Caduceus leaves: a host-side check of a card folder or a card ZIP (docs/RETURN-TO-STOCK.md).

    python3 tools/return_to_stock.py CARD [--package] [--json]

CARD: the root of an SD card (or a copy of it), or a ZIP of card files such as a trial card. With --package (implied
for a ZIP) the files are meant for distribution, so any firmware image fails the check.

It reports:
1. The files to delete for the camera's stock behaviour, and what in them is the owner's own data (recipes, stores,
   logs) to copy to a computer first.
2. Firmware on the card: OM's own update file (by SHA-256) or any other update container. In a package that fails;
   on a card it is a warning (delete it after the update, keep the restore copy on the computer).
3. That the values Caduceus keeps on the card and writes into the camera's own settings are stock values: the looks
   (LOOKS.BIN, STUDIO.BIN) and the recipe archives (Saturation, Contrast, Sharpness, tone, WB shift), CADWB's white
   balance records and its OMKIT.INI defaults, CREATPRF's active profile. OMKit keeps the stored picture mode a stock
   mode (Natural while a Colour Profile is active; OMKit pictprof.c), so a profile is never stored in the camera.
4. What cannot be checked from the card (camera-side), printed as a checklist.
Exit status: 0 no failure, 1 a failure, 2 usage."""
import argparse
import configparser
import json
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import omcard  # noqa: E402

CAMERA_SIDE = [
    'OMKit line: the loader patch stays in the camera\'s firmware until OM\'s own firmware 1.1 is flashed again; '
    'without OMKIT/CORE.BIN on the card (or with OK held at power-on) it does nothing and the camera is stock.',
    'OMKit line: the last values written into the camera\'s own settings stay (Colour Profile saturations, contrast, '
    'sharpness, tone; the WB mode, Kelvin and shifts in use). They are stock settings with stock values; the stored '
    'picture mode is Natural while a Colour Profile is active, so the camera starts in Natural.',
    'Legacy builds (v0.1, v0.2, v0.3.0-devN, v0.4.0-devN) are flashed: deleting card files does not remove them. Flash '
    'OM\'s own firmware 1.1 (docs/SAFETY.md, "Going back"). Before that, set Natural in the current mode and in C1-C4, '
    'so no saved mode points at a Colour Profile that OM\'s firmware hides.',
    'Legacy builds wrote their own data into part 1 of settings 904-927 and 972-975 and into the saturation cells '
    '(docs/WHITE_BALANCE.md, docs/FORMATS.md). Whether OM\'s firmware clears or ignores it after the return has not '
    'been checked on a camera.',
]


def _signed(rec, at, n):
    return list(struct.unpack_from(f'{n}b', rec, at))


def check(card, package=False):
    r = {'delete': [], 'back_up': [], 'firmware': [], 'fail': [], 'warn': [], 'ok': []}

    # 1. files to delete
    groups = (('OMKIT/', 'Caduceus on OMKit (core, modules, settings, data, stores, logs)'),
              ('OM5MOD/', 'legacy Caduceus card files'),
              ('RESTORE/', 'the installer\'s restore copy (keep it on the computer)'))
    for prefix, what in groups:
        names = card.under(prefix.rstrip('/'))
        if names:
            r['delete'].append({'path': names[0].split('/')[0] + '/', 'what': what, 'files': len(names)})
    for extra in ('CAMERA-TRIAL.md', 'SHA256SUMS.txt'):
        if card.name(extra):
            r['delete'].append({'path': card.name(extra), 'what': 'trial card note', 'files': 1})
    for name in card.files:
        upper = name.upper()
        if upper.startswith('OMKIT/') and (upper.endswith(('.DAT', '/RECIPES.TXT', '/RECIPES.BAK')) or upper.startswith(('OMKIT/STORE/', 'OMKIT/RECIPES/'))
                                           or upper.startswith('OMKIT/LOG/') or upper == 'OMKIT/OMKIT.INI'):
            r['back_up'].append(name)
        elif upper == 'OM5MOD/LOOKS.BIN' or (upper.startswith('OMKIT/') and upper.endswith('LOOKS.BIN')):
            r['back_up'].append(name)
    r['back_up'].sort()

    # 2. firmware
    for name, data in sorted(card.files.items()):
        kind = omcard.firmware_kind(name, data)
        if not kind:
            continue
        r['firmware'].append({'path': name, 'kind': kind, 'sha256': omcard.sha256(data)})
        r['delete'].append({'path': name, 'what': 'firmware update file', 'files': 1})
        msg = f'{name}: {kind} firmware image'
        if package:
            r['fail'].append(msg + ': never distribute firmware in a card package')
        else:
            r['warn'].append(msg + ': delete it from the card once the camera is updated, so it cannot be flashed '
                             'again by accident (keep the restore copy on the computer)')
    if not r['firmware']:
        r['ok'].append('no firmware image on the card')

    # 3. values that reach the camera's settings
    for name in ('OMKIT/CADCOLOR/LOOKS.BIN', 'OMKIT/CADCOLOR/STUDIO.BIN', 'OM5MOD/LOOKS.BIN'):
        data = card.get(name)
        if data is None:
            continue
        try:
            looks = omcard.parse_om5f(data)
            r['ok'].append(f'{name}: {len(looks)} looks, every value in the stock range')
        except ValueError as e:
            r['warn'].append(f'{name}: {e}; the camera ignores the whole file, so nothing from it is written')
    for which in ('colour', 'mono'):
        archive, problems = omcard.read_archives(card, 'OMKIT/CADCOLOR', which)
        for f, p in problems.items():
            (r['warn'] if archive else r['fail']).append(
                f'OMKIT/CADCOLOR/{f}: {p}' + ('' if archive else '; CADCOLOR keeps the pair read only'))
        if archive:
            r['ok'].append(f'{which} recipe archive: generation {archive.generation}, {len(archive.records)} '
                           'recipes, every value in range')
    wb, problems = omcard.read_store(card, 'CADWB')
    for f, p in problems.items():
        r['warn'].append(f'{f}: {p}; core ignores this copy')
    for key, value in sorted((wb or {}).items()):
        if not 1 <= key <= len(omcard.WB_SLOTS) or len(value) != 8:
            r['warn'].append(f'CADWB store: unknown key {key}')
            continue
        valid, mode, kelvin, ab, gm = struct.unpack_from('<BBHbb', value)
        if not valid:
            continue
        problem = omcard.wb_problem(mode, kelvin, ab, gm)
        slot = omcard.WB_SLOTS[key - 1]
        if problem:
            r['fail'].append(f'CADWB store {slot}: {problem}')
        else:
            r['ok'].append(f'CADWB store {slot}: mode {mode}, {kelvin} K, shift {ab},{gm}: stock values')
    colour, problems = omcard.read_store(card, 'CADCOLOR')
    for f, p in problems.items():
        r['warn'].append(f'{f}: {p}; core ignores this copy')
    for key, value in sorted((colour or {}).items()):
        if 4 <= key <= 6 and len(value) == 41 and value[0] and not omcard.editor_ok(_signed(value, 1, 40)):
            r['warn'].append(f'CADCOLOR store: Colour Profile {key - 3}\'s settings out of range (CADCOLOR does '
                             'not use them)')
    prof, problems = omcard.read_store(card, 'CREATPRF')
    for f, p in problems.items():
        r['warn'].append(f'{f}: {p}; core ignores this copy')
    if prof and 1 in prof and len(prof[1]) >= 1:
        active = int.from_bytes(prof[1], 'little')
        what = ('a stock mode' if active == 0 else
                f'Monochrome Profile {active & 15}' if active & 0x10 else f'Colour Profile {active & 15}')
        r['ok'].append(f'CREATPRF: last active profile {what}, kept on the card only; the camera stores Natural')
    ini = card.get('OMKIT/OMKIT.INI')
    if ini is not None:
        cp = configparser.ConfigParser(inline_comment_prefixes=(';',), strict=False, interpolation=None)
        try:
            cp.read_string(ini.decode('latin-1'))
        except configparser.Error as e:
            r['warn'].append(f'OMKIT/OMKIT.INI: not readable here ({e})')
            cp = None
        if cp is not None and cp.has_section('CADWB'):
            for slot in omcard.WB_SLOTS:
                text = cp.get('CADWB', slot, fallback='').strip()
                if not text:
                    continue
                try:
                    mode, kelvin, ab, gm = (int(x) for x in text.split(','))
                    problem = omcard.wb_problem(mode, kelvin, ab, gm, stepped=False)
                except ValueError:
                    problem = 'not mode,kelvin,ab,gm'
                if problem:
                    r['warn'].append(f'OMKIT.INI [CADWB] {slot} = {text}: {problem}; CADWB ignores it')
                else:
                    r['ok'].append(f'OMKIT.INI [CADWB] {slot}: stock values')
    if not card.under('OMKIT') and not card.under('OM5MOD') and not r['firmware']:
        r['ok'].append('no Caduceus files on the card')
    return r


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('card', type=Path, help='a card folder or ZIP')
    ap.add_argument('--package', action='store_true', help='files meant for distribution (implied for a ZIP)')
    ap.add_argument('--json', action='store_true')
    a = ap.parse_args(argv)
    try:
        card = omcard.Card.load(a.card)
    except ValueError as e:
        ap.error(str(e))
    package = a.package or a.card.is_file()
    r = check(card, package)
    r['camera_side'] = CAMERA_SIDE
    if a.json:
        print(json.dumps(r, indent=2))
    else:
        print(f'{card.source} ({"package" if package else "card"}, {len(card.files)} files)')
        print('To return to stock behaviour, delete:' if r['delete'] else 'Nothing of Caduceus to delete.')
        for d in r['delete']:
            print(f'  {d["path"]}  ({d["what"]}, {d["files"]} file{"s" if d["files"] != 1 else ""})')
        if r['back_up']:
            print('Copy to a computer first (your own data):')
            for b in r['back_up']:
                print('  ' + b)
        for tag in ('fail', 'warn', 'ok'):
            for m in r[tag]:
                print(f'{tag.upper()}: {m}')
        print('Not visible on the card (camera side):')
        for m in CAMERA_SIDE:
            print('  - ' + m)
    return 1 if r['fail'] else 0


if __name__ == '__main__':
    sys.exit(main())
