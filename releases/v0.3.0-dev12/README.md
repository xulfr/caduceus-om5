# Caduceus v0.3.0-dev12: row titles, OM's WB grid, the WB return, "*" marks, whole-profile reset (NOT a release, NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. **A new firmware package** (`8e02e5d5…ebed`): flash
`DCOLYMP/E1489999.BIN` as usual, and replace `OM5MOD/CADUCEUS.BIN` too (the old one does not fit this firmware).

## What changed since dev11

1. **Titles on the pages whose icons say nothing:** "Tone Curve", "RGB Curves", "Color Mix" and "WB Compensation".
   The colour wheel page keeps its Hue / Saturation / Lightness label.
2. **The WB row shows OM's own WB grid** (the same pictures and position as OM's grid editor), not our drawing, so
   going from the row to the editor no longer jumps. The target follows the shift.
3. **MENU in the WB grid editor returns to the WB row**, not to the Picture Mode carousel.
4. **"*" marks are consistent:** they now show on OM's own rows (Shading, Sharpness, Contrast) as well as ours, and
   an unchanged Color Mix row no longer shows one when only WB is shifted.
5. **"Reset OK Hold" on the carousel for any changed row**, and holding OK there resets the whole profile: the wheel
   (Hue, Saturation, Lightness), Split toning, the tone curve and Black / White, RGB curves, Color Mix, Shading,
   Sharpness, Contrast and the current WB mode's shift, each to its look's value or 0.

Flash room for this came from moving the wheel page's title text into `CADUCEUS.BIN`. Without the card file the
wheel page has no title, there are no marks on OM's pages and the carousel check is OM's own.

Known: after MENU from the grid editor, the GPU is not asked to draw until the focus moves (the CPU draws the grid,
so nothing should look different).

## Files and checksums

`python patch.py --release v0.3.0-dev12` (OM's firmware 1.1 is checked or downloaded). Check the SHA-256 of the files
on the card:

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `8e02e5d59ea282c0e61b62d5ea94691cf526a850bf2428e9370527699825ebed` |
| `OM5MOD/CADUCEUS.BIN` | `2fd395042fd7aea60c8e2e6ed755f92f38872a70e6e5ddb080663fa7b5e6cd8a` |
| `OM5MOD/GPU.TXT` | one character: `2` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

## Checks (OM-Emu only)

- `check.py full` passed (2026-12-03): 75 Python tests (3 skipped), the strict build (the same package,
  `8e02e5d5…ebed`), the emulator suite, the build audit.
- `run_wb_row` 4/4 + the earlier cases, `run_changed_marks` 7/7 (new: `om-page`, `carousel`), `run_gpu_wheel` 58/58
  (WB cases now use the blank mode and OM's pictures). Note:
  [research/OM5II-DEV12-PROFILE-UI-2026-12-02.md](../../research/OM5II-DEV12-PROFILE-UI-2026-12-02.md).
- OM-Emu does not model OM's own reset on the carousel, so how OM behaves after ours is unknown.

## Camera checks wanted

- Change a few rows (e.g. RGB, Shading, WB) in a Color Profile: "*" on each changed row, and "Reset OK Hold" on
  the carousel. Hold OK: every row back to ±0 / the look, no marks, and nothing odd from OM's own reset afterwards.
- The titles fit and read correctly on all four pages.
- WB row → OK → the grid editor: the grid does not jump. Change the shift, press MENU: back on the WB row with the
  new target position.
- The wheel, Split toning, curves and Mix pages look as in dev11.
