#!/usr/bin/env python3
"""OM-Emu run of CADNNT's card (omkit3/pack-card.py --nnt, a release card): the files are read and pass their hashes on the
camera's CPU, the memory is there beside Studio, the pictures are drawn, and without an engine the test stops by itself.
OM-Emu has no image engine: whether the numbers are right only a camera can say.

    python3 omkit/emu/run_nnt.py --emu OM_EMU --img IMG_DIR --build BUILD --card CARD --stock FIRMWARE.BIN --out NEW_DIR

IMG_DIR is omkit/apply_loader.py's output, BUILD is omkit3/build.py's, CARD the unpacked card. The copy that runs has OMKit's
own change for emulators in CORE.BIN (tests/emu/emu.py, emu_flash_read): the flash read of the engine's safe program. And the
call to CPU 1, which OM-Emu does not run and stops at, answers "not posted"."""
import argparse
import importlib.util
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OMK_HOOK = '0x605af510'
KEYS = 'wait:4000 poke:608442e6=dff01c wait:10000 wait:10000 wait:10000 wait:12000'
# every one of these lines must be in CORE.LOG
LINES = ['CADNNT: the network\'s test starts 5 s after power-on, 2 runs of each', "'NN%d', ", 'CADNNT: NN%d: ',
         'CADNNT: finished: 0 of 3 networks right; stopped: the engine did not take the request']


def tool(repo):
    sys.path[:0] = [str(repo / 'tests/emu'), str(repo / 'tests'), str(repo / 'tools')]
    spec = importlib.util.spec_from_file_location('emu', repo / 'tests/emu/emu.py')
    m = importlib.util.module_from_spec(spec)
    sys.modules['emu'] = m
    spec.loader.exec_module(m)
    return m


def no_cpu1(core):
    """_drv_fw_cpu_call's firmware call -> mov 1,d0"""
    text = (core / 'core.map').read_text()
    base = int(re.search(r'^\.text\s+0x([0-9a-f]+)', text, re.M).group(1), 16)
    at = int(re.search(r'^\s+0x([0-9a-f]+)\s+_?drv_fw_cpu_call$', text, re.M).group(1), 16) - base
    body = bytearray((core / 'core.body').read_bytes())
    call = body.index(0xdd, at, at + 12)
    body[call:call + 7] = bytes([0x80, 1, *[0xcb] * 5])
    (core / 'core.body').write_bytes(body)


def run(a, repo, emu, first):
    """`first`: the network the test starts with, put in NN1's place"""
    out = a.out / f'nn{first}'
    card = out / 'card'
    shutil.copytree(a.card / 'OMKIT', card / 'OMKIT')
    files = card / 'OMKIT/CADNNT'
    for kind in ('DSP', 'NNT'):
        shutil.copyfile(a.card / f'OMKIT/CADNNT/NN{first}.{kind}', files / f'NN1.{kind}')
    core = out / 'core'
    core.mkdir()
    for n in ('core.map', 'core.body', 'CORE.BIN'):
        shutil.copyfile(repo / 'build' / n, core / n)
    if (core / 'CORE.BIN').read_bytes() != (card / 'OMKIT/CORE.BIN').read_bytes():
        sys.exit('the card is not of this build (a release card)')
    no_cpu1(core)
    emu.emu_flash_read(core)
    shutil.copyfile(core / 'CORE.BIN', card / 'OMKIT/CORE.BIN')
    ini = card / 'OMKIT/OMKIT.INI'
    text = ini.read_text(encoding='utf-8')
    if text.count('\nafter = 20') != 1 or text.count('\npasses = 20') != 1:
        sys.exit('the card has no [CADNNT] after = 20, passes = 20')
    ini.write_text(text.replace('\nafter = 20', '\nafter = 5').replace('\npasses = 20', '\npasses = 2'), encoding='utf-8')
    mod = str(HERE / 'nnt_safe.mjs')
    cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str((a.img / 'omkit_0100.bin').resolve()),
           str((a.img / 'stock_0101.bin').resolve()), str(out / 'steps'), KEYS, '--ready', '--card=' + str(card.resolve()),
           f'--loader={OMK_HOOK},0,0']
    env = dict(os.environ, OM_EMU_MODEL='E148', PRE=mod, POST=mod, OMK_START='1', SAFE_FILE=str(a.out.resolve() / 'safe.bin'))
    log = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1800).stdout.decode('utf-8', 'replace')
    (out / 'session.log').write_text(log, encoding='utf-8')
    missing = [w for w in (LINES[0], LINES[1] % first, LINES[2] % 1, LINES[3]) if w not in log]
    print(f'NN{first}: {"FAILED, not in the log: " + "; ".join(missing) if missing else "ok"}  ({out / "session.log"})', flush=True)
    return not missing


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ('--emu', '--img', '--build', '--card', '--stock', '--out'):
        ap.add_argument(o, type=Path, required=True)
    a = ap.parse_args()
    a.out.mkdir(parents=True)
    repo = (a.build / 'OMKit').resolve()
    emu = tool(repo)
    block = next(c['payload'] for c in emu.firmware_tool().parse_container(a.stock.read_bytes()) if c['kind'] == emu.SAFE_KIND)
    safe = block[emu.SAFE_AT:emu.SAFE_AT + emu.SAFE_LEN]
    if emu.zlib.crc32(safe) != emu.SAFE_CRC:
        sys.exit('the safe program is not in this firmware file')
    (a.out / 'safe.bin').write_bytes(safe)
    sys.exit(not all([run(a, repo, emu, n) for n in (1, 2, 3)]))


if __name__ == '__main__':
    main()
