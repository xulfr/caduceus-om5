# Caduceus v0.3.0-dev14: the GPU on without GPU.TXT (NOT a release, NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. **The same firmware package as dev13** (`bebe5651…c7a8`): if dev13
is already flashed, only replace `OM5MOD/CADUCEUS.BIN`; otherwise flash `DCOLYMP/E1489999.BIN` as usual and copy
`OM5MOD`. Meant to become v0.3.0-alpha1 once it has been checked on the camera.

## What changed since dev13

- **`OM5MOD/GPU.TXT` is no longer needed.** With `CADUCEUS.BIN` loaded the graphics engine draws (as `GPU.TXT` 2
  did). The file is only for debugging: `0` turns the GPU drawings off (the CPU drawings, as without the file
  before), `1` is the diagnostic mode (GPU under the CPU drawings, calibration marks, status line). The installer no
  longer writes it. **Delete `OM5MOD/GPU.TXT` from the card** (a leftover `2` does no harm; a leftover `1` shows the
  diagnostic mode). A card-file change only (`cardblock/gpu.s gpu_init`).

- **Hold OK resets to the look, on every row** (owner, 2026-12-03, re-cut of dev14 the same day). In OM's WB grid,
  Hold OK put the shift back to 0 / 0; it now goes back to the look's A-B / G-M (the look's shift is that WB mode's
  default: `pmext.s def_more_b`), and OM's "changed" check compares with it. Shading, Sharpness and Contrast had no
  Hold OK reset at all in OM's firmware; Hold OK there now turns OM's own dial to the look's value (or 0 without a
  look: `wbrow.s wb_act`, `pmext.s row_delta`), so the slider and its text follow. The wheel, tone curve and the
  whole-profile reset on the carousel already went back to the look. Card file only.
- **No false "*" on the RGB Curves row** (owner, camera, 2026-12-03). With a look whose tone curve is not flat, moving
  to RGB Curves marked the tone row and the profile although nothing was changed. On the RGB and Mix rows OM's tone
  ids are aliased to the curve's points, and the marks' look default (`fl_preset`) refuses aliased ids, so the tone
  row was compared with 0. The marks and resets now set `P+9` while they read defaults, and `rgb_alias_b` leaves the
  tone ids alone then (`stars.s`, `pmext.s`, `rgb_ui.s`). Card file only.

## dev13's changes (in this build too)

1. **INFO steps the look** on the Picture Mode row (Color Profile 1–3, with `LOOKS.BIN`). The trash button no longer
   does anything there (it is OM's own again).
2. **The film roll:** on a Color Profile on the Picture Mode row the graphics engine draws the slot's look as a 35 mm
   cassette in the look's colour, with its number ("1 of 10"), the film pulled out with the look's name on it, and
   **[INFO] Next look** under it. A slot without a look shows a grey cassette, "No look" and **[INFO] Load look**.
   Needs `LOOKS.BIN` (and not `GPU.TXT` 0); without it the carousel is as in dev12.
3. With looks loaded, coming back up from the colour wheel to the carousel should no longer flash (the graphics
   engine's background stays on there).

## Files and checksums

`python patch.py --release v0.3.0-dev14` (OM's firmware 1.1 is checked or downloaded). Check the SHA-256 of the files
on the card:

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `bebe56515d6b87b2aa430b8551f6d2ca0db682c015ccafce54a49391b8dcf7a7` |
| `OM5MOD/CADUCEUS.BIN` | `c275b79bfa8a3cfc2bc25f704aa7f03e7c3a371b11bb6674387a49d343f94af1` |
| `OM5MOD/GPU.TXT` | **none** (delete an old one) |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

## Checks (OM-Emu only)

The firmware package is dev13's, which passed `check.py full` (2026-12-03). For dev14 (2026-12-03): the Python
tests 75 (3 skipped; release reproduction includes dev14), the strict build (this package), `run_gpu_wheel` 65/65
(new `default-on`: no `GPU.TXT` gives the GPU mode, diag 0x22, no CPU wheel loop), `run_page_graphics` 26/26,
`run_boot_arm`, `run_changed_marks` 7/7, `run_wb_row` 12/12, `run_mono_filter`, `run_rgb_row`, `run_colour_mix`,
`run_sharpness`, `run_bw_tint`. Test cards that read the CPU's frames carry `GPU.TXT` 0 (OM-Emu does not draw the
GPU background). The camera's own drawing is camera-only.

**The re-cut (`CADUCEUS.BIN` `c275b79b…`: Hold OK to the look, the RGB-row mark) was checked only with targeted OM-Emu sessions** (owner's choice:
the runners wait for the next round). Look 1 (WB A3 / M2, Contrast −1, Sharpness +1, Shading +2): the grid changed to
A2 / M1 and held → A3 / M2 (dev14 before: 0 / 0); Contrast, Sharpness and Shading each changed and held → the look's
value, the slider redrawn, the next dial turn steps from it; a slot without a look → 0; the carousel's whole-profile
reset still gives the look; on the RGB row with nothing changed no "*" (before: tone row and profile), a real RGB
or tone change still marks its row and the profile. The runner results above are from the first dev14 card file (`2e4fe465…`).

## Camera checks wanted

- Hold OK in the WB grid, and on Shading / Sharpness / Contrast, on a slot with a look: back to the look's values.

0. With no `GPU.TXT` on the card: the GPU drawings (wheel, curves, Mix, Split toning, the film roll) appear as
   with dev13's `GPU.TXT` 2. Then put a `GPU.TXT` holding `0` on the card, switch off and on: no GPU drawings.
1. Picture Mode › Color Profile 1: the grey cassette with "No look" / "[INFO] Load look". Press INFO: the title and
   the roll change to look 1, the rows take its values. INFO again: look 2. The trash button: nothing.
2. Where the roll sits: it should be to the right of the empty area, above the title, clear of "Reset OK Hold".
3. Down to the colour wheel and back up: the roll comes back without a flash. Along the strip to a stock mode: it goes.
4. Everything in dev12's checks (marks, whole-profile reset, WB grid return) still as before.
