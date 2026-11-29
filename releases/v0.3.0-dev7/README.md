# Caduceus v0.3.0-dev7: Split toning drawn by the GPU, OM-3 style (NOT a release)

Same firmware as v0.3.0-dev1 to dev6: the package SHA-256 is unchanged
(`14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef`), so **a camera running dev1..dev6 needs no
reflash**: replace `OM5MOD/CADUCEUS.BIN` on the card with this one and switch the camera off and on.

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `d2543ade8d16f971841caeb5609f585c3a382a2fb8581ef4e05ced3253730082` |
| `OM5MOD/GPU.TXT` | one character: `1` (GPU under the CPU drawing, with calibration marks) or `2` (GPU alone) |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev1) | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |

New since dev6 (card block only; OM-Emu and a software OpenVG bench, **not camera-tested**):

- **Split toning row on the GPU**, as the OM-3: the 12-gon of the colours, each colour fading to white at the centre
  (8 flat bands a colour: the firmware's paints here are flat), "Color" above and "Tint" below. The page's tint is a
  large point at its colour's angle, its strength 0..10 the distance from the middle (0 in the middle); the other
  tint is a small point; on the Balance page both are medium. On the Shadows / Highlights pages a white wedge outside
  the 12-gon marks the colour under the cursor.
- Before, the GPU drawing switched off on this row (OM's own page showed). Now it stays on from the wheel row through
  Split toning, the tone, RGB and Mix rows.
- With `GPU.TXT` = `2` the CPU spokes are not drawn on the Split toning pages (the GPU's alone).

Status line (`m`): as dev6, plus `07` / `08` Split toning.

Photo questions: does OM's own "Color" label (above the surface) duplicate ours? Is the gradient smooth enough?

Emulator checks (2026-11-29, OM-Emu `bdb3347`): `run_gpu_wheel` 47/47 (new: Split toning published and drawn with
marks / alone, the drawing staying on through Split toning). The CPU pages are unchanged except that mode 8 skips the
spokes; `run_page_graphics` 26/26 passed on dev8, which includes these files.
