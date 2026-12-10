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


def grad(s, stops):
    """A left-to-right gradient; returns its fill reference"""
    _gid[0] += 1
    gid = f'g{_gid[0]}'
    st = ''.join(f'<stop offset="{o}" stop-color="{c}"/>' for o, c in stops)
    s.add(f'<defs><linearGradient id="{gid}">{st}</linearGradient></defs>')
    return f'url(#{gid})'


def hsl(h, sat, li):
    return f'hsl({h % 360:.0f},{max(0, min(100, sat)):.0f}%,{max(0, min(100, li)):.0f}%)'


def edited(c):
    return hsl(HUE[c] + HSL['H'][c] * 8, 72 + HSL['S'][c] * 9, 50 + HSL['L'][c] * 7)


def gslider(s, x, y, w, label, value, stops, v, sel=False, lo=-3, hi=3, pos=None):
    """A gradient slider: name and value above, the bar shows what moving it does"""
    s.text(x, y, 18, GOLD if sel else CREAM, label).text(x + w, y, 20, GOLD if sel else CREAM, value, anchor='end')
    by = y + 14
    s.add(f'<rect x="{x}" y="{by}" width="{w}" height="24" rx="12" fill="{grad(s, stops)}" '
          f'stroke="{GOLD if sel else LINE}" stroke-width="{2.5 if sel else 1}"/>')
    s.add(f'<line x1="{x + w / 2}" y1="{by - 4}" x2="{x + w / 2}" y2="{by + 28}" stroke="{CREAM}" stroke-width="1.5" '
          'opacity="0.5"/>')
    p = pos if pos is not None else (v - lo) / (hi - lo)
    tx = x + 12 + (w - 24) * p
    return s.add(f'<circle cx="{tx:.1f}" cy="{by + 12}" r="{14 if sel else 12}" fill="{CREAM}" stroke="{INK}" '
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


def colour_visual(s, sel=0, prop='S', x=316, w=388, y=70):
    """The colours as swatches (before over after), then the picked colour's H, S, L as gradient sliders"""
    s.glass(x, y, w, 400, r=14, op=0.86)
    sw = (w - 24 - 11 * 4) / 12
    for c in range(12):
        sx = x + 12 + c * (sw + 4)
        s.add(f'<rect x="{sx:.1f}" y="{y + 14}" width="{sw:.1f}" height="12" rx="3" fill="{hsl(HUE[c], 72, 50)}" '
              'opacity="0.75"/>')
        s.add(f'<rect x="{sx:.1f}" y="{y + 28}" width="{sw:.1f}" height="26" rx="4" fill="{edited(c)}"/>')
        if c == sel:
            s.add(f'<rect x="{sx - 3:.1f}" y="{y + 10}" width="{sw + 6:.1f}" height="48" rx="6" fill="none" '
                  f'stroke="{GOLD}" stroke-width="2.5"/>')
    s.text(x + 12, y + 78, 13, MUTED, 'BEFORE / AFTER, EACH COLOUR')
    h = HUE[sel]
    rows = [('H', 'Hue', [(0, hsl(h - 45, 75, 52)), (0.5, hsl(h, 75, 52)), (1, hsl(h + 45, 75, 52))]),
            ('S', 'Saturation', [(0, hsl(h, 0, 50)), (1, hsl(h, 95, 50))]),
            ('L', 'Lightness', [(0, hsl(h, 70, 12)), (0.5, hsl(h, 70, 50)), (1, hsl(h, 70, 88))])]
    for i, (k, n, stops) in enumerate(rows):
        gslider(s, x + 16, y + 132 + i * 88, w - 32, f'{NAMES[sel]} {n.lower()}' if i == 0 else n,
                fmt(HSL[k][sel]), stops, HSL[k][sel], sel=k == prop)
    return s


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
    b = slim_rail(S(), 4).live()
    name_pill(b, 'Tone curve', 'Shadows', '+2', x=70)
    plain_list(b, TONE, 1)
    tone_visual(b, 1)
    c = slim_rail(S(), 3).live()
    name_pill(c, 'White balance', 'Kelvin', '5300 K', x=70)
    plain_list(c, WB_ROWS, 1)
    wb_visual(c, 1)
    d = slim_rail(S(dim=0.25), 1).live()
    colour_list(d, 6, 1)
    colour_visual(d, 6, 'S')
    d.gesture(525, 112, 0, 0, 'Tap a swatch or a row: that colour', tap=True, lx=420, ly=40)
    d.gesture(150, 298, 0, 0, '', tap=True)
    d.gesture(440, 404, 620, 404, 'Drag a slider: adjust', lx=530, ly=456)
    return ('Idea 11 · Rail, the written controls, one visual',
            'Ideas 7 and 8 combined (the owner\'s pick): the rail and every control in writing on the left, '
            'exact numbers for the keys; on the right the tool drawn to touch, gradient sliders that show what '
            'they do. One visual per tool, no toggle.',
            [(a, 'Colour: twelve swatches (before over after), Red\'s H S L as gradient sliders'),
             (b, 'Tone curve: the list left, the curve right, the point picked in both'),
             (c, 'White balance: warm to cool, amber to blue, green to magenta'),
             (d, 'Touch: tap a swatch or a row, drag a slider')],
            ['▲ ▼: a row in the list; the slider on the right follows', '◀ ▶: H S L (Colour), or ◀ to the rail',
             'Front dial: the value', 'Rear dial: next colour, next curve point (never the tool)',
             'Idle or INFO: hide both panels, picture only (idea 10)'],
            ['Tap a swatch or a row: that colour or control', 'Drag a slider or a curve point: adjust',
             'Tap the rail: tool; swipe in from the edge: tool names', 'Tap the picture: panels on / off'],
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
