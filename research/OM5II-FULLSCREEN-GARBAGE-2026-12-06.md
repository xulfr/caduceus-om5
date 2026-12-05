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
