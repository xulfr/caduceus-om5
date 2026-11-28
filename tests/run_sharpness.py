#!/usr/bin/env python3
"""Sharpness -5..+2 on Color Profiles (roadmap phase 4, as the OM-3 v0.22's Sharp). The profile cells 904..906 take
-5..+2 (their descriptors' value list), the stills read it through key 0x8119 (-5 = the detail gain's index 0, off:
research/OM5II-SHARPNESS-COLORMIX-TRACE-2026-11-28.md), and the slider's labels use the 11-step -5..+5 tables on Color
Profiles only. Stock picture modes keep -2..+2. Emulator only.

    python tests/run_sharpness.py --emu OM_EMU_DIR --build generated/strict --out generated/sharpness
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

CP = 's1 ok ok ' + 'right ' * 8
SHARP = 'down ' * 7                    # rows: wheel, Split toning, tone, RGB, Mix, Shading, Sharpness
CASES = [
    ('cp1-down-to-off', CP + SHARP + 'main-1 ' * 7, {904: -5, 7: -5, 'key': -5}),
    ('cp1-up-to-two', CP + SHARP + 'main+1 ' * 4, {904: 2, 7: 2, 'key': 2}),
    ('cp2-own-cell', CP + 'right ' + SHARP + 'main-1 ' * 4, {905: -4, 904: 0, 'key': -4}),
    # stock Natural (the first entry of the strip): its row is item 7 on the stock list, -2..+2
    ('natural-stays', 's1 ok ok ' + 'left ' * 4 + 'down ' * 2 + 'main-1 ' * 5, {7: -2}),
]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    card, failed, results = card_for(a.build, a.out), [], []
    for name, keys, want in CASES:
        if a.case and name not in a.case:
            continue
        folder = a.out.resolve() / name
        env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tools/dev/mount.mjs'),
                   POST=str(ROOT / 'tests/sharp_assert.mjs'), OM5_SHARP_EXPECT=json.dumps({str(k): v for k, v in want.items()}))
        command = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()),
                   str(a.build.resolve() / 'decoded/0100.bin'), str(a.build.resolve() / 'decoded/0101.bin'),
                   str(folder / 'screens'), keys, '--ready', '--card=' + str(card)]
        run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
        log = run.stdout.decode('utf-8', errors='replace')
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'session.log').write_text(log, encoding='utf-8')
        ok = run.returncode == 0 and 'ASSERTIONS passed' in log
        got = [l for l in log.splitlines() if l.startswith('SHARP ')]
        results.append(dict(case=name, passed=ok, observed=got))
        print(f'{name}: {"passed" if ok else "FAILED"}' + ('' if ok else f' {got} (see {folder}/session.log)'), flush=True)
        if not ok:
            failed.append(name)
    (a.out / 'results.json').write_text(json.dumps(dict(emulator_only=True, camera_tested=False, cases=results), indent=2))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
