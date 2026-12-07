#!/usr/bin/env python3
"""The flashed card loader and its patch engine (firmware/om5ii/loader.s, card format 2): OM-Emu regressions.

    python tools/archive/card-only-loader/run_loader.py --emu OM_EMU_DIR --stock E148.BIN --out generated/loader [--case NAME]

Without --build the image under test is **stock E148 1.1 plus the loader alone** (base.ld's places, the engine moved
to section 10's stock filler so stock's own 111 table stays intact), and every card carries a data-only table: OM's
nine Picture Mode timeouts (firmware/om5ii/pm_timeout.py, 8 s -> 30 s) and a test body whose init / start leave a mark.

OM-Emu does not run FastEndCb: loader_pre.mjs (beside this file) starts the task as the hook does. loader_assert.mjs reads
the loader's step word, the install marker, every table address and the body's marks. Every session runs with
sess.mjs --watch: a store into the loaded image is accepted only if a stock session with the same keys makes it too,
or if it is the engine's (PC inside base.ld's .engine) through the uncached view at a table address.
Emulator only: caches, DbgSup, CPUs 1 / 2 and FastEndCb's timing are camera-only."""
import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'firmware/om5ii'))
import mkcardblock as mc  # noqa: E402
import patch  # noqa: E402
import pm_timeout  # noqa: E402

BASE = 0x60021020
TEST_BASE_ID = 0x5e570001
ENGINE_TEST_AT = 0x6169c820            # section 10's stock filler (dev14's ext10 room): reached only after loaded_bits
CTX_RET = 0x60035ae3                   # every switched-out task's saved sp + 16 (OMKit kernel.c): a hook entry just
                                       # before it is always "busy"
UNC = 0x40000000

BODY = '''
 .section .text
 .global init
 .global start
init:
 movm [d2,d3,a2,a3],(sp)
 mov 0x54494e49,d0
 mov d0,(0xa377ff14)
 mov INIT_RET,d0
 ret [d2,d3,a2,a3],16
start:
 movm [d2,d3,a2,a3],(sp)
 mov 0x54525453,d0
 mov d0,(0xa377ff10)
 clr d0
 ret [d2,d3,a2,a3],16
'''


def tool(name):
    return mc.tool(name)


def nm(elf):
    return {k: v[0] for k, v in mc.symbols(elf).items()}


def test_base(stock_main, tmp):
    """Stock + the loader at base.ld's places (the engine in section 10's filler) -> (image, symbols)."""
    ld = (ROOT / 'firmware/om5ii/base.ld').read_text().replace('.engine 0x604ef064', f'.engine {ENGINE_TEST_AT:#x}')
    ld = ld.replace('ASSERT(ADDR(.engine) + SIZEOF(.engine) <= 0x604ef520', 'ASSERT(ADDR(.engine) + SIZEOF(.engine) <= 0x6169d000')
    (tmp / 'base.ld').write_text(ld)
    (tmp / 'base_id.s').write_text(f'.global BASE_ID\n.set BASE_ID, {TEST_BASE_ID:#x}\n')
    objs = []
    for src in (ROOT / 'firmware/om5ii/loader.s', tmp / 'base_id.s'):
        obj = tmp / (src.stem + '.o')
        subprocess.run([tool('as'), '-o', str(obj), str(src)], check=True)
        objs.append(str(obj))
    elf = tmp / 'base.elf'
    subprocess.run([tool('ld'), '--no-relax', '-T', str(tmp / 'base.ld'), '-o', str(elf), *objs], check=True)
    image = bytearray(stock_main)
    for name in ('bg_site', 'loader', 'engine'):
        out = tmp / (name + '.bin')
        subprocess.run([tool('objcopy'), '-O', 'binary', '--only-section=.' + name, str(elf), str(out)], check=True)
        data = out.read_bytes()
        addr = int(subprocess.run([tool('objdump'), '-h', str(elf)], capture_output=True, text=True, check=True)
                   .stdout.split('.' + name + ' ')[1].split()[2], 16)
        if name != 'bg_site':
            assert set(stock_main[addr - BASE:addr - BASE + len(data)]) <= {0xff}, f'{name}: not stock filler'
        image[addr - BASE:addr - BASE + len(data)] = data
    return bytes(image), nm(elf), elf


def body(tmp, address, init_ret):
    (tmp / 'body.s').write_text(f'INIT_RET = {init_ret}\n' + BODY)
    (tmp / 'body.ld').write_text(f'SECTIONS {{ .text {address:#x} : {{ *(.text) }} }}\n')
    subprocess.run([tool('as'), '-o', str(tmp / 'body.o'), str(tmp / 'body.s')], check=True)
    subprocess.run([tool('ld'), '--no-relax', '-T', str(tmp / 'body.ld'), '-o', str(tmp / 'body.elf'),
                    str(tmp / 'body.o')], check=True)
    subprocess.run([tool('objcopy'), '-O', 'binary', '--only-section=.text', str(tmp / 'body.elf'),
                    str(tmp / 'body.bin')], check=True)
    data = (tmp / 'body.bin').read_bytes()
    data += bytes(-len(data) % 64)
    s = nm(tmp / 'body.elf')
    return data, s['init'], s['start']


def card(tmp, entries, base_id, init_ret=0):
    """A format-2 file whose body is linked where the loader will run it."""
    hlen = mc.F2_HDR + sum((8 + 2 * len(e[3]) + 3) // 4 * 4 for e in entries)
    hlen += -hlen % 64
    data, init, start = body(tmp, mc.F2_BUF_C + hlen, init_ret)
    out = mc.card2(entries, data, base_id=base_id, init=init, start=start, release='loader-test', build_id=1)
    assert mc.parse2(out)['body_address'] == mc.F2_BUF_C + hlen
    return out


def table_of(file):
    """The entries of a case's card file, or none when the file is absent or does not parse (nothing may be written)."""
    try:
        return mc.parse2(file)['entries'] if file is not None and len(file) <= mc.F2_MAX else []
    except (AssertionError, struct.error):
        return []


def stores(log):
    summary = [json.loads(line[5:]) for line in log.splitlines() if line.startswith('JSON ')]
    return dict(summary[-1]['image_stores']) if summary else None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--stock', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    out = a.out.resolve()
    stock_file = a.stock.read_bytes()
    blocks = {b.kind: b for b in patch.parse(stock_file)}
    stock_main = patch.expand_image(blocks[0x100].payload)
    (out / 'stock-0100.bin').write_bytes(stock_main)
    (out / 'stock-0101.bin').write_bytes(blocks[0x101].payload)
    tmp = Path(tempfile.mkdtemp(dir=out))
    image, syms, _ = test_base(stock_main, tmp)
    main_path = out / 'base-0100.bin'
    main_path.write_bytes(image)
    res_path = out / 'stock-0101.bin'
    engine = (syms['ldr2_lo'], syms['ldr2_hi'])
    start = f"{syms['ldr_start']:x}"

    st = lambda addr, n: stock_main[addr - BASE:addr - BASE + n]
    data = [(addr, mc.KIND_DATA, 0, st(addr, len(new)), new) for addr, new in pm_timeout.edits(stock_main).values()]
    busy_hook = (CTX_RET - 1, mc.KIND_HOOK, 0, st(CTX_RET - 1, 1), st(CTX_RET - 1, 1))
    good = card(tmp, data, TEST_BASE_ID)
    other_base = card(tmp, data, TEST_BASE_ID + 1)
    bad_crc = bytearray(good)
    bad_crc[-1] ^= 1
    refuses = card(tmp, data, TEST_BASE_ID, init_ret=1)
    busy = card(tmp, data + [busy_hook], TEST_BASE_ID)
    too_large = good + bytes(mc.F2_MAX + 1 - len(good))
    # ld_sites keeps at most LD_SITES (512) hook sites: 512 no-change one-byte hooks in section 10's filler (never run,
    # so never busy) install; one more is refused before init (card2 refuses it too, so the last entry is forged)
    filler = [ENGINE_TEST_AT + 0x800 + 16 * k for k in range(mc.HOOKS_MAX + 1)]
    assert all(st(addr, 1) == b'\xff' for addr in filler)
    hooks = [(addr, mc.KIND_HOOK, 0, b'\xff', b'\xff') for addr in filler]
    many = card(tmp, data + hooks[:-1], TEST_BASE_ID)
    too_many = bytearray(card(tmp, data + hooks[:-1] + [(filler[-1], mc.KIND_DATA, 0, b'\xff', b'\xff')], TEST_BASE_ID))
    last = mc.F2_HDR + sum((8 + 2 * len(e[3]) + 3) // 4 * 4 for e in data + hooks[:-1])
    assert struct.unpack_from('<I', too_many, last)[0] == filler[-1]
    too_many[last + 6] = mc.KIND_HOOK
    struct.pack_into('<I', too_many, 20, zlib.crc32(bytes(too_many[24:])))
    poke_at = data[0][0] + 1
    new = {addr: n.hex() for addr, _, _, _, n in data}
    old = {addr: s.hex() for addr, _, _, s, _ in data}
    poked = dict(old)
    poked[data[0][0]] = (st(data[0][0], 1) + b'\0\0').hex()

    W = 'wait:9000'
    cases = [
        # name, card file, extra files, env, keys, expected
        ('good', good, {}, {}, W, dict(diag=14, entries=new, inited=True, started=True)),
        ('no-card', good, {}, {'OM5_UNMOUNTED': '1'}, 'wait:12000', dict(diag=3, entries=old, inited=False)),
        ('no-file', None, {}, {}, W, dict(diag=5, entries=old, inited=False)),
        ('other-base', other_base, {}, {}, W, dict(diag=7, entries=old, inited=False)),
        ('bad-crc', bytes(bad_crc), {}, {}, W, dict(diag=9, entries=old, inited=False)),
        ('too-large', too_large, {}, {}, W, dict(diag=6, entries=old, inited=False)),
        ('stock-altered', good, {}, {'OM5_POKE': f'{poke_at + UNC:x}:0000'}, W,
         dict(diag=10, entries=poked, inited=False)),
        ('update-file', good, {'DCOLYMP/E1489999.BIN': b'not a firmware'}, {}, W, dict(diag=4, entries=old, inited=False)),
        ('late-mount', good, {}, {'OM5_LATE_MOUNT': '4000'}, W, dict(diag=14, entries=new, started=True)),
        ('crash-marker', good, {}, {'OM5_MARK': '1'}, W, dict(diag=2, entries=old, inited=False)),
        ('init-refuses', refuses, {}, {}, W, dict(diag=11, entries=old, inited=True, started=False)),
        ('busy', busy, {}, {}, 'wait:12000', dict(diag=12, entries=old, inited=True, started=False)),
        ('many-hooks', many, {}, {}, W, dict(diag=14, entries=new, inited=True, started=True)),
        ('too-many-hooks', bytes(too_many), {}, {}, W, dict(diag=10, entries=old, inited=False)),
        # No OK-held bypass (owner, 2026-12-03): OK held while the loader runs changes nothing
        ('ok-held', good, {}, {}, 'hold:ok:8000', dict(diag=14, entries=new, started=True)),
    ]
    baselines, results, failed = {}, [], []
    for name, file, extra, env_extra, keys, want in cases:
        if a.case and name not in a.case:
            continue
        folder = out / name
        cardir = folder / 'card'
        (cardir / 'OM5MOD').mkdir(parents=True)
        if file is not None:
            (cardir / 'OM5MOD' / 'CADUCEUS.BIN').write_bytes(file)
        for rel, blob in extra.items():
            (cardir / rel).parent.mkdir(parents=True, exist_ok=True)
            (cardir / rel).write_bytes(blob)
        expect = dict(want, entries=[[addr, hexs] for addr, hexs in want['entries'].items()])
        env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(Path(__file__).with_name('loader_pre.mjs')),
                   POST=str(Path(__file__).with_name('loader_assert.mjs')), OM5_LOADER_EXPECT=json.dumps(expect),
                   OM5_LDR_START=start, **env_extra)
        command = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str(main_path), str(res_path),
                   str(folder / 'screens'), keys, '--ready', '--watch', '--json', '--card=' + str(cardir)]
        mount = {k: v for k, v in env_extra.items() if k in ('OM5_UNMOUNTED', 'OM5_LATE_MOUNT')}
        bkey = (keys, tuple(sorted(mount.items())))
        if bkey not in baselines:      # stock, the same keys and card mounting, no loader: its own image stores
            benv = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(Path(__file__).with_name('loader_pre.mjs')), **mount)
            bcmd = command.copy()
            bcmd[3:6] = [str(out / 'stock-0100.bin'), str(res_path), str(out / ('stock-' + name))]
            run = subprocess.run(bcmd, env=benv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
            blog = run.stdout.decode('utf-8', errors='replace')
            (out / f'stock-{name}.log').write_text(blog)
            baselines[bkey] = stores(blog) or {}
        run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
        log = run.stdout.decode('utf-8', errors='replace')
        (folder / 'session.log').write_text(log, encoding='utf-8')
        problems = []
        if run.returncode or 'ASSERTIONS passed' not in log:
            problems.append('assertions: ' + next((l for l in log.splitlines() if 'loader:' in l or 'STOP' in l), 'no result'))
        seen = stores(log)
        if seen is None:
            problems.append('no image-store summary')
        else:
            table = table_of(file)
            tables = [(e['address'] + UNC, e['address'] + UNC + len(e['new'])) for e in table]
            for pair, count in seen.items():
                if count <= baselines[bkey].get(pair, 0):
                    continue
                pc, addr = (int(x, 16) for x in pair.split(' -> '))
                if engine[0] <= pc < engine[1] and any(lo <= addr < hi for lo, hi in tables):
                    continue
                problems.append(f'image store beyond stock: {pair} x{count}')
        ok = not problems
        results.append(dict(case=name, passed=ok, expected=want, problems=problems))
        print(f'{name}: {"passed" if ok else "FAILED " + "; ".join(problems[:4])}', flush=True)
        if not ok:
            failed.append(name)
    shutil.rmtree(tmp, ignore_errors=True)
    if not results:
        sys.exit('no matching case')
    (out / 'results.json').write_text(json.dumps(dict(emulator_only=True, camera_tested=False, cases=results),
                                                 indent=2, default=lambda b: b.hex()) + '\n')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
