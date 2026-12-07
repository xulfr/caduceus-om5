# ND32 / ND64 marks on the shooting screen (OM-5 Mark II 1.1, 2026-12-06)

Question: CADND (core API 31, patch 0011) makes Live ND16 shoot as ND32 or ND64, but the camera still shows ND16. Can
the shooting screen show ND32 / ND64? Evidence labels: **static** (stock image read), **emu** (OM-Emu, the display
settings 1709..1711 injected as in the legacy `tests/nd_shooting_labels.mjs`; not a camera result), **legacy** (the
flashed line's notes), **camera (log)** (the owner's OMKit camera logs in `research/camera-logs/`).

Answer: yes for the shooting screen, with core patch 0021 (no new API level, no flashed change). The Live ND menu and
the control panel's Live ND cell are not covered (not reached in OM-Emu; see "Open").

## How the shooting screen draws the Live ND mark

- **static** `0x60eb627d` (the shooting info builder) reads settings 1709, 1710 (the step), 1711 (LV), 2133 through
  `0x60d5a294`, then maps the step through `0x60e416da` with one of two {value, index} tables of 7 rows: `0x6121d3fc`
  (steps 1..7 -> 2..8) or `0x6121d434` (-> 9..15), stored as a hword in its block.
- **emu** The mark is two pictures on the info line: the prefix ("ND16", 56 x 28) right-aligned to x 98 at y 39, and
  "-LV" (32 x 28) at x 98 when LV is on.
- **static/emu** The prefixes come from a picture list in RAM (16-byte elements, the picture number in each
  `{-1, 7, 7, number}` run): `0x610eaac4` -LV `0x2063`; `0x610eaad8` ND2 `0x205e`; `0x610eaae8` ND4 `0x205f`;
  `0x610eaaf8` ND8 `0x2060`; `0x610eab08` ND16 `0x2061`; `0x610eab18` ND32 = 1; `0x610eab28` ND64 = 1 (placeholder).
  A second list of the same pictures (colour 0x4c) is at `0x61071cb0..0x61071d00`: ND2..ND16, then `0x2062` and
  `0x2afd` (both the stub in the picture table).
- Picture numbers: the UI picture table `0xa3435ccc` (pictprof.c `IMG_TABLE`). A stock object's data pointer is the
  24 bytes after the previous object, not after its own. The legacy notes and `tests/nd_shooting_labels.mjs` number
  these pictures one lower (0x2060 "ND16", 0x2061 "-LV", C3 = 0x2bdb); that test's `bitmapBody(id)` (table word + 24)
  is the next picture's data, which hides the offset. The numbers above are the table's own (emu: decoded objects and
  the drawn data addresses agree).
- The stock pictures hold no "ND32" / "ND64" and no "3" in the ND style. The Color Profile marks C2 / C3 / C4
  (`0x2bdb`, `0x2bdc`, `0x2bdd`, 43 x 36) have "2", "3", "4" of the same outline and fill, palette indices 0, 7..12 as
  the ND pictures, rows 4..31 matching the ND glyph rows 0..27 (the legacy line's crop `[29, 4, 43, 32]`).
- Stock BITMAP 0x0B objects: the object's size is a byte count; the last 64-bit word of codes may be partly outside it
  (C2 / C3: 803 bytes of codes), and the codes may end before the last row.

## Options considered

A. Point the table word of picture `0x2061` (ND16) at a core-built ND32 / ND64 picture while CADND is on: every
   screen that draws picture 0x2061 (both info-line lists) reads ND32 / ND64. One word, put back on `nd_ext(0)`.
B. Leave 0x2061 and point the ND16 elements `0x610eab08` / `0x61071ce0` at a stub number holding the new picture, or
   change the step -> index tables. More words in firmware data; only the listed lists change.

A was built. Any other user of picture 0x2061 shows the Live ND16 mark, which with CADND on means ND32 / ND64.

## Built: core patch 0021 (CADND 0.2, no API change)

- `nd_mark` (pictprof.c), run by the core task every loop through the new `drv_nd_service` (also the property reader
  word's upkeep of 0011, which ran only from `drv_prof_prepare`, i.e. only with a profiles owner such as CADCOLOR;
  `prof_service` now calls it before the owner check).
- While the step is 5 / 6 the table word of 0x2061 is our object; at step 0 the firmware's again. Taken over only
  from the firmware's own object (remembered at the first change) or ours; put back if the firmware reloads the table.
- The picture (56 x 28, right-aligned, a blank column after each part): ND32 = ND16's "ND" (columns 3..28) + C3's "3"
  + C2's "2" (columns 29..40, rows 4..31); ND64 = "ND" + ND16's "6" (42..54) + C4's "4". Decoded from the camera's own
  objects at run time and encoded as BITMAP 0x0B like the profile icons (`build_object`, raw palette indices); no
  firmware artwork in the repository. Every source is checked first (type 14, width, height, the 0x0B header, data in
  0xa3xxxxxx, palette indices 0 and 7..12 only); on any mismatch the mark stays ND16 and the log says why.
- **emu** (stock E148 1.1 image with the OMKit hook, card with CORE.BIN + CADND only, ND step 4 injected):
  nd16 = 64 shows "ND64 -LV" / "ND64"; nd16 = 32 "ND32 -LV" / "ND32"; nd16 = 16 "ND16 -LV" (control). Five runs
  (64 / 32 with LV on and off, 16 with LV on) pass `omkit/emu/nd_mark.mjs` (the drawn prefix is the table's picture
  0x2061, core's object at `0xa3560190` or the camera's at `0xa324a710`; "-LV" only with LV on). Core build of the
  queue 0001..0021 (CORE.BIN 142208 bytes); OM-Emu does not prove the camera draws the same.
- Host tests: `prof_service` calls `drv_nd_service` before any profiles owner (test_mod).

## Open (camera)

- The mark on the camera (LCD and EVF; the EVF may use the second list), with LV on and off; the legacy line's
  flashed pictures made the same way showed correctly on camera (alpha9..alpha12 reports: `ND32-LV` fixed).
- The Live ND menu and the control panel's Live ND cell: not reached in OM-Emu (Live ND needs S / M and the
  control panel shows no Live ND cell in P). If they draw picture 0x2061 they now read ND32 / ND64; if they use the
  language strings, they still say ND16.
- **camera (log)** the property reader's word is already registered at CADND's start on the camera (`Live ND step 6
  for ND16 (property reader at 626ffa0c)` at module start), so 0011 did not depend on the owner there.
