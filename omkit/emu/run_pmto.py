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
import re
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
# Visits and module drawing (patches 0007, 0008; the draw card: CREATPRF and the test module CADDRAWT): INFO on the
# strip opens CADDRAWT's visit and its drawing, two steps right move its marker (taken: the strip stays where it was),
# MENU ends the visit (taken), and a last step right moves along the strip as stock. The renderer's block
# (drv_edp_shared, from the core's map) is read after every step: the strip's handler calls, the mode (9 - the module's
# drawing), the published buffer
KEYS_DRAW = ('wait:4000 s1 ok ok wait:1000 info wait:601 right wait:602 right wait:603 menu wait:604 right wait:605')
LABELS_DRAW = ('wait:601:', 'wait:602:', 'wait:603:', 'wait:604:', 'wait:605:')
DRAW_LOG = ('visit 1 open, frame 0', 'visit 1: marker 1, frame 0', 'visit 1: marker 2, frame 0',
            'visit 1 closed by the module (MENU): end 0; frames 3, refused 0')
# The shelf (phase 7, the shelf card: CREATPRF and CADCOLOR, shelf on): along the strip onto Color Profile 1 (eight
# places right of the start, as KEYS_WB), INFO opens the shelf (cursor on look 1: the profile holds none), right moves
# it to look 2, OK applies look 2 (Velvia 50) to Color Profile 1 and closes the shelf; the screen stays open (OK and its
# release taken). Then MENU closes the screen as stock. Color Profile 1's cells read back are look 2's; Color Profiles 2
# and 3 keep the camera's own (stock: 940=1 952=4 979=3 982=4)
# OM-Emu has no cache controller: once core has checked the firmware at its start, the data cache drop 0x608442e6 it
# calls for a full-screen drawing (patch 0013's kind tables) is made a bare return, as sess.mjs --loader does before
NODC = ' poke:608442e6=dff01c'
KEYS_SHELF = 'wait:4000' + NODC + ' s1 ok ok wait:1000' + ' right wait:400' * 8 + ' info wait:701 right wait:702 ok wait:703 menu wait:704'
LABELS_SHELF = ('wait:701:', 'wait:702:', 'wait:703:', 'wait:704:')
# The editor (phase 7b, the shelf card): INFO opens the shelf on Color Profile 1, INFO again its editor (Hue), the main
# dial turns Yellow's hue one step (one event: one frame), UP goes to the Sharpness page, the rear dial five steps down
# (five events) to -5, OK keeps it and returns to the shelf, MENU closes the shelf; the screen stays open. The
# renderer's block after every step: our drawing with a new buffer each time while the visit is open (an odd number of
# frames per step), none after MENU. Color Profile 1's cells read back are the camera's own but Sharpness 904, the
# stand-in -2 (the stills' -5 is core API 29's, not a cell)
KEYS_EDIT = 'wait:4000' + NODC + ' s1 ok ok wait:1000' + ' right wait:400' * 8 + (' info wait:801 info wait:802 main+1 wait:803'
                                                                    ' up wait:804 sub+5 wait:805 ok wait:806 menu wait:807')
LABELS_EDIT = ('wait:801:', 'wait:802:', 'wait:803:', 'wait:804:', 'wait:805:', 'wait:806:', 'wait:807:')
EDIT_LOG = ('color profile 1: own settings',)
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
    'omkit-cadcolor-shelf': ('omkit_0100.bin', 'card-shelf', {'OMK_START': '1', 'OMK_READ_CELLS': CELLS_LOOKS}, 8000,
                             STOCK9, OPEN, OPEN, OPEN, '0xb02'),
    'omkit-cadcolor-edit': ('omkit_0100.bin', 'card-shelf', {'OMK_START': '1', 'OMK_READ_CELLS': CELLS_LOOKS + ',904'},
                            8000, STOCK9, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN),
    'omkit-caddrawt-draw': ('omkit_0100.bin', 'card-draw', {'OMK_START': '1'}, 8000, STOCK9, OPEN, OPEN, OPEN, OPEN,
                            OPEN),
}
# Color Profile 1's Yellow saturation, Contrast, Highlights at the end: CADKEYT writes 3, -1, 2 during its OK (patch 0005)
CELLS_AT_END = {'stock-keys': 'CELLS 928=0 908=0 976=0', 'omkit-cadkeyt-keys': 'CELLS 928=3 908=-1 976=2',
                'omkit-cadcolor-looks': 'CELLS 928=1 940=3 952=0 908=-1 909=2 910=0 976=-4 979=2 982=0',
                'stock-wb': 'CELLS 1578=0 1632=5400 1592=0 1605=0 1580=0 1593=0',
                'omkit-cadwb-wb': 'CELLS 1578=0 1632=5400 1592=-3 1605=2 1580=0 1593=0',
                'omkit-cadcolor-edit': 'CELLS 928=0 940=1 952=4 908=0 909=0 910=0 976=0 979=3 982=4 904=-2',
                'omkit-cadcolor-shelf': 'CELLS 928=3 940=1 952=4 908=2 909=0 910=0 976=2 979=3 982=4'}


def edp_words(line):
    """The renderer block's words from a step's peek, or None"""
    m = re.search(r' peek 0x[0-9a-f]+=([0-9a-f]+)', line)
    if not m:
        return None
    b = bytes.fromhex(m.group(1))
    return [int.from_bytes(b[i:i + 4], 'little') for i in range(0, len(b), 4)]


def draw_ok(log, labels):
    """The drawing case: the block - the module's mode with a buffer while the visit is open (after INFO and both steps,
    the two buffers in turn), no buffer and the mode ended after MENU, the strip's handler run again at every step (the
    redraw after the key handler); and the module's log lines when the core log reached the card. OM-Emu does not run
    the renderer (CPU 1): its frames are a bench and camera matter"""
    if 'CORE.LOG ' in log and (not all(t in log for t in DRAW_LOG) or 'ended by core' in log):
        return False, 'log'                 # the core log reaches the card only in the longer runs
    w = [edp_words(next((l for l in log.splitlines() if l.startswith(lab)), '')) for lab in labels]
    if any(x is None or len(x) < 26 for x in w):
        return False, 'no peek'
    seen = ' '.join(f'mode {x[4]} list {x[23]:#x} strip {x[25]} renders {x[1]} drawn {x[6]}' for x in w)
    ok = (all(x[4] == 9 and x[23] for x in w[:3]) and w[0][23] != w[1][23] and w[1][23] != w[2][23] and
          w[0][23] == w[2][23] and w[0][25] < w[1][25] < w[2][25] < w[3][25] < w[4][25] and
          not w[3][23] and w[3][4] != 9 and w[4][4] != 9)   # two buffers in turn, the strip drawn again at every step
    return ok, seen


def edit_ok(log, labels):
    """The editor case: our drawing (mode 9) with a buffer after INFO, INFO, the dial and OK, a new buffer each time
    (the two in turn); none and the mode ended after MENU; the module's line when the core log reached the card"""
    if 'CORE.LOG ' in log and not all(t in log for t in EDIT_LOG):
        return False, 'log'
    w = [edp_words(next((l for l in log.splitlines() if l.startswith(lab)), '')) for lab in labels]
    if any(x is None or len(x) < 26 for x in w):
        return False, 'no peek'
    seen = ' '.join(f'mode {x[4]} list {x[23]:#x}' for x in w)
    n = len(w) - 1
    ok = (all(x[4] == 9 and x[23] for x in w[:n]) and all(w[i][23] != w[i + 1][23] for i in range(n - 1)) and
          not w[n][23] and w[n][4] != 9)
    return ok, seen


def edp_addr(build):
    m = re.search(r'^\s*0x([0-9a-f]+)\s+drv_edp_shared\s*$', (build / 'OMKit/build/core.map').read_text(), re.M)
    return int(m.group(1), 16) if m else None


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
               KEYS_EDIT if name.endswith('-edit') else KEYS_SHELF if name.endswith('-shelf') else KEYS_DRAW if name.endswith('-draw') else KEYS_WB if name.endswith('-wb') else KEYS_LOOKS if name.endswith('-looks') else
               KEYS_PM if name.endswith('-keys') else KEYS, '--ready']
        labels = (LABELS_EDIT if name.endswith('-edit') else LABELS_SHELF if name.endswith('-shelf') else LABELS_DRAW if name.endswith('-draw') else LABELS_WB if name.endswith('-wb') else LABELS_LOOKS if name.endswith('-looks') else
                  LABELS_PM if name.endswith('-keys') else LABELS)
        if card:
            cmd += ['--card=' + str((a.build / card).resolve()), f'--loader={OMK_HOOK},0,0']
        if name.endswith(('-draw', '-shelf', '-edit')):
            cmd += [f'--peek=0x{edp_addr(a.build) + 0x40000000:x}:104']   # the uncached alias, as CPU 1 reads it
        cmd += ['--peek=' + p for p in os.environ.get('OMK_PEEK', '').split()]   # extra guest words, ADDR:LEN each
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
        if name.endswith(('-draw', '-edit')):
            dok, seen = (draw_ok if name.endswith('-draw') else edit_ok)(log, labels)
            ok = ok and dok
            print(f'  {name}: {seen}', flush=True)
        failed += not ok
        print(f'{name}: {"ok" if ok else "FAILED"}  states {" ".join(got)}  {timer}  places {placed}{"  " + cells if cells else ""}  ({out / "session.log"})', flush=True)
    raise SystemExit(1 if failed else 0)


if __name__ == '__main__':
    main()
