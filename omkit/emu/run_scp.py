#!/usr/bin/env python3
"""OM-Emu runs of Studio opened from the super control panel (patches 0014 and 0015, core API 34; CADCOLOR 0.7 with STUDIO.BIN).
OM-Emu only: not a camera result. OM-Emu does not run the C3D renderer (CPU 1), so the drawing is checked up to the
published buffer and the swapped kind tables; the composite PNGs show the OSD planes only.

    python3 omkit/emu/run_scp.py --emu OM_EMU --img IMG_DIR --build BUILD --out NEW_DIR [--case NAME]

IMG_DIR and BUILD as for run_pmto.py (BUILD has card-studio/ and card-studio-off/). Every case opens the control panel
with OK and its Picture Mode cell with OK (S1, OK, OK as run_pmto.py), and reads after each labelled step: the state, the
renderer block (drv_edp_shared: the mode of a module's drawing, its buffer, EDP_FULL = the kind tables swapped) and mode
1's word of the five kind tables (the Color Creator's own targets, or kind 7's while a full drawing is up).
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess

from edp import Edp

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
OMK_HOOK = '0x605af510'
KT = 0xa051cccc                             # the five tables' mode-1 words: +0, +0x2c, +0x58, +0x84, +0xb0 (uncached)
KT_CC = (0x6030ed92, 0x6030f19c, 0x6030f3d1, 0x6030f5b2, 0x6030f7f3)
KT_FULL = (0x6030edac, 0x6030f1b7, 0x6030f439, 0x6030f627, 0x6030f80d)
OPEN, SHOOT, MENU = '0x418', '0x108', '0xb02'
PANEL = '@61e588f4,4,10'                    # the screen's panel block 0x115: (*(*0x61e588f4 + 4)) + 16, 252 bytes
CELLS = '928,940,952,908,909,910,976,979,982'

# Every case first makes the data cache drop 0x608442e6 a bare return once core has started (OM-Emu has no cache
# controller; core checks those bytes at its start). The steps: each `wait:9NN` labels the state after the key before it.
# Per label: (state - None: another screen than Picture Mode and shooting, Studio drawn, tables full[, panel block]);
# a quick:KEY step is read as a label too
CASES = {
    # Natural (the camera's start): the entry opens the colour library; MENU is Stock modes (the camera's screen, its
    # strip moves); MENU again is the camera's own
    'studio-scp-natural': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:901 menu wait:903 wait:2500'
                           ' right wait:904 wait:2500 wait:905 menu wait:906',
                           [(OPEN, 1, 1), (OPEN, 0, None), (OPEN, 0, None), (OPEN, 0, 0), (MENU, 0, 0)],
                           ('pm: entry 1 from the control panel', 'control panel entry: colour library')),
    # Natural: OK on a look asks nothing: it chooses the stock Color Creator as the picture mode (home = cc, the default;
    # core API 35, the strip's own write), applies the look to it (its tables; no Colour Profile cell) and goes back to
    # shooting; the cell then opens Studio over Color Creator; MENU shows the camera's screen
    # (read again 60 ms after the OK: the screen, still up for its timeout, shows none of its own controls - R2-1)
    'studio-scp-dest': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:961 quick:ok wait:2500 wait:964'
                        ' s1 ok ok wait:965 menu wait:966',
                        [(OPEN, 1, 1), (OPEN, 0, None, 'blank'), (SHOOT, 0, None), (OPEN, 1, 1), (OPEN, 0, None)],
                        ('profiles: CADCOLOR chose the picture mode: Color Creator', 'pm: entry 2 from the control panel')),
    # Fresh studio card: four colour recipes, then monochrome Neutral and Red Filter.
    # Start on Natural, choose Red Filter: OK applies it to Monochrome Profile 2 with no question; check its cells.
    'studio-scp-mono-home': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:981' +
                             ' down wait:400' * 5 + ' ok wait:2500 wait:983',
                             [(OPEN, 1, 1), (SHOOT, 0, None)],
                             ('profiles: CADCOLOR chose the picture mode: monochrome 2',
                              'monochrome profile 2: Red Filter')),
    # Colour Profile 1: Stock modes, along the strip onto it, the camera's OK (to shooting); the panel's cell again opens
    # the library; a step and OK apply the look (home = cc: to Color Creator, chosen in that OK) and go back to shooting; the cell once more opens it again; a half-press
    # leaves (core ends the visit)
    'studio-scp-cp1': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:1000 menu wait:2500' + ' right wait:400' * 8 +
                       ' ok wait:911 s1 ok ok wait:912 down wait:913 ok wait:2500 wait:914 s1 ok ok wait:915 s1 wait:916'
                       ' wait:2500 wait:917',
                       [(SHOOT, 0, None), (OPEN, 1, 1), (OPEN, 1, 1), (SHOOT, 0, None), (OPEN, 1, 1), (SHOOT, 0, None),
                        (SHOOT, 0, 0)],
                       ('pm: entry 2 from the control panel', 'pm: entry 3 from the control panel',
                        'control panel entry: colour library (visit')),
    # Monochrome Profile 1 (three further along the strip than Color Profile 1): the cell opens its recipes; MENU is
    # Stock modes
    'studio-scp-mono': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:1000 menu wait:2500' +
                        ' right wait:400' * 11 + ' ok wait:951 s1 ok ok wait:952 menu wait:953',
                        [(SHOOT, 0, None), (OPEN, 1, 1), (OPEN, 0, None)],
                        ('pm: entry 2 from the control panel', 'control panel entry: mono')),
    # The eye sensor while Studio is up (OM-Emu's live switch: no C3D, no plane): to the EVF with the drawing still up,
    # then MENU (Stock modes, its screen in the EVF) and MENU again (the camera's menu). Back to the monitor is not run: OM-Emu stops on a
    # second switch (a DISPLAY queue request it does not model), the stock screen and the card's scp = off alike
    # In the menu the kind tables may still be ours: since patch 0034 the core task waits for shooting itself before it
    # puts them back (D80), so they are checked there, after a half-press
    'studio-scp-evf': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:921 eye:1 wait:922 menu wait:923'
                       ' menu wait:924 s1 wait:925 wait:3000 wait:926',
                       [(OPEN, 1, 1), (OPEN, 1, 1), (OPEN, 0, None), (MENU, 0, None), (SHOOT, 0, None), (SHOOT, 0, 0)],
                       ('pm: entry 1 from the control panel',)),
    # A negative control: another cell of the panel (the one to the right of Picture Mode) opens its own screen and no
    # Studio (the entry is armed by item 111 only); a half-press back; the panel remembers that cell, so left and OK
    # reach Picture Mode again and Studio opens
    'studio-scp-other': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok right ok wait:941 s1 wait:942'
                         ' ok left ok wait:943 menu wait:944',
                         [(None, 0, 0), (SHOOT, 0, 0), (OPEN, 1, 1), (OPEN, 0, None)],
                         ('pm: entry 1 from the control panel',)),
    # The screen's own timeout while Studio is up (CADPMTO, timeout = 5; the owner's card has 30): Studio is a
    # full-screen visit, so the timer starts again and Studio stays (patch 0024, FW-8); MENU is Stock modes
    'studio-scp-timeout': ('card-studio-pmto', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:971 wait:7000 wait:972'
                           ' menu wait:973',
                           [(OPEN, 1, 1), (OPEN, 1, 1), (OPEN, 0, None)],
                           ('pm: timeout kept off a full-screen visit',)),
    # A strip move just after MENU (patch 0017; camera: Colour Profile 2 -> 1 about 0.3 s after MENU from Studio, then a
    # restart): Studio on Colour Profile 1, MENU, right at once, right again, OK to shooting. OM-Emu runs no C3D: the five
    # tables come back at once there, so 0017's drop is not exercised and both rights move the strip. A no-crash check only
    'studio-scp-quick': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:1000 menu wait:2500' +
                         ' right wait:400' * 8 + ' ok wait:2000 s1 ok ok wait:981 menu right wait:982 wait:2500'
                         ' right wait:983 ok wait:984',
                         [(OPEN, 1, 1), (OPEN, 0, None), (OPEN, 0, 0), (SHOOT, 0, 0)],
                         ('pm: entry 2 from the control panel',)),
    # [CADCOLOR] scp = off: the camera's own screen from the cell (nobody takes the entry)
    'studio-scp-off': ('card-studio-off', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:931 right wait:932 menu wait:933',
                       [(OPEN, 0, 0), (OPEN, 0, 0), (MENU, 0, 0)],
                       ('pm: entry 1 from the control panel (item 111',)),
    # The owner's redesign-9 log (run 3356B96A): along the strip CP1, 2, 3, 2, 1, 2, then INFO on the strip opens Studio
    # over Colour Profile 2 (the strip's path, not the panel's); a step, then MENU
    'studio-strip-info': ('card-studio', 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:1000 menu wait:2500' +
                          ' right wait:400' * 8 + ' right wait:300 right wait:300 left wait:300 left wait:300 right wait:300'
                          ' info wait:991 wait:1500 wait:992 down wait:993 right wait:994 menu wait:995',
                          [(OPEN, 1, 1), (OPEN, 1, 1), (OPEN, 1, 1), (OPEN, 1, 1), (OPEN, 1, 1)],
                          ()),
}
# Cells at the end. studio-scp-cp1: home = cc (the default) applies the look to Color Creator, so Colour Profile 1 keeps
# the camera's own cells (as studio-scp-natural, where nothing is applied). With home = cp it held the look applied
# (films-test look 2, Velvia 50: 'CELLS 928=3 940=1 952=4 908=2 909=0 910=0 976=2 979=3 982=4')
CELLS_AT_END = {'studio-scp-mono-home': 'CELLS 1008=3 1013=2 995=1',
                'studio-scp-cp1': 'CELLS 928=0 940=1 952=4 908=0 909=0 910=0 976=0 979=3 982=4'}
NO_LOG = {'studio-scp-off': ('control panel entry: colour',)}


def words(line, addr, n):
    m = re.search(r'0x%x=([0-9a-f]+)' % addr, line)
    if not m:
        return None
    b = bytes.fromhex(m.group(1))
    return [int.from_bytes(b[i:i + 4], 'little') for i in range(0, min(len(b), 4 * n), 4)]


def panel_block(line):
    """'blank' - block 0x115 left out (all 0 but byte 1, the background's), 'native', or None (no screen)"""
    m = re.search(re.escape(PANEL) + r':252=([0-9a-f]+|null)', line) or re.search(re.escape(PANEL) + r'=([0-9a-f]+|null)', line)
    if not m or m.group(1) == 'null':
        return None
    b = bytes.fromhex(m.group(1))
    return 'blank' if not any(b[:1] + b[2:]) else 'native'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--img', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    block = Edp(a.build)
    edp = block.addr + 0x40000000          # the uncached alias, as CPU 1 reads it
    MODE, MLIST, FULL = (block.word[n] for n in ('MODE', 'MLIST', 'FULL'))
    failed = 0
    for name, (card, keys, want, logs) in CASES.items():
        if a.case and name not in a.case:
            continue
        out = a.out / name
        # The cases go on from the camera's own strip after MENU, which only the old panels still leave there (D93; the
        # new strip goes to shooting: run_strip.py's menu-shooting)
        own = (a.out / 'cards' / name).resolve()
        shutil.copytree(a.build / card, own)
        (own / 'OMKIT/RECIPES').mkdir(exist_ok=True)       # the release's recipes (D463)
        shutil.copy(ROOT / 'omkit3/modules/cadcolor/IMPORT.TXT', own / 'OMKIT/RECIPES')
        with (own / 'OMKIT' / 'OMKIT.INI').open('a') as ini:
            ini.write('\n[CADCOLOR]\nui = classic\n')
        cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str((a.img / 'omkit_0100.bin').resolve()),
               str((a.img / 'stock_0101.bin').resolve()), str(out), keys, '--ready',
               '--card=' + str(own), f'--loader={OMK_HOOK},0,0',
               f'--peek=0x{edp:x}:{block.size}', f'--peek=0x{KT:x}:180', '--peek=' + PANEL + ':252']
        e = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(HERE / 'pm_timer.mjs'), POST=str(HERE / 'pm_timer.mjs'),
                 OMK_START='1', OMK_READ_CELLS='1008,1013,995' if name == 'studio-scp-mono-home' else CELLS)
        run = subprocess.run(cmd, env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=2400)
        log = run.stdout.decode('utf-8', errors='replace')
        out.mkdir(parents=True, exist_ok=True)
        (out / 'session.log').write_text(log, encoding='utf-8')
        steps = [l for l in log.splitlines() if re.match(r'(wait:9\d\d|quick:\w+):', l)]
        seen, ok = [], run.returncode == 0 and 'ASSERTIONS passed' in log and len(steps) == len(want)
        for line, (state, drawn, full, *panel) in zip(steps, want):
            e_ = words(line, edp, block.words)
            kt = words(line, KT, 45)
            st = line.split()[1]
            mode, mlist, efull = (e_[MODE], e_[MLIST], e_[FULL]) if e_ else (None, None, None)
            tables = tuple(kt[i] for i in (0, 11, 22, 33, 44)) if kt else ()
            is_full = 1 if tables == KT_FULL else 0 if tables == KT_CC else None
            frame = line.split()[3] if len(line.split()) > 3 else '?'
            seen.append(f'{st} mode {mode} list {mlist:#x} full {efull} tables {is_full} frame {frame}'
                        if e_ else f'{st} no peek')
            pb = panel_block(line)
            seen[-1] += f' panel {pb}'
            ok = ok and (st == state if state else st not in (OPEN, SHOOT)) and (mode == block.module and mlist != 0) == bool(drawn)
            ok = ok and (st != OPEN or pb == (panel[0] if panel else 'blank' if drawn else 'native'))
            ok = ok and (full is None or (is_full == full and efull == full))
        if 'CORE.LOG ' in log:              # the core log reaches the emulated card only in some runs
            for t in logs:
                ok = ok and t in log
            for t in NO_LOG.get(name, ()):
                ok = ok and t not in log
        cells = next((l for l in log.splitlines() if l.startswith('CELLS ')), None)
        ok = ok and cells == CELLS_AT_END.get(name, cells)
        failed += not ok
        print(f'{name}: {"ok" if ok else "FAILED"}  ({out / "session.log"})', flush=True)
        for s in seen:
            print('    ' + s, flush=True)
        if cells:
            print('    ' + cells, flush=True)
    raise SystemExit(1 if failed else 0)


if __name__ == '__main__':
    main()
