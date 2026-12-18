# OMKit 0.3.0 and Caduceus's patch queue (2026-12-10, host)

OMKit 0.3.0 was published on 2026-12-10 ([CHANGELOG](https://github.com/necrostaz/omkit/blob/v0.3.0/CHANGELOG.md)).
Caduceus is pinned at `cc55893`, which is exactly `v0.2.0`, with 37 patches on top (`omkit/patches`). Static check
only: nothing built or run against 0.3.0.

## What changed upstream that touches us

- 206 commits; `src/` 64 files, +12160 / -7192 lines.
- **The CPU optics layer is gone.** `core/optics.c` and `fw1100/opticsdrv.c` (Bloom and Halation on the CPU, 0.2.0) are
  deleted. 0.3.0 makes Bloom, Halation and new lenses from the still's RAW on the image engine (`fxraw.c`, `dsp.c`,
  `lens.c`), with programs and tables on the card (`OMKIT\DSP`, `OMKIT\LENS`).
- **Those effects are FILMLOOK-only.** "Not on multi-frame shots, video, other picture modes or CREATPRF profiles"; they
  are set up only when a module owns the film look. Caduceus does not run FILMLOOK.
- **API numbers collide.** Upstream API 21 is `lens_list` / `look_lens`. Caduceus's patches use 21 to 42 for its own
  services (screen timeout, ISP parts, picture mode keys, visits, drawing, Color Creator, effects, custom mode ...).
- `pictprof.c` (+/- 608 lines), `editor.c`, `grain.c`, `graindrv.c`, `thunks.s`, `mem.c`, `omk_drv.h` all changed:
  files most of our patches touch.
- CREATPRF is still 1.6 upstream (our 0036 makes it 1.7).

## Trial

`git am --3way` of the queue onto `v0.3.0`: patch 0001 already conflicts (`Makefile`, `api.c`, `drv.c`, `omk_api.h`,
host tests). Every later patch builds on it.

## What a move to 0.3.0 would take

1. Renumber Caduceus's API levels after upstream's 21 (a change in every Caduceus module's version check).
2. Re-apply the 37 patches by hand: about 4,900 added lines; most conflicts are mechanical (`api.c` tables, `omk_drv.h`,
   tests), `pictprof.c` and `editor.c` need care.
3. **Effects:** glow, halation and clarity on Colour Profiles and Color Creator (0023, 0025, 0032, 0037; `clarity` uses
   the CPU layer's PAIR route) have no base in 0.3.0. Either carry the deleted CPU layer as a Caduceus patch (large,
   upstream dropped it), or extend 0.3.0's RAW effects beyond FILMLOOK to the profiles (new engineering; upstream says
   CREATPRF profiles are out of scope today), or drop Caduceus's effects for now. Grain, shading and the graduated ND
   (grain route) are separate and carry over.
4. Full host tests, OM-Emu, then a camera round: every camera result so far is on 0.2.0.

Rough size: days of work, not hours; the effects choice decides most of it.

## Options

- **Stay on 0.2.0** until Studio is camera-stable (current state). Cost: drift grows; upstream fixes (power-off,
  store, reserved names) are missed.
- **Move to 0.3.0 now**, effects dropped or carried. Closer to OMKit (owner, 2026-12-10: option 2 of CADCOLOR rejected
  because it "moves away from OM Kit").
- **Move after the next camera round**, so the camera results being collected now are on one base.

Owner decision (2026-12-10): **stay on 0.2.0** for now.
