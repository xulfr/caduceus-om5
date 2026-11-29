# v0.3.0-dev1 on the owner's camera (2026-11-29)

**Camera report, owner.** OM-5 Mark II (E148), stock firmware 1.1. Candidate v0.3.0-dev1
([release folder](../releases/v0.3.0-dev1/README.md)): package SHA-256 `14bc6041…cbef`, `CADUCEUS.BIN` `7b3d2588…707a`,
built in the session and sent to the owner as the card zip. Whether the SHA-256 of the file on the card was checked
before flashing was not reported.

## Stage 1, without `GPU.ON`: success

- Owner: "Stage 1 success. No boot loop." The number of starts was not reported.
- Photos (Color Profile 1, live view behind the page):
  - **RGB curves row**: the "Red" channel's straight curve in the box with the quarter grid; the top line
    `Bl ±0 Sh ±0 Mid ±0 Hi ±0 Wh ±0`; the "Bl/Wh INFO" hint; "*" on the profile ("1*") and on Split Tone.
  - **Colour wheel row (Saturation)**: the 12 colour blocks on their spokes, the selected Orange block with its white
    edge; the H / S / L bar `H+1  S 0  L 0` with S framed; "Color" with the selected colour's swatch; "Vivid ±0";
    the "H/S/L INFO" hint; "*" on 1, Split Tone and the tone row.
- So on the camera: the background arming, the card block and the parity pages draw as in OM-Emu.

## Stage 2, `GPU.ON` = `1`: nothing seen (open)

- Owner: dropped the stage 2 file in, "can't see what you're suggesting I should see". The wheel photo shows the
  CPU wheel only: no GPU wheel, edge, cross or coloured corners.
- Not yet known: whether the file was at `OM5MOD/GPU.ON` (the zip has an outer `switch-1` folder) and whether the
  camera was switched off and on after copying it (the file is read once, when the block is loaded after power-on).
- If both were right, the cause cannot be told from outside: the switch not read or a fingerprint failing (no
  magic), the GUI not ordering the drawing on the camera, CPU 1 not reaching `gv_c3d`, the renderer failing, or the
  picture drawn but hidden. Next: a build that prints the shared block's counters on the wheel page.
- Nothing froze or restarted with the file present (as far as reported).

## v0.3.0-dev2 (diagnostic card block, same firmware): `i20 M00 mff off rff dff fff`

- Owner, with `GPU.ON` in `OM5MOD` next to `CADUCEUS.BIN` and `LOOKS.BIN`, after restarts: the line reads
  `i20 M00 mff off rff dff fff`.
- `i20`: `gpu_init` ran (block accepted, all 16 fingerprints matched) and **`fopen("C:\OM5MOD\GPU.ON", "rb")`
  returned 0**. `M00`: no magic (cleared at `FastEndCb`, never set). The other fields are the shared block's
  untouched words: the DRAM gap reads `ff` there on this camera.
- The same `fopen` opens `CADUCEUS.BIN` and `LOOKS.BIN` from the same folder. The difference: `GPU.ON` has a
  two-letter extension. In OM-Emu the card files are written by the firmware's own `fopen` ("wb"), so a firmware
  quirk with such names would read back whatever it wrote; a file written by a computer would expose it. Hypothesis,
  not confirmed.
- **v0.3.0-dev3** (card block only, `d3ef4125…7d6d`): looks for `OM5MOD/GPU.TXT` first, then `GPU.ON`; the line's
  `i` reads `30` / `31` for which one opened. OM-Emu: 26/26 in `run_gpu_wheel` (`GPU.TXT` for mode 1, `GPU.ON` for
  mode 2, none for off).
