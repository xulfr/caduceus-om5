# Caduceus v0.3.0-dev1: OM-3 parity test candidate (NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. **A test candidate, not a release.** Nothing added since
v0.2.0-alpha1 (`c3bc45c`, the last build the owner reported working) has run on a camera; all of it is checked in
OM-Emu only. The installer keeps its experimental warning and asks you to type `UNTESTED`.

Built from branch `claude/cool-cray-xzbn1p`. `check.py full` passed (Python tests, strict build, emulator suite, build
audit), and so did the dedicated OM-Emu runners. `run_ui_activity`'s `idle` case fails, as it does on `main`.

## What is new since v0.2.0-alpha1

- **Start-up:** the looks arm in the background soon after power-on, no half-press needed (`FastEndCb` task). OK held
  at switch-on skips it. [Note](../../research/OM5II-BACKGROUND-ARM-2026-11-27.md)
- **Card block:** the Picture Mode graphics are loaded from `OM5MOD/CADUCEUS.BIN`, made for exactly this build. Without
  it the pages show their labels and values but not the graphics.
- **Colour wheel (OM-3 v0.41):** keys as the OM-3; H / S / L bar under the wheel; "Sat. All".
- **Tone row:** all five values (Bl Sh Mid Hi Wh) in the top line; Hold OK returns a look slot to its look.
- **Split toning row:** Shadows, Balance, Highlights; strength 0–10; Tone Balance.
- **New rows:** RGB curves, Color Mix, Sharpness −5..+2 on Color Profiles, WB Compensation (OM's grid, with a preview).
- **"*" changed marks** on our pages (missing while OM paints the mode and slider rows, as decided).
- **GPU probe g1:** the colour wheel and tone curve drawn by the camera's graphics engine, as OMKit does, **only with
  a file `OM5MOD/GPU.ON` on the card** (see below). [Note and checklist](../../research/OM5II-GPU-PROBE-G1-2026-11-29.md)

## Files and checksums

Run `python patch.py --release v0.3.0-dev1` (it needs OM's firmware 1.1, which it checks or downloads). Copy
`DCOLYMP` and `OM5MOD` to the top of the card. **Before flashing, check the SHA-256 of the files on the card:**

| File on the card | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` | `14bc604111f142c81c3969e49922dfbc01daa9f28854fa29a56e94de1686cbef` |
| `OM5MOD/CADUCEUS.BIN` | `7b3d2588b7cf0af22340b7581694ba15140ff26f1882a307ab0065594676707a` |
| `OM5MOD/LOOKS.BIN` | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

## Test in stages

1. **Without `GPU.ON`.** Start-up with and without the card, a few power cycles, sleep and wake. Record each start
   (normal, slow, black screen, restart) and whether a half-press was needed for the looks. Then walk the Picture Mode
   column on Color Profile 1: the wheel (keys, H / S / L bar, INFO), Split toning, the tone row (all five values),
   RGB curves, Color Mix, Sharpness, WB Compensation. Take a picture with a few changes and one without.
2. **`GPU.ON` containing `1`** (a text file with the single character 1, in `OM5MOD`). Open the wheel row and
   **photograph the screen**: the GPU wheel should appear under today's wheel, with a white edge, a centre cross and
   coloured corners (red top left, green top right, blue bottom left, yellow bottom right). Turn the dials and INFO.
   Move to Split toning: the GPU drawing must go. Do the same on the tone row (photo), then RGB curves, Mix and WB:
   no GPU drawing there. Leave by MENU and a half-press several times. Check stock Color Creator still shows its
   own ring.
3. **`GPU.ON` containing `2`**: the GPU wheel and curve alone. It may not line up with the labels yet; that is what
   the photo in step 2 is for.

If anything freezes or restarts: note the step and whether `GPU.ON` was there, power-cycle, and if needed flash
`restore/DCOLYMP/E1489999.BIN` to go back to OM's 1.1. Removing `GPU.ON` turns the GPU path off completely.
