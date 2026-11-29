# OM-5 Mark II 1.1 (E148): "*" changed marks in Picture Mode's left column (2026-11-29)

**Emulator only (OM-Emu `bdb3347`), no camera.** OM-3 parity roadmap phase 2, item 4. Addresses are runtime
addresses of the expanded E148 1.1 main program.

## Background

- The OM-3's stock firmware marks a changed picture mode in its list ("COLOR*", "Vivid*"). E148 draws no such mark,
  on a Color Profile or on a stock picture mode ([look defaults note](OM5II-LOOK-DEFAULTS-2026-11-27.md)). OM's only
  indicator is the "Reset OK Hold" hint on the focused row's page.

## Observations (OM-Emu)

- **A page's paint context reaches the left column.** Text drawn by the tone page's paint (`gfx_tone`) at x 50..90
  lands over the column's cells and stays after the column's own paint when the page is painted last (moving onto a
  row, a dial step): "Color*", "Split*" as on the OM-3.
- **The column.** OM's column builder (`0x60e4a0a9..`) asks the panel's row list (panel + 4440; method +8 the count,
  +4 the focused index, +16 / +12 the item per index) and shows pages of 5 rows: rows 0..4 while the focus is on 0..4,
  else rows 5..count−1 (Color Profiles: 10 rows, so Mix, Shading, Sharpness, Contrast, WB). Shown slot k spans
  y 60 + 60k .. 120 + 60k (page 2 has an up chevron above slot 0). Its cells are at panel + 268 + 160k (a state
  byte, then the row's image descriptor).
- **Slider rows** (Shading, Sharpness, Contrast) draw their icon and value higher in the cell; a mark at the value's
  top right (x 58..98, 10 px higher) clears them.
- **Tint cells read 0xff when unset** (968 for Color Profile 1 at start-up): a tint applies only with colour 0..11 in
  the low nibble and strength 1..10 in the high one (as `paint_strength`).

## What the build does (`firmware/om5ii/cardblock/stars.s`, card block only; `films.s` exports `fl_preset`)

- `cp_stars` (from the end of `gfx_wheel` and the start of `rgb_text`, i.e. on the wheel, Split toning, tone, RGB
  curves, Mix and WB preview pages; Color Profile 1..3 only) finds the shown rows as OM's column does and draws "*" in OM's font
  at the top right of each changed row, and on the mode row when any row is changed.
- `row_changed`: wheel 12 × saturation / hue / lightness; Split toning Shadows / Highlights tint on, Tone Balance;
  tone Hi / Mid / Sh and Black / White; RGB curves (`rgb_any_b`); Mix (its cell); Shading 912+p, Sharpness 904+p,
  Contrast 908+p; WB: the current WB mode's A-B / G-M (`wb_shift`) against the look record's bytes 36..38
  (`wb_look`, below). "Changed" = not the slot's look's value (`fl_preset`, the same source as `def_hook` and Hold OK), or
  not 0 without a look; Black / White, tints, Balance, RGB and Mix are not in a look, so not 0. The tone page's Black
  / White state is turned off for the reads (`fl_preset` refuses aliased ids).

## Limitations

- **While the focus is on a row whose page OM paints** (the mode row, Shading, Sharpness, Contrast), the column is
  painted without the marks; they come back when the focus returns to one of ours. Drawing them on every column
  paint needs a wrapper on the column's paint method (vtable `0x610c5340`, slot +0xa0 = `0x610c53e0`, stock
  `0x60d47232`): about 20–30 bytes of always-loaded flash for the stub. No flash code section has that room (the
  linked `.ext2`, `.ext2b`, `.ext2c`, `.ext5`, `.ext6`, `.ext7`, `.ext8` end in code within a byte of their ranges at
  this build; the last recorded spare was 7 bytes each in `.ext2b` / `.ext6`), and sections 3, 9 and 10 run only
  armed, so this is blocked on flash room (the section-1 end raise in the
  [nsud notes](OM5II-NSUD-NOTES-ROOM-GOTCHAS-2026-11-28.md) would need a camera probe).
- **WB row (added later on 2026-11-29).** `fl_preset` serves no WB, so `wb_look` finds the slot's record as
  `fl_preset` does (the slot's tag cell 916 / 924 / 972, the index below the bank's count, the stored name still the
  record's) and reads bytes 36..38 (36 = has a shift, 37 A-B, 38 G-M, as `fl_delete` writes them; 0 / 0 for a look
  without one or no look). Inference: it compares the **current** WB mode's shift, as the WB row's page shows it; a
  look's shift was written into the mode current when it was applied, so changing the WB mode afterwards can mark the
  row. Reads only, card block only.
- Cost: the wheel's check reads 36 cells and asks `fl_preset` for each (several `active_read`s each) at every
  repaint. Not measured; OM-Emu shows no visible delay.

## Option for the owner: drawing the marks on every column paint without flash

Observation: the column's paint method (`0x60d47232`, vtable `0x610c5340` slot +0xa0) is short: `a0` the column,
`a1` the paint context; it calls the column's own virtual +448 and then +444 with `a1`. A card-block wrapper (call the
stock method, then `cp_stars` with the context) would need no flash bytes if the card block itself stored its
address into that vtable slot the first time one of its pages paints.

Not built: that is a store into the loaded image, which this project stopped making after the 8 November boot loop
([image store fault](OM5II-IMAGE-STORE-FAULT-2026-11-11.md)). OMKit makes such stores on this body through the uncached
alias, camera-measured for OMKit ([OMKit note](OM5II-OMKIT-GPU-EDITORS-2026-11-28.md)), but whether this project
should is the owner's decision. Open questions too: whether other screens share the vtable (the wrapper would have to
check for Picture Mode, as `wb_act` does with the state byte), and whether the context's origin is the screen's.

## Tests

`tests/run_changed_marks.py`: no look (change, back, Split strength), a look (equal to the look: no mark; change; Hold
OK back), page 2 (Sharpness +1 marked once the Mix page paints), WB without a look and with look 1 (shift 3 / −2:
unmarked when applied, marked after OM's grid editor changes it). Pixels per slot that are bright and not magenta
(OM's focus frame crosses the slider rows' box): ≤ 15 without a mark, ≥ 40 with. All 5 pass (OM-Emu `bdb3347`).
