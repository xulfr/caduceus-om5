# GPU parity drawings and colour-cell strips, v0.3.0-dev6..dev9 (2026-11-29)

**OM-Emu only (`xulfr/om-emu` `bdb3347`, node 24) plus the OpenVG stand-in bench (`tests/gpu_vg_standin.mjs`). Not
camera-tested.** Card block only: the flashed package stays `14bc6041…cbef` (dev1). Roadmap:
[docs/OM3-PARITY-ROADMAP.md](../docs/OM3-PARITY-ROADMAP.md), "Next, from the owner's OM-3 photos". GPU path background:
[GPU probe g1](OM5II-GPU-PROBE-G1-2026-11-29.md).

## Shared-block modes

`SH_MODE` (gpu.s, gpu_wheel.c): the switch's 1 / 2 (with calibration marks / alone) plus 0, 2, 4, 6, 8:

| Mode | Row | Published (`SH_VALS`, `SH_CUR`) | Publisher |
|---|---|---|---|
| 1 / 2 | colour wheel | 12 values + 7; cursor \| axis << 16 | `gpu_item` |
| 3 / 4 | tone, RGB curves | 49 curve heights (`SH_CURVE`); 0 tone, 1..3 the RGB channel | `gpu_tone` |
| 5 / 6 | Color Mix (dev6) | the mix cell's six nibbles; channel + 1 | `gpu_tone` → `gt_mix` |
| 7 / 8 | Split toning (dev7) | Shadow cell \| Highlight cell << 8 \| balance + 5 << 16; cursor \| axis << 16 | `gpu_item` → `gu_split` |
| 9 / 10 | WB Compensation (dev9) | A-B + 7 \| G-M + 7 << 8 (`wb_shift`) | `gpu_tone` → `gt_wb` |

In the "alone" modes the CPU page skips its own drawing of the same thing (`gfx_wheel` 2 / 8, `gfx_tone` 4 / 6,
`wb_preview` 10 keeps only the "B1 G2" text).

## Findings

1. **The OSD palette (OM-Emu read, all 128 indices).** A throwaway card block drew indices 0..127 as 12 px blocks
   (`hsl_bar`'s pen) and the frame was read back (Y, Cb, Cr → RGB). Besides the 12 wheel colours (`gtab_col`) it has
   a grey ramp: 7 #000000, 4 #202020, 45 #282828, 33 #3b3b3b, 100 #404040, 12 #555555, 66 #666666, 64 #808080,
   97 #939393, 11 #aaaaaa, 31 #b2b2b2, 99 #c6c6c6, 98 #ebebeb, 13 #ffffff; dark colours (17 #a84600, 18 #532300,
   23 #00aa00, 24 #005500, 113 #0a4c96) and some light ones (103 #fae191, 118 #9bc4e2, 73 #fe6f9d). No smooth ramp of
   any hue, so the OM-3's gradient bars become cells. Whether the camera's palette is the same: camera only.
2. **Leaving Color Mix.** The row after it is not item 5375, so `gpu_tone` is not called there: the GUI ends the
   Color Creator drawing itself (frames come back in OM-Emu), as on OM's mode row, and `SH_MODE` keeps Mix's 5 until
   the next 5374 / 5375 row. Nothing is ordered meanwhile.
3. **Split toning's axis.** As on the wheel row, OM's item handler runs before our pages switch the axis, so the
   first call on the row can still see a wheel axis (0..2); `gu_split` reads it as Shadows, where the row opens.
4. **Hue direction in the H cells:** +Hue is drawn toward the clockwise neighbour. Which way OM's hue turns a colour
   is not verified (see [shared control panel note](SHARED-CONTROL-PANEL-2026-11-18.md), question 2).
5. **Bench geometry:** the stand-in draws the curve's five points as white dots over the curve; colour samples of the
   RGB curve are taken off those columns.

## Strips (dev8, `cardblock/hslbar.s`)

Three fields under the wheel (x 170 + 80 i), text from OM's font, then 15 cells of 3 x 6 px, 4 px apart, a white
tick above and below the value's cell, the field INFO is on framed:

- wheel pages: H (two colours back .. two on), S (dark grey, grey, dithered into the colour), L (#202020, #555555,
  the colour, #c6c6c6, white); `-7..+7`;
- Split toning pages: "S n" (Shadow strength 0..10, grey dithered into the tint's colour), "B±n" (balance -5..+5,
  the Shadow tint's colour, grey, the Highlight's), "H n" (Highlight strength). The frame follows INFO
  (Shadows → Balance → Highlights). A tint that does not apply shows grey cells.

About 70 OSD commands (the wheel ~240; the driver's buffer about 1000).

6. **Monochrome Profiles** call neither hooked item (OM-Emu: no `gv_item` / `gv_tone` call on any of their first five
   rows): a GPU drawing there needs a new flash hook on their items, a firmware change.

## Tests

- `tests/run_gpu_wheel.py`: dev6 41, dev7 47, dev9 55 checks (RGB, Mix, Split toning, WB: published values, CPU skip
  in the alone mode, the bench picture).
- `tests/run_page_graphics.py`: 26 (the bar checks read the cells and ticks; `split-strip` replaces `split-no-bar`).
- `run_rgb_row`, `run_colour_mix`, `run_wb_row` unchanged and passing.
