# GPU probe g1: the colour wheel and tone curve drawn by the camera's graphics engine (2026-11-29)

**Camera update (v0.3.0-dev3/dev4, same day):** the GPU drawing works on the owner's camera. The switch is now
`OM5MOD/GPU.TXT`: the camera did not open `GPU.ON` written by a computer. The surface lands at about x 420..676,
y 112..368, not centred. Color Creator's own labels (the direct screen's child 6) are hidden while our mode is on, and
the wheel is 112 px. Details: [camera report](OM5II-V030DEV1-CAMERA-2026-11-29.md). The rest of this note describes the
g1 build as first made.

**Built and emulator-checked; NOT camera-tested at first.** OM-Emu runs the GUI on CPU 0 but neither the camera's second CPU
nor its graphics engine. The GUI half below is an OM-Emu result. The picture is from a bench where a software
stand-in answers the OpenVG calls. Where the picture lands on the camera's screen, and whether the camera draws it at
all, are open until the owner's camera test.

This builds the probe planned in [the OMKit GPU editors note](OM5II-OMKIT-GPU-EDITORS-2026-11-28.md), §9. The owner
asked for it on 2026-11-29: "the same graphics that OM-Kit has for the colour wheel". It adds g2's wheel with values
to g1's calibration marks, so a single camera test answers both questions: is the drawing there, and where. The same
day the owner asked for everything in one flash, so the tone curve (g3's half for item 5375) is in it too (§2a).

## 1. What the owner sees, and how to switch it

The probe is off unless the card holds a file `OM5MOD/GPU.ON` next to `CADUCEUS.BIN`. Its first byte picks the mode:

| `GPU.ON` | Wheel page | Use |
|---|---|---|
| absent | today's CPU wheel, exactly | default |
| `1` (or anything but `2`, or empty) | the GPU wheel and calibration marks, **under** today's CPU wheel (the OSD is drawn over the image layer) | first camera look: does it draw, where does the 256 × 256 surface land |
| `2` | the GPU wheel alone: the CPU wheel's spokes are not drawn. The H / S / L bar, the labels, the hint and the "*" marks stay | the look the owner asked for, once mode 1 has shown where it lands |

The tone row follows the same switch: `1` draws the GPU curve with the calibration marks under the CPU curve, `2`
the GPU curve alone (the CPU box, grid and curve are skipped; the top line of five values and the hint stay).

The GPU wheel is OMKit's Color/Vivid drawing. It has a 12-gon frame in the colours (Yellow at the top, clockwise, as
ours), dimmed colour wedges inside, scale rings at −5 / 0 / +5, and the polygon of the 12 values with a dot in each
colour. The selected colour gets a large dot in a yellow ring and its spoke of steps. With all colours selected, the
polygon is outlined in yellow. It shows the active axis, as the CPU wheel does: Saturation, Hue or Lightness, −7..+7.
On the Split toning row the CPU drawing stays.

The calibration marks (mode 1) are the surface's edge (white, 2 px), a cross at its centre, and a 12 × 12 square in
each corner: red top left, green top right, blue bottom left, yellow bottom right. A photo of the screen then shows
the surface's position, size and orientation.

Bench pictures (stand-in, not the camera): `generated/rr/gpu_wheel/on1/bench.png` (mode 1, Yellow +2, Orange
selected) and `on2/bench.png` (mode 2, Lightness, Yellow −1 selected).

## 2. How it works

As in OMKit, the GUI is made to order the **Color Creator** drawing for our colour page, and the Color Creator
renderer on CPU 1 draws our wheel instead of the ring. Unlike OMKit, every hook is static in flash. Nothing is written
into the loaded image at run time (the rule since the 8 November boot loop).

| Part | Where | What |
|---|---|---|
| Item 5374's branch word `0x611b7a6c` (item redraw table `0x611b79a8`) | flash, section 7 | → `gv_item` (`firmware/om5ii/gpu.s`, section 5). It calls OM's handler `0x60e4ac9b` as the stub `0x60e49e31` did, then the card block's `gpu_item` through `cb_find` (none before arming or without the block: the stub exactly), then `jmp 0x60e49e4a` |
| Item 5029's branch word `0x611b7aa4` | flash, section 7 | → `gv_cc`: shared mode word 0, then the stub `0x60e49e1f`, so Color Creator keeps its own ring |
| Color Creator renderer entry `0x60ccf4f7` (C3D_MAIN, CPU 1) | flash, section 7, 7 bytes | `jmp gv_c3d` and two `nop`s. `gv_c3d` reads the shared magic through the uncached view. Without it: the displaced `mov a0,a2; mov 0x60f580a8,a1`, back to `0x60ccf4fe`. With it: `calls` the renderer (`add -32,sp` around it, as OMKit); 1 → `ret [d2,d3,a2,a3],212`, 0 → native |
| `cb_load` (`boot.s`, section 10) | flash | its last store (`CB_STATE` = 1) replaced by `jmp gv_init` (same 5 bytes). `gv_init` makes that store and calls the block's `gpu_init` |
| `bg_start` (`boot.s`, section 2) | flash | clears the shared magic at `FastEndCb`, every power-on, before anything can set it (the DRAM may hold the last power-on's) |
| `gpu_init` (`cardblock/gpu.s`) | card block, CPU 0 | once, when the block is accepted: OMKit's 8-byte fingerprints of the 15 OpenVG / EGL entries and of handler `0x60e4ac9b`; `fopen` `C:\OM5MOD\GPU.ON`; clears the shared block, writes the mode wanted and the renderer's entry, and writes the magic last |
| `gpu_item` | card block, GUI task | with the magic, on the wheel row (`st_split` 0) on a wheel axis (0..2): reads the 12 values as `gfx_wheel` does (`ui_read`, clamped to ±7), the cursor (+122) and the axis. Publishes them under a sequence count, sets the mode, and writes OMKit's background into the panel: + 4278 + 8 = 0, + 9 = 0, + 10 = `0xfff8`, + 12 = 1; + 17 = 1. Otherwise mode 0 and those bytes 0, as OM's handler leaves them |
| `gw_draw` (`cardblock/c/gpu_wheel.c` → `gpu_wheel.s`) | card block, CPU 1 | checks the magic and GUI state `04 18` (`0xa234f838`, uncached), reads the block under its sequence (three tries), checks the surface size (`0x625b475c` / `60`, 256..1024). It draws with the firmware's OpenVG through `cardblock/gpu.s`'s thunks, swaps (`0x60ccf0f8`) and returns 1. On any failure it returns 0, and the native code runs |
| `gfx_wheel` (`cardblock/gfx.s`) | card block | in mode 2, skips its spokes (`gpu_alone`) |

**Shared block** `0xa3710040` (`gpu_sh_u`, `layout.ld`), uncached view only. It sits past the card block's read
(`0xa3700000` + 64 KiB + 1), inside the gap OMKit pattern-tested on the camera (`0xa3470000..0xa3780000`, [card block
note](OM5II-CARD-BLOCK-2026-11-27.md)). Its words: magic, mode, entry, sequence, three words of values (+7 per byte),
cursor | axis << 16, frames drawn, frames failed, renderer calls, the GUI state last seen, the switch's mode, item
calls, drawing orders. The renderer's path data is at `0xa3710100` (`gpu_work_u`, 1,632 bytes).

**CPU-1 rules (OMKit's).** The renderer reads the shared block and its own constant tables only through the uncached
view, and copies the quarter sine table to its stack once a frame. It writes only its stack and the path buffer, uses
no floating point (float parameters are bit patterns), and calls nothing but the 15 firmware entries. The card block
was written through the uncached view at an address no CPU had run before in the power-on, and CPU 1 first reads it
after the magic is set.

**Pre-arm.** `gv_item` and `gv_cc` are reachable before arming. `gv_item` finds no block, so it behaves exactly as
the stub. `gv_cc` writes a 0 into the free DRAM gap. `gv_c3d` reads one uncached word, and the magic was cleared at
`FastEndCb`. Before `FastEndCb` (about 1.2 s after power-on) a random DRAM word would have to equal the magic while
the GUI orders a Color Creator frame: about 2^−32, and nobody can open Color Creator that early.

## 2a. The tone curve (item 5375)

Item 5375 is OM's tone editor, which this project also uses for the RGB curves, Color Mix and WB rows. Only the tone
row gets the GPU curve.

| Part | Where | What |
|---|---|---|
| Item 5375's branch word `0x611b7a74` | flash, section 7 | → `gv_tone` |
| `gv_tone` | flash, `.ext2d` `0x605af7ec`, 16 bytes: section 2's last bytes after the WB gate (`wb.ld` now asserts the gate ends before them; the bytes were `ff`) | OM's handler `0x60e4b018` as the stub `0x60e49e43` called it, then the block's `gpu_tone` through `gv_item`'s tail (`cb_find`; none before arming: the stub exactly) |
| `gpu_tone` | card block, GUI task | with the magic, on the tone row only (the panel's state byte 1068 + 3 is 3 or 4, as `st_split` reads row 2): the five values through `tone_vals` and the curve's 49 heights through `gfx_curve`, **the CPU page's own routines** (`gfx_tone`'s value reading moved into `tone_vals`, shared by both), published under the sequence; mode 3 / 4; the panel's background as for the wheel. Elsewhere (RGB, Mix, WB) mode 0 and the background bytes 0 |
| `gw_draw`, mode 3 / 4 | card block, CPU 1 | `draw_curve`: a dark backing, the 192 × 192 frame, the grid at the quarters, the dim straight line, the curve through the 49 heights (2.5 px, white) and a dot on each of the five points (Bl, Sh, Mid, Hi, Wh). OMKit's style; the shape is the CPU curve's |
| `gfx_tone` | card block | in mode 4, skips its box, grid and curve |

## 3. Room in flash

The study counted 390 free bytes in `.ext2b`; by 2026-11-29 phase 2 had used them (7 left). `gfx_bar` and `gtab_col`
(106 bytes, section 5) were called only from card-block code since `wheel_swatch` moved, so they moved to
`cardblock/gfx.s` with no change in behaviour. The four routines need 109 bytes in `.ext5`, which now has 2 left.
`bg_start`'s clear takes `.ext2b`'s last 7 bytes, and `gv_tone` 16 of section 2's last 20 (4 left). `.ext10` is unchanged in size (`cb_load`'s 5-byte store swapped for
the 5-byte jump). The space map after the build: `ext5` 1534 / 1536, `ext2b` 1024 / 1024, `ext10` 2009 / 2016.

## 4. The compiled renderer

Route C of the study. `cardblock/c/gpu_wheel.c` is OMKit's `editor.c` (Color/Vivid only) and `edtrig.h`, Apache-2.0,
with its attribution in the file. `tools/mkgpuwheel.py` compiles it with GCC 13.3.0 for mn10300-elf (C only, built
here from GNU's checksum-verified tarball; the same compiler version as OMKit's toolchain) and writes
`cardblock/gpu_wheel.s`, which is committed. The card block therefore still builds with binutils 2.42 alone.
`--check` compiles again and compares, checks the C's addresses against `layout.ld`, refuses `.data` / `.bss`, and
refuses `0xfb`-prefixed instructions. The flags are OMKit's `-Os -ffreestanding -fno-builtin
-fno-tree-loop-distribute-patterns -fno-strict-aliasing -nostdlib`, plus `-Wall -Wextra -Werror -fno-ident`. The
output is 3,150 bytes: no libgcc calls, no `0xfb` opcodes. The block body grew from 6,440 to 10,624 bytes (64 KiB
limit).

GCC's calling convention is d0 and d1 for the first two arguments, then the stack from the caller's `(12,sp)`
(pointers included); d2, d3, a2 and a3 are kept. The firmware's OpenVG takes pointers and floats in a0 / a1, so each
call goes through a thunk in `cardblock/gpu.s` with the register mask and frame of the firmware's own call sites
(OMKit's `thunks.s`). The thunk moves `sp` down 4 before its `call` so that call does not overwrite the thunk's own
return address.

## 5. Two bugs the emulator caught

1. **A call to an `=` address goes to garbage.** The first `cardblock/gpu.s` set the OpenVG entries with `name =
   0x613d…`. GAS assembled `call vg_create_path` with the address itself as the displacement, with no PC-relative
   fix-up. The bench stopped at `0xc4adb1b2`; on the camera, CPU 1 would have jumped there. The entries are now
   `layout.ld` symbols, as every other firmware address is. `tools/mkcardblock.py` now refuses any block source that
   calls, jumps or branches to a symbol it sets with `=` to a main-image address. A planted case is refused, and the
   real block passes. (`TV_VIEW` in `gfx.s` is such an equate, but it is only a compare immediate.)
2. **The Split toning row is item 5374 too.** OM's handler runs before our row's axis changes to 3, so at first
   `gpu_item` published the wheel there too, and the background stayed on (OM-Emu: no frame). It now asks `st_split`
   (`hsl.s`, the panel's focused-row byte; made `.global`, no byte changed). Off the wheel row it writes the panel's
   background bytes back to 0, and in OM-Emu the GUI then ends the drawing: frames come back on the Split toning row.

## 6. Tests (2026-11-29, OM-Emu `xulfr/om-emu` `bdb3347`, node 24)

`tests/run_gpu_wheel.py`, 23 checks in seven sessions:

- **Switch off:** `gv_item` runs, with no magic, no START and no order, and the CPU wheel at entry and after a step
  (the page-graphics checks).
- **Switch on, mode 1:** the shared block holds magic, mode 1, an entry inside the block, an even sequence, the
  values (Yellow +2 after two steps), and cursor Orange on Saturation. The panel holds `00 00 f8 ff 01` and + 17 = 1.
  START was sent once, with one order per redraw, at GUI state `04 18`, and the CPU wheel's loop still ran. On the
  bench, the compiled `gw_draw` returned 1 with one swap and 71 paths, and the picture is checked: each colour's dot
  at its value in its colour, the selected colour's yellow ring, the four coloured corners and the white edge.
- **Mode 2, after INFO to Lightness and a step down:** mode 2, the CPU wheel's loop never ran, the published axis and
  value are right, and the bench picture has no calibration marks.
- **Leaving:** up to OM's mode row the GUI ends the drawing itself: OM-Emu draws frames again, and the wheel
  row's START comes again on return. On the Split toning row, mode 0, the panel bytes are 0 again, and frames are
  drawn again. A walk down the whole column (Split toning, tone, RGB, Mix, the slider and WB rows, wrapping round to
  the top) draws every row normally.
- **Tone row, mode 1, Shadows +2:** mode 3; the published heights equal `gfx_curve`'s for (Sh +2, Mid 0, Hi 0)
  (a Python copy in the runner); the CPU curve still drawn; the bench draws and swaps once, with the white curve at
  seven columns, a dot on each of the five points and the calibration corners.
- **Tone row, mode 2, Shadows −1:** mode 4, the CPU curve's grid never ran, the heights match, and the bench has no
  marks.
- **Leaving the tone row for RGB curves (also item 5375):** mode 0, the panel bytes 0, frames drawn again.

The bench is `tests/gpu_assert.mjs` with `tests/gpu_vg_standin.mjs`. The stand-in is adapted from nsud-dev's
olympus-firmware-notes `tools/om-emu-c3d/c3d/c3dvg.mjs` (MIT, notice kept), which the Atlas workbench's research
search found.

Regressions on the same build: see the handover.

## 7. Camera checklist (owner)

Record the package SHA-256 and the SHA-256 of each file on the card. For every step, note what the screen shows.
Take a photo of the wheel page in mode 1.

1. **Without `GPU.ON`:** start-up, the wheel page, the Split toning row, the tone row, leaving by MENU and a
   half-press: as today.
2. **`GPU.ON` = `1`:** start-up. Open the wheel page and **photograph it**: where are the coloured corners, the edge
   and the cross, compared with "Color", "Vivid" and the hint? Is the GPU wheel visible under the CPU wheel at all?
   Turn the value dial and the colour dial: does the GPU wheel follow? Press INFO to change the axis. Move to the Split
   toning row (the GPU drawing must disappear) and back. Leave 20 times by up / down, OK, MENU and a half-press.
   Sleep and wake.
3. **Stock Color Creator** (the Picture Mode with its own ring), with `GPU.ON` present: its own ring, not ours.
4. **`GPU.ON` = `2`:** the wheel page shows the GPU wheel alone, with the H / S / L bar, the labels and the hint
   around it.
5. **The tone row**, with `1` and then `2`: photograph it with `1`; turn Shadows / Highlights and INFO through Mid and
   Bl / Wh: the GPU curve follows. Move on to RGB curves, Color Mix and WB: the GPU drawing must disappear there.
6. Any freeze, restart or black screen: the step, the mode, and whether a power cycle recovered it.

If nothing appears in mode 1, the CPU wheel is still drawn, so the page stays usable.

## 8. Next

- **g2 (after the camera test):** place the GPU wheel where the photo says. Either move our labels and the H / S / L
  bar to the surface, or, if the surface does not sit centred, give up on mode 2 at that position. Then make mode 2
  the default with `GPU.ON` present.
- **g3:** the tone curve is in this build (§2a). The Monochrome filter ring (item 5373) is not.
- The OMKit fingerprints check stock code that the installer's preimage checks already pin. They are kept as
  OMKit's guard and cost about 200 bytes of the block.

## 9. Licence and sources

- Code from OMKit (Apache-2.0): `cardblock/c/gpu_wheel.c` (from `editor.c`, `edtrig.h`), the thunks and fingerprints
  in `cardblock/gpu.s` (from `thunks.s`, `editor.c`). OMKit's attribution is in each file, and `NOTICE` lists them.
  OMKit at `necrostaz/omkit` `cc55893` was read and not run. Nobody at OMKit was contacted.
- `tests/gpu_vg_standin.mjs`: from nsud-dev/olympus-firmware-notes `tools/om-emu-c3d/c3d/c3dvg.mjs` (MIT; tools only).
- The Atlas workbench (`xulfr/om-firmware-atlas` `workbench/`) gave the E148, OM-3 and E-M5 III analyses and the
  research index. Its generic analysis has no function at these odd entry addresses; the research search found
  OMKit's documentation of each site and the stand-in. The sites were checked again by disassembling this build's
  image, and recorded in `tools/ghidra/annotations/E148-1100.json`.
