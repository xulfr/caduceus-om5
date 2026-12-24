#!/usr/bin/env python3
"""OM-Emu runs of CADBIRD (omkit3/ext/cadbird): its card starts, its hooks go in over the declared stock bytes, and the
two hooks do through the firmware's own functions what stock leaves out (bird_af.mjs). OM-Emu runs no autofocus and no
detector: not a camera result.

    python3 omkit/emu/run_bird.py --emu OM_EMU --img IMG_DIR --card CARD --out NEW_DIR [--case NAME]

IMG_DIR is omkit/apply_loader.py's output; CARD is an unpacked omkit3/pack-card.py --bird right card, without --debug and
--effects on: with either, OM-Emu stops on a flash read it does not model, with or without CADBIRD."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OMK_HOOK = '0x605af510'
STOCK_SETTER_FRAME = '[128, 24]'        # 0x606d9823: [d2], 24 (its callers' call)
KEYS = 'wait:4000 poke:608442e6=dff01c s1 ok ok wait:10000 wait:10000 wait:12000'         # long enough for CORE.LOG to reach the card
# name: (main, [CADBIRD] follow or None without a card, a line of CORE.LOG)
CASES = {
    'stock': ('stock_0100.bin', None, None),
    'bird-off': ('omkit_0100.bin', 'off', 'follow = off: nothing hooked'),
    'bird-right': ('omkit_0100.bin', 'on', 'C-AF asks for a subject; stand-in box 2'),
}


def run(name, a):
    main_bin, follow, line = CASES[name]
    out = a.out / name
    out.mkdir(parents=True)
    cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str((a.img / main_bin).resolve()),
           str((a.img / 'stock_0101.bin').resolve()), str(out / 'steps'), KEYS, '--ready']
    if follow:
        card = out / 'card'
        shutil.copytree(a.card / 'OMKIT', card / 'OMKIT')
        ini = card / 'OMKIT/OMKIT.INI'
        text = ini.read_text(encoding='utf-8')
        if text.count('\nfollow = on') != 1:
            raise SystemExit('the card has no [CADBIRD] follow = on')
        ini.write_text(text.replace('\nfollow = on', '\nfollow = ' + follow), encoding='utf-8')
        cmd += ['--card=' + str(card.resolve()), f'--loader={OMK_HOOK},0,0']
    mod = str(HERE / 'bird_af.mjs')
    env = dict(os.environ, OM_EMU_MODEL='E148', PRE=mod, POST=mod, BIRD='1' if follow == 'on' else '0',
               BIRD_FRAME=STOCK_SETTER_FRAME, OMK_START='1' if follow else '0')
    p = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1800)
    log = p.stdout.decode('utf-8', errors='replace')
    (out / 'session.log').write_text(log, encoding='utf-8')
    ok = p.returncode == 0 and 'BIRD ok' in log and 'BIRD FAILED' not in log and (not line or line in log)
    print(f'{name}: {"ok" if ok else "FAILED"}  ({out / "session.log"})', flush=True)
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ('--emu', '--img', '--card', '--out'):
        ap.add_argument(o, type=Path, required=True)
    ap.add_argument('--case', action='append', choices=CASES)
    a = ap.parse_args()
    raise SystemExit(0 if all([run(n, a) for n in a.case or CASES]) else 1)


if __name__ == '__main__':
    main()
