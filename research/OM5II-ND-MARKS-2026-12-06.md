# ND32 / ND64 marks on the shooting screen (OM-5 Mark II 1.1, 2026-12-06)

Draft, work in progress. Evidence labels: **static** (stock image read), **emu** (OM-Emu, stock image, the display
settings 1709..1711 injected as in the legacy `tests/nd_shooting_labels.mjs`), **legacy** (the flashed line's notes).

## How the shooting screen draws the Live ND mark

- **static** `0x60eb627d` (the shooting info builder) reads settings 1709, 1710 (the step), 1711 (LV), 2133 through
  `0x60d5a294`, then maps the step through `0x60e416da` with one of two {value, index} tables of 7 rows: `0x6121d3fc`
  (steps 1..7 -> 2..8) or `0x6121d434` (-> 9..15), stored as a hword in its block.
- **emu** The mark is two pictures on the info line: the prefix ("ND16", 56 x 28) right-aligned to x 98 at y 39, and
  "-LV" (32 x 28) at x 98 when LV is on.
- **static/emu** The prefixes come from a picture list in RAM (16-byte elements, picture number at +8 of each
  `{-1, 7, 7, number}` run): `0x610eaac4` -LV `0x2063`; `0x610eaad8` ND2 `0x205e`; `0x610eaae8` ND4 `0x205f`;
  `0x610eaaf8` ND8 `0x2060`; `0x610eab08` ND16 `0x2061`; `0x610eab18` ND32 = 1; `0x610eab28` ND64 = 1 (placeholder).
  A second list of the same pictures (colour 0x4c) is at `0x61071cb0..0x61071d00`: ND2..ND16, then `0x2062` and
  `0x2afd` (both the stub in the picture table).
- Picture numbers: the UI picture table `0xa3435ccc` (pictprof.c `IMG_TABLE`). The legacy notes and
  `tests/nd_shooting_labels.mjs` number these one lower (0x2060 "ND16", 0x2061 "-LV"); that test's `bitmapBody(id)`
  (table word + 24) is the next picture's data, which hides the offset. The table's own numbers are the ones above.
- The stock pictures hold no "ND32" / "ND64" and no "3" in the ND style; the C3 Color Profile picture (`0x2bdc`,
  43 x 36) has a "3" of the same outline and fill style (palette indices 0, 7..12, as the ND pictures).

## Options

A. Point the table word of picture `0x2061` (ND16) at a core-built ND32 / ND64 picture while CADND is on: every
   screen that draws picture 0x2061 then reads ND32 / ND64. Put back on `nd_ext(0)`.
B. Leave 0x2061 and point the ND16 element `0x610eab08` (and `0x61071ce0`) at a stub number holding the new picture.

The new picture is composed at run time from the camera's own pictures ("ND" and digits from the ND pictures, "3"
from C3), as the legacy line's resource edit did, and encoded as BITMAP 0x0B like the profile icons.
