#!/usr/bin/env python3
"""R5-11 design spike, round 5: the view switch (owner, 2026-12-11): each tool may be drawn more than one way.

    python3 tools/design/r511_round5.py OUT_DIR

The same values in another picture; INFO cycles the views, the keys stay the same, Studio keeps the last view per
tool. Colour: one colour / all colours / wheel; Tone curve: curve / sliders; Split tone: sliders / wheel; White
balance: sliders / grid; Detail: sliders / crop. Mock-ups only: nothing here is built."""
import base64
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import r511_mockups as m  # noqa: E402
import r511_round3 as r3  # noqa: E402
import r511_round4 as r4  # noqa: E402
from r511_mockups import CREAM, MUTED, GOLD, INK, LINE, DIM, SURFACE, esc  # noqa: E402
from r511_round3 import gslider, grad, hsl, edited  # noqa: E402
from r511_round4 import screen, panel, switch, X, W, RED, CSS  # noqa: E402
from r511_round2 import fmt  # noqa: E402


def seg(cx, cy, r0, r1, a0, a1):
    a0, a1 = math.radians(a0), math.radians(a1)
    p = [(cx + r0 * math.cos(a0), cy + r0 * math.sin(a0)), (cx + r1 * math.cos(a0), cy + r1 * math.sin(a0)),
         (cx + r1 * math.cos(a1), cy + r1 * math.sin(a1)), (cx + r0 * math.cos(a1), cy + r0 * math.sin(a1))]
    return (f'M{p[0][0]:.1f},{p[0][1]:.1f} L{p[1][0]:.1f},{p[1][1]:.1f} A{r1},{r1} 0 0 1 {p[2][0]:.1f},{p[2][1]:.1f} '
            f'L{p[3][0]:.1f},{p[3][1]:.1f} A{r0},{r0} 0 0 0 {p[0][0]:.1f},{p[0][1]:.1f}Z')


def colour_wheel():
    """Colour as a wheel drawn from the values: before on the inner ring, after outside, reaching out with
    saturation"""
    s = screen(1, 'Colour', 'Red saturation', '+2')
    panel(s)
    switch(s, ('One colour', 'All colours', 'Wheel'), 2)
    cx, cy, r = X + W / 2, 272, 118
    for c in range(12):
        a = -90 + (RED - c) * 30            # the twelve sectors evenly round, red at the top
        a0, a1 = a - 14, a + 14
        s.add(f'<path d="{seg(cx, cy, r * 0.42, r * 0.56, a0, a1)}" fill="{hsl(r3.HUE[c], 72, 50)}" opacity="0.8"/>')
        reach = r * (0.86 + 0.07 * r3.HSL['S'][c])
        d = seg(cx, cy, r * 0.6, reach, a0, a1)
        s.add(f'<path d="{d}" fill="{edited(c)}"/>')
        if c == RED:
            s.add(f'<path d="{d}" fill="none" stroke="{GOLD}" stroke-width="3.5"/>')
    s.add(f'<circle cx="{cx}" cy="{cy}" r="{r * 0.86}" fill="none" stroke="{CREAM}" stroke-width="1" '
          'stroke-dasharray="3 5" opacity="0.6"/>')
    s.text(cx, cy - 4, 15, MUTED, 'BEFORE', anchor='middle').text(cx, cy + 16, 15, MUTED, 'inside', anchor='middle')
    s.glass(X + 16, 416, W - 32, 44, r=12, op=0.9)
    s.add(f'<rect x="{X + 30}" y="{429}" width="18" height="18" rx="5" fill="{edited(RED)}"/>')
    s.text(X + 58, 444, 18, CREAM, 'Red')
    for j, (k, n) in enumerate((('H', 'H'), ('S', 'S'), ('L', 'L'))):
        on = k == 'S'
        s.text(X + 170 + j * 64, 444, 18, GOLD if on else CREAM, f'{n} {fmt(r3.HSL[k][RED])}')
    return s, 'Colour, wheel: before inside, after outside; longer with more saturation'


def tone_sliders():
    s = screen(4, 'Tone curve', 'Shadows', '+2')
    panel(s)
    switch(s, ('Curve', 'Sliders'), 1)
    rows = [('Black point', '-2', -2, ('#000000', '#3a3a3a')), ('Shadows', '+2', 2, ('#151515', '#707070')),
            ('Midtones', '0', 0, ('#454545', '#b0b0b0')), ('Highlights', '-1', -1, ('#8a8a8a', '#ececec')),
            ('White point', '0', 0, ('#c8c8c8', '#ffffff')), ('Contrast', '+1', 1, ('#6a6a6a', '#f4f4f4'))]
    for i, (n, v, val, (a, b)) in enumerate(rows):
        gslider(s, X + 16, 146 + i * 53, W - 32, n, v, [(0, a), (1, b)], val, sel=i == 1, h=16)
    s.text(X + 16, 464, 17, CREAM, 'Points').text(X + W - 16, 464, 17, MUTED, 'None ›', anchor='end')
    return s, 'Tone curve, sliders: each band\'s own range of grey, exact with the dials'


def split_wheel():
    s = screen(2, 'Split tone', 'Shadows', 'Teal 3')
    panel(s)
    switch(s, ('Sliders', 'Wheel'), 1)
    cx, cy, r = X + W / 2, 262, 112
    for k in range(36):
        s.add(f'<path d="{seg(cx, cy, r * 0.9, r, k * 10 - 95, k * 10 - 85)}" fill="{hsl(k * 10, 75, 52)}"/>')
    s.add(f'<circle cx="{cx}" cy="{cy}" r="{r * 0.88}" fill="{INK}" fill-opacity="0.55"/>')
    for q in (0.3, 0.6):
        s.add(f'<circle cx="{cx}" cy="{cy}" r="{r * 0.88 * q / 0.6 * 0.6:.1f}" fill="none" stroke="{LINE}"/>')
    for n, lab, h, st, sel in (('Shadows', 'S', 185, 3, True), ('Highlights', 'H', 35, 2, False),
                               ('Midtones', 'M', 0, 0, False)):
        a = math.radians(h - 90)
        rr = r * 0.88 * st / 5
        px, py = cx + rr * math.cos(a), cy + rr * math.sin(a)
        s.add(f'<line x1="{cx}" y1="{cy}" x2="{px:.1f}" y2="{py:.1f}" stroke="{CREAM}" stroke-width="1.5" '
              'opacity="0.5"/>')
        s.add(f'<circle cx="{px:.1f}" cy="{py:.1f}" r="{15 if sel else 13}" fill="{hsl(h, 70 if st else 0, 50)}" '
              f'stroke="{GOLD if sel else CREAM}" stroke-width="{3 if sel else 2}"/>')
        s.text(px, py + 6, 16, CREAM, lab, anchor='middle')
    gslider(s, X + 16, 410, W - 32, 'Balance', '+1', [(0, hsl(185, 60, 45)), (1, hsl(35, 80, 55))], 1)
    return s, 'Split tone, wheel: the three bands on one wheel, colour round, strength out'


def wb_grid():
    s = screen(3, 'White balance', 'Amber · Blue', '+1')
    panel(s)
    switch(s, ('Sliders', 'Grid'), 1)
    gslider(s, X + 16, 150, W - 32, 'Kelvin', '5300 K', [(0, '#6f9cff'), (0.45, '#f4f1ea'), (1, '#ffa040')], 0,
            pos=0.42)
    gx, gy, g = X + W / 2 - 105, 224, 210
    s.add(f'<rect x="{gx}" y="{gy}" width="{g}" height="{g}" rx="8" '
          f'fill="{grad(s, [(0, "#e8a040"), (0.5, "#cfcfcf"), (1, "#5a8cf0")])}"/>')
    s.add(f'<rect x="{gx}" y="{gy}" width="{g}" height="{g}" rx="8" opacity="0.55" '
          f'fill="{grad(s, [(0, "#d050c0"), (0.5, "#cfcfcf00"), (1, "#3cc070")], up=True)}"/>')
    for k in range(1, 8):
        t = g * k / 8
        s.add(f'<line x1="{gx + t}" y1="{gy}" x2="{gx + t}" y2="{gy + g}" stroke="{INK}" stroke-opacity="0.25"/>')
        s.add(f'<line x1="{gx}" y1="{gy + t}" x2="{gx + g}" y2="{gy + t}" stroke="{INK}" stroke-opacity="0.25"/>')
    s.add(f'<circle cx="{gx + g / 2 + g / 16:.1f}" cy="{gy + g / 2}" r="12" fill="{CREAM}" stroke="{GOLD}" '
          'stroke-width="3"/>')
    for t, x, y in (('G', gx + g / 2, gy - 6), ('M', gx + g / 2, gy + g + 20), ('A', gx - 16, gy + g / 2 + 6),
                    ('B', gx + g + 16, gy + g / 2 + 6)):
        s.text(x, y, 17, CREAM, t, anchor='middle')
    s.text(X + 16, 462, 15, MUTED, 'A·B +1', anchor='start').text(X + W - 16, 462, 15, MUTED, 'G·M 0', anchor='end')
    return s, 'White balance, grid: fine tune as the camera\'s own WB grid, one dot'


def detail_crop():
    s = screen(6, 'Detail', 'Grain', '1')
    panel(s)
    switch(s, ('Sliders', 'Crop'), 1)
    s.add(f'<svg x="{X + 12}" y="126" width="{W - 24}" height="270" viewBox="380 330 100 77" '
          f'preserveAspectRatio="xMidYMid slice"><image href="{m.PHOTO_URI}" width="720" height="480" '
          'preserveAspectRatio="xMidYMid slice"/></svg>')
    s.add(f'<rect x="{X + 12}" y="126" width="{W - 24}" height="270" rx="8" fill="none" stroke="{LINE}"/>')
    s.glass(X + 20, 134, 44, 26, r=13, op=0.9)
    s.text(X + 42, 152, 14, CREAM, '1:1', anchor='middle')
    gslider(s, X + 16, 424, W - 32, 'Grain', '1', [(0, '#5a5f6a'), (1, '#e8ebf0')], -1, sel=True)
    return s, 'Detail, crop: the whole panel 1:1, the control in use below; ▲▼ for the next'


def main():
    """One mosaic of every screen and every view (owner, 2026-12-11: the views judged together)"""
    out = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    out.mkdir(parents=True, exist_ok=True)
    m.PHOTO_URI = 'data:image/jpeg;base64,' + base64.b64encode(m.PHOTO.read_bytes()).decode()
    order = (r4.base, r4.colour_one, r4.colour_all, colour_wheel, r4.split, split_wheel, r4.wb, wb_grid, r4.tone,
             tone_sliders, r4.mix, r4.detail, detail_crop, r4.moving)
    panels = [f() for f in order]
    cells = ''.join(f'<div class="cell">{s.svg()}<div class="cap"><b>{chr(65 + i)}</b>{esc(c)}</div></div>'
                    for i, (s, c) in enumerate(panels))
    box = lambda h, items: (f'<div class="box"><h3>{h}</h3><ul>' + ''.join(f'<li>{esc(i)}</li>' for i in items) +
                            '</ul></div>')
    rules = ['The panel\'s title: the tool, the control in use and its value; no Live chip',
             'The rail: ◀ from the first control; ▲ ▼ the tool; its name shows only while moving',
             'The view switch: INFO cycles (or tap it); the keys move through the same controls in every view; '
             'the last view kept per tool, the exact one (sliders, one colour) first']
    keys = ['◀ ▶ ▲ ▼: between the controls on the right', 'Front dial: the value; rear dial: the next colour or '
            'point (never the tool)', 'HOLD OK: reset the control; MENU: back to the recipe']
    touch = ['Tap an icon: that tool; swipe in from the left edge: the names', 'Drag any slider, point, dot or '
             'swatch; tap a mode, a tab or the switch', 'Tap the picture: the panels on / off (and after a moment idle)']
    html = (f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>Idea 11, every screen and view</title>'
            f'<style>{CSS}</style></head><body><div class="sheet"><h1>Idea 11 · <span>every screen and view</span>'
            '</h1><p class="pitch">The rail and each tool\'s own picture with every value on it; where a tool has '
            'more than one picture, the switch at the top cycles them. Base and Channel mix have one.</p>'
            f'<div class="grid">{cells}</div><div class="notes">{box("RULES", rules)}{box("KEYS", keys)}'
            f'{box("TOUCH", touch)}</div><div class="foot">R5-11 design spike, the design to build (2026-12-11). '
            'Hand-drawn in Studio\'s navy palette over a sample photo for Live View; not the camera\'s renderer.'
            '</div></div></body></html>')
    p = out / 'idea-11-all.html'
    p.write_text(html, encoding='utf-8')
    print(p)


if __name__ == '__main__':
    main()
