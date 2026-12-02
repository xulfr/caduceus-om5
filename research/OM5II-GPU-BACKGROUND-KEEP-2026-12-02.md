# The Color Creator background on the slider rows, and the dev10 flash (2026-12-02)

**OM-Emu (`xulfr/om-emu` `bdb3347`, node 24) and static reading of E148 1.1. Not camera-tested.** Follows
[GPU parity dev6..dev9](OM5II-GPU-PARITY-DEV6-9-2026-11-29.md) and [the GPU probe](OM5II-GPU-PROBE-G1-2026-11-29.md).

## Camera report (owner, 2026-12-02, dev9 and dev10)

- Both boot and work. All the GPU drawings are there.
- dev10 (`70f754df…15c6`, `GPU.TXT` 1): **the screen flashes briefly moving down from Color Mix to Shading, and up
  from WB to Contrast**; not up from Shading to Color Mix nor down from Contrast to WB.
- The GPU and CPU drawings overlapped on several rows: `GPU.TXT` 1 is the diagnostic mode (GPU under the CPU
  drawings). The status line showed in every mode.
- Raising the EVF to the eye on the Color Profile pages dropped Picture Mode back to the shooting screen. Whether
  stock does the same is not known (see the last section).

## Findings (OM-Emu)

1. **The flash matches the background's end.** Per move, the GUI's background start (API `0x10308`, sites
   `0x608deb47 / 68 / 95`, then START `0x6030f09a`) and end (`0x10309`, sites `0x608de7c7 / e8 / 815`,
   `0x608ab2e2`) were counted. Every move from a GPU row (items 5374 / 5375 with our bytes) to a row without
   (Shading / Sharpness / Contrast, the mode row) ends it; every move the other way starts it. The flashing moves
   are exactly ends; the moves without a flash are starts.
2. **How the GUI decides.** The Picture Mode item dispatcher (`0x60e49c00..0x60e49ec0`) clears the panel's background
   block (panel + 4278, 14 bytes; `memset` `0x47001154` at `0x60e49c87`) and the other published blocks, runs the row's
   item handler (`jmp (a1)` at `0x60e49e03`, table `0x611b79a8`), then publishes them through `0x60d42f31` (d0 id,
   d1 size, a0 bytes, a1 flag): 277 = panel + 16 (252 bytes, holds + 17), 257 = + 268, 254 = + 1080, 255 = + 4248,
   278 = + 4278 (14). The GUI ends the background when 278 is published clear. The firmware never reads the block
   by load (OM-Emu watchpoints see only our stores; the copies are the emulator's native `memset` / `memcpy`).
3. **Too late in `pages_hook`.** The bytes written there (after the publish) start the background only at the next
   dispatch. Publishing 278 / 277 again from `pages_hook` gives an end and then a new start on each such move (worse).
4. **The slider rows' handler already reaches the card block.** Items 5376 / 7 / 8 share the stub `0x60e49e16` →
   `0x60e4a94a`; its knob code passes our `sharp_knob_hook` (`0x60e4aa91` → card block `sharp_knob_b`) on all three
   rows, inside the window above. **dev11** calls `gpu_keep` there: with the probe on, a Color Profile and the
   focused row (list index, as `wb_on_row`) one of 6..8, it writes the background bytes and publishes the blank mode
   (11 / 12: the renderer clears the surface and swaps). OM-Emu: one START on reaching the wheel, no end until MENU.
5. **The mode row has no hook** (item 111, stub `0x60e49e05` → `0x60e4a60d`; none of our code runs in the window).
   The background still ends there and starts again (wheel up to it, WB down to it). A trampoline on its item-table
   word needs about 20 bytes of flash reachable before arming; sections 2, 5, 6, 7 and 8 have 0..7 bytes left.
6. **Flash room snapshot (this build):** `.ext2` 1 byte, `.ext2b` / `.ext2c` 0, `.ext2d` 4, `.ext5` 2, `.ext6` 7,
   `.ext7` 0, `.ext8` 6 (sections 3, 9, 10 are armed-only).

## The status line and the default

`gpu_status` (wheel page) now returns at once unless `GPU.TXT` is `1` (magic, `SH_WANT` 1) or `gpu_init` recorded a
fingerprint failure (step `0x1n`). Releases can set the switch: `tools/mkrelease.py --gpu=2` stores
`gpu_switch` in `patch.json` and `patch.py` writes `OM5MOD/GPU.TXT`. Without the file the GPU path stays off (the
CPU drawings), as before, so the emulator runners that read OSD frames are unchanged.

## Tests

`tests/run_gpu_wheel.py` 60/60: `mix-leave-kept` (Color Mix to Shading: no end, mode 11), `wb-up-kept` (down to WB and
up to Contrast: one START, mode 12), `blank-bench` (the renderer on mode 12: one swap, an empty surface),
`mode-row-ends` (still ends on the mode row), `status1` / `status2` (`gs_show` reached with `GPU.TXT` 1 only).

## The EVF switch (open)

`tools/dev/sess.mjs` gained `eye:1` / `eye:0` (OM-Emu's live display switch). On the Color Profile column, stock and
our build (with and without the GPU switch) both stay in Picture Mode (`0x418`) after `eye:1`, and OM-Emu then stops
(`OlyQeWr to the DISPLAY queue ... not the asynchronous request S-DISPQ stands in for`): the switch is not modelled
far enough to answer. OM-Emu's switch notes that "the camera application ends and re-enters the screen itself". A
camera comparison is needed: the same move with `GPU.TXT` removed, and on stock 1.1 (or another Picture Mode).
