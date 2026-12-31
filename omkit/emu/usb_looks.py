#!/usr/bin/env python3
"""The other cameras' folders and a computer on the USB cable (D140, D141), in OM-Emu: the debug camera card starts with or without an
OM-3 film file in OM3MOD, a computer has the card (USB Storage) and changes that folder, and the cable comes out with the
camera on. Checked: whose looks Studio has at the start, that the camera restarts when the file is another, gone or new and only
then, and that the camera left the file as it was. About a minute for the four.

  usb_looks.py --emu OM-EMU --build BUILD --out OUT [--case NAME ...]

OM-Emu's main, 7b8ada8 or later (--usb storage). The emulator is not the camera: no USB controller, no computer's cache."""
import argparse
import re
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import raw_edit

HERE = Path(__file__).resolve().parent
LOOKS, OWN = r'OM3MOD\\FILMS\.BIN: 20 looks from the OM-3', r'10 colour and 6 monochrome recipes, 0 missing from the file'
SAME = 'its OMKit files are the ones this run loaded'
AGAIN = r'replaced while this run went on \(C:\\OM3MOD\\FILMS\.BIN\): the camera restarts'
CASES = {   # there at the start; what the computer does ({a} the same file, {b} another); the log's lines, and one that must not be there
    'same': (True, ['usb:put:OM3MOD/FILMS.BIN={a}'], [LOOKS, SAME], AGAIN),
    'other': (True, ['usb:put:OM3MOD/FILMS.BIN={b}'], [LOOKS, AGAIN], SAME),
    'gone': (True, ['usb:rmtree:OM3MOD'], [LOOKS, AGAIN], SAME),
    'new': (False, ['usb:mkdir:OM3MOD', 'usb:put:OM3MOD/FILMS.BIN={a}'], [OWN, AGAIN], SAME),
}


def run(a, name):
    there, steps, want, never = CASES[name]
    out = a.out / name
    out.mkdir(parents=True)
    subprocess.run(['node', HERE / 'look_file.cjs', 'om3', out], check=True)
    same, other = out / 'FILMS.BIN', out / 'OTHER.BIN'
    data = same.read_bytes()
    other.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
    folder = Path(shutil.copytree(a.build / 'card-camera-debug', out / 'card'))
    if there:
        (folder / 'OM3MOD').mkdir()
        shutil.copy(same, folder / 'OM3MOD')
    card, log, back = out / 'card.omsd', out / 'CORE.LOG', out / 'BACK.BIN'
    subprocess.run(['node', 'emu/bin/card.mjs', 'new', card, '--model', 'E148'], cwd=a.emu, check=True, capture_output=True)
    (out / 'start.txt').write_text(raw_edit.START.replace(' ', '\n') + '\n')
    r = subprocess.run(
        ['node', 'emu/bin/session.mjs', '--model', 'E148', '--patch', a.build / 'OMKit/release/platforms/om5m2/fw1100/patch.json',
         '--card', card, '--card-dir', folder, '--nand', 'bin', '--mod-code', '0x6345a000-0x6375a000', '--usb', 'storage',
         '--out', out / 'session', '--card-get', f'OMKIT/LOG/CORE.LOG={log}', '--script', out / 'start.txt',
         'SET:82=0', 'wait:5000', *([f'card-get:OM3MOD/FILMS.BIN={back}'] if there else []), 'usb:plug', 'wait:2500',
         *(s.format(a=same, b=other) for s in steps), 'usb:eject', 'wait:500', 'usb:unplug', 'wait:6000'],
        cwd=a.emu, capture_output=True, text=True, timeout=600)
    (out / 'session.log').write_text(r.stdout + r.stderr)
    if r.returncode or not log.is_file():
        return name, ['the run stopped: ' + (r.stderr.strip() or r.stdout.strip())[-300:]]
    text = log.read_text(errors='replace')
    bad = [f'the log has no "{w}"' for w in want if not re.search(w, text)]
    if re.search(never, text):
        bad.append(f'the log has "{never}"')
    if there and back.read_bytes() != data:
        bad.append('the file in OM3MOD is not as it was')
    return name, bad


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for k in ('emu', 'build', 'out'):
        p.add_argument('--' + k, type=lambda v: Path(v).resolve(), required=True)
    p.add_argument('--case', action='append', choices=CASES)
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    failed = 0
    with ThreadPoolExecutor(4) as pool:
        for name, bad in pool.map(lambda n: run(a, n), a.case or CASES):
            failed += bool(bad)
            print(f'{name}: {"FAILED" if bad else "ok"}' + ''.join('\n    ' + b for b in bad), flush=True)
    raise SystemExit(1 if failed else 0)


if __name__ == '__main__':
    main()
