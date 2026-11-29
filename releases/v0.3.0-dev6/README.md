# Caduceus v0.3.0-dev6: RGB curves and Color Mix drawn by the GPU, with the diagnostic line (NOT a release)

Same firmware as v0.3.0-dev1 to dev5: the package SHA-256 is unchanged
(`14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef`), so **a camera running dev1..dev5 needs no
reflash**: replace `OM5MOD/CADUCEUS.BIN` on the card with this one and switch the camera off and on.

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `f82f7d69021cbc67c9a6a3da528d034e0bef17138f6529c6c2e561cabfbf4b36` |
| `OM5MOD/GPU.TXT` | one character: `1` (GPU under the CPU drawing, with calibration marks) or `2` (GPU alone) |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev1) | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |

New since dev5 (card block only; OM-Emu and a software OpenVG bench, **not camera-tested**):

- **RGB curves row:** the selected channel's curve drawn by the GPU in its colour (red, green, blue) on the tone
  curve's grid, as the OM-3. The CPU page's own five points give the shape.
- **Color Mix row:** the OM-3's picture: a circle (strength 0) and, for red, green and blue, a spoke to a handle. The
  handle turns with the colour's hue (5° a step) and moves out or in with its strength (5 px a step). The selected
  colour's handle is large and white.
- With `GPU.TXT` = `2` the CPU drawing of these two rows is not drawn (the GPU's alone).

Status line (`m`): `01` / `02` the wheel, `03` / `04` the tone or RGB curve, `05` / `06` Color Mix (with `GPU.TXT`
1 / 2), `00` off. The other fields are as in [dev5](../v0.3.0-dev5/README.md).

Emulator checks (2026-11-29, OM-Emu `bdb3347`): `run_gpu_wheel` 41/41 (new: RGB red and green, Mix red and green, the
drawing ending after Color Mix), `run_rgb_row`, `run_colour_mix`, `run_page_graphics` 26/26, `run_wb_row`.
