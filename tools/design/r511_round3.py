#!/usr/bin/env python3
"""R5-11 design spike, round 3: idea 11, the owner's combination of 7 and 8 with one visual, gradient sliders.

    python3 tools/design/r511_round3.py OUT_DIR

Rail and the written controls on the left (keys, exact numbers); on the right, the tool as gradient sliders that
show what they do (colour, lightness, warmth), to drag or to step with the dials. Mock-ups only: nothing is built."""
import base64
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import r511_mockups as m  # noqa: E402
from r511_mockups import S, CREAM, MUTED, DIM, GOLD, INK, RAISED, SURFACE, LINE, TONE  # noqa: E402
from r511_round2 import slim_rail, name_pill, NAMES, HSL, PROPS, fmt  # noqa: E402

# Each colour's hue in degrees, in Studio's order from red
HUE = [0, 320, 280, 230, 205, 185, 165, 120, 85, 55, 30, 15]
_gid = [0]
VIEWS = ('One colour', 'All colours')   # round 5 on: Wheel too
GLASS = True            # round 4 on: the panel (with its title) is drawn once by the screen


def grad(s, stops, up=False):
    """A left-to-right (or bottom-to-top) gradient; returns its fill reference"""
    _gid[0] += 1
    gid = f'g{_gid[0]}'
    st = ''.join(f'<stop offset="{o}" stop-color="{c}"/>' for o, c in stops)
    d = ' x1="0" y1="1" x2="0" y2="0"' if up else ''
    s.add(f'<defs><linearGradient id="{gid}"{d}>{st}</linearGradient></defs>')
    return f'url(#{gid})'


def hsl(h, sat, li):
    return f'hsl({h % 360:.0f},{max(0, min(100, sat)):.0f}%,{max(0, min(100, li)):.0f}%)'


def edited(c):
    return hsl(HUE[c] + HSL['H'][c] * 8, 72 + HSL['S'][c] * 9, 50 + HSL['L'][c] * 7)


def gslider(s, x, y, w, label, value, stops, v, sel=False, lo=-3, hi=3, pos=None, h=24):
    """A gradient slider: name and value above, the bar shows what moving it does"""
    s.text(x, y, 18, GOLD if sel else CREAM, label).text(x + w, y, 20, GOLD if sel else CREAM, value, anchor='end')
    by = y + 14
    s.add(f'<rect x="{x}" y="{by}" width="{w}" height="{h}" rx="{h / 2}" fill="{grad(s, stops)}" '
          f'stroke="{GOLD if sel else LINE}" stroke-width="{2.5 if sel else 1}"/>')
    s.add(f'<line x1="{x + w / 2}" y1="{by - 4}" x2="{x + w / 2}" y2="{by + h + 4}" stroke="{CREAM}" stroke-width="1.5" '
          'opacity="0.5"/>')
    p = pos if pos is not None else (v - lo) / (hi - lo)
    tx = x + 12 + (w - 24) * p
    return s.add(f'<circle cx="{tx:.1f}" cy="{by + h / 2}" r="{(14 if sel else 12) * min(1, h / 20)}" fill="{CREAM}" stroke="{INK}" '
                 'stroke-width="2.5"/>')


def colour_list(s, sel=0, col=1, x=68, w=236, y=70):
    s.glass(x, y, w, 400, r=14, op=0.86)
    for j, t in enumerate('HSL'):
        s.text(x + 128 + j * 40, y + 28, 17, GOLD if j == col else MUTED, t, anchor='middle')
    rh = (400 - 52) / 12
    for i in range(12):
        ry = y + 40 + i * rh
        on = i == sel
        if on:
            s.add(f'<rect x="{x + 5}" y="{ry}" width="{w - 10}" height="{rh - 1}" rx="7" fill="{RAISED}" '
                  f'stroke="{GOLD}" stroke-width="2"/>')
        s.add(f'<rect x="{x + 13}" y="{ry + rh / 2 - 7}" width="14" height="14" rx="4" fill="{edited(i)}"/>')
        s.text(x + 34, ry + rh / 2 + 6, 17, CREAM, NAMES[i])
        for j, (k, _) in enumerate(PROPS):
            v = HSL[k][i]
            s.text(x + 128 + j * 40, ry + rh / 2 + 6, 17, GOLD if on and j == col else (CREAM if v else DIM),
                   fmt(v) if v else '·', anchor='middle')
    return s


def plain_list(s, rows, sel, x=68, w=236, y=70):
    s.glass(x, y, w, 400, r=14, op=0.86)
    rh = (400 - 16) / len(rows)
    for i, (n, v) in enumerate(rows):
        ry = y + 8 + i * rh
        on = i == sel
        if on:
            s.add(f'<rect x="{x + 5}" y="{ry}" width="{w - 10}" height="{rh - 2}" rx="8" fill="{RAISED}" '
                  f'stroke="{GOLD}" stroke-width="2"/>')
        s.text(x + 16, ry + rh / 2 + 7, 19, GOLD if on else CREAM, n)
        s.text(x + w - 14, ry + rh / 2 + 8, 20, GOLD if on else CREAM, v, anchor='end')
    return s


def view_toggle(s, all_colours, x=316, w=388, y=70):
    """INFO (or a tap) swaps the right-hand picture: one colour's H S L, or one property for every colour"""
    if GLASS:
        s.glass(x, y, w, 400, r=14, op=0.86)
    hw = (w - 24) / len(VIEWS)
    s.add(f'<rect x="{x + 12}" y="{y + 10}" width="{w - 24}" height="36" rx="18" fill="{INK}" fill-opacity="0.6" '
          f'stroke="{LINE}"/>')
    for i, t in enumerate(VIEWS):
        on = i == int(all_colours)
        if on:
            s.add(f'<rect x="{x + 14 + i * hw}" y="{y + 12}" width="{hw - 4}" height="32" rx="16" fill="{GOLD}"/>')
        s.text(x + 12 + i * hw + hw / 2, y + 34, 17, INK if on else CREAM, t, anchor='middle')
    return s


def hsl_stops(k, h):
    return {'H': [(0, hsl(h - 45, 75, 52)), (0.5, hsl(h, 75, 52)), (1, hsl(h + 45, 75, 52))],
            'S': [(0, hsl(h, 0, 50)), (1, hsl(h, 95, 50))],
            'L': [(0, hsl(h, 70, 12)), (0.5, hsl(h, 70, 50)), (1, hsl(h, 70, 88))]}[k]


def colour_visual(s, sel=0, prop='S', x=316, w=388, y=70):
    """One colour: the colours as swatches (before over after), then the picked colour's H, S, L as sliders"""
    view_toggle(s, False, x, w, y)
    sw = (w - 24 - 11 * 4) / 12
    for c in range(12):
        sx = x + 12 + c * (sw + 4)
        s.add(f'<rect x="{sx:.1f}" y="{y + 62}" width="{sw:.1f}" height="10" rx="3" fill="{hsl(HUE[c], 72, 50)}" '
              'opacity="0.75"/>')
        s.add(f'<rect x="{sx:.1f}" y="{y + 74}" width="{sw:.1f}" height="24" rx="4" fill="{edited(c)}"/>')
        if c == sel:
            s.add(f'<rect x="{sx - 3:.1f}" y="{y + 58}" width="{sw + 6:.1f}" height="44" rx="6" fill="none" '
                  f'stroke="{GOLD}" stroke-width="2.5"/>')
    for i, (k, n) in enumerate(PROPS):
        gslider(s, x + 16, y + 150 + i * 82, w - 32, f'{NAMES[sel]} {n.lower()}' if i == 0 else n,
                fmt(HSL[k][sel]), hsl_stops(k, HUE[sel]), HSL[k][sel], sel=k == prop)
    return s


def all_colours_visual(s, sel=0, prop='S', x=316, w=388, y=70):
    """All colours: H S L tabs on top, then one vertical gradient slider per colour for that property"""
    view_toggle(s, True, x, w, y)
    tw = (w - 24) / 3
    for i, (k, n) in enumerate(PROPS):
        on = k == prop
        tx = x + 12 + i * tw
        s.text(tx + tw / 2, y + 84, 18, GOLD if on else MUTED, n, anchor='middle')
        if on:
            s.add(f'<rect x="{tx + 16}" y="{y + 92}" width="{tw - 32}" height="3" rx="1.5" fill="{GOLD}"/>')
    s.add(f'<line x1="{x + 12}" y1="{y + 100}" x2="{x + w - 12}" y2="{y + 100}" stroke="{LINE}"/>')
    cw = (w - 24) / 12
    top, bot = y + 142, y + 360
    for c in range(12):
        cx = x + 12 + c * cw + cw / 2
        v = HSL[prop][c]
        on = c == sel
        if on:
            s.add(f'<rect x="{cx - cw / 2 + 1:.1f}" y="{y + 108}" width="{cw - 2:.1f}" height="{bot - y - 108 + 34}" '
                  f'rx="8" fill="{RAISED}" stroke="{GOLD}" stroke-width="2"/>')
        s.text(cx, y + 130, 16, GOLD if on else (CREAM if v else DIM), fmt(v) if v else '·', anchor='middle')
        s.add(f'<rect x="{cx - 8:.1f}" y="{top}" width="16" height="{bot - top}" rx="8" '
              f'fill="{grad(s, hsl_stops(prop, HUE[c]), up=True)}"/>')
        s.add(f'<line x1="{cx - 12:.1f}" y1="{(top + bot) / 2}" x2="{cx + 12:.1f}" y2="{(top + bot) / 2}" '
              f'stroke="{CREAM}" stroke-width="1.5" opacity="0.5"/>')
        ty = bot - 10 - (bot - top - 20) * (v + 3) / 6
        s.add(f'<circle cx="{cx:.1f}" cy="{ty:.1f}" r="{11 if on else 9}" fill="{CREAM}" stroke="{INK}" '
              'stroke-width="2.5"/>')
        s.add(f'<rect x="{cx - 10:.1f}" y="{bot + 8}" width="20" height="8" rx="3" fill="{hsl(HUE[c], 72, 50)}" '
              'opacity="0.75"/>')                                      # before, over after
        s.add(f'<rect x="{cx - 10:.1f}" y="{bot + 18}" width="20" height="14" rx="4" fill="{edited(c)}"/>')
    return s


def rail_name(s, at, name):
    """While the rail is moving: the tool's name beside its icon, gone a moment after"""
    cy = 70 + 4 + at * 52 + 26
    s.glass(66, cy - 24, len(name) * 12 + 40, 48, r=12, op=0.96, stroke=GOLD, sw=2)
    return s.text(84, cy + 8, 22, CREAM, name)


def tone_visual(s, sel=1, x=316, w=388, y=70):
    s.curve(x, y, w, 400, sel=sel)
    px, py = x + 14 + (w - 28) * 0.25, y + 14 + (400 - 28) * 0.70
    s.glass(px + 16, py - 52, 140, 36, r=18, op=0.95, stroke=GOLD, sw=2)
    return s.text(px + 86, py - 28, 17, GOLD, f'{TONE[sel][0]} {TONE[sel][1]}', anchor='middle')


WB_ROWS = [('Mode', 'Kelvin'), ('Kelvin', '5300 K'), ('Amber · Blue', '+1'), ('Green · Magenta', '0')]


def wb_visual(s, sel=1, x=316, w=388, y=70):
    s.glass(x, y, w, 400, r=14, op=0.86)
    s.text(x + 16, y + 34, 18, MUTED, 'Kelvin, as the camera')
    gslider(s, x + 16, y + 92, w - 32, 'Kelvin', '5300 K',
            [(0, '#6f9cff'), (0.45, '#f4f1ea'), (1, '#ffa040')], 0, sel=sel == 1, pos=0.42)
    gslider(s, x + 16, y + 192, w - 32, 'Amber · Blue', '+1', [(0, '#e8a040'), (0.5, '#d8d8d8'), (1, '#5a8cf0')], 1,
            sel=sel == 2)
    gslider(s, x + 16, y + 292, w - 32, 'Green · Magenta', '0', [(0, '#4cc070'), (0.5, '#d8d8d8'), (1, '#d050c0')],
            0, sel=sel == 3)
    return s


def idea11():
    a = slim_rail(S(), 1).live()
    name_pill(a, 'Colour', 'Red saturation', '+2', x=70)
    colour_list(a, 0, 1)
    colour_visual(a, 0, 'S')
    b = slim_rail(S(), 1).live()
    name_pill(b, 'Colour', 'Red saturation', '+2', x=70)
    colour_list(b, 0, 1)
    all_colours_visual(b, 0, 'S')
    c = slim_rail(S(), 4).live()
    name_pill(c, 'Tone curve', 'Shadows', '+2', x=70)
    plain_list(c, TONE, 1)
    tone_visual(c, 1)
    d = S().live()
    d.add('<g opacity="0.4">')
    plain_list(d, WB_ROWS, 1)
    wb_visual(d, 1)
    d.add('</g>')
    slim_rail(d, 3, focus=True)
    rail_name(d, 3, 'White balance')
    e = slim_rail(S(), 3).live()
    name_pill(e, 'White balance', 'Kelvin', '5300 K', x=70)
    plain_list(e, WB_ROWS, 1)
    wb_visual(e, 1)
    f = slim_rail(S(dim=0.25), 1).live()
    colour_list(f, 6, 1)
    all_colours_visual(f, 6, 'S')
    f.gesture(676, 98, 0, 0, 'Tap: one colour / all colours', tap=True, lx=215, ly=40)
    f.gesture(529, 400, 529, 260, 'Drag a colour\'s slider', lx=500, ly=40)
    return ('Idea 11 · Rail, the written controls, one visual',
            'Ideas 7 and 8 combined (the owner\'s pick): the rail and every control in writing on the left, '
            'exact numbers for the keys; on the right the tool drawn to touch, gradient sliders that show what '
            'they do. Colour has two views of the same grid: one colour\'s H S L, or one property for all colours.',
            [(a, 'One colour: twelve swatches (before over after), Red\'s H S L as sliders'),
             (b, 'All colours (INFO): H S L tabs on top, one slider per colour; Saturation shown'),
             (c, 'Tone curve: the list left, the curve right, the point picked in both'),
             (d, 'Moving along the rail: the tool\'s name shows, then goes'),
             (e, 'White balance: warm to cool, amber to blue, green to magenta'),
             (f, 'Touch: tap the switch, drag a colour\'s slider')],
            ['▲ ▼: a row in the list (a colour); ◀ ▶: a column (H S L), in both views', 'INFO: one colour / all '
             'colours (the keys stay the same)', '◀ from the first column: the rail; its names show while moving',
             'Front dial: the value; rear dial: next colour or curve point (never the tool)'],
             ['Tap the switch: one colour / all colours', 'Tap a swatch, a tab or a row: that colour, property or '
             'control', 'Drag a slider or a curve point: adjust', 'Tap the picture: panels on / off (also on idle)'],
            ['One visual language: every tool a set of sliders that show their effect',
             'Both readings: a colour\'s H S L (sliders), every colour at once (swatches, list)',
             'Right side under the right thumb; numbers stay for the keys', 'Dials keep the round-14 rule'],
            ['Panels cover most of the frame: needs translucency and the hide (idle, INFO, tap)',
             'Gradients cost drawing time: drawn once per colour, only the thumb moves',
             'The colour list and the swatches say the same twice: one may go after a camera test'])


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    out.mkdir(parents=True, exist_ok=True)
    m.PHOTO_URI = 'data:image/jpeg;base64,' + base64.b64encode(m.PHOTO.read_bytes()).decode()
    p = out / 'idea-11.html'
    p.write_text(m.page(11, idea11(), of='round 3, mock-up {n} (2026-12-11)'), encoding='utf-8')
    print(p)


if __name__ == '__main__':
    main()
