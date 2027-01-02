# OM-5 firmware development handover
State at 2027-01-01. Keep this file under 100 lines and replace what changes: every session reads it, and rereads it
on every step. Dated evidence goes to an archive page or a topic document.

## Where the work is

- **Branch `claude/next-alpha`** holds all open work towards the next alpha (D260): start from it. Nothing of it is on `main`; merging waits for the owner.
- **Current line: `omkit3/`**, Caduceus on OMKit 0.4.0 (`main` at `46af8e3`): core patches, the CADDRV, CADFIND and CADBIRD extensions and native modules. `main` of this
  repository (the alpha) is on OMKit 0.3.0. [README](omkit3/README.md) for layout and status, [DECISIONS.md](omkit3/DECISIONS.md) for the reason behind a choice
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
- **Card 0039** (`caduceus3-0039-e9e70cf5-debug-effects-strip.zip`, SHA-256 `0a430e65…6541`): camera-tested by the owner 2026-12-22
  17:23: most of it works, no restarts reported; faults: Studio closed once after power-on, the first photo without glow (D100), Colour
  grade unclear (D101). The lone slider was dropped (D98).
- **Card 0041** (`dd836365`; `4d98e270` is the same with the HSL tap fix, the base of the alpha release): 0039 and D98 to D105. **Not camera-tested** step by step.
- **Card 0056-`f19f827a`** (branch `claude/project-thread-zkf4th`): a tester builds from that branch: do not change it. **Not camera-tested.**
- **The one card** (from `claude/next-alpha`; takes the place of every card between 0054 and 0081, of `engine`, `subject` and `bird`): **not camera-tested.** What to test:
  `omkit3/CAMERA-TRIAL.md`, one list. The older lists: `docs/archive/CAMERA-TRIAL-2026-12-30.md`. It is finished when the trained BIRD is on it.

## Active work

- **For the next card, pushed, on no card** (the owner, 2 January: no new card until their other tweaks are in): Play hides Studio (D460; CADDRV 0.15, CADCOLOR 0.93, `caddrv.ui` 15), branch
  `claude/project-thread-7854ub`, from `8em5be` `6ff8838`. **Not camera-tested**; the check is P in `omkit3/CAMERA-TRIAL.md`.
  Ran: all host tests; the 24 strip cases `pick.py` gives since `6ff8838`, with `play-hides`; all 14 of `raw_edit.py`; `omkit-camera-card`, `omkit-cadkeyt-keys`, `studio-scp-natural`, `studio-scp-timeout`.
0. **The one card now: `caduceus3-0088-cd6766b6-busy-fix-next-alpha.zip`** (SHA-256 `61808835…cc29`), branch `claude/project-thread-8em5be`: start from it. `0088-9036477e-studio-in-play` with one fault fixed: **Update preview on a RAW in Play froze the camera at "Busy"** (the owner, 2 January, twice; D397; do not use Play's Studio on `9036477e`, `da806c0f`, `b5d601f3` or `fa09e763`). CADDRV 0.14, CADCOLOR 0.92, `caddrv.ui` 14. **Not camera-tested.** Host tests: all. Emulator: all 13 of `raw_edit.py` on the packed card, now with the camera's "Busy" in them; the rest under "Emulator-tested to". `9036477e` was `da806c0f` plus: Studio opens by itself from Play's RAW Data Edit, whose entry Current is called Studio (D395); a press let go about where it went down is a tap, in Studio (D435) and on that Yes / No (D396).
   **The card before: `caduceus3-0088-da806c0f-groups-next-alpha.zip`** (SHA-256 `89d97e25…fe87`): the card below plus groups, films among the recipes, Parts and the seven tools (D430 to D434), item 7's recipe files and films (D341, D342, D410 to D413), the fixes for issue 39 (D450 to D452); branch `claude/project-thread-3x7td4`, which has `8em5be`, `52xg6s` and `xfu7w1` in it: start from it. CADCOLOR 0.90. **Not camera-tested.** Host tests: all. Emulator: on the packed card all 13 of `raw_edit.py` and `studio_raw.mjs` plain, `colour`, and `off` with `photo_raw = off`; `omkit-camera-card`. All strip cases, rewritten for the new lists and places (`gen-groups`, `gen-films`, `gen-parts` are new), `studio-scp-natural`. At most use the arena has 146 KB free (a RAW in Studio).
   **The card before: `caduceus3-0088-fa09e763-raw-studio-next-alpha.zip`** (SHA-256 `391b6619…f474`): the card below plus Studio over a RAW's preview in Play (D390 to D394, core patch 0088, CADCOLOR 0.87, CADDRV 0.12, `caddrv.ui` 13; branch `claude/project-thread-8em5be`). **Not camera-tested.** Host tests: all. What ran in the emulator: "Emulator-tested to" below.
   **The card before: `caduceus3-0087-f66eac63-photo-update-next-alpha.zip`** (SHA-256 `979f66d4…23aa`): `0087-26f44182-raw-animals` (the way back) plus quicker editing on a saved photo (D380 to D382, CADCOLOR 0.85, CADDRV 0.10, `caddrv.ui` 11; branch `claude/project-thread-0gmlaa`, which has `claude/next-alpha` `0052dd9` in it): photos looked through as in Play, a soft picture first, edits shown when the red record button is pressed. **Not camera-tested**; its times are estimates.
   **The card before: `caduceus3-0087-26f44182-raw-animals-next-alpha.zip`** (SHA-256 `7621bd85…21c2`): `0085-b183a23e` (the way back) with CADFIND 0.13 (the network in eight runs D360, no switch-off D350-D352, OM-3 frames, sign and arrow pad D370-D372), core patches 0086 (the crops' signs, D340) and 0087 (a saved photo's tables, D343), `photo_raw = on` (`--photo-raw on`, at the owner's word, list test 6, D183) and a first `ANIMAL` detector (boxes only, one run a pass, not eight). Pack with `--find` `engine-files-pieces` and `ANIMAL.BIN`, `ANIMAL.DSP` beside them. The RAW view never had 0087's fault: the camera builds its tables itself from S (`rawshot.h`), `drv_photo_tables` serves the JPEG view alone (read in the code). Cards of the same day before it: `0086-7bbb5b19` (`3e1c13bf…3a76`) and `-raw` (`ea7993ae…191f`). **Not camera-tested.**
   **The card before, with the refined bird model** (`caduceus3-0085-b183a23e-next-alpha.zip`, SHA-256 `69d42753…eb5a`): `0085-6dcc311c` (the way back) with the refined `BIRD.BIN` and CADFIND 0.11 (D339), nothing else. **Not camera-tested.** `0085-6dcc311c` (SHA-256 `419feca8…4e4c`): `0085-3079c40c` (the way back, item 1) with CADCOLOR 0.84, nothing else: the front dial for a recipe's actions and the sweep (D337), the larger tools' row (D338). **Not camera-tested.**
1. **The card before, with the way round Studio the owner chose on 1 January** (`caduceus3-0085-3079c40c-next-alpha.zip`, SHA-256 `c084e184…86c1`), on `claude/next-alpha`: `0085-77655bee` (the way back) with CADCOLOR 0.83 (D336), nothing else. **Not camera-tested.** Keys and screens: `omkit3/STRIP-TEST-PLAN.md`. `0085-77655bee` is `0085-73cf819d` with CADFIND 0.10 (D335, the white frame through half-press). `0085-73cf819d`, the round-two bird model: tried by the owner on a video on a monitor, 1 January ("working pretty well", tracks a bird behind branches; no log, card not named). It is `0085-de9039f7` (the way back) with the new `BIRD.BIN` and `BIRD.DSP` and CADFIND 0.9 (the start and keep scores, D334), nothing else.
   It takes the place of `0085-06953373` (debug, effects, the bird and eye model of 31 December): `0084-ee7ba2fa` plus the lock button and S-AF on the bird (D310-D314, core patch 0085), a head box read when a model has one (D304), bigger tool signs (D320), four recipe faults (D330-D333), release notes and guides. CADCOLOR 0.81, CADFIND 0.8, CADBIRD 0.3 (these two from one build only). **Not camera-tested**; `0084-ee7ba2fa` was not either. **On `20008dbd` the detector worked** (31 December 18:51: every engine check right, 18.6 ms a pass, frames on birds). One list: [CAMERA-TRIAL.md](omkit3/CAMERA-TRIAL.md). A new model: swap `BIRD.BIN` and `BIRD.DSP` in the `--find` folder, `self_check.py`, set FIND_START and FIND_KEEP again. [Frames](research/OM5II-BIRD-FRAMES-FOCUS-2026-12-31.md), [lock and S-AF](research/OM5II-SUBJECT-SELECTION-2026-12-31.md).
   The crops are in the camera's own Image Aspect since core patch 0084 (D280-D282), no longer in Studio: `omkit/emu/aspect.mjs` walks them.
   `claude/next-alpha` is merged to `main` only on the owner's go-ahead; merging also puts the new LookLab live. Until then `python3 tools/looklab_onefile.py OUT.html` makes it as one file.
   Pack: `python3 omkit3/pack-card.py OUT card.zip --debug --effects on --find DIR`, DIR with `FRONT.DSP` (`tools/nn/front.py DIR`), `PROBE.DSP` (`tools/nn/probe.py DIR`), `BIRD.BIN`, `BIRD.DSP`; `tools/nn/encoding_check.py` on them first.
2. New Studio (the strip, D81-D105): keys and cases in `omkit3/STRIP-TEST-PLAN.md`. `ui = classic` goes once it is signed off.
3. OM Kit upstream PRs, from the fork `xulfr/omkit`: all merged but the rescue, #23, which waits for review. If its rule changes, replace `patches/0050` (D107).
4. One recipe file and the Film list (D270-D273, D290-D293): `OMKIT/CADCOLOR/RECIPES.TXT`, which Studio (`recfile.c`) and LookLab (`looklab/photocode.js`) both read and write. A change to one side:
   run `tests/bank_test.cjs` and `test_archive.c`, which share `recipe_file.h`. `tools/profile-studio/camera-copies.mjs` and `tools/migrate_legacy_card.py` know only the older libraries.
5. Films and recipes taken apart (`claude/project-thread-40cxky`, from `claude/next-alpha`; CADCOLOR 0.85, D341, D342): the engine, the recipe file and LookLab are done and host-tested; its screens are item 0's; not camera-tested. Screens use `ws_shown`, `ws_edit`, `ws_part_*` (`workspace.h`) and `ff_take`, `ff_source`, `ff_has` (`filmfit.h`). Same branch: core patch 0087, a saved photo's tables in Studio (D343). On the next card: a saved photo with a film in Studio against the same film in Live View, and Highlights and Shadows on it.
6. LookLab's LUT import: `.cube` files, stacked at a strength each. `looklab/isp.js` (the colour stage, block and file), `fit.js` (OMKit's ISP fitter ported), `lut.js`, `lut-ui.js`; `tests/lut_test.cjs`. **Not camera-tested.**
7. Films, LUTs and recipes as one (`claude/project-thread-52xg6s`: the newest card's branch `0gmlaa` with items 5 and 6 merged in; CADCOLOR 0.86, D410-D413): a recipe carries its film in `RECIPES.TXT` (format 2, `film.h` `film_carry`), LUTs have slider values, LookLab has one list and one colour model (`tables.js`, `sliders.js`, `films.js`, `filmpack.js`; `tests/film_test.cjs` and `test_carried.c` share `film_lines.h`, made by `node tests/film_test.cjs lines`). **Not camera-tested**; the screens for a film's parts are item 0's.

## Open

- `photo_raw` becomes on by default once steps R1 to R9 pass on a camera: a photo taken while a RAW is developed is not proven safe (D183).
- First start after a USB Storage copy shows the old files: fixed in patch 0040 (D99), on card 0041, to be camera-tested. The copy that
  puts 0041 on still needs one more switch-off ([research](research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)).
- A shot before the core loads (about the first 1-2 s) keeps the camera's own look: a loader change, not planned.
- Not built: the GND effect.

## Validation needed before a card goes to the owner

- `python3 omkit3/build.py OUT --test`, then only the OM-Emu cases that `python3 omkit/emu/pick.py` prints for what changed
  ([docs/TESTING.md](docs/TESTING.md), "A trial card"). Not the whole set.
- The card itself, with the trained model (its engine check taken out, which OM-Emu cannot run): `studio_raw.mjs` plain, `colour` and `off`, `omkit-camera-card`. The model's own check passed in fenykl's engine emulator.
- After it, for the cards `78bb1ab8`, `9c5a2235` and `20008dbd` (the last: the engine programs alone, no camera case again) (CADFIND and the detector's programs only): `apply`, `looks-tabs`, `menu-shooting`, `saves`, `omkit-camera-card`, `find_controls.mjs`, and a start after a run that ended while a detector was tried (it stays off, and can be chosen again). The steps after the first engine question run on a camera alone. Its programs: `encoding_check.py`, `front_check.py`, `detector_check.py`, `self_check.py`.
- Card `0087-f66eac63`: the host tests of CADCOLOR, CADDRV, CADFIND and CADBIRD; the 25 strip cases `pick.py` gives since card 0086's branch, `omkit-camera-card`, `omkit-cadkeyt-keys`, `studio-scp-natural`, `studio-scp-timeout`; on the packed card `studio_raw.mjs` plain, `colour` and `off`. All ok. Not run: OMKit's own host tests (no core change but 0087), `photo_tables.mjs`.
- Card `0085-b183a23e`: CADFIND's host tests, `encoding_check.py`, `find_frames.mjs`, `find_select.mjs`; nothing but CADFIND changed. Card `0085-6dcc311c`: all host tests; 62 of the 84 strip cases (those `pick.py` gives since `b55bde0` and the ones whose keys changed), all ok on the build. Card `0085-3079c40c`: all host tests; all 84 strip cases, `omkit-camera-card`, `studio-scp-natural`. Card `0085-77655bee`: all host tests; on the packed card `find_frames.mjs` (half-press and the camera's own points added), `find_select.mjs`; `apply`, `looks-tabs`, `menu-shooting`, `saves`, `omkit-camera-card`. OM-Emu runs no autofocus. The card with the round-two bird model (`0085-73cf819d`): all host tests; on the packed card `find_frames.mjs`, `find_select.mjs`, `find_controls.mjs` `panel`; the model's files with `encoding_check.py` and `self_check.py`. No other case: nothing else changed.
- The card with the new navigation (`0085-de9039f7`, SHA-256 `ef64b305…0412`; beside `0085-06953373` only CADCOLOR and the build name in the core differ): all host tests; all 84 strip cases on `0085-6c59a732`, which lacks one fix (a tap on Copy a tool in under the recipes opened it only the second time), four of them again with it; on the packed card `studio_raw.mjs` plain, `colour` and `off`, `raw_edit.py` `after-photo`, `noted` and `noted-old`. Not run: the detector's and SCP's (unchanged).
- The card of 1 January (`0085-06953373`, SHA-256 `7c9ec6ef…0e50`): all host tests; the 27 strip cases `pick.py` gave since `c01d65b`, `find_select.mjs`, `find_frames.mjs`, `find_controls.mjs`, `run_bird.py --case bird-right`, `aspect.mjs`, `studio_raw.mjs` plain, `omkit-camera-card`, `studio-scp-natural`, OM Kit's `ext` and `good`
  (OM-Emu `main` `7b8ada8`, `OMK_STRICT=0`; on OM Kit's pinned OM-Emu both stop at `0x60844186`, a read it does not model). Not run: `raw_edit.py`, `usb_looks.py`, `focus_stack.py`, `studio_raw.mjs` `colour` and `off` (their code is unchanged). The detector's files are `20008dbd`'s, byte for byte. OM-Emu has no autofocus: whether the lens goes to the bird is the camera's to show.
- Branch `claude/project-thread-52xg6s` (no card): all host tests, the 28 strip cases `pick.py` gives since `f20e318`, the new `carried-film`, `omkit-camera-card`, `studio-scp-natural`. Not run: `raw_edit.py`, `usb_looks.py`, `studio_raw.mjs` (a card with the detector).
- Emulator-tested to: `6ff8838` (card `0088-cd6766b6`: all 13 of `raw_edit.py` on the packed card; the 16 strip cases `pick.py` gave since `a66560c`, `omkit-camera-card`, `studio-scp-natural`). Before it, `424c347` (card `0088-da806c0f`: every strip case, those before `gen-stock-*` partly on `0088-b5d601f3`, which differs by one message; `raw_edit.py`, `studio_raw.mjs`, `omkit-camera-card`, `studio-scp-natural`). Before it, `8c070ad` (card `0088-fa09e763`: all 13 of `raw_edit.py`, `studio_raw.mjs` plain on the packed card; the 22 strip cases `pick.py` gave since `0a32c04`, and on `0a32c04` the 36 it gave since `f20e318`, `studio_raw.mjs` `colour` and OM Kit's `drawendhalf drawfull drawstrip good`; `omkit-camera-card`, `omkit-cadkeyt-keys`, `omkit-caddrawt-draw`, `studio-scp-natural`, `studio-scp-timeout`). Before it, `3d808f7` and core patch 0087 (card `0087-26f44182`: `photo_tables.mjs`, `gen-photo`, `gen-photo-none`, `omkit-camera-card`, `studio_raw.mjs` plain and `colour`, `find_controls.mjs`, `find_select.mjs`). Card `0086-7bbb5b19`: all host tests, the 16 strip cases `pick.py` gave and `gen-photo`, `omkit-camera-card`, `studio-scp-natural`, OM Kit's `good` (OM-Emu `main` `7b8ada8`); on the packed card `aspect.mjs`, `find_frames.mjs`, `find_select.mjs`, `find_controls.mjs`, `studio_raw.mjs` plain, `colour`, and `off` on the card without `-raw`. Not run: `run_bird.py`, `self_check.py` again. Before it, `62e62af` (card `0085-6dcc311c`). Before it, `b55bde0` (card `0085-3079c40c`). Before it, `d424a38` (card `0085-73cf819d`). Before it, that of `0085-de9039f7`. Before it, `5d0394c` (card `0085-06953373`). Before it, `c5e21c3` (card `0084-224648ff`): the 42 strip cases `pick.py` gives for Studio with the Film list, `raw_edit.py` and `usb_looks.py` (before CADFIND 0.4 was merged), `aspect.mjs` on the packed card, `studio_raw.mjs` plain, `colour` and `off`,
  `omkit-camera-card`, `omkit-cadkeyt-keys`, `studio-scp-natural`, `-timeout`, and OM Kit's eight cases without `ext`. Not run on it: `find_controls.mjs`, `focus_stack.py`, `omkit-camera-stillsfx`.
- Before it: `9235a05` (card `210bfdbb`, one recipe file): the 50 strip cases `pick.py` gave since `84830d4` (those the last Base and Copy from change does not reach, on the build before it), `raw_edit.py`,
  `usb_looks.py`, `studio_raw.mjs`, `omkit-camera-card`, `studio-scp-natural`. The detector's files are unchanged since `e401ee5` (the one card with the stand-in detector LIGHT, OM-Emu `main` `7b8ada8`): the 18 strip cases `pick.py` gave since `1214f3b` (all 47 for the combination on the build before
  patches 0082 and 0083), `find_controls.mjs`, `studio_raw.mjs` plain, `colour` and `off`, `raw_edit.py`, `usb_looks.py`, `focus_stack.py`, `omkit-camera-card`, `omkit-cadkeyt-keys`, `studio-scp-natural`, `-dest`, `-timeout`, and
  OM Kit's `ext`, `good`, `mod`, `modagain`, `modfail`, `prof`, `profback`, `profedit`, `profsafe` with `OMK_STRICT=0` (its strict memory check needs OM Kit's pinned OM-Emu). Not run: `omkit-camera-stillsfx`
  (on OM-Emu's `fix/e148-ipi-stride`). The whole set last ran at `cb92787` (v0.3.0-alpha1). Replace it with each tested card's commit. `studio_raw.mjs`, `raw_edit.py`, `focus_stack.py` and `find_controls.mjs` need `OM_FW_DIR` set.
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
