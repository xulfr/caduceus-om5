#!/usr/bin/env python3
"""Key presses and dial clicks from the recipe list to every tool and every item of More, today and in the three designs
for moving around Studio (docs/STUDIO-NAVIGATION.md). Breadth first over each design's keys, a click of a dial one step."""
from collections import deque
T = ['Base', 'White balance', 'Tone curve', 'HSL', 'Channel mix', 'Colour grade', 'Detail', 'Effects', 'ISO']
A = ['New from this', 'Copy a tool in', 'Undo changes', 'Recipe card', 'Favourite', 'Rename', 'Delete', 'Settings', 'Photo']
G = [['White balance', 'Tone curve', 'ISO'], ['Base', 'HSL', 'Channel mix', 'Colour grade'], ['Detail', 'Effects']]
FLAT = [x for g in G for x in g]


def grid(i, back):                       # More's own grid, five a line: arrows and the dial
    out = [('m', j) for j in (i - 1, i + 1, i - 5, i + 5) if 0 <= j < 9]
    return out + [('done', A[i])] + ([back] if i < 5 else [])


def today(s):
    k, i = s
    if k == 'bar':                       # 0 Recipes, 1-9 the tools, 10 More
        return [('bar', j) for j in (i - 1, i + 1) if 0 <= j <= 10] + ([('m', 0)] if i == 10 else [('done', T[i - 1])] if i else [])
    return [('m', j) for j in (i - 1, i + 1, i - 5, i + 5) if 0 <= j < 9] + [('done', A[i])]


def one(s):                              # the growing bar: Down from any tool to the actions
    k, i = s
    return [('bar', j) for j in (i - 1, i + 1) if 1 <= j <= 9] + [('m', 0), ('done', T[i - 1])] if k == 'bar' else grid(i, ('bar', 4))


def joined(s):                           # the variations on one: the ends join, the front dial goes three at a time
    k, i = s
    if k == 'm':
        return grid(i, ('bar', 4))
    return [('bar', (i - 1 + d) % 9 + 1) for d in (-1, 1, -3, 3)] + [('m', 0), ('done', T[i - 1])]


ROWS = [2, 2, 4, 3, 2, 2, 1, 2, 1]        # rows of each tool's page, on its first view


def concertina(s):                       # D: Down a panel deeper, so More is past the page's last row
    k, i = s
    if k == 'm':
        return grid(i, ('bar', 4))
    if k == 'page':
        t, r = i
        return [('page', (t, r + 1)) if r + 1 < ROWS[t] else ('m', 0)]
    return [('bar', (i - 1 + d) % 9 + 1) for d in (-1, 1, -3, 3)] + [('page', (i - 1, 0)), ('done', T[i - 1])]


def two(s):                              # groups: rear the group (its first), front along all of them; Down as in one
    k, i = s
    if k == 'm':
        return grid(i, ('bar', FLAT.index('HSL')))
    out = [('m', 0)] + [('bar', j) for j in (i - 1, i + 1) if 0 <= j < len(FLAT)] + [('done', FLAT[i])]
    g = next(n for n, x in enumerate(G) if FLAT[i] in x)
    return out + [('bar', FLAT.index(G[j][0])) for j in (g - 1, g + 1) if 0 <= j < len(G)]


def three(s):                            # the wall: rows of five, the tools' then the actions'
    r = [T[:5], T[5:], A[:5], A[5:]]
    y, x = s[1]
    out = [('w', (y, x + d)) for d in (-1, 1) if 0 <= x + d < len(r[y])]
    if x == len(r[y]) - 1 and y < 3:
        out.append(('w', (y + 1, 0)))
    if x == 0 and y:
        out.append(('w', (y - 1, len(r[y - 1]) - 1)))
    return out + [('w', (y + d, min(x, len(r[y + d]) - 1))) for d in (-1, 1) if 0 <= y + d < 4] + [('done', r[y][x])]


R = ['New from this', 'Rename', 'Delete', 'Favourite', 'Recipe card', 'Photo', 'Add recipes', 'Settings']
OPTIONS = ['New from this', 'Favourite', 'Rename', 'Delete', 'Photo', 'Add recipes']     # today's, Up from the recipes, two a row


def line(s):                             # the notched line: eleven places, Copy a tool in and Undo last
    i = s[1]
    return [('bar', (i + d) % 11) for d in (-1, 1, -3, 3)] + [('done', (T + ['Copy a tool in', 'Undo changes'])[i])]


def recipe_actions(s):                   # Up from the recipes: two rows of four, the nearer first, the ends join
    y, x = s[1]
    return [('a', (y, (x + d) % 4)) for d in (-1, 1)] + [('a', (1 - y, x))] + [('done', R[y * 4 + x])]


def options(s):
    i = s[1]
    return [('o', j) for j in (i - 1, i + 1, i - 2, i + 2) if 0 <= j < 6] + [('done', OPTIONS[i])]


def count(step, start, to_bar):              # to_bar: today Down opens HSL and MENU goes to the bar; in the designs Down does
    seen, q, got = {start}, deque([(start, to_bar)]), {}
    while q:
        s, n = q.popleft()
        for t in step(s):
            if t[0] == 'done':
                got.setdefault(t[1], n + 1)
            elif t not in seen:
                seen.add(t)
                q.append((t, n + 1))
    return got


if __name__ == '__main__':
    c = [count(today, ('bar', 4), 2), count(one, ('bar', 4), 1), count(two, ('bar', FLAT.index('HSL')), 1), count(three, ('w', (0, 3)), 1),
         count(joined, ('bar', 4), 1), count(concertina, ('bar', 4), 1)]
    up = count(lambda s: grid(s[1], ('m', 0)), ('m', 0), 1)        # D stripped back: Up from the recipes goes round to More
    c.append({n: min(c[5][n], up.get(n, 99)) for n in c[5]})
    c[0]['HSL'] = 1
    print(f"{'':16}{'today':>7}{'1':>5}{'2':>5}{'3':>5}{'A-C':>5}{'D':>5}{'D2':>5}")
    for n in T + A:
        print(f'{n:16}' + f'{c[0][n]:7}' + ''.join(f'{x[n]:5}' for x in c[1:]))
    for name, l in (('tools', T), ('More', A)):
        print(f'{"average, " + name:16}' + f'{sum(c[0][n] for n in l) / len(l):7.1f}' + ''.join(f'{sum(x[n] for n in l) / len(l):5.1f}' for x in c[1:]))
    o, n = count(options, ('o', 0), 1), {**count(line, ('bar', 3), 1), **count(recipe_actions, ('a', (0, 0)), 1)}
    print(f"\n{'the line':16}{'today':>7}{'line':>6}")
    for k in T + R + ['Copy a tool in', 'Undo changes']:
        print(f'{k:16}{min(c[0].get(k, 99), o.get(k, 99)):7}{n[k]:6}')
