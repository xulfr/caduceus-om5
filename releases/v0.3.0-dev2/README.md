# Caduceus v0.3.0-dev2: v0.3.0-dev1 with a GPU diagnostic line (NOT a release)

Same firmware as v0.3.0-dev1: the package SHA-256 is unchanged
(`14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef`), so **a camera running dev1 needs no reflash**:
replace `OM5MOD/CADUCEUS.BIN` on the card with this one and switch the camera off and on.

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `26fae3d733b93f64877215a6eecf1760b75755c05d51d6cbce36a6216aaa3de1` |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev1) | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |

On the camera, dev1's stage 1 worked, but with `GPU.ON` present the GPU drawing never switched on
([report](../../research/OM5II-V030DEV1-CAMERA-2026-11-29.md)). This block prints one line at the top of the colour
wheel page, always, for example `i30 M01 m01 o05 r03 d03 f00`. Two hex digits each:

| Field | Meaning |
|---|---|
| `i` | how far the start-up check got this power-on: `--` it never ran; `01` it started but did not finish; `1n` firmware fingerprint n differed (n = 1..16); `20` `OM5MOD/GPU.ON` could not be opened; `30` done, probe on |
| `M` | `01`: the probe's flag is set; `00`: not |
| `m` | the mode now: `01` / `02` on the wheel row with `GPU.ON` 1 / 2, `00` off |
| `o` | drawing orders the page has given since start-up |
| `r` | calls of the Color Creator renderer on the second processor |
| `d` | frames our renderer drew |
| `f` | frames it handed back to OM's code |

With `GPU.ON` on the card, switch on, open the wheel row, turn the dial a few steps, and photograph the line.
