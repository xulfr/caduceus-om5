# Caduceus v0.3.0-alpha1

For the OM-5 Mark II (E148), stock firmware 1.1. **The same firmware package and card files as
[v0.3.0-dev12](../v0.3.0-dev12/README.md)**, made the installer's default release once the owner has checked dev12 on
the camera. When this was prepared (3 December 2026), it had been checked only in OM-Emu; the camera result is
recorded with the merge.

New since v0.2.0-alpha1, in Color Profile 1–3's Picture Mode:

- The colour wheel, Split toning, the tone and RGB curves and Color Mix are drawn by the camera's graphics engine
  (`OM5MOD/GPU.TXT` = `2`; delete it for the CPU drawings, or write `1` for the diagnostic view).
- RGB curves and Color Mix rows, graphic icons for Split toning, RGB curves and Color Mix, and titles on the pages
  ("Tone Curve", "RGB Curves", "Color Mix", "WB Compensation").
- The WB row shows OM's own WB grid; OK or a dial opens OM's grid editor and MENU returns to the WB row.
- "*" on every changed row, OM's own rows included; "Reset OK Hold" on the Picture Mode carousel when anything is
  changed, and holding OK there resets the whole profile to its look (or to 0).

Known: the screen can flash once when moving between the Picture Mode carousel and a graphics-engine row.

## Install

Download the tagged source archive and run `python patch.py` (this release is the default) or
`python patch.py --release v0.3.0-alpha1`. Copy `DCOLYMP` and `OM5MOD` to the card and keep `restore`.

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `8e02e5d59ea282c0e61b62d5ea94691cf526a850bf2428e9370527699825ebed` |
| `OM5MOD/CADUCEUS.BIN` | `2fd395042fd7aea60c8e2e6ed755f92f38872a70e6e5ddb080663fa7b5e6cd8a` |
| `OM5MOD/GPU.TXT` | one character: `2` |
| `OM5MOD/LOOKS.BIN` | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

Verify the SHA-256 of **DCOLYMP/E1489999.BIN on the card** before flashing.
