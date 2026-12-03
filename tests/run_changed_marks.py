#!/usr/bin/env python3
"""The "*" changed marks in Picture Mode's left column (OM-3 parity roadmap phase 2.4; OM-Emu, E148 only).

    python tests/run_changed_marks.py --emu OM_EMU --build BUILD --out NEW_DIR

A Color Profile row whose values differ from the slot's look (or from 0 without a look) gets a "*" at its top right,
and the mode row gets one when any row does (firmware/om5ii/cardblock/stars.s). The marks are drawn by the pages the
card block paints (wheel, Split toning, tone, RGB curves, Mix, the WB preview) and, since dev12, after every paint of
the column itself (hsl.s col_paint), so also on the mode and slider rows' own pages. Each frame is checked for lit pixels where each shown row's
"*" goes. Emulator only: not a camera result.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from card_block import card_for  # noqa: E402
from run_page_graphics import frame, px  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from card.mklooks import looks_bin  # noqa: E402

CP1 = 's1 ok ok ' + 'right ' * 8      # Picture Mode, Color Profile 1 on the mode row
LOOK = CP1 + 'info '                   # Color Profile 1 takes look 1 of tools/dev/films-test.json
HOLD = 'hold:ok:3000'
WB = 'down ' * 9                       # the WB row (list index 9)

# (name, look on the card?, keys, {frame: shown rows with a "*" (slots 0..4)}, slider rows from slot 1 (page 2))
CASES = [
    ('no-look', False, CP1 + 'down main+1 main-1 down main+3 down',
     {12: set(), 13: {0, 1}, 14: set(), 15: set(), 16: {0, 2}, 17: {0, 2}}, False),
    # values equal to the look's (not 0) are not changed; a change is, and Hold OK takes it back to the look
    ('look', True, LOOK + 'down main+1 ' + HOLD + ' down down',
     {13: set(), 14: {0, 1}, 15: set(), 17: set()}, False),
    # page 2 (Mix first): Sharpness +1 shows its "*" once the Mix page paints again
    ('page-2', False, CP1 + 'down ' * 7 + 'main+1 up up', {21: {2}}, True),
    # the WB row (slot 4 of page 2): its shift against 0, then against look 1's (3, -2); OM's grid editor changes it
    # (dev12: MENU comes back on the WB row itself)
    ('wb-no-look', False, CP1 + WB + 'ok main+1 menu', {20: set(), 23: {4}}, True),
    ('wb-look', True, LOOK + WB + 'ok main+1 menu', {21: set(), 24: {4}}, True),
    # dev12, the column's own paint (hsl.s col_paint): Shading +1 marked on OM's Shading page itself
    ('om-page', False, CP1 + 'down ' * 6 + 'main+1', {18: {1}}, True),
    # the carousel (mode row, OM's page): the mode row and the RGB row marked after an RGB curve change; Hold OK there
    # resets the whole profile (pmext.s cp_reset) and Picture Mode comes back unmarked
    ('carousel', False, CP1 + 'down ' * 4 + 'main+1 ' + 'up ' * 4 + 'hold:ok', {20: {0, 4}, 21: set()}, False),
]


def lit(rows, slot, slider):
    top = 60 + 60 * slot
    x0, x1, y0, y1 = (72, 88, top, top + 15) if slider else (64, 79, top + 8, top + 24)
    # bright and not magenta: OM's focus frame (Y 213, Cb 7) crosses the slider rows' box on page 2
    return sum(1 for y in range(y0, y1) for x in range(x0, x1) if px(rows, x, y)[0] > 200 and px(rows, x, y)[1] > 64)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    block = card_for(a.build, a.out) / 'OM5MOD' / 'CADUCEUS.BIN'
    faults = []
    for name, look, keys, want, page2 in CASES:
        card = a.out.resolve() / ('card-' + name)
        (card / 'OM5MOD').mkdir(parents=True)
        shutil.copy(block, card / 'OM5MOD' / 'CADUCEUS.BIN')
        shutil.copy(block.parent / 'GPU.TXT', card / 'OM5MOD' / 'GPU.TXT')   # the CPU drawings (card_block.card_for)
        if look:
            (card / 'OM5MOD' / 'LOOKS.BIN').write_bytes(
                looks_bin(json.loads((ROOT / 'tools/dev/films-test.json').read_text())))
        out = a.out / name
        cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()),
               str(a.build.resolve() / 'decoded/0100.bin'), str(a.build.resolve() / 'decoded/0101.bin'), str(out),
               keys, '--ready', '--peekP', '--card=' + str(card)]
        env = dict(__import__('os').environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tools/dev/mount.mjs'))
        run = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
        out.mkdir(parents=True, exist_ok=True)
        (out / 'session.log').write_text(run.stdout.decode('utf-8', errors='replace'), encoding='utf-8')
        shots = {int(p.name[:2]): p for p in out.glob('[0-9][0-9]-*.png')}
        bad = []
        if run.returncode:
            bad.append(f'session failed; see {out / "session.log"}')
        for n, marked in want.items():
            if n not in shots:
                bad.append(f'frame {n} missing')
                continue
            rows = frame(shots[n])
            for slot in range(5):
                count = lit(rows, slot, page2 and slot >= 1)
                if (count >= 40) != (slot in marked) or 15 < count < 40:
                    bad.append(f'frame {n} slot {slot}: {count} lit pixels, "*" expected {slot in marked}')
        print(name, 'passed' if not bad else 'FAILED: ' + '; '.join(bad[:6]), flush=True)
        faults += [f'{name}: {b}' for b in bad]
    if faults:
        sys.exit('changed marks regressions failed')
    print(f'all {len(CASES)} changed-mark cases passed')


if __name__ == '__main__':
    main()
