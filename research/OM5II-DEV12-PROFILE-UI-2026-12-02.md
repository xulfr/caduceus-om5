# v0.3.0-dev12: titles, OM's WB grid, the WB return, "*" everywhere, the whole-profile reset (2026-12-02)

**OM-Emu (`xulfr/om-emu` `bdb3347`, node 24) and static reading of E148 1.1. Not camera-tested.** Follows
[the background keep (dev11)](OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md).

## Owner's report on dev11 (camera, 2026-12-02)

- The only flash left is going back to the Picture Mode carousel: accepted.
- The "*" marks are inconsistent: none on the carousel even with other rows changed, and missing where expected.
- Wanted: "Reset OK" on the carousel to reset the whole profile; OM's own WB grid instead of the custom one (ours
  sat a little to the right); MENU in the grid editor back to the WB row (it went to the carousel); names for the
  rows whose icons say nothing.
- Owner's choices: free flash room and reflash (no run-time stores into the image); reset everything (wheel H / S / L,
  Split toning, tone and Black / White, RGB curves, Color Mix, Shading, Sharpness, Contrast, the WB shift); copy OM's grid.

## Findings (OM-Emu)

1. **OM's WB grid editor (0x408) is made of pictures** (logged `img_draw` calls, sizes from the picture table): the
   grid `0x2aa0` (160 × 160, coloured edges) at (471, 160); boxes `0x27be` (112 × 40) at (493, 111) / (493, 329) and
   `0x27c8` (40 × 112) at (422, 184) / (640, 184); letters G `0x285c`, M `0x2860`, B `0x285d`, A `0x285f`
   (26 × 26) in their middles; the target `0x2aa1` (32 × 32) at (535, 224), **10 px a step** (A right, G up).
   `wbprev.s` now draws exactly these with the lit palette map: the grid area (y 104..380) of the WB row's page is
   pixel-identical to the editor's at no shift.
2. **OM's text call cuts a line at about 208 px** (the paint context's clip is the whole screen): "WB Compensation"
   is drawn as "WB" + "Compensation".
3. **The column's remembered row.** The column builder sets the list's focus (list + 94) to the last row whose item is
   the remembered one (`row_match`, `0x60e377ed`). After our MENU (`0x417` → `0x418`) the remembered item is not
   the WB row's. `row_match` now gives the WB row (index 9) the place while P+19 is set; `wb_act` sets it on that MENU
   and `wb_page` (after the layout) clears it.
4. **The column's paint method** (`0x60d47232`, vtable `0x610c5340` + 0xa0, one vtable reference) is entered with
   a0 = the column and a1 = **a paint record**, not a context: +4 its kind (3), +8 the paint context (screen
   coordinates). Drawing after OM's paint shows on every repaint, on OM's own pages (mode row, Shading, Sharpness,
   Contrast) too.
5. **OM's carousel check** walks a fixed list through the default getter (`def_hook`): 904..906, 908..910, 912..914,
   928..963, 976..984, 990, 994, 999, 1003, 1007, 1012, 1017, 1021..1023 (OM-Emu log of `def_hook` calls on moving
   to the mode row). RGB, Mix, tints, Balance, Black / White and the WB shift are not on it, so OM showed no
   "Reset OK Hold" for them.
6. **OM-Emu does not model OM's reset on the carousel:** Hold OK there changed nothing even on dev11 without the card
   block (Shading +1 kept). The `hold:ok` key reaches the state action as `0xf802`.
7. **The GUI state** is readable from OM's GUI caller word `0x61e4b270` (bytes 0, 1; OM-Emu's port table), used to
   keep the column wrapper and the reset to Picture Mode (0x0418).

## What dev12 changes

Flash (reflash needed): section 7 gets room by moving the colour page's title strings and the two text calls into
the card block (`pmext.s axis_text_b`, entry +84; 142 bytes free after everything below), and section 2b by moving
`hl_reset` to section 7 (only `ui_write_alt` calls it, armed). Then:

- `col_paint` (section 7, the vtable word `0x610c53e0`): OM's paint, then the block's `col_paint_b` (+88): the "*"
  marks (`cp_stars`) when the state is 0x0418 and the panel's list has ten rows.
- `def_hook`'s tail (section 2b): the block's `def_more_b` (+92): on the Picture Mode row of Color Profile 1..3 the
  Tone Highlights cell (976 + 3p) reads as changed while any row is changed (`row_changed` 1..9), so OM shows its
  "Reset OK Hold".
- `row_match` (section 2b): the WB return above.

Card block only: `wb_act` on `0xf802` (OK held) on the Picture Mode row of a Color Profile runs `cp_reset` (every row
of the profile to its look's values or 0, the current WB mode's shift to the look's, then the mix matrix) and returns
0x0418, so Picture Mode is laid out again with the new values. Titles "Tone Curve", "RGB Curves", "Color Mix", "WB
Compensation" on those pages (`rgb_ui.s pg_name`). The WB row's GPU mode is the blank one (11 / 12); the renderer's WB
grid (modes 9 / 10) is no longer ordered. `stars.s`: an unchanged Color Mix row fell through into the WB check (a
"*" on Mix whenever WB was shifted); fixed.

## Not covered / open

- The reset on the camera: OM's own carousel reset is not modelled, so whether OM also resets (or redraws) after
  ours is a camera question. Ours runs first; the trigger cell then reads its true default.
- Without `CADUCEUS.BIN`: no colour page title (the strings moved to the block), no marks on OM's pages, the carousel
  check is OM's own. As every other card-block feature.
- The WB value line keeps the row's "B1 G2" text where OM writes "WB Auto 0 . 0".

## Tests

`run_wb_row` `preview` (MENU back on the WB row, the target at OM's place), `run_changed_marks` `om-page` and
`carousel` (marks on OM's pages and the carousel, reset by Hold OK), `run_gpu_wheel` `wb1` / `wb2` (blank mode, OM's
pictures drawn, empty bench surface).
