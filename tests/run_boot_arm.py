#!/usr/bin/env python3
"""Arming in the background after start-up (the card-only loader, loader.s, and the card's boot.s card_init /
card_start): emulator regressions on a strict build of the base and its card file.

OM-Emu does not run E148's FastEndCb, so tools/dev/sess.mjs starts the loader's task as the hook does, after the
section bits are published, and idles until it ends. Each case then idles or presses keys without a half-press first,
and tests/boot_arm_assert.mjs checks the loader's step word and the state block P: armed, the start-up refresh pending
until the first half-press, LOOKS.BIN read and the card block's entry table published in the background, and the
look button working before any half-press. Without an acceptable card file (none, made for another base, damaged, or
no medium) nothing of the card runs: stock + base, not armed. Emulator only: start-up timing, the real FastEndCb and
the card's speed are camera-only.

    python tests/run_boot_arm.py --emu OM_EMU_DIR --build generated/strict --out generated/boot-arm
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from card.mklooks import looks_bin
sys.path.insert(0, str(ROOT / 'tests'))
from card_block import card_file, card_stage  # noqa: E402

CP1 = 'ok ok ' + 'right ' * 8         # Picture Mode, Color Profile 1 highlighted (no half-press)
# (name, card file: 'good', None, 'other-base', 'bad-crc', 'stage1'..'stage3', card mounted, keys, expectation). diag: the loader's last
# step (loader.s: 14 done, 3 no medium, 5 no file, 7 another base, 9 CRC-32)
CASES = [
    ('bg-arms', 'good', True, 'wait:4000',
     dict(diag=14, armed=True, pend=1, films=1, count=4, slot0=None, block=1, table=True)),
    ('bg-look-without-halfpress', 'good', True, 'wait:4000 ' + CP1 + 'info', dict(armed=True, pend=1, films=1, slot0=0)),
    ('bg-then-halfpress', 'good', True, 'wait:4000 s1', dict(armed=True, pend=0, films=1, block=1, table=True)),
    # No acceptable card file: nothing of the card runs, the half-press arms nothing (no hook)
    ('no-card-file', None, True, 'wait:4000 s1', dict(diag=5, armed=False)),
    ('card-other-base', 'other-base', True, 'wait:4000 s1', dict(diag=7, armed=False)),
    ('card-bad-crc', 'bad-crc', True, 'wait:4000 s1', dict(diag=9, armed=False)),
    ('no-medium', 'good', False, 'wait:12000 s1', dict(diag=3, armed=False)),   # the loader waits 10 s for a medium
    # The camera-stage files (mkcardblock.stage_file): installed and armed like the full file, with part of the table
    # (stage 1: the loader alone, a stub body, nothing armed; 2 and 3 lack the half-press hook: the refresh stays pending)
    ('stage1-loader-only', 'stage1', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('stage2-data', 'stage2', True, 'wait:4000 s1', dict(diag=14, armed=True, pend=1, films=1, block=1, table=True)),
    ('stage3-ui-hooks', 'stage3', True, 'wait:4000 ' + CP1 + 'info s1',
     dict(diag=14, armed=True, pend=1, films=1, slot0=0)),
    # Diagnostic files (mkcardblock.diag_file), stage 1's stub body with stage 2's data entries that need no body (2c) or
    # all of them writing back the stock bytes (2b). Installed, nothing armed.
    ('diag2c-body-free-data', 'diag2c', True, 'wait:4000 s1 ' + CP1, dict(diag=14, armed=False)),
    ('diag2b-noop-writes', 'diag2b', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2g-writes-no-cache-call', 'diag2g', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2h-one-cache-call', 'diag2h', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2i-writes-unprotected', 'diag2i', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2j-writes-protected', 'diag2j', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2k-one-write', 'diag2k', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2m-omkit-site', 'diag2m', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2n-write-after-15s', 'diag2n', True, 'wait:20000 s1', dict(diag=14, armed=False)),
    ('diag2r-crash-record', 'diag2r', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    ('diag2s-omkit-write-from-card', 'diag2s', True, 'wait:4000 s1', dict(diag=14, armed=False)),
    # 2t: 2s plus its record. The emulator's previous step word is 0 (no earlier start); the byte matched and was stored
    # 2u / 2v: the card store inside a lock held 13.9 ms (as the engine's on the camera), and the same without the store
    ('diag2u-long-lock-card-store', 'diag2u', True, 'wait:4000 s1',
     dict(diag=14, armed=False, line_re=r'^P[0-9A-F]{8} L B18 S T[0-9A-F]{8} [0-9A-F]{8}$')),
    ('diag2v-long-lock-no-store', 'diag2v', True, 'wait:4000 s1',
     dict(diag=14, armed=False, line_re=r'^P[0-9A-F]{8} L B18 N T[0-9A-F]{8} [0-9A-F]{8}$')),
    ('diag2t-omkit-write-logged', 'diag2t', True, 'wait:4000 s1', dict(diag=14, armed=False, line='P00000000 B18 S')),
    # 2w / 2x: the fixed loader's lock timing logged by the probe's body (2k's entry; every entry, unchanged). The timing
    # words are set on every install; 250 attempts left: no task was found inside a site.
    ('diag2w-timed-one-write', 'diag2w', True, 'wait:4000 s1',
     dict(diag=14, armed=False, line_re=r'^P[0-9A-F]{8} W T[0-9A-F]{8} [0-9A-F]{8} R000000FA$',
          probe=dict(set=True, tries=250))),
    ('diag2x-timed-full-table-unchanged', 'diag2x', True, 'wait:4000 s1',
     dict(diag=14, armed=False, line_re=r'^P[0-9A-F]{8} W T[0-9A-F]{8} [0-9A-F]{8} R000000FA$',
          probe=dict(set=True, tries=250))),
]

# --probe: the probe base (tools/archive/card-only-loader/om5ii-probe, built with tools/oly_patch.py and tools/mkcardblock.py into --build)
# with its card files (mkcardblock.probe_file): 2k's no-change entry, dry (traversed, no store) or written; and, as a
# check of the flag, test-only files that change a spare byte (0x604ef400, the freed old 111 record table): dry
# leaves it, write changes it. OM-Emu's down-counter runs: t0 and t1 must be set.
SPARE = 0x604ef400
PROBE_LINE = r'^P[0-9A-F]{8} %s T[0-9A-F]{8} [0-9A-F]{8} R000000FA$'
PROBE_CASES = [
    ('probe-dry', 'probe-dry', True, 'wait:4000 s1', dict(diag=14, armed=False, line_re=PROBE_LINE % 'D',
                                                         probe=dict(set=True, tries=250))),
    ('probe-write', 'probe-write', True, 'wait:4000 s1', dict(diag=14, armed=False, line_re=PROBE_LINE % 'W',
                                                             probe=dict(set=True, tries=250))),
    ('probe-spin-card-store', 'probe-spin', True, 'wait:4000 s1',
     dict(diag=14, armed=False, line_re=r'^P[0-9A-F]{8} L B18 S T[0-9A-F]{8} [0-9A-F]{8}$')),
    ('probe-dry-spare-unchanged', 'probe-dry-spare', True, 'wait:4000', dict(diag=14, byte=[SPARE, None])),
    ('probe-write-spare-changed', 'probe-write-spare', True, 'wait:4000', dict(diag=14, byte=[SPARE, None])),
]


def probe_blocks(build):
    """The probe card files for a probe build (its own card file supplies the entry and header fields)."""
    import mkcardblock as m
    full = card_file(build).read_bytes()
    names = [e['name'] for e in json.loads((Path(build).resolve() / 'card.json').read_text())['entries']]
    blocks = {'probe-dry': m.probe_file(full, names, True), 'probe-write': m.probe_file(full, names, False),
              'probe-spin': m.probe_spin_file(full)}
    image = (Path(build) / 'decoded/0100.bin').read_bytes()
    old = image[SPARE - 0x60021020:][:1]
    new = bytes([old[0] ^ 0x5a])
    p = m.parse2(full)
    for k, flags in (('probe-dry-spare', m.PR_DRY), ('probe-write-spare', 0)):
        blocks[k] = m.card2([(SPARE, m.KIND_HOOK, flags, old, new)], m.PROBE_STUB, base_id=m.PROBE_BASE_ID,
                            init=m.CARD_BODY, start=m.CARD_BODY + m.PROBE_START, release=p['release'],
                            build_id=p['build_id'], align=p['header_length'])
    return blocks, old[0], new[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--case', action='append')
    ap.add_argument('--probe', action='store_true', help='the probe base and its cases (PROBE_CASES)')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    looks = looks_bin(json.loads((ROOT / 'tools/dev/films-test.json').read_text()))
    good = card_file(a.build).read_bytes()
    other = bytearray(good)
    other[8] ^= 0xff                  # the base id: as a card made for another base
    bad = bytearray(good)
    bad[-1] ^= 1                      # the file no longer matches its CRC-32
    blocks = {'good': good, None: None, 'other-base': bytes(other), 'bad-crc': bytes(bad)}
    blocks.update({f'stage{n}': card_stage(a.build, n) for n in (1, 2, 3)})
    blocks.update({f'diag{n}': card_stage(a.build, n) for n in ('2b', '2c', '2g', '2h', '2i', '2j', '2k', '2m', '2n', '2r', '2s', '2t', '2u', '2v', '2w', '2x')})
    cases = CASES
    if a.probe:
        sys.path.insert(0, str(ROOT / 'tools'))
        extra, old, new = probe_blocks(a.build)
        blocks.update(extra)
        cases = [(n, b, m, k, dict(w, byte=[w['byte'][0], old if 'dry' in n else new]) if 'byte' in w else w)
                 for n, b, m, k, w in PROBE_CASES]
    results, failed = [], []
    for name, block, mounted, keys, want in cases:
        if a.case and name not in a.case:
            continue
        folder = a.out.resolve() / name
        card = folder / 'card'
        (card / 'OM5MOD').mkdir(parents=True)
        (card / 'OM5MOD' / 'LOOKS.BIN').write_bytes(looks)
        data = blocks[block]
        if data is not None:
            (card / 'OM5MOD' / 'CADUCEUS.BIN').write_bytes(data)
        env = dict(os.environ, OM_EMU_MODEL='E148', POST=str(ROOT / 'tests/boot_arm_assert.mjs'),
                   OM5_BOOT_EXPECT=json.dumps(want), OM5_UNMOUNTED='0' if mounted else '1',
                   OM5_NO_CARD='1')      # only this folder's card file (or none)
        command = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()),
                   str(a.build.resolve() / 'decoded/0100.bin'), str(a.build.resolve() / 'decoded/0101.bin'),
                   str(folder / 'screens'), keys, '--ready', '--card=' + str(card)]
        run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
        log = run.stdout.decode('utf-8', errors='replace')
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'session.log').write_text(log, encoding='utf-8')
        got = [line[len('BOOT ARM '):] for line in log.splitlines() if line.startswith('BOOT ARM ')]
        ok = run.returncode == 0 and 'ASSERTIONS passed' in log and bool(got)
        results.append(dict(case=name, passed=ok, expected=want, observed=json.loads(got[-1]) if got else None))
        print(f'{name}: {"passed" if ok else "FAILED"}' + ('' if ok else f' {got[-1] if got else ""} (see {folder}/session.log)'), flush=True)
        if not ok:
            failed.append(name)
    (a.out / 'results.json').write_text(json.dumps(dict(emulator_only=True, camera_tested=False, cases=results), indent=2))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
