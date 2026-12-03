# Caduceus v0.3.0-dev13: looks on INFO, a film roll on the carousel (NOT a release, NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. **A new firmware package** (`bebe5651…c7a8`): flash
`DCOLYMP/E1489999.BIN` as usual, and replace `OM5MOD/CADUCEUS.BIN` too (dev12's does not fit this firmware).
Meant to become v0.3.0-alpha1 in place of dev12's copy, once it has been checked on the camera.

## What changed since dev12

1. **INFO steps the look** on the Picture Mode row (Color Profile 1–3, with `LOOKS.BIN`). The trash button no longer
   does anything there (it is OM's own again).
2. **The film roll:** on a Color Profile on the Picture Mode row the graphics engine draws the slot's look as a 35 mm
   cassette in the look's colour, with its number ("1 of 10"), the film pulled out with the look's name on it, and
   **[INFO] Next look** under it. A slot without a look shows a grey cassette, "No look" and **[INFO] Load look**.
   Needs `OM5MOD/GPU.TXT` (written by `patch.py`) and `LOOKS.BIN`; without either the carousel is as in dev12.
3. With looks loaded, coming back up from the colour wheel to the carousel should no longer flash (the graphics
   engine's background stays on there).

## Files and checksums

`python patch.py --release v0.3.0-dev13` (OM's firmware 1.1 is checked or downloaded). Check the SHA-256 of the files
on the card:

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `bebe56515d6b87b2aa430b8551f6d2ca0db682c015ccafce54a49391b8dcf7a7` |
| `OM5MOD/CADUCEUS.BIN` | `66c075488404380902a2ab9bde1382df4386bf697f1a210d76a9b25a5d971d1d` |
| `OM5MOD/GPU.TXT` | one character: `2` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

## Checks (OM-Emu only)

`check.py full` passed (2026-12-03): the Python tests, the strict build (this package), the emulator suite, the
build audit. See [research/OM5II-DEV13-FILM-ROLL-2026-12-03.md](../../research/OM5II-DEV13-FILM-ROLL-2026-12-03.md).
`run_gpu_wheel` 64/64 (six new film-roll cases; the picture is the card block's own code drawing through an
OpenVG stand-in), `run_emulator` 21/21 (looks on INFO, `trash-inert`, `unarmed-info`). The camera's own drawing,
the roll's place on the screen and the flash are camera-only.

## Camera checks wanted

1. Picture Mode › Color Profile 1: the grey cassette with "No look" / "[INFO] Load look". Press INFO: the title and
   the roll change to look 1, the rows take its values. INFO again: look 2. The trash button: nothing.
2. Where the roll sits: it should be to the right of the empty area, above the title, clear of "Reset OK Hold".
3. Down to the colour wheel and back up: the roll comes back without a flash. Along the strip to a stock mode: it goes.
4. Everything in dev12's checks (marks, whole-profile reset, WB grid return) still as before.
