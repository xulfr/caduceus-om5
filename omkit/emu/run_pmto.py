#!/usr/bin/env python3
"""OM-Emu runs of Caduceus on OMKit: OMKit's own loader patch, its core with the screen timeout service, and the
CADPMTO module (Caduceus's Picture Mode 30 s), against stock. OM-Emu only: not a camera result.

    python3 omkit/emu/run_pmto.py --emu OM_EMU --img IMG_DIR --build BUILD --out NEW_DIR [--case NAME]

IMG_DIR is omkit/apply_loader.py's output (omkit_0100.bin, stock_0101.bin) plus stock_0100.bin; BUILD is
omkit/build.py's (card-on/, card-off/). OM-Emu does not run FastEndCb: sess.mjs --loader calls OMKit's hook body
(omk_hook, 0x605af510) the way FastEndCb's trampoline would, and lets its task run; pm_timer.mjs (PRE) then sets the
section word the task waits for. Each case opens Picture Mode (S1, OK, OK) once core has had 4 s and records the
screen's state and every arm of its 8 s timer. The timer cases then idle; the key cases (patches 0004, 0005: CADKEYT)
press OK and MENU; the looks case (CADCOLOR) presses INFO along the strip; the WB cases (CADWB) step along the strip
onto the Color Profiles and back. Key, looks and WB cases also read settings back at the end (the raw reader; the
firmware's getter for the white balance).
"""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
OMK_HOOK = '0x605af510'
KEYS = 'wait:4000 s1 ok ok wait:10000 wait:10000 wait:12000'
LABELS = ('wait:10000:', 'wait:12000:')
# The picture mode key event (patch 0004): OK on the open screen, then MENU. Stock: OK chooses the mode and closes the
# screen (0x108), MENU then opens the menu (0xb02). With CADKEYT, which takes OK: the screen stays open after OK, and
# MENU (passed on) closes it as stock would from the screen
KEYS_PM = 'wait:4000 s1 ok ok wait:1500 ok wait:1600 menu wait:1700'
LABELS_PM = ('wait:1500:', 'wait:1600:', 'wait:1700:')
CELLS = '928,908,976'
# CADCOLOR's looks (phase 3, the looks card): along the strip, INFO at every place. Color Profiles 1 and 2 get looks 1
# (Portra 400) and 2 (Velvia 50) of tools/dev/films-test.json written into their cells (saturation of Yellow, Contrast,
# Highlights); Color Profile 3 gets look 3, whose values are all 0 there
KEYS_LOOKS = 'wait:4000 s1 ok ok wait:1000' + ' right wait:400 info wait:400' * 12
LABELS_LOOKS = ('wait:1000:',)
CELLS_LOOKS = '928,940,952,908,909,910,976,979,982'
# CADWB (phase 5, the wb card; patch 0006): along the strip onto Color Profile 1 (the eighth place right of the start:
# 111 = 2, 5, 3, 6, 20, 28, 21, then 54), on to Color Profile 2, back to 1, back to the stock mode 21. CADWB writes Color
# Profile 1's INI white balance (mode 9, 5400 K, A-B -3, G-M +2: 1592, 1605) when the strip reaches it, keeps it as
# Color Profile 2's (none of its own), and puts the stock modes' back at the end; the shifts of mode 9 stay as written
KEYS_WB = 'wait:4000 s1 ok ok wait:1000' + ' right wait:400' * 9 + ' left wait:400' * 2 + ' wait:600'
LABELS_WB = ('wait:600:',)
CELLS_WB = 'g1578,g1632,g1592,g1605,g1580,g1593'
OPEN, CLOSED = '0x418', '0x108'
STOCK9, OURS9 = ' '.join(['8000'] * 9), ' '.join(['30000'] * 9)
TAMPERED9 = ' '.join(['8000'] * 5 + ['12345'] + ['8000'] * 3)     # the sixth place is 0x60e3c8de
# name: (main, card, env, timer ms, the nine places' times at the end, then the states at the labels: KEYS after 10 s,
# 20 s, 32 s; KEYS_PM (cases ending in -keys) on the open screen, after OK, after MENU)
CASES = {
    'stock': ('stock_0100.bin', None, {}, 8000, STOCK9, CLOSED, CLOSED, CLOSED),
    'omkit-module-off': ('omkit_0100.bin', 'card-off', {'OMK_START': '1'}, 8000, STOCK9, CLOSED, CLOSED, CLOSED),
    'omkit-cadpmto': ('omkit_0100.bin', 'card-on', {'OMK_START': '1'}, 30000, OURS9, OPEN, OPEN, CLOSED),
    'omkit-cadpmto-tampered': ('omkit_0100.bin', 'card-on', {'OMK_START': '1', 'OMK_TAMPER': '0x60e3c8de'}, 8000,
                               TAMPERED9, CLOSED, CLOSED, CLOSED),
    'stock-keys': ('stock_0100.bin', None, {'OMK_READ_CELLS': CELLS}, 8000, STOCK9, OPEN, CLOSED, '0xb02'),
    'omkit-cadkeyt-keys': ('omkit_0100.bin', 'card-keys', {'OMK_START': '1', 'OMK_READ_CELLS': CELLS}, 8000, STOCK9,
                           OPEN, OPEN, None),
    'omkit-cadcolor-looks': ('omkit_0100.bin', 'card-looks', {'OMK_START': '1', 'OMK_READ_CELLS': CELLS_LOOKS}, 8000,
                             STOCK9, OPEN),
    # the camera card itself (cards/camera.ini: CREATPRF, CADPMTO, CADCOLOR with the starter looks, CADWB): it starts
    # and CADPMTO holds the screen open, as on card-on
    'omkit-camera-card': ('omkit_0100.bin', 'card-camera', {'OMK_START': '1'}, 30000, OURS9, OPEN, OPEN, CLOSED),
    'stock-wb': ('stock_0100.bin', None, {'OMK_READ_CELLS': CELLS_WB}, 8000, STOCK9, OPEN),
    'omkit-cadwb-wb': ('omkit_0100.bin', 'card-wb', {'OMK_START': '1', 'OMK_READ_CELLS': CELLS_WB}, 8000, STOCK9, OPEN),
}
# Color Profile 1's Yellow saturation, Contrast, Highlights at the end: CADKEYT writes 3, -1, 2 during its OK (patch 0005)
CELLS_AT_END = {'stock-keys': 'CELLS 928=0 908=0 976=0', 'omkit-cadkeyt-keys': 'CELLS 928=3 908=-1 976=2',
                'omkit-cadcolor-looks': 'CELLS 928=1 940=3 952=0 908=-1 909=2 910=0 976=-4 979=2 982=0',
                'stock-wb': 'CELLS 1578=0 1632=5400 1592=0 1605=0 1580=0 1593=0',
                'omkit-cadwb-wb': 'CELLS 1578=0 1632=5400 1592=-3 1605=2 1580=0 1593=0'}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--img', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    failed = 0
    for name, (main_bin, card, env, ms, sites, *states) in CASES.items():
        if a.case and name not in a.case:
            continue
        out = a.out / name
        cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str((a.img / main_bin).resolve()),
               str((a.img / 'stock_0101.bin').resolve()), str(out),
               KEYS_WB if name.endswith('-wb') else KEYS_LOOKS if name.endswith('-looks') else
               KEYS_PM if name.endswith('-keys') else KEYS, '--ready']
        labels = (LABELS_WB if name.endswith('-wb') else LABELS_LOOKS if name.endswith('-looks') else
                  LABELS_PM if name.endswith('-keys') else LABELS)
        if card:
            cmd += ['--card=' + str((a.build / card).resolve()), f'--loader={OMK_HOOK},0,0']
        e = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(HERE / 'pm_timer.mjs'), POST=str(HERE / 'pm_timer.mjs'),
                 OMK_EXPECT_MS=str(ms), **env)
        run = subprocess.run(cmd, env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1800)
        log = run.stdout.decode('utf-8', errors='replace')
        out.mkdir(parents=True, exist_ok=True)
        (out / 'session.log').write_text(log, encoding='utf-8')
        got = [line.split()[1] for line in log.splitlines() if line.startswith(labels)]
        timer = next((line for line in log.splitlines() if line.startswith('PM_TIMER')), 'PM_TIMER none')
        placed = next((line[9:] for line in log.splitlines() if line.startswith('PM_SITES ')), None)
        cells = next((line for line in log.splitlines() if line.startswith('CELLS ')), None)
        ok = cells == CELLS_AT_END.get(name, cells)
        ok = ok and run.returncode == 0 and 'ASSERTIONS passed' in log and len(got) == len(states) and all(w is None or g == w for g, w in zip(got, states)) and placed == sites
        failed += not ok
        print(f'{name}: {"ok" if ok else "FAILED"}  states {" ".join(got)}  {timer}  places {placed}{"  " + cells if cells else ""}  ({out / "session.log"})', flush=True)
    raise SystemExit(1 if failed else 0)


if __name__ == '__main__':
    main()
