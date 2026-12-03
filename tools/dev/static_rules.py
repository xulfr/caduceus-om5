#!/usr/bin/env python3
"""Static rules for a strict build of the base and its card file, from camera failures of this family that an emulator
does not show.

    python3 tools/oly_patch.py firmware/om5ii --stock STOCK.BIN --out BUILD --decoded
    python3 tools/mkcardblock.py --build BUILD
    python3 tools/dev/static_rules.py BUILD STOCK.BIN      (mn10300-elf-objdump and -nm on PATH)

1. No 0xfb-prefixed instruction in patch code, flashed or on the card (reported to misbehave on the OM-3;
   caduceus-ep7 FIRMWARE_GUIDE).
2. Every word / halfword data table of the patch is aligned (the camera faults on a misaligned access).
3. Every compressed stream of the rebuilt package passes tools/oly_compress.length_fault and keeps OM's packed
   length modulo 4096 (research/OM5II-STREAM-LENGTH-2026-11-15.md).
4. Every hook site (a code section of at most 16 bytes at a firmware address) writes bytes inside one 16-byte line,
   so a run-time install cannot leave half a jump in a stale instruction-cache line
   (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §2).
5. No card patch-table entry lies in a range stock itself writes or copies elsewhere: the SRAM copy
   0x616a3000..0x616a4800 (the sleep loop) and the two ranges OM-Emu's stock sessions store into; nor in a range the
   base writes (tools/mkcardblock.py also refuses that).
Not a camera test."""
import json, re, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import oly_compress as oc
from oly_container import parse
from oly_resource import alias_images

TABLES = {'hue_lut': 2, 'light_lut': 2, 'rs_cp_table': 2, 'rs_mono_table': 2, 'rs_tone_ids': 2, 'rs_stock': 2,
          'fl_cells': 2, 'fl_ids': 2, 'text_style': 4, 'ext_halfpress': 4, 'sharp_values': 2,
          'cb_entries': 4}   # cb_entries: the card block's entry table (cb_find reads words)
# text_hue, text_lightness and text_saturation moved to the card block (cardblock/rgb_ui.s) in dev12.
DATA = re.compile(r'<(fl_lo|fl_wbm|fl_path|fl_mode|wb_modes|wb_mono_map|sector_of_record|hue_lut|light_lut|rs_\w+|'
                  r'fl_cells|fl_ids|text_\w+|gtab_\w+|ext_halfpress|refresh_cases|sharp_values|\.data.*)>')


# Rule 5: stock's own writes and copies (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §2; the store ranges are every
# image store of the stock sessions of run_emulator / run_loader, 2026-12-03)
STOCK_WRITTEN = ((0x616a3000, 0x616a4800, 'the SRAM copy of the sleep loop'),
                 (0x61110d0c, 0x61110d18, 'stock stores (OM-Emu)'), (0x61111114, 0x61111120, 'stock stores (OM-Emu)'))
UNITS = ('base', 'card')


def main():
    build, stock = Path(sys.argv[1]), Path(sys.argv[2]).read_bytes()
    bad, hooks, seen = [], [], set()
    for unit in UNITS:
        elf = build / 'assembly' / unit / 'patch.elf'
        if not elf.is_file():
            sys.exit(f'{elf} missing (the card: tools/mkcardblock.py --build {build})')
        in_data = False
        for line in subprocess.check_output(['mn10300-elf-objdump', '-d', str(elf)], text=True).splitlines():
            if line.endswith('>:'):
                in_data = bool(DATA.search(line))
            elif not in_data and re.match(r'\s*[0-9a-f]+:\tfb ', line):
                bad.append(f'{unit}: 0xfb opcode: {line.strip()}')
        for line in subprocess.check_output(['mn10300-elf-nm', '-n', str(elf)], text=True).splitlines():
            address, _, name = line.split()[:3]
            if name in TABLES and (unit, name) not in seen:
                seen.add((unit, name))
                if int(address, 16) % TABLES[name]:
                    bad.append(f'{unit}: {name} at {address} is not {TABLES[name]}-byte aligned')
        lines = subprocess.check_output(['mn10300-elf-objdump', '-h', str(elf)], text=True).splitlines()
        for line, flags in zip(lines, lines[1:]):
            f = line.split()
            if len(f) >= 7 and f[0].isdigit() and 'CODE' in flags:
                name, size, vma = f[1], int(f[2], 16), int(f[3], 16)
                if 0 < size <= 16 and 0x60021020 <= vma < 0x617e1020:
                    hooks.append(name)
                    if vma // 16 != (vma + size - 1) // 16:
                        bad.append(f'{unit}: hook {name} at {vma:#x} ({size} bytes) crosses a 16-byte line')
    missing = set(TABLES) - {n for _, n in seen}
    if missing:
        bad.append(f'tables not found: {sorted(missing)}')
    if not hooks:
        bad.append('no hook sites found')
    card = json.loads((build / 'card.json').read_text())
    for e in card['entries']:
        lo = int(e['address'], 16)
        for slo, shi, what in STOCK_WRITTEN:
            if lo < shi and slo < lo + e['bytes']:
                bad.append(f'card entry {e["name"]} at {e["address"]} lies in {what}')
    blocks = {b.kind: b for b in parse(stock)}
    spec = json.loads((ROOT / 'firmware/om5ii/patch.json').read_text())
    main_stored = oc.repack_image(blocks[0x100].payload, (build / 'decoded/0100.bin').read_bytes(), split=True,
                                  literal_limit=0, stream_length=spec['components']['0x100'].get('stream_length'))
    for (at, new), (_, old) in zip(oc.stream_lengths(main_stored), oc.stream_lengths(blocks[0x100].payload)):
        if oc.length_fault(new) or new % 4096 != old % 4096:
            bad.append(f'main stream at {at:#x}: {new} bytes ({oc.length_fault(new) or "page offset differs from stock"})')
    for at, new in oc.stream_lengths((build / 'decoded/0101.bin').read_bytes()):
        if oc.length_fault(new):
            bad.append(f'resource stream at {at:#x}: {oc.length_fault(new)}')
    print('\n'.join(bad) if bad else f'STATIC RULES passed: no 0xfb opcode, {len(TABLES)} tables aligned, stream lengths safe, '
          f'{len(hooks)} hook sites each in one 16-byte line, '
          f'{len(card["entries"])} card entries clear of stock-written ranges')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
