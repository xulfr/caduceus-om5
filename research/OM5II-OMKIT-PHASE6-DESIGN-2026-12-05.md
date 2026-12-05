# Phase 6: the shelf's services on OMKit (design, 2026-12-05)

Codex's needs list (`tools/shelf/CAMERA-NEEDS.md`, branch `ui/colour-profile-shelf` at 87e2996) against what OMKit has
after patches 0001-0006 (camera-tested by the owner, [test 1](OM5II-OMKIT-CAMERA-1-2026-12-05.md)). Evidence labels as
in the spike. G4 is built as patch 0007 (API 27, host-tested); the rest is not built yet. Codex's host side (frames as CANI records, the visit fake, the 17 + 2 apply) is on `ui/colour-profile-shelf` (f4fddd9, main merged in at e824e00).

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

**Proposal (patch 0008, API 28):**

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

**To check first (static, then OM-Emu):** that item 111's handler can take the background without the flash the legacy
line fixed in dev11 (`gpu_keep`); that OMKit's renderer hook sees frames while the cursor is on the strip; the frame
rate of a dial step (OMKit measures `EDP_GAP_*`).

## 3. Order of work

1. G4 visit helper (core only, host tests): **done**, patch 0007. Core ends a visit on the key handler's `leave` (covers MENU, the firmware's OK, the screen timeout), on the S1 hook, on sleep and at power-off. Modules never stop at runtime, so a dropped module's visit is cleared without a callback.
2. G3 patch 0008 (driver + core), with an OM-Emu case: a test module draws a known list on the strip; the emulator's
   frame shows it (OM-Emu renders the OpenVG calls? to check; otherwise trace the renderer's calls).
3. Shelf module (`CADSHELF`, phase 7): Codex's portable C + an adapter (OMKit API instead of `camera.inc`); INFO opens
   the shelf instead of CADCOLOR's stepping; apply on OK as section 1.
4. Editor rows (phase 7b) on the same surface.
