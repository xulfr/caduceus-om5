"""GPU probe g1: the colour wheel and tone curve drawn by the camera's graphics engine (OM-Emu, E148 only).

    python tests/run_gpu_wheel.py --emu OM_EMU --build BUILD --out NEW_DIR

OM-Emu runs the GUI (CPU 0) but neither the camera's second CPU nor its graphics engine, so this checks the GUI half
and benches the drawing (research/OM5II-GPU-PROBE-G1-2026-11-29.md):

  - switch off (GPU.TXT '0'; until dev13 no file; gpu_init records 20): gv_item runs, but no magic, no Color Creator drawing order,
    and today's CPU wheel exactly (the page graphics checks);
  - switch on ('1'): the shared block holds the 12 values (+7), the selected colour and the axis after each dial
    step; the panel gets OMKit's Color Creator background; the GUI sends START once and an order per redraw; the
    CPU wheel is still drawn; the card block's compiled gw_draw, run with tests/gpu_vg_standin.mjs in place of the
    firmware's OpenVG, draws one frame (checked pixel by pixel: each colour's dot at its value, the selected
    colour's ring, the calibration corners and edge) and swaps once;
  - switch on ('2'): the CPU wheel's spokes are not drawn (the GPU wheel alone), and no calibration corners;
  - leaving: up to OM's mode row the GUI ends the drawing itself; the Split toning row (also item 5374, dev7) keeps
    it on with its own picture;
  - the Split toning row (dev7): the two tint cells, the balance, the cursor and the axis published, modes 7 / 8, the
    OM-3's 12-gon (each colour fading to white at the centre), the tint point, "Color" / "Tint" on the bench, no CPU
    spokes in mode 8;
  - the WB Compensation row (dev9, item 5375 too): the current WB mode's shift published; dev12: the blank mode
    (11 / 12) and OM's own grid pictures drawn by the CPU with either switch.

  - the tone row (item 5375, which also serves RGB curves, Color Mix and WB): the CPU page's own 49 curve heights
    published, the GPU curve on the bench, the CPU curve skipped in mode 2;
  - the RGB curves row (dev6): mode 3 / 4, the channel in SH_CUR, the curve in the channel's colour on the bench;
  - the Color Mix row (dev6): the profile's mix cell published, modes 5 / 6, the circle and handles on the bench;
  - the slider rows (dev11): Shading, Sharpness and Contrast keep the background on with the blank mode (11 / 12), so
    moving between them and a GPU row neither ends nor restarts it; the bench draws an empty surface; the mode row
    still ends it;
  - the status line (dev11): drawn with GPU.TXT 1 only;
  - the film roll (dev13), with LOOKS.BIN: on a Color Profile's mode row the look's name, number and the bank's count
    published, modes 13 / 14, INFO stepping it with the drawing kept on (no end on the mode row, and none coming back
    up from the wheel); the bench draws the cassette in the look's colour, the film with the name and the INFO key;
    a slot with no look a grey cassette; without LOOKS.BIN the mode row ends the drawing as before (above).

Not a camera test: the frame is a software stand-in's, and where the camera's surface lands on screen is open.
"""
import argparse
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_page_graphics import OPEN, frame, hsl_bar, px, wheel  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from card_block import card_elf, card_file  # noqa: E402

MAGIC = 0x31555047
HUES = [0xe8d42c, 0xe8962c, 0xe65032, 0xe03246, 0xd8327a, 0xc437aa, 0x8c46c8, 0x465ad7, 0x3282d7, 0x28afc8, 0x32b982,
        0x50b93c]                      # cardblock/c/gpu_wheel.c hue_tab
YELLOW, WHITE = (240, 224, 32), (255, 255, 255)
CORNERS = {(8, 8): (255, 32, 32), (247, 8): (32, 224, 32), (8, 247): (48, 96, 255), (247, 247): (240, 224, 32)}


def rgb(v):
    return (v >> 16) & 255, (v >> 8) & 255, v & 255


def near(a, b, tol=12):
    return a is not None and all(abs(x - y) <= tol for x, y in zip(a, b))


def dot_at(value, colour):
    """Pixel position of a colour's dot (value -7..+7) on the 256 x 256 surface, top row first."""
    r = (88 + 23 * (value + 7)) / 4   # cardblock/c/gpu_wheel.c V_R0, V_STEP (quarter pixels)
    a = math.radians(30 * colour)
    return round(128 + r * math.sin(a)), round(128 - r * math.cos(a))


def bench_faults(png, values, selected, marks):
    rows = frame(png)
    bad = []
    for i, v in enumerate(values):
        x, y = dot_at(v, i)
        want = rgb(HUES[i])
        if not near(px(rows, x, y), want):
            bad.append(f'colour {i}: no dot at {v:+d} ({x},{y}): {px(rows, x, y)}, want {want}')
    if selected is not None:
        x, y = dot_at(values[selected], selected)
        amber = lambda c: near(c, (242, 185, 103), 45)   # the 1-px ring, anti-aliased
        ring = [any(amber(px(rows, x + dx * d, y + dy * d)) for d in range(5, 9))
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
        if not all(ring):
            bad.append(f'selected colour {selected}: no amber ring round ({x},{y}): {ring}')
    for (x, y), want in CORNERS.items():
        if near(px(rows, x, y), want, 40) != marks:
            bad.append(f'corner ({x},{y}): {px(rows, x, y)}, calibration marks expected {marks}')
    edge = all(near(px(rows, x, y), WHITE, 30) for x, y in ((0, 128), (255, 128), (128, 0), (128, 255)))
    if edge != marks:
        bad.append(f'surface edge white {edge}, expected {marks}')
    return bad


BUMP = [0, 1, 2, 5, 8, 12, 16, 20, 24, 27, 30, 31, 32, 31, 30, 27, 24, 20, 16, 12, 8, 5, 2, 1, 0]   # gfx.s gtab_bump


def curve(sh, mid, hi, black=0, white=0):
    """cardblock/gfx.s gfx_curve's 49 heights for these values (Sh, Mid, Hi at columns 12, 24, 36)."""
    out = []
    for c in range(49):
        d3 = sum(BUMP[c - 12 * i] * v for i, v in enumerate((sh, mid, hi)) if 0 <= c - 12 * i < 25)
        d0 = 24 - c
        side = black if d0 > 0 else white
        d3 += (abs(d0) * side * 21) >> 4
        out.append(min(192, max(0, 4 * c + (d3 >> 3))))
    return out


white = lambda c: min(c) > 200
red = lambda c: c[0] > 200 and c[1] < 120 and c[2] < 120          # gpu_wheel.c draw_curve: 0xf05050 channel 1
green = lambda c: c[1] > 170 and c[0] < 120 and c[2] < 140        # 0x50d060 channel 2


def curve_faults(png, heights, marks, colour=white):
    rows = frame(png)
    bad = []
    for c in (2, 10, 15, 20, 30, 40, 46):   # off the five points (white dots over the curve)
        x, y = 128 - 96 + 4 * c, 128 + 96 - heights[c]
        if not any(colour(px(rows, x, y + d)) for d in range(-2, 3)):
            bad.append(f'column {c}: no curve in its colour at ({x},{y}): {px(rows, x, y)}')
    for k in range(5):
        x, y = 128 - 96 + 48 * k, 128 + 96 - heights[12 * k]
        if min(px(rows, x, y)) < 200:
            bad.append(f'point {k}: no white dot at ({x},{y}): {px(rows, x, y)}')
    for (x, y), want in CORNERS.items():
        if near(px(rows, x, y), want, 40) != marks:
            bad.append(f'corner ({x},{y}): {px(rows, x, y)}, calibration marks expected {marks}')
    return bad


MIX_COL = [(240, 160, 64), (96, 208, 96), (64, 168, 240)]        # gpu_wheel.c draw_mix col


def nib(raw, k):
    v = (raw >> (4 * k)) & 15
    return v - 16 if v >= 8 else v


def mix_faults(png, raw, sel, marks):
    """Each colour's handle at angle 120 j + 5 h degrees, radius 64 + 5 s px; the selected one white."""
    rows = frame(png)
    bad = []
    for j in range(3):
        h, s = nib(raw, 2 * j), nib(raw, 2 * j + 1)
        ang, r = math.radians(120 * j + 5 * h), 64 + 5 * s
        x, y = round(128 + r * math.sin(ang)), round(128 - r * math.cos(ang))
        want = WHITE if j == sel else MIX_COL[j]
        if not near(px(rows, x, y), want, 24):
            bad.append(f'colour {j}: no handle at h {h:+d} s {s:+d} ({x},{y}): {px(rows, x, y)}, want {want}')
    for k in range(0, 360, 45):   # the strength-0 circle, 64 px, away from the spokes
        ang = math.radians(k + 22)
        x, y = round(128 + 64 * math.sin(ang)), round(128 - 64 * math.cos(ang))
        if not any(min(px(rows, x + dx, y + dy)) > 180 for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
            bad.append(f'circle: no light pixel near ({x},{y})')
    for (x, y), want in CORNERS.items():
        if near(px(rows, x, y), want, 40) != marks:
            bad.append(f'corner ({x},{y}): {px(rows, x, y)}, calibration marks expected {marks}')
    return bad


def to_white(c, k):
    return tuple((v * k + 255 * (256 - k)) >> 8 for v in c)


def split_faults(png, shadow, highlight, cursor, axis, marks):
    """gpu_wheel.c draw_split: the bands (outer = the colour, inner = nearly white), the page's tint point (its
    colour, at strength / 10 of the 92 px radius), the cursor's mark, the two labels' light strokes."""
    rows = frame(png)
    bad = []
    for i in (1, 4, 7, 10):   # wedges away from the tint point on Yellow
        a = math.radians(30 * i)
        for r, k in ((86, 256), (9, 32)):   # the outer band; the inner, clear of the small centre point
            x, y = round(128 + r * math.sin(a)), round(128 - r * math.cos(a))
            want = to_white(rgb(HUES[i]), k)
            if not near(px(rows, x, y), want, 20):
                bad.append(f'wedge {i} at {r} px ({x},{y}): {px(rows, x, y)}, want {want}')
    cell = shadow if axis == 3 else highlight
    c, st = cell & 15, cell >> 4
    a, r = math.radians(30 * c), 92 * st / 10
    x, y = round(128 + r * math.sin(a)), round(128 - r * math.cos(a))
    if not near(px(rows, x, y), to_white(rgb(HUES[c]), 224), 24):
        bad.append(f'tint point (colour {c}, strength {st}) at ({x},{y}): {px(rows, x, y)}')
    if not any(max(px(rows, x + d, y)) < 80 for d in (7, 8, -7, -8)):   # the 2 px ring, anti-aliased
        bad.append(f'tint point: no dark ring round ({x},{y}): {px(rows, x + 8, y)}')
    a = math.radians(30 * cursor)
    x, y = round(128 + 99 * math.sin(a)), round(128 - 99 * math.cos(a))
    if not near(px(rows, x, y), WHITE, 40):
        bad.append(f'cursor mark at ({x},{y}): {px(rows, x, y)}')
    for name, x0, y0 in (('Split toning', 22, 11), ('active tonal range', 16, 234)):
        light = sum(1 for yy in range(y0, y0 + 13) for xx in range(x0, x0 + 76) if min(px(rows, xx, yy)) > 180)
        if light < 12:
            bad.append(f'label {name}: {light} light pixels at y {y0}..{y0 + 12}')
    for (x, y), want in CORNERS.items():
        if near(px(rows, x, y), want, 40) != marks:
            bad.append(f'corner ({x},{y}): {px(rows, x, y)}, calibration marks expected {marks}')
    return bad


def name_of(bank, k):
    """The k-th look's 12 name bytes in a LOOKS.BIN bank (32-byte header, 80-byte records, the name at +64)."""
    at = 32 + 80 * k + 64
    return bank[at:at + 12].rstrip(b'\0')


ROLL_TAB = [0xe5b52a, 0xd2492a, 0x2f8f5b, 0x2f6fb5, 0x8d4fa8, 0xc8a165, 0x1f9aa0, 0xe07b26, 0xb8b8b0, 0x34343a]


def roll_faults(png, look):
    """gpu_wheel.c draw_roll: the cassette's body in the look's colour (grey without one), the film's brown base and
    sprocket holes, light letters of the name on the film, the light INFO key under the film, the dark badge."""
    if not png.exists():
        return ['no bench picture']
    rows = frame(png)
    bad = []
    body = rgb(ROLL_TAB[look]) if look is not None else (0x6a, 0x6a, 0x6a)
    for x, y in ((50, 60), (50, 165)):
        if not near(px(rows, x, y), body, 16):
            bad.append(f'cassette body at ({x},{y}): {px(rows, x, y)}, want {body}')
    if not near(px(rows, 58, 110), (0x14, 0x12, 0x10), 30) and not near(px(rows, 44, 96), (0x14, 0x12, 0x10), 30):
        bad.append(f'badge: {px(rows, 44, 96)}')
    if not near(px(rows, 200, 140), (0x4a, 0x38, 0x26), 16):
        bad.append(f'film base at (200,140): {px(rows, 200, 140)}')
    if max(px(rows, 107, 70)) > 40:
        bad.append(f'sprocket hole at (107,70): {px(rows, 107, 70)}')
    letters = sum(1 for y in range(96, 121) for x in range(102, 228) if min(px(rows, x, y)) > 180)
    if letters < 150:
        bad.append(f'name on the film: {letters} light pixels')
    if min(px(rows, 106, 174)) < 200:
        bad.append(f'INFO key at (106,174): {px(rows, 106, 174)}')
    return bad


def session(a, card, name, keys, bench=False, watch=None):
    out = a.out / name
    cmd = ['node', str(ROOT / 'tools/dev/sess.mjs'), str(a.emu.resolve()), str(a.build.resolve() / 'decoded/0100.bin'),
           str(a.build.resolve() / 'decoded/0101.bin'), str(out), keys, '--ready', '--peekP', '--card=' + str(card)]
    env = dict(os.environ, OM_EMU_MODEL='E148', PRE=str(ROOT / 'tests/gpu_assert.mjs'),
               POST=str(ROOT / 'tests/gpu_assert.mjs'), GPU_ITEM=str(a.gv_item), GPU_PAGES=str(a.pages_hook))
    if bench:
        env['GPU_BENCH'] = str((out / 'bench.png').resolve())
    if watch:
        env['GPU_WATCH'] = str(watch)
    run = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
    log = run.stdout.decode('utf-8', errors='replace')
    out.mkdir(parents=True, exist_ok=True)
    (out / 'session.log').write_text(log, encoding='utf-8')
    if run.returncode or 'ASSERTIONS passed' not in log:
        raise AssertionError(f'{name}: session failed; see {out / "session.log"}')
    state = json.loads(next(line for line in log.splitlines() if line.startswith('GPU '))[4:])
    return state, {int(p.name[:2]): p for p in out.glob('[0-9][0-9]-*.png')}, out


def symbol(elf, name):
    lines = subprocess.run(['mn10300-elf-nm', str(elf)], capture_output=True, text=True, check=True).stdout.splitlines()
    return next(int(p[0], 16) for p in (ln.split() for ln in lines) if len(p) == 3 and p[2] == name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--emu', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=False)
    a.gv_item = symbol(card_elf(a.build), 'gv_item')
    a.pages_hook = symbol(card_elf(a.build), 'pages_hook')
    faults = []

    names = []

    def check(name, bad):
        names.append(name)
        print(name, 'ok' if not bad else 'FAILED: ' + '; '.join(bad[:6]), flush=True)
        faults.extend(f'{name}: {b}' for b in bad)

    cards = {}
    for switch in ('0', '1', '2', None):   # dev14: None, no switch file, is on (2)
        card = (a.out / f'card-{switch or "default"}').resolve()
        (card / 'OM5MOD').mkdir(parents=True)
        shutil.copy(card_file(a.build), card / 'OM5MOD' / 'CADUCEUS.BIN')
        if switch:   # GPU.TXT for 0 and 1, the older name GPU.ON for 2: both are read (GPU.TXT first)
            (card / 'OM5MOD' / ('GPU.ON' if switch == '2' else 'GPU.TXT')).write_text(switch)
        cards[switch] = card
    gw_loop = symbol(card_elf(a.build), 'gw_loop')

    # off: the wheel row (frame 12), one step up (13)
    st, f, _ = session(a, cards['0'], 'off', OPEN + 'down main+1')
    check('off-no-magic', [] if st['sh'][0] != MAGIC else ['the shared block has the magic with GPU.TXT 0'])
    check('off-no-order', [] if st['start'] == 0 and st['send'] == 0 else
          [f'the GUI ordered the Color Creator drawing: START {st["start"]}, sends {st["send"]}'])
    TAG = 0x41494447
    check('off-diag', [] if st['diag'] == [TAG, 0x20] else [f'gpu_init record {[hex(w) for w in st["diag"]]}, want GPU.TXT 0 (20)'])
    check('off-cc-page', [] if st['child6'] == 0 else [f'Color Creator\'s page (child 6) visible with GPU.TXT 0: {st["child6"]}'])
    check('off-item-ran', [] if st['items'] >= 2 else [f'gv_item ran {st["items"]} times'])
    check('off-cpu-wheel', wheel(frame(f[12]), [0] * 12, {0}) + wheel(frame(f[13]), [1] + [0] * 11, {0}))

    # dev14: no switch file is on, the GPU drawings alone (mode 2), recorded as 22; no CPU spokes
    st, f, _ = session(a, cards[None], 'default', OPEN + 'down main+1', watch=gw_loop)
    sh = st['sh']
    check('default-on', [] if sh[0] == MAGIC and sh[1] == 2 and st['diag'] == [TAG, 0x22] and st['watched'] == 0 and
          st['start'] == 1 else [f'magic {sh[0]:#x}, mode {sh[1]}, gpu_init record {[hex(w) for w in st["diag"]]} '
                                 f'(want 22), CPU wheel loop {st["watched"]}, START {st["start"]}'])

    # on, probe g1: the wheel row, two steps up, the next colour; then the bench
    st, f, out = session(a, cards['1'], 'on1', OPEN + 'down main+1 main+1 sub-1', bench=True, watch=gw_loop)
    sh = st['sh']
    values = [2] + [0] * 11
    packed = [sum((values[4 * w + k] + 7) << (8 * k) for k in range(4)) for w in range(3)]
    bad = [] if sh[0] == MAGIC else ['no magic']
    bad += [] if sh[1] == 1 and sh[12] == 1 else [f'mode {sh[1]}, switch {sh[12]}']
    bad += [] if 0x63601000 <= sh[2] < 0x63680000 else [f'renderer entry {sh[2]:#x} outside the card body']
    bad += [] if sh[3] % 2 == 0 and sh[3] >= 2 else [f'sequence {sh[3]}']
    bad += [] if sh[4:7] == packed else [f'values {[hex(w) for w in sh[4:7]]}, want {[hex(w) for w in packed]}']
    bad += [] if sh[7] == 1 else [f'cursor | axis {sh[7]:#x}, want colour 1 on Saturation']
    check('on-published', bad)
    check('on-diag', [] if st['diag'] == [TAG, 0x3130] else [f'gpu_init record {[hex(w) for w in st["diag"]]}, want GPU.TXT "1" (0x3130)'])
    check('on-panel-background', [] if st['panel_bg'] == [0, 0, 0xf8, 0xff, 1] and st['panel_17'] == 1 else
          [f'panel + 4278 + 8..12 {st["panel_bg"]}, + 17 {st["panel_17"]}'])
    check('on-orders', [] if st['start'] == 1 and st['send'] >= st['items'] >= 4 else
          [f'START {st["start"]}, sends {st["send"]}, item calls {st["items"]}'])
    check('on-gui-state', [] if st['gui'] == [4, 0x18] else [f'GUI state {st["gui"]}'])
    check('on-cc-page-hidden', [] if st['child6'] == 0 else [f'Color Creator\'s page (child 6) visible: {st["child6"]}'])
    check('on-cpu-wheel-kept', [] if st['watched'] > 0 else ['the CPU wheel was not drawn with GPU.ON 1'])
    b = st.get('bench', {})
    check('bench-drawn', [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('drawn') == 1 and
          b.get('unknown') == 0 and b.get('gui_seen') == 0x1804 else [f'bench {b}'])
    check('bench-picture', bench_faults(out / 'bench.png', values, 1, True))

    # on, GPU wheel alone: no CPU spokes, the bench without the calibration marks; then INFO to Lightness and a step
    st, f, out = session(a, cards['2'], 'on2', OPEN + 'down info main-1', bench=True, watch=gw_loop)
    sh = st['sh']
    check('alone-mode', [] if sh[0] == MAGIC and sh[1] == 2 and st['diag'] == [TAG, 0x3231] else
          [f'magic {sh[0]:#x}, mode {sh[1]}, gpu_init record {[hex(w) for w in st["diag"]]} (want GPU.ON "2", 0x3231)'])
    check('alone-no-cpu-spokes', [] if st['watched'] == 0 else [f'the CPU wheel loop ran {st["watched"]} times'])
    check('alone-lightness', [] if sh[7] == 0x20000 and sh[4] & 0xff == 6 else
          [f'cursor | axis {sh[7]:#x}, first value {sh[4] & 0xff}'])
    check('alone-bench', bench_faults(out / 'bench.png', [-1] + [0] * 11, 0, False))

    # leaving: the wheel row (12), up to OM's mode row (13), the wheel row again (14), down to Split toning (15; dev7:
    # the drawing stays on), and back up to the wheel (16; camera, v0.3.0-dev3: no drawing that way before dev4)
    st, f, out = session(a, cards['1'], 'split', OPEN + 'down up down down up')
    lines = [ln for ln in (out / 'session.log').read_text().splitlines() if ln.startswith(('down:', 'up:'))]
    on = ['FMT_UNMODELLED' in ln for ln in lines]   # OM-Emu writes no frame while the Color Creator background is on
    check('leave-drawing-ended', [] if on == [True, False, True, True, True] and st['start'] == 2 and 13 in f
          else [f'background on per step (wheel, mode row, wheel, Split toning, wheel): {on}, START {st["start"]}'])
    check('up-from-split', [] if st['sh'][1] == 1 and st['sh'][7] == 0 and st['child6'] == 0 else
          [f'back on the wheel from Split toning: mode {st["sh"][1]}, cursor | axis {st["sh"][7]:#x}, child 6 {st["child6"]}'])

    # the Split toning row (dev7): Shadows strength 2 on Yellow (cell 0x20, the cursor on Yellow); the bench
    st, f, out = session(a, cards['1'], 'split1', OPEN + 'down down main+2', bench=True, watch=gw_loop)
    sh = st['sh']
    check('split-published', [] if sh[0] == MAGIC and sh[1] == 7 and sh[4] == 0x50020 and sh[7] == 0x30000 else
          [f'mode {sh[1]}, values {sh[4]:#x} (want 0x50020: Shadows 0x20, no Highlights, balance 0), cursor | axis '
           f'{sh[7]:#x} (want 0x30000)'])
    check('split-cc-page-hidden', [] if st['child6'] == 0 else [f'Color Creator\'s page (child 6) visible: {st["child6"]}'])
    check('split-cpu-wheel-kept', [] if st['watched'] > 0 else ['the CPU wheel was not drawn with GPU.TXT 1'])
    b = st.get('bench', {})
    check('split-bench-drawn', [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('unknown') == 0 else [f'bench {b}'])
    check('split-bench-picture', split_faults(out / 'bench.png', 0x20, 0, 0, 3, True))
    # alone, Highlights strength 3 on Yellow (INFO twice: Balance, Highlights)
    st, f, out = session(a, cards['2'], 'split2', OPEN + 'down down info info main+3', bench=True, watch=gw_loop)
    sh = st['sh']
    check('split-alone', [] if sh[1] == 8 and sh[4] & 0xff00 == 0x3000 and sh[7] == 0x50000 and st['watched'] == 0 else
          [f'mode {sh[1]}, values {sh[4]:#x} (want Highlights 0x30), cursor | axis {sh[7]:#x} (want 0x50000), '
           f'CPU wheel loop {st["watched"]}'])
    check('split-alone-bench', split_faults(out / 'bench.png', sh[4] & 0xff, 0x30, 0, 5, False))

    # Picture Mode reopened on the wheel row (camera, v0.3.0-dev4: no drawing until a dial step): the wheel row, two
    # steps up, a half-press out, back through the Super Control Panel. OM's handler runs before the editor exists
    st, f, out = session(a, cards['1'], 'reopen', OPEN + 'down main+2 s1 ok ok')
    sh = st['sh']
    check('reopen-on-wheel', [] if st['start'] == 2 and sh[1] == 1 and sh[7] == 0xfe and sh[4] & 0xff == 9 else
          [f'START {st["start"]}, mode {sh[1]}, cursor | axis {sh[7]:#x}, first value {sh[4] & 0xff} (want 2, 1, 0xfe, 9)'])

    # the tone row (item 5375; frames 12 wheel, 13 Split toning, 14 tone): Shadows +2, the GPU curve and its bench
    st, f, out = session(a, cards['1'], 'tone1', OPEN + 'down down down main+1 main+1', bench=True,
                         watch=symbol(card_elf(a.build), 'gt_grid'))
    sh = st['sh']
    heights = [(sh[16 + c // 4] >> (8 * (c % 4))) & 255 for c in range(49)]
    check('tone-published', [] if sh[0] == MAGIC and sh[1] == 3 and heights == curve(2, 0, 0) else
          [f'mode {sh[1]}, heights {heights}'])
    check('tone-cpu-curve-kept', [] if st['watched'] > 0 else ['the CPU curve was not drawn with GPU.ON 1'])
    b = st.get('bench', {})
    check('tone-bench-drawn', [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('unknown') == 0 else [f'bench {b}'])
    check('tone-bench-picture', curve_faults(out / 'bench.png', heights, True))
    st, f, out = session(a, cards['2'], 'tone2', OPEN + 'down down down main-1', bench=True,
                         watch=symbol(card_elf(a.build), 'gt_grid'))
    sh = st['sh']
    heights = [(sh[16 + c // 4] >> (8 * (c % 4))) & 255 for c in range(49)]
    check('tone-alone', [] if sh[1] == 4 and st['watched'] == 0 and heights == curve(-1, 0, 0) else
          [f'mode {sh[1]}, CPU curve grid ran {st["watched"]} times, heights {heights[:16]}'])
    check('tone-alone-bench', curve_faults(out / 'bench.png', heights, False))
    # the RGB curves row (item 5375 too; dev6): Red Shadows +2, mode 3 with the channel in SH_CUR, the curve in red
    st, f, out = session(a, cards['1'], 'rgb1', OPEN + 'down down down down main+2', bench=True)
    sh = st['sh']
    heights = [(sh[16 + c // 4] >> (8 * (c % 4))) & 255 for c in range(49)]
    check('rgb-published', [] if sh[0] == MAGIC and sh[1] == 3 and sh[7] & 0xff == 1 and heights == curve(2, 0, 0) else
          [f'mode {sh[1]}, cursor {sh[7]:#x} (want channel 1, Red), heights {heights[:16]}'])
    b = st.get('bench', {})
    check('rgb-bench-drawn', [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('unknown') == 0 else [f'bench {b}'])
    check('rgb-bench-red', curve_faults(out / 'bench.png', heights, True, red))
    st, f, out = session(a, cards['2'], 'rgb2', OPEN + 'down down down down info info info main+1', bench=True)
    sh = st['sh']
    heights = [(sh[16 + c // 4] >> (8 * (c % 4))) & 255 for c in range(49)]
    check('rgb-green-alone', [] if sh[1] == 4 and sh[7] & 0xff == 2 and heights == curve(1, 0, 0) else
          [f'mode {sh[1]}, cursor {sh[7]:#x} (want channel 2, Green), heights {heights[:16]}'])
    check('rgb-green-bench', curve_faults(out / 'bench.png', heights, False, green))

    # the Color Mix row (dev6): Red strength +3, hue -2 (mix cell 0x3e), modes 5 / 6, the OM-3 circle and spokes
    st, f, out = session(a, cards['1'], 'mix1', OPEN + 'down ' * 5 + 'main+3 sub+2', bench=True)
    sh = st['sh']
    check('mix-published', [] if sh[0] == MAGIC and sh[1] == 5 and sh[4] == 0x3e and sh[7] & 0xff == 1 else
          [f'mode {sh[1]}, values {sh[4]:#x} (want 0x3e), cursor {sh[7]:#x} (want 1, Red)'])
    check('mix-cc-page-hidden', [] if st['child6'] == 0 else [f'Color Creator\'s page (child 6) visible: {st["child6"]}'])
    b = st.get('bench', {})
    check('mix-bench-drawn', [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('unknown') == 0 else [f'bench {b}'])
    check('mix-bench-picture', mix_faults(out / 'bench.png', 0x3e, 0, True))
    # alone: INFO to Green, strength -2 (the main dial is the strength, the rear dial the hue)
    st, f, out = session(a, cards['2'], 'mix2', OPEN + 'down ' * 5 + 'info main-2', bench=True)
    sh = st['sh']
    check('mix-alone', [] if sh[1] == 6 and sh[4] == 0xe000 and sh[7] & 0xff == 2 else
          [f'mode {sh[1]}, values {sh[4]:#x} (want 0xe000, Green strength -2), cursor {sh[7]:#x} (want 2)'])
    check('mix-alone-bench', mix_faults(out / 'bench.png', 0xe000, 1, False))

    # the WB Compensation row: OM's grid editor from the row, A-B -1 and G-M +2, MENU back on the row (dev12). dev12:
    # the shift is still published, but in the blank mode (11 / 12; the renderer only clears its surface) and the CPU
    # draws OM's own grid pictures (wbprev.s wp_img) with either switch. MENU lays the column out with the WB row
    # already focused, so OM sends no item call and nothing is published until the focus moves (mode 0: the GUI orders
    # no GPU drawing, the CPU grid shows); up / down publishes the edited shift
    wb_keys = OPEN + 'down ' * 9 + 'ok main+1 main+1 sub+1 menu up down'
    for name, card, mode in (('wb1', '1', 11), ('wb2', '2', 12)):
        st, f, out = session(a, cards[card], name, wb_keys, bench=True, watch=symbol(card_elf(a.build), 'wp_img'))
        sh = st['sh']
        check(name + '-published', [] if sh[0] == MAGIC and sh[1] == mode and sh[4] == 0x906 else
              [f'mode {sh[1]} (want {mode}), values {sh[4]:#x} (want 0x906: A-B -1, G-M +2)'])
        check(name + '-cpu-grid', [] if st['watched'] > 0 else [f'OM\'s grid pictures not drawn with GPU.TXT {card}'])
        b = st.get('bench', {})
        blank = frame(out / 'bench.png') if (out / 'bench.png').exists() else None
        # GPU.TXT 1 keeps its calibration marks (corners, white edge); otherwise the surface is empty
        marks = card == '1'
        inner = [r[24 * 4:232 * 4] for r in blank[24:232]] if blank else None
        bad = [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('unknown') == 0 and blank else [f'bench {b}']
        stray = [] if inner is None else [(x + 24, y + 24) for y, r in enumerate(inner) for x in range(len(r) // 4)
                                          if any(r[4 * x:4 * x + 4]) and r[4 * x:4 * x + 3] != b'\xff\xff\xff']
        bad += [] if not stray else [f'drawn inside the marks at {stray[:3]}']   # the probe's white centre cross only
        bad += [] if not blank or marks or not any(any(r) for r in blank) else ['the surface is not blank']
        bad += [] if not blank or not marks or all(near(px(blank, x, y), w, 40) for (x, y), w in CORNERS.items()) else \
            ['no calibration marks with GPU.TXT 1']
        check(name + '-bench', bad)

    # leaving: wheel, Split toning, tone, RGB curves, Color Mix, then the next row: the drawing ends there
    st, f, out = session(a, cards['1'], 'tone-leave', OPEN + 'down ' * 6)
    lines = [ln for ln in (out / 'session.log').read_text().splitlines() if ln.startswith('down:')]
    on = ['FMT_UNMODELLED' in ln for ln in lines]
    # (the row after Color Mix is not item 5375: the GUI ends the drawing itself, as on OM's mode row, and SH_MODE keeps
    # Mix's 5 until the next 5374 / 5375 row; nothing is ordered meanwhile)
    # (dev11: the row after Color Mix is Shading, a slider row: gpu_keep keeps the background on there with the blank
    # mode, so the GUI does not end it; camera, dev10: the screen flashed on this move)
    check('mix-leave-kept', [] if on == [True] * 6 and st['sh'][1] == 11 and st['start'] == 1 else
          [f'background on per row (wheel, Split toning, tone, RGB, Mix, Shading): {on}, mode {st["sh"][1]} (want 11), '
           f'START {st["start"]} (want 1)'])

    # the slider rows (dev11): down to WB, up to Contrast, Sharpness, Shading, Color Mix: the background stays on
    # throughout (one START), Contrast's page is the blank mode, and the bench draws an empty (cleared) surface
    st, f, out = session(a, cards['2'], 'slider-keep', OPEN + 'down ' * 9 + 'up', bench=True)
    lines = [ln for ln in (out / 'session.log').read_text().splitlines() if ln.startswith(('down:', 'up:'))]
    on = ['FMT_UNMODELLED' in ln for ln in lines]
    check('wb-up-kept', [] if on == [True] * 10 and st['start'] == 1 and st['sh'][1] == 12 else
          [f'background on per row (wheel .. WB, then up to Contrast): {on}, START {st["start"]}, mode {st["sh"][1]} '
           '(want 12)'])
    b = st.get('bench', {})
    blank = frame(out / 'bench.png') if (out / 'bench.png').exists() else None
    check('blank-bench', [] if b.get('ret') == 1 and b.get('swaps') == 1 and b.get('unknown') == 0 and blank and
          not any(any(r) for r in blank) else [f'bench {b}, surface empty: {blank is not None and not any(any(r) for r in blank)}'])
    # the mode row has no hook in its item handler (0x60e4a60d): the background still ends there and starts again
    st, f, out = session(a, cards['2'], 'mode-row', OPEN + 'down ' * 10 + 'up')
    lines = [ln for ln in (out / 'session.log').read_text().splitlines() if ln.startswith(('down:', 'up:'))]
    on = ['FMT_UNMODELLED' in ln for ln in lines]
    check('mode-row-ends', [] if on == [True] * 9 + [False, True] and st['start'] == 2 else
          [f'background on per row (wheel .. WB, mode row, WB): {on}, START {st["start"]}'])

    # the status line (dev11): only with GPU.TXT 1 (and after a failed fingerprint), not in normal use ('2')
    shows = symbol(card_elf(a.build), 'gs_show')
    for name, card, want in (('status1', '1', True), ('status2', '2', False)):
        st, f, out = session(a, cards[card], name, OPEN + 'down main+1', watch=shows)
        check(name, [] if (st['watched'] > 0) == want else [f'the status line drawn {st["watched"]} times with GPU.TXT {card}'])

    # the film roll (dev13): no switch file (on since dev14) and the release's LOOKS.BIN (ten looks; "Portra 400" first)
    looks = ROOT / 'releases/v0.3.0-dev12/LOOKS.BIN'
    roll_card = (a.out / 'card-roll').resolve()
    shutil.copytree(cards[None], roll_card)
    shutil.copy(looks, roll_card / 'OM5MOD' / 'LOOKS.BIN')
    first = name_of(looks.read_bytes(), 0)
    # Color Profile 1 on the mode row (no look yet), INFO (look 1), the wheel row, back up to the mode row
    st, f, out = session(a, roll_card, 'roll-none', OPEN.rstrip(), bench=True)
    sh = st['sh']
    check('roll-none-published', [] if sh[1] == 14 and sh[7] & 0xff == 255 and (sh[7] >> 8) & 0xff == 10 and
          sh[4:7] == [0, 0, 0] else [f'mode {sh[1]}, cursor word {sh[7]:#x}, name words {sh[4:7]}'])
    check('roll-none-bench', roll_faults(out / 'bench.png', None))
    st, f, out = session(a, roll_card, 'roll', OPEN + 'info', bench=True)
    sh = st['sh']
    name = b''.join(w.to_bytes(4, 'little') for w in sh[4:7]).rstrip(b'\0')
    check('roll-published', [] if sh[1] == 14 and sh[7] == 10 << 8 and name == first else
          [f'mode {sh[1]}, cursor word {sh[7]:#x} (want look 0 of 10, profile 0), name {name!r} (want {first!r})'])
    check('roll-bench', roll_faults(out / 'bench.png', 0))
    st, f, out = session(a, roll_card, 'roll-step', OPEN + 'info info delete down up')
    lines = [ln for ln in (out / 'session.log').read_text().splitlines()
             if ln.startswith(('right:', 'info:', 'delete:', 'down:', 'up:'))][-5:]
    on = ['FMT_UNMODELLED' in ln for ln in lines]
    sh = st['sh']
    check('roll-info-steps', [] if sh[7] & 0xff == 1 and sh[1] == 14 else
          [f'after INFO twice, the trash button, the wheel and back: cursor word {sh[7]:#x}, mode {sh[1]} (want look 1)'])
    check('roll-kept', [] if on == [True] * 5 and st['start'] == 1 else
          [f'background on per step (INFO, INFO, trash, wheel, mode row): {on}, START {st["start"]} (want 1)'])

    if faults:
        sys.exit('GPU probe g1 checks failed')
    print(f'all {len(names)} GPU probe g1 checks passed')


if __name__ == '__main__':
    main()
