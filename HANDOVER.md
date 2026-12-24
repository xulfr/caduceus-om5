# OM-5 firmware development handover

State at 2026-12-24. Keep this file under 100 lines and replace what changes: every session reads it, and rereads it
on every step. Dated evidence goes to an archive page or a topic document.

## Where the work is

- **Current line: `omkit3/`**, Caduceus on OMKit: core patches, the CADDRV extension and native modules. `main` (the alpha) is on
  OMKit 0.3.0; branch `claude/project-thread-m6rsse` moves it to OM Kit `main` at `46af8e3` (0.4.0) with 5 patches in place of 41.
  [README](omkit3/README.md) for layout and status, [DECISIONS.md](omkit3/DECISIONS.md) for the reason behind a choice
  (search it for the D number, do not read it whole).
- **`omkit/`** is the older 0.2.0 line, kept building. Its OM-Emu runners (`omkit/emu/`) still serve both lines.
- The base build, the card-only loader and v0.4.0-dev3 are **frozen**. How they fit together:
  [archived handover](docs/archive/HANDOVER-2026-12-21.md).
- Card files only. No loader change and no flash.

## Release v0.3.0-alpha1 (2026-12-22)

- `releases/v0.3.0-alpha1/`, made by `omkit3/pack-release.py` from card `4d98e270`: same program files, `trace` off,
  `power_rescue = off`. Merged on the owner's go-ahead; tag `v0.3.0-alpha1`, GitHub pre-release with the card ZIP.
- The owner tried the release card ("it looked good to me"): no step-by-step result or log, so **not recorded as
  camera-tested**.

## Camera baseline

- **Card 0030** (`caduceus3-0030-a01dabf2-debug-effects.zip`, SHA-256 `008ceb64…5c8d`): signed off by the owner on
  2026-12-18 on the OM-5 Mark II (E148 1.1): no crashes, everything working. Merged to `main` (PR 30).
- **Card 0036** (`caduceus3-0036-bf3d82e3-debug-effects-strip.zip`, SHA-256 `25817f6c…f120`): the new Studio, safe mode, the fourth
  OM Kit review round (D92). Camera-tested by the owner 2026-12-22: one fault, the fast first shot (D95).
- **Card 0039** (`caduceus3-0039-e9e70cf5-debug-effects-strip.zip`, SHA-256 `0a430e65…6541`): camera-tested by the owner 2026-12-22
  17:23: most of it works, no restarts reported; faults: Studio closed once after power-on, the first photo without glow (D100), Colour
  grade unclear (D101). The lone slider was dropped (D98).
- **Card 0041** (`caduceus3-0041-dd836365-debug-effects-strip.zip`, SHA-256 `7341c7d4…f7b9`, branch `claude/project-thread-mnb854`): 0039 and
  D98 to D105: Colour grade as four large wheels, recipes open on HSL, Recipes on the rail, the start-up faults, the restart after a USB
  copy. **Not camera-tested.** It replaces 0039, and the earlier 0041s (`cf16fc67`, `8b484e62`, `a923c978`),
  which have the earlier Detail and one-dial wheels. Given to the owner before its emulator cases ran, at their request. `caduceus3-0041-4d98e270-debug-effects-strip.zip`
  (SHA-256 `313fb1b7…4152`) is the same with the HSL tap fix: the base of the alpha release, not given to the owner as a card of its own.
- **OM Kit card** (`omkit-both-prs-e4f33a4-debug.zip`, SHA-256 `e8e4994f…91ba`): OM Kit alone with both open pull requests, for the checks
  Studio has no place for (film look, Live ND alone, the cursor leaving a drawing). **Not camera-tested.**
- **Card 0054** (`caduceus3-0054-edc8a541-debug-effects-strip.zip`, SHA-256 `aa3341ee…7c44`): the alpha's Studio on OMKit 0.4.0
  (D106-D110). **Not camera-tested.** Its list is the first section of `omkit3/CAMERA-TRIAL.md`; card 0041's is the next one.
- **Card 0055** (`caduceus3-0055-d2baf0ac-debug-effects-strip.zip`, SHA-256 `60f85ca4…d928`, branch `claude/project-thread-a9suse`): card 0054
  with OM Kit's film presets in Studio (D111, D112). **Not camera-tested.** Can be tested in place of 0054.

## Active work

1. Card 0054 waits for the owner's test. The branch is merged to `main` only on the owner's go-ahead.
2. New Studio (the strip, D81-D105): keys and cases in `omkit3/STRIP-TEST-PLAN.md`. `ui = classic` goes once it is signed off.
3. OM Kit upstream PRs, from the fork `xulfr/omkit`: all merged but the rescue, #23, which waits for review. If its rule changes,
   replace `patches/0050` (D107).
4. Film looks (branch `claude/project-thread-a9suse`, on top of 0054) wait for the owner's test. Left: LookLab does not read a
   library with a film in it yet (`tools/profile-studio/camera-copies.mjs`, format 5).

## Open

- First start after a USB Storage copy shows the old files: fixed in patch 0040 (D99), on card 0041, to be camera-tested. The copy that
  puts 0041 on still needs one more switch-off ([research](research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)).
- A shot before the core loads (about the first 1-2 s) keeps the camera's own look. Only a loader change could fix it,
  and none is planned.
- Not built: the GND effect.

## Validation needed before a card goes to the owner

- `python3 omkit3/build.py OUT --test`, then only the OM-Emu cases that `python3 omkit/emu/pick.py` prints for what changed
  ([docs/TESTING.md](docs/TESTING.md), "A trial card"). Not the whole set.
- Emulator-tested to: `6abc77d` (card 0055, 2026-12-24: the 27 strip cases `pick.py` gave, `films`, `omkit-camera-card`,
  `studio-scp-natural`; OM Kit's own cases not run; presets with long file names cannot be put on the emulated card). The whole set last
  ran at `cb92787` (v0.3.0-alpha1). Replace it with each tested card's commit.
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
