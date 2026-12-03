# Caduceus v0.3.0-alpha1

For the OM-5 Mark II (E148), stock firmware 1.1. **The same firmware package and card files as
[v0.3.0-dev14](../v0.3.0-dev14/README.md)**, made the installer's default release once the owner has checked dev14 on
the camera. When this was prepared (3 December 2026), it had been checked only in OM-Emu; the camera result is
recorded with the merge.

New since v0.2.0-alpha1, in Color Profile 1–3's Picture Mode:

- **Looks on the carousel:** with `OM5MOD/LOOKS.BIN`, the Color Profile carousel shows the slot's look as a film roll
  (a cassette in the look's colour with its number, the film with the look's name, "[INFO] Next look"). **INFO**
  steps to the next look; an empty slot shows "No look" and "[INFO] Load look".
- The colour wheel, Split toning, the tone and RGB curves and Color Mix are drawn by the camera's graphics engine.
  This is on by default; `OM5MOD/GPU.TXT` is only for debugging (`0` for the CPU drawings, `1` for the diagnostic
  view). Delete a `GPU.TXT` left from an earlier build.
- RGB curves and Color Mix rows, graphic icons for Split toning, RGB curves and Color Mix, and titles on the pages
  ("Tone Curve", "RGB Curves", "Color Mix", "WB Compensation").
- The WB row shows OM's own WB grid; OK or a dial opens OM's grid editor and MENU returns to the WB row.
- "*" on every changed row, OM's own rows included; "Reset OK Hold" on the Picture Mode carousel when anything is
  changed, and holding OK there resets the whole profile to its look (or to 0).

From the code (not checked on the camera): the card files are read once, about a second after the live view starts; after that the card can be removed without
losing the looks or the drawings until the camera is switched off (as always, not while a picture is being written).

## Install

Download the tagged source archive and run `python patch.py` (this release is the default) or
`python patch.py --release v0.3.0-alpha1`. Copy `DCOLYMP` and `OM5MOD` to the card and keep `restore`.

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `bebe56515d6b87b2aa430b8551f6d2ca0db682c015ccafce54a49391b8dcf7a7` |
| `OM5MOD/CADUCEUS.BIN` | `2e4fe4652570a9e5fdd8547447395ef1bec93be567b368817feea075802bfe8a` |
| `OM5MOD/GPU.TXT` | **none** (delete an old one) |
| `OM5MOD/LOOKS.BIN` | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

Verify the SHA-256 of **DCOLYMP/E1489999.BIN on the card** before flashing.
