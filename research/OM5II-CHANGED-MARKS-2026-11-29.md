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
  curves and Mix pages; Color Profile 1..3 only) finds the shown rows as OM's column does and draws "*" in OM's font
  at the top right of each changed row, and on the mode row when any row is changed.
- `row_changed`: wheel 12 × saturation / hue / lightness; Split toning Shadows / Highlights tint on, Tone Balance;
  tone Hi / Mid / Sh and Black / White; RGB curves (`rgb_any_b`); Mix (its cell); Shading 912+p, Sharpness 904+p,
  Contrast 908+p. "Changed" = not the slot's look's value (`fl_preset`, the same source as `def_hook` and Hold OK), or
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
- **WB row** not marked: a look's WB shift is in its record bytes 36..38, which `fl_preset` does not serve.
- Cost: the wheel's check reads 36 cells and asks `fl_preset` for each (several `active_read`s each) at every
  repaint. Not measured; OM-Emu shows no visible delay.

## Tests

`tests/run_changed_marks.py`: no look (change, back, Split strength), a look (equal to the look: no mark; change; Hold
OK back), page 2 (Sharpness +1 marked once the Mix page paints). Lit pixels per slot: ≤ 12 without a mark, ≥ 58 with.
