#!/usr/bin/env python3
"""Black / White on the tone page and split tone (v0.2.0-dev): emulator regressions on a strict
decoded E148 build.

Each case drives the Picture Mode screen with the firmware's own GUI. tests/bw_tint_assert.mjs then reads the
settings, the values the refresh wrote into P and, for split-tone cases (tint cells set before the keys since the
OM-3 v0.41 wheel keys), runs tests/st_assert.mjs (delta tables and the
camera's R/G/B curve setter). Emulator only: OM-Emu develops no photos, so a pass says nothing about pictures and is
not a camera result.

    python tests/run_bw_tint.py --emu OM_EMU_DIR --build generated/strict --out generated/bw-tint
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
from card_block import card_for  # noqa: E402
CP1 = 's1 ok ok ' + 'right ' * 8          # Picture Mode, Color Profile 1 highlighted
TONE, WHEEL, SPLIT = 'down down down ', 'down ', 'down down '   # rows: colour wheel, Split toning (since phase 3a), tone curve
DONE = 'ok wait:500'
# OM-Emu's dials: in the Black/White state sub+2 sets Black -1 and main-3 White -2 (the stock Sh / Hi steps).
BW = CP1 + TONE + 'info info sub+2 main-3 '   # INFO: Hi/Sh -> Mid -> Black/White (OM-3 v0.41)
# R / G / B curve cells (tests/rgb_curves.py): lifted shadows, an S curve, a falling end at both limits
from rgb_curves import pack  # noqa: E402
RGB = [pack([3, 5, 0, -2, -4]), pack([0, -3, 1, 4, 7]), pack([-7, 7, -7, 7, -7])]
CASES = [
    ('cp1-black-white', BW + DONE, dict(pm=54, bw=[-1, 0, 0, -2, 0, 0], p=[-20, 40], tm=1, tone3=[0, 0, 0], stFlag=1, st=True)),
    ('cp1-info-cycle', BW + 'info sub+1 ' + DONE,
     dict(pm=54, bw=[-1, 0, 0, -2, 0, 0], p=[-20, 40], tm=0, tone3=[-1, 0, 0])),
    # a lone main-3 moves OM's Sh by -3 (checked on stock Hi/Sh), so here Black of Color Profile 2
    ('cp2-black', CP1 + 'right ' + TONE + 'info info main-3 ' + DONE, dict(pm=55, bw=[0, -3, 0, 0, 0, 0], p=[-60, 0], tm=1,
                                                                   stFlag=1, st=True)),
    ('stock-after-bw', BW + DONE + ' ok ok up up up ' + 'left ' * 6 + DONE, dict(pm=5, bw=[-1, 0, 0, -2, 0, 0], p=[0, 0], stFlag=0)),
    # The tints have no key on the wheel since the OM-3 v0.41 key map (2026-11-28; their own row comes later): these
    # cases set the tint cells before the keys (tests/seed_cells.mjs) and check the refresh, the tables and the setter.
    ('cp1-tints', CP1 + WHEEL + DONE, dict(pm=54, tint={968: 0x30, 974: 0x19}, stFlag=1, st=True, seed={968: 0x30, 974: 0x19})),
    # The Midtone tint is deferred (owner, 2026-11-28): a stored one is cleared at arming and nothing applies.
    ('cp3-midtone-cleared', CP1 + 'right right ' + WHEEL + DONE, dict(pm=56, tint={973: 0}, stFlag=0, seed={973: 0x30})),
    # Camera report 2026-11-20: Highlight Tint showed nothing (the zones went by the curve's linear input index).
    # st_assert now checks every output against the delta at its own output level.
    ('cp1-highlight', CP1 + WHEEL + DONE, dict(pm=54, tint={974: 0x30}, stFlag=1, st=True, seed={974: 0x30})),
    # The Split toning row (phase 3a): it opens on Shadows; INFO steps Balance, Highlights; the colour wheel row is unchanged.
    ('cp1-split-row', CP1 + SPLIT + 'main+3 info info main+2 ' + DONE,   # Shadows, Balance, Highlights
     dict(pm=54, axis=5, tint={968: 0x30, 974: 0x20}, stFlag=1, st=True)),
    # Tone Balance moves the hand-over point (phase 3b-2): +3 and -5 with both tints set
    ('cp1-balance-plus', CP1 + SPLIT + DONE, dict(pm=54, tint={968: 0x50, 974: 0x37}, stFlag=1, st=True,
                                                   seed={968: 0x50, 974: 0x37, 907: 3})),
    ('cp1-balance-minus', CP1 + SPLIT + DONE, dict(pm=54, tint={968: 0xa2, 974: 0x19}, stFlag=1, st=True,
                                                    seed={968: 0xa2, 974: 0x19, 907: -5})),
    ('cp1-split-then-wheel', CP1 + SPLIT + 'main+2 up main+1 ' + DONE, dict(pm=54, axis=0, tint={968: 0x20}, stFlag=1, st=True)),
    # Retired with the key map: cp1-group-wrap and cp1-tint-info (Delete / INFO within and between the HSL and Tint
    # groups); tests/run_wheel_keys.py covers the wheel's keys now.
    # Live view (owner 2026-11-20): Black / White changes must reach live view; gs_hook makes each gamma cache miss
    # once after a table rebuild. tests/gs_assert.mjs enters at the patched stock cache test.
    # Same keys without the value changes: GS_GEN from refreshes alone (arming, mode changes), the baseline.
    ('cp1-gs-baseline', CP1 + TONE + 'info info ' + DONE, dict(pm=54, gs=True)),
    ('cp1-bw-gamma-cache', BW + DONE, dict(pm=54, bw=[-1, 0, 0, -2, 0, 0], gs=True, gs_above='cp1-gs-baseline')),
    # Tints too (owner 2026-11-20): cp1-wheel-gs-baseline / cp1-tint-gamma-cache edited a tint with the dial on the
    # wheel's Tint group, which the OM-3 v0.41 key map removed. They come back with the Split toning row; gs_hook's
    # cache miss after a table rebuild is still covered by cp1-bw-gamma-cache.
    # R / G / B curves (phase 4, card block rgb.s): cells 985-987 (Color Profile 1), 1030-1032 (2), 1002 / 1006 / 1010
    # (3), R, G, B. Curves alone build the tables; with a tint and Black / White the deltas add up; another profile's
    # curve does not apply; without the card block, none.
    ('cp1-rgb-curves', CP1 + WHEEL + DONE, dict(pm=54, stFlag=1, st=True, card=True,
                                                seed={985: RGB[0], 986: RGB[1], 987: RGB[2]})),
    ('cp1-rgb-tint-bw', BW + DONE, dict(pm=54, bw=[-1, 0, 0, -2, 0, 0], stFlag=1, st=True, card=True,
                                        seed={968: 0x30, 985: RGB[1], 987: RGB[0]})),
    ('cp2-rgb-curves', CP1 + 'right ' + WHEEL + DONE, dict(pm=55, stFlag=1, st=True, card=True,
                                                           seed={1032: RGB[2], 1030: RGB[0], 985: RGB[1]})),
    ('cp3-rgb-curves', CP1 + 'right right ' + WHEEL + DONE, dict(pm=56, stFlag=1, st=True, card=True,
                                                                 seed={1006: RGB[0], 1010: RGB[1]})),
    ('cp1-rgb-other-profile', CP1 + WHEEL + DONE, dict(pm=54, stFlag=0, card=True, seed={1030: RGB[0]})),
    # no card file: stock + base since the card-only loader (until dev14: the flashed hooks without the card block)
    ('cp1-rgb-no-card', CP1 + WHEEL + DONE, dict(pm=54, unarmed=True, seed={985: RGB[0]}, nocard=True)),
    ('stock-after-tint', CP1 + WHEEL + DONE + ' ok ok up ' + 'left ' * 6 + DONE,
     dict(pm=5, tint={968: 0x30}, stFlag=0, seed={968: 0x30})),
]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    results, failed, gs_seen = [], [], {}
    for name, keys, want in CASES:
        if a.case and name not in a.case:
            continue
        folder = a.out.resolve() / name
        want = dict(want)
        seed = want.pop('seed', {})
        card = want.pop('card', False)
        nocard = want.pop('nocard', False)
        env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tests/seed_cells.mjs'), OM5_SEED=json.dumps(seed),

                   POST=str(ROOT / 'tests/bw_tint_assert.mjs'), OM5_BW_EXPECT=json.dumps(want),
                   OM5_NO_CARD='1' if nocard else '0')
        if want.get('gs'):
            above = gs_seen.get(want.get('gs_above'))
            if want.get('gs_above') and above is None:
                raise SystemExit(f'{name}: run {want["gs_above"]} first')
            env.update(OM5_GS_MIN=str(above + 1 if above is not None else 1))
        command = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()),
                   str(a.build.resolve() / 'decoded/0100.bin'), str(a.build.resolve() / 'decoded/0101.bin'),
                   str(folder / 'screens'), keys, '--ready'] + (['--card=' + str(card_for(a.build, a.out))] if card else [])
        run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=400)
        log = run.stdout.decode('utf-8', errors='replace')
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'session.log').write_text(log, encoding='utf-8')
        got = [line[len('BW TINT '):] for line in log.splitlines() if line.startswith('BW TINT ')]
        gen = [int(line.split()[-1]) for line in log.splitlines() if line.startswith('GS_GEN after the session ')]
        if gen:
            gs_seen[name] = gen[-1]
        ok = run.returncode == 0 and 'ASSERTIONS passed' in log and bool(got)
        results.append(dict(case=name, passed=ok, expected=want, observed=json.loads(got[-1]) if got else None))
        print(f'{name}: {"passed" if ok else "FAILED"}' + ('' if ok else f' {got[-1] if got else ""} (see {folder}/session.log)'), flush=True)
        if not ok:
            failed.append(name)
    (a.out / 'results.json').write_text(json.dumps(dict(emulator_only=True, camera_tested=False, cases=results), indent=2))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
