#!/usr/bin/env python3
"""The films' slider values for Studio and LookLab, from the presets' own colour tables.

table.py FIT FILMS SCENE STOCK: FIT the built fit.c, FILMS a folder of their ISPB blocks (ispb.py), SCENE and STOCK as in README.md.
Writes omkit3/modules/cadcolor/filmfit_data.h and prints each part's mean difference. Only slider positions come out, no tables"""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..')
GOOD = 3.0                                  # a part further off than this stays the film's: no slider values
MONO = 'HP5SC KDK5222HC OLDORTHO OLDORTHOT OLDORTHOUXP SFX200 TRIX TRIXHC TRIXSHC'.split()
COLOUR, SAT, TONE, SHIFTS = 1, 2, 4, 8       # enum film_part, film.h


def one(name):
    fit, films, scene, stock = sys.argv[1:5]
    mono = name in MONO
    out = subprocess.run([fit, f'{films}/{name}.ispb', scene, stock, 'NU' if mono else 'MSU'], capture_output=True, text=True, check=True).stdout.split('\n')
    v, e = {}, {}
    for line in out:
        w = line.split()
        if w and w[0][0] == 'v':
            v[w[0][1]] = [int(x) for x in w[1:]]
        elif w:
            e[w[0]] = float(w[1])
    parts = (TONE if e['U'] < GOOD else 0) | (COLOUR | SAT if e['N' if mono else 'M'] < GOOD else 0)
    if not mono:
        parts |= SHIFTS if e['S'] < GOOD else 0
    if not parts & TONE:                    # a tone no curve reaches (Solarised): nothing of it is worth opening
        parts = 0
    m = v['N' if mono else 'M']
    gain = -20 if mono else round(((m[74] / 158 + m[75] / 200) / 2 - 1) * 20)
    s = v.get('S', [0] * 78)
    return name, parts, gain, m[36:42], s[0:12], s[12:24], s[24:36], v['U'][49:51], v['U'][51:66], v['U'][66:74], e


names = sorted(f[:-5] for f in os.listdir(sys.argv[2]) if f.endswith('.ispb'))
with ThreadPoolExecutor() as pool:
    rows = list(pool.map(one, names))
c = lambda a: '{' + ', '.join(map(str, a)) + '}'
text = ['/* Made by tools/filmfit/table.py: Studio\'s sliders set to what OMKit\'s bundled films do, part by part (film.h). A part',
        ' * that is not in `parts` has no such values: it stays the film\'s. Fields: parts, Saturation, Colour Mix, hue, lightness and',
        ' * saturation of the twelve colours, black and white point, R G B curves, the tone curve\'s out values (filmfit.c ff_in) */']
for r in rows:
    if r[1]:
        text.append(f'{{"{r[0]}", {{{r[1]}, {r[2]}, {c(r[3])},\n {c(r[4])}, {c(r[5])},\n {c(r[6])}, {c(r[7])}, {c(r[8])},\n {c(r[9])}}}}},')
    print(r[0], r[1], r[2], r[10])
with open(f'{ROOT}/omkit3/modules/cadcolor/filmfit_data.h', 'w') as f:
    f.write('\n'.join(text) + '\n')
