# Full-screen Studio draws garbage on the camera: diagnosis (2026-12-06)

**Camera result (owner, 2026-12-06, CADCOLOR 0.6, core API 32):** INFO on Color Profile 3 shows a full-screen layer of
unrelated memory. The top band looks like a font atlas, the rest is repeating noise, and the stock C3 / "Color Vivid"
column stays visible. CORE.LOG has no warning from the press: `ui_draw` accepted the frame. With `STUDIO.BIN` removed and
`[CADCOLOR] fullscreen = off`, the 256 x 256 shelf draws correctly and navigates (same camera, same build). The fault
is patch 0010's full-screen mechanism, not Studio's drawing.

## Why (static, Ghidra snapshot g0001)

Patch 0010 copies kind 7's geometry rows over kind 1's (Color Creator) in `0x60f584d4` / `0x60f58d44`, so the
next drawing start would read 720 x 480. But the start does more than read those rows:

- The renderer command 'l' (`DISP_SET_LAYER_CUSTOM`, dispatcher `0x60ccd4b4`) calls `0x60cd07a5(output, kind)`. That
  copies the 24-byte row into `0x621b9aac`. It then calls `0x60cce3fa(kind)` ("c3d_exe_bridge_disp_init").
- `0x60cce3fa` picks the **display layer by kind** (`0x60cce708`: kinds 1-3 -> layer `0x20`, 4-6 -> `2`, 7 -> `8`,
  8 -> `0x10`, 9 -> `4`). It sets the **canvas size by kind** (`0x621b9934`: kinds 5, 7, 8 -> 720 x 480; kind 6 ->
  480 x 480; any other kind, including 1 -> 192 x 192). Only the output size and position (row words 0, 1, 4..7)
  come from the swapped row.

So the Color Creator start still gets the small overlay layer `0x20` and its 192 x 192 canvas, and the swapped row
stretches that layer over the screen. The display then reads well past the layer's buffer, which gives the garbage. If
the renderer also writes on that geometry, it corrupts memory. Do not ship the swap.

The widget hiding (`set_visible` on the screen's widget tree) did not take either: the native column stayed visible.

## The fix to build (next session)

Start the strip's drawing as **kind 7**, not as a reshaped kind 1, while a 720 x 480 drawing is published. Kind 7
brings its own layer (`8`), canvas (720 x 480) and rows, as the firmware's own full-screen drawings use them.

1. Hook the 'l' case in `0x60ccd4b4` (CPU 1, C3D_MAIN) where it loads the kind for `0x60cd07a5` and `0x60cce3fa`.
   When `EDP_MLIST` holds a 720 x 480 drawing and the kind is 1, substitute 7. Use one hook for both calls; they read
   the same stack variable (`uStack_64`).
2. Check that `_drv_tramp_c3d` / `drv_edp_draw` still take the frame under kind 7. They key on `EDP_MODE`, but
   `SURFACE_W/H` (`0x625b475c`) must read 720 x 480. Check that the end command tears down layer `8`.
3. Remove the geometry-row swap (`geom_full`).
4. Find why `drv_pm_widgets(1)` left the column visible: it may run before the panel re-shows its widgets.
5. Camera test with a log line at the substituted start (kind, layer, canvas).

Until then: `[CADCOLOR] fullscreen = off` without `STUDIO.BIN` is the working camera state (compact shelf).

## Correction and the fix as built (2026-12-06, later session; static, stock image and Ghidra g0001)

**The hook point above is wrong.** `0x60ccd4b4` is the `c3d cmd` handler of the debug shell. Its caller `0x60ccdab1`
compares the strings `help`, `cmd`, `test` and `c3d_dbg test`, and prints `c3d cmd cmdlist`. The letters `D`, `K` and `L`
set a test kind, a test output and `DISP_SET_LAYER_CUSTOM`. Every caller of `0x60cce3fa` and of `0x60cce5f8`/`0x60cce708`
(the layer and canvas by kind) lies in that shell range (`0x60ccd4b4..0x60cce2b8`). A camera never runs them in normal
use, so a hook on the 'l' case would never fire. Also, in `0x60cd07a5` the first argument picks the 240-byte block of
rows and the second picks the 24-byte row.

**The real path (observation, disassembly):**

- **Display manager (CPU 0, `0x60887960`).** It stores a layout mode (0..11) at `+432` of its object. For each mode it
  calls the plane setup `0x608872d3` -> `0x6030ece6` and fills the render buffers with `0x60888d72`. The buffers are
  the object's fixed slots `+220/+224` and `+236/+240`, chosen by output, not by mode. It then starts C3D with
  `0x6030f09a`.
- **Mode-to-kind tables.** The display module turns the mode into a C3D kind with its own jump table in five
  functions:

  | Function | Table | Mode 1 case | Mode 10 case |
  |---|---|---|---|
  | geometry `0x6030ece6` (rows `0x60f584d4 + 240 * kind`, programmed into the display controller through `0x602e9806`, device `0x30062`) | `0x6051cccc` | `0x6030ed92` (kind 1) | `0x6030edac` (kind 7) |
  | start request `0x6030f09a` | `0x6051ccf8` | `0x6030f19c` | `0x6030f1b7` |
  | frame request `0x6030f344` | `0x6051cd24` | `0x6030f3d1` | `0x6030f439` |
  | frame data `0x6030f536` (queue `0x600417f8`) | `0x6051cd50` | `0x6030f5b2` | `0x6030f627` |
  | end request `0x6030f77f` | `0x6051cd7c` | `0x6030f7f3` | `0x6030f80d` |

  Each table maps modes 1..11 to kinds 1, 0, 0, 0, 2, 3, 4, 5, 6, 7, 8. Mode 1 is the Color Creator background. The
  frame packers differ only in an offset: kind 1 (`0x60309e7a`) writes `{in0, in1 + 4}` and kind 7 (`0x6030a89c`)
  writes `{in0, in1}`.
- **Requests.** Requests go to the C3D bridge (queue `0x60041924`) as `{u8 kind, u8 11, u32 *buffers}`, with type 0
  start, 1 frame and 2 end.
- **Bridge start (`0x60cd03bb`).** The kind picks the C3D id and the EGL surface:

  | Kind | C3D id | Surface |
  |---|---|---|
  | 0 | 1 | 192 x 192 |
  | 1 | 2 | 256 x 256 |
  | 5 | 6 | 720 x 480 |
  | 7 | 8 | 720 x 480 |
  | 8 | 9 | 720 x 480 |

  The bridge builds the start message at `0xa26439d4` (`0x60cd0908`; w and h at `0xa26439e0/e2`), sends it to C3D_MAIN
  (type 1, with `0x60cceee0` setting `0x625b475c/60` and creating the surface), and keeps the running id at
  `0xa26439e8`.
- **Bridge frame (`0x60cd04b8`).** The kind must match the running id. Kind 1 sends message 4, the Color Creator
  renderer `0x60ccf4f7`. Kind 7 sends message 10, renderer `0x60ccfaa7`, which natively draws a marker.
- **Bridge end (`0x60cd0648`).** The end tears the drawing down only when its kind matches the running id.

**Why the camera showed garbage (inference):** patch 0010 changed only the rows, which are the display plane's source
and output geometry. C3D still made kind 1's 256 x 256 surface. The plane scanned a 720 x 480 window out of a smaller
buffer, which showed unrelated memory. That fits the camera photo.

**Fix built (patch 0013, CORE.BIN only; not camera-tested):**

- While a 720 x 480 drawing is published, mode 1's word in all five tables points at that table's kind-7 case. The
  write goes through the uncached alias (the tables are in the guarded range), then this CPU's lines are dropped, and
  CPU 1 drops them at every frame of ours. So plane, surface, renderer and end are all native kind 7.
- A second renderer hook at `0x60ccfaa7` (`mov a0,a3; mov 0x60f58114,a1`, back at `0x60ccfaae`, `ret [d2,d3,a2,a3],52`)
  draws ours only while `EDP_FULL` and `EDP_MODULE` are set. Any other kind-7 drawing stays native.
- The words go back only once `0xa26439e8` is no longer 8 after the drawing went down (2 s if a start was sent but
  never seen running). Going back earlier would send the end as kind 1, which the bridge ignores.
- The row swap is removed. `ui_draw` refuses a full drawing (-4) when the tables or the hook differ.
- **Widgets:** `drv_pm_widgets` now logs what it found and hides a widget again if the screen shows it. Whether the
  column the camera showed is one of the two widgets, or is drawn on a plane above the C3D plane, is still open. The
  log tells.

**Still camera-only:**

- the z-order of kind 7's plane against the OSD;
- EVF and HDMI rows;
- the CPU 1 I-cache at the new hook site, installed at start-up like `0x60ccf4f7`;
- the restore timing after MENU and on half-press.

The trial note is `tools/profile-studio/FULLSCREEN-TRIAL.md`.

## Camera result for patch 0013 (owner, 2026-12-06, photo; card ZIP `d53f49aa…c73a`, CORE.BIN `7d53bb29…3df3`)

**Partial success.** INFO on Color Profile 1 opened Studio full screen, drawn correctly on the LCD. The Profile library
page showed the Portra 160 cassette, "02 / 10", "Currently applied None" and the footer hints. There was no garbage or
noise, the drawing was not stretched, and live view was covered.

**Still wrong:** the native Picture Mode widgets are drawn on top of Studio. They are:

- the left column: the C1 icon (green), "Color Vivid", the edit icon, S -1 and contrast ±0;
- the bottom strip: < MENU, the picture-mode icons, C1 (green), C2, C3, > and the "Color Profile 1" label.

They overlap Studio's footer. So the OSD plane is above the kind-7 C3D plane, and `drv_pm_widgets` did not hide these
widgets. CORE.LOG has been requested: it shows which widgets were found and whether the screen re-showed them.

### CORE.LOG for that test (owner, 2026-12-06; five runs, 09:21–09:25)

- **The substituted start works as designed.** Every INFO logged `kind 7, C3D id 8, EGL surface 720x480 (renderer
  720x480)`.
  - LCD: `plane row 720x480 stride 720, out 720x480 at 0,0`.
  - EVF: `plane row 640x480 stride 720, out 1024x768 at 0,0`. Kind 7's EVF plane reads 640 of the 720 columns,
    apparently from x 0. The drawing is centred on 720, so the EVF may lose about 80 px on the right; to be confirmed.
  - Every exit logged `kind tables back (C3D id 0)`, and MENU returned to the stock strip (owner).
- **Widget hiding has no visible effect.** `+416` and `+456` of window `0x6220b34c` were found visible and hidden, and
  were never re-shown (`re-hidden 0`). The column and the strip stayed on screen (photo). So they are either other
  widgets, or an OSD plane above C3D that `set_visible` does not clear.
- **Widgets left hidden (pre-existing in 0010's logic).** When the screen closed without a strip update, `pm_hidden`
  was dropped without showing them again. The next open found `+456 visible 0`.
- **A reboot.** Run `B9FC14EB` ended without a power-off (`did not end with a power-off` at the next start). Its last
  lines are a normal open (55979, LCD rows) and `full screen over` (58241), with no `widgets shown again` before it. The
  owner: "the first time on the EVF, pressing MENU for Caduceus rebooted the camera; then it worked, also after a
  restart". The cause is not in the log, which may have lost its last lines. The suspected sequence is Studio open on
  the LCD, the eye sensor switching to the EVF, then MENU. It has not been reproduced.

### Picture Mode entry and the OSD producer (static, E148 1.1)

Rechecked against the SHA-256-verified stock main component with AM33-2 objdump,
base 0x60021020. These are candidate integration points for the SCP design.

- **Entry.** 0x60ed5d08 puts 111 in 0x61e58914, reads the current and
  remembered menu settings, and can set the current item (2148) to 111 or
  a remembered row. At 0x60ed5dec it calls 0x60ec8bb2 with 18 and the
  screen item, then stores the returned object in 0x61e588f4 at 0x60ed5df3.
  0x60ed5e0d destroys this same object and clears the global. Pointers to
  these routines occur at 0x61235168 and 0x612351d0. The existing key
  action at 0x60ed5c18 passes this object to 0x60ec8d94. Trace the entry
  caller on each route. Object construction alone does not identify the SCP.
- **OSD producer.** The panel update at 0x60e49c2b clears its output blocks
  on every update. 0x60e49d89 and 0x60e49dc0 populate shared layout data
  before dispatch to the strip handler at 0x60e49e05. The common tail
  starting at 0x60e49e4a publishes block 0x115 (panel+16, 252 bytes),
  0x101 (+268, 812), 0xfe (+1080, 3168), 0xff (+4248, 30) and 0x116
  (+4278, 14), among others. The current OMKit strip hook edits the 0x116
  background and panel+17. 0x60dad480 fetches 0x115; 0x60dad4eb uses its
  visibility bytes and passes its descriptors at +4 and +120 to
  0x60f05251. Thus there is an observable layout producer upstream of
  paint. Trace each visible element to its input before suppressing it.
  In particular, clearing all of 0x115 would also clear panel+17.
- **Setting 15455.** Requests 10/11 set it to one at 0x60887999.
  0x60855ab0 wraps the generic setting write at 0x602cff94. The code
  at 0x608867c2 reads it and conditionally clears it; 0x60887166 and
  0x608871c5 also clear it in display cleanup. A different consumer
  at 0x60a44860 takes an early-return path via 0x6093778f when it is one.
  0x60888668 selects and fills output buffer slots from handles for the
  selected output. These observations establish a shared layout-state
  flag; they do not establish an independent OSD visibility switch.
- **Inference to test.** Omit just the strip and sidebar presentation
  fields in one panel update during a successful full-screen visit. Let
  the next native panel update regenerate them. Compare OSD-only captures
  and the published C3D background with the unmodified panel on entry,
  exit and re-entry. No global plane disable or saved widget pointers are
  required if the comparison succeeds.

### Stock OM-Emu experiment, 2026-12-06

OM-Emu `bdb3347`, Node 24.22.3, official E148 1.1 components. From
shooting, S1 → OK → OK went 0x108 → 0x403 (SCP) → 0x418 (Picture Mode).
At 0x60ecf4df the dispatcher compares the highlighted item with 111.
Its successful branch at 0x60ecf50e selects 24, then calls 0x60f14fee
at 0x60ecf516. In two SCP entries this call stored 1 at 0x61e591a4.
In both, the strip published its first frame *inside construction* while
0x61e588f4 was still zero, before the store at 0x60ed5df3. Therefore arm
entry at the verified tile branch and consume it once after construction;
using the first strip repaint as a ready notification would be premature.
The destructor ran on both MENU and S1 and cleared the origin flag. Native
MENU reached 0xb02; S1 returned to 0x108. A Studio cancel should explicitly
choose its destination. The observed flag value alone is insufficient to
distinguish every other entry route.

**Layout isolation.** On stock Natural in state 0x418, read the live panel
pointer at (*0x61e588f4)+4. Republish copies of the panel blocks through
0x60d42f31 (d0 id, d1 byte count, a0 data, a1=1; stock call frame [d2,a2],16),
pump the GUI, and compare composite frames. This is a host experiment using
the emulator's guest-call interface. The panel's source bytes stay intact.

| Change to published copy | Observed stock Natural frame | Composite hash prefix |
|---|---|---|
| Original | Column, mode icons and title | 0c19f0f229b0 |
| Only block 0x101 blank | Column gone, bottom strip and title remain | f8efa139e710 |
| Only block 0xfe blank | Bottom icons gone, column and title remain | 3c3bf5514ef2 |
| Only block 0x115 blank | All native controls gone | 7516d93ed114 |
| Only byte 0 of 0x115 cleared | Only column gone | f8efa139e710 |
| Blank 0x115 except byte 1 = 1 | Column and bottom gone, Color / Vivid hints appear at upper right | 9ac0cacca09c |
| Original blocks republished | Identical to original frame | 0c19f0f229b0 |

The last single-block test deliberately isolated the OSD, without a C3D
renderer. Next compare a blank 0x115 **with** patch 0013's real 0x116
background against the byte-1=1 control. Check whether a start and frames
are still requested, including the call at 0x60dad4d3 when bytes 1 and 2
are zero. If byte 1 is required, trace the hint consumer and suppress its
presentation only. Earlier evidence about the independent block 278
lifecycle is in [the background study](OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md).
The private Ghidra snapshot could not be restored with this session's
credentials. The checked-in annotations record the stock disassembly.

### The "Color · Vivid" hints over Studio (static, stock main component; patch 0018)

**Camera (owner photo, redesign card, Colour tool on "Pro 400H"):** the screen's "Color · Vivid" dial hints draw at the
upper right over every Studio page. This is the `Blank 0x115 except byte 1 = 1` row of the OM-Emu table above: patch
0014 blanks the block but keeps byte 1.

The panel's layout `0x60dad480` fetches block 0x115 into `+884` of its object (`0x60d42f19`, 252 bytes). Only if the
block changed does it call `0x60dad4eb`. That function sets each child's visibility with `set_visible` (`0x60f04d10`),
from one byte of the published block per child (`child_get` `0x60dad302`):

| Child | Byte | What (OM-Emu table above, the photo) |
|---|---|---|
| 1 | 0 | the column |
| 6 | 1 | the dial hints, "Color" / "Vivid" at the upper right |
| 7 | 2 | not identified |
| 8 | 119 | not identified |
| 9 | 228 | not identified |

Back in `0x60dad480`, when bytes 1 **and** 2 are both 0, it calls `0x60f1175d` (`chgBackGround`) with `-3` (at
`0x60dad4c5`). That would take away the Color Creator background the strip's drawing is on, so byte 1 cannot simply be
cleared.

Patch 0018 hooks `0x60dad513` (`movbu (1,a1),d0; cmp 0,d0`, 5 bytes in one cache line; checked: `mov a3,a0; mov 6,d0`
before it, `beq +4; mov 1,d0` after it). The trampoline hides child 6 only when byte 0 is 0 and a full drawing is up
(`kt_on`): that is only the block 0014 blanked. Otherwise it leaves the camera's own value and flags. OM-Emu cannot
composite the screen while Studio is up (`FMT_UNMODELLED`), so whether the hints go is camera only. Child 7 (byte 2) was
not used for this because what it shows is unknown.
