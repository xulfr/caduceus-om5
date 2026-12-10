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
from r511_round4 import screen, panel, X, W, RED, CSS  # noqa: E402
from r511_round2 import fmt  # noqa: E402


def switch(s, labels, at, y=80):
    """The view switch: one segment per view, the one shown filled"""
    hw = (W - 24) / len(labels)
    s.add(f'<rect x="{X + 12}" y="{y}" width="{W - 24}" height="36" rx="18" fill="{INK}" fill-opacity="0.6" '
          f'stroke="{LINE}"/>')
    for i, t in enumerate(labels):
        on = i == at
        if on:
            s.add(f'<rect x="{X + 14 + i * hw:.1f}" y="{y + 2}" width="{hw - 4:.1f}" height="32" rx="16" '
                  f'fill="{GOLD}"/>')
        s.text(X + 12 + i * hw + hw / 2, y + 24, 17, INK if on else CREAM, t, anchor='middle')
    return s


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


def tone_curve():
    s = screen(4, 'Tone curve', 'Shadows', '+2')
    panel(s)
    switch(s, ('Curve', 'Sliders'), 0)
    y0, h = 122, 246
    s.curve(X, y0, W, h, sel=1, box=False)
    ix, iw, iy, ih = X + 14, W - 28, y0 + 14, h - 28
    pts = [(0, .08), (.25, .30), (.5, .52), (.75, .74), (1, .97)]
    labels = [('Black point -2', 'start', 10, 20), ('Shadows +2', 'start', 14, 26), ('Midtones 0', 'start', 14, 26),
              ('Highlights -1', 'end', -14, -14), ('White point 0', 'end', -14, 6)]
    for i, ((a, b), (t, anc, dx, dy)) in enumerate(zip(pts, labels)):
        px, py = ix + iw * a, iy + ih * (1 - b)
        on = i == 1
        w = len(t) * 8.6 + 22
        bx = px + dx if anc == 'start' else px + dx - w
        s.add(f'<rect x="{bx:.0f}" y="{py + dy - 21:.0f}" width="{w:.0f}" height="28" rx="14" fill="{INK}" '
              f'fill-opacity="0.8" stroke="{GOLD if on else LINE}" stroke-width="{2 if on else 1}"/>')
        s.text(bx + w / 2, py + dy - 2, 15, GOLD if on else CREAM, t, anchor='middle')
    gslider(s, X + 16, 396, W - 32, 'Contrast', '+1', [(0, '#7d7d7d'), (1, '#f0f0f0')], 1)
    return s, 'Tone curve, curve: values on the points (as round 4, with the switch)'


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
    s = screen(3, 'White balance', 'Fine tune', 'A+1 G0')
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
    out = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    out.mkdir(parents=True, exist_ok=True)
    m.PHOTO_URI = 'data:image/jpeg;base64,' + base64.b64encode(m.PHOTO.read_bytes()).decode()
    panels = [f() for f in (colour_wheel, tone_curve, tone_sliders, split_wheel, wb_grid, detail_crop)]
    cells = ''.join(f'<div class="cell">{s.svg()}<div class="cap"><b>{chr(65 + i)}</b>{esc(c)}</div></div>'
                    for i, (s, c) in enumerate(panels))
    box = lambda h, items: (f'<div class="box"><h3>{h}</h3><ul>' + ''.join(f'<li>{esc(i)}</li>' for i in items) +
                            '</ul></div>')
    rules = ['INFO cycles the views; tap the switch on touch', 'The keys and dials move through the same controls '
             'in every view: only the picture changes', 'Studio keeps the last view per tool; the default is the '
             'exact one (sliders, one colour)']
    views = ['Colour: one colour / all colours / wheel', 'Tone curve: curve / sliders; Split tone: sliders / wheel',
             'White balance: sliders / grid; Detail: sliders / crop', 'Base, Channel mix: one view, no switch']
    cost = ['Two or three views a tool at most: each is code, memory and a camera test',
            'Wheels show values small: the pill at the top always reads the control in use']
    html = (f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>Idea 11, views</title><style>{CSS}</style>'
            '</head><body><div class="sheet"><h1>Idea 11 · <span>the view switch</span></h1>'
            '<p class="pitch">The One colour / All colours switch as a language for every tool: the same values in '
            'another picture.</p>'
            f'<div class="grid">{cells}</div><div class="notes">{box("RULES", rules)}{box("VIEWS", views)}'
            f'{box("COST", cost)}</div><div class="foot">R5-11 design spike, round 5 (2026-12-11). Hand-drawn in '
            'Studio\'s navy palette over a sample photo for Live View; not the camera\'s renderer, not built.'
            '</div></div></body></html>')
    p = out / 'idea-11-views.html'
    p.write_text(html, encoding='utf-8')
    print(p)


if __name__ == '__main__':
    main()
