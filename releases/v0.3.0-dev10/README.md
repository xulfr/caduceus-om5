# Caduceus v0.3.0-dev10: graphic column icons (a REFLASH; NOT a release, NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. **This one changes the firmware package** (resources only), so it
needs a flash, unlike dev2..dev9. The main program image is byte-identical to dev1..dev9's, so the card block is
dev9's (same `CADUCEUS.BIN`), and dev9's GPU drawings and strips come with it.

New in the package: the Picture Mode column's **Split toning, RGB curves and Color Mix rows show graphic icons**
(OM-3 style) instead of the text icons ("Split / Tone", "RGB", "Color Mix"): a 12-gon with a tint point, a curve in a
box, and a circle with three spokes. Drawn in OM's own icon style (white, anti-aliased, dark outline;
`tools/mkcolicons.py`). The wheel row keeps OM's "Color / Vivid" (it also shows the value). The new pictures take the
old ones' places at the same packed size, so no other picture moves.

## Files and checksums

Run `python patch.py --release v0.3.0-dev10` (it needs OM's firmware 1.1, which it checks or downloads). Copy
`DCOLYMP` and `OM5MOD` to the top of the card. **Before flashing, check the SHA-256 of the files on the card:**

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `70f754df38c68708b011e0ee4fe9dd92bb4df35b0e06e0a127b4ff33554615c6` |
| `OM5MOD/CADUCEUS.BIN` (as dev9) | `d0bdf8225b67095e9ff2f0baefe835f2c76ec2a2c9400c384e0b35e1ac92d50c` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `OM5MOD/GPU.TXT` | optional: `1` or `2`, as before |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

## Checks (OM-Emu only)

- `patch.py --release v0.3.0-dev10` reproduces the package and card files above (2026-11-29).
- Strict build: the main program image is byte-identical to dev9's build; only the resource component changed.
- OM-Emu (`bdb3347`): the three icons show in the column; `run_page_graphics` 26/26 (its Split toning icon check
  included), `run_profile_icons` passed; `tests/test_col_icons.py` passes.
- `check.py full` passed (2026-11-30): 75 Python tests (3 skipped: two need the OM-3 checkout, one E144 paths),
  strict build, the emulator suite, the build audit.
