# OM-5 firmware development handover

State at 2026-12-22. Keep this file under 100 lines and replace what changes: every session reads it, and rereads it
on every step. Dated evidence goes to an archive page or a topic document.

## Where the work is

- **Current line: `omkit3/`**, Caduceus on OMKit 0.3.0: core patches, the CADDRV extension and native modules.
  [README](omkit3/README.md) for layout and status, [DECISIONS.md](omkit3/DECISIONS.md) for the reason behind a choice
  (search it for the D number, do not read it whole).
- **`omkit/`** is the older 0.2.0 line, kept building. Its OM-Emu runners (`omkit/emu/`) still serve both lines.
- The base build, the card-only loader and v0.4.0-dev3 are **frozen**. How they fit together:
  [archived handover](docs/archive/HANDOVER-2026-12-21.md).
- Card files only. No loader change and no flash.

## Camera baseline

- **Card 0030** (`caduceus3-0030-a01dabf2-debug-effects.zip`, SHA-256 `008ceb64…5c8d`): signed off by the owner on
  2026-12-18 on the OM-5 Mark II (E148 1.1): no crashes, everything working. Merged to `main` (PR 30).
- **Card 0034** (`caduceus3-0034-a67691cb-debug-effects.zip`, SHA-256 `69b1051d…172e`): **not camera-tested**. Host and
  OM-Emu only. It replaces cards 0032 and 0033.

- **New Studio card** (`caduceus3-0034-c4c2ba64-debug-effects-strip.zip`, patches as 0034 plus the strip): **not camera-tested**, to be
  tried after 0034. The first section of `omkit3/CAMERA-TRIAL.md` on branch `claude/project-thread-egvqa4` is its list.

- **Card 0035** (`caduceus3-0035-b12e9dcb-debug-effects-strip.zip`, branch `claude/project-thread-0067n2`, on top of the strip
  branch): safe mode corrected (D91), SHA-256 `d3ad34a6…91ef`, after the owner's 0034 log. It replaces both cards above. **Not camera-tested.**

## Active work

0. New Studio (the strip, D81-D90) on `claude/project-thread-egvqa4`, which is based on the 0034 branch. Built; the exhaustive
   emulator run (`omkit3/STRIP-TEST-PLAN.md`) is in and its faults fixed (D90). The full rerun passes (62 cases). Next: the owner's camera test. `ui = classic` goes once it is signed off.
1. Owner tests card 0034 (planned 22 December). The list is in `omkit3/CAMERA-TRIAL.md` on branch
   `claude/project-thread-6w48dv`.
2. That branch holds patches 0032-0034 (D78-D80, the OM Kit reviews folded back). It is not on `main` yet: merge it
   once card 0034 passes.
3. OM Kit upstream PRs, from the fork `xulfr/omkit`. Registry, Fixes, Hook broker and Boot are merged. Open: Extensions
   and events (ready for review), then Safe mode, Drawing, and Settings and profile (drafts that need it). Drawing also
   waits for the result of card 0034.

## Open

- First start after a USB copy can run the old core. The core logs a "core image" line (since 0094) to show which run
  it was; no confirmed cause yet.
- A shot before the core loads (about the first 1-2 s) keeps the camera's own look. Only a loader change could fix it,
  and none is planned.
- An alpha release from this repository waits for the owner's go.
- Not built: the GND effect.

## Validation needed before a card goes to the owner

- `python3 omkit3/build.py OUT --test` for release and debug, then the OM-Emu runs in [omkit3/README.md](omkit3/README.md).
- Known: `run_scp` passes 9 of 11. The two failures are stale expectations and fail the same way on the 0.2.0 build.

## Tools

- MN10300 compiler: `python3 tools/dev/mn10300.py ensure` (a prebuilt copy from the private cache, or a build).
- Ghidra: `python3 tools/ghidra/cache.py ensure` ([workflow](tools/ghidra/README.md)), about a minute.
- Official firmware: `python3 tools/fetch_stock.py E148` (SHA-256 starts `9de5d77e`). Never commit it.
- OM-Emu: `xulfr/om-emu`, branch `fix/e148-ipi-stride` (`bdb3347`).
- Tests: [docs/TESTING.md](docs/TESTING.md).

## Rules that bind this work

- The owner does all flashing and camera tests. Nothing is camera-tested without the owner's evidence.
- Find root causes; no new timing guards.
- No releases and no force-push without explicit approval. No stock or full patched firmware in the repository.

Older state: [21 December](docs/archive/HANDOVER-2026-12-21.md) (rounds 62-65, base build),
[10 December](docs/archive/HANDOVER-2026-12-10.md), [the rest](docs/INDEX.md).
