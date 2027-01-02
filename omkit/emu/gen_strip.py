#!/usr/bin/env python3
"""The exhaustive cases of omkit3/STRIP-TEST-PLAN.md, written as omkit/emu/strip/gen-*.json for run_strip.py. Every
number, row, view, pick and touch area of the strip is walked from tables of what the plan says; run after a change here:

    python3 omkit/emu/gen_strip.py

Limits the plan does not give (or gives differently) are workspace.c's ws_lo / ws_hi and mono.c's mono_lo / mono_hi."""
import json
import re
from pathlib import Path

OUT = Path(__file__).resolve().parent / 'strip'
PICTURE = 'tap:360,120'                 # above it all: folds a tool's page or a list, nothing on the tools' row or a question


class Case:
    def __init__(self, name, about, **extra):
        self.name, self.about, self.extra, self.steps, self.marks, self.places = name, about, extra, [], 0, 7

    def __call__(self, token, **want):
        m = re.fullmatch(r'item([+-])(\d+)', token)
        if m:                               # on the lists: as many recipes along by Left or Right (D337)
            key = 'right' if m.group(1) == '+' else 'left'
            self.steps += [[key, {}] for _ in range(int(m.group(2)) - 1)]
            token = key
        if token.startswith('tool:'):       # from a list: a tap on the sign, which opens it
            token = 'on:rail,' + token[5:]
        m = re.fullmatch(r'(main|sub)[+-](\d+)', token)
        if m and int(m.group(2)) > 1:       # one detent at a time: OM-Emu loses detents of a larger turn
            token = 'turn:' + token
        self.steps.append([token, want] if want else [token, {}])

    def to(self, place, **want):
        """From a tool's page to another: a tap on its sign. 0: the lists"""
        if place:
            self(f'on:rail,{place}', place=place, **want)
        else:
            self('menu', rail=1)
            self('menu', rail=0, place=0, **want)

    def on_row(self):
        """On the tools' row, as the last step that says so has it"""
        return next((w['rail'] for _, w in reversed(self.steps) if 'rail' in w), 0)

    def keep(self):
        """Keep the record of the step just added; the name is used as $name / ^name"""
        self.marks += 1
        self.steps[-1][1]['keep'] = f'm{self.marks}'
        return f'm{self.marks}'

    def write(self):
        head = json.dumps({'name': self.name, 'about': self.about, **self.extra})[:-1]
        body = ',\n'.join('  ' + json.dumps(s) for s in self.steps)
        (OUT / f'{self.name}.json').write_text(f'{head},\n "steps": [\n{body}\n ]}}\n', encoding='utf-8')


def limits(c, lo, hi, back=None):
    """The front dial on the number just selected: to both limits, holding there, a step between, then the trash"""
    own = c.keep()
    span = hi - lo + 1
    c(f'main-{span}', value=lo)
    c('main-1', value=lo)
    c('main+1', value=lo + 1, dirty=1)
    c(f'main+{span}', value=hi)
    c('main+1', value=hi)
    c('delete', **(back or {'value': '$' + own}))


# The tools' places (D434) and the pages INFO goes through there: (tool, view)
PAGES = {1: [(9, 0)], 2: [(1, 0), (1, 1)], 3: [(2, 0), (2, 1)], 4: [(3, 0), (3, 1), (3, 2), (4, 0)], 5: [(5, 0), (5, 1)], 6: [(6, 0), (7, 0)]}
MONO_PAGES = {1: [(0, 0)], 2: [(3, 0), (3, 1)], 3: [(1, 0), (2, 0)], 4: [(4, 0), (5, 0)]}


def frame(c, place, rows, back=0, page=0):
    """The rules of a tool: rows, the fold, the pages, the row of tools, MENU. The tool is open on its first row, on page `page` of its place"""
    pages = (PAGES if c.places == 7 else MONO_PAGES)[place]
    for r in range(1, rows):
        c('down', row=r, rail=0, fold=0)
    c('down', rail=1, place=place)                       # Down past the last row: the tools
    c('down', rail=1, place=place)
    c('up', rail=0, row=rows - 1, place=place)           # Up is back in the page
    for r in range(rows - 2, -1, -1):
        c('up', row=r, rail=0, fold=0)
    c('up', rail=0, place=0)                             # Up above the first row: the recipes
    c('down', rail=0, place=place, row=0)                # Down: the tool used last
    c('menu', rail=1, place=place)
    c('ok', rail=0, place=place, row=0, visit=1)         # OK on the row goes in, as Up does
    if place == 1:                                       # Base opens on its first page, whatever it was left on
        for _ in range(page):
            c('info', place=place)
    for k in range(1, len(pages) + 1 if len(pages) > 1 else 1):
        tool, view = pages[(page + k) % len(pages)]
        c('info', tool=tool, view=view, place=place, dirty=0)
    c(PICTURE, fold=1, rail=0)
    c(PICTURE, fold=0, rail=0)
    c(PICTURE, fold=1)
    c('up', fold=0, rail=0)
    c(PICTURE, fold=1)
    c('menu', fold=0, place=place, rail=0)
    c('menu', rail=1, place=place)
    c(PICTURE, rail=1, fold=0)
    n = c.places                                         # its ends join; either dial goes one along
    c('left', rail=1, place=(place - 2) % n + 1)
    c('right', rail=1, place=place)
    c('sub-1', rail=1, place=place % n + 1)
    c('sub+1', rail=1, place=place)
    c('main+1', rail=1, place=place % n + 1)
    c('main-1', rail=1, place=place, dirty=0)
    c('up', rail=0, place=place, row=back)               # back: from the wheel or the grid, the row that shows its number
    if place == 1:
        for _ in range(page):
            c('info', place=place)
    if back:
        c('up', row=0)


def leave(c, place):
    """MENU all the way out"""
    if not c.on_row():
        c('menu', rail=1, place=place)
    c('menu', place=0, rail=0, visit=1)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')


def colour(name, about, place, page=0, **extra):
    c = Case(f'gen-{name}', about, **extra)
    c('sub+3', kind=0, place=0, item=0)
    opened(c, place, page, PAGES)
    return c


def opened(c, place, page, pages):
    tool, view = pages[place][0]
    c(f'tool:{place}', place=place, rail=0, tool=tool, view=view, row=0, dirty=0)
    for tool, view in pages[place][1:page + 1]:
        c('info', place=place, rail=0, tool=tool, view=view, dirty=0)


def mono(name, about, place, page=0, **extra):
    c = Case(f'gen-{name}', about, **extra)
    c.places = 5
    c('sub+2', kind=1, item=0)
    opened(c, place, page, MONO_PAGES)
    return c


def slides(c, row, pick, lo, hi):
    want = {'row': row} if pick < 0 else {'row': row, 'pick': pick}
    c(f'slide:{row},{pick},100', value=hi, **want)
    c(f'slide:{row},{pick},0', value=lo, **want)


def looks():
    c = Case('gen-looks-colour', 'Colour: every recipe to both ends by the front dial, the fold, the card, touch, the trash, New recipe')
    c('sub+3', kind=0, place=0, rail=0, item=0)
    c('item-1', item=-5)
    c('item-1', item=-5)
    c('left', item=-5)
    c('delete', item=-5, sub=0)
    c('up', item=-5, sub=0)                           # nothing above (D337)
    c('main+1', item=-5, sub=6, grid=0)
    c('menu', item=-5, sub=0)
    c('info', item=-5, sub=0)
    for i in range(4):
        c('item+1', item=i, dirty=0)
    c('item+1', item=3)
    c('right', item=3)
    c('item-9', item=-5)
    c('item+9', item=3)
    c('left', item=2)
    c('right', item=3)
    c('delete', item=3, sub=5, choice=0)
    c('menu', item=3, sub=0)
    c('item-9', item=-5)
    c('item+1', item=0)
    c('on:sector,2', item=1, rail=0, sub=0)
    c('on:sector,2', item=1, sub=7)                   # the one shown: its card
    c(PICTURE, sub=0, fold=0)
    c('on:sector,1', item=0)
    c(PICTURE, fold=1)
    c('item+1', fold=1, item=1)
    c('item-1', fold=1, item=0)
    c('down', fold=0, item=0, rail=0)
    c(PICTURE, fold=1)
    c('menu', fold=0, visit=1, place=0)
    c('info', sub=7, item=0)                          # the recipe card
    c('item+1', sub=7, item=1)
    c('right', sub=7, item=2)
    c('item-9', sub=7)
    c('info', sub=0)
    c('info', sub=7)
    c('menu', sub=0, visit=1)
    c('item-9', item=-5)
    c('item+1', item=0)
    c('info', sub=7)
    c('down', sub=0, place=4, rail=0, dirty=0)        # Edit, from the card too
    c('menu', rail=1, place=4)
    for p in range(5, 8):
        c('right', place=p, rail=1, dirty=0)
    c('right', place=1, rail=1)                       # the ends join
    c('left', place=7, rail=1)
    for p in range(6, 0, -1):
        c('left', place=p, rail=1)
    c('main+1', place=2, rail=1, dirty=0)             # one along, as the rear dial
    c('main-1', place=1, rail=1, dirty=0)
    c('menu', rail=0, place=0, copies=0, visit=1, item=0)
    c('item-9', item=-5)
    c('ok', place=1, rail=0, tool=9, visit=1)         # Base's tiles
    c('menu', rail=1, place=1)
    c('menu', place=0, rail=0, copies=0)
    c('wait:3000', copies=0)
    c('on:view,2', kind=1, item=0)                    # 0 is the star
    c('on:view,4', kind=2, item=-18)
    c('on:view,3', kind=2, item=-26)
    c('on:view,3', kind=2, item=-26)
    c('on:view,1', kind=0, item=-5)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c

    c = Case('gen-lists', 'The rear dial changes the list, round and round (D430); each list is found where it was left')
    c('wait:100', kind=2, item=-18)
    c('sub+1', kind=2, item=-26)                      # Art, left of Stock
    c('item+4', item=-30)
    c('sub-1', kind=2, item=-18)
    c('item+1', item=-19)
    c('sub-1', kind=0, item=0)                        # the star holds nothing: passed over
    c('item+1', item=1)
    c('sub-1', kind=1, item=0)
    c('item+2', item=2)
    c('sub-1', kind=2, item=-30)
    c('sub-1', kind=2, item=-19)
    c('sub+4', kind=2, item=-19)                      # once round
    c('sub-1', kind=0, item=1)
    c('info', sub=7)
    c('sub-1', kind=1, item=2, sub=7)                 # the card goes along
    c('sub-1', kind=2, item=-30, sub=0)
    c('sub-1', kind=2, item=-19)
    c('info', sub=0)
    c('main+1', sub=6, grid=0)                        # a mode: Photo and Settings
    c('main+4', grid=4)
    c('ok', sub=8)
    c('menu', sub=6)
    c('main+1', grid=5)
    c('ok', sub=6)                                    # nothing to add to
    c('main+1', grid=6)
    c('ok', sub=3)
    c('menu', sub=6, grid=6)
    c('down', sub=0, place=0)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c

    c = Case('gen-add', 'Add recipes, from the options (D290), and back: a starter used becomes a recipe, once; one that is edited too; a black and white one goes to Mono')
    c('sub+3', kind=0, item=0)
    c('item+1', item=1)
    c('main+1', sub=6)
    c('on:act,5', grid=5)
    c('ok', sub=0, place=0, kind=0, item=1000)
    c('menu', visit=1, kind=0, item=1)                # back where it was opened
    c('main+1', sub=6)
    c('on:act,5', grid=5)
    c('ok', sub=0, place=0, kind=0, item=1000)
    c('sub+1', visit=1, kind=0, item=1)               # by the rear dial too
    c('item-2', item=-5)                              # New recipe
    c('main+1', sub=6, grid=0)
    c('main+5', sub=6, grid=5)
    c('ok', sub=0, kind=0, item=1000)
    c('item+2', item=1002)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', kind=0, item=4, copies=1, job=0)    # last of the Colour list
    c('main+1', sub=6)
    c('on:act,5', grid=5)
    c('ok', sub=0, place=0, kind=0, item=1000)
    c('item+2', item=1002)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=3)
    c('wait:900', item=4, copies=1)                   # the same: not added again
    c('main+1', sub=6)
    c('on:act,5', grid=5)
    c('ok', sub=0, place=0, kind=0, item=1000)
    c('item+1', item=1001)
    c('tool:4', place=4, dirty=0)
    c('main+1', dirty=1)
    c('menu', rail=1)
    c('menu', place=0)
    c('wait:3000')
    c('info', kind=0, item=5, copies=2, dirty=0, job=0)
    c('info', sub=0)
    c('main+1', sub=6)
    c('on:act,5', grid=5)
    c('ok', sub=0, place=0, kind=0, item=1000)
    c('item+30', kind=1, item=1105)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=4)
    c('wait:900', kind=1, item='<1000', job=0)
    c('menu', visit=0)
    yield c

    c = Case('gen-starters', 'A release\'s card: the ten colour and six black and white recipes of its IMPORT.TXT; one taken off the list, which makes the CAMERA.TXT (D463)', recipes=False)
    c('sub+3', kind=0, item=0)
    c('item+12', item=9)
    c('sub-1', kind=1, item=0)
    c('item+9', item=5)
    c('sub+1', kind=0, item=9)
    c('delete', sub=5)
    c('sub-1', choice=1)
    c('ok', sub=0)
    c('wait:3000', copies=0, job=0, message='Removed. Add recipes brings it back.')
    c('menu', visit=0)
    yield c

    c = Case('gen-options', 'The front dial: the actions by every key and by touch; New from this, Favourite, Recipe card, Rename, Delete, Settings')
    c('sub+3', kind=0, item=0)
    c('item+1', item=1)
    c('main+1', sub=6, grid=0, can=1017)
    c('main+1', grid=1, item=1)
    c('main+2', grid=3)
    c('ok', sub=5, choice=0)                          # Delete: asked
    c('menu', sub=6, grid=3, copies=0)
    c('up', grid=3, sub=6)                            # nothing above
    c('main+9', grid=6)                               # the ends stop
    c('ok', sub=3)
    c('menu', sub=6, grid=6)
    c('info', sub=6)
    c('down', sub=0, visit=1, item=1, rail=0, place=0)
    c('main-1', sub=0, item=1)                        # none picked, none to pick before the first
    c('main+2', grid=1, sub=6)
    c('main-1', grid=0, sub=6)
    c('main-1', sub=0, visit=1, item=1)               # back past the first: the recipe
    c('main+1', grid=0, sub=6)
    c('right', sub=0, item=2, kind=0)                 # Left and Right: the recipes, always
    c('left', sub=0, item=1)
    c('main+3', sub=6, grid=2)
    c('left', sub=0, item=0)
    c('right', sub=0, item=1)
    c('main+1', sub=6, grid=0)
    c('sub-1', sub=0, kind=1)                         # the rear dial: the next list, its recipes
    c('sub+1', sub=0, kind=0, item=1)
    c('main+1', sub=6, grid=0)
    c('on:act,2', grid=2, sub=6)
    c('on:act,2', sub=10)                             # done by touch: the groups
    c('menu', sub=6)
    c('menu', sub=0)
    c('main+1', sub=6, grid=0)
    c('ok', sub=0, place=4, rail=1, message='Your copy: Velvia 50 2')
    c('wait:3000')                          # its tools at once, saved behind it: said at the next key
    c('up', rail=0, job=0, copies=1)
    own = c.keep()
    c('main+1', value='^' + own, dirty=1, item=4)
    c('menu', rail=1)
    c('menu', place=0, item=4)
    c('wait:3000', copies=1)
    c('item-3', item=1)
    c('down', rail=0, place=4, value='$' + own, copies=1)     # the one it came from
    c('menu', rail=1)
    c('menu', place=0)
    c('item+3', item=4)
    c('main+1', sub=6, can=1017)
    c('main+1', grid=1)
    c('ok', sub=4, letter=0)
    c('menu', sub=6)                                  # back at the actions
    c('ok', sub=4)
    c('main+1', sub=4)
    c('ok', sub=0, place=0)
    c('wait:3000', copies=1, job=0, message='Renamed', item=4)
    c('ok', visit=1, message='')
    c('main+1', sub=6)
    c('main+3', grid=3)
    c('ok', sub=5, choice=0)
    c('ok', sub=6, copies=1)
    c('ok', sub=5)
    c('right', choice=1)
    c('ok', sub=0)
    c('wait:3000', copies=0, job=0, message='Deleted', place=0)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c

    c = Case('gen-options-mono', 'The options of a mono recipe: New recipe from this, Rename, Delete')
    c('sub+2', kind=1, item=0)
    c('item+1', item=1)
    c('main+1', sub=6, grid=0, can=1017)
    c('ok', sub=0)
    c('wait:3000', job=0, place=2, rail=1, dirty=0, message='Your copy: Red Filter 2')
    c('up', rail=0)
    c('main+1', dirty=1)
    c('menu', rail=1)
    c('menu', place=0)
    c('wait:3000', item=6)                 # the record is written at a key: the next one shows the save is over
    c('main+1', sub=6, can=1017, job=0)
    c('main+1', grid=1)
    c('ok', sub=4)
    c('main+1', sub=4)
    c('ok', sub=0)
    c('wait:3000', job=0, place=0, item=6, message='Renamed')
    c('main+1', sub=6)
    c('main+3', grid=3)
    c('ok', sub=5)
    c('main+1', choice=1)
    c('ok', sub=0)
    c('wait:3000', job=0, message='Deleted', place=0, kind=1)
    c('menu', visit=0)
    yield c

    c = Case('gen-looks-mono', 'Mono: every recipe to both ends, the trash, New recipe')
    c('sub+2', kind=1, item=0, place=0)
    c('item-1', item=-8)
    c('item-1', item=-8)
    c('delete', item=-8, sub=0)
    for i in range(6):
        c('item+1', item=i, dirty=0)
    c('item+1', item=5)
    c('item-12', item=-8)
    c('item+12', item=5)
    c('left', item=4)
    c('right', item=5)
    c('delete', item=5, sub=5, choice=0)
    c('menu', item=5, sub=0)
    c('on:sector,5', item=4)
    c('info', sub=7)
    c('info', sub=0)
    c('down', rail=0, place=2, dirty=0)
    c('menu', rail=1, place=2)
    for p in (3, 4, 5, 1, 2):
        c('right', place=p, rail=1, dirty=0)
    c('menu', rail=0, place=0)
    c('item-12', item=-8)
    c('ok', place=1, rail=0, tool=0, visit=1)
    c('menu', rail=1)
    c('menu', place=0, copies=0)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c

    c = Case('gen-looks-stock', 'Camera and Art: each to both ends, OK chooses and closes')
    c('wait:100', kind=2, item=-18)
    c('item-20', item=-16)
    c('left', item=-16)
    for i in range(17, 26):
        c('item+1', item=-i)
    c('item+1', item=-25)
    c('item-20', item=-16)
    c('item+2', item=-18)
    c('delete', item=-18, sub=0)
    c('sub+1', item=-26)
    for i in range(27, 57):
        c('item+1', item=-i)
    c('item+1', item=-56)
    c('item-32', item=-26)
    c('on:sector,2', item=-28)
    c(PICTURE, fold=1)
    c('down', fold=0)
    c('sub-1', item=-18)
    c('item+1', item=-19)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', kind=2, item=-19, place=0)
    c('sub+1')
    c('item-32', item=-26)
    c('item+2', item=-28)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=3)
    c('wait:900', kind=2, item=-28)
    c('s1', visit=0, state='0x108')
    yield c


def colour_tools():
    c = colour('base', "Base (D462): the tiles by each dial and by touch, a tile's recipes, kept by OK, given back by MENU, the trash, ISO", 1)
    frame(c, 1, 1)
    c('wait:100', pick=0, sub=0)
    for k in range(1, 7):
        c('sub-1', pick=k, dirty=0)
    c('sub-1', pick=6)
    c('left', pick=5)
    c('right', pick=6)
    c('sub+9', pick=0)
    c('ok', sub=2, rail=0)                            # All, from your recipes
    c('menu', sub=0, rail=0, place=1, pick=0, dirty=0)
    for k in range(7):                                # a tap opens its recipes, MENU is Base again
        c(f'on:sector,{k}', sub=2, rail=0, tool=9)
        c('menu', sub=0, rail=0, pick=k, dirty=0, visit=1)
    c('on:sector,6', sub=2, now=0)                   # ISO: its numbers, by either dial
    c('main+1', now=1)
    c('sub-3', now=4)
    c('sub+12', now=0)
    c('main+30', now=24)
    c('main-20', now=4)
    c('menu', sub=0, pick=6, dirty=0)
    c('main+1', sub=2)                                # the front dial opens it too
    c('on:item,5', now=5)
    c('ok', sub=0, pick=6, rail=0, visit=1)
    c('wait:1500', dirty=0)
    c('ok', sub=2, now=5)
    c('menu', sub=0)
    c('delete', visit=1)
    c('ok', sub=2, now=0)
    c('menu', sub=0)
    c('down', rail=1)
    c('delete', message='Reset')
    leave(c, 1)
    yield c

    c = colour('wb', 'White balance: six modes, Kelvin, amber and green, the grid\'s corners, the trash', 2)
    frame(c, 2, 2, 1)
    c('wait:100', now=2, param=-1)
    c('main+2', param=-1, dirty=0)
    c('sub+12', now=0)
    for i in range(1, 6):
        c('sub-1', now=i)
    c('sub-1', now=5, param=65)
    limits(c, -35, 20, back={'now': 2, 'param': -1})
    c('sub-12', now=5)
    c('slide:0,-1,100', value=20, param=65)
    c('slide:0,-1,0', value=-35)
    c('delete', now=2)
    c('down', row=1, pick=0, param=55)
    limits(c, -7, 7)
    c('sub-1', pick=1, param=56)
    limits(c, -7, 7)
    c('sub-3', pick=1)
    c('left', pick=0, param=55)
    own_a = c.keep()
    c('right', pick=1, param=56)
    own_g = c.keep()
    slides(c, 1, 0, -7, 7)
    slides(c, 1, 1, -7, 7)
    c('delete', value='$' + own_g)
    c('left', pick=0)
    c('delete', value='$' + own_a)
    c('info', view=1, row=0, param=56)                  # the grid (D104): the rear dial across, the front one up and down
    c('sub-14', param=56, value='=')
    c('main+15', value=7)
    c('info', view=0, row=1, pick=0, param=55, value=7)
    c('on:view,1', view=1, row=0, value=7)
    c('sub+15')
    c('right')                                          # nothing to pick: Left and Right go across too
    c('main-15', value=-7)
    c('on:view,0', view=0, row=1, pick=0, value=-6)
    c('on:view,1', view=1, row=0)
    c('delete', value='$' + own_g)                      # the trash: both ways
    c('on:view,0', view=0, row=1, value='$' + own_a)
    c('on:view,1', view=1, row=0)
    c('drag:363,272,719,72', value=7)
    c('drag:363,272,0,451', value=-7)
    c('on:view,0', view=0, value=-7)
    c('drag:60,172,600,172', value=-7)
    c('on:view,1', view=1, row=0)
    c('down', row=1, now=2, param=-1)
    for i in (3, 4, 5):
        c('sub-1', now=i, row=1)
    c('main+2', param=65)
    c('slide:1,-1,100', value=20, param=65)
    c('delete', now=2)
    c('down', rail=1)
    c('up', rail=0, row=1)
    c('up', row=0)
    c('menu', rail=1)
    c('delete', message='Reset')
    c('up', rail=0)
    c('on:ctl,1', row=1, now=2)
    c('on:item,0,1', now=0)
    c('on:item,4,1', now=4)
    c('info', view=0, row=0)
    c('on:ctl,1', row=1, value='$' + own_a)
    leave(c, 2)
    yield c

    picks = [(49, 7), (51, 7), (52, 7), (53, 7), (50, 7), (54, 2)]
    for part, rows in (('tone-rgb', (0,)), ('tone-red', (1,)), ('tone-green', (2,)), ('tone-blue', (3,))):
        row = rows[0]
        c = colour(part, f'Tone curve, row {row}: every number to its limits and back, both views, touch', 3)
        if row == 0:
            frame(c, 3, 4)
        for _ in range(row):
            c('down', row=_ + 1)
        line = picks if not row else [(78 + 5 * (row - 1) + k, 10) for k in range(5)]
        c('sub+12', pick=0, row=row)
        for k, (p, lim) in enumerate(line):
            if k:
                c('sub-1', pick=k, param=p)
            else:
                c('wait:100', pick=0, param=p)
            limits(c, -lim, lim)
        c('sub-3', pick=len(line) - 1)
        c('right', pick=len(line) - 1)
        c('on:view,1', view=1, row=row)
        for k, (p, lim) in enumerate(line):
            c(f'on:sector,{k}', pick=k, param=p, row=row)
        c('on:view,0', view=0, row=row)
        for k in range(5):
            c(f'on:sector,{k}', pick=k, param=line[k][0])
        if not row:
            slides(c, 0, 5, -2, 2)
            c('on:sector,0', pick=0)
        for r in range(4):
            c(f'on:ctl,{r}', row=r)
        c(f'on:ctl,{row}', row=row)
        c('sub+12', pick=0)
        c('main+2', dirty=1)
        first = c.keep()
        c('sub-1', pick=1)
        own = c.keep()
        c('main-1', value='^' + own)
        c('delete', value='$' + own)
        c('left', pick=0, value='$' + first)
        c('menu', rail=1)
        c('delete', message='Reset')
        c('up', rail=0, value=0 if not row else 0)
        leave(c, 3)
        yield c

    for row, (part, base, lim) in enumerate((('hsl-hue', 12, 7), ('hsl-sat', 0, 5), ('hsl-light', 24, 7))):
        c = colour(part, f'HSL, row {row}: the twelve colours to their limits and back, the three views, touch', 4)
        if row == 0:
            frame(c, 4, 3)
        for r in range(row):
            c('down', row=r + 1)
        c('sub+12', row=row, pick=0, param=base)
        for k in range(12):
            if k:
                c('sub-1', pick=k, param=base + k)
            limits(c, -lim, lim)
        c('sub-1', pick=0, param=base)
        c('sub+1', pick=11, param=base + 11)
        c('right', pick=0)
        c('left', pick=11)
        for view in (1, 0):
            c(f'on:view,{view}', view=view, row=row)
            for k in (0, 5, 11):
                c(f'on:sector,{k}', pick=k, param=base + k, row=row, view=view)
        slides(c, row, -1, -lim, lim)
        c('delete')
        own = c.keep()
        c('drag:60,172,600,172', value='$' + own, pick=11)
        for r in range(3):
            c(f'on:ctl,{r}', row=r, pick=11)
        c(f'on:ctl,{row}', row=row)
        c('main+2', dirty=1)
        changed = c.keep()
        c('sub+1', pick=10)
        other = c.keep()
        c('main-1', value='^' + other)
        c('delete', value='$' + other)
        c('sub-1', pick=11, value='$' + changed)
        c('menu', rail=1)
        c('delete', message='Reset')
        c('up', rail=0, value='$' + own)
        leave(c, 4)
        yield c

    c = colour('hsl-wheel', 'HSL, the wheel (D104): the rear dial the hue, the front dial the saturation, Down the lightness, touch', 4)
    c('info', view=1)
    c('info', view=2, row=0, pick=0, param=0)
    for k in range(12):                                 # Right goes clockwise, against the list's order
        c('wait:100', pick=k, param=k)
        c('sub-15', pick=k)
        limits(c, -5, 5)
        c('left', pick=(k + 1) % 12)
    c('right', pick=11)
    c('left', pick=0)
    c('main+2', dirty=1)
    c('sub-15')
    c('on:view,0', view=0, row=1, pick=0, param=0)
    c('up', row=0, param=12, value=7)                   # the hue the rear dial set
    c('on:view,2', view=2, row=0)
    c('sub+15')
    c('down', row=1, param=24)
    limits(c, -7, 7)
    slides(c, 1, -1, -7, 7)
    c('on:view,0', view=0, row=2, param=24)
    c('up', row=1)
    c('up', row=0, param=12, value=-7)
    c('on:view,2', view=2, row=0)
    c('delete')
    c('on:sector,6', pick=6, param=6)
    c('on:sector,3', pick=3, param=3)
    c('drag:300,226,360,366', pick=3, row=0, dirty=1)
    c('down', row=1)
    c('menu', rail=1)
    c('delete', message='Reset')
    c('up', rail=0)
    c('on:view,0', view=0)
    leave(c, 4)
    yield c

    c = colour('mix', 'Channel mix: red, green and blue, hue and strength, to their limits and back, touch', 4, 3)
    frame(c, 4, 3, page=3)
    for row in range(2):
        c('down', row=row + 1)
        c('sub+6', pick=0, param=36 + row)
        for k in range(3):
            if k:
                c('sub-1', pick=k, param=36 + 2 * k + row)
            limits(c, -7, 7)
        c('sub-3', pick=2)
    for row in range(2):
        for k in range(3):
            slides(c, row + 1, k, -7, 7)
    c('on:ctl,1', row=1)
    c('sub+6', pick=0, value=-7)
    c('delete', value=0)
    c('right', pick=1, value=-7)
    c('menu', rail=1)
    c('delete', message='Reset')
    c('up', rail=0, row=1, value=0)
    leave(c, 4)
    yield c

    for row, part in enumerate(('grade-sat', 'grade-lum')):
        c = colour(part, f'Colour grade, row {row}: the four wheels, both dials (D104), touch; blending and balance', 5)
        if row == 0:
            frame(c, 5, 2)
        for r in range(row):
            c('down', row=r + 1)
        c('wait:100', pick=0, row=row)
        for k in range(4):
            p = [43 + 2 * k, 96 + k][row] if k < 3 else 100 + row + 1
            c('right' if k else 'wait:100', pick=k, param=p)
            c('sub-5', pick=k, dirty=1)                 # the hue, on either row
            limits(c, *((0, 10) if row == 0 else (-10, 10)))
        c('right', pick=3)
        for k in range(4):
            c(f'on:wheel,{k}', pick=k, row=row, view=0)     # another wheel: only picked
        for r in (1, 0):
            c('on:ctl,1' if r else 'up', row=r)
        slides(c, 1, -1, -10, 10)
        c('delete', value=0)
        c('on:wheel,0', pick=0, row=1)
        c('drag:111,262,111,208', row=0, pick=0, param=43, value='>7', dirty=1)       # up from the middle: red, strong
        c('on:wheel,2', pick=2)
        c('drag:443,262,501,262', row=0, pick=2, param=47, value=10)
        c('drag:443,262,443,262', pick=2, value=0)
        c('info', view=1, row=0, param=99)
        limits(c, -5, 5)
        slides(c, 0, -1, -5, 5)
        c('down', row=1, param=48)
        limits(c, -5, 5)
        slides(c, 1, -1, -5, 5)
        c('menu', rail=1)
        c('delete', message='Reset')
        c('up', rail=0, value=0)
        c('on:view,0', view=0)
        leave(c, 5)
        yield c

    c = colour('detail', 'Detail, effects off: two tiles, sharpness and grain; the eleven grain types on the rear dial (D105), touch', 6)
    frame(c, 6, 1)
    c('wait:100', param=57, pick=0)
    limits(c, -5, 2)
    slides(c, 0, 0, -5, 2)
    c('delete')
    c('sub-2', pick=0, param=57)                        # sharpness has nothing for the rear dial
    c('right', pick=1, row=0, param=66)
    c('right', pick=1)
    limits(c, 0, 3)
    c('sub+12', pick=1, now=0)
    for i in range(1, 11):
        c('sub-1', pick=1, now=i, value=0)
    c('sub-1', now=10)
    for i in range(9, -1, -1):                          # the arrows beside the name
        c(f'on:item,{i}', now=i, row=0, pick=1)
    c('on:item,1', now=1)
    c('main+1', value=1, now=1)
    c('delete', value=0, now=0)
    c('down', rail=1)
    c('up', rail=0, row=0, pick=1)
    c('on:sector,0,0', pick=0, row=0, param=57)
    c('on:sector,1,0', pick=1, row=0, param=66)
    slides(c, 0, 1, 0, 3)
    c('menu', rail=1)
    c('delete', message='Reset')
    c('up', rail=0, value=0)
    leave(c, 6)
    yield c

    c = colour('effects', 'Effects: every choice, the number of the first three, the trash, touch', 6, 1, recipes=False)
    frame(c, 6, 2, page=1)
    c('wait:100', now=0, param=-1)
    c('main+1', now=0, value=0, dirty=0)
    for i in range(1, 7):
        c('sub-1', now=i)
    c('sub-1', now=6, param=-1)
    c('sub+12', now=0)
    c('sub-1', now=1, param=69, value=2, dirty=1)
    limits(c, -5, 5, back={'now': 0, 'param': -1})
    c('sub-1', now=1, value=2)
    c('main-1', value=1)
    c('main-1', value=-1)                             # a strength never reaches 0 (round 50)
    c('main+1', value=1)
    for i, p in ((2, 103), (3, 104)):
        c('sub+12', now=0)
        c(f'sub-{i}', now=i, param=p, value=3)
        c('main-5', value=1)
        c('main-1', value=1)
        c('main+5', value=5)
        c('main+1', value=5)
        c('delete', now=0, param=-1)
    for i in range(6, -1, -1):
        c(f'on:item,{i},0', now=i)
    c('on:item,3,0', now=3)
    c('delete', now=0, param=-1)
    c('on:item,1,0', now=1, value=2)
    c('down', row=1, param=106, value=0)              # the border (D223): one number under the effect
    c('main+2', value=2, now=1)
    c('sub-1', value=3)
    c('left', value=2)
    c('main-24', value=-5)
    c('main+24', value=5)
    c('slide:1,-1,30', row=1, value=-2)
    c('up', row=0, now=1, value=2)
    c('delete', now=0)
    c('down', row=1, value=-2)
    c('delete', value=0)
    c('main+1', value=1)
    c('up', row=0)
    c('menu', rail=1)
    c('delete', message='Reset', now=0)
    c('up', rail=0, now=0, param=-1)
    leave(c, 6)
    yield c


def mono_tools():
    c = mono('mono-base', "Mono Base (D462): the tiles, a tile's recipes, kept by OK, given back by MENU, ISO", 1)
    frame(c, 1, 1)
    c('wait:100', pick=0)
    for k in range(1, 5):
        c('sub-1', pick=k, dirty=0)
    c('sub-1', pick=4)
    c('sub+9', pick=0)
    for k in range(5):
        c(f'on:sector,{k}', sub=2, rail=0, tool=0)
        c('menu', sub=0, rail=0, pick=k, dirty=0, visit=1)
    c('on:sector,1', sub=2)                           # Tone
    c('sub+1', sub=2)
    c('left', sub=2)
    c('left', sub=2)
    c('ok', sub=0, pick=1, visit=1, rail=0)
    c('on:sector,4', sub=2, now=0)
    c('sub-7', now=7)
    c('ok', sub=0, pick=4)
    c('ok', sub=2, now=7)
    c('menu', sub=0)
    c('down', rail=1)
    c('delete', message='Reset')
    c('up', rail=0)
    leave(c, 1)
    yield c

    c = mono('mono-filter', 'Mono Filter: none and eight filters, the strength, the trash, touch', 3)
    frame(c, 3, 1)
    c('main+1', param=-1, now=0, dirty=0)
    for i in range(1, 9):
        c('sub-1', now=i, param=1, value=2)
    c('sub-1', now=8)
    limits_from = [('main-24', 0), ('main-1', 0), ('main+1', 1), ('main+24', 3), ('main+1', 3)]
    for t, v in limits_from:
        c(t, value=v)
    c('delete', now=0, param=-1)
    for i in range(8, -1, -1):
        c(f'on:item,{i},0', now=i)
    c('on:item,3,0', now=3)
    c('menu', rail=1)
    c('delete', message='Reset', now=0)
    leave(c, 3)
    yield c

    c = mono('mono-toning', 'Mono Toning: five tones, no number, the trash, touch', 3, 1)
    frame(c, 3, 1, page=1)
    c('wait:100', now=0, param=-1)
    for i in range(1, 5):
        c('sub-1', now=i, param=-1, dirty=1)
    c('sub-1', now=4)
    c('main+1', now=4, value=0)
    c('delete', now=0)
    for i in range(4, -1, -1):
        c(f'on:item,{i},0', now=i)
    c('on:item,2,0', now=2)
    c('menu', rail=1)
    c('delete', message='Reset', now=0)
    leave(c, 3)
    yield c

    c = mono('mono-tone', 'Mono Tone curve: shadows, midtones, highlights and contrast in both views, touch', 2)
    frame(c, 2, 1)
    nums = [(9, 7), (8, 7), (7, 7), (4, 2)]
    c('sub+6', pick=0)
    for k, (p, lim) in enumerate(nums):
        if k:
            c('sub-1', pick=k, param=p)
        else:
            c('wait:100', pick=0, param=p)
        limits(c, -lim, lim)
    c('sub-3', pick=3)
    for view in (1, 0):
        c(f'on:view,{view}', view=view)
        for k in range(4 if view else 3):
            c(f'on:sector,{k}', pick=k, param=nums[k][0])
    slides(c, 0, 3, -2, 2)
    c('menu', rail=1)
    c('delete', message='Reset')
    c('up', rail=0, value=0)
    leave(c, 2)
    yield c

    c = mono('mono-detail', 'Mono Detail, effects off: two tiles, sharpness and grain, touch', 4)
    frame(c, 4, 1)
    c('wait:100', param=5, pick=0)
    limits(c, -2, 2)
    slides(c, 0, 0, -2, 2)
    c('delete', value=0)
    c('sub-1', pick=1, param=3)
    c('sub-1', pick=1)
    limits(c, 0, 3)
    slides(c, 0, 1, 0, 3)
    c('on:sector,0,0', pick=0, param=5)
    c('delete', value=0)
    c('on:sector,1,0', pick=1, param=3)
    c('menu', rail=1)
    c('delete', message='Reset')
    c('up', rail=0, value=0)
    leave(c, 4)
    yield c

    c = mono('mono-effects', 'Mono Effects: every choice, the number of the first three, the trash, touch', 4, 1)
    frame(c, 4, 2, page=1)
    c('wait:100', now=0, param=-1)
    for i, p, lo, hi in ((1, 6, -5, 5), (2, 12, 1, 5), (3, 13, 1, 5)):
        c('sub+12', now=0)
        c(f'sub-{i}', now=i, param=p, value='!0')
        c('main-24', value=lo)
        c('main-1', value=lo)
        c('main+24', value=hi)
        c('main+1', value=hi)
        c('delete', now=0, param=-1)
    c('sub+12', now=0)
    for i in range(1, 7):
        c('sub-1', now=i)
    c('sub-1', now=6, param=-1)
    for i in range(6, -1, -1):
        c(f'on:item,{i},0', now=i)
    c('on:item,1,0', now=1)
    c('down', row=1, param=16, value=0)               # the border
    c('main-2', value=-2, now=1)
    c('sub-1', value=-1)
    c('menu', rail=1)
    c('delete', message='Reset', now=0)
    leave(c, 4)
    yield c


def effects_on():
    fx = {'cadcolor': {'effects': 'on'}}
    c = colour('fx-colour', 'Detail with [CADCOLOR] effects = on: five tiles, halation, glow and clarity on both dials (D105)', 6, **fx)
    frame(c, 6, 1)
    c('right', pick=1, param=66)
    for pick, first in ((2, 58), (3, 61)):
        c('right', pick=pick, row=0, param=first)
        limits(c, 0, 5)
        c('sub-6', pick=pick, param=first, value='=', dirty=1)      # the radius: the strength and the tile stay
        c('down', row=1, param=first + 2)
        limits(c, -2, 2)
    c('down', rail=1)
    c('up', rail=0, pick=3, row=1)
    c('up', row=0, param=61)
    c('right', pick=4, row=0, param=68)
    c('right', pick=4)
    limits(c, -5, 5)
    slides(c, 0, 4, -5, 5)
    c('delete')
    for pick in (2, 3):
        c(f'on:sector,{pick},0', pick=pick, row=0)
        slides(c, 0, pick, 0, 5)
        c('delete')
        slides(c, 1, pick, -2, 2)
        c('delete')
    for pick, p in ((0, 57), (1, 66), (2, 58), (3, 61), (4, 68)):
        c(f'on:sector,{pick},0', pick=pick, row=0, param=p)
    c('menu', rail=1)
    c('delete', message='Reset')
    leave(c, 6)
    yield c

    c = mono('fx-mono', 'Mono Detail with effects on: five tiles', 4, **fx)
    frame(c, 4, 1)
    for pick, (p, lo, hi) in enumerate(((5, -2, 2), (3, 0, 3), (10, 0, 5), (11, 0, 5), (14, -5, 5))):
        if pick:
            c('sub-1', pick=pick, row=0)
        c('wait:100', param=p)
        limits(c, lo, hi)
        slides(c, 0, pick, lo, hi)
        c('delete')
    for pick in range(5):
        c(f'on:sector,{pick},0', pick=pick, row=0)
    c('menu', rail=1)
    c('delete', message='Reset')
    leave(c, 4)
    yield c


def stock_settings():
    # name, front-dial steps from Natural along Camera, or from Art's first, settings, sliders
    camera = [('i-enhance', 'item-2', -16, 5, True), ('vivid', 'item-1', -17, 4, True), ('natural', None, -18, 4, True),
              ('muted', 'item+1', -19, 4, True), ('portrait', 'item+2', -20, 4, True), ('monotone', 'item+3', -21, 5, True)]
    art = [('popart', None, -26, 1, False), ('grainyfilm', 'item+6', -32, 3, False)]
    for name, go, item, n, slider in camera + art:
        c = Case(f'gen-stock-{name}', f'Stock, {name}: its own settings, each changed to both ends and put back')
        c('wait:100', kind=2, item=-18)
        if item <= -26:
            c('sub+1', item=-26)
        if go:
            c(go, item=item)
        c('down', place=1, rail=0, row=0)
        for i in range(n):
            if i:
                c('sub-1' if slider else 'down', row=i)
            else:
                c('wait:100', row=0)
            own = c.keep()
            front = 'main' if slider else 'sub'        # choices only: the rear dial chooses
            back = '-' if slider else '+'
            fwd = '+' if slider else '-'
            c(f'{front}{fwd}1', value='^' + own)
            c('delete', value='$' + own)
            c(f'{front}{back}24', row=i)
            low = c.keep()
            c(f'{front}{back}1', value='$' + low)
            c(f'{front}{fwd}1', value='^' + low)
            c(f'{front}{fwd}24', value='^' + low)
            high = c.keep()
            c(f'{front}{fwd}1', value='$' + high)
            c('delete', value='$' + own)
        if slider:
            c('sub+9', row=0)
            for i in range(n):
                c(f'on:sector,{i}', row=i)
            c('main+1', row=n - 1)
            c('sub+9', row=0)
        else:
            for i in range(n - 2, -1, -1):
                c('up', row=i)
        own = c.keep()
        c(('main+1' if slider else 'sub-1'), value='^' + own)
        changed = c.keep()
        c('menu', rail=1, place=1)
        c('right', place=2, rail=1, can=404)         # Undo; the star, Photo and Settings above the modes
        c('right', place=1, rail=1)                  # the two ends join
        c('left', place=2)
        c('down', rail=1, place=2)                   # nothing under it
        c('ok', message='As it was opened', rail=1)
        c('wait:900', can=400)
        c('left', place=1)
        c('up', rail=0, value='$' + own)
        c(('main+1' if slider else 'sub-1'), value='$' + changed)
        c('menu', rail=1)
        c('delete', value='$' + own)
        c('menu', place=0, rail=0, kind=2, item=item)
        c('menu', visit=0)
        c('wait:2000', visit=0, state='0x108')
        yield c

    c = Case('gen-stock-none', 'Stock modes with no settings of their own: Custom, Color Creator')
    c('wait:100', kind=2, item=-18)
    for go, item in (('item+4', -22), ('item+3', -25)):
        c(go, item=item)
        c('down', place=1, rail=1, message='No settings of its own')
        c('down', rail=1, place=1)
        c('ok', rail=1, place=1, visit=1)
        c('delete', value=0)
        c('right', place=2)
        c('left', place=1)
        c('menu', place=0, rail=0, item=item)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c


def more():
    c = Case('gen-row-ends', 'Past the tools on their row: Undo changes, by every key and by touch')
    c('sub+3', kind=0, item=0)
    c('down', rail=0, place=4)
    c('menu', rail=1, place=4)
    for p in range(5, 8):
        c('sub-1', place=p, rail=1)
    c('down', rail=1, place=7)                        # Undo has nothing under it
    c('ok', rail=1, place=7, sub=0, dirty=0)          # and nothing to undo
    c('info', rail=1, place=7)
    c('delete', rail=1, place=7, dirty=0)
    c(PICTURE, rail=1, place=7, fold=0)
    c('up', rail=0, place=0)                          # no page over it: the recipes
    c('down', rail=0, place=4)                        # the tool used last, not one passed on the way
    c('menu', rail=1)
    c('on:rail,7', rail=1, place=7)                   # a tap picks Undo
    c('on:rail,4', rail=0, place=4, param=12, value=1)
    c('main+2', value=3, dirty=1)
    c('menu', rail=1)
    c('wait:3000')
    c('on:rail,7', rail=1, place=7)
    c('on:rail,7')                                    # the second does it: saved behind it, said at the next key
    c('wait:3000')
    c('on:rail,4', rail=0, place=4, value=1, dirty=0, copies=0)
    c('s1', visit=0, state='0x108')
    yield c

    c = Case('gen-row-under', 'The signs under the recipes, by touch: each opens its tool; Undo too')
    c('sub+3', kind=0, item=0)
    for p in (1, 2, 5, 6):
        c(f'on:rail,{p}', place=p, rail=0, dirty=0, item=0)
        c('menu', rail=1, place=p)
        c('menu', rail=0, place=0)
    c('on:rail,7', place=7, rail=1, dirty=0)
    c('menu', place=0, copies=0)
    c('on:rail,4', place=4, rail=0)
    c('on:rail,5', place=5, rail=0)                   # from tool to tool
    c('on:home,0', place=0, rail=0, item=0)           # the recipe's name
    c('sub-1', kind=1)
    c('on:rail,4', place=4, tool=4, rail=0)
    c('menu', rail=1)
    c('menu', place=0)
    c('on:rail,5', place=5, rail=1, sub=0, dirty=0)    # Mono's Undo
    c('menu', place=0)
    c('menu', visit=0)
    yield c

    c = Case('touch-roll', 'A finger that moves a little while it is down is a tap all the same (D435): signs, a list, a page, a wheel only picked')
    c('sub+3', kind=0, item=0)
    for p in (1, 3, 5):
        c(f'roll:rail,{p}', place=p, rail=0, dirty=0, item=0)
    c('roll:wheel,2', place=5, pick=2, dirty=0)
    c('roll:rail,4', place=4, rail=0)
    c('roll:view,1', place=4, view=1, dirty=0)
    c('drag:360,120,374,126', fold=1, dirty=0)
    c('tap:360,120', fold=0)
    c('drag:360,120,470,120', fold=0, dirty=0)        # further: no tap
    c('roll:home,0', place=0, rail=0, item=0)
    c('roll:sector,2', item=1)
    c('menu', visit=0)
    yield c

    c = Case('gen-more-name', 'New from this and Rename: the letters, both dials, the trash, empty and used names')
    c('sub+3', kind=0, item=0)
    c('main+1', sub=6, grid=0)
    c('on:act,0', sub=0, place=4, rail=1, message='Your copy: Portra 400 2')      # the first is picked already
    c('wait:3000')
    c('menu', place=0)
    c('wait:1000', copies=1, item=4)
    c('main+1', sub=6)
    c('on:act,1', grid=1)
    c('ok', sub=4, letter=0)
    c('sub+5', letter=0)
    c('left', letter=0)
    c('right', letter=1)
    c('sub-60', sub=4)
    end = c.keep()
    c('sub-1', letter='$' + end)
    c('up', sub=4)
    c('info', sub=4)
    c('down', sub=4)
    c('delete', sub=4, letter=0)
    c('ok', sub=4, message='Choose a name')
    for k, n in enumerate((7, 41, 38, 30, 0, 55, 53, 53)):      # "Gold 200": a look of the card
        if k:
            c('sub-1', letter=k)
        if n:
            c(f'main+{n}', sub=4)
    c('ok', sub=4, message='Name already in use', copies=1)
    c('main+1', sub=4)
    c('ok', sub=0)
    c('wait:3000', copies=1, job=0, place=0, item=4, message='Renamed')
    c('ok', visit=1, message='')
    c('main+1', sub=6)
    c('on:act,1', grid=1)
    c('ok', sub=4, letter=0)
    c('menu', sub=6)
    c('ok', sub=4)
    c('ok', sub=0, message='Name unchanged')
    c('wait:3000', copies=1)
    c('menu', visit=0)
    yield c

    c = Case('gen-more-name-touch', 'The name screen and Delete? by touch')
    c('sub+3', kind=0, item=0)
    c('main+1', sub=6)
    c('on:act,0', sub=0, place=4)
    c('wait:3000')
    c('menu', place=0)
    c('wait:1000', copies=1, item=4)
    c('main+1', sub=6)
    c('on:act,1', grid=1)
    c('on:act,1', sub=4, letter=0)
    for i in (1, 3, 0):
        c(f'on:item,{i}', sub=4, letter=i)
    c(PICTURE, sub=4, fold=0)
    c('menu', sub=6, copies=1)
    c('menu', sub=0, item=4)
    c('delete', sub=5, choice=0)
    c('on:item,1', sub=5, choice=1)
    c('on:item,0', sub=5, choice=0)
    c('ok', sub=0, copies=1)
    c('delete', sub=5)
    c('down', rail=0, sub=5)
    c('right', choice=1)
    c('ok', sub=0)
    c('wait:3000', copies=0, job=0, message='Deleted')
    c('ok')
    c('ok', visit=0)
    yield c

    c = Case('gen-more-undo-fav', 'Undo changes; the star: into Favourites and out, its place on the dial only while something is in it')
    c('sub+3', kind=0, item=0)
    c('item+2', item=2)
    c('main+1', sub=6)
    c('on:act,2', grid=2)
    c('ok', sub=10, now=0)
    c('ok', sub=0, item=2)
    c('wait:3000')
    c('info', sub=7, job=0)
    c('info', sub=0)
    c('sub+1', kind=0, item=2)                        # the star: that one alone
    c('left', item=2)
    c('right', item=2)
    c('sub+1', kind=2, item=-18)                      # round
    c('sub-1', kind=0, item=2)
    c('main+1', sub=6)
    c('on:act,2', grid=2)
    c('ok', sub=10)
    c('ok', sub=0, kind=0, item=2)                    # the last one out: Colour again
    c('wait:3000')
    c('left', item=1, job=0)
    c('left', item=0)
    c('tool:4', place=4, param=12, dirty=0)
    own = c.keep()
    c('main+2', value='^' + own, dirty=1)
    c('menu', rail=1)
    c('wait:3000')
    c('main+3', place=7, copies=0)
    c('ok', message='As it was opened', rail=1)
    c('wait:3000')
    c('on:rail,4', place=4, value='$' + own)
    c('menu', rail=1)
    c('menu', place=0)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c

    c = Case('gen-groups', "A group of one's own (D430): made, a mono recipe and a mode put in, renamed, kept over a start, deleted; its recipes stay")
    c('sub+3', kind=0, item=0)
    c('main+1', sub=6)
    c('on:act,2', grid=2)
    c('ok', sub=10, choice=0)
    c('sub-1', choice=1)                                 # New group
    c('sub-1', choice=1)
    c('ok', sub=4, letter=0)                          # its name, "Group 1"
    c('ok', sub=0, item=0)
    c('wait:3000')
    c('item+1', item=1, job=0)
    for turn, kind, item in (('sub-1', 1, 0), ('sub-2', 2, -18)):       # Mono; past Art to Stock
        c(turn, kind=kind, item=item)
        c('main+1', sub=6)
        c('on:act,2', grid=2)
        c('ok', sub=10, choice=0)
        c('sub-1', choice=1)
        c('ok', sub=0)
        c('wait:3000')
        c('info', job=0)
        c('menu', visit=1) if kind < 2 else None
    c('sub-1', kind=0, item=0)                        # the group is first on the dial: in the order they came
    c('right', kind=1, item=0)
    c('right', kind=2, item=-18)
    c('right', kind=2, item=-18)
    c('main+1', sub=6)
    c('on:act,2', grid=2)
    c('ok', sub=10)
    c('sub-1', choice=1)
    c('info', sub=4)                                  # its name
    c('main+1', sub=4)
    c('ok', sub=10)
    c('wait:3000')
    c('menu', sub=6, job=0)
    c('menu', sub=0)
    c('left', kind=1, item=0)
    c('menu', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', kind=2, item=-18)                   # the mode in force, in the group still
    c('left', kind=1, item=0)
    c('main+1', sub=6)
    c('on:act,2', grid=2)
    c('ok', sub=10)
    c('sub-1', choice=1)
    c('delete', sub=11, choice=0)
    c('ok', sub=10, choice=1)                            # no
    c('delete', sub=11, choice=0)
    c('sub-1', choice=1)
    c('ok', sub=10)
    c('wait:3000')
    c('menu', job=0, copies=0)
    c('menu', sub=0, kind=1, item=0)                  # the recipe shown, in its own list
    c('sub+1', kind=0)
    c('sub+1', kind=2)
    c('menu', visit=0)
    yield c

    c = Case('gen-films', 'Films among the recipes (D431, D432): one edited stands in its place, Restore, Remove, back by Add recipes', films=True)
    c('sub+3', kind=0, item=0)
    c('item+4', item='>3')
    film = c.keep()
    c('right', item='^' + film)
    after = c.keep()
    c('left', item='$' + film)
    c('down', place=4, rail=0, dirty=0, copies=0)
    own = c.keep()
    c('main+2', dirty=1, value='^' + own)
    c('menu', rail=1)
    c('wait:3000')
    c('menu', place=0)
    c('wait:1000')
    c('info', sub=7, copies=1, job=0)
    c('info', sub=0)
    c('right', item='^' + film)
    c('left')
    c('left', item=3)
    c('right')
    c('delete', sub=5, choice=0, copies=1)            # Restore
    c('sub-1', choice=1)
    c('ok', sub=0)
    c('wait:3000', message='Restored')
    c('down', place=4, rail=0, copies=0, value='$' + own, dirty=0)
    c('menu', rail=1)
    c('menu', place=0, item='$' + film)
    c('delete', sub=5, choice=0)                      # Remove
    c('sub-1', choice=1)
    c('ok', sub=0)
    c('wait:3000')
    c('info', sub=7, job=0, item='$' + after, copies=0)
    c('info', sub=0)
    c('left', item=3)
    c('main+1', sub=6)
    c('on:act,5', grid=5)
    c('ok', sub=0, kind=0, item='$' + film)           # Add: the removed first
    c('ok', visit=1, sub=0)
    c('wait:3000')
    c('left', item=3, job=0)
    c('right', item='$' + film)
    c('right', item='$' + after)
    c('menu', visit=0)
    yield c

    c = Case('gen-parts', "A part from another recipe (D462): seen as it is passed, MENU gives back what was, OK keeps it, the groups by the rear dial, touch")
    c('sub+3', kind=0, item=0)
    c('tool:4', place=4, param=12)
    own = c.keep()
    c.to(1, tool=9, row=0, pick=0)
    c('on:sector,3', sub=2)                           # Colour
    at = c.keep()
    c('right', sub=2, dirty=1)
    c('main+1', sub=2)
    c('menu', sub=0, pick=3, dirty=0)
    c.to(4, param=12, value='$' + own)
    c.to(1, tool=9, pick=3)
    c('ok', sub=2)
    c('sub+1', sub=2)                                 # the groups and back
    c('sub-1', sub=2)
    c('left', sub=2)
    c('left', sub=2)
    c('left', sub=2)
    c('left', sub=2)
    c('left', sub=2)
    c('left', sub=2, now=0)                          # As it was
    c('right', sub=2, now=1)                         # None: plain
    c('ok', sub=0, pick=3, rail=0, visit=1)
    c('wait:2000', dirty=0)
    c.to(4, param=12, value=0)
    c.to(1, tool=9, pick=3)
    c('ok', sub=2, now=1)
    c('on:item,2', sub=2, now=2)                     # a finger picks, on the one picked takes
    c('on:item,2', sub=0, pick=3, rail=0)
    c('down', rail=1)
    leave(c, 1)
    yield c

    c = Case('gen-more-settings', 'Settings: the home profiles and the palette, by dial and touch, kept after closing')
    c('sub+3', kind=0, item=0)
    c('main+1', sub=6)
    c('on:act,6', grid=6)
    c('ok', sub=3, row=0)
    c('sub+5', home=0)
    c('sub-1', home=1)
    c('sub-9', home=2)
    c('main+1', home=2)
    c('delete', home=2)
    c('down', row=1)
    c('sub+5', homeMono=0)
    c('sub-9', homeMono=2)
    c('sub+1', homeMono=1)
    c('down', row=2)
    c('down', row=2, sub=3)
    c('sub+9', palette=0)
    c('sub-1', palette=1)
    c('sub-9', sub=3)
    last = c.keep()
    c('sub-1', palette='$' + last)
    c('sub+9', palette=0)
    c('sub-1', palette=1)
    c('up', row=1)
    c('up', row=0)
    c('up', row=0, sub=3)
    for i in (0, 1, 2):
        c(f'on:item,{i},0', home=i, row=0)
    c('on:item,0,1', homeMono=0, row=1)
    c('on:item,2,1', homeMono=2, row=1)
    c('on:ctl,0', row=0)
    c('on:ctl,2', row=2)
    c('on:item,0,2', palette=0)
    c('on:item,1,2', palette=1)
    c('ok', sub=0, place=0)
    c('s1', visit=0, state='0x108')
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', home=2, homeMono=2, palette=1)
    c('s1', visit=0)
    yield c


def longer():
    c = Case('gen-saves-each-way', 'An edit saved however the look is left: MENU, the rail, INFO, OK, half-press')
    c('sub+3', kind=0, item=0)
    c('tool:4', place=4, param=12, value=1)
    c('main+1', value=2, dirty=1)
    c('menu', rail=1)                                 # MENU
    c('menu', place=0)
    c('wait:3000', copies=0)
    c('tool:4', place=4, value=2, item=0)
    c('wait:100', copies=0, dirty=0)
    c('main+1', value=3)                              # Up
    c('up', place=0, rail=0)
    c('wait:3000', copies=0)
    c('tool:4', value=3, dirty=0)
    c('main+1', value=4)                              # INFO, then MENU
    c('info', view=1, value=4)
    c('info', view=2)
    c('info', tool=4)
    c('info', tool=3, view=0)
    c('wait:100', row=0, param=12, value=4)
    c('menu', rail=1)
    c('wait:3000', copies=0)
    c('on:rail,4', value=4, dirty=0, copies=0)
    c('main+1', value=5)                              # OK
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', copies=0, item=0)
    c('tool:4', value=5, copies=0, dirty=0)
    c('main+1', value=6)                              # half-press
    c('s1', visit=0, state='0x108')
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=3)
    c('wait:900', place=4, rail=0, value=6, copies=0, dirty=0)      # back in the tool it was left in
    c('menu', rail=1)
    c('menu', place=0, copies=0)
    c('tool:3', place=3)                           # seen, not changed
    c('info', view=1)
    c.to(0, copies=0, dirty=0)
    c('wait:3000', copies=0)
    c('menu', visit=0)
    yield c

    c = Case('gen-ok-after-edit', 'One OK shoots after an edit left with MENU is saved')
    c('sub+3', kind=0)
    c('tool:4', place=4)
    c('main+1', dirty=1)
    c('menu', rail=1)
    c('menu', place=0)
    c('wait:3000', copies=0)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    yield c

    c = Case('gen-ok-after-saveas', 'A copy just made: one OK shoots with it (D96)')
    c('sub+3', kind=0)
    c('main+1', sub=6)
    c('ok', sub=0, place=4, rail=1)
    c('wait:3000', message='Your copy: Portra 400 2')
    c('menu', place=0)
    c('wait:1000', copies=1)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    yield c

    c = Case('gen-ok-after-delete', 'After Delete the first OK only clears the message, the second shoots (D86)')
    c('sub+3', kind=0)
    c('main+1', sub=6)
    c('ok', sub=0, place=4, rail=1)
    c('wait:3000')
    c('menu', place=0)
    c('wait:1000', copies=1)
    c('delete', sub=5)
    c('sub-1', choice=1)
    c('ok', sub=0)
    c('wait:3000', copies=0, message='Deleted')
    c('ok', visit=1, message='')
    c('ok', visit=0)
    yield c

    c = Case('gen-recipe-ok', 'On the recipe card OK shoots (D90)')
    c('sub+3', kind=0)
    c('info', sub=7)
    c('item+1', sub=7, item=1)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    yield c

    for place in (1, 4, 6):                           # OK from three tools; every tool's own case walks its keys
        c = Case(f'gen-ok-from-{place}', 'OK and half-press shoot from a tool')
        c('sub+3', kind=0)
        c(f'tool:{place}', place=place)
        if place == 1:                                   # on Base's tiles OK opens one (D462): from the lists
            c('ok', sub=2, visit=1)
            c('menu', sub=0)
            c('menu', rail=1)
            c('menu', place=0)
        c('ok', visit=0)
        c('wait:3000', state='0x108')
        c('ok', state='0x403')
        c('ok', state='0x418', visit=2)
        c('wait:900', kind=0, place=0)
        c(f'tool:{place}', place=place)
        c('s1', visit=0, state='0x108')
        yield c

    c = Case('gen-ok-rail', "OK on the tools' row goes into the page, and from there it shoots")
    c('sub+3', kind=0)
    c('down', rail=0, place=4)
    c('menu', rail=1, place=4)
    c('ok', rail=0, place=4, visit=1)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', kind=0)
    c('down', rail=0)
    c('menu', rail=1)
    c('s1', visit=0, state='0x108')
    yield c

    # cadcolor.c (the home profiles, owner 2026-12-12): Profile 1 of each kind unless Settings says, never asked
    c = Case('gen-apply-mono', 'Mono from Natural: OK goes to the home Monochrome Profile unasked; Studio opens on Mono')
    c('sub+2', kind=1, item=0)
    c('item+2', item=2)
    c('ok', sheet=0, visit=0)
    c('wait:3000', state='0x108')
    c('ok', state='0x403')
    c('ok', state='0x418', visit=2)
    c('wait:900', kind=1, item=2, place=0)
    c('tool:2', place=2)
    c('ok', visit=0)
    c('wait:3000', state='0x108')
    yield c

    c = Case('gen-evf', 'The EVF with Studio up: the strip stays and answers keys')
    c('sub+3', kind=0)
    c('tool:4', place=4, value=1)
    c('eye:1', visit=1, place=4)
    c('main+1', value=2)
    c('down', row=1)
    c('sub-1', pick=1)
    c('info', view=1)
    c('menu', rail=1)
    c('menu', place=0)
    c('item+1', item=1)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c

    c = Case('gen-classic', '[CADCOLOR] ui = classic: the record stays as it was at the opening (no strip), no stop',
             cadcolor={'ui': 'classic'})
    for t in ('info', 'down', 'menu', 'menu', 's1'):
        c(t, seq=1)
    yield c

    c = Case('gen-fast', 'Fast input: bursts of both dials and quick keys end at their sum')
    c('sub+3', kind=0, item=0)
    c('item+9', item=3)
    c('item-9', item=-5)
    c('item+2', item=1)
    for _ in range(3):
        c('quick:down')
    c.steps[-1][1]['rail'] = 0
    for _ in range(4):
        c('quick:right')
    for _ in range(4):
        c('quick:left')
    c('wait:1500', place=4, rail=0, row=2, pick=0)
    c('up', row=1)
    c('up', row=0, param=12, value=0)
    c('main+9', value=7)
    c('main-9', value=-2)
    for t in ('quick:right', 'quick:right', 'quick:right', 'quick:left'):
        c(t)
    c('wait:1500', pick=2, param=14)
    for _ in range(8):                                # four pages, twice round
        c('quick:info')
    c('wait:1500', view=0, pick=2)
    c('s1', visit=0, state='0x108')
    yield c


def photo():
    """A saved photo in place of Live View (D118). The card has two: 100OMSYS\\PC260001.JPG, 101OMSYS\\PC260002.JPG. photo: 1 chosen, 2 on the
    screen, 4 work under way, 8 a change waits for the red button (2816: none on the card); seen: the look it has, one more (or two) for every change"""
    c = Case('gen-photo', 'A photo from the card: opened, changed with the recipe, the other one, Live View, the lists, leaving', photos=True)
    c('sub+3', kind=0, item=0, photo=0, photoNum=0)
    c('item+1', item=1)
    c('main+1', sub=6, grid=0)
    c('on:act,4', grid=4)
    c('ok', sub=8, visit=1)
    c('wait:4000', sub=8, photo=3, photoNum=2)            # the newest
    c('main-1')
    c('wait:4000', photo=3, photoNum=1)
    c('main-1')                                            # the oldest: it stays
    c('wait:1000', photo=3, photoNum=1)
    c('main+1')
    c('wait:4000', photo=3, photoNum=2)
    c('sub+1')
    c('wait:500', photo=0, photoNum=2)                     # Live View
    c('main-1')                                            # back to the photo, not one on
    c('wait:1000', photo=3, photoNum=2)                    # kept: there at once
    c('rec')
    c('wait:1000', photo=3, photoNum=2, visit=1, state='0x418')
    c('sub+1')
    c('wait:500', photo=0)
    c('on:item,1')
    c('wait:1000', photo=3)
    c('left')                                              # older, as in Play
    c('wait:4000', photo=3, photoNum=1)
    c('right')
    c('wait:4000', photo=3, photoNum=2)
    c('ok', sub=0, place=0)
    c('wait:500', photo=3)
    seen = c.keep()
    c('item+1', item=2)
    c('wait:1000', photo=3, photoSeen='^' + seen)          # another recipe on the photo
    c('sub-1', kind=1)
    c('wait:1000', photo=3)
    c('sub-1', kind=2)
    c('wait:1000', photo=3)
    c('sub+1')
    c('sub+1', kind=0)
    c('down', place=4, rail=0)
    c('wait:1000', photo=3)
    seen = c.keep()
    c('main+3', dirty=1)
    c('wait:1000', photo=11, photoSeen='$' + seen)         # an edit waits for the red button (D382)
    c('rec')
    c('wait:1000', photo=3, photoSeen='^' + seen, visit=1, state='0x418')
    seen = c.keep()
    c('main-1')
    c('on:key,17')                                         # its sign, under a finger
    c('wait:1000', photo=3, photoSeen='^' + seen)
    c.to(0)
    c('wait:3000')
    c('main+1', sub=6)
    c('on:act,4', grid=4, sub=6)
    c('on:act,4', sub=8)
    c('wait:1000', photo=3, photoNum=2)
    c('menu', sub=6)
    c('ok', sub=8)
    c('ok', sub=0, place=0)
    c('s1', visit=0, state='0x108')
    yield c
    c = Case('gen-photo-none', 'No photo on the card: said so, and Live View again')
    c('sub+3', kind=0, item=0)
    c('item+1', item=1)
    c('main+1', sub=6)
    c('on:act,4', grid=4)
    c('on:act,4', sub=8)
    c('wait:1000', sub=8, photo=257)
    c('main-1')
    c('wait:500', photo=257)
    c('sub+1')
    c('wait:300', photo=0)
    c('menu', sub=6)
    c('menu', sub=0)
    c('menu', visit=0)
    c('wait:2000', visit=0, state='0x108')
    yield c


def main():
    for p in OUT.glob('gen-*.json'):
        p.unlink()
    n = 0
    for part in (looks, colour_tools, mono_tools, effects_on, stock_settings, more, photo, longer):
        for c in part():
            c.write()
            n += 1
    print(f'{n} cases')


if __name__ == '__main__':
    main()
