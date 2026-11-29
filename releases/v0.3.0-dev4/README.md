# Caduceus v0.3.0-dev4: GPU fixes after the first camera drawing, with the diagnostic line (NOT a release)

Same firmware as v0.3.0-dev1 to dev3: the package SHA-256 is unchanged
(`14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef`), so **a camera running dev1 needs no reflash**:
replace `OM5MOD/CADUCEUS.BIN` on the card with this one and switch the camera off and on.

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `3f28ea506483de54bde7cf228010b7abf8099c839df8514314b4e1b9bbf2fb12` |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev1) | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |

On the camera, dev3 drew the GPU wheel and tone curve
([report](../../research/OM5II-V030DEV1-CAMERA-2026-11-29.md)). This block fixes what that showed: the wheel now draws
coming up from Split toning; Color Creator's own "Color" / "Vivid" labels are hidden while our drawing is on; the
wheel is a little smaller so OM's labels clear it. The switch is still `OM5MOD/GPU.TXT` (`1`: under our wheel and
curve, with the calibration marks; `2`: the GPU drawing alone). The status line stays at the top of the wheel page:

| Field | Meaning |
|---|---|
| `i` | how far the start-up check got this power-on: `--` it never ran; `01` it started but did not finish; `1n` firmware fingerprint n differed (n = 1..16); `20` neither `GPU.TXT` nor `GPU.ON` could be opened; `30` on, from `GPU.TXT`; `31` on, from `GPU.ON` |
| `M` | `01`: the probe's flag is set; `00`: not |
| `m` | the mode now: `01` / `02` on the wheel row with `GPU.ON` 1 / 2, `00` off |
| `o` | drawing orders the page has given since start-up |
| `r` | calls of the Color Creator renderer on the second processor |
| `d` | frames our renderer drew |
| `f` | frames it handed back to OM's code |

Try `1` and then `2`: the wheel row (arriving from above and from Split toning), the tone row, and moving on to RGB curves, Color Mix and WB (no GPU drawing there). Photograph the wheel and tone rows in mode `2`.
