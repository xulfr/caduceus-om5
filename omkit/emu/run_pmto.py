#!/usr/bin/env python3
"""OM-Emu runs of Caduceus on OMKit: OMKit's own loader patch, its core with the screen timeout service, and the
CADPMTO module (Caduceus's Picture Mode 30 s), against stock. OM-Emu only: not a camera result.

    python3 omkit/emu/run_pmto.py --emu OM_EMU --img IMG_DIR --build BUILD --out NEW_DIR [--case NAME]

IMG_DIR is omkit/apply_loader.py's output (omkit_0100.bin, stock_0101.bin) plus stock_0100.bin; BUILD is
omkit/build.py's (card-on/, card-off/). OM-Emu does not run FastEndCb: sess.mjs --loader calls OMKit's hook body
(omk_hook, 0x605af510) the way FastEndCb's trampoline would, and lets its task run; pm_timer.mjs (PRE) then sets the
section word the task waits for. Each case opens Picture Mode (S1, OK, OK) once core has had 4 s and records the
screen's state and every arm of its 8 s timer. The timer cases then idle; the key cases (patches 0004, 0005: CADKEYT)
press OK and MENU; the WB cases (CADWB) step along the strip
onto the Color Profiles and back. Key and WB cases also read settings back at the end (the raw reader; the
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
# drawing; 10 on the 0.3.0 line), the published buffer
KEYS_DRAW = ('wait:4000 s1 ok ok wait:1000 info wait:601 right wait:602 right wait:603 menu wait:604 right wait:605')
LABELS_DRAW = ('wait:601:', 'wait:602:', 'wait:603:', 'wait:604:', 'wait:605:')
DRAW_LOG = ('visit 1 open, frame 0', 'visit 1: marker 1, frame 0', 'visit 1: marker 2, frame 0',
            'visit 1 closed by the module (MENU): end 0; frames 3, refused 0')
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
    # the camera card itself (cards/camera.ini: CREATPRF, CADPMTO, CADCOLOR with the starter looks, CADWB): it starts
    # and CADPMTO holds the screen open, as on card-on. The entry (S1, OK, OK) opens Studio over it (studio on, the
    # default), and a whole-screen visit holds the screen's timeout: still open at the end (0.2.0 and 0.3.0 lines alike)
    'omkit-camera-card': ('omkit_0100.bin', 'card-camera', {'OMK_START': '1', 'OMK_TOUCH_MS': '40'}, 30000, OURS9, OPEN, OPEN, OPEN),
    # the 0.3.0 line's stills effects card (omkit3/cards/stillsfx.ini: the camera card with CADDRV's fx_test): the same
    # run, and core.stills_fx's subject given to the driver (STILLSFX_LOG; OM-Emu takes no still: the way, not a picture)
    'omkit-camera-stillsfx': ('omkit_0100.bin', 'card-stillsfx', {'OMK_START': '1', 'OMK_TOUCH_MS': '40'}, 30000, OURS9,
                              OPEN, OPEN, OPEN),
    'stock-wb': ('stock_0100.bin', None, {'OMK_READ_CELLS': CELLS_WB}, 8000, STOCK9, OPEN),
    'omkit-cadwb-wb': ('omkit_0100.bin', 'card-wb', {'OMK_START': '1', 'OMK_READ_CELLS': CELLS_WB}, 8000, STOCK9, OPEN),
    'omkit-caddrawt-draw': ('omkit_0100.bin', 'card-draw', {'OMK_START': '1'}, 8000, STOCK9, OPEN, OPEN, OPEN, OPEN,
                            OPEN),
}
STILLSFX_LOG = ('stills fx: owned by CADDRV', 'fx: fx_test = 11,2,1,0,0,2,3,0,3: that subject',
                'stills fx: subject key 11: grain 2 (tile 1), chroma 0, bloom 0, halation 0; shading -3, pin hole 3, '
                'white edge 0, form 3', 'stills fx: masks in Live View and on the stills',
                "stills fx: the subject's stills (key 11) take the effects",
                "large layout (mode 1): the stills subject's stills have grain",
                "grain: the stills subject's stills: route mask", 'grain: mask table given for the stills of job key 11',
                "grain: tile CINE250.GRN 'CINE 250D' loaded",
                # core.stills_ready (patch 0022): both holders join, the hook comes with the grain service, both release
                'stills ready: CADDRV holds the stills of keys 1a00', 'stills ready: CADCOLOR holds the stills of keys a00',
                "grain: the look's job hooks in for the stills that wait", 'stills ready: CADDRV ready, ', 'stills ready: CADCOLOR ready, ')
# Color Profile 1's Yellow saturation, Contrast, Highlights at the end: CADKEYT writes 3, -1, 2 during its OK (patch 0005)
CELLS_AT_END = {'stock-keys': 'CELLS 928=0 908=0 976=0', 'omkit-cadkeyt-keys': 'CELLS 928=3 908=-1 976=2',
                'stock-wb': 'CELLS 1578=0 1632=5400 1592=0 1605=0 1580=0 1593=0',
                'omkit-cadwb-wb': 'CELLS 1578=0 1632=5400 1592=-3 1605=2 1580=0 1593=0'}


def edp_words(line):
    """The renderer block's words from a step's peek, or None"""
    m = re.search(r' peek 0x[0-9a-f]+=([0-9a-f]+)', line)
    if not m:
        return None
    b = bytes.fromhex(m.group(1))
    return [int.from_bytes(b[i:i + 4], 'little') for i in range(0, len(b), 4)]


def draw_ok(log, labels, module=9):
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
    ok = (all(x[4] == module and x[23] for x in w[:3]) and w[0][23] != w[1][23] and w[1][23] != w[2][23] and
          w[0][23] == w[2][23] and w[0][25] < w[1][25] < w[2][25] < w[3][25] < w[4][25] and
          not w[3][23] and w[3][4] != module and w[4][4] != module)   # two buffers in turn, the strip drawn again at every step
    return ok, seen


def edp_module(build):
    """The renderer's mode of a module's drawing: 9 on the 0.2.0 line; 10 on the 0.3.0 line (omkit3/build.py, its
    manifest names the pin), where 9 is OMKit's lens item"""
    man = build / 'manifest.json'
    return 10 if man.exists() and 'omkit_pin' in man.read_text() else 9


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
               KEYS_DRAW if name.endswith('-draw') else KEYS_WB if name.endswith('-wb') else
               KEYS_PM if name.endswith('-keys') else KEYS, '--ready']
        if name.startswith('omkit-camera-'):     # CADCOLOR's Studio opens from the screen (studio on, the default): as run_scp.py,
            cmd[6] = cmd[6].replace('wait:4000 ', 'wait:4000 poke:608442e6=dff01c ', 1)   # the cache drop a bare return
        labels = (LABELS_DRAW if name.endswith('-draw') else LABELS_WB if name.endswith('-wb') else
                  LABELS_PM if name.endswith('-keys') else LABELS)
        if card:
            cmd += ['--card=' + str((a.build / card).resolve()), f'--loader={OMK_HOOK},0,0']
        if name.endswith('-draw'):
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
        if name.endswith('-stillsfx'):      # the log must reach the card here: the check is in it
            missing = [t for t in STILLSFX_LOG if t not in log]
            ok = ok and 'CORE.LOG ' in log and not missing
            print(f'  {name}: ' + ('log: ' + ', '.join(missing) if missing else 'the subject in the log'), flush=True)
        if name.endswith('-draw'):
            dok, seen = draw_ok(log, labels, edp_module(a.build))
            ok = ok and dok
            print(f'  {name}: {seen}', flush=True)
        failed += not ok
        print(f'{name}: {"ok" if ok else "FAILED"}  states {" ".join(got)}  {timer}  places {placed}{"  " + cells if cells else ""}  ({out / "session.log"})', flush=True)
    raise SystemExit(1 if failed else 0)


if __name__ == '__main__':
    main()
