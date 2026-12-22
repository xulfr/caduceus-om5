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

## Release v0.3.0-alpha1 (being prepared, 2026-12-22)

- Branch `claude/project-thread-by5158`: `releases/v0.3.0-alpha1/` (made by `omkit3/pack-release.py` from card
  `4d98e270`: same program files, `trace` off, `power_rescue = off`), `patch.py`, docs and site. **Not published, not
  merged, not camera-tested**: the owner tests the card ZIP first and gives the go-ahead.
- To publish: merge the PR, tag `v0.3.0-alpha1` on main as a pre-release, attach the card ZIP the owner tested.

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
- The list for card 0041 is the first section of `omkit3/CAMERA-TRIAL.md`; the OM Kit card's steps 8 to 15 are the next one.

## Active work

1. Card 0041 waits for the owner's test. Then one answer on each pull request with the results of both cards, with e445675 pushed to
   Settings and profile.
2. New Studio (the strip, D81-D105): keys and cases in `omkit3/STRIP-TEST-PLAN.md`. `ui = classic` goes once it is signed off.
3. Branch `claude/project-thread-mnb854` holds patches 0032-0041 and the new Studio (it continues `qrkgxt`, `6z22f0`, `xponuh` and
   `i7uf63`). Not on `main` yet: merge once the camera test passes.
4. OM Kit upstream PRs, from the fork `xulfr/omkit`. Merged: Registry, Fixes, Hook broker, Boot, Extensions and events, Safe
   mode. Open drafts: Drawing (#20, be064aa) and Settings and profile (#21, 2eaa7d5), reviews answered 22 December. Both wait for
   our camera result, to be posted on each. The second to merge needs `main` merged in again (`drv_offers`).

## Open

- First start after a USB Storage copy shows the old files: fixed in patch 0040 (D99), on card 0041, to be camera-tested. The copy that
  puts 0041 on still needs one more switch-off ([research](research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)).
- A shot before the core loads (about the first 1-2 s) keeps the camera's own look. Only a loader change could fix it,
  and none is planned.
- The alpha release waits for the owner's go (above).
- Not built: the GND effect.

## Validation needed before a card goes to the owner

- `python3 omkit3/build.py OUT --test`, then only the OM-Emu cases that `python3 omkit/emu/pick.py` prints for what changed
  ([docs/TESTING.md](docs/TESTING.md), "A trial card"). Not the whole set.
- Emulator-tested to: this file's commit, on card 0041 (`dd836365`, then the HSL tap fix, `4d98e270`): 25 strip cases that D102 to D105 touch,
  not the whole set. 23 pass on `dd836365`; `gen-hsl-wheel` found the tap fault and `gen-fx-colour` a fault of the test tool. After the
  fixes both pass on `4d98e270`, and `grade-hue-touch` and `touch-more` again. `run_pmto`, `run_scp` and OM Kit's own ran on the first 0041 (`cf16fc67`) only.
  Replace it with each tested card's commit.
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
