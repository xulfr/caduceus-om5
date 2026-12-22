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
- **Card 0036** (`caduceus3-0036-bf3d82e3-debug-effects-strip.zip`, SHA-256 `25817f6c…f120`, branch
  `claude/project-thread-l4t1xk`): the new Studio, safe mode, and the fourth OM Kit review round (D92). It replaces cards 0032 to
  0035 and the strip card. Camera-tested by the owner 2026-12-22: one fault (active work, 1).
- **OM Kit card** (`omkit-both-prs-e4f33a4-debug.zip`, SHA-256 `e8e4994f…91ba`): OM Kit alone with both open pull requests, for the checks
  Studio has no place for (film look, Live ND alone, the cursor leaving a drawing). **Not camera-tested.**
- One ordered list for both cards: the first section of `omkit3/CAMERA-TRIAL.md`.

## Active work

1. Card A (0036) tested 2026-12-22: all well but the fast shot after switch-on, still in colour. Patch 0038 (D95) takes our card
   writes out of its way; to be repeated on the combined card. Card B's log is still to come; then one answer on each pull request,
   with e445675 pushed to Settings and profile.
2. New Studio (the strip, D81-D90): built; the emulator run (`omkit3/STRIP-TEST-PLAN.md`, 62 cases) passes, 12 of them rerun on
   0036. `ui = classic` goes once it is signed off.
   Opening it sooner after power-on: patch 0037 (D94), branch `claude/project-thread-6kpmhg`, for the next combined card. To read in
   its log: `boot: ready`, `the modules are ready`, `fx: set up ... after it was asked for`.
3. Branch `claude/project-thread-l4t1xk` holds patches 0032-0036 and the new Studio (it continues `0067n2`, `egvqa4` and
   `6w48dv`). Not on `main` yet: merge once the camera test passes.
   Branch `claude/project-thread-qrkgxt` continues it: MENU to shooting and the hidden strip while a number changes (D93),
   from the owner's test of the strip card. In OM-Emu only; no card built yet. Recipe screens redrawn, waiting for the owner.
4. OM Kit upstream PRs, from the fork `xulfr/omkit`. Merged: Registry, Fixes, Hook broker, Boot, Extensions and events, Safe
   mode. Open drafts: Drawing (#20, be064aa) and Settings and profile (#21, 2eaa7d5), reviews answered 22 December. Both wait for
   our camera result, to be posted on each. The second to merge needs `main` merged in again (`drv_offers`).

## Open

- First start after a USB Storage copy shows the old files. Likely the old run stays in memory; not confirmed. Patch 0039 makes that
  run log to the new card ([research](research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)).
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
