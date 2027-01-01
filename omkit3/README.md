# Caduceus on OMKit 0.4.0 (omkit3/)

The current line. The folder keeps its name from the 0.3.0 base; omkit3/DECISIONS.md has the reason for every choice.
`omkit/` (the 0.2.0 line) is unchanged and still builds.

- `OMKIT_PIN` - OMKit `main` at `46af8e3` (0.4.0, core 1.48, API 26).
- `patches/` - the core queue, anonymous (author `caduceus-omkit`), cut fresh for this base (D106). The numbers start at
  0050 (D108):
  0050: the rescue of a frozen camera with the lever off, OM Kit #23's rule (D107; debug build).
  0051: guard marks on the module arena (D60).
  0052: nothing is written while a computer has the card, a replaced OMKIT folder is seen, and the camera restarts when its
  OMKit files were replaced (D97, D99).
  0053: `core.stills_fx` (grain, glow, halation, masks, clarity and the ART effects on the profiles' stills, D43-D66) and
  `core.stills_ready` (a still's development waits for its holders' settings, D49-D54), with the effects' files read after the
  modules, or at once for a still that waits (D94, D100).
  0054: a log line with the time of the first picture mode rebuild for a profile (D59; debug build).
  0055: `core.folder_read`, another module's folder read only: Studio reads the film presets in `OMKIT\FILMLOOK` (D111).
  0056: Star Light keeps a light's own colour and its vertical rays are single; clarity darkens as well as brightens, with a
  second mix program, `FXN.DSP` (D115, D116).
  0057: `core.photo`: photos in `DCIM` for reading, a picture under a drawing of the camera's renderer, and the camera's own colour
  tables for a picture mode as a block: Studio shows a saved photo in place of Live View (D118, D119).
  0060: `core.card_read`: files of a folder at the top of the card, read only, and a restart when a computer changes one that a module
  runs on: Studio reads the OM-3's and the E-P7's look files in `OM3MOD` and `EP7MOD` (D140, D141).
  0062: a module's checksum by the word and its relocations 4 KB at a time: a big module starts sooner (D168).
  0063: a module's relocations made by the word (D185). 0064: `core.photo` 3, memory for a module's own reckoning through the cache (D186).
  0070: the image memory's layout is written before its rebuild is asked for (D201).
  0071: `core.engine`, a module's own program on the image engine (D177).
  0072: `om5m2.ui_value`, an extension answers for a setting's value in the camera's screens (D213).
  0080: `core.crop`, photos in XPan, 21:9 and 5:4 (D220-D222); two records of core's store no longer share a key (D225).
  0081: `core.stills_fx` 4, a border on the photo and in Live View (D223).
  0084: the crops as values of the camera's own Image Aspect, in place of the service `core.crop` (D280-D282).
  0086: the crops' signs in the bar also when an extension (CADFIND) gives the camera its own copy of the bar's table (D340).
  0088: core.draw 2, a drawing over the preview of Play's RAW Data Edit (D393).
  The 41 patches of the 0.3.0 base are in the history up to v0.3.0-alpha1.
- `UPSTREAM-ORDER.md` - the order of the PRs to Necro once the camera trial is done.
- `ext/caddrv/` - CADDRV, the Caduceus platform extension (`OMKIT\EXT\CADDRV.OMX`): picture mode keys and control
  panel entry, visits, profile writes and reads, picture mode picks and names, the screen timeout, stills sharpness,
  a look on the RAW edit in Play (`raw.c`, D120) and a visit over it (D390).
  `caddrv.h` is its public side (service `caddrv.ui`, events `caddrv.pm_key`, `caddrv.pm_entry`,
  `caddrv.prof_change`, `caddrv.raw_edit`).
- `modules/` - CADCOLOR, CADWB, CADPMTO and the test modules CADKEYT, CADDRAWT as native 0.3.0 modules: OMKit's API,
  CADDRV's service `caddrv.ui` (`caddrv_find`) and its named events. Forked from `omkit/modules` (the 0.2.0 line) on
  2026-12-17; changes there are ported by hand (DECISIONS.md D27).
- `cards/` - the OM-Emu and camera cards, `[extensions] CADDRV = on`, LIVEND in place of CADND.
- `build.py OUT --test` - checkout, host and module tests, core, CADDRV, modules, card folders, manifest.
- `pack-card.py OUT card.zip [--debug] [--effects on]` - a camera trial ZIP (card folder, trial INI with Studio off, `CAMERA-TRIAL.md`, SHA256SUMS.txt) into `trial/` (not committed).

## Status (from 2026-12-17, newest last)

- Host: OMKit's host tests (79 release, 104 debug), `test_mkmod`, the modules' own tests, CADDRV's `test_claims` and
  `test_fx` - pass (`build.py --test`).
- OM-Emu `omkit/emu/run_pmto.py`: all 11 cases pass (stock, module-off, cadpmto, cadpmto-tampered, stock-keys,
  cadkeyt-keys, camera-card, camera-stillsfx, stock-wb, cadwb-wb, caddrawt-draw); "hooks: CADDRV: 19 sites in".
  camera-stillsfx: the profiles' subject and masks reach core's grain driver, and both stills-ready holders join and
  release (D45, D49; OM-Emu takes no still).
- `ext/caddrv/tests/test_claims.c`: `res/claims.txt` matches the code; OMKit `tools/hookcheck.py` on an OM-Emu dump of
  stock E148: the 3 jumps clean among 847,630 branches.
- OM-Emu `omkit/emu/run_scp.py` (Studio from the control panel, whole-screen drawing): 9 of 11 pass. studio-scp-mono-home
  and studio-scp-cp1 fail on the 0.2.0 line's build as well (their expectations predate home = cp and the current
  library); on cp1 the 0.3.0 line follows the case's steps (OK applies the look and goes to shooting), only the cells
  expected are home = cc's.
- Touch over Studio is in (D38, D42). Grain, glow and halation on Colour Profiles and Color Creator through
  `core.stills_fx` (D43); glow and halation only on the `-debug-effects` card (D44); masks and the ART effects Shade and
  Frame, and effects on Monochrome Profiles (D46, D47); stills ready per profile (D49-D51). Clarity, shape, Soft Focus,
  Blur and Star Light from the RAW (D61-D66; Star Light's FXO on the reduced grid has never run on a camera). Not made:
  GND only.
- First camera trial: `CAMERA-TRIAL.md` (boot time, quick picture's look, Picture Mode keys, Studio from the panel).
- **The new Studio (the strip, D81-D89), 2026-12-22, branch `claude/project-thread-egvqa4`: not camera-tested.** Drawing in
  `modules/cadcolor/stripui.h`, keys and touch in `stripkeys.h`; `[CADCOLOR] ui = classic` brings the old panels back.
  Host: all module, extension and core tests pass, `test_stripflow` with 20,000 random keys. OM-Emu: `run_strip.py` (62 cases; the faults it found are fixed, D90)
  passes; `run_scp.py` and `run_pmto.py` as before, `studio-scp-mono-home` and `studio-scp-cp1` still failing.
  Card 0039 (D93-D97, branch `claude/project-thread-qrkgxt`): host tests, all strip cases, `run_pmto.py` and eight of OM Kit's own
  start, profile and drawing cases pass; `run_scp.py` as before. Not camera-tested.
  Card 0041 (D98-D105, branch `claude/project-thread-mnb854`): host tests and the emulator cases `pick.py` gives for its changes. Not camera-tested.
  Card 0054 (D106-D110, branch `claude/project-thread-m6rsse`): the same Studio on OMKit 0.4.0. Host tests and the emulator cases `pick.py` gives (17 strip cases, `omkit-camera-card`, `studio-scp-natural`), with `omkit-camera-stillsfx` and `omkit-caddrawt-draw`, pass; OMKit's own emulator cases were not run. Not camera-tested.
  Card 0055 (D111, D112, branch `claude/project-thread-a9suse`): 0054 with the film presets. Host tests, the 27 strip cases `pick.py` gives, `films`, `omkit-camera-card` and `studio-scp-natural`. Not camera-tested.
  The combined card (D113, D114, branch `claude/project-thread-k2aaus`): 0055 with the look files of the OM-3 and the E-P7. Host tests and the emulator cases `pick.py` gives. Not camera-tested.
  Card 0056 (D115, D116, branch `claude/project-thread-grgbsu`): the combined card with patch 0056. Host tests, and the effects' programs run in OM-Emu's `rawfx`. Not camera-tested.
  Card 0056-`f19f827a` (D117, branch `claude/project-thread-zkf4th`): the same with the picture modes unticked in the camera's menu left out of Studio (CADCOLOR 0.67,
  CADDRV 0.2). Host tests and the emulator cases `pick.py` gives. Not camera-tested.
  Card 0057 (D118, D119, branch `claude/project-thread-3d7fuz`): 0056 with a saved photo in place of Live View (CADCOLOR 0.68). Host tests, the emulator cases `pick.py` gives and
  sessions of OM-Emu that draw the real screens. Not camera-tested.
  The photo card (D118-D120, branch `claude/project-thread-977lcz`): 0057 with the recipes on a RAW in Play (CADCOLOR 0.69, CADDRV 0.3). Host tests and the emulator cases
  for the two together. Not camera-tested.
  Photos that remember their recipe (D130-D134, branch `claude/project-thread-sscdhe`): the photo card with the recipe in each photo's EXIF comment (CADCOLOR 0.70, CADDRV 0.4, no new
  core patch). Host tests and the emulator cases for it. Not camera-tested.
  One card in several cameras (D140-D142, branch `claude/project-thread-0nr5am`): the photo card with patch 0060 (CADCOLOR 0.70). Host tests and the emulator
  cases `pick.py` gives. Not camera-tested.
  The combined card of 28 December (D180-D184, branch `claude/project-thread-ydtub0`): all of these, 0058 to 0062 (CADCOLOR 0.72, CADDRV 0.5); then its review (D200-D203, branch `claude/project-thread-6tl57r`), 0070 (CADCOLOR 0.73, CADDRV 0.6). Host tests and the emulator cases
  `pick.py` gives. Not camera-tested.
  Studio made leaner (D185-D192, branch `claude/project-thread-0eqrto`): the reviewed combined card with patches 0063 and 0064 (CADCOLOR 0.74), nothing new to see. Host tests and the
  emulator cases `pick.py` gives. Not camera-tested.
  A recipe's own ISO (D230-D234, branch `claude/project-thread-wqmwv1`): the combined card with it (CADCOLOR 0.74, CADDRV 0.7, no new core patch). Host tests and emulator cases
  (`recipe-iso`, `recipe-iso-mono`). Not camera-tested.
  The RAW preview card (D121-D126, branch `claude/project-thread-dd9yrj`): the photo card with a photo's own RAW in Studio (patch 0058, CADCOLOR 0.70, CADDRV 0.4). Host tests, the
  emulator cases `pick.py` gives, `raw_edit.py` and `studio_raw.mjs`. Not camera-tested.
  Focus stacking with more lenses (D250, D251, branch `claude/project-thread-sescr1`): the combined card with CADDRV 0.7 (`stack.c`). Host tests, `focus_stack.py` and the emulator cases
  `pick.py` gives. Not camera-tested.
  The plan behind the cases: `STRIP-TEST-PLAN.md`.
