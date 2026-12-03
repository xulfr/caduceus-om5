# Caduceus v0.3.0-dev11: the clean GPU page and no flash on the slider rows (NOT a release, NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. **Same firmware package as dev10** (`70f754df…15c6`), so a camera
running dev10 needs **no reflash**: copy this release's `OM5MOD/CADUCEUS.BIN` and `OM5MOD/GPU.TXT` to the card
(replacing the old ones) and switch the camera off and on.

## What changed since dev10 (card files only)

1. **The GPU drawings alone by default.** The release now writes `OM5MOD/GPU.TXT` = `2`: the GPU draws the wheel,
   Split toning, tone / RGB curves, Color Mix and the WB grid, and the CPU skips its own copy of each (dev10's zip
   had `1`, the diagnostic mode: the GPU under the CPU drawings, with calibration marks, hence the overlap).
2. **No status line in normal use.** The debug numbers at the top of the wheel page (`i.. M.. m.. o.. r.. d.. f..`)
   now show only with `GPU.TXT` = `1`, or when the firmware check of the GPU entries fails.
3. **No flash when the focus moves from a GPU row to Shading, Sharpness or Contrast** (dev10, camera: Color Mix
   down to Shading, WB up to Contrast). Those moves made OM's GUI end the Color Creator background the GPU drawings
   use; it now stays on there with an empty surface. OM-Emu: one start on entering the wheel row, then no end until
   Picture Mode closes. **Still expected to flash:** between the Picture Mode (top) row and a GPU row (the wheel row
   up to the mode row, WB down to the mode row): that row's item handler has no hook, and adding one needs flash
   room this firmware no longer has.

To get the old diagnostic view back, put `1` in `OM5MOD/GPU.TXT`; to turn the GPU drawings off (the CPU drawings
only), delete `OM5MOD/GPU.TXT`.

## Files and checksums

`python patch.py --release v0.3.0-dev11` (OM's firmware 1.1 is checked or downloaded). Check the SHA-256 of the files
on the card:

| File on the card | SHA-256 |
|---|---|
| `OM5MOD/CADUCEUS.BIN` | `ddc613f60bc1847c080e1e7801b882b0e80e747122b606688eefb37a52ffb556` |
| `OM5MOD/GPU.TXT` | one character: `2` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `DCOLYMP/E1489999.BIN` (only for a fresh flash; as dev10) | `70f754df38c68708b011e0ee4fe9dd92bb4df35b0e06e0a127b4ff33554615c6` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

## Checks (OM-Emu only)

- `check.py full` passed (2026-12-02): 75 Python tests (3 skipped: two need the OM-3 checkout, one E144 paths), strict
  build, the emulator suite, the build audit.
- `run_gpu_wheel` 60/60 (new: `mix-leave-kept`, `wb-up-kept`, `blank-bench`, `mode-row-ends`, `status1`,
  `status2`). Note: [research/OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md](../../research/OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md).
- `tools/mkgpuwheel.py --check`: the committed `gpu_wheel.s` is GCC 13.3.0's output of the C (the compiler also
  reproduced dev10's file unchanged before the edit).

## Camera checks wanted

- Move down from Color Mix to Shading and up from WB to Contrast: no flash.
- Up from the wheel row to the Picture Mode row, and WB down to it: say whether it flashes (expected, see above).
- Shading, Sharpness and Contrast pages look as in dev10 (nothing drawn over them).
- No status line on the wheel page; with `GPU.TXT` = `1` it comes back.
