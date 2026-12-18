#!/usr/bin/env python3
"""R5-11 design spike, round 2: five hybrids of ideas 1 (dial and dots), 3 (icon rail) and 5 (clean picture).

    python3 tools/design/r511_round2.py OUT_DIR

Writes OUT_DIR/idea-6.html ... idea-10.html (the owner's review of round 1: 1 and 3 strongest, 5 liked but the
controls must be visible together, 2 and 4 too small and cluttered). Uses r511_mockups.py's drawing parts. Mock-ups
only: nothing here is built."""
import base64
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import r511_mockups as m  # noqa: E402
from r511_mockups import (S, CREAM, MUTED, DIM, GOLD, INK, RAISED, SURFACE, LINE, HUES, TOOLS, SHORT,  # noqa: E402
                          TONE, tone_picture)

# The colours in Studio's order, from red, with a sample recipe's Hue / Saturation / Lightness
ORDER = [3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2]
NAMES = ['Red', 'Magenta', 'Violet', 'Blue', 'Sky', 'Cyan', 'Teal', 'Green', 'Lime', 'Yellow', 'Orange', 'Amber']
HSL = {'H': [1, 0, 0, -1, 0, 0, 0, 2, 0, 0, -1, 0],
       'S': [2, 0, -1, 1, 0, 0, 0, -2, 0, 1, 2, 0],
       'L': [-1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0]}
PROPS = [('H', 'Hue'), ('S', 'Saturation'), ('L', 'Lightness')]


def fmt(v):
    return f'{v:+d}' if v else '0'


def name_pill(s, tool, ctl=None, val=None, x=16, y=14):
    """Tool name (and control and value) in one pill: idea 5's"""
    w = 52 + len(tool) * 11.5 + ((len(ctl) + len(val)) * 11 + (30 if val else 20) if ctl else 0)
    s.glass(x, y, w, 44, r=22, op=0.84)
    s.icon(TOOLS.index(tool), x + 24, y + 22, 10, GOLD)
    s.text(x + 44, y + 30, 20, CREAM, tool)
    if ctl:
        s.text(x + 52 + len(tool) * 11.5, y + 30, 20, GOLD, f'{ctl} {val}'.strip())
    return s


def matrix(s, sel_col=0, sel_row='S', y=250, faded=False, left=10):
    """Colour by HSL and HSL by colour at once: 12 colours across, H S L down"""
    if faded:
        s.add('<g opacity="0.35">')
    s.glass(left, y, 710 - left, 470 - y, r=16, op=0.88)
    name = NAMES[sel_col]
    prop = dict(PROPS)[sel_row]
    s.text(left + 18, y + 32, 21, CREAM, name).text(left + 30 + len(name) * 12, y + 32, 21, MUTED, '·')
    s.text(left + 48 + len(name) * 12, y + 32, 21, GOLD, prop)
    s.text(692, y + 33, 26, GOLD, fmt(HSL[sel_row][sel_col]), anchor='end')
    x0 = left + 50
    cw = (704 - x0) / 12
    s.add(f'<rect x="{x0 + sel_col * cw}" y="{y + 46}" width="{cw - 4}" height="{470 - y - 56}" rx="8" '
          f'fill="{RAISED}"/>')
    for c in range(12):
        x = x0 + c * cw
        s.add(f'<rect x="{x + 6}" y="{y + 54}" width="{cw - 16}" height="16" rx="4" fill="{HUES[ORDER[c]]}"/>')
    for r, (k, _) in enumerate(PROPS):
        ry = y + 110 + r * 46
        on_row = k == sel_row
        s.text(left + 20, ry, 20, GOLD if on_row else MUTED, k, anchor='middle')
        for c in range(12):
            v = HSL[k][c]
            on = on_row and c == sel_col
            cx = x0 + c * cw + (cw - 4) / 2
            if on:
                s.add(f'<rect x="{cx - 22}" y="{ry - 25}" width="44" height="34" rx="8" fill="none" stroke="{GOLD}" '
                      'stroke-width="2.5"/>')
            s.text(cx, ry, 20, GOLD if on else (CREAM if v else DIM), fmt(v) if v else '·', anchor='middle')
    if faded:
        s.add('</g>')
    return s


def tone_grid(s, sel=1, y=290, faded=False):
    """The tone curve's seven controls at once, two rows of four"""
    if faded:
        s.add('<g opacity="0.55">')
    s.glass(10, y, 700, 470 - y, r=16, op=0.88)
    cw, ch = 166, (470 - y - 30) / 2
    for i, (n, v) in enumerate(TONE):
        cx, cy = 22 + (i % 4) * (cw + 6), y + 10 + (i // 4) * (ch + 8)
        on = i == sel
        s.add(f'<rect x="{cx}" y="{cy}" width="{cw}" height="{ch}" rx="10" fill="{RAISED if on else SURFACE}" '
              f'stroke="{GOLD if on else LINE}" stroke-width="{2.5 if on else 1}"/>')
        s.text(cx + 14, cy + 30, 19, GOLD if on else CREAM, n)
        s.text(cx + cw - 14, cy + ch - 14, 24, GOLD if on else CREAM, v, anchor='end')
    if faded:
        s.add('</g>')
    return s


def carousel(s, prev, cur, nxt, y=70):
    s.glass(150, y, 420, 64, r=32, op=0.9)
    s.text(205, y + 41, 18, MUTED, f'‹ {prev}', anchor='middle', op=0.8)
    s.text(360, y + 43, 26, CREAM, cur, anchor='middle')
    return s.text(515, y + 41, 18, MUTED, f'{nxt} ›', anchor='middle', op=0.8)


# ------------------------------------------------------------------------------------------------- 6

def idea6():
    """Dots and a whole-tool panel (1 + 5)"""
    a = S().dots(7, 1).live()
    name_pill(a, 'Colour')
    matrix(a, 0, 'S')
    b = S().dots(7, 4).live()
    name_pill(b, 'Tone curve')
    b.curve(484, 72, 220, 206, sel=1)
    tone_grid(b, 1)
    c = S(dim=0.1).dots(7, 4).live()
    carousel(c, 'White balance', 'Tone curve', 'Colour mix')
    tone_grid(c, 1, faded=True)
    d = S(dim=0.25).dots(7, 1).live()
    name_pill(d, 'Colour')
    matrix(d, 0, 'S')
    d.gesture(150, 190, 330, 190, 'Swipe the picture: next tool', lx=240, ly=160)
    d.gesture(455, 399, 0, 0, 'Tap a cell: that control', tap=True, lx=470, ly=232)
    d.gesture(342, 36, 0, 0, 'Tap a dot: that tool', tap=True, lx=342, ly=96)
    return ('Idea 6 · Dots, and the whole tool at once',
            'Idea 1\'s rear dial and dots, idea 5\'s clean top half: the picture stays open above, and the lower '
            'panel shows every control of the tool at once, Colour as a grid of colour by Hue, Saturation, Lightness.',
            [(a, 'Colour: all twelve colours by H, S, L; Red\'s Saturation picked'),
             (b, 'Tone curve: all seven controls in two rows, no scrolling'),
             (c, 'Rear dial: the names slide past, the panel follows'),
             (d, 'Touch: swipe the picture, tap a cell or a dot')],
            ['Rear dial: tool', 'Front dial: the value', '◀ ▶ ▲ ▼: move round the grid (a colour, a property)',
             'MENU: back to the recipe'],
            ['Swipe across the picture: next tool', 'Tap a dot: that tool', 'Tap a cell: that control; slide on '
             'it: adjust'],
            ['Every value of the tool visible: read Saturation across all colours, or Red\'s H S L, at a glance',
             'No hidden controls, no chevrons', 'Large text: one number per cell'],
            ['The panel covers the lower 40 % of the picture', 'Colour\'s wheel gives way to the grid (the swatches '
             'stand in)', 'Rear dial as tool: the dials-change-values rule bends'])


# ------------------------------------------------------------------------------------------------- 7

def slim_rail(s, at, focus=False, names=False):
    w = 200 if names else 52
    s.glass(8, 70, w, 7 * 52 + 8, r=14, op=0.9 if names else 0.8, stroke=GOLD if focus else LINE,
            sw=2 if focus else 1.2)
    for i in range(7):
        cy = 70 + 4 + i * 52 + 26
        on = i == at
        if on:
            s.add(f'<rect x="12" y="{cy - 22}" width="{w - 8}" height="44" rx="10" fill="{RAISED}"/>')
            s.add(f'<rect x="9" y="{cy - 14}" width="4" height="28" rx="2" fill="{GOLD}"/>')
        s.icon(i, 34, cy, 12, GOLD if on else (CREAM if focus else MUTED))
        if names:
            s.text(60, cy + 7, 19, GOLD if on else CREAM, TOOLS[i])
    return s


def side_list(s, rows, sel, head=None, x=444, y=70, rh=None, faded=False, sel_col=None):
    """The tool's controls as one list on the right: every control at once"""
    if faded:
        s.add('<g opacity="0.4">')
    h = 470 - y
    s.glass(x, y, 704 - x, h, r=14, op=0.9)
    top = y + 10
    if head:
        for j, t in enumerate(head):
            s.text(x + 150 + j * 44, y + 30, 17, GOLD if j == sel_col else MUTED, t, anchor='middle')
        top = y + 42
    rh = rh or (h - (top - y) - 10) / len(rows)
    for i, row in enumerate(rows):
        ry = top + i * rh
        on = i == sel
        if on:
            s.add(f'<rect x="{x + 6}" y="{ry}" width="{704 - x - 12}" height="{rh - 2}" rx="8" fill="{RAISED}" '
                  f'stroke="{GOLD}" stroke-width="2"/>')
        if head:
            n, sw, vals = row
            s.add(f'<rect x="{x + 16}" y="{ry + rh / 2 - 7}" width="14" height="14" rx="4" fill="{sw}"/>')
            s.text(x + 38, ry + rh / 2 + 6, 17, CREAM, n)
            for j, v in enumerate(vals):
                hot = on and j == sel_col
                s.text(x + 150 + j * 44, ry + rh / 2 + 6, 17, GOLD if hot else (CREAM if v else DIM),
                       fmt(v) if v else '·', anchor='middle')
        else:
            n, v = row
            s.text(x + 18, ry + rh / 2 + 7, 20, GOLD if on else CREAM, n)
            s.text(704 - 18, ry + rh / 2 + 8, 22, GOLD if on else CREAM, v, anchor='end')
    if faded:
        s.add('</g>')
    return s


def colour_rows():
    return [(NAMES[c], HUES[ORDER[c]], [HSL[k][c] for k, _ in PROPS]) for c in range(12)]


def idea7():
    """Slim rail, list beside (3 + 5)"""
    a = slim_rail(S(), 1)
    a.live()
    side_list(a, colour_rows(), 0, head=['H', 'S', 'L'], sel_col=1)
    name_pill(a, 'Colour', 'Saturation', '+2', x=70)
    b = slim_rail(S(), 4).live()
    name_pill(b, 'Tone curve', 'Shadows', '+2', x=70)
    side_list(b, TONE, 1, y=70)
    c = slim_rail(S(dim=0.25), 4, focus=True, names=True).live()
    side_list(c, TONE, 1, faded=True)
    d = slim_rail(S(dim=0.3), 4).live()
    side_list(d, TONE, 1)
    d.gesture(34, 152, 0, 0, 'Tap an icon: that tool', tap=True, lx=72, ly=158, anchor='start')
    d.gesture(470, 166, 640, 166, 'Slide a row: adjust', lx=432, ly=214, anchor='end')
    d.gesture(8, 458, 200, 458, 'Swipe in from the edge: names', lx=72, ly=420, anchor='start')
    return ('Idea 7 · Slim rail, every control in a list',
            'Idea 3\'s rail thinned to icons, idea 5\'s list kept on screen: tools on the left, all of the tool\'s '
            'controls on the right, the picture open between them.',
            [(a, 'Colour: twelve colours by H, S, L down the right'), (b, 'Tone curve: all seven in one list'),
             (c, '◀ from the list: the rail opens with names'), (d, 'Touch: tap an icon, slide a row')],
            ['◀ from the list: the rail (names show); ▲ ▼ tool; ▶ back', '▲ ▼ in the list: control; ◀ ▶ a column '
             '(Colour)', 'Dials: values', 'MENU: back to the recipe'],
            ['Tap an icon: that tool', 'Swipe in from the left edge: the rail with names', 'Tap a row: that '
             'control; slide along it: adjust'],
            ['Every control visible, in large text', 'The middle of the picture stays clear', 'Closest to the camera\'s '
             'own editor (icons on the left)'],
            ['About 300 px of width covered at the sides', 'The tool\'s picture (wheel, curve) has no room: it would '
             'show only on request', 'The list is tall: Colour\'s 12 rows at 17 px'])


# ------------------------------------------------------------------------------------------------- 8

def rim_wheel(s, cx, cy, r, sel=0, prop=None):
    """The wheel as the control: picked colour marked; with prop, that property's value for every colour on the rim"""
    import math
    s.wheel(cx, cy, r, sel=ORDER[sel])
    for c in range(12):
        if any(HSL[k][c] for k, _ in PROPS):
            a = math.radians(ORDER[c] * 30 - 90)
            s.add(f'<circle cx="{cx + r * 0.42 * math.cos(a):.1f}" cy="{cy + r * 0.42 * math.sin(a):.1f}" r="4" '
                  f'fill="{GOLD}"/>')
        if prop:
            a = math.radians(ORDER[c] * 30 - 90)
            v = HSL[prop][c]
            s.text(cx + (r + 30) * math.cos(a), cy + (r + 30) * math.sin(a) + 7, 20,
                   GOLD if c == sel else (CREAM if v else DIM), fmt(v) if v else '·', anchor='middle')
    return s


def idea8():
    """The picture is the control (1 + visual)"""
    a = S().dots(7, 1).live()
    name_pill(a, 'Colour')
    rim_wheel(a, 560, 270, 120, sel=0)
    a.glass(16, 250, 250, 210, r=16, op=0.9)
    a.add(f'<rect x="32" y="268" width="22" height="22" rx="6" fill="{HUES[3]}"/>')
    a.text(66, 287, 24, CREAM, 'Red')
    for i, (k, n) in enumerate(PROPS):
        on = k == 'S'
        y = 330 + i * 42
        if on:
            a.add(f'<rect x="26" y="{y - 28}" width="230" height="38" rx="8" fill="{RAISED}" stroke="{GOLD}" '
                  'stroke-width="2"/>')
        a.text(38, y, 20, GOLD if on else CREAM, n).text(244, y, 22, GOLD if on else CREAM, fmt(HSL[k][0]),
                                                         anchor='end')
    b = S(dim=0.2).dots(7, 1).live()
    name_pill(b, 'Colour', 'Saturation', '', x=16)
    rim_wheel(b, 430, 250, 120, sel=0, prop='S')
    b.glass(16, 420, 330, 44, r=22, op=0.88)
    b.text(32, 449, 18, CREAM, '▲ ▼  Hue · Saturation · Lightness')
    c = S().dots(7, 4).live()
    name_pill(c, 'Tone curve')
    c.curve(180, 70, 360, 330, sel=1, box=True)
    for (n, v), (px, py) in zip(TONE[:5], [(194, 386), (281, 300), (360, 230), (447, 160), (526, 92)]):
        on = n == 'Shadows'
        w = len(n) * 10 + 46
        bx = px + 14 if px < 460 else px - w - 14
        c.glass(bx, py - 16, w, 32, r=16, op=0.92, stroke=GOLD if on else LINE, sw=2 if on else 1)
        c.text(bx + 12, py + 6, 16, GOLD if on else CREAM, f'{n} {v}')
    c.glass(560, 330, 144, 90, r=14, op=0.9)
    c.text(576, 362, 17, CREAM, 'Contrast').text(690, 362, 19, CREAM, '+1', anchor='end')
    c.text(576, 402, 17, CREAM, 'Points').text(690, 402, 17, MUTED, 'None', anchor='end')
    d = S(dim=0.3).dots(7, 1).live()
    name_pill(d, 'Colour')
    rim_wheel(d, 520, 270, 130, sel=0)
    d.gesture(640, 230, 600, 360, 'Drag round the wheel: colour', lx=420, ly=448)
    d.gesture(150, 330, 150, 220, 'Drag up / down: the value', lx=150, ly=380)
    d.gesture(342, 36, 0, 0, 'Tap a dot: that tool', tap=True, lx=342, ly=96)
    return ('Idea 8 · The picture is the control',
            'Dial and dots for the tool (idea 1), but each tool drawn as one large picture with its values on it: '
            'the colour wheel, the tone curve. No rows of chips.',
            [(a, 'Colour by HSL: Red picked on the wheel, its H, S, L beside it'),
             (b, 'HSL by colour: ▲▼ to Saturation, every colour\'s value round the rim'),
             (c, 'Tone curve: values labelled on the curve itself'), (d, 'Touch: drag round the wheel, drag a value')],
            ['Rear dial: tool', '◀ ▶: round the wheel (colour), along the curve (point)', '▲ ▼: Hue, Saturation, '
             'Lightness; at the top, the rim view', 'Front dial: the value'],
            ['Drag round the wheel: colour', 'Drag up / down anywhere: the value', 'Tap a dot: that tool'],
            ['Most visual: the controls are the tool\'s own picture', 'Both views the owner asked for: a colour\'s HSL, '
             'and one property across all colours', 'Less chrome than ideas 2 and 4'],
            ['Each tool needs its own drawing (Detail, WB are not pictures)', 'Covers the middle of the picture',
             'The most new drawing code in CADCOLOR'])


# ------------------------------------------------------------------------------------------------- 9

SUMMARY = [('Base', 'Portra 400'), ('Colour', '5 colours'), ('Split tone', 'Warm / cool'), ('White balance', '5300 K'),
           ('Tone curve', 'Shadows +2'), ('Colour mix', 'Off'), ('Detail', 'Grain 1')]


def overview(s, sel=4, head=True):
    """Every tool as a tile with what it is doing"""
    if head:
        s.text(360, 44, 18, MUTED, 'PORTRA 400 · EVERY TOOL', anchor='middle')
    for i, (n, sm) in enumerate(SUMMARY):
        col, rw = i % 4, i // 4
        x, y = 22 + col * 172 + (86 if rw else 0), 66 + rw * 196
        on = i == sel
        s.glass(x, y, 160, 184, r=16, op=0.92, stroke=GOLD if on else LINE, sw=3 if on else 1.2)
        if i == 1:
            s.wheel(x + 80, y + 62, 40, sel=3, disc=False)
        elif i == 4:
            s.curve(x + 30, y + 16, 100, 96, sel=1, box=False)
        else:
            s.icon(i, x + 80, y + 62, 28, GOLD if on else CREAM)
        s.text(x + 80, y + 138, 18, GOLD if on else CREAM, n, anchor='middle')
        s.text(x + 80, y + 164, 16, MUTED if sm == 'Off' else CREAM, sm, anchor='middle')
    return s


def idea9():
    """Overview, then the tool (5's grid + 1)"""
    a = overview(S(dim=0.55))
    b = S().dots(7, 4).live()
    name_pill(b, 'Tone curve')
    b.curve(484, 72, 220, 206, sel=1)
    tone_grid(b, 1)
    c = S().dots(7, 1).live()
    name_pill(c, 'Colour')
    matrix(c, 0, 'S')
    d = overview(S(dim=0.55), sel=-1, head=False)
    d.gesture(188, 324, 0, 0, 'Tap a tile: open it', tap=True, lx=188, ly=470)
    d.gesture(274, 128, 0, 0, 'Hold a tile: reset it', tap=True, lx=274, ly=44)
    return ('Idea 9 · Overview first, then the tool',
            'A recipe\'s tools on one page, each tile with its own summary (idea 5\'s grid, made useful). Open one and '
            'the rear dial and dots move between them (idea 1), every control visible.',
            [(a, 'The overview: what each tool is doing, at a glance'), (b, 'In a tool: every control visible, '
             'dots for where you are'), (c, 'Rear dial: the next tool, without the overview'),
             (d, 'Touch: tap a tile to open; hold to reset')],
            ['From the recipe: ▶ opens the overview', '◀ ▶ ▲ ▼ + OK: a tool', 'In a tool: rear dial next tool; '
             'MENU back to the overview', 'Front dial: the value'],
            ['Tap a tile: that tool', 'Hold a tile: reset it', 'In a tool: swipe the picture for the next'],
            ['The overview answers "what have I changed?"', 'Replaces today\'s tool list with something richer',
             'Two levels, both simple'],
            ['One more page than idea 6', 'The overview hides Live View (dimmed)', 'Summaries need wording per tool'])


# ------------------------------------------------------------------------------------------------- 10

def idea10():
    """Chrome that steps back (3 + 5 + 1)"""
    a = slim_rail(S(), 1, focus=False).live()
    name_pill(a, 'Colour', 'Saturation', '+2', x=70)
    matrix(a, 0, 'S', left=70)
    b = S()
    name_pill(b, 'Colour', 'Saturation', '+2')
    b.dots(7, 1, cx=640, y=36)
    c = slim_rail(S(dim=0.1), 4, focus=True).live()
    c.glass(70, 286, 160, 44, r=12, op=0.92)
    c.text(84, 315, 20, CREAM, 'Tone curve')
    d = S(dim=0.25)
    name_pill(d, 'Colour', 'Saturation', '+2')
    d.dots(7, 1, cx=640, y=36)
    d.gesture(360, 240, 0, 0, 'Tap the picture: controls on / off', tap=True, lx=360, ly=300)
    d.gesture(470, 420, 640, 420, 'Swipe: adjust', lx=555, ly=380)
    return ('Idea 10 · Chrome that steps back',
            'Full controls while you work (rail and the whole-tool panel), the clean picture of idea 5 when you '
            'stop: after a moment only one pill and the dots stay. Any key brings it all back.',
            [(a, 'Working: rail, the whole tool, the value'), (b, 'Two seconds idle: the picture, one pill, the dots'),
             (c, 'Rear dial from clean: the rail flashes, the next tool named'),
             (d, 'Touch: tap the picture to show or hide')],
            ['Any key: the controls come back where you were', 'Rear dial: tool (the rail shows while turning)',
             '◀ ▶ ▲ ▼ and the front dial as idea 6', 'INFO: hold the controls on (no fading)'],
            ['Tap the picture: controls on / off', 'Swipe left / right on the clean picture: adjust the pill\'s '
             'control', 'Tap an icon or a cell: as ideas 6 and 7'],
            ['The best of both: all controls while editing, all picture while judging', 'Judging the look needs the '
             'whole frame', 'Builds on idea 6 or 7 (a setting, not a rebuild)'],
            ['Things that move by themselves can annoy: needs a setting', 'Fading costs drawing time on the camera',
             'One more state to explain'])


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    out.mkdir(parents=True, exist_ok=True)
    m.PHOTO_URI = 'data:image/jpeg;base64,' + base64.b64encode(m.PHOTO.read_bytes()).decode()
    for n, f in zip(range(6, 11), (idea6, idea7, idea8, idea9, idea10)):
        p = out / f'idea-{n}.html'
        p.write_text(m.page(n, f(), of='round 2, mock-up {n} (2026-12-10)'), encoding='utf-8')
        print(p)


if __name__ == '__main__':
    main()
