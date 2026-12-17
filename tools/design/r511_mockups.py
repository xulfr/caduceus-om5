#!/usr/bin/env python3
"""R5-11 design spike: five ways to move between Studio's tools over Live View, one mosaic each.

    python3 tools/design/r511_mockups.py OUT_DIR

Writes OUT_DIR/idea-N.html and, with Playwright, OUT_DIR/idea-N.jpg. Mock-ups only: hand-drawn SVG in Studio's navy
palette over a sample photo, not CADCOLOR's renderer. Nothing here is built."""
import base64
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PHOTO = ROOT / 'looklab/samples/meadow.jpg'

# Studio's navy palette (studioui.c st_pals[0]... navy is the default): BG, SURFACE, RAISED, LINE, CREAM, MUTED, DIM,
# GOLD, INK, ALERT, FILL
BG, SURFACE, RAISED, LINE = '#0f1522', '#172033', '#212c42', '#303c55'
CREAM, MUTED, DIM, GOLD, INK, ALERT = '#eef2fa', '#9ca8c0', '#627089', '#f4bc8c', '#0b101a', '#ff8f80'
HUES = ['#d8c23a', '#e0902e', '#e2643a', '#d93a3a', '#cf3aa8', '#8a44d6', '#3c64d8', '#2f9ad8', '#2fc6cf',
        '#2fc79a', '#3ac24a', '#9ccc3a']
TOOLS = ['Base', 'Colour', 'Split tone', 'White balance', 'Tone curve', 'Colour mix', 'Detail']
SHORT = ['Base', 'Colour', 'Split', 'WB', 'Tone', 'Mix', 'Detail']
TONE = [('Blacks', '-2'), ('Shadows', '+2'), ('Midtones', '0'), ('Highlights', '-1'), ('Whites', '0'),
        ('Contrast', '+1'), ('Points', 'None')]
FONT = "Inter, 'DejaVu Sans', sans-serif"


def esc(t):
    return str(t).replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


class S:
    """One 720 x 480 screen as SVG."""

    def __init__(self, photo=True, dim=0.0):
        self.p = []
        if photo:
            self.p.append(f'<image href="{PHOTO_URI}" x="0" y="0" width="720" height="480" '
                          'preserveAspectRatio="xMidYMid slice"/>')
            if dim:
                self.p.append(f'<rect width="720" height="480" fill="{INK}" opacity="{dim}"/>')
        else:
            self.p.append(f'<rect width="720" height="480" fill="{BG}"/>')

    def add(self, s):
        self.p.append(s)
        return self

    def glass(self, x, y, w, h, r=14, op=0.84, stroke=LINE, fill=SURFACE, sw=1.5):
        return self.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" fill-opacity="{op}" '
                        f'stroke="{stroke}" stroke-width="{sw}"/>')

    def text(self, x, y, size, color, t, weight=700, anchor='start', op=1):
        return self.add(f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" font-weight="{weight}" '
                        f'fill="{color}" text-anchor="{anchor}" opacity="{op}">{esc(t)}</text>')

    def svg(self):
        return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 720 480" width="720" height="480">'
                + ''.join(self.p) + '</svg>')

    # ---- parts
    def title(self, name, sub=None, x=16, y=14):
        w = 28 + len(name) * 12.5 + (len(sub) * 9 + 14 if sub else 0)
        self.glass(x, y, w, 44)
        self.text(x + 14, y + 31, 22, CREAM, name)
        if sub:
            self.text(x + 14 + len(name) * 12.5 + 12, y + 30, 16, MUTED, sub)
        return self

    def live(self, label='Live'):
        w = len(label) * 10 + 44
        self.glass(704 - w, 14, w, 44)
        self.add(f'<circle cx="{704 - w + 18}" cy="36" r="5" fill="{ALERT}"/>')
        return self.text(690, 43, 16, CREAM, label, anchor='end')

    def hints(self, items, y=438, x=16):
        for cap, label in items:
            cw = max(30, len(cap) * 9 + 14)
            self.add(f'<rect x="{x}" y="{y}" width="{cw}" height="26" rx="6" fill="{RAISED}" stroke="{LINE}"/>')
            self.text(x + cw / 2, y + 18, 12, CREAM, cap, anchor='middle')
            self.text(x + cw + 8, y + 20, 17, GOLD if label in ('Done', 'Shoot') else CREAM, label)
            x += cw + 8 + len(label) * 9.6 + 22
        return self

    def hintbar(self, items, y=432):
        self.glass(10, y, 700, 38, r=10, op=0.78)
        return self.hints(items, y=y + 6, x=20)

    def wheel(self, cx, cy, r, sel=3, disc=True):
        if disc:
            self.add(f'<circle cx="{cx}" cy="{cy}" r="{r + 12}" fill="{SURFACE}" fill-opacity="0.55"/>')
        for i, c in enumerate(HUES):
            a0, a1 = math.radians(i * 30 - 105), math.radians(i * 30 - 75)
            ri = r * 0.55
            pts = [(cx + ri * math.cos(a0), cy + ri * math.sin(a0)), (cx + r * math.cos(a0), cy + r * math.sin(a0)),
                   (cx + r * math.cos(a1), cy + r * math.sin(a1)), (cx + ri * math.cos(a1), cy + ri * math.sin(a1))]
            d = (f'M{pts[0][0]:.1f},{pts[0][1]:.1f} L{pts[1][0]:.1f},{pts[1][1]:.1f} A{r},{r} 0 0 1 '
                 f'{pts[2][0]:.1f},{pts[2][1]:.1f} L{pts[3][0]:.1f},{pts[3][1]:.1f} A{ri},{ri} 0 0 0 '
                 f'{pts[0][0]:.1f},{pts[0][1]:.1f}Z')
            self.add(f'<path d="{d}" fill="{c}" opacity="0.92"/>')
            if i == sel:
                self.add(f'<path d="{d}" fill="none" stroke="{GOLD}" stroke-width="4"/>')
        return self

    def curve(self, x, y, w, h, sel=1, points=False, box=True):
        if box:
            self.glass(x, y, w, h)
        ix, iy, iw, ih = x + 14, y + 14, w - 28, h - 28
        for k in range(1, 4):
            self.add(f'<line x1="{ix + iw * k / 4}" y1="{iy}" x2="{ix + iw * k / 4}" y2="{iy + ih}" stroke="{LINE}"/>')
            self.add(f'<line x1="{ix}" y1="{iy + ih * k / 4}" x2="{ix + iw}" y2="{iy + ih * k / 4}" stroke="{LINE}"/>')
        self.add(f'<line x1="{ix}" y1="{iy + ih}" x2="{ix + iw}" y2="{iy}" stroke="{DIM}" stroke-dasharray="4 4"/>')
        pts = [(0, 0.08), (0.25, 0.30), (0.5, 0.52), (0.75, 0.74), (1, 0.97)]
        d = 'M' + ' '.join(f'{ix + iw * a:.1f},{iy + ih * (1 - b):.1f}' for a, b in pts)
        self.add(f'<path d="{d}" fill="none" stroke="{CREAM}" stroke-width="3" stroke-linejoin="round"/>')
        for i, (a, b) in enumerate(pts):
            on = i == sel
            self.add(f'<circle cx="{ix + iw * a:.1f}" cy="{iy + ih * (1 - b):.1f}" r="{7 if on else 4}" '
                     f'fill="{GOLD if on else CREAM}" stroke="{INK}" stroke-width="1.5"/>')
        return self

    def chip(self, x, y, w, h, name, value, sel=False, kind='bar', hue=3, faded=False):
        op = 0.35 if faded else 1
        self.add(f'<g opacity="{op}">')
        self.glass(x, y, w, h, stroke=GOLD if sel else LINE, sw=3 if sel else 1.5)
        self.text(x + 14, y + 28, 17, CREAM, name)
        self.text(x + w - 14, y + 29, 20, GOLD if sel else CREAM, value, anchor='end')
        by, bw = y + h - 30, w - 28
        if kind == 'hue':
            for i in range(12):
                self.add(f'<rect x="{x + 14 + bw * i / 12:.1f}" y="{by}" width="{bw / 12 - 1:.1f}" height="12" '
                         f'fill="{HUES[(hue + i - 6) % 12]}"/>')
        else:
            self.add(f'<rect x="{x + 14}" y="{by + 4}" width="{bw}" height="5" rx="2" fill="{LINE}"/>')
            self.add(f'<rect x="{x + 14}" y="{by + 4}" width="{bw * 0.62:.0f}" height="5" rx="2" '
                     f'fill="{GOLD if sel else MUTED}"/>')
        self.add(f'<rect x="{x + 14 + bw * 0.62 - 3:.0f}" y="{by - 2}" width="6" height="17" rx="2" fill="{CREAM}"/>')
        return self.add('</g>')

    def row(self, items, y=330, h=88, x0=16, x1=704, k=4, sel=1, first=0, overflow=True, kind='bar'):
        gap = 12
        cw = (x1 - x0 - gap * (k - 1)) / k
        shown = items[first:first + k]
        for i, (n, v) in enumerate(shown):
            self.chip(x0 + i * (cw + gap), y, cw, h, n, v, sel=first + i == sel, kind=kind)
        if overflow:
            more_l, more_r = first > 0, first + k < len(items)
            for side, on in (('l', more_l), ('r', more_r)):
                if not on:
                    continue
                cx = x0 - 2 if side == 'l' else x1 + 2
                self.add(f'<circle cx="{cx}" cy="{y + h / 2}" r="15" fill="{GOLD}"/>')
                arrow = (f'M{cx + 4},{y + h / 2 - 7} L{cx - 4},{y + h / 2} L{cx + 4},{y + h / 2 + 7}' if side == 'l'
                         else f'M{cx - 4},{y + h / 2 - 7} L{cx + 4},{y + h / 2} L{cx - 4},{y + h / 2 + 7}')
                self.add(f'<path d="{arrow}" fill="none" stroke="{INK}" stroke-width="3" stroke-linecap="round"/>')
        return self

    def dots(self, n, at, cx=360, y=36, gap=18):
        x = cx - gap * (n - 1) / 2
        self.glass(x - 18, y - 16, gap * (n - 1) + 36, 32, r=16, op=0.7)
        for i in range(n):
            if i == at:
                self.add(f'<rect x="{x + i * gap - 9}" y="{y - 4}" width="18" height="8" rx="4" fill="{GOLD}"/>')
            else:
                self.add(f'<circle cx="{x + i * gap}" cy="{y}" r="4" fill="{CREAM}" opacity="0.6"/>')
        return self

    def icon(self, k, cx, cy, s=14, color=CREAM):
        g = []
        if k == 0:     # Base: two stacked squares
            g.append(f'<rect x="{cx - s * .8}" y="{cy - s * .4}" width="{s * 1.1}" height="{s * 1.1}" rx="3" fill="none" '
                     f'stroke="{color}" stroke-width="2.4"/>')
            g.append(f'<rect x="{cx - s * .3}" y="{cy - s * .8}" width="{s * 1.1}" height="{s * 1.1}" rx="3" '
                     f'fill="{color}" opacity="0.5"/>')
        elif k == 1:   # Colour: a small wheel
            for i in range(6):
                a0, a1 = math.radians(i * 60 - 90), math.radians(i * 60 - 30)
                g.append(f'<path d="M{cx},{cy} L{cx + s * math.cos(a0):.1f},{cy + s * math.sin(a0):.1f} A{s},{s} 0 0 1 '
                         f'{cx + s * math.cos(a1):.1f},{cy + s * math.sin(a1):.1f}Z" fill="{HUES[i * 2]}"/>')
        elif k == 2:   # Split tone: warm and cool halves
            g.append(f'<path d="M{cx},{cy - s} A{s},{s} 0 0 0 {cx},{cy + s}Z" fill="#4f7fd8"/>')
            g.append(f'<path d="M{cx},{cy - s} A{s},{s} 0 0 1 {cx},{cy + s}Z" fill="#e0a050"/>')
        elif k == 3:   # WB: a sun
            g.append(f'<circle cx="{cx}" cy="{cy}" r="{s * .45}" fill="none" stroke="{color}" stroke-width="2.4"/>')
            for i in range(8):
                a = math.radians(i * 45)
                g.append(f'<line x1="{cx + s * .7 * math.cos(a):.1f}" y1="{cy + s * .7 * math.sin(a):.1f}" '
                         f'x2="{cx + s * math.cos(a):.1f}" y2="{cy + s * math.sin(a):.1f}" stroke="{color}" '
                         'stroke-width="2.4" stroke-linecap="round"/>')
        elif k == 4:   # Tone curve: an S in a box
            g.append(f'<rect x="{cx - s}" y="{cy - s}" width="{2 * s}" height="{2 * s}" rx="3" fill="none" '
                     f'stroke="{color}" stroke-width="1.6" opacity="0.6"/>')
            g.append(f'<path d="M{cx - s},{cy + s} C{cx - s * .2},{cy + s} {cx + s * .2},{cy - s} {cx + s},{cy - s}" '
                     f'fill="none" stroke="{color}" stroke-width="2.6"/>')
        elif k == 5:   # Colour mix: three circles
            for i, c in enumerate(('#e0504a', '#4ac060', '#4a7ae0')):
                a = math.radians(i * 120 - 90)
                g.append(f'<circle cx="{cx + s * .42 * math.cos(a):.1f}" cy="{cy + s * .42 * math.sin(a):.1f}" '
                         f'r="{s * .55}" fill="{c}" opacity="0.75"/>')
        elif k == 6:   # Detail: grain dots
            for i in range(3):
                for j in range(3):
                    g.append(f'<circle cx="{cx - s * .7 + i * s * .7}" cy="{cy - s * .7 + j * s * .7}" '
                             f'r="{2.6 if (i + j) % 2 else 1.8}" fill="{color}"/>')
        return self.add(''.join(g))

    def gesture(self, x0, y0, x1, y1, label, lx=None, ly=None, anchor='middle', tap=False):
        """A finger's path (or a tap) with its meaning"""
        if tap:
            self.add(f'<circle cx="{x0}" cy="{y0}" r="16" fill="{CREAM}" fill-opacity="0.25" stroke="{CREAM}" '
                     'stroke-width="2.5"/>')
            self.add(f'<circle cx="{x0}" cy="{y0}" r="6" fill="{CREAM}"/>')
        else:
            ang = math.atan2(y1 - y0, x1 - x0)
            hx, hy = x1 - 14 * math.cos(ang), y1 - 14 * math.sin(ang)
            self.add(f'<line x1="{x0}" y1="{y0}" x2="{hx:.1f}" y2="{hy:.1f}" stroke="{CREAM}" stroke-width="5" '
                     'stroke-linecap="round" stroke-dasharray="1 10"/>')
            p1 = (x1 - 18 * math.cos(ang - .5), y1 - 18 * math.sin(ang - .5))
            p2 = (x1 - 18 * math.cos(ang + .5), y1 - 18 * math.sin(ang + .5))
            self.add(f'<path d="M{p1[0]:.1f},{p1[1]:.1f} L{x1},{y1} L{p2[0]:.1f},{p2[1]:.1f}" fill="none" '
                     f'stroke="{CREAM}" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/>')
            self.add(f'<circle cx="{x0}" cy="{y0}" r="11" fill="{CREAM}" fill-opacity="0.35" stroke="{CREAM}" '
                     'stroke-width="2"/>')
        if not label:
            return self
        lx = x0 if lx is None else lx
        ly = (y0 - 26) if ly is None else ly
        w = len(label) * 8.4 + 24
        bx = lx - w / 2 if anchor == 'middle' else lx if anchor == 'start' else lx - w
        self.add(f'<rect x="{bx:.0f}" y="{ly - 20}" width="{w:.0f}" height="30" rx="15" fill="{GOLD}"/>')
        return self.text(bx + w / 2, ly, 15, INK, label, anchor='middle')


# ------------------------------------------------------------------------------------------------- the five ideas

def tone_picture(s, x=472, y=72, sel=1):
    return s.curve(x, y, 232, 232, sel=sel)


def idea1():
    """Dial & dots"""
    a = S().title('Colour', 'Red').dots(7, 1).live().wheel(588, 188, 104)
    a.row([('Hue', '+1'), ('Saturation', '+2'), ('Lightness', '-1')], sel=1, k=3, kind='hue', overflow=False)
    a.hintbar([('REAR', 'Tool'), ('◀▶', 'H S L'), ('FRONT', 'Adjust'), ('▲▼', 'Colour'), ('MENU', 'Back')])
    b = S(dim=0.15).dots(7, 4).live()
    b.glass(150, 70, 420, 64, r=32, op=0.9)
    b.text(205, 111, 18, MUTED, '‹ White balance', anchor='middle', op=0.8)
    b.text(360, 113, 26, CREAM, 'Tone curve', anchor='middle')
    b.text(515, 111, 18, MUTED, 'Colour mix ›', anchor='middle', op=0.8)
    b.add(f'<circle cx="360" cy="250" r="54" fill="{SURFACE}" fill-opacity="0.8" stroke="{GOLD}" stroke-width="3"/>')
    b.text(360, 245, 15, MUTED, 'REAR', anchor='middle').text(360, 270, 24, GOLD, '⟳', anchor='middle')
    b.hintbar([('REAR', 'Tool'), ('MENU', 'Recipe')])
    c = S().title('Tone curve', '2 of 7').dots(7, 4).live()
    tone_picture(c)
    c.row(TONE, sel=1, first=0)
    c.hintbar([('REAR', 'Tool'), ('◀▶', 'Control'), ('FRONT', 'Adjust'), ('HOLD OK', 'Reset')])
    d = S(dim=0.3).title('Tone curve', '2 of 7').dots(7, 4).live()
    tone_picture(d)
    d.row(TONE, sel=1, first=0)
    d.gesture(140, 200, 320, 200, 'Swipe the picture: next tool', ly=170)
    d.gesture(360, 36, 0, 0, 'Tap a dot: that tool', tap=True, lx=300, ly=96)
    d.gesture(100, 395, 160, 395, 'Slide along a control: adjust', lx=240, ly=318)
    return ('Idea 1 · Dial and dots',
            'The rear dial (or a swipe across the picture) steps through the tools; a row of dots at the top says '
            'where you are, and the tool names slide past as it turns.',
            [(a, 'Colour: the dots say tool 2 of 7'), (b, 'Turning the rear dial: the names slide past, the picture '
              'follows at once'), (c, 'Tone curve: chevrons and "2 of 7" say there are more controls'),
             (d, 'Touch: swipe the picture for the next tool, slide a control to adjust')],
            ['Rear dial: tool (previous / next)', 'Front dial: the value', '◀ ▶: control along the row; ▲ ▼ a column',
             'MENU: back to the recipe'],
            ['Swipe across the picture: next / previous tool', 'Tap a dot: jump to that tool',
             'Tap a control: select it; slide along it: adjust'],
            ['Fastest: one click per tool, from anywhere', 'Least on screen: the picture stays clear',
             'Swipe-between-pages is familiar from phones'],
            ['Breaks the round-14 rule (dials change values): Points\' "out", the second value of two-value controls '
             'need another key', 'Dots alone do not name the tools: the names show only while turning'])


def tabs_header(s, at, focus=False, lib=False):
    s.glass(0, 0, 720, 96 if lib else 58, r=0, op=0.86, stroke='none')
    y = 36
    if lib:
        s.text(16, 26, 17, MUTED, 'RECIPES').text(120, 26, 17, GOLD, 'COLOUR')
        s.text(704, 26, 15, MUTED, 'Portra 400 · Edit', anchor='end')
        s.add(f'<line x1="0" y1="40" x2="720" y2="40" stroke="{LINE}"/>')
        y = 74
    x = 16
    s.tab_x = []
    for i, n in enumerate(SHORT):
        w = len(n) * 10.5 + 40
        s.tab_x.append(x + w / 2)
        on = i == at
        if on:
            s.add(f'<rect x="{x - 4}" y="{y - 24}" width="{w}" height="34" rx="8" fill="{RAISED}" '
                  f'stroke="{GOLD if focus else LINE}" stroke-width="{2.5 if focus else 1}"/>')
        s.icon(i, x + 10, y - 7, 8, GOLD if on else MUTED)
        s.text(x + 24, y, 17, GOLD if on else MUTED, n, op=1 if on else 0.85)
        if on:
            s.add(f'<rect x="{x + 24}" y="{y + 5}" width="{len(n) * 10}" height="3" rx="1.5" fill="{GOLD}"/>')
        x += w + 6
    return s


def idea2():
    """Tabs, as the camera's MENU"""
    a = S(photo=False)
    a.text(16, 30, 18, GOLD, 'RECIPES').text(120, 30, 18, MUTED, 'INGREDIENTS')
    a.add(f'<rect x="16" y="36" width="84" height="3" rx="1.5" fill="{GOLD}"/>')
    a.text(704, 30, 15, MUTED, 'Color Creator', anchor='end')
    a.add(f'<line x1="0" y1="44" x2="720" y2="44" stroke="{LINE}"/>')
    a.text(16, 74, 18, CREAM, 'Colour').text(100, 74, 18, MUTED, 'Mono')
    for i, (n, sel) in enumerate((('Portra 400', 1), ('My street', 0), ('Velvia warm', 0))):
        if sel:
            a.add(f'<rect x="12" y="{96 + i * 50}" width="320" height="44" rx="8" fill="{RAISED}"/>')
            a.add(f'<rect x="12" y="{96 + i * 50}" width="4" height="44" rx="2" fill="{GOLD}"/>')
        a.text(30, 126 + i * 50, 22, CREAM, n)
    a.text(360, 126, 24, CREAM, 'Portra 400').text(360, 150, 15, MUTED, 'Your recipe')
    a.text(360, 190, 14, MUTED, 'ITS TOOLS (RIGHT OPENS THE FIRST)')
    for i in range(7):
        a.icon(i, 380 + i * 46, 222, 13, GOLD if i == 0 else MUTED)
    a.hints([('OK', 'Shoot'), ('▶', 'Edit'), ('INFO', 'More')])
    b = tabs_header(S(), 1, focus=True, lib=True).wheel(588, 230, 96)
    b.glass(620, 104, 84, 36, r=10).add(f'<circle cx="638" cy="122" r="5" fill="{ALERT}"/>').text(692, 128, 15, CREAM, 'Live', anchor='end')
    b.row([('Hue', '+1'), ('Saturation', '+2'), ('Lightness', '-1')], y=338, sel=1, k=3, kind='hue', overflow=False)
    b.hintbar([('◀▶', 'Tool'), ('▼', 'Into the tool'), ('DIAL', 'Adjust'), ('MENU', 'Recipes')])
    c = tabs_header(S(), 4, lib=True)
    tone_picture(c, y=110)
    c.row(TONE, sel=2, first=1)
    c.hintbar([('▲', 'Tabs'), ('◀▶', 'Control'), ('DIAL', 'Adjust'), ('HOLD OK', 'Reset')])
    d = tabs_header(S(dim=0.3), 4, lib=True)
    tone_picture(d, y=110)
    d.row(TONE, sel=2, first=1)
    d.gesture(d.tab_x[4], 66, 0, 0, 'Tap a tab: that tool', tap=True, lx=d.tab_x[4], ly=146)
    d.gesture(400, 230, 200, 230, 'Swipe the picture: next tab', lx=290, ly=196)
    d.gesture(300, 395, 360, 395, 'Slide a control', lx=330, ly=318)
    return ('Idea 2 · Tabs, as the camera\'s MENU',
            'The library\'s two tab rows stay at the top in the editor, and the tools become a third row: you never '
            'leave "Studio", you move along its tabs as in the camera\'s own MENU.',
            [(a, 'Library: a recipe shows its tools; Right opens the first'), (b, 'Editor: the tab row stays, '
              'the D-pad on the tabs moves between tools'), (c, 'Tone curve: Up goes back to the tabs; chevrons '
              'on the row'), (d, 'Touch: tap a tab; swipe across the picture for the next')],
            ['▲ from the controls: up to the tabs', '◀ ▶ on the tabs: tool (the view follows at once)',
             '▼: into the tool\'s controls', 'Dials: values (the round-14 rule kept)', 'MENU: back to the recipes'],
            ['Tap a tab: that tool', 'Swipe across the picture: next / previous tab', 'Slide a control: adjust'],
            ['One place: the library and the editor look the same', 'Every tool named on screen at all times',
             'Moves like the camera\'s own MENU'],
            ['The header takes 96 px off the top of the picture', '▲ means "tabs" only on the top row: column tools '
             '(Detail, Colour\'s colours) need ▲ for their own rows', 'The largest rebuild of the five'])


def rail(s, at, focus=True, expanded=True):
    w = 64 if not expanded else 64
    s.glass(10, 70, w, 7 * 50 + 12, r=16, op=0.86, stroke=GOLD if focus else LINE, sw=2 if focus else 1.5)
    for i in range(7):
        cy = 70 + 6 + i * 50 + 25
        if i == at:
            s.add(f'<rect x="16" y="{cy - 21}" width="{w - 12}" height="42" rx="10" fill="{RAISED}"/>')
            s.add(f'<rect x="12" y="{cy - 14}" width="4" height="28" rx="2" fill="{GOLD}"/>')
        s.icon(i, 42, cy, 13, GOLD if i == at else (CREAM if focus else MUTED))
    if focus and expanded:
        cy = 70 + 6 + at * 50 + 25
        n = TOOLS[at]
        s.glass(84, cy - 20, len(n) * 11 + 30, 40, r=10, op=0.9)
        s.text(99, cy + 7, 18, CREAM, n)
    return s


def idea3():
    """Icon rail"""
    a = rail(S(), 1, focus=True).live().wheel(588, 188, 104)
    a.row([('Hue', '+1'), ('Saturation', '+2'), ('Lightness', '-1')], x0=86, sel=-1, k=3, kind='hue',
          overflow=False)
    a.hintbar([('▲▼', 'Tool'), ('▶', 'Adjust'), ('DIAL', 'Adjust'), ('MENU', 'Recipes')])
    b = rail(S(), 1, focus=False).live().wheel(588, 188, 104)
    b.title('Colour', 'Red', x=86)
    b.row([('Hue', '+1'), ('Saturation', '+2'), ('Lightness', '-1')], x0=86, sel=1, k=3, kind='hue',
          overflow=False)
    b.hintbar([('◀', 'Tools'), ('◀▶', 'H S L'), ('DIAL', 'Adjust'), ('HOLD OK', 'Reset')])
    c = rail(S(), 4, focus=False).live()
    c.title('Tone curve', '3 of 7', x=86)
    tone_picture(c)
    c.row(TONE, x0=104, sel=2, first=1, k=3)
    c.hintbar([('◀', 'Tools'), ('◀▶', 'Control'), ('DIAL', 'Adjust'), ('HOLD OK', 'Reset')])
    d = rail(S(dim=0.3), 4, focus=False).live()
    tone_picture(d)
    d.row(TONE, x0=104, sel=2, first=1, k=3)
    d.gesture(42, 151, 0, 0, 'Tap an icon: that tool', tap=True, lx=170, ly=146, anchor='start')
    d.gesture(84, 250, 84, 390, 'Slide the rail', lx=96, ly=228, anchor='start')
    d.gesture(330, 395, 390, 395, 'Slide a control', lx=360, ly=318)
    return ('Idea 3 · Icon rail, as the camera\'s colour editor',
            'Caduceus-styled icons down the left over Live View, as the stock Colour Profile editor. The rail is the '
            'tool list: Up / Down changes the tool and its picture at once, Right goes into its controls.',
            [(a, 'On the rail: ▲▼ changes tool and view at once, its name beside it'), (b, 'In the controls: the '
              'rail stays, dimmed, with the tool marked'), (c, 'Tone curve: three controls at a time, chevrons '
              'for the rest'), (d, 'Touch: tap an icon; slide a control')],
            ['On the rail: ▲ ▼ tool, ▶ into its controls', 'In a tool: ◀ from the first control back to the rail '
             '(MENU too)', 'Switching: ◀ then ▼ (was MENU, ▼, ▶)', 'Dials: values (the rule kept)'],
            ['Tap an icon: that tool', 'Slide along the rail: through the tools', 'Slide a control: adjust'],
            ['Closest to what the camera teaches (its own editor\'s icons)', 'Always clear which tool you are in',
             'The separate tool list page goes away'],
            ['About 70 px off the picture\'s left', '◀ on the first control means "rail": rows that start at the '
             'left edge need care', 'Icons must be learnt (the name shows only on the rail)'])


def dock(s, at, focus=False, offset=0):
    s.glass(0, 384, 720, 96, r=0, op=0.9, stroke='none')
    w = 112
    for i in range(7):
        x = 8 + (i - offset) * (w + 6)
        if x < -w or x > 720:
            continue
        on = i == at
        s.add(f'<rect x="{x}" y="392" width="{w}" height="80" rx="12" fill="{RAISED if on else SURFACE}" '
              f'stroke="{GOLD if on and focus else (GOLD if on else LINE)}" stroke-width="{3 if on else 1}"/>')
        s.icon(i, x + w / 2, 422, 15, GOLD if on else CREAM)
        s.text(x + w / 2, 460, 15, GOLD if on else MUTED, SHORT[i], anchor='middle')
    return s


def slider(s, name, value, y=318, focus=True):
    s.glass(16, y, 688, 56, r=12, op=0.86, stroke=GOLD if focus else LINE, sw=2.5 if focus else 1.5)
    s.text(32, y + 35, 20, CREAM, name).text(688, y + 36, 24, GOLD, value, anchor='end')
    s.add(f'<rect x="190" y="{y + 26}" width="420" height="6" rx="3" fill="{LINE}"/>')
    s.add(f'<rect x="400" y="{y + 26}" width="80" height="6" rx="3" fill="{GOLD}"/>')
    s.add(f'<line x1="400" y1="{y + 16}" x2="400" y2="{y + 42}" stroke="{MUTED}" stroke-width="2"/>')
    return s.add(f'<circle cx="480" cy="{y + 29}" r="11" fill="{CREAM}" stroke="{INK}" stroke-width="2"/>')


def pills(s, items, sel, y=270, x=16):
    for i, (n, v) in enumerate(items):
        w = len(n) * 9.5 + 26
        on = i == sel
        s.add(f'<rect x="{x}" y="{y}" width="{w}" height="34" rx="17" fill="{GOLD if on else SURFACE}" '
              f'fill-opacity="{1 if on else 0.84}" stroke="{LINE}"/>')
        s.text(x + w / 2, y + 23, 16, INK if on else CREAM, n, anchor='middle')
        x += w + 8
    return s


def idea4():
    """Dock"""
    a = dock(S(), 1).live().wheel(600, 150, 92)
    pills(a, [('Red', 0), ('Hue', 0), ('Saturation', 0), ('Lightness', 0)], 2)
    slider(a, 'Saturation', '+2')
    b = dock(S(), 4).live()
    b.curve(500, 72, 204, 186, sel=1)
    pills(b, TONE, 1)
    slider(b, 'Shadows', '+2')
    c = dock(S(dim=0.1), 4, focus=True, offset=2).live()
    c.glass(16, 300, 300, 64, r=12)
    c.text(32, 340, 18, CREAM, '▲ ▼ rows   ◀ ▶ along a row')
    c.add(f'<rect x="0" y="384" width="40" height="96" fill="url(#fadeL)"/>')
    d = dock(S(dim=0.3), 4).live()
    pills(d, TONE, 1)
    slider(d, 'Shadows', '+2')
    d.gesture(560, 430, 330, 430, 'Swipe the dock', lx=318, ly=430, anchor='end')
    d.gesture(600, 287, 0, 0, 'Tap a pill', tap=True, lx=640, ly=246)
    d.gesture(420, 347, 520, 347, 'Drag the slider', lx=430, ly=246)
    return ('Idea 4 · Dock, as a phone editor',
            'The tools in a dock along the bottom, always there; above it the tool\'s controls as pills and one large '
            'slider for the one picked. Cut-off pills and tiles at the edges say there are more.',
            [(a, 'Colour: pick the colour and property as pills, one slider'), (b, 'Tone curve: seven pills in a row, '
              'Shadows picked'), (c, 'Moving along the dock: the tiles scroll, cut off at the edges'),
             (d, 'Touch: swipe the dock, tap a pill, drag the slider')],
            ['▲ ▼: between the dock, the pills and the slider', '◀ ▶: along the row in focus', 'Dials: the slider '
             '(front) and the next pill (rear)', 'MENU: back to the recipes'],
            ['Swipe the dock; tap a tool', 'Tap a pill: that control', 'Drag the slider: adjust'],
            ['Every tool and every control named on screen', 'Touch-native: how phone editors work, overflow obvious',
             'One control at a time: very clear'],
            ['Bottom 160 px of the picture covered', 'More presses with the keys (three rows to move between)',
             'Unlike the camera\'s own screens; the tool\'s picture (wheel, curve) gets smaller'])


def idea5():
    """Clean picture, quick palette"""
    a = S()
    a.glass(210, 14, 300, 44, r=22, op=0.8)
    a.icon(4, 238, 36, 10, GOLD)
    a.text(258, 43, 18, CREAM, 'Tone curve ·').text(380, 43, 18, GOLD, 'Shadows +2')
    a.add(f'<rect x="230" y="64" width="260" height="4" rx="2" fill="{CREAM}" opacity="0.35"/>')
    a.add(f'<rect x="360" y="64" width="40" height="4" rx="2" fill="{GOLD}"/>')
    a.hints([('▲▼', 'Control'), ('DIAL', 'Adjust'), ('INFO', 'Tools'), ('MENU', 'Done')])
    b = S(dim=0.35)
    b.glass(230, 70, 260, 7 * 40 + 20, r=16, op=0.92)
    for i, (n, v) in enumerate(TONE):
        y = 80 + i * 40
        if i == 1:
            b.add(f'<rect x="240" y="{y}" width="240" height="36" rx="8" fill="{RAISED}" stroke="{GOLD}" '
                  'stroke-width="2"/>')
        b.text(258, y + 25, 18, GOLD if i == 1 else CREAM, n).text(466, y + 25, 18, MUTED, v, anchor='end')
    b.curve(510, 140, 196, 196, sel=1)
    c = S(dim=0.55)
    c.text(360, 52, 16, MUTED, 'ALL TOOLS', anchor='middle')
    for i in range(7):
        col, rw = i % 4, i // 4
        x, y = 40 + col * 164 + (82 if rw else 0), 74 + rw * 176
        on = i == 4
        c.glass(x, y, 148, 160, r=16, op=0.9, stroke=GOLD if on else LINE, sw=3 if on else 1.5)
        c.icon(i, x + 74, y + 62, 30, GOLD if on else CREAM)
        c.text(x + 74, y + 132, 17, GOLD if on else CREAM, TOOLS[i], anchor='middle')
    c.hints([('◀▶▲▼', 'Tool'), ('OK', 'Open'), ('INFO', 'Close')])
    d = S(dim=0.3)
    d.glass(210, 14, 340, 44, r=22, op=0.8)
    d.icon(4, 238, 36, 10, GOLD)
    d.text(258, 43, 18, CREAM, 'Tone curve ·').text(380, 43, 18, GOLD, 'Shadows +2')
    d.gesture(360, 290, 360, 170, 'Swipe up / down: control', lx=360, ly=330)
    d.gesture(140, 230, 300, 230, 'Swipe left / right: adjust', lx=200, ly=196)
    d.gesture(522, 36, 0, 0, 'Tap the pill: all tools', tap=True, lx=560, ly=100)
    return ('Idea 5 · Clean picture, quick palette',
            'The picture nearly bare: one pill says the tool, control and value. Up / Down (or a vertical swipe) '
            'brings up the controls list; INFO opens every tool at once, any one two presses away.',
            [(a, 'Adjusting: only the pill and its value over the picture'), (b, '▲▼ or a vertical swipe: the '
              'tool\'s controls list, the curve beside it'), (c, 'INFO: all tools as tiles, jump to any'),
             (d, 'Touch: swipe up / down for the control, left / right to adjust')],
            ['▲ ▼: control (the list shows while moving)', 'Dials: the value', 'INFO: all tools (◀ ▶ ▲ ▼, OK)',
             'MENU: done'],
            ['Swipe up / down on the picture: control', 'Swipe left / right on the picture: adjust',
             'Tap the pill: all tools'],
            ['The most picture of the five', 'Any tool in two presses; any number of controls fits the list',
             'Gestures need no targets: easy with a thumb'],
            ['Least visible: which controls exist must be learnt', 'The tool\'s picture (wheel, curve) shows only while '
             'choosing', 'Furthest from Studio today'])


# ------------------------------------------------------------------------------------------------- the page

CSS = f"""
body {{ margin: 0; background: {INK}; font-family: {FONT}; color: {CREAM}; }}
.sheet {{ width: 1520px; padding: 28px; box-sizing: border-box; background: {BG}; }}
h1 {{ margin: 0 0 6px; font-size: 34px; }} h1 span {{ color: {GOLD}; }}
.pitch {{ font-size: 18px; color: {MUTED}; margin: 0 0 22px; max-width: 1400px; line-height: 1.4; }}
.grid {{ display: grid; grid-template-columns: 720px 720px; gap: 18px 24px; }}
.cell svg {{ display: block; border-radius: 10px; border: 1px solid {LINE}; }}
.cap {{ font-size: 16px; color: {CREAM}; margin-top: 8px; }} .cap b {{ color: {GOLD}; margin-right: 6px; }}
.notes {{ display: grid; grid-template-columns: 1fr 1fr 1fr 1fr; gap: 18px; margin-top: 24px; }}
.box {{ background: {SURFACE}; border: 1px solid {LINE}; border-radius: 12px; padding: 14px 16px; }}
.box h3 {{ margin: 0 0 8px; font-size: 14px; letter-spacing: .08em; color: {MUTED}; }}
.box ul {{ margin: 0; padding-left: 18px; font-size: 15px; line-height: 1.45; }}
.pro h3 {{ color: #8fd6a0; }} .con h3 {{ color: {ALERT}; }}
.foot {{ margin-top: 16px; font-size: 13px; color: {DIM}; }}
"""


def page(n, idea, of='mock-up {n} of 5 (2026-12-10)'):
    title, pitch, panels, keys, touch, pros, cons = idea
    num, name = title.split(' · ', 1)
    cells = ''.join(f'<div class="cell">{s.svg()}<div class="cap"><b>{chr(65 + i)}</b>{esc(c)}</div></div>'
                    for i, (s, c) in enumerate(panels))
    defs = (f'<svg width="0" height="0"><defs><linearGradient id="fadeL"><stop offset="0" stop-color="{INK}"/>'
            f'<stop offset="1" stop-color="{INK}" stop-opacity="0"/></linearGradient></defs></svg>')
    box = lambda cls, h, items: (f'<div class="box {cls}"><h3>{h}</h3><ul>' +
                                 ''.join(f'<li>{esc(i)}</li>' for i in items) + '</ul></div>')
    return (f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>{esc(title)}</title><style>{CSS}</style></head>'
            f'<body><div class="sheet">{defs}<h1>{esc(num)} · <span>{esc(name)}</span></h1>'
            f'<p class="pitch">{esc(pitch)}</p><div class="grid">{cells}</div><div class="notes">'
            f'{box("", "KEYS", keys)}{box("", "TOUCH", touch)}{box("pro", "FOR", pros)}{box("con", "AGAINST", cons)}'
            f'</div><div class="foot">R5-11 design spike, {of.format(n=n)}. Hand-drawn in Studio\'s navy '
            'palette over a sample photo for Live View; not the camera\'s renderer, not built.</div></div></body></html>')


def main():
    global PHOTO_URI
    out = Path(sys.argv[1] if len(sys.argv) > 1 else '.')
    out.mkdir(parents=True, exist_ok=True)
    PHOTO_URI = 'data:image/jpeg;base64,' + base64.b64encode(PHOTO.read_bytes()).decode()
    pages = []
    for n, f in enumerate((idea1, idea2, idea3, idea4, idea5), 1):
        p = out / f'idea-{n}.html'
        p.write_text(page(n, f()), encoding='utf-8')
        pages.append(p)
    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        print('Playwright not found: HTML only')
        return
    with sync_playwright() as pw:
        b = pw.chromium.launch()
        pg = b.new_page(viewport={'width': 1520, 'height': 1000}, device_scale_factor=2)
        for p in pages:
            pg.goto(p.resolve().as_uri())
            pg.wait_for_timeout(300)
            pg.locator('.sheet').screenshot(path=str(p.with_suffix('.jpg')), type='jpeg', quality=88)
            print(p.with_suffix('.jpg'))
        b.close()


PHOTO_URI = ''
if __name__ == '__main__':
    main()
