# Codex handoff: full-screen shelf and editors (720 x 480) - WITHDRAWN

> **Superseded (owner, 2026-12-06).** The one roadmap is [ROADMAP.md](../ROADMAP.md). Kept for its links.

**Withdrawn (owner, 2026-12-05): not passed to Codex.** Claude does the full-screen work. CADCOLOR 0.4 lays the 256 x 256
frames onto the whole screen (`omkit/modules/cadcolor/fullscreen.c`); dedicated 720 x 480 layouts are Claude's, later.

Owner request (2026-12-05): INFO on a Color Profile opens a **full-screen** Caduceus, and the pages are moved between
as now. Camera test 2 showed the compact 256 x 256 shelf and editor drawing correctly on the camera (photos: the shelf
over the strip, the Lightness wheel), but small, with the native column, strip and labels around them.

## Split

- **Claude (OMKit side, branch `ccr-d6bfafc5-ozb9od`):** the full-screen surface (the firmware's C3D geometry table
  gives three drawing kinds a 720 x 480 surface at (0, 0); during a visit Color Creator gets that geometry), the larger
  drawing limits in core (`ui_draw` takes a 720 x 480 CANI drawing), hiding the picture mode screen's own widgets
  during the visit, and CADCOLOR's wiring.
- **Codex (this task):** the full-screen layouts in portable C, with host previews. Nothing camera-specific.

## Codex task

Work on a new branch `codex/full-screen-ui` from `ccr-d6bfafc5-ozb9od`. Touch only `firmware/om5ii/cardblock/c/shelf/`
and `tools/shelf/` (and this file's "Status" section). Follow `docs/CODEX-SHELF-ON-OMKIT.md` and AGENTS.md.

1. **Display list size.** `display_begin` writes a 256 x 256 CANI header. Add `display_begin_size(d, buf, cap, w, h)`
   (keep `display_begin` as the 256 x 256 case). Coordinates stay quarter pixels, y up from the bottom left; s16 holds
   720 x 4. Points must stay inside 0..4w / 0..4h.
2. **Full-screen shelf.** `draw.c` already has the 720 x 480 `shelf_draw`. Make it emit into a 720 x 480 display list
   through the same primitives (`shelf_box`, `shelf_oval`, `shelf_fade`, `shelf_type`), without the animation
   arguments the camera has no use for (direction / progress may stay at 0). Opaque background over the whole
   screen (the live view is underneath).
3. **Full-screen editors.** One 720 x 480 frame per editor page with:
   - a title bar: the profile ("Colour Profile 1"), the page name, and page tabs or dots for the eight pages in this
     order: Hue, Lightness, Colour mix, Shadow tint, Highlight tint, Tint balance, Blacks / whites, Sharpness;
   - the graph from `editor_draw` (the 256 x 256 editor scaled or re-laid out to about 400 px high; your choice);
   - the values beside it: the selected colour / channel and its value, both values where both dials act (mix: hue
     front, strength rear; tints: colour front, strength rear; blacks / whites);
   - a hint line: "UP/DOWN Page  LEFT/RIGHT Colour  Dials Value  INFO Reset  OK Save  MENU Back".
   Entry point, for CADCOLOR to call:
   ```c
   struct editor_frame {
       const struct editor_scene *scene;  /* as today */
       int page, pages;                   /* 0-based page, 8 */
       const char *profile;               /* "Colour Profile 1" */
       const char *page_name;             /* "Hue" ... "Sharpness" */
       const char *value_text[2];         /* already formatted by the caller, or 0 */
   };
   void editor_full(struct display_list *d, const struct editor_frame *f);   /* draws a 720 x 480 frame */
   ```
   Sharpness is -5..+2 (asymmetric; `scalar_panel` already supports it on this branch).
4. **Budget.** The camera path takes at most **512 records and 96 KiB** per frame (core checks the whole drawing and
   refuses a larger one). Extend `tools/shelf/measure.py` to the full-screen shelf (1, 3, 10 looks; the 12-character
   stress names) and every editor page with neutral and extreme values; keep every frame inside the budget with
   margin. Report peaks in this file.
5. **Camera rules for the C.** No floating point (the module has no FPU support: `display.c` uses `quarter_bits`), no
   libc, no large stack arrays (scratch buffers `static`, one drawer at a time), integer maths only, deterministic.
6. **Host preview.** Extend the browser preview so INFO opens the full-screen shelf and INFO again the editor, with
   the same keys as the camera (UP/DOWN page, LEFT/RIGHT colour, dials value, INFO reset, OK save, MENU back).

Done when: `python tools/shelf/build.py` builds the previews, `measure.py` reports full-screen peaks within budget,
the existing compact functions still build unchanged (CADCOLOR's host tests `omkit/modules/cadcolor/tests/` include
`draw.c`, `display.c` and `editor.c` through wrapper files: run `python3 omkit/build.py OUT --test` if you can, or at
least compile those tests with gcc as in that script), and the branch is pushed. Do not merge into
`ccr-d6bfafc5-ozb9od`; Claude merges it.

## Status

- Claude: OMKit side in progress (2026-12-05).
- Codex: not given this task.
