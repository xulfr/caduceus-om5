#!/usr/bin/env python3
"""Color Mix (roadmap phase 4, 2026-11-28): the card block's matrix (the OM-3 model) built at the profile refresh and
applied in the colour builder (hsl.s mix_hook at 0x603e8ff3). Cells 1015 / 1050 / 1054 are seeded with OM's writer;
tests/mix_assert.mjs checks M and runs mix_apply on a made-up job. No row yet. Emulator only: OM-Emu develops no
photos, so the colour itself is a camera question.

    python tests/run_colour_mix.py --emu OM_EMU_DIR --build generated/strict --out generated/colour-mix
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
import colour_mix as cm  # noqa: E402

CP = 's1 ok ok ' + 'right ' * 8
DONE = 'down ok wait:500'
V1, V2 = [3, 0, -2, 5, 0, -7], [7, 7, -7, -7, 1, 2]
CASES = [
    ('cp1-mix', CP + DONE, dict(m=cm.matrix(V1), hook=True), {1015: cm.pack(V1)}, True),
    ('cp2-mix', CP + 'right ' + DONE, dict(m=cm.matrix(V2)), {1050: cm.pack(V2), 1015: cm.pack(V1)}, True),
    ('cp3-other-profile', CP + 'right right ' + DONE, dict(m=None), {1015: cm.pack(V1)}, True),
    ('cp1-untagged', CP + DONE, dict(m=None), {1015: 0x00123456}, True),
    ('cp1-no-card', CP + DONE, dict(m=None), {1015: cm.pack(V1)}, False),
]


def symbol(build, name):
    out = subprocess.run(['mn10300-elf-nm', str(build / 'assembly/hsl/patch.elf')], capture_output=True, text=True,
                         check=True).stdout
    return next(int(l.split()[0], 16) for l in out.splitlines() if l.split()[-1] == name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    card, apply = card_for(a.build, a.out), symbol(a.build.resolve(), 'mix_apply')
    results, failed = [], []
    for name, keys, want, seed, with_card in CASES:
        if a.case and name not in a.case:
            continue
        folder = a.out.resolve() / name
        want = dict(want, apply=apply)
        env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tests/seed_cells.mjs'), OM5_SEED=json.dumps(seed),
                   POST=str(ROOT / 'tests/mix_assert.mjs'), OM5_MIX_EXPECT=json.dumps(want))
        command = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()),
                   str(a.build.resolve() / 'decoded/0100.bin'), str(a.build.resolve() / 'decoded/0101.bin'),
                   str(folder / 'screens'), keys, '--ready'] + (['--card=' + str(card)] if with_card else [])
        run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
        log = run.stdout.decode('utf-8', errors='replace')
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'session.log').write_text(log, encoding='utf-8')
        ok = run.returncode == 0 and 'ASSERTIONS passed' in log
        got = [l for l in log.splitlines() if l.startswith('MIX')]
        results.append(dict(case=name, passed=ok, observed=got))
        print(f'{name}: {"passed" if ok else "FAILED"}' + ('' if ok else f' {got} (see {folder}/session.log)'), flush=True)
        if not ok:
            failed.append(name)
    (a.out / 'results.json').write_text(json.dumps(dict(emulator_only=True, camera_tested=False, cases=results), indent=2))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
