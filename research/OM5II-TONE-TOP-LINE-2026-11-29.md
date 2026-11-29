# OM-5 Mark II 1.1 (E148): five tone values in one top line, and the H / S / L bar (2026-11-29)

**Emulator only (OM-Emu `bdb3347`), no camera.** Addresses are runtime addresses of the expanded main program, E148
firmware 1.1 build 1100. OM-3 parity roadmap phase 2, items 1 and 3.

## How OM draws a label's picture (observation: OM-Emu call log and context dumps, static disassembly)

- A label widget (vtable `0x60fdfab0`) paints through `0x60d8e3..`. For its current image index it either takes the
  label's own slot (label +172 + 4 × index, set by `label_img`) or the type record's picture id (record +12), and then:
  - `0x60d4e3c0` **`img_draw`**: d0 = picture id, d1 = x, a1 = y, a0 = the paint context, (4,sp) = width, (8,sp) =
    height of the part to draw (the label passes its box from the aligned x / y to the box's far edge);
    `call ...,[d2,d3,a2,a3],32`. It looks the picture up with `0x60d52e84` **`img_look`** (d0 = id → a0 = the
    table entry `(0x61e53fe8) + 4 × id`; the entry holds the descriptor: +2 width, +4 height; `call ...,[],0`) and
    draws through `0x60d4e1b8`.
  - The label centres the picture in its box itself before the call (width and height from the descriptor).
- **Grey.** OM greys a label group off its page (Mid on the Hi/Sh page) through the paint context's palette map at
  **+680**: `0x61137d54` while lit, `0x61137d18` while grey (other widgets: `0x61136f74`). The same pictures are
  drawn; lit white has luma 254, grey 178 (OM-Emu). Nothing else in the 704-byte context differs between a lit
  and a grey draw except the label's origin and clip (+12, +24..+31).
- The tone view's paint context has the screen's origin (gfx_tone and tx_draw draw at screen x / y).

## Pictures used (drawn by `img_draw` in OM-Emu and read off the frame)

| Picture | Id |
|---|---|
| sign 0 ("±") | `0x46b` |
| sign + | `0x46c` |
| sign − | `0x460` |
| digit 0 | `0x2a1c` |
| digit n, 1..9 | `0x460 + n` |
| "Sh" / "Hi" titles | `0x1078` / `0x1077` (OM's) |
| "Bl" / "Wh" titles | `0x3e80` / `0x3e81` (ours, from OM's glyphs) |
| "Mid" title (record path) | `0x10f3` |
| dial icons over the values | `0x2aab` (front) / `0x2aaa` (rear) |

Other ids seen while searching: `0x461..0x469` are the large digits 1..9; `0x46d` / `0x46e..` are tone-curve icons;
`0x2a1d` another "0", `0x2a1e` "1/", `0x2a20..` "Live", "TC", "NDF", "DF". OM's font has no "±" glyph
(U+00B1 drew nothing through `tx_draw`).

## The tone view's label places (OM-Emu, Color Profile 1, screen x of the boxes)

Group A (Sh): icon label 1 at 458, title label 2 at 431 (38 wide), sign label 3 at 464 (13), digit label 4 at 474 (16).
Group B (Mid): title label 6 at 519 (50 wide), sign 562, digit 572. Group C (Hi): icon label 9 at 645, title 10 at
617, sign 11 at 650, digit 12 at 660. All 30 high at y 85; icons at y 66. A label's place is the halfword pair at
+8 / +10 (relative to the view); OM draws it wherever it is at paint time.

## What the build does (`firmware/om5ii/cardblock/toneline.s`, card block only)

- **`tl_move`** (from `rgb_lbl_b`, i.e. at each layout and after OM's view update, before `tone_labels` invalidates
  the view): moves group A's four labels so its title is at Mid − 60 (the Sh slot) or Mid − 120 (Bl, on the Black /
  White page), and group C to Mid + 70 (Hi) or Mid + 130 (Wh). One delta per group, so it is safe to repeat. Off the
  tone / RGB curves rows of Color Profile 1..3 (the Mix row, other modes) it puts OM's places back (− 88 / + 98).
- **`tl_extra`** (from `rgb_text`, the end of `gfx_tone`): draws the two values not in OM's groups, title, sign and
  digit, with `img_draw`, the context's +680 set to OM's grey map for the draw and put back. The values are read
  through `ui_read` with the Black / White state (P + 1178) turned over for the read, so `tone_alias` / `rgb_alias`
  give what that page shows (Blacks / Whites, OM's Sh / Hi, or the RGB curve's points).
- Slots (title box left edge): Bl 399, Sh 459, Mid 519, Hi 589, Wh 649.
- Result (OM-Emu screens): Hi/Sh page "Bl±0 **Sh+2** Mid±0 **Hi+3** Wh±0"; Mid page only Mid lit; Black / White page
  Bl and Wh lit with the dial icons over them; RGB curves row the same per channel; the Mix row keeps "Str / Hue".
- `run_page_graphics` `tone-line-14/16/17` check the lit / grey titles (luma 254 / 178) and the dial icons per page.

## The H / S / L bar (`firmware/om5ii/cardblock/hslbar.s`)

- Called at the end of `gfx_wheel`. Fields H, S, L at x 170 / 250 / 330 (80 wide), text through `tx_draw` (OM's font)
  at y 360, a grey 58 px slider line at y 398 (4 px a step, −7..+7), a centre tick, a white 4 × 12 mark, and a 2 px
  white frame (y 362..411) round the field INFO is on (axis 0 Saturation → S, 1 Hue → H, 2 Lightness → L).
- Values: Saturation from OM's cell (`stock_get`), Hue / Lightness from the packed cell (`active_read`, then a copy
  of `decode` so the flash does not change). Not drawn with all colours (cursor 0) or on the Split toning row.
- About 20 OSD commands a repaint, well under the ~1,000 the OSD buffer holds.

## Open (camera only)

- Whether the camera's OSD shows the moved labels and our grey pictures exactly as OM-Emu does.
- Whether the bar is readable at the camera's EVF / monitor resolution.
