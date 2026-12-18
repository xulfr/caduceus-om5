#!/usr/bin/env python3
"""R5-11 design spike, round 4: every tool's screen in idea 11's final form, one mosaic.

    python3 tools/design/r511_round4.py OUT_DIR

The owner's cut (2026-12-11): no written list, only the rail (names only while moving) and, on the right, the
tool's own visual with every value on it. Tools and controls as CADCOLOR's workspace has them (workspace.c
ws_controls, ws_sectors). Mock-ups only: nothing here is built."""
import base64
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import r511_mockups as m  # noqa: E402
import r511_round3 as r3  # noqa: E402
from r511_mockups import S, CREAM, MUTED, GOLD, INK, LINE, FONT, BG, SURFACE, DIM, esc  # noqa: E402
from r511_round2 import slim_rail  # noqa: E402
from r511_round3 import gslider, grad, hsl, colour_visual, all_colours_visual, rail_name  # noqa: E402

# Studio's own colour sectors (workspace.c ws_sectors), their hues, and a sample recipe's H S L
r3.NAMES = ['Yellow', 'Orange', 'Red-orange', 'Red', 'Magenta', 'Purple', 'Blue', 'Blue-cyan', 'Cyan', 'Teal',
            'Green', 'Yellow-green']
r3.HUE = [55, 32, 15, 0, 320, 280, 230, 205, 185, 165, 120, 85]
r3.HSL = {'H': [0, -1, 0, 1, 0, 0, -1, 0, 0, 0, 2, 0],
          'S': [1, 2, 0, 2, 0, -1, 1, 0, 0, 0, -2, 0],
          'L': [0, 1, 0, -1, 0, 0, 0, 1, 0, 0, 0, 0]}
m.TOOLS[5] = 'Channel mix'   # Studio's name (workspace.c)
X, W = 330, 374          # the visual: right of the rail and an open strip of picture
RED = 3
r3.GLASS = False
r3.VIEWS = ('One colour', 'All colours', 'Wheel')   # round 5: the view switch
RAINBOW = [(i / 6, hsl(i * 60, 80, 52)) for i in range(7)]


def title_panel(s, tool, ctl=None, val=None):
    """The panel from the top of the screen, the tool (and the control in use) as its title (owner, 2026-12-11:
    no Live chip; the name above the graphic)"""
    s.glass(X, 14, W, 456, r=14, op=0.86)
    s.icon(m.TOOLS.index(tool), X + 26, 40, 11, GOLD)
    s.text(X + 46, 48, 22, CREAM, tool)
    if ctl:
        s.text(X + W - 16, 48, 19, GOLD, f'{ctl} {val}'.strip(), anchor='end')
    s.add(f'<line x1="{X + 12}" y1="66" x2="{X + W - 12}" y2="66" stroke="{LINE}"/>')
    return s


def screen(at, tool, ctl=None, val=None, dim=0.0):
    s = slim_rail(S(dim=dim), at)
    return title_panel(s, tool, ctl, val)


def panel(s, h=400):
    return s


def pair(s, y, label, value, stops1, p1, stops2, p2, sel=0):
    """Two thin gradient bars under one name: a colour and its strength"""
    x, w = X + 16, W - 32
    s.text(x, y, 18, GOLD if sel else CREAM, label).text(x + w, y, 18, GOLD if sel else CREAM, value, anchor='end')
    for k, (stops, p) in enumerate(((stops1, p1), (stops2, p2))):
        by = y + 12 + k * 28
        hot = sel == k + 1
        s.add(f'<rect x="{x}" y="{by}" width="{w}" height="18" rx="9" fill="{grad(s, stops)}" '
              f'stroke="{GOLD if hot else LINE}" stroke-width="{2.5 if hot else 1}"/>')
        s.add(f'<circle cx="{x + 9 + (w - 18) * p:.1f}" cy="{by + 9}" r="{11 if hot else 9}" fill="{CREAM}" '
              f'stroke="{INK}" stroke-width="2.5"/>')
    return s


def base():
    s = screen(0, 'Base', 'Amount', '30 %')
    panel(s)
    for i, (lab, name, hues) in enumerate((('Start from', 'Portra 400', (30, 45, 200, 15)),
                                           ('Blend with', 'Velvia warm', (10, 50, 120, 0)))):
        y = 86 + i * 118
        s.text(X + 16, y + 20, 16, MUTED, lab.upper())
        s.glass(X + 16, y + 32, W - 32, 66, r=12, op=0.9, stroke=LINE)
        s.text(X + 32, y + 73, 21, CREAM, name)
        for k, h in enumerate(hues):
            s.add(f'<rect x="{X + W - 170 + k * 28}" y="{y + 50}" width="22" height="30" rx="5" '
                  f'fill="{hsl(h, 65, 55)}"/>')
        s.text(X + W - 30, y + 74, 22, MUTED, '›', anchor='end')
    gslider(s, X + 16, 346, W - 32, 'Amount', '30 %', [(0, hsl(30, 55, 55)), (1, hsl(5, 80, 50))], 0, sel=True,
            pos=0.3)
    s.text(X + 16, 420, 15, MUTED, 'Portra 400 ← → Velvia warm')
    return s, 'Base: the recipe it starts from, one to blend with, the amount'


def colour_one():
    s = screen(1, 'Colour', 'Red saturation', '+2')
    colour_visual(s, RED, 'S', x=X, w=W)
    return s, 'Colour, one colour: swatches (before over after), that colour\'s H S L'


def colour_all():
    s = screen(1, 'Colour', 'Red saturation', '+2')
    all_colours_visual(s, RED, 'S', x=X, w=W)
    return s, 'Colour, all colours (INFO): one slider per colour, H S L tabs'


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


def split():
    s = screen(2, 'Split tone', 'Shadows', 'Teal 3')
    panel(s)
    switch(s, ('Sliders', 'Wheel'), 0)
    for i, (n, h, st, sel) in enumerate((('Shadows', 185, 3, 1), ('Midtones', 0, 0, 0), ('Highlights', 35, 2, 0))):
        nm = {185: 'Teal', 35: 'Amber', 0: 'Off'}[h] if st else 'Off'
        pair(s, 148 + i * 84, n, f'{nm} {st}' if st else 'Off', RAINBOW, h / 360,
             [(0, hsl(h, 0, 50)), (1, hsl(h, 85, 50))], st / 5, sel=sel)
    gslider(s, X + 16, 410, W - 32, 'Balance', '+1', [(0, hsl(185, 60, 45)), (1, hsl(35, 80, 55))], 1)
    return s, 'Split tone: each band a colour and a strength, then the balance'


def wb():
    s = screen(3, 'White balance', 'Kelvin', '5300 K')
    panel(s)
    switch(s, ('Sliders', 'Grid'), 0)
    for i, n in enumerate(('Auto', 'Daylight', 'Shade', 'Cloudy', 'Tungsten', 'Kelvin')):
        cx, cy = X + 16 + (i % 3) * 116, 126 + (i // 3) * 42
        on = n == 'Kelvin'
        s.add(f'<rect x="{cx}" y="{cy}" width="108" height="36" rx="18" fill="{GOLD if on else SURFACE}" '
              f'stroke="{LINE}"/>')
        s.text(cx + 54, cy + 24, 17, INK if on else CREAM, n, anchor='middle')
    gslider(s, X + 16, 236, W - 32, 'Kelvin', '5300 K', [(0, '#6f9cff'), (0.45, '#f4f1ea'), (1, '#ffa040')], 0,
            sel=True, pos=0.42)
    s.text(X + 16, 306, 16, MUTED, 'FINE TUNE')
    gslider(s, X + 16, 340, W - 32, 'Amber · Blue', '+1', [(0, '#e8a040'), (0.5, '#d8d8d8'), (1, '#5a8cf0')], 1)
    gslider(s, X + 16, 410, W - 32, 'Green · Magenta', '0', [(0, '#4cc070'), (0.5, '#d8d8d8'), (1, '#d050c0')], 0)
    return s, 'White balance: the mode, Kelvin, fine tune as two gradients'


def tone():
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
    s.text(X + 16, 462, 17, CREAM, 'Points').text(X + W - 16, 462, 17, MUTED, 'None ›', anchor='end')
    return s, 'Tone curve, curve: every value on the curve; Contrast and Points below'


def mix():
    s = screen(5, 'Channel mix', 'Red', '+2')
    panel(s)
    s.text(X + 16, 100, 16, MUTED, 'EACH CHANNEL: HUE, THEN STRENGTH')
    for i, (n, h, hv, st, sel) in enumerate((('Red', 0, 0.55, 0.7, 2), ('Green', 120, 0.5, 0.5, 0),
                                             ('Blue', 230, 0.4, 0.5, 0))):
        pair(s, 140 + i * 104, n, ('+1 / +2' if i == 0 else ('0 / 0' if i == 1 else '-1 / 0')),
             [(0, hsl(h - 50, 80, 52)), (0.5, hsl(h, 80, 52)), (1, hsl(h + 50, 80, 52))], hv,
             [(0, hsl(h, 0, 50)), (1, hsl(h, 90, 50))], st, sel=sel)
    return s, 'Channel mix: red, green, blue, each a hue and a strength'


def detail():
    s = screen(6, 'Detail', 'Grain', '1')
    panel(s)
    switch(s, ('Sliders', 'Crop'), 0)
    s.add(f'<svg x="{X + 12}" y="126" width="{W - 24}" height="80" viewBox="330 250 150 40" '
          f'preserveAspectRatio="xMidYMid slice"><image href="{m.PHOTO_URI}" width="720" height="480" '
          'preserveAspectRatio="xMidYMid slice"/></svg>')
    s.add(f'<rect x="{X + 12}" y="126" width="{W - 24}" height="80" rx="8" fill="none" stroke="{LINE}"/>')
    s.glass(X + 20, 134, 44, 26, r=13, op=0.9)
    s.text(X + 42, 152, 14, CREAM, '1:1', anchor='middle')
    grey = [(0, '#5a5f6a'), (1, '#e8ebf0')]
    for i, (n, v, val, sel) in enumerate((('Sharpness', '+1', 1, False), ('Grain', '1', -1, True),
                                          ('Clarity', '0', 0, False), ('Vignette', '-1', -1, False))):
        gslider(s, X + 16, 236 + i * 58, W - 32, n, v, grey, val, sel=sel)
    return s, 'Detail: a 1:1 crop to judge it, then each effect'


def moving():
    s = S()
    s.add('<g opacity="0.4">')
    title_panel(s, 'Tone curve', 'Shadows', '+2')
    s.curve(X, 70, W, 280, sel=1, box=False)
    gslider(s, X + 16, 384, W - 32, 'Contrast', '+1', [(0, '#7d7d7d'), (1, '#f0f0f0')], 1)
    s.add('</g>')
    slim_rail(s, 4, focus=True)
    rail_name(s, 4, 'Tone curve')
    return s, 'Moving along the rail: the name shows, then goes'


CSS = f"""
body {{ margin: 0; background: {INK}; font-family: {FONT}; color: {CREAM}; }}
.sheet {{ width: 2268px; padding: 28px; box-sizing: border-box; background: {BG}; }}
h1 {{ margin: 0 0 6px; font-size: 38px; }} h1 span {{ color: {GOLD}; }}
.pitch {{ font-size: 20px; color: {MUTED}; margin: 0 0 22px; max-width: 2100px; line-height: 1.4; }}
.grid {{ display: grid; grid-template-columns: 720px 720px 720px; gap: 18px 18px; }}
.cell svg {{ display: block; border-radius: 10px; border: 1px solid {LINE}; }}
.cap {{ font-size: 18px; color: {CREAM}; margin-top: 8px; }} .cap b {{ color: {GOLD}; margin-right: 6px; }}
.notes {{ display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 18px; margin-top: 24px; }}
.box {{ background: {SURFACE}; border: 1px solid {LINE}; border-radius: 12px; padding: 14px 18px; }}
.box h3 {{ margin: 0 0 8px; font-size: 15px; letter-spacing: .08em; color: {MUTED}; }}
.box ul {{ margin: 0; padding-left: 18px; font-size: 17px; line-height: 1.5; }}
.foot {{ margin-top: 16px; font-size: 14px; color: {DIM}; }}
"""

KEYS = ['◀ ▶ ▲ ▼: move between the controls on the right; ◀ from the left edge: the rail',
        'Front dial: the value; rear dial: the next colour or point (never the tool)',
        'INFO (Colour): one colour / all colours, the keys the same in both', 'MENU: back to the recipe']
TOUCH = ['Tap an icon: that tool; swipe in from the left edge: the names',
         'Drag any slider, curve point or swatch; tap a mode or a tab',
         'Tap the picture: panels on / off (and after a moment idle)']
NOTES = ['No written list and no Live chip: each value is on its own visual; the panel\'s title names the tool and the control in use',
         'Picture open between the rail and the panel (about 270 px)', 'Sliders draw once; only the thumb moves']


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    out.mkdir(parents=True, exist_ok=True)
    m.PHOTO_URI = 'data:image/jpeg;base64,' + base64.b64encode(m.PHOTO.read_bytes()).decode()
    panels = [f() for f in (base, colour_one, colour_all, split, wb, tone, mix, detail, moving)]
    cells = ''.join(f'<div class="cell">{s.svg()}<div class="cap"><b>{chr(65 + i)}</b>{esc(c)}</div></div>'
                    for i, (s, c) in enumerate(panels))
    box = lambda h, items: (f'<div class="box"><h3>{h}</h3><ul>' + ''.join(f'<li>{esc(i)}</li>' for i in items) +
                            '</ul></div>')
    html = (f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>Idea 11, every screen</title>'
            f'<style>{CSS}</style></head><body><div class="sheet"><h1>Idea 11 · <span>every screen</span></h1>'
            '<p class="pitch">The rail (names only while moving) and each tool\'s own visual, every value on it; no '
            'written list. Tools and controls as Studio\'s workspace has them.</p>'
            f'<div class="grid">{cells}</div><div class="notes">{box("KEYS", KEYS)}{box("TOUCH", TOUCH)}'
            f'{box("NOTES", NOTES)}</div><div class="foot">R5-11 design spike, round 4 (2026-12-11). Hand-drawn in '
            'Studio\'s navy palette over a sample photo for Live View; not the camera\'s renderer, not built.'
            '</div></div></body></html>')
    p = out / 'idea-11-screens.html'
    p.write_text(html, encoding='utf-8')
    print(p)


if __name__ == '__main__':
    main()
