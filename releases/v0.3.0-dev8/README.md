# Caduceus v0.3.0-dev8: colour cells in the H / S / L strip and a Split toning strip (NOT a release)

Same firmware as v0.3.0-dev1 to dev7: the package SHA-256 is unchanged
(`14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef`), so **a camera running dev1..dev7 needs no
reflash**: replace `OM5MOD/CADUCEUS.BIN` on the card with this one and switch the camera off and on.

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `b0da637de15fc37ed52b182318b9b0750a910867e4e53c1a4447337827da5b89` |
| `OM5MOD/GPU.TXT` | one character: `1` (GPU under the CPU drawing, with calibration marks) or `2` (GPU alone) |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev1) | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |

New since dev7 (card block only, CPU drawing on the OSD; OM-Emu only, **not camera-tested**; works with or without
`GPU.TXT`):

- **H / S / L strip** under the colour wheel: each value's grey slider is now a row of 15 small colour cells, as the
  OM-3's gradient bars: Hue from two colours back to two colours on, Saturation grey into the colour, Lightness dark
  through the colour to white. The value is marked by white ticks above and below its cell.
- **Split toning strip** (new): "S n" (Shadow strength, cells grey into the tint colour), "B±n" (Tone Balance, the
  Shadow colour on the left, the Highlight colour on the right), "H n" (Highlight strength); the field INFO is on is
  framed.
- The OSD has a 128-colour palette with no smooth ramps, so these are cells, not gradients
  ([note](../../research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md)).

Photo questions: do the cell colours look as in OM-Emu (the camera's palette)? Does +Hue lean the right way (toward
the next colour clockwise)?

Emulator checks (2026-11-29, OM-Emu `bdb3347`): `run_page_graphics` 26/26 (the bar checks now read the cells and
ticks; `split-strip` checks the Split toning strip and its frame on all three pages).
