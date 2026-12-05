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
        entries.append(f'    {{{json.dumps(name)}, 0}}')
    body = 'static const struct shelf_record records[] = {\n' + ',\n'.join(records) + '\n};\n'
    return body + 'static struct shelf_look library[] = {\n' + ',\n'.join(entries) + '\n};\n'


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
        exports = ('paint', 'input', 'active_name', 'selected_name', 'picture_mode', 'screen',
                   'pm_input', 'end_visit', 'visit_token', 'leave', 'fail_next_apply', 'apply_failed', 'recipe',
                   'mark_modified', 'editor_settings', 'render_profile')
        sources = [HERE / 'preview.c', HERE / 'visit.c', SRC / 'shelf.c', SRC / 'draw.c', SRC / 'bank.c',
                   HERE / 'editors.c', SRC / 'editor.c']
        template = 'preview.html'
        if args.editors:
            exports = ('editor_preview',)
            sources = [HERE / 'editors.c', SRC / 'editor.c']
            template = 'editors.html'
        exports += ('frame_data', 'frame_bytes')
        sources += [HERE / 'frames.c', SRC / 'display.c']
        subprocess.run([args.zig, 'cc', '-target', 'wasm32-freestanding', '-std=c99',
                        '-Wall', '-Wextra', '-Werror', '-Oz', '-nostdlib', '-Wl,--no-entry',
                        '-Wl,--export-memory',
                        *[f'-Wl,--export={e}' for e in exports], '-I', SRC, '-I', folder,
                        *sources, '-o', binary], check=True)
        wasm = base64.b64encode(binary.read_bytes()).decode('ascii')
    args.output.write_text((HERE / template).read_text().replace('@@WASM@@', wasm)
                           .replace('@@EDITOR_CANVAS@@', (HERE / 'editor-canvas.js').read_text())
                           .replace('@@PROFILE_EDITOR@@', (HERE / 'profile-editor.js').read_text()))


if __name__ == '__main__':
    main()
