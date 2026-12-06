# Note for Codex: the colour-profile shelf and the move to OMKit

> **Superseded (owner, 2026-12-06).** The one roadmap is [ROADMAP.md](../ROADMAP.md). Kept for its links.

From 2026-12-05 the owner has chosen OMKit as Caduceus's foundation on the OM-5 Mark II
([conversion roadmap](OMKIT-CONVERSION-ROADMAP.md), [spike report](../research/OM5II-OMKIT-SPIKE-2026-12-05.md)).
The card-only loader is frozen. **Carry on with `ui/colour-profile-shelf`.** It becomes Caduceus's interface on
OMKit in roadmap phase 7. This note sets the boundary so the move costs little.

## What moves over unchanged, and what gets rewritten

| Part | Files today | On OMKit |
|---|---|---|
| Portable controller and drawing | `cardblock/c/shelf/shelf.c`, `bank.c`, `draw.c` and headers; `tools/shelf/*` (preview, editors, build); `tests/test_shelf*` | moves as it is into an OMKit module |
| Camera adapter | `cardblock/c/shelf/camera.inc` (state block `P+184`, `SHELF_OFFSET 1564`, `SH_ADDR`, `ST_SIZE` 1840) | rewritten against OMKit's API |
| Firmware integration | changes in `gpu_wheel.s`, `gpu.s`, `wbrow.s`, `films.s`, `hsl.s` | becomes OMKit events and services (roadmap phase 6) |

`gpu_wheel.c` was copied from OMKit's `editor.c`, so the drawing code already shares its origin with OMKit.

## Please keep to these

1. **Keep going on the portable parts:** controller behaviour, layouts, the editors, the browser preview and the host
   tests.
2. **Keep camera-specific code in the adapter.** No firmware addresses, state-block offsets or Caduceus
   shared-memory words in `shelf/*.c` or `shelf/*.h`. If the controller needs something from the camera, add a
   small function to the adapter's interface.
3. **Don't add camera integration on the legacy loader.** That means no new hooks, no new card table entries, no
   flashed data or resource changes, and no growth of the state-block layout. This covers the next step your
   handover names: routing Picture Mode input into the shelf and display ownership. Prototype them in the
   browser preview or in OM-Emu if useful, but don't build them for the camera. They will be built once, as OMKit
   services.
4. **Write the shelf's needs list** in `tools/shelf/CAMERA-NEEDS.md`. For each item, give what the shelf needs and
   when:
   - which buttons and dial events, on which screens;
   - when the screen is free to draw on and when it must be released;
   - the drawing surface and size;
   - where the profile bank and the applied recipe live;
   - what "apply" changes in the camera, and the cancel / shooting-exit behaviour.

   Roadmap phase 6 turns this list into OMKit services. It is the most useful thing the branch can hand over.
5. **The settings model is A** (owner, 2026-12-05): the camera stores Natural and Caduceus profiles are virtual,
   applied from memory by an OMKit module that keeps them in its own card store. The shelf's bank and "apply" go
   through that module, not through native profile cells. Keep them behind the adapter.
6. **Merging to main** is fine at any checkpoint that follows rule 3. Expect a conflict only in `HANDOVER.md`.

## Where to look on OMKit

- The OMKit foundation (phase 1): [`omkit/`](../omkit/README.md), with a pinned OMKit build, the patch queue, the module folder and `scripts/check.py omkit`. A shelf module will go to `omkit/modules/` in phase 7.
- OMKit's module API: `src/sdk/include/omk_api.h` and `omk_events.h` in `necrostaz/omkit` at the pin in `OMKIT_PIN`.
