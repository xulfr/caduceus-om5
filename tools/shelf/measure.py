"""Measure complete CANI frames on the host and verify the records independently."""
import ctypes as C
from pathlib import Path
import struct
import subprocess
import tempfile

from build import BANK, HERE, SRC, fixture


def host_library(folder):
    (folder / 'fixture.h').write_text(fixture(BANK.read_bytes()))
    lib = folder / 'preview.so'
    sources = [HERE / f for f in ('preview.c', 'visit.c', 'frames.c', 'editors.c')]
    sources += [SRC / f for f in ('draw.c', 'bank.c', 'editor.c', 'shelf.c', 'display.c')]
    subprocess.run(['cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC',
                    '-shared', '-I', folder, '-I', SRC, *sources, '-o', lib], check=True)
    api = C.CDLL(str(lib))
    api.frame_data.restype = C.c_void_p
    api.editor_settings.restype = C.POINTER(C.c_int8)
    return api


def inspect_frame(api):
    size = api.frame_bytes()
    assert size, 'display builder refused frame'
    data = C.string_at(api.frame_data(), size)
    version, kind, w, h, records, flags, payload = struct.unpack_from('<6HI', data)
    assert (version, kind, w, h, flags, payload) == (1, 1, 256, 256, 0, size-64)
    pos = 64
    for _ in range(records):
        op, caps, reserved, _, width, ns, np = struct.unpack_from('<BBHIfHH', data, pos)
        assert op in (1, 2, 3) and caps <= 2 and not reserved
        assert (1/128 <= width <= 16) if op == 3 else width == 0
        assert 0 < ns <= 352 and np <= 320
        pos += 16
        segs = data[pos:pos+ns]
        assert segs[0] == 2
        assert sum({0: 0, 2: 1, 4: 1, 10: 2, 12: 3}[s] for s in segs) == np
        pad = -ns % 4
        assert not any(data[pos+ns:pos+ns+pad])
        pos += ns+pad
        assert all(0 <= n <= 1024 for n in struct.unpack_from(f'<{np*2}h', data, pos))
        pos += np*4
    assert pos == size
    assert records<=320 and size<=65536, "frame exceeds proposed G3 envelope"
    return records, size


def measure(api):
    rows = {}

    def collect(name):
        try:
            n, b = inspect_frame(api)
        except AssertionError as error:
            raise AssertionError(name) from error
        nr, nb = rows.get(name, (0, 0))
        rows[name] = max(nr, n), max(nb, b)

    count = BANK.read_bytes()[14]
    # Every selected / applied pairing, plus an empty slot and rejected apply.
    for active in range(-1, count):
        api.input(0, 5)
        gen = api.visit_token()
        for idx in range(count):
            if idx == 0:
                api.fail_next_apply()
                api.input(gen, 2)
                api.paint(gen, 1, 0, 100)
                collect('Compact shelf')
            api.input(gen, 1)
            api.paint(gen, 1, 0, 100)
            collect('Compact shelf')
        api.input(gen, 1)
        api.input(gen, 2)

    # Three cassettes, longest printable high-complexity name, also as active label.
    class View(C.Structure):
        _fields_ = [(k, C.c_int) for k in ('open','slot','count','applied','cursor','failed')]

    class Look(C.Structure):
        _fields_ = [('name', C.c_char * 13), ('colour', C.c_uint)]

    # Choose the most expensive printable glyph from the actual encoded font.
    frame_address = C.addressof(C.c_ubyte.in_dll(api, 'frame'))
    frame_ptr = C.c_void_p(frame_address)
    weights = {}
    for ch in range(33, 127):
        if ch == ord('@'):
            continue
        api.frame_begin()
        api.display_type(frame_ptr, 0, 64, 12, 180, 0, -1, bytes([ch]))
        weights[ch] = api.frame_bytes()
    expensive = bytes([max(weights, key=weights.get)])*12
    looks = (Look*3)(*[Look(expensive, 0x897654) for _ in range(3)])
    api.frame_begin()
    api.shelf_draw_panel(frame_ptr, C.byref(View(1, 2, 3, -1, 0, 0)), looks, expensive)
    collect('Compact shelf (stress name)')

    names = ['Colour wheel','Tone curve','RGB curves','Colour mix','Split toning',
             'White balance','Shading','Sharpness','Contrast','Mono filter','Mono grain','Mono toning']
    values = api.editor_settings()
    for tab, name in enumerate(names):
        kind = tab if tab < 2 else tab-1
        channels = range(12) if tab == 0 else range(1, 4) if tab == 2 else range(3) if tab == 3 else [0]
        if tab == 0:
            channels = [*channels, 254, 255]
        for value in range(-7, 8):
            for i in range(67):
                values[i] = value
            for i in (41, 42):
                values[i] = max(-2,min(2,value))
            values[43] = max(-5,min(5,value))
            values[62] = values[63] = (value+7)%12
            values[64] = values[65] = (value+7)%11
            values[66] = max(-5,min(5,value))
            values[67],values[68],values[69],values[70] = (value+7)%9,(value+7)%4,(value+7)%4,(value+7)%3
            for axis in range(3 if tab in (0, 4) else 1):
                for channel in channels:
                    for reset in ([-2, 0, 2] if tab in (6, 7, 8) else [0]):
                        api.render_profile(kind, axis, channel, reset)
                        collect(name)
    return rows


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        for name, (n, b) in measure(host_library(Path(tmp))).items():
            print(f'| {name} | {n} | {b:,} |')
