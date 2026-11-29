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

## v0.3.0-dev3 (`GPU.TXT`, same firmware): **the GPU drawing works on the camera**

Owner's photos with `OM5MOD/GPU.TXT` = `1`:

- **Wheel row:** status line `i30 M01 m01 o11 r11 d11 f00`: the switch read from `GPU.TXT` (so the two-letter
  extension was the problem), 17 drawing orders, 17 renderer calls on CPU 1, 17 frames drawn, none failed. The GPU
  wheel shows the published values (Yellow +4, the selected colour's yellow ring and spoke) under the CPU wheel's
  OSD, and follows the dials.
- **Tone row:** the GPU curve with its five points in its box, the calibration corners, next to the CPU curve.
- **Placement** (from the four corner marks): the 256 × 256 surface lands at about **x 420..676, y 112..368** of the
  720 × 480 screen (±6 px): centred vertically, to the right of centre, where OM's own "Color" (above) and "Vivid"
  (below) labels frame it. Not centred as OMKit's docs put it.
- **Problems seen:**
  1. A delay before the drawing appears (not measured).
  2. The wheel drew when arriving from the mode row (down) but **not coming up from Split toning**. OM-Emu: at
     that handler call the axis is still Split toning's (3), so `gpu_item` switched off.
  3. With the background on, OM also shows **Color Creator's own "Color" / "Vivid" dial labels**, over our tone
     page's top line and doubled on the wheel page. OM-Emu (with a local quiet-IMG patch,
     `tools/dev/om-emu-img-quiet.patch`): the direct screen's **child 6** is visible only then.
  4. The 125 px wheel touched OM's labels.
- Nothing froze or restarted (as far as reported).

**v0.3.0-dev4** (card block only, `3f28ea50…fb12`): `gpu_item` decides by the panel's wheel-row byte and reads
Saturation while the axis still lags; `gpu_pages` (from `wb_page`, after OM's layout) hides child 6 with OM's own
`child_get` / `set_visible` while our GPU mode is on; the wheel's frame is 112 px. OM-Emu: `run_gpu_wheel` 29/29
(up from Split toning draws; child 6 hidden while on, as stock without the switch), and frames with the quiet patch
show both pages without Color Creator's labels.

## v0.3.0-dev4 on the camera (owner, partial)

- **Coming up from Split toning:** the wheel draws (fixed).
- **Tone row, mode 1, Shadows +5:** the GPU curve with its five points matches the CPU curve's bend; the top line
  reads `Bl ±0 Sh +5 Mid ±0 Hi ±0 Wh ±0`, without Color Creator's labels (fixed). Our "Reset OK Hold" hint shows.
- **WB row:** the row page shows our CPU preview (no GPU drawing there, as intended); the dial opens OM's grid
  editor. OM's "Test INFO" there took a test picture (a second or two of black screen, then back): stock behaviour.
- Still to report: the wheel row in mode 1, both rows in mode 2, the length of the delay.
- OM-Emu on dev4's block: `run_gpu_wheel` 29/29, page graphics 26/26, WB row 12/12, tone icons 27/27, wheel keys,
  changed marks 5/5, RGB, Mix, Sharpness and boot arm pass.

## v0.3.0-dev4 on the camera (owner, rest)

- **Wheel row, mode 1:** `i30 M01 m01 o03 r03 d03 f00`; the 112 px wheel clears OM's "Color" label.
- **Mode 2:** the wheel row shows the GPU wheel alone on the right between "Color" and "Vivid", the H / S / L bar and
  hint on the left (`i30 M01 m02 o09 r09 d09 f00`); the tone row the GPU curve alone (Sh +6) under the five values.
- **Timing:** "instant" when moving between rows.
- **Picture Mode reopened on the wheel row** (OM remembers the last row; owner expected the profile carousel): no
  GPU drawing until moving up and down. OM-Emu: at that handler call the colour editor (+76) does not exist yet, so
  gpu_item switched off. **v0.3.0-dev5** (card block only, `1b7eb1be…f959`): then the profile's own Saturation
  cells, no colour selected (cursor 254). `run_gpu_wheel` 30/30 (new: reopen-on-wheel).
