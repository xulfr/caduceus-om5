"""Color Mix (roadmap phase 4): the matrix the card block's mix.s builds, and its cell format.

From the OM-3 project's research/colourmix/model.py (androidfanman/caduceus-om3, try/v0.41-beta4, Apache-2.0,
Copyright 2026 androidfanman). Six values -7..+7: hue and strength of red, green, blue. Column j of M (s16, 256 = 1.0):
M[next][j] = 8 (h - s), M[prev][j] = 8 (-h - s), diagonals 256 minus the row's other two.
Cells 1015 / 1050 / 1054 (Color Profile 1..3): TAG << 24 | value k in bits 4k..4k+3, k = hR, sR, hG, sG, hB, sB."""
TAG = 0xC5
IDS = [1015, 1050, 1054]
UNIT = 8


def matrix(v):
    m = [[0] * 3 for _ in range(3)]
    for j in range(3):
        h, s = v[2 * j], v[2 * j + 1]
        m[(j + 1) % 3][j] = UNIT * (h - s)
        m[(j + 2) % 3][j] = UNIT * (-h - s)
    for i in range(3):
        m[i][i] = 256 - sum(m[i][c] for c in range(3) if c != i)
    return m


def pack(v):
    if len(v) != 6 or any(not -7 <= x <= 7 for x in v):
        raise ValueError('six values -7..+7')
    return TAG << 24 | sum((x & 15) << (4 * k) for k, x in enumerate(v))


def unpack(cell):
    if cell >> 24 & 255 != TAG:
        return None
    out = []
    for k in range(6):
        n = cell >> (4 * k) & 15
        out.append(max(-7, n - 16 if n >= 8 else n))
    return out
