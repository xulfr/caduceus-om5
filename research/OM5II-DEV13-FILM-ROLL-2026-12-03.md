# v0.3.0-dev13: looks on INFO, the film roll on the Picture Mode row (2026-12-03)

**OM-Emu (`xulfr/om-emu` `bdb3347`, node 24) and static reading of E148 1.1. Not camera-tested.** Follows
[dev12](OM5II-DEV12-PROFILE-UI-2026-12-02.md) and [the GPU background note](OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md).

## Owner's request (2026-12-03)

Move look cycling from the trash button to INFO, show that INFO gives the next look, and draw the look as a film
roll with its name on the Color Profile carousel (the OM-3 Caduceus and OMKit draw such graphics on the GPU).

## INFO steps the look; the trash button is stock again

- **Stock INFO on the mode row does nothing** (OM-Emu, dev12 build, Color Profile 1 with ten looks: the frame is the
  same before and after INFO). The container method already receives it (`hsl_container`, 0x9014), so no new hook
  was needed: `container_info` (section 7) now calls `fl_delete` once armed (`st_ptr` checked first, as the old
  trash path did) and counts a step as activity (`ui_film_activity`); everything else goes on to
  `container_info2` (OM's action, the timer) as before. `fl_delete` keeps every one of its own gates (bank loaded,
  not busy, the panel's row kind 4, not the Film Grain carousel, Color Profile 1..3).
- **The trash hook is gone**: the screen's action-table word `0x61234464` is stock again (`stock_delete_action`),
  and `hsl_delete_action` (about 120 bytes of section 7) is removed. It only forwarded Delete to the focused widget,
  which nothing used since the OM-3 v0.41 wheel keys (INFO steps the wheel's axis).
- OM-Emu: INFO twice on Color Profile 1 gives "Portra 400" then "Portra 160"; the trash button changes nothing.

## The film roll (GPU, modes 13 / 14)

- **The mode row now has a hook**, which dev11 lacked room for: item 111's branch word in the Picture Mode item table
  (`0x611b79f4`, stock the stub `0x60e49e05`, which stores 1 at `(8,sp)+244` and calls the generic carousel
  handler `0x60e4a60d` with an 88-byte frame) points to `gv_mode` (section 7, 25 bytes, from the trash hook's room).
  It replays the stub and then reaches the card block's `gpu_mode` through `gv_tail` (as `gv_item` / `gv_tone`):
  before arming or without the block, `cb_find` gives 0 and only the stub runs.
- `gpu_mode` (card block, GUI task): with the probe on, a Color Profile 1..3 and a LOOKS.BIN bank loaded, it
  publishes the slot's look (the name's three cells, the index or 255 for none, the bank's count, the profile) and
  writes the Color Creator background bytes as `gpu_item` does. Otherwise mode 0 and the background left as the
  dispatcher cleared it: **without LOOKS.BIN, or on a non-Color-Profile mode, the GUI ends the drawing on the mode
  row as before** (`mode-row-ends` still passes).
- Side effect: with looks loaded, going up from the wheel to the mode row no longer ends the background, so the
  "flash back to the carousel" the owner accepted in dev11 should be gone there (OM-Emu: one START over INFO, INFO,
  trash, wheel, mode row). Moving along the strip from Color Profile 3 to a stock mode still ends it.
- The renderer (`cardblock/c/gpu_wheel.c draw_roll`, GCC 13.3.0 as before): a 35 mm cassette upright on the left
  in one of ten colours by look number, the look's number on a dark badge and "of N" under it; the film out of the
  lip to the right with sprocket holes, a cut leader and the look's name; under the film OM's key style "[INFO]"
  and "Next look" ("Load look" on an empty slot, with a grey cassette and "No look"). Everything is above surface
  y 196 (screen 308), clear of OM's "Reset OK Hold" hint (screen x 562..705, y 315..350); the name in OM's title
  under the strip is unchanged.
- **Text** is filled glyph outlines: `tools/mkrollfont.py` reads DejaVu Sans Bold (narrowed to 85 %), flattens the
  curves and writes `cardblock/c/roll_font.h` (6.2 KB; printable ASCII; `@` and others drawn as `?`, as `fl_name`).
  The card block grows from 17 KB to 26 KB (limit 64 KB).
- `gpu_pages` hides Color Creator's page (child 6) for modes 1..14 (was 1..12).

## Room

Section 7 (pre-arm) had 142 bytes; after removing the trash hook and adding `container_info` (45 bytes) and
`gv_mode` (25 bytes) it has about 195. Other sections unchanged.

## Tests (OM-Emu)

- `run_gpu_wheel`: new `roll-none-published`, `roll-none-bench`, `roll-published`, `roll-bench`,
  `roll-info-steps`, `roll-kept` (the bench draws through the OpenVG stand-in and checks the body colour, the badge,
  the film, the sprocket holes, light letters of the name and the INFO key).
- `run_emulator`: the look cases step with INFO; new `trash-inert` (two trash presses on the mode strip change
  nothing); `unarmed-delete` became `unarmed-info` (sections 9 / 10 replaced by stock: INFO changes nothing).
- `run_boot_arm`, `run_changed_marks`, `run_look_defaults`, `run_ui_activity` load their look with INFO.

## Camera checks wanted

1. Color Profile 1 with LOOKS.BIN: the film roll appears on the carousel, INFO steps it (name, number, colour) and
   the title together; the trash button does nothing there.
2. The roll's position and size on the screen, and that it does not cover the title or the Reset hint.
3. Up from the wheel to the carousel with a look loaded: no flash. Along the strip to Natural etc.: the roll goes.
4. Without LOOKS.BIN (or GPU.TXT): the carousel as in dev12.
