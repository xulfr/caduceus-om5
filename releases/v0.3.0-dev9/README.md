# Caduceus v0.3.0-dev9: the WB Compensation grid drawn by the GPU (NOT a release)

Same firmware as v0.3.0-dev1 to dev8: the package SHA-256 is unchanged
(`14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef`), so **a camera running dev1..dev8 needs no
reflash**: replace `OM5MOD/CADUCEUS.BIN` on the card with this one and switch the camera off and on.

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `d0bdf8225b67095e9ff2f0baefe835f2c76ec2a2c9400c384e0b35e1ac92d50c` |
| `OM5MOD/GPU.TXT` | one character: `1` (GPU under the CPU drawing, with calibration marks) or `2` (GPU alone) |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev1) | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |

New since dev8 (card block only; OM-Emu and the software OpenVG bench, **not camera-tested**):

- **WB Compensation row on the GPU**, as OM's WB grid editor: 15 x 15 cells shading from grey in the middle to green
  (G, up), magenta (M, down), blue (B, left) and amber (A, right), the centre cross, the current WB mode's shift
  framed in white with a white dot, and G / M / B / A at the edges. It is the last GPU-less row of the Color Profile
  column (the others: wheel, Split toning, tone, RGB, Mix).
- With `GPU.TXT` = `2` the CPU preview draws only its "B1 G2" text (the GPU draws the grid).
- Everything from dev6..dev8 is included (RGB / Mix / Split toning on the GPU, the colour-cell strips).

Status line (`m`): as dev7, plus `09` / `10` WB Compensation.

Emulator checks (2026-11-29, OM-Emu `bdb3347`): `run_gpu_wheel` 55/55 (new: the WB row with marks / alone: the
published shift, the CPU grid drawn / skipped, the bench picture), `run_wb_row` 12/12.
