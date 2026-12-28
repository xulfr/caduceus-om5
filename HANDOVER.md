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
- **Card 0056** (`caduceus3-0056-f19f827a-debug-effects-strip.zip`, branch `claude/project-thread-zkf4th`, SHA-256 `8ac539ec…8dec`): the alpha's Studio on OMKit 0.4.0 (D106-D110), film
  presets (D111, D112), look files from the OM-3 and the E-P7 (D113, D114), Star Light and Clarity (D115, D116), no unticked modes (D117). A tester builds from that branch:
  do not change it. **Not camera-tested.**
- **The combined card of 28 December** (`caduceus3-0070-25cdf6e6-debug-effects-strip.zip`, SHA-256 `695124e7…2daa`, branch `claude/project-thread-6tl57r`; replaces 0062-`2b23f20c`, branch ydtub0, after a review: D200-D203): 0056 with the photo features (D118-D120), photos that remember their recipe (D130-D134), one card in several
  cameras (D140-D142), the save line and the pink halo (D150, D151), Studio's speed and faults (D160-D168), the RAW preview in Studio, switched off (`photo_raw`, D121-D126, D183), and what they needed together (D180-D184). **Not camera-tested.** One list for all of it, the
  first section of `omkit3/CAMERA-TRIAL.md`. It takes the place of cards 0057-`fc88f5a3`, 0057-`0b9c9c59`, 0060-`e5b26db3`, 0061-`1b209dcd` and
  0058-`12642794`, whose branches (977lcz, sscdhe, 0nr5am, m0d1pr, dd9yrj; also 1c96qz) it holds.

## Active work

1. The combined card of 28 December waits for the owner's test. Its branch is merged to `main` only on the owner's go-ahead; merging also puts the new LookLab live.
2. New Studio (the strip, D81-D105): keys and cases in `omkit3/STRIP-TEST-PLAN.md`. `ui = classic` goes once it is signed off.
3. OM Kit upstream PRs, from the fork `xulfr/omkit`: all merged but the rescue, #23, which waits for review. If its rule changes,
   replace `patches/0050` (D107).
4. A library with an edited film in it is format 5: only CADCOLOR 0.66 and later (cards 0055 and 0056) read it. LookLab never opens the library, only look
   files. The developer tool `tools/profile-studio/camera-copies.mjs` takes formats 2 to 4: open work.

5. Subject Detection ([note](research/OM5II-SUBJECT-DETECTION-2026-12-28.md), D210-D217, branch `claude/project-thread-g7o9ih`, on top of the combined card): CADFIND runs a detector on Live View and
   draws its frame; a button function and a Super Control Panel cell choose it. **No bird detector is trained**: the trial card `caduceus3-0072-a89ccc4f-subject.zip` (SHA-256 `f7947f16…`, `omkit3/FIND-TRIAL.md`) has LIGHT, which finds a lamp. Next: the owner's
   camera tests in this order: the engine card `caduceus3-0063-ca29f924-engine.zip` (D177, D178), C-AF on a box (`caduceus3-bird-9cf0a328-right.zip`, [note](research/OM5II-BIRD-DETECT-2026-12-24.md)), then this card; and training on the owner's PC
   (`tools/nn/train`, [note](research/OM5II-BIRD-ENGINE-2026-12-28.md)). OM-Emu has no engine; nothing camera-tested.

## Open

- `photo_raw` becomes on by default once steps R1 to R9 pass on a camera: a photo taken while a RAW is developed is not proven safe (D183).
- First start after a USB Storage copy shows the old files: fixed in patch 0040 (D99), on card 0041, to be camera-tested. The copy that
  puts 0041 on still needs one more switch-off ([research](research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)).
- A shot before the core loads (about the first 1-2 s) keeps the camera's own look. Only a loader change could fix it,
  and none is planned.
- Not built: the GND effect.

## Validation needed before a card goes to the owner

- `python3 omkit3/build.py OUT --test`, then only the OM-Emu cases that `python3 omkit/emu/pick.py` prints for what changed
  ([docs/TESTING.md](docs/TESTING.md), "A trial card"). Not the whole set.
- Emulator-tested to: `f6dfb00` (`pick.py`'s 16 strip cases, `find_controls.mjs`, `omkit-camera-card`, `studio-scp-natural`, OM Kit's eight but `ext`), before it `427a55d` (card 0070-`25cdf6e6`, OM-Emu `main` `7b8ada8`): the 22 strip cases `pick.py` gave and `save-by-touch`, `raw_edit.py`'s cases, `studio_raw.mjs` plain, `colour` and `off`,
  `omkit-camera-card`, `studio-scp-natural`, OM Kit's own `good`, `prof`, `profback`, `profedit`, `profsafe`. Not run again since `accc56e`: `usb_looks.py`, `omkit-camera-stillsfx` (on OM-Emu's
  `fix/e148-ipi-stride`), `omkit-cadkeyt-keys`, `studio-scp-timeout`. The whole set last ran at `cb92787` (v0.3.0-alpha1). Replace it with each tested card's commit. `studio_raw.mjs` and
  `raw_edit.py` need `OM_FW_DIR` set to the firmware file's folder.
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
