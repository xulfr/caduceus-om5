# OM-5 firmware development handover

State at 2026-12-28. Keep this file under 100 lines and replace what changes: every session reads it, and rereads it
on every step. Dated evidence goes to an archive page or a topic document.

## Where the work is

- **Current line: `omkit3/`**, Caduceus on OMKit: core patches, the CADDRV extension and native modules. `main` (the alpha) is on
  OMKit 0.3.0; branch `claude/project-thread-k2aaus` moves it to OM Kit `main` at `46af8e3` (0.4.0) with 5 patches in place of 41.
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
- **Card 0041** (`dd836365`; `4d98e270` is the same with the HSL tap fix, the base of the alpha release): 0039 and D98 to D105. **Not camera-tested** step by step.
- **OM Kit card** (`omkit-both-prs-e4f33a4-debug.zip`, SHA-256 `e8e4994f…91ba`): OM Kit alone with both open pull requests, for the checks
  Studio has no place for (film look, Live ND alone, the cursor leaving a drawing). **Not camera-tested.**
- **The combined card** (`caduceus3-0055-12ebc33a-debug-effects-strip.zip`, SHA-256 `f927d0c3…1665`, branch `claude/project-thread-k2aaus`): the alpha's Studio on OMKit 0.4.0
  (D106-D110), OM Kit's film presets (D111, D112), look files from the OM-3 and the E-P7 (D113, D114). **Not camera-tested.** Its list is the first section of
  `omkit3/CAMERA-TRIAL.md`; card 0041's is the next one. It replaces cards 0054 (`edc8a541`), 0055 (`d2baf0ac`) and `0041-looks` (`407c6b40`), none of them camera-tested.
- **Card 0056** (`caduceus3-0056-f19f827a-debug-effects-strip.zip`, branch `claude/project-thread-zkf4th`, SHA-256 `8ac539ec…8dec`): the combined card with patch 0056, Star Light's colour and
  rays and a Clarity that darkens (D115, D116), and without the picture modes unticked in the camera's menu (D117). It takes the place of the combined card and of
  0056-`81c2cf8b`; steps 14 to 17 are new. **Not camera-tested.** OM-Emu's `rawfx` (its pull request 4) needs a small change to run `FXN.DSP`.
- **The photo card** (`caduceus3-0057-fc88f5a3-debug-effects-strip.zip`, branch `claude/project-thread-977lcz`, SHA-256 `cc9d7b40…1161`): card 0056-`f19f827a` with a saved photo
  in place of Live View in Studio (patch 0057, D118, D119) and recipes on a RAW in Play (D120; D118 on its own branch). Steps 18 to 38 of `omkit3/CAMERA-TRIAL.md`. **Not
  camera-tested.** It replaces 0056-`13fcebd5` (`claude/project-thread-lh8t9v`) and 0057-`6b5b250d` (`claude/project-thread-3d7fuz`), one feature each.
- **Card 0061** (`caduceus3-0061-1b209dcd-debug-effects-strip.zip`, branch `claude/project-thread-m0d1pr`): the photo card with two fixes, "Saving to card" goes by itself (D150) and no pink halo at
  negative clarity (patch 0061, D151). Steps S1 to S3 of `omkit3/CAMERA-TRIAL.md`. **Not camera-tested.**

- **Photos that remember their recipe** (`caduceus3-0057-0b9c9c59-debug-effects-strip.zip`, branch `claude/project-thread-sscdhe`, SHA-256 `2f03e3c0…2e7b`): the photo card with the recipe in the EXIF comment of
  each new photo, taken off in Studio's photo view (D130-D134; no core patch). Steps 39 to 46 of `omkit3/CAMERA-TRIAL.md`. **Not camera-tested.**
- **One card in several cameras** (`caduceus3-0060-e5b26db3-debug-effects-strip.zip`, branch `claude/project-thread-0nr5am`): the photo card with patch 0060: the looks of the OM-3 and the
  E-P7 read in `OM3MOD` and `EP7MOD` (D140-D142, CADCOLOR 0.70). Steps C1 to C9, the first section of `omkit3/CAMERA-TRIAL.md`. **Not camera-tested.** Made beside other
  branches of the same day, to be combined.

## Active work

1. Card 0056 (the combined card with the effect fixes) or the photo card, which holds it, waits for the owner's test. Its branch is merged to `main` only on the owner's go-ahead; merging also puts the new LookLab live.
2. New Studio (the strip, D81-D105): keys and cases in `omkit3/STRIP-TEST-PLAN.md`. `ui = classic` goes once it is signed off.
3. OM Kit upstream PRs, from the fork `xulfr/omkit`: all merged but the rescue, #23, which waits for review. If its rule changes,
   replace `patches/0050` (D107).
4. A library with an edited film in it is format 5: only CADCOLOR 0.66 and later (cards 0055 and 0056) read it. LookLab never opens the library, only look
   files. The developer tool `tools/profile-studio/camera-copies.mjs` takes formats 2 to 4: open work.

## Open

- First start after a USB Storage copy shows the old files: fixed in patch 0040 (D99), on card 0041, to be camera-tested. The copy that
  puts 0041 on still needs one more switch-off ([research](research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)).
- A shot before the core loads (about the first 1-2 s) keeps the camera's own look. Only a loader change could fix it,
  and none is planned.
- Not built: the GND effect.

## Validation needed before a card goes to the owner

- `python3 omkit3/build.py OUT --test`, then only the OM-Emu cases that `python3 omkit/emu/pick.py` prints for what changed
  ([docs/TESTING.md](docs/TESTING.md), "A trial card"). Not the whole set.
- Emulator-tested to: `0ec79fa` (0057-`0b9c9c59`, 2026-12-28, OM-Emu `main`): `raw_edit.py`'s nine cases on the packed card, among them the new `shot` (the recipe's note through the camera's own
  parameter reader and EXIF builder) and `noted` (a photo with a note in Studio), the 21 strip cases `pick.py` gave since `c4b6c1b`, `omkit-cadkeyt-keys`, `omkit-camera-card`,
  `studio-scp-natural`, `-timeout`. `omkit-camera-stillsfx` passes on `fix/e148-ipi-stride` alone. The whole set last ran at `cb92787`
  (v0.3.0-alpha1). Replace it with each tested card's commit.
- Emulator-tested to: `c4b6c1b` (the photo card, 0057-`fc88f5a3`, 2026-12-27, OM-Emu `main`): `raw_edit.py`'s seven cases, among them the new `after-photo` (a photo in Studio, then the
- Emulator-tested to: `e7e488b` (card 0061-`1b209dcd`, 2026-12-28, OM-Emu `7b8ada8`): the 21 strip cases `pick.py` gave with `gen-options-mono` and `gen-saves-each-way`, `omkit-camera-card`, `studio-scp-natural`,
  OM Kit's `good`; clarity in `rawfx`. Before it `c4b6c1b` (the photo card, 0057-`fc88f5a3`, 2026-12-27, OM-Emu `main`): `raw_edit.py`'s seven cases, among them the new `after-photo` (a photo in Studio, then the
  RAW edit in the same session; `effects` and `after-photo` on the packed card), the 25 strip cases `pick.py` gave since `f758d92` with `gen-photo` and `gen-photo-none`,
  `omkit-cadkeyt-keys`, `omkit-camera-card`, `studio-scp-dest`, `-natural`, `-timeout`; `omkit-camera-stillsfx` passes on `fix/e148-ipi-stride` alone. The whole set last ran at `cb92787`
  (v0.3.0-alpha1). Replace it with each tested card's commit. Since then, for patch 0060: the 9 strip cases `pick.py` gave (two new, `look-folder-om3`, `-ep7`), `omkit-camera-card`,
  `studio-scp-natural`, and `omkit/emu/usb_looks.py` (4 cases: a look file changed over the USB cable).
- Emulator-tested to: `640084e` (Studio's speed and faults, core patch 0062, D160 to D168, 2026-12-28): the 26 strip cases `pick.py` gave since `c4b6c1b`,
  `omkit-camera-card`, `studio-scp-natural`, OM Kit's own `good`, `mod`, `modagain`, `modfail`, and `raw_edit.py`'s seven on the packed card (OM-Emu `main`, `OM_FW_DIR`
  = the folder of the firmware file). Not in a card yet. Before it: `c4b6c1b`, the photo card. The whole set last ran at `cb92787`
  (v0.3.0-alpha1). Replace it with each tested card's commit.
- Known: `run_scp` passes 9 of 11. The two failures are stale expectations and fail the same way on the 0.2.0 build.

## Tools

- MN10300 compiler: `python3 tools/dev/mn10300.py ensure` (a prebuilt copy from the private cache, or a build).
- Ghidra: `python3 tools/ghidra/cache.py ensure` ([workflow](tools/ghidra/README.md)), about a minute.
- Official firmware: `python3 tools/fetch_stock.py E148` (SHA-256 starts `9de5d77e`). Never commit it.
- OM-Emu: `xulfr/om-emu`, `main` (`7b8ada8`, 2026-12-26): runs our cases but `omkit-camera-stillsfx` (branch `fix/e148-ipi-stride`, `bdb3347`: on `main` the grain mask's log line does not come), and `emu/bin/session.mjs --c3d native` draws Studio's real screens.
- Tests: [docs/TESTING.md](docs/TESTING.md).

## Rules that bind this work

- The owner does all flashing and camera tests. Nothing is camera-tested without the owner's evidence.
- Find root causes; no new timing guards.
- No releases and no force-push without explicit approval. No stock or full patched firmware in the repository.

Older state: [21 December](docs/archive/HANDOVER-2026-12-21.md) (rounds 62-65, base build),
[10 December](docs/archive/HANDOVER-2026-12-10.md), [the rest](docs/INDEX.md).
