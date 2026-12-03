#!/usr/bin/env python3
"""Colour wheel and tone curve graphics of the Color Profile pages (OM-Emu, E148 only).

    python tests/run_page_graphics.py --emu OM_EMU --build BUILD --out NEW_DIR

Opens the Picture Mode direct screen on Color Profile 1 and reads the composited frames. The wheel must show
the twelve colours' blocks on their spokes at the radius of each value, follow a dial edit, the selected colour
(white edge), the INFO axis steps, the H / S / L bar under it and the H/S/L INFO hint; the tone page must show the curve and bend it with Shadows, and all five values (Bl Sh Mid Hi Wh) in its top line.
The Split toning row must have its own icon, hide OM's value group on its tint pages and show "Split Tone [INFO]". Every
consumed dial step must invalidate the page exactly once (OM only repaints the label that changed; a stale
wheel on the camera would look right here only if this count were wrong). Geometry and palette indices are
those of firmware/om5ii/hsl.s. Emulator only: the frame is OM-Emu's model of the OSD plane, not a camera.
"""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from card_block import card_for  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
OPEN = 's1 ok ok ' + 'right ' * 8
GX, GY, ZERO, STEP = 290, 222, 84, 8
TX, TY = 194, 104
SIN = [0, 32, 55, 64, 55, 32, 0, -32, -55, -64, -55, -32, 0, 32, 55]
# OM-Emu's (Y, Cb, Cr) for the palette indices the patch draws with
COLOURS = [(226, 1, 148), (177, 36, 181), (137, 50, 211), (76, 85, 255), (105, 212, 234), (86, 222, 165),
           (74, 229, 110), (102, 210, 69), (149, 186, 67), (105, 91, 52), (149, 43, 21), (169, 66, 117)]
WHITE, GREY = (255, 128, 128), (85, 128, 128)


def frame(path):
    data = path.read_bytes()
    at, idat = 8, b''
    while at < len(data):
        size, kind = struct.unpack('>I4s', data[at:at + 8])
        if kind == b'IHDR':
            width, height = struct.unpack('>II', data[at + 8:at + 16])
        if kind == b'IDAT':
            idat += data[at + 8:at + 8 + size]
        at += 12 + size
    raw = zlib.decompress(idat)
    return [raw[y * (width * 4 + 1) + 1:(y + 1) * (width * 4 + 1)] for y in range(height)]


def px(rows, x, y):
    return tuple(rows[y][4 * x:4 * x + 3])


def spoke(sector, step):
    r = ZERO + STEP * step
    return GX + ((r * SIN[sector]) >> 6), GY - ((r * SIN[sector + 3]) >> 6)


def is_block(rows, x, y, half, colour):
    """A filled square of this colour centred on (x, y), with something else beyond one of two corners (the
    bar's last block touches the other)."""
    inside = all(px(rows, x + dx, y + dy) == colour for dx in (-half, 0, half) for dy in (-half, 0, half))
    return inside and colour in (px(rows, x, y),) and (px(rows, x + half + 1, y - half - 1) != colour
                                                     or px(rows, x - half - 1, y + half + 1) != colour)


def wheel(rows, values, selected):
    """values: step per sector; selected: set of sectors with the white edge. Returns a list of faults."""
    bad = []
    for s in range(12):
        x, y = spoke(s, values[s])
        if not is_block(rows, x, y, 5, COLOURS[s]):
            bad.append(f'sector {s}: no colour block at step {values[s]} ({x},{y}): {px(rows, x, y)}')
        edge = px(rows, x - 7, y - 7) == WHITE and px(rows, x + 7, y + 7) == WHITE
        if edge != (s in selected):
            bad.append(f'sector {s}: white edge {edge}, expected {s in selected}')
        for t in (-5, 5):
            tx, ty = spoke(s, t)
            # the block (and the white edge of a selected colour, 7 px each way) covers the dot of the next step
            if t != values[s] and max(abs(tx - x), abs(ty - y)) > 7:
                if GREY not in (px(rows, tx, ty), px(rows, tx - 1, ty - 1)):
                    bad.append(f'sector {s}: no scale dot at step {t}')
    return bad


BAR_X, BAR_W, BAR_SY, BAR_FT = 170, 80, 398, 362   # cardblock/hslbar.s: fields H, S, L; slider line; frame top


def strip_field(rows, left, name, mark_cell, cells):
    """One field of the strip under the wheel (cardblock/hslbar.s, colour cells since dev8): a 3 x 6 cell at
    x = left + 10 + 4 j for each j in cells, lit (not the black background), and the white ticks above and below the
    value's cell."""
    bad = []
    for j in cells:
        x = left + 11 + 4 * j
        if px(rows, x, BAR_SY)[0] < 20:
            bad.append(f'field {name}: no cell {j} at ({x},{BAR_SY}): {px(rows, x, BAR_SY)}')
    x = left + 11 + 4 * mark_cell
    if px(rows, x, BAR_SY - 6) != WHITE or px(rows, x, BAR_SY + 7) != WHITE:
        bad.append(f'field {name}: no white ticks at cell {mark_cell} (x {x}): {px(rows, x, BAR_SY - 6)}, '
                   f'{px(rows, x, BAR_SY + 7)}')
    for j in (0, 14):
        if j != mark_cell and WHITE in (px(rows, left + 11 + 4 * j, BAR_SY - 6), px(rows, left + 11 + 4 * j, BAR_SY + 7)):
            bad.append(f'field {name}: a tick at cell {j}, the value is at {mark_cell}')
    return bad


def hsl_bar(rows, values, framed):
    """The H / S / L bar under the wheel: values = (h, s, l), framed = 0 H, 1 S, 2 L. Returns a list of faults."""
    bad = []
    for i, v in enumerate(values):
        left = BAR_X + BAR_W * i
        bad += strip_field(rows, left, 'HSL'[i], v + 7, range(15))
        edge = px(rows, left + 2, BAR_FT + 25) == WHITE and px(rows, left + 40, BAR_FT) == WHITE
        if edge != (i == framed):
            bad.append(f'field {"HSL"[i]}: frame {edge}, expected {i == framed}')
    return bad


def curve(rows, column):
    """Height (0..192) of the white curve's centre in a 4-pixel column, None when absent."""
    ys = [y for y in range(TY - 4, TY + 197) if px(rows, TX + 4 * column + 1, y) == WHITE]
    return TY + 191 - (min(ys) + max(ys)) / 2 if ys else None


def session(a, name, keys, invalidations):
    out = a.out / name
    cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str(a.build.resolve() / 'decoded/0100.bin'),
           str(a.build.resolve() / 'decoded/0101.bin'), str(out), keys, '--ready', '--peekP',
           '--card=' + str(card_for(a.build, a.out))]   # the graphics are in the card block
    env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tests/ui_activity.mjs'),
               POST=str(ROOT / 'tests/ui_activity.mjs'), UI_PAGE_INVALIDATE=str(invalidations))
    run = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
    log = run.stdout.decode('utf-8', errors='replace')
    out.mkdir(parents=True, exist_ok=True)
    (out / 'session.log').write_text(log, encoding='utf-8')
    if run.returncode or 'ASSERTIONS passed' not in log:
        raise AssertionError(f'{name}: session failed; see {out / "session.log"}')
    return {int(p.name[:2]): p for p in out.glob('[0-9][0-9]-*.png')}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    faults = []

    def check(name, bad):
        print(name, 'ok' if not bad else 'FAILED: ' + '; '.join(bad[:6]), flush=True)
        faults.extend(f'{name}: {b}' for b in bad)

    # frames: 12 = the wheel row; then three steps up, next colour, two steps down; INFO to Lightness (19) and Hue (20),
    # one Hue step, INFO back to Saturation (22), five steps up on the second colour (OM-3 v0.41 keys, 2026-11-28)
    keys = OPEN + 'down T+ main+1 main+1 main+1 sub-1 main-1 main-1 info info main+1 info ' + 'main+1 ' * 5 + 'T-'
    f = session(a, 'wheel', keys, 15)
    zero = [0] * 12
    check('wheel-entry', wheel(frame(f[12]), zero, {0}))
    check('wheel-edit', wheel(frame(f[15]), [3] + [0] * 11, {0}))
    check('wheel-next-colour', wheel(frame(f[16]), [3] + [0] * 11, {1}))
    check('wheel-second-colour', wheel(frame(f[18]), [3, -2] + [0] * 10, {1}))
    check('wheel-lightness-axis', wheel(frame(f[19]), zero, {1}))
    check('wheel-hue-axis', wheel(frame(f[20]), zero, {1}))
    check('wheel-hue-edit', wheel(frame(f[21]), [0, 1] + [0] * 10, {1}))
    check('wheel-saturation-again', wheel(frame(f[22]), [3, -2] + [0] * 10, {1}))
    check('wheel-saturation-edit', wheel(frame(f[27]), [3, 3] + [0] * 10, {1}))
    # the H / S / L bar (phase 2.1): the cursor's colour, the INFO axis framed
    check('bar-entry', hsl_bar(frame(f[12]), (0, 0, 0), 1))
    check('bar-saturation-edit', hsl_bar(frame(f[15]), (0, 3, 0), 1))
    check('bar-next-colour', hsl_bar(frame(f[16]), (0, 0, 0), 1))
    check('bar-lightness-axis', hsl_bar(frame(f[19]), (0, -2, 0), 2))
    check('bar-hue-edit', hsl_bar(frame(f[21]), (1, -2, 0), 0))
    check('bar-saturation-again', hsl_bar(frame(f[27]), (1, 3, 0), 1))

    def hint(n, left, right):
        return [row[4 * left:4 * right] for row in frame(f[n])[425:460]]
    shown = [hint(n, 290, 422) for n in (12, 19, 20, 22)]   # Saturation, Lightness, Hue, Saturation
    drawn = len({row[i:i + 4] for row in shown[0] for i in range(0, len(row), 4)}) > 1
    check('wheel-hsl-hint', [] if drawn and all(h == shown[0] for h in shown)
          else ['the H/S/L INFO hint differs between axes or is missing'])

    # tone row: straight on entry, then Shadows +5 lifts the lower quarter and leaves the upper half
    f = session(a, 'tone', OPEN + 'down down down T+ ' + 'main+1 ' * 5 + 'T-', 5)
    rows = frame(f[14])   # 12 the wheel, 13 Split toning, 14 the tone row
    bad = [f'column {c}: {curve(rows, c)}' for c in (4, 12, 24, 36, 44) if curve(rows, c) is None or abs(curve(rows, c) - 4 * c - 2) > 3]
    for c in range(0, 193, 48):
        if px(rows, TX + c, TY + 30) != GREY or px(rows, TX + 30, TY + c) != GREY:
            bad.append(f'grid line {c} missing')
    check('tone-entry', bad)
    rows = frame(f[19])
    lift = curve(rows, 12) - 4 * 12 - 2 if curve(rows, 12) is not None else None
    bad = [] if lift is not None and 17 <= lift <= 23 else [f'Shadows +5 lifts column 12 by {lift}, expected 20']
    if curve(rows, 30) is None or abs(curve(rows, 30) - 4 * 30 - 2) > 3:
        bad.append(f'column 30 moved: {curve(rows, 30)}')
    check('tone-shadows', bad)

    # the tone page's top line (phase 2.3): Bl Sh Mid Hi Wh, the page INFO is on lit (luma 254) and the others in
    # OM's grey (178), the dial icons over the lit pair. Frames: 14 Hi/Sh, 15 Sh +2, 16 Mid, 17 Black / White.
    f = session(a, 'tone-line', OPEN + 'down down down main+2 info info', 0)
    slots = dict(Bl=399, Sh=459, Mid=519, Hi=589, Wh=649)

    def luma(rows, x0, y0, x1, y1):
        return max(px(rows, x, y)[0] for y in range(y0, y1) for x in range(x0, x1))
    for n, lit, dials in ((14, {'Sh', 'Hi'}, {'Sh', 'Hi'}), (16, {'Mid'}, {'Mid'}), (17, {'Bl', 'Wh'}, {'Bl', 'Wh'})):
        rows, bad = frame(f[n]), []
        for name, x in slots.items():
            title = luma(rows, x + 2, 88, x + 36, 112)
            want = 254 if name in lit else 178
            if abs(title - want) > 4:
                bad.append(f'{name}: title luma {title}, expected {want}')
            dial = luma(rows, x + 20, 66, x + 60, 82) > 200
            if dial != (name in dials):
                bad.append(f'{name}: dial icon {dial}, expected {name in dials}')
        check(f'tone-line-{n}', bad)

    # Split toning row (phase 3 follow-ups, 2026-11-28): its own column icon, OM's bottom value group hidden on the
    # tint pages (it showed the editor's position, strength - 5) and kept on Balance, the "Split Tone [INFO]" hint
    # without OM's narrower frame. Frames: 12 the wheel row, 13 Shadows, 14 a dial step, 15 Balance, 16 Highlights,
    # 17 the wheel row again.
    f = session(a, 'split', OPEN + 'down down main+3 info info up', 0)
    fr = {n: frame(f[n]) for n in range(12, 18)}

    def lit(rows, box):
        x0, y0, x1, y1 = box
        pts = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if px(rows, x, y)[0] > 150]
        if not pts:
            return frozenset()
        mx, my = min(x for x, _ in pts), min(y for _, y in pts)
        return frozenset((x - mx, y - my) for x, y in pts)
    wheel_icon, split_icon = lit(fr[13], (2, 122, 88, 179)), lit(fr[12], (2, 180, 88, 240))   # each unfocused
    check('split-row-icon', [] if wheel_icon and split_icon and wheel_icon != split_icon
          else ['the Split toning row shows the wheel row\'s icon (or none)'])
    group = (495, 358, 620, 398)    # OM's arc, "Vivid" and the value under the wheel
    bad = [f'frame {n}: OM\'s value group shown on a tint page' for n in (13, 14, 16) if lit(fr[n], group)]
    bad += [f'frame {n}: OM\'s value group missing' for n in (12, 15, 17) if not lit(fr[n], group)]
    check('split-value-group', bad)
    hint_box = (262, 418, 458, 470)
    hints = {n: lit(fr[n], hint_box) for n in (12, 13, 15, 16, 17)}
    bad = [] if hints[13] and hints[13] == hints[15] == hints[16] and hints[13] != hints[12] else [
        'the Split Tone [INFO] hint differs between the Split toning pages or is the wheel\'s']
    raw = lambda n: [row[4 * hint_box[0]:4 * hint_box[2]] for row in fr[n][hint_box[1]:hint_box[3]]]
    if raw(17) != raw(12):
        bad.append('the wheel\'s hint (with OM\'s frame) did not come back')
    check('split-hint', bad)
    # the Split toning strip (dev8): "S 3" with 11 cells (0..10) and Shadows framed; then Balance framed (frame 15)
    # and Highlights (16); the balance's 11 cells, its tick at 0
    bad = strip_field(fr[14], BAR_X, 'S', 2 + 3, range(2, 13)) + strip_field(fr[14], BAR_X + BAR_W, 'B', 7, range(2, 13))
    bad += strip_field(fr[16], BAR_X + 2 * BAR_W, 'H', 2, range(2, 13))
    for n, framed in ((14, 0), (15, 1), (16, 2)):
        for i in range(3):
            left = BAR_X + BAR_W * i
            edge = px(fr[n], left + 2, BAR_FT + 25) == WHITE and px(fr[n], left + 40, BAR_FT) == WHITE
            if edge != (i == framed):
                bad.append(f'frame {n}: field {"SBH"[i]} framed {edge}, expected {i == framed}')
    check('split-strip', bad)

    if faults:
        sys.exit('page graphics regressions failed')
    print('all 26 page graphics checks passed')   # 26: split-strip replaces split-no-bar


if __name__ == '__main__':
    main()
