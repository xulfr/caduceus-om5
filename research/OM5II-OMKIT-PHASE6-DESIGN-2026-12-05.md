# Phase 6: the shelf's services on OMKit (design, 2026-12-05)

Codex's needs list (`tools/shelf/CAMERA-NEEDS.md`, branch `ui/colour-profile-shelf` at 87e2996) against what OMKit has
after patches 0001-0006 (camera-tested by the owner, [test 1](OM5II-OMKIT-CAMERA-1-2026-12-05.md)). Evidence labels as
in the spike. G4 is built as patch 0007 (API 27, host-tested), G3 as patch 0008 (API 28, host-tested and the emulator's `omkit-caddrawt-draw`); the shelf module is not built yet. Codex's host side (frames as CANI records, the visit fake, the 17 + 2 apply) is on `ui/colour-profile-shelf` (f4fddd9, main merged in at e824e00).

## 1. Needs against services

| Need (CAMERA-NEEDS) | OMKit now | Gap | Plan |
|---|---|---|---|
| INFO on a colour slot opens the visit; dials / arrows; OK; MENU | `OMK_EV_PM_KEY` (0004): every key on the screen, a REPLACE handler takes it, `item` says strip or row (camera: INFO stepping looks works) | none for input | the shelf module's REPLACE handler owns keys while its visit is open |
| Suppress the release / long press after a taken OK | 0004 sees OK_UP and OK_HOLD | none | take them too while the visit is open |
| Leave on half-press, sleep, card, owner loss | S1 event (`OMK_EV_S1_API`), power events, PM_KEY NOTIFY_AFTER `leave` | one place that ends a visit | **G4**: core "visit" helper: `ui_visit_begin` / `ui_visit_end`, ended by core on S1, screen leave, sleep, power-off, module stop; a generation number every callback carries, so a late one is dropped |
| Drawing surface 256 x 256, released on every exit | `editor.c` draws OpenVG paths on CPU 1 on the Color Creator surface (256 x 256) for the editor items and FILMLOOK's cassette (`look_art`, CANI paths) | a module's own drawing; drawing while the cursor is on the strip | **G3** (section 2) |
| Library with generation, stable identity, applied state | CADCOLOR parses `LOOKS.BIN`, stores the applied look per profile (index + name) | in a module, not a service | stays a module matter: the shelf module owns `LOOKS.BIN` (CADCOLOR's reader moves to a shared source file). No core service needed |
| Apply the recipe as one operation, confirm, keep the old on failure | `prof_write` during OK (0005), all pairs checked before any write; WB too (0006); Hue / Lightness through CADCOLOR's ISP tables | the WB shift of the look's WB mode needs the mode's shift cells (k from 1578, as CADWB) | module-side: one `prof_write` of up to 32 pairs (17 look cells + 2 WB shift cells); then CADCOLOR's tables. Failure leaves the cells (nothing written) |
| Editors: axis / channel and value, native limits, reset | the native column's items (CREATPRF, OMKit's `editor.c` Color/Vivid, Level, curve) | Caduceus's extra rows (Hue, Lightness, tints, Black/White, Mix) | phase 7b: rows through OMKit's item table (`item_put`, as OMKit adds 5373..5375 and the optics rows) with virtual settings, drawn by G3 |

## 2. G3: a module's drawing on the Color Creator surface

**Mechanism (code, OMKit `editor.c` header; legacy `gpu.s` 6843c81).** An item handler gives the panel the Color
Creator "background" (panel + 4278 block, + 17); the GUI then orders the native Color Creator drawing (start, one
order per redraw, end on leaving), whose CPU 1 renderer entry OMKit hooks (`_drv_tramp_c3d` → `drv_edp_draw`) to draw
with the firmware's OpenVG instead of the ring. The legacy shelf used the same trick on the **strip** (after the
handler of item 111) to draw its compact shelf in the panel area; OMKit does it on the column's editor items.

**Built (patch 0008, API 28), as proposed except where noted:**

1. `ui_draw(m, visit, const void *list, u32 size)`: the module publishes a **display list**: CANI-style records
   (OpenVG absolute segments and s16 quarter-pixel points, fill / stroke, RGBA; isp.md section 5a), on a 256 x 256
   surface, with larger limits: **320 records and 64 KiB per frame** (Codex's measurement on the shelf branch, `tools/shelf/measure.py`: the compact shelf peaks at 254 records / 34.6 KB, 262 / 54.8 KB with 12-character stress names; the WB editor 259 / 14.7 KB), two buffers, 128 KiB; an oversized frame is refused whole and the last accepted one stays. Core checks every record
   (as `cani_check`) and copies it into an arena double buffer; the renderer swaps on the next frame. Only during the
   module's open visit (G4); a stale generation is refused.
2. `editor.c` gets a mode `EDP_MODULE`: draw the published list, nothing native. Same CPU 1 rules as today (uncached
   reads only, no services).
3. The strip trigger: while a visit is open on the strip, the driver gives item 111's panel the Color Creator
   background after the native handler (as legacy `gpu_mode`), through OMKit's item table (as `item_put` wraps 5374),
   so the GUI keeps ordering frames; at the visit's end it leaves the block as the native handler did. A redraw request
   (`ui_redraw`) sets the panel's "changed" state the way a dial step does.
4. Origin: the 256 x 256 surface's own, without the FILMLOOK cassette's 66-pixel lift (CAMERA-NEEDS).
5. Text is the module's: glyph outlines as paths (the legacy `roll_font.h` from `tools/mkrollfont.py`), so core stays
   path-only.

**Codex's side fits as is:** `editor.h` already emits `path(ctx, segments, points, nseg, npts, rgba)` and
`text(...)`; the adapter turns `path` into a display-list record and `text` into glyph paths. `draw.c`'s compact
layout (y 0..195 of 256) matches the surface.

**What was found while building it.**

- The strip's dispatcher entry is the item table's tenth (key 105 at `0x611b79f0`, stub `0x60e49e05`, handler
  `0x60e4a60d`, stock image bytes checked); it is put with the editor items (`item_put`), all or nothing.
- The redraw: the screen's panel update (`*(0x61e588f4)` + 4, its method 0), called after the key handler with every
  pointer checked, as the legacy `fl_repaint`. The emulator shows the strip's handler run again after every taken key.
- **A taken key does not restart the screen's timer** (the firmware never sees it): the screen closed 8 s after the last
  key the firmware saw, mid-visit (emulator). The driver now restarts timer 500 on the screen's container after a key
  the visit takes, with the screen's current time, as the container does for its own keys (legacy `ui_activity`).
- Two buffers of 64 KiB + 64 in the arena (uncached: CPU 1 reads them as written); the renderer marks the buffer it reads
  (`EDP_MBUSY`) before it checks the sequence word, CPU 0 makes the word odd before it looks at the mark, so it never
  writes the buffer being drawn (`ui_draw` answers -3 in that rare case). Coordinates are OpenVG's: y up.
- The redraw request is honoured only inside the module's key handler; elsewhere the drawing waits for the next redraw.

**Still to check on the camera** (OM-Emu does not run CPU 1): the frames themselves, the flash the legacy line fixed in
dev11 (`gpu_keep`), whether the native strip shows through or around the 256 x 256 surface, the dial labels of the
Color Creator page, and the frame rate of a dial step (`EDP_GAP_*`).

## 3. Order of work

1. G4 visit helper (core only, host tests): **done**, patch 0007. Core ends a visit on the key handler's `leave` (covers MENU, the firmware's OK, the screen timeout), on the S1 hook, on sleep and at power-off. Modules never stop at runtime, so a dropped module's visit is cleared without a callback.
2. G3 patch 0008 (driver + core): **done** in the emulator (`omkit-caddrawt-draw`: the test module CADDRAWT draws on the
   strip; OM-Emu does not run the renderer, so the case checks the published buffers and the redraws); camera check pending.
3. The shelf (phase 7): **done** in the emulator, in CADCOLOR 0.2 (`omkit-cadcolor-shelf`; frames: host test
   `test_shelfui`, at most 264 records / 34.9 KB). Codex's `shelf.c`, `draw.c` (panel) and `display.c` through wrapper
   files; `display.c` made float-free and its glyph scratch static. OK writes the 17 cells plus the look's WB shift into
   the shift cells of the WB in use (`prof_read` 1578). Camera check pending.
4. Editor (phase 7b): **done** in the emulator, CADCOLOR 0.3 (`omkit-cadcolor-edit`; frames: host test `test_editui`,
   at most 136 records / 11 KB). Inside the shelf's visit rather than as native Color Creator rows: no new driver
   work, the same surface. INFO on the shelf opens it; Codex's `editor.c` draws Hue / Lightness (wheel), Colour mix,
   the tints (split toning) and blacks / whites (luminance curve, display only). OK keeps the draft as the profile's own
   settings in the module's store. Native rows stay possible later through `item_put`.
