"""Build one offline, touch/keyboard shelf preview with the portable C renderer."""
import argparse
import base64
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SRC = ROOT / 'firmware/om5ii/cardblock/c/shelf'
BANK = ROOT / 'releases/v0.4.0-dev3/LOOKS.BIN'
# Earth, amber, lacquer and petrol inks. Binding to the record keeps a jacket
# stable across a reorder and gives different recipes with one name a chance
# to use different inks.
INKS = (0xa04b34, 0xae7734, 0x536f62, 0x8d544c, 0x536882, 0x6c617d, 0x92763c)


# Art direction for the ten bundled jackets. Custom recipes get a stable ink.
JACKETS = {'Ektar 100': 0xa43526, 'Portra 400': 0xa66e38, 'Portra 160': 0x937847,
           'Gold 200': 0xcc8e2a, 'Kodachrome64': 0x96512d, 'CineStill800': 0x476a75,
           'Velvia 50': 0x62694b, 'Provia 100F': 0x477765, 'Pro 400H': 0x607b69,
           'Superia 400': 0x506944}


def fixture(data):
    magic, size, crc, version, count = struct.unpack_from('<4sIIHH', data)
    if ((magic, version, size, crc) != (b'OM5F', 1, len(data), zlib.crc32(data[12:]))
            or not 1 <= count <= 10 or size != 32 + count * 80):
        raise ValueError('Invalid OM5F fixture')
    entries = []
    records = []
    for i in range(count):
        record = data[32+i*80:32+(i+1)*80]
        name = record[64:76].split(b'\0')[0].decode('ascii')
        if not name or any(not 32 <= ord(c) < 127 or c == '@' for c in name):
            raise ValueError('Invalid name in fixture')
        values = ','.join(str(v) for v in record[:64])
        records.append('    {{' + values + '},' + json.dumps(name) + '}')
        ink = JACKETS.get(name, INKS[zlib.crc32(record) % len(INKS)])
        entries.append(f'    {{{json.dumps(name)}, 0x{ink:06x}}}')
    body = 'static const struct shelf_record records[] = {\n' + ',\n'.join(records) + '\n};\n'
    return body + 'static const struct shelf_look library[] = {\n' + ',\n'.join(entries) + '\n};\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--zig', default='zig', help='Zig 0.13 with its bundled C compiler')
    parser.add_argument('--editors', action='store_true', help='Build the editor proof sheet instead')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder / 'fixture.h').write_text(fixture(BANK.read_bytes()))
        binary = folder / 'shelf.wasm'
        exports = ('paint', 'input', 'active_name', 'selected_name', 'picture_mode', 'screen')
        sources = [HERE / 'preview.c', SRC / 'shelf.c', SRC / 'draw.c', SRC / 'bank.c']
        includes = ['-include', HERE / 'imports.h']
        template = 'preview.html'
        if args.editors:
            exports = ('editor_data', 'editor_preview')
            includes = []
            sources = [HERE / 'editors.c']
            template = 'editors.html'
        subprocess.run([args.zig, 'cc', '-target', 'wasm32-freestanding', '-std=c99',
                        '-Wall', '-Wextra', '-Werror', '-Oz', '-nostdlib', '-Wl,--no-entry',
                        '-Wl,--export-memory', *includes,
                        *[f'-Wl,--export={e}' for e in exports], '-I', SRC, '-I', folder,
                        *sources, '-o', binary], check=True)
        wasm = base64.b64encode(binary.read_bytes()).decode('ascii')
    args.output.write_text((HERE / template).read_text().replace('@@WASM@@', wasm))


if __name__ == '__main__':
    main()
