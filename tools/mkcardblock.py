#!/usr/bin/env python3
"""Make OM5MOD/CADUCEUS.BIN, the card file (format 2), for one strict build of the flashed base.

    python3 tools/mkcardblock.py --build generated/strict [--release v0.4.0-dev1] [--build-id N] [--stage 1..3]

The base (firmware/om5ii/patch.json: FastEndCb's hook, the loader and its patch engine, the settings schema) is
built by tools/oly_patch.py into BUILD. This links every other source in one image (firmware/om5ii/card.ld: hsl.s,
films.s, boot.s, gpu.s, wb.s, cardblock/*.s) and writes, into BUILD:
  card/OM5MOD/CADUCEUS.BIN   the card file: header, patch table, body (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md
                             §4.3; the loader, firmware/om5ii/loader.s, reads it)
  assembly/card/patch.elf    its symbols (the emulator tests read them)
  card.json                  what went in
Each section the link puts at a main-image address becomes a table entry: kind hook for code, data otherwise, with
the bytes the base image holds there as its stock bytes (they must be E148 1.1's: no entry may touch a range the base
writes). patch.json's card_data_edits become data entries too. The body runs at a fixed address after a 4 KiB header.
The file names the base id of the base it was built for (BASE_ID), so the loader refuses it on any other base."""
import argparse
import hashlib
import json
import re
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'firmware/om5ii/cardblock'
MAGIC = 0x42444143                    # 'CADB'
BASE = 0x60021020                     # the expanded main image's address


def tool(name):
    path = shutil.which('mn10300-elf-' + name)
    if not path:
        sys.exit(f'mn10300-elf-{name} not found (see docs/OM5_PREALPHA.md for the assembler)')
    return path


def symbols(elf):
    out = {}
    for line in subprocess.run([tool('nm'), str(elf)], capture_output=True, text=True, check=True).stdout.splitlines():
        parts = line.split()
        if len(parts) == 3:
            out[parts[2]] = (int(parts[0], 16), parts[1])
    return out


def absolute_targets(source):
    """Calls, jumps and branches in a block source to a symbol the file sets with `=` to a main-image address. GAS
    assembles such a call's displacement as the address itself (no PC-relative fix-up), so the block would jump
    to garbage; found on the OM-Emu bench of the GPU wheel (2026-11-29). Firmware entries come from card.ld."""
    text = source.read_text()
    equates = {m.group(1) for m in re.finditer(r'^\s*(\w+)\s*=\s*(0x[0-9a-fA-F]+)', text, re.M)
               if BASE <= int(m.group(2), 16) < 0x617e1020}
    return [f'{source.name}:{n}: {line.strip()}' for n, line in enumerate(text.splitlines(), 1)
            if (m := re.match(r'\s*(?:call|calls|jmp|b[a-z]+|l[a-z]+)\s+(\w+)', line)) and m.group(1) in equates]


# ---- Card format 2 (the card-only loader, firmware/om5ii/loader.s; research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §4.3)
F2_ABI, F2_HDR, F2_BUF_C, F2_MAX = 2, 64, 0x63600000, 0x80000
PROT_END = 0x60cbe800     # loader.s LD_PROT_END: below, written uncached; from here on, cached and cleaned
IMG_LO, IMG_HI = 0x60021020, 0x617e1020
KIND_DATA, KIND_HOOK = 0, 1
HOOKS_MAX = 512                       # loader.s LD_SITES: ld_sites refuses a table with more hooks (step 10)
FLAG_CPU1 = 1                         # a site that CPU 1 runs (c3d_hook); informational, the loader treats it alike


def card2(entries, body, *, base_id, init, start, release='', build_id=0, align=64):
    """Format 2: a 64-byte header, the patch table, padding to `align`, then the body (linked at F2_BUF_C + the
    header's length). entries: [(address, kind, flags, stock bytes, new bytes)], data entries first is not required
    (the loader writes all data entries, then all hooks). Returns the file's bytes."""
    table = b''
    for address, kind, flags, stock, new in entries:
        assert len(stock) == len(new) and 1 <= len(new) <= 255, hex(address)
        assert IMG_LO <= address and address + len(new) <= IMG_HI, hex(address)
        assert kind in (KIND_DATA, KIND_HOOK)
        if kind == KIND_HOOK:
            assert address // 16 == (address + len(new) - 1) // 16, f'hook {address:#x} crosses a 16-byte line'
        assert (address < PROT_END) == (address + len(new) <= PROT_END), \
            f'{address:#x} crosses the end of the protected range (the loader picks its view from the start)'
        row = struct.pack('<IHBB', address, len(new), kind, flags) + bytes(stock) + bytes(new)
        table += row + bytes(-len(row) % 4)
    assert sum(kind == KIND_HOOK for _, kind, *_ in entries) <= HOOKS_MAX, f'more than {HOOKS_MAX} hooks'
    hlen = F2_HDR + len(table)
    hlen += -hlen % align
    body_addr = F2_BUF_C + hlen
    assert body_addr <= init < body_addr + len(body) and body_addr <= start < body_addr + len(body)
    rel = release.encode('ascii')[:16].ljust(16, b'\0')
    tail = struct.pack('<IIII', body_addr, init, start, len(entries)) + rel + struct.pack('<II', build_id, 0)
    head = struct.pack('<IIIII', MAGIC, F2_ABI, base_id, hlen, len(body))
    data = bytearray(head + struct.pack('<I', 0) + tail + table)
    data += bytes(hlen - len(data))
    data += body
    assert len(data) <= F2_MAX, f'{len(data)} bytes; the loader reads at most {F2_MAX}'
    struct.pack_into('<I', data, 20, zlib.crc32(bytes(data[24:])))
    return bytes(data)


def parse2(data):
    """The fields of a format-2 file (for tests and tools), with the checks the loader makes on the file itself."""
    magic, abi, base_id, hlen, blen, crc, body_addr, init, start, count = struct.unpack_from('<10I', data)
    assert magic == MAGIC and abi == F2_ABI, 'not format 2'
    assert hlen % 64 == 0 and F2_HDR <= hlen <= len(data) and blen == len(data) - hlen
    assert crc == zlib.crc32(data[24:]) and body_addr == F2_BUF_C + hlen
    entries, at = [], F2_HDR
    for _ in range(count):
        address, length, kind, flags = struct.unpack_from('<IHBB', data, at)
        stock, new = data[at + 8:at + 8 + length], data[at + 8 + length:at + 8 + 2 * length]
        entries.append(dict(address=address, kind=kind, flags=flags, stock=bytes(stock), new=bytes(new)))
        at += 8 + 2 * length
        at += -at % 4
    assert at <= hlen
    return dict(base_id=base_id, header_length=hlen, body_length=blen, body_address=body_addr, init=init,
                start=start, release=data[40:56].rstrip(b'\0').decode('ascii'),
                build_id=struct.unpack_from('<I', data, 56)[0], entries=entries, body=bytes(data[hlen:]))


SOURCES = ('hsl.s', 'films.s', 'boot.s', 'gpu.s', 'wb.s')
CARD_BODY, CARD_ALIGN = 0x63601000, 0x1000     # card.ld CARD_BODY: the buffer + a fixed 4 KiB header and table
CPU1_SITES = ('c3d_hook',)                     # run by CPU 1 (gpu.s): flagged, written alike
MAX_ENTRY = 255                                # the loader's limit for one entry; longer data is split


def sections(elf):
    """(name, address, size, is code) for every allocated section."""
    lines = subprocess.run([tool('objdump'), '-h', str(elf)], capture_output=True, text=True, check=True).stdout
    lines = lines.splitlines()
    out = []
    for line, flags in zip(lines, lines[1:]):
        f = line.split()
        if len(f) >= 7 and f[0].isdigit() and 'ALLOC' in flags:
            out.append((f[1].lstrip('.'), int(f[3], 16), int(f[2], 16), 'CODE' in flags))
    return out


# The camera stages (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §4.5): a staged card file carries only part of
# the table, for testing the loader on the camera step by step. Stage 1: the loader alone, an empty table and a stub
# body (init and start return at once: the read, the header checks and the two calls, nothing of Caduceus; the real
# body without its data entries traps in OM-Emu, it relies on them); 2: the real body and the data entries; 3: those
# plus the UI hooks; 4 (the full file): also the image-path hooks (IMAGE_SITES: the half-press arm, the stills' tint
# / gamma / saturation / mix stages and the Color Creator renderer on CPU 1).
IMAGE_SITES = ('arm_hook', 'st_hook', 'gs_hook', 'builder_hook', 'mix_hook', 'c3d_hook')
STAGES = (1, 2, 3, 4)


# Stage 1's body: init (offset 0) and start (offset 4) each `movm [d2,d3,a2,a3],(sp); clr d0; ret
# [d2,d3,a2,a3],16` (reached by `calls`, as the loader enters them; init's 0 = accepted). Padded to 64 bytes.
STUB = ((bytes.fromhex('cff000dff010') + b'\xcb\xcb') * 2).ljust(64, b'\xcb')     # cb: nop
STUB_START = 8


def staged(name, kind, stage):
    if stage == 1:
        return False
    if stage == 2:
        return kind == KIND_DATA
    if stage == 3:
        return kind == KIND_DATA or name.split('+')[0] not in IMAGE_SITES
    return True


# Diagnostic stages after the camera's stage-2 restart (owner, 2026-12-03), with stage 1's stub body. '2b': stage 2's
# data entries, each writing back its stock bytes (the lock, the uncached writes and the data-cache drop over the same
# lines, nothing changed). '2c': only the data entries that hold no address in the card body and do not need one
# (BODY_FREE). The first '2a' (every entry as written, with the stub body) was invalid: 22 entries are pointers into
# the body, which the stub replaces, so the firmware's first call through one fails.
DIAG_STAGES = ('2b', '2c', '2g', '2h', '2i', '2j', '2k', '2m', '2n', '2r', '2s', '2t', '2u', '2v', '2w', '2x')
# After 2g restarted too (owner, 2026-12-03): '2i' is 2g's no-change writes only above DbgSup's write-protected range
# (0x60000200..0x60cbe7ff, research note §2), '2j' only inside it (refresh_cases, cp_button_items, cp_nd_descriptors).
PROTECTED_END = PROT_END
# After 2j looped on its second start and stage 1 started cleanly five times (owner, 2026-12-03): one write is enough.
# OMKit writes the same way (lock, check, uncached bytes, byte 0 last: drv.c drv_code_jump), so test where and when:
# '2m': 2k's kind of no-change write at OMKit's camera-verified site 0x602d7964 (cf 80 f8 fe fc), at the usual time;
# '2n': 2k's no-change byte (pm_act_ptr) 15 s later: DELAY_STUB's init sleeps 15 s (dly_tsk) before the loader writes
# (assembled at the body address 0x63601000: init at +0, start at +0x18; any header of 4 KiB puts it there).
OMKIT_SITE = (0x602d7964, bytes.fromhex('cf80f8fefc'))
DELAY_STUB = bytes.fromhex('cff0f8fef82c983add230aa5fc8008f8fe0800dff0100000cff000dff0100000').ljust(64, b'\xcb')
DELAY_START = 0x18
# '2r' (after 2m looped too): 2k's no-change byte, with a body whose init first appends the previous start's crash
# record to C:\\OM5MOD\\CRASH.TXT: the loader's last step word and OM's NMI record of CPUs 0..2 (0x62ad5580 + 0x40 n:
# task, sp, psw, pc, cause, ..., registers; OMKit drv.c drv_crash_read). Source: tools/archive/card-only-loader/bodies/diag2r_body.s, assembled at
# 0x63601000 (fopen 0x606aa3bd, fwrite 0x606aa444, fclose 0x606aa3c6); init at +0, start at +0x1b4.
CRASH_STUB = bytes.fromhex('cff0f8fef0fcde000069a38044f05249fca508ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f05249800df05249800af05249fcdf8055ada20c8043f052498c2830f052498a108020f052497784f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f05249532affc805cc65ff800df05249800af052494caf03c805cc46fff1dafcc20000975cfcdcba116063fcddce116063dd35920afd0004b000c81c93fcdc000069a38001899ddda6920afdf0189cdd20920afdb010f8fe1000dff010cff000dff010433a5c4f4d354d4f445c43524153482e54585400616200000000')
CRASH_STUB += b'\xcb' * (-len(CRASH_STUB) % 64)
CRASH_START = 0x1b4
# '2s' (no card file and stage 1 stay responsive with use; every file with one write hangs or restarts): an empty
# table, and an init that makes 2k's write itself, OMKit's way (drv_code_jump: f_lock, check, uncached byte, f_unlock)
# from card code in the DRAM gap instead of the flashed engine. Source: tools/archive/card-only-loader/bodies/diag2s_body.s; start at +0x30.
OMK_STUB = bytes.fromhex('cff0f8fef000dd3fd6a6fc80084204fcdc104423a1f040a018c904f0505804dd6fd6a6fc8008f8fe1000dff010000000cff000dff0100000')
OMK_STUB += b'\xcb' * (-len(OMK_STUB) % 64)
OMK_START = 0x30
# '2t' (2s ran healthy three times, owner 2026-12-03, but nothing recorded whether its compare matched): 2s's init
# unchanged under the lock, then, after f_unlock returns, one line appended to C:\\OM5MOD\\DIAG2T.TXT:
# "P<previous start's loader step word> B<byte read> S|X" (S stored, X mismatched); start appends "T".
# Source: tools/archive/card-only-loader/bodies/diag2t_body.s, assembled at 0x63601000; start at +0x154.
LOG_STUB = bytes.fromhex('cff0f8fef000dd3fd6a6fc80084204fcdc104423a1f0408558a018c906f05085534208460c5804dd67d6a6fc8008fcde000069a38050f05249fca508ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f052498042f05249590884f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249580cf05249800df05249800af05249f1dafcc20000975cfcdc96116063fcddab116063dd96920afd0004b000c81c93fcdc000069a38001899ddd07930afdf0189cdd81920afdb010f8fe1000dff01000cff0f8fef08a03fcdc96116063fcddab116063dd56920afd0004b000c81c93fcdc931160638001899dddc7920afdf0189cdd41920afdb010f8fe1000dff010540d0a433a5c4f4d354d4f445c4449414732542e545854006162000000')
LOG_STUB += b'\xcb' * (-len(LOG_STUB) % 64)
LOG_START = 0x154
# '2k': one no-change byte, as a hook entry, above the protected range (pm_act_ptr's first byte): the shortest scan
# under the lock (ld_busy walks every saved stack's 512 bytes against every entry) and one uncached write.
# '2g': the same no-change writes as '2b', each cut at 16-byte lines and marked as hooks, so the loader makes no
# data-cache call (pass 2 drops only data entries' lines): the uncached writes alone. '2h': one no-change data entry
# (refresh_cases' first byte, in write-protected section 2, never written by the firmware): one data-cache call alone.
BODY_FREE = ('cp_button_items', 'cp_nd_descriptors', 'cp_button_page', 'profile_side_value',
             'profile_side_icon_value', 'profile_side_label', 'profile_side_label_top', 'profile_side_icon',
             'shooting_nd32_bitmap', 'shooting_nd64_bitmap') + tuple(f'pm_timeout_{k}' for k in range(9))


def body_refs(new):
    """Whether bytes hold a word inside the card buffer (either view)."""
    return any(F2_BUF_C <= w < F2_BUF_C + F2_MAX or F2_BUF_C | 0x40000000 <= w < (F2_BUF_C | 0x40000000) + F2_MAX
               for w in (struct.unpack_from('<I', new, k)[0] for k in range(len(new) - 3)))


# After the lock fix (ld_busy reads a cached copy of the sites; the loader times every install, LD_T0_U..LD_TRY_U, the
# probe base's words): timed files for the normal base, with the probe's logger body (tools/archive/card-only-loader/bodies/probe_body.s: one
# PROBE.TXT line per start, "P<step> W T<t0> <t1> R<attempts left>"). '2w': 2k's one no-change entry (pm_act_ptr's
# first byte), the camera's first check of the fix. '2x': every entry of the full card, each writing back its whole
# stock bytes, hooks included: the full table's lock time and scan, with nothing changed.
def diag_file(data, names, stage):
    p = parse2(data)
    keep = []
    for e, n in zip(p['entries'], names):
        if stage == '2x':
            keep.append((e['address'], e['kind'], e['flags'], e['stock'], e['stock']))
            continue
        if not staged(n, e['kind'], 2):
            continue
        if stage == '2b':
            keep.append((e['address'], e['kind'], e['flags'], e['stock'], e['stock']))
        elif stage in ('2g', '2i', '2j'):
            if stage == '2i' and e['address'] < PROTECTED_END or stage == '2j' and e['address'] >= PROTECTED_END:
                continue
            at, end = e['address'], e['address'] + len(e['stock'])
            while at < end:
                cut = min(end, (at // 16 + 1) * 16)
                chunk = e['stock'][at - e['address']:cut - e['address']]
                keep.append((at, KIND_HOOK, e['flags'], chunk, chunk))
                at = cut
        elif stage in ('2m', '2s', '2t', '2u', '2v'):
            continue
        elif stage in ('2k', '2n', '2r', '2w'):
            if n == 'pm_act_ptr':
                keep.append((e['address'], KIND_HOOK, e['flags'], e['stock'][:1], e['stock'][:1]))
        elif stage == '2h':
            if n == 'refresh_cases':
                keep.append((e['address'], KIND_DATA, e['flags'], e['stock'][:1], e['stock'][:1]))
        elif n.split('+')[0] in BODY_FREE:
            assert not body_refs(e['new']), n
            keep.append((e['address'], e['kind'], e['flags'], e['stock'], e['new']))
    if stage == '2m':
        keep = [(OMKIT_SITE[0], KIND_HOOK, 0, OMKIT_SITE[1], OMKIT_SITE[1])]
    body, start = {'2n': (DELAY_STUB, DELAY_START), '2r': (CRASH_STUB, CRASH_START), '2s': (OMK_STUB, OMK_START),
                   '2t': (LOG_STUB, LOG_START), '2u': (SPIN_STUB, SPIN_START),
                   '2v': (SPIN_NOSTORE_STUB, SPIN_START), '2w': (PROBE_STUB, PROBE_START),
                   '2x': (PROBE_STUB, PROBE_START)}.get(stage, (STUB, STUB_START))
    assert p['body_address'] == CARD_BODY
    return card2(keep, body, base_id=p['base_id'], init=p['body_address'], start=p['body_address'] + start,
                 release=p['release'], build_id=p['build_id'], align=p['header_length'])


# The probe base (tools/archive/card-only-loader/om5ii-probe: loader.s with LD_PROBE; a camera diagnostic, never a release). Its id is not a
# hash, so it refuses ordinary card files and the ordinary base refuses these. Its loader times the lock's last attempt
# and skips the image store of an entry flagged PR_DRY. After diag2t (owner, 2026-12-03: four starts, each "B18 S" then
# "T", the camera healthy), these hold 2k's one entry (pm_act_ptr's first byte, no change): 'dry' traverses it without
# the store, 'write' stores it. Body: tools/archive/card-only-loader/bodies/probe_body.s, assembled at 0x63601000; start at +0x20.
PROBE_BASE_ID = 0x50524f42
PR_DRY = 0x80
PROBE_STUB = bytes.fromhex('cff0f8fef000fc8120ff77a3fc8124ff77a3fc8128ff77a3f8fe1000dff01000cff0f8fef0fcde000069a38050f05249fca508ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249fca8470060a3f8e0808557a000c8048544f056498020f052498054f05249fca520ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249fca524ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f052498052f05249fca528ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f05249800df05249800af05249f1dafcc20000975cfcdc04136063fcdd18136063dde5900afd0004b000c81c93fcdc000069a38001899ddd56910afdf0189cddd0900afdb010f8fe1000dff010433a5c4f4d354d4f445c50524f42452e5458540061620000')
PROBE_STUB += b'\xcb' * (-len(PROBE_STUB) % 64)
PROBE_START = 0x20


def probe_file(data, names, dry):
    """The probe base's card file: 2k's one no-change entry, flagged PR_DRY when `dry`, with the probe logger body."""
    p = parse2(data)
    keep = [(e['address'], KIND_HOOK, e['flags'] | (PR_DRY if dry else 0), e['stock'][:1], e['stock'][:1])
            for e, n in zip(p['entries'], names) if n == 'pm_act_ptr']
    assert len(keep) == 1 and p['body_address'] == CARD_BODY
    return card2(keep, PROBE_STUB, base_id=PROBE_BASE_ID, init=CARD_BODY, start=CARD_BODY + PROBE_START,
                 release=p['release'], build_id=p['build_id'], align=p['header_length'])


# After probe-dry (one start, healthy) and probe-write (froze; rows written, so start was reached), with the engine's lock
# held about 14 ms in both (owner, 2026-12-03): 'spin' is 2t's card store made inside a lock held as long (an empty
# table, so the engine writes nothing). Body: tools/archive/card-only-loader/bodies/probe_spin_body.s, assembled at 0x63601000; start at +0x2b4.
SPIN_STUB = bytes.fromhex('cff0f8fef000dd3fd6a6fc80084204fca24c019098fca44c019098f1d9f101fce1ffffff3ffac94c36c4ecfcdc104423a1f0408558a018c906f05085534208460cfca34c0190985804dd45d6a6fc8008f1dbfcde000069a38050f05249fca508ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249804cf052498020f052498042f05249590884f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249580cf052498020f052498054f052498d84f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249f1dd84f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f05249800df05249800af05249f1dafcc20000975cfcdcf6126063fcdd0a136063dd36910afd0004b000c81c93fcdc000069a38001899ddda7910afdf0189cdd21910afdb010f8fe1000dff01000cff0f8fef08a03fcdcf6126063fcdd0a136063ddf6900afd0004b000c81c93fcdcf31260638001899ddd67910afdf0189cdde1900afdb010f8fe1000dff010450d0a433a5c4f4d354d4f445c50524f42452e54585400616200000000')
SPIN_STUB += b'\xcb' * (-len(SPIN_STUB) % 64)
SPIN_START = 0x2b4
# The same body assembled with --defsym NOSTORE=1: the lock, spin, read and compare, no store ("N").
SPIN_NOSTORE_STUB = bytes.fromhex('cff0f8fef000dd3fd6a6fc80084204fca24c019098fca44c019098f1d9f101fce1ffffff3ffac94c36c4ecfcdc104423a1f0408558a018c904854e4208460cfca34c0190985804dd47d6a6fc8008f1dbfcde000069a38050f05249fca508ff77a384f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249804cf052498020f052498042f05249590884f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249580cf052498020f052498054f052498d84f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f052498020f05249f1dd84f8c41cf8e00fa00ac40428072830f0524984f8c418f8e00fa00ac40428072830f0524984f8c414f8e00fa00ac40428072830f0524984f8c410f8e00fa00ac40428072830f0524984f8c40cf8e00fa00ac40428072830f0524984f8c408f8e00fa00ac40428072830f0524984f8c404f8e00fa00ac40428072830f0524984f8c400f8e00fa00ac40428072830f05249800df05249800af05249f1dafcc20000975cfcdcf6126063fcdd0a136063dd38910afd0004b000c81c93fcdc000069a38001899ddda9910afdf0189cdd23910afdb010f8fe1000dff010000000cff0f8fef08a03fcdcf6126063fcdd0a136063ddf6900afd0004b000c81c93fcdcf31260638001899ddd67910afdf0189cdde1900afdb010f8fe1000dff010450d0a433a5c4f4d354d4f445c50524f42452e54585400616200000000')
SPIN_NOSTORE_STUB += b'\xcb' * (-len(SPIN_NOSTORE_STUB) % 64)
# On the dev1 base (owner reflashed it, 2026-12-03) the same bodies are diag2u (store) and diag2v (no store).


def probe_spin_file(data):
    """The probe base's card file with an empty table and the long-lock card store body."""
    p = parse2(data)
    assert p['body_address'] == CARD_BODY
    return card2([], SPIN_STUB, base_id=PROBE_BASE_ID, init=CARD_BODY, start=CARD_BODY + SPIN_START,
                 release=p['release'], build_id=p['build_id'], align=p['header_length'])


def stage_file(data, names, stage):
    """The camera-stage file `stage` (1..3) made from a full card file and its entries' names (card.json, in table
    order): the same header fields and body, only the table filtered. The header keeps its length, so the body stays
    at the address it was linked for."""
    p = parse2(data)
    assert len(names) == len(p['entries'])
    if stage == 1:
        body, init, start = STUB, p['body_address'], p['body_address'] + STUB_START
        return card2([], body, base_id=p['base_id'], init=init, start=start, release=p['release'],
                     build_id=p['build_id'], align=p['header_length'])
    keep = [(e['address'], e['kind'], e['flags'], e['stock'], e['new'])
            for e, n in zip(p['entries'], names) if staged(n, e['kind'], stage)]
    out = card2(keep, p['body'], base_id=p['base_id'], init=p['init'], start=p['start'], release=p['release'],
                build_id=p['build_id'], align=p['header_length'])
    assert parse2(out)['body_address'] == p['body_address']
    return out


def build(build_dir, release='', build_id=0):
    build_dir = Path(build_dir).resolve()
    spec = json.loads((ROOT / 'firmware/om5ii/patch.json').read_text())
    image = (build_dir / 'decoded/0100.bin').read_bytes()
    base = symbols(build_dir / 'assembly/base/patch.elf')
    base_ranges = [(int(r['address'], 16), int(r['address'], 16) + r['bytes'], r['name'])
                   for r in spec['ranges'] if 'address' in r]
    folder = build_dir / 'assembly/card'
    shutil.rmtree(folder, ignore_errors=True)       # made again (another release string)
    folder.mkdir(parents=True)
    objects = []
    sources = [ROOT / 'firmware/om5ii' / n for n in SOURCES] + sorted(SRC.glob('*.s'))
    for source in sources:
        bad = absolute_targets(source)
        if bad:
            sys.exit('a call / jump to an `=` firmware address (give it in card.ld): ' + '; '.join(bad[:8]))
        obj = folder / (('cb_' if source.parent == SRC else '') + source.stem + '.o')
        subprocess.run([tool('as'), '-o', str(obj), str(source)], check=True)
        objects.append(obj)
    elf = folder / 'patch.elf'
    subprocess.run([tool('ld'), '--no-relax', '--no-warn-rwx-segments', '--orphan-handling=error', '-T', str(ROOT / 'firmware/om5ii/card.ld'),
                    '-o', str(elf), *map(str, objects)], check=True)
    own = symbols(elf)
    entries, names = [], []

    def add(name, address, new, kind):
        stock = image[address - BASE:address - BASE + len(new)]
        for lo, hi, other in base_ranges:
            if address < hi and lo < address + len(new):
                sys.exit(f'{name} at {address:#x} overlaps the base\'s {other}')
        flags = FLAG_CPU1 if name in CPU1_SITES else 0
        for at in range(0, len(new), MAX_ENTRY):
            entries.append((address + at, kind, flags, stock[at:at + MAX_ENTRY], new[at:at + MAX_ENTRY]))
            names.append(name if len(new) <= MAX_ENTRY else f'{name}+{at}')

    body = None
    for name, address, size, code in sections(elf):
        if name == 'body':
            assert address == CARD_BODY, hex(address)
            target = folder / 'body.bin'
            subprocess.run([tool('objcopy'), '-O', 'binary', '--only-section=.body', str(elf), str(target)], check=True)
            body = target.read_bytes()
            continue
        if not (IMG_LO <= address and address + size <= IMG_HI) or not size:
            sys.exit(f'{name}: at {address:#x}, neither the body nor the main image')
        target = folder / (name + '.bytes')
        subprocess.run([tool('objcopy'), '-O', 'binary', '--only-section=.' + name, str(elf), str(target)], check=True)
        new = target.read_bytes()
        if code and len(new) > 16:
            sys.exit(f'{name}: a hook of {len(new)} bytes (a hook writes one jump or call, inside one 16-byte line)')
        add(name, address, new, KIND_HOOK if code else KIND_DATA)
    for edit in spec.get('card_data_edits', []):
        add(edit['name'], int(edit['address'], 16), bytes.fromhex(edit['after']), KIND_DATA)
    spans = sorted((e[0], e[0] + len(e[4]), n) for e, n in zip(entries, names))
    for (lo, hi, a), (lo2, hi2, b) in zip(spans, spans[1:]):
        if lo2 < hi:
            sys.exit(f'{a} and {b} overlap')
    # data entries first, then hooks (the loader writes them in two passes anyway)
    order = sorted(range(len(entries)), key=lambda k: (entries[k][1], entries[k][0]))
    entries, names = [entries[k] for k in order], [names[k] for k in order]
    data = card2(entries, body, base_id=base['BASE_ID'][0], init=own['card_init'][0], start=own['card_start'][0],
                 release=release, build_id=build_id, align=CARD_ALIGN)
    parsed = parse2(data)
    if parsed['body_address'] != CARD_BODY:
        sys.exit(f'the patch table needs {parsed["header_length"]} bytes; card.ld leaves {CARD_ALIGN}')
    out = build_dir / 'card/OM5MOD/CADUCEUS.BIN'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    report = dict(file=str(out.relative_to(build_dir)), bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                  base_id=f"{base['BASE_ID'][0]:#010x}", release=release, build_id=build_id, body=len(body),
                  entries=[dict(name=n, address=hex(e[0]), bytes=len(e[4]), kind=('data', 'hook')[e[1]])
                           for e, n in zip(entries, names)])
    (build_dir / 'card.json').write_text(json.dumps(report, indent=1) + '\n')
    return report


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build', type=Path, required=True, help='a strict build of the base (tools/oly_patch.py --decoded)')
    ap.add_argument('--release', default='', help='release string in the header (16 ASCII characters at most)')
    ap.add_argument('--build-id', type=int, default=0)
    ap.add_argument('--stage', type=int, choices=STAGES, default=4,
                    help='also write the camera-stage file N (1 empty table, 2 data, 3 + UI hooks; 4, the default, is '
                         'the full file) to BUILD/card-stageN/OM5MOD/CADUCEUS.BIN')
    a = ap.parse_args()
    r = build(a.build, a.release, a.build_id)
    if a.stage != 4:
        data = stage_file((a.build / r['file']).read_bytes(), [e['name'] for e in r['entries']], a.stage)
        out = a.build / f'card-stage{a.stage}/OM5MOD/CADUCEUS.BIN'
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(data)
        r = dict(r, file=str(out.relative_to(a.build)), stage=a.stage, bytes=len(data),
                 sha256=hashlib.sha256(data).hexdigest(), entries=[e for e in r['entries'] if staged(e['name'], ('data', 'hook').index(e['kind']), a.stage)])
    print(json.dumps({k: v for k, v in r.items() if k != 'entries'} | {'entries': len(r['entries'])}, indent=1))


if __name__ == '__main__':
    main()
