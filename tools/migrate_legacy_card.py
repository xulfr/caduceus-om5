#!/usr/bin/env python3
"""Carry what a legacy Caduceus card holds over to a Caduceus-on-OMKit card, and report what cannot be carried.

    python3 tools/migrate_legacy_card.py LEGACY_CARD OMKIT_CARD [--dry-run] [--replace-looks] [--json]

LEGACY_CARD: the root of an SD card (or a copy, or a ZIP of it) used with a legacy build (v0.1 / v0.2 alphas, v0.3.0-devN,
v0.4.0-devN; "card format 2"). OMKIT_CARD: the folder that holds (or will hold) the card's OMKIT folder, for example a
trial card unpacked on the computer. Only OMKIT_CARD is written, and only with --dry-run left out.

What a legacy card holds (docs/RETURN-TO-STOCK.md, "Moving from a legacy build"):
- OM5MOD/LOOKS.BIN, the looks (OM5F version 1). The only user data on a legacy card. It is copied unchanged to
  OMKIT/CADCOLOR/LOOKS.BIN (the same format and checks, docs/FORMATS.md). With Studio on the target card
  (OMKIT/CADCOLOR/STUDIO.BIN), CADCOLOR does not read LOOKS.BIN, so each look that is not already one of STUDIO.BIN's is
  also added to Studio's recipe archive (STUDY2A/B.DAT) as a saved colour recipe, the way CADCOLOR resolves a built-in
  look: the look's values, its Hue / Lightness / Sharpness as the editor values, Colour Mix, tints and points neutral.
  The archive's newest valid generation is kept record for record; the new one is written to the other slot with the
  next generation, as the camera does, so the older file stays as it was.
- OM5MOD/CADUCEUS.BIN (card code), OM5MOD/GPU.TXT and GPU.ON (switches), diagnostics (PROBE.TXT, CRASH.TXT, DIAG*.TXT):
  legacy-only, nothing to carry over.
- Everything a legacy build changed lives in the camera, not on the card: the look each Colour Profile holds, its Hue /
  Lightness, its name, the white balance per profile, the extra settings (tints, Black / White, Colour Mix, RGB curves,
  Sharpness below -2, ND32 / 64). No tool on a computer can read those; the report lists them.
Exit status: 0 done (or nothing to do), 1 refused (nothing written), 2 usage."""
import argparse
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import omcard  # noqa: E402

LEGACY_FILES = {
    'OM5MOD/LOOKS.BIN': 'looks (OM5F version 1)',
    'OM5MOD/CADUCEUS.BIN': 'legacy card code (v0.3.0-devN card block, v0.4.0-devN card format 2): no OMKit equivalent',
    'OM5MOD/GPU.TXT': 'legacy GPU drawing switch: no OMKit equivalent (Studio draws through core)',
    'OM5MOD/GPU.ON': 'legacy GPU drawing switch: no OMKit equivalent (Studio draws through core)',
}
DIAGNOSTICS = ('PROBE.TXT', 'CRASH.TXT')

# What a legacy build kept in the camera (docs/FORMATS.md "Where a look lives in the camera", docs/WHITE_BALANCE.md)
IN_CAMERA = [
    'The look each Colour Profile 1-3 holds and its name (part 1 of settings 916-919, 924-927, 972-975).',
    'Hue and Lightness of the 12 colours per Colour Profile (part 1 of the saturation cells, tag 0x4831).',
    'Saturation, Contrast, Sharpness, Highlights / Midtones / Shadows per Colour Profile (stock settings 928+, 908+, '
    '904+, 976+). These are stock cells: whether they survive the return to OM\'s firmware is not checked on a camera. '
    'If they do, Studio\'s Actions > Capture Colour Profile n makes a recipe of them (without Hue / Lightness).',
    'White balance per profile (legacy wb.s records in part 1 of settings 904-923).',
    'The legacy extra settings: shadow / midtone / highlight tints, Black / White points, Colour Mix, RGB curves, '
    'Sharpness -5..-3, the ND32 / ND64 choice, Monochrome Profile settings.',
]
ADVICE = ('Before going back to OM\'s firmware, write the values down (or photograph each Picture Mode page), set '
          'Natural in the current mode and in C1-C4 (docs/SAFETY.md), then recreate them in Studio.')


def classify(card):
    """[(path, what, action)] for every file of the legacy card."""
    out = []
    for name in sorted(card.files):
        upper = name.upper()
        if upper in LEGACY_FILES:
            out.append((name, LEGACY_FILES[upper], 'migrate' if upper.endswith('LOOKS.BIN') else 'not migrated'))
        elif upper.startswith('OM5MOD/') and (upper.rsplit('/', 1)[-1] in DIAGNOSTICS or
                                              upper.rsplit('/', 1)[-1].startswith('DIAG')):
            out.append((name, 'legacy diagnostic output: keep it if a report asks for it', 'not migrated'))
        elif upper.startswith('OM5MOD/'):
            out.append((name, 'unknown file in the legacy folder', 'not migrated'))
        elif omcard.firmware_kind(name, card.files[name]):
            out.append((name, 'firmware update file (' + omcard.firmware_kind(name, card.files[name]) + ')',
                        'never migrated: delete it from the card once the camera is updated'))
        elif upper.startswith('RESTORE/'):
            out.append((name, 'the installer\'s restore copy: keep it on the computer, not on the card',
                        'not migrated'))
        elif upper.startswith('OMKIT/'):
            out.append((name, 'already an OMKit file', 'left alone'))
    return out


def plan(legacy, target, replace_looks=False):
    """What to write: {'writes': {path: bytes}, 'notes': [...], 'refused': [...], 'files': [...]}."""
    result = {'writes': {}, 'notes': [], 'refused': [], 'files': classify(legacy), 'recipes': []}
    data = legacy.get('OM5MOD/LOOKS.BIN')
    if data is None:
        result['notes'].append('The legacy card has no OM5MOD/LOOKS.BIN: no looks to carry over.')
        return result
    try:
        looks = omcard.parse_om5f(data)
    except ValueError as e:
        result['refused'].append(f'OM5MOD/LOOKS.BIN is not valid ({e}); the legacy camera ignored it too. Nothing '
                                 'carried over: fix it in LookLab, then run again.')
        return result
    result['notes'].append(f'OM5MOD/LOOKS.BIN: {len(looks)} looks: ' + ', '.join(l.name for l in looks) + '.')
    for look in looks:
        if look.shading:
            result['notes'].append(f'{look.name}: Shading {look.shading:+d} is kept in the file but not applied on '
                                   'OMKit (a Colour Profile has no stock Shading setting).')

    # LOOKS.BIN for CADCOLOR (read when the card has no STUDIO.BIN)
    there = target.get('OMKIT/CADCOLOR/LOOKS.BIN')
    if there == data:
        result['notes'].append('OMKIT/CADCOLOR/LOOKS.BIN is already the same file.')
    elif there is None or replace_looks:
        result['writes'][target.name('OMKIT/CADCOLOR/LOOKS.BIN') or 'OMKIT/CADCOLOR/LOOKS.BIN'] = data
    else:
        result['notes'].append('OMKIT/CADCOLOR/LOOKS.BIN differs from the legacy one and is kept (--replace-looks '
                               'replaces it).')

    # Studio's archive
    bank = target.get('OMKIT/CADCOLOR/STUDIO.BIN')
    if bank is None:
        result['notes'].append('No OMKIT/CADCOLOR/STUDIO.BIN on the target: Studio is off there, so no recipes are '
                               'made; CADCOLOR uses LOOKS.BIN.')
        return result
    try:
        built_in = omcard.parse_om5f(bank)
    except ValueError as e:
        result['refused'].append(f'OMKIT/CADCOLOR/STUDIO.BIN is not valid ({e}): recipes not added.')
        return result
    archive, problems = omcard.read_archives(target, 'OMKIT/CADCOLOR', 'colour')
    if problems and archive is None:
        result['refused'].append('STUDY2A/B.DAT are there but neither is readable (' + '; '.join(
            f'{k}: {v}' for k, v in problems.items()) + '). CADCOLOR keeps such a pair read only; so does this '
            'tool. Back them up and ask for help.')
        return result
    for name, problem in problems.items():
        result['notes'].append(f'{name}: {problem}; the other slot is newer and valid, so it is used.')
    bank_crc = omcard.crc32(bank)
    if archive is None:
        archive = omcard.Archive(1, 0, bank_crc, -1, omcard.REC_COLOUR, 0, [])
    elif archive.bank != bank_crc:
        result['notes'].append('The archive was saved with another STUDIO.BIN: its recipes are kept, its built-in '
                               'favourites are cleared, as CADCOLOR does.')
        archive.builtin_favs = 0
    names = {l.name for l in built_in}
    saved = {omcard.look_from_copy(p).name: p for _, p in archive.records}
    added = []
    for look in looks:
        same = [b for b in built_in if b.name == look.name]
        if same and same[0].values() == look.values():
            result['notes'].append(f'{look.name}: already one of Studio\'s looks.')
            continue
        payload = omcard.colour_payload(look)
        if look.name in saved:
            if saved[look.name][:omcard.COLOUR_PAYLOAD] == payload:
                result['notes'].append(f'{look.name}: already a saved recipe.')
            else:
                result['notes'].append(f'{look.name}: not added, a saved recipe has that name. Rename the look in '
                                       'LookLab and run again.')
            continue
        if look.name in names:
            result['notes'].append(f'{look.name}: not added, one of Studio\'s looks has that name with other values. '
                                   'Rename the look in LookLab and run again.')
            continue
        if len(archive.records) + len(added) >= omcard.COPIES_MAX:
            result['refused'].append(f'{look.name}: not added, the archive holds {omcard.COPIES_MAX} recipes.')
            continue
        added.append(payload)
        names.add(look.name)
        result['recipes'].append(look.name)
    if not added:
        return result
    nxt = omcard.Archive(0, archive.generation + 1, bank_crc, archive.home, omcard.REC_COLOUR,
                         archive.builtin_favs, archive.records + [(0, p) for p in added])
    nxt.slot = nxt.generation % 2
    data = omcard.write_archive(nxt)
    back = omcard.parse_archive(data, nxt.slot, omcard.REC_COLOUR)     # the camera's checks on what we write
    assert back.records == nxt.records and back.generation == nxt.generation
    path = 'OMKIT/CADCOLOR/' + omcard.ARCHIVES['colour'][nxt.slot]
    result['writes'][target.name(path) or path] = data
    result['notes'].append(f'{path}: generation {nxt.generation}, {len(nxt.records)} recipes '
                           f'({len(added)} added). The other slot file is left as it was.')
    return result


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('legacy', type=Path, help='the legacy card: a folder or a ZIP')
    ap.add_argument('target', type=Path, help='the folder holding (or to hold) OMKIT')
    ap.add_argument('--dry-run', action='store_true', help='report only, write nothing')
    ap.add_argument('--replace-looks', action='store_true', help='replace a different OMKIT/CADCOLOR/LOOKS.BIN')
    ap.add_argument('--json', action='store_true', help='the report as JSON')
    a = ap.parse_args(argv)
    try:
        legacy = omcard.Card.load(a.legacy)
    except ValueError as e:
        ap.error(str(e))
    if a.target.exists() and not a.target.is_dir():
        ap.error(f'{a.target}: the target must be a folder')
    target = omcard.Card.load(a.target) if a.target.is_dir() else omcard.Card({}, str(a.target))
    result = plan(legacy, target, a.replace_looks)
    write = not a.dry_run and not result['refused']
    if write:
        for name, data in result['writes'].items():
            path = a.target / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            if path.read_bytes() != data:
                raise SystemExit(f'{path}: read back differs')
    report = {'legacy': legacy.source, 'target': str(a.target),
              'written': sorted(result['writes']) if write else [],
              'would_write': [] if write else sorted(result['writes']),
              'recipes_added': result['recipes'], 'refused': result['refused'], 'notes': result['notes'],
              'files': [{'path': p, 'what': w, 'action': x} for p, w, x in result['files']],
              'not_on_the_card': IN_CAMERA, 'advice': ADVICE}
    if a.json:
        print(json.dumps(report, indent=2))
    else:
        print(f'Legacy card: {legacy.source}')
        for p, w, x in result['files']:
            print(f'  {p}: {w} [{x}]')
        for n in result['notes']:
            print('- ' + n)
        for r in result['refused']:
            print('REFUSED: ' + r)
        for p in report['written']:
            print(f'Written: {a.target / p}')
        for p in report['would_write']:
            print(f'Would write: {a.target / p}' + (' (nothing written: refused)' if result['refused'] else ''))
        print('Not on the card, so not migrated (it is in the camera):')
        for n in IN_CAMERA:
            print('  - ' + n)
        print(ADVICE)
    return 1 if result['refused'] else 0


if __name__ == '__main__':
    sys.exit(main())
