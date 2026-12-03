#!/usr/bin/env python3
"""The WB Compensation row in Picture Mode (OM-Emu, E148 only; research/OM5II-WB-COMP-ROW-2026-11-28.md).

    python tests/run_wb_row.py --emu OM_EMU --build BUILD --out NEW_DIR [--case NAME ...]

The row is the last of the Color Profile list (OM's WB+- icon). On it OK or a dial opens OM's WB grid editor
(state 0x408), MENU there comes back to Picture Mode (0x418), OK leaves as OM's does; INFO, Delete and OK held do
nothing there (OK held opens the grid and keeps the shift). The shift is stored per Color Profile (wb.s): a profile with a record keeps its own. OM's own route
(Super Control Panel -> WB -> grid) still goes back to the WB screen (0x417). MENU from the grid opened on the row
comes back with the WB row focused (dev12). Without CADUCEUS.BIN the row is listed
but OK does not open the grid. With it, the row's page shows the shift (a grid with a mark, "B1 G2"). Emulator only; one session at a time.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from card_block import card_for  # noqa: E402
from run_page_graphics import frame, px  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
CP1 = 's1 ok ok ' + 'right ' * 8                 # Picture Mode on Color Profile 1, the mode row
CP1_WITH_CP2 = 's1 ok ok ' + 'right ' * 9 + 'left '  # the same, Color Profile 2 visited first (it has a WB record)
WB = 'down ' * 9                                  # the WB row (list index 9)
UP = 'up ' * 9                                    # from it to the mode row
PM, REV, WBS, SHOOT = '0x418', '0x408', '0x417', '0x108'

# name, keys, card block?, expected final state, expected settings (subset), frame check
CASES = [
    ('wb-row-icon', CP1 + WB, True, PM, dict(ab=0, gm=0), 'icon'),
    ('ok-opens-grid', CP1 + WB + 'ok', True, REV, dict(ab=0, gm=0), None),
    ('dial-opens-grid', CP1 + WB + 'main+1', True, REV, dict(ab=0, gm=0), None),
    ('menu-back-to-pm', CP1 + WB + 'ok main+1 main+1 sub+1 menu', True, PM, dict(pm=54, ab=-1, gm=2), None),
    ('grid-ok-leaves', CP1 + WB + 'ok sub+1 ok', True, SHOOT, dict(ab=-1, gm=0), None),
    # (dev12: MENU comes back on the WB row, so up to the mode row before changing the profile)
    ('per-profile', CP1_WITH_CP2 + WB + 'ok main+1 main+1 sub+1 menu ' + UP + 'right', True, PM, dict(pm=55, ab=0, gm=0),
     None),
    ('per-profile-back', CP1_WITH_CP2 + WB + 'ok main+1 main+1 sub+1 menu ' + UP + 'right left', True, PM,
     dict(pm=54, ab=-1, gm=2), None),
    ('keys-inert', CP1 + WB + 'info delete', True, PM, dict(ab=0, gm=0, tone=[0, 0, 0]), None),
    # OK held presses OK first, which opens the grid (as on OM's WB screen); the hold does not reach the new grid,
    # so the shift is kept (OM's own grid resets on a hold: seen in OM-Emu by the Super Control Panel route)
    ('hold-ok-opens-grid', CP1 + WB + 'ok sub+1 main+1 menu hold:ok', True, REV, dict(ab=-1, gm=1), None),
    ('scp-route-unchanged', 's1 ok right ok down down main+1 menu', True, WBS, dict(), None),
    # the row's page shows the shift (wbprev.s); MENU comes back on the WB row (dev12: hsl.s row_match, wbrow.s
    # ST_WBRET), so the page is the WB row's without walking down again
    ('preview', CP1 + WB + 'ok main+1 main+1 sub+1 menu', True, PM, dict(ab=-1, gm=2), 'preview'),
    ('no-block', CP1 + WB + 'ok', False, None, dict(), 'not-grid'),
]


def run(a, name, keys, card):
    out = a.out / name
    cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str(a.build.resolve() / 'decoded/0100.bin'),
           str(a.build.resolve() / 'decoded/0101.bin'), str(out), keys, '--ready']
    if card:
        cmd.append('--card=' + str(card_for(a.build, a.out)))
    env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tools/dev/mount.mjs'),
               POST=str(ROOT / 'tests/wb_row_get.mjs'), OM5_NO_CARD='0' if card else '1')   # none: stock + base
    r = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1800)
    log = r.stdout.decode('utf-8', errors='replace')
    (a.out / f'{name}.log').write_text(log, encoding='utf-8')
    return r.returncode, log, out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    faults = []
    cases = [c for c in CASES if not a.case or c[0] in a.case]
    for name, keys, card, state, want, check in cases:
        code, log, out = run(a, name, keys, card)
        steps = [line for line in log.splitlines() if ': 0x' in line and not line.startswith(' ')]
        got = [json.loads(line[6:]) for line in log.splitlines() if line.startswith('WBROW ')]
        bad = []
        if code or not steps or not got:
            bad.append('session failed')
        else:
            final = steps[-1].split()[1]
            if state and final != state:
                bad.append(f'state {final}, expected {state}')
            if check == 'not-grid' and final == REV:
                bad.append('the grid editor opened without the card block')
            for k, v in want.items():
                if got[-1][k] != v:
                    bad.append(f'{k} {got[-1][k]}, expected {v}')
            if check == 'preview':
                rows = frame(sorted(out.glob('[0-9][0-9]-*.png'))[-1])
                # dev12: OM's own grid pictures where its editor has them (centre (551, 240), 10 px a step); A-B -1,
                # G-M +2: the target one step left of the centre and two up
                if px(rows, 541, 220)[0] <= 200 or px(rows, 551, 240)[0] > 200:
                    bad.append(f'no preview mark at A-B -1 / G-M +2 ({px(rows, 541, 220)}, centre {px(rows, 551, 240)})')
            if check == 'icon':
                shots = sorted(out.glob('[0-9][0-9]-*.png'))
                rows = frame(shots[-1])
                icon = sum(1 for y in range(290, 325) for x in range(15, 75) if px(rows, x, y)[0] > 200)
                if icon < 120:
                    bad.append(f'WB row icon nearly blank ({icon} bright pixels)')
        print(f'{name}: ' + ('passed' if not bad else 'FAILED ' + '; '.join(bad) + f' (see {a.out / (name + ".log")})'))
        faults += [f'{name}: {b}' for b in bad]
    if faults:
        sys.exit(f'{len(faults)} WB row checks failed')
    print(f'all {len(cases)} WB row checks passed')


if __name__ == '__main__':
    main()
