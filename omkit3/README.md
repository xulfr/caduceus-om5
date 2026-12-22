# Caduceus on OMKit 0.3.0 (omkit3/)

The 0.3.0 line, built ahead of Necro's review of the extension proposal (omkit3/DECISIONS.md for every choice).
Nothing here has run on a camera. `omkit/` (the 0.2.0 line) is unchanged and still builds.

- `OMKIT_PIN` - OMKit `main` at `cb0eab7` (v0.3.0 + LIVEND).
- `patches/` - the core queue, anonymous (author `caduceus-omkit`), each an upstream PR candidate:
  0001-0004 the proposal (service registry API 23, hook broker and taps, platform extensions, named events API 24);
  0005-0014 general fixes (log flush, USB storage, power states, frozen-state rescue, grain index, CREATPRF boot,
  boot timing); 0015 the ISP owner's extras (API 25); 0016-0017 the om5m2 picture mode write/read and drawing
  (superseded in 0018: taps became named events, pm_draw the general `core.draw` service); 0018 nsud-dev's review
  (extension API 4: declared claims in the extension's header, one owner per raw site, no release after a commit,
  `word_set` with the cache rule, section ready bits, other loaders' claims, safe mode and the try file, a RAM region
  registry; events `om5m2.ui_*` from core's driver, services `core.draw` and `om5m2.still`); 0019 `tools/hookcheck.py`;
  0020 `core.stills_fx`, the look's grain, Bloom and Halation on another kind of still (D43); 0021 its version 2, the
  masks (vignette, Pin Hole, White Edge, Shade, Frame) and the Monochrome Profiles (D46, D47); 0022 `core.stills_ready`,
  a still's development waits for its holders' settings (D49-D51); 0023 the full-screen drawing without the firmware's
  range cache routine (D52, the photo walk restarts); 0024 INFO as om5m2's safe key instead of the half-press (D53) and
  the last run's stills holders held from core's start (D54); 0025 Necro's review part 1 (extension API level per
  platform, third-party flag, the start record, `om5m2.settings`, saved cells refused; D56-D58) and the last profile in
  force from core's start (D55); 0026 the profile's picture mode rebuilt at the GUI's first read (D59) and Necro's
  review part 2 (names, copied service tables with refusals, guard marks; D60); 0027 `core.stills_fx` version 3:
  clarity, the effects' shape steps, Star Light, Soft Focus and Blur (top/bottom, left/right) from the RAW (D61-D66).
  0028 from the owner's 0027 log: profile gradation back to 1 (contrast), Live View published at the rebuild (fast mono
  shot), first profile pictures under a screen (D68, D69, D72); CADCOLOR's mono Effects tab, the held lend chosen and
  pack-card's stale-build check (D67, D70, D71).
  0029: the profile and the stills hold first at core's start, no log card writes before them (D73); CADDRV's claim
  before the effects' setup and a control panel carousel opened early taken as a late entry (D74).
  0030: profile gradation 0 (Normal) again, so Contrast acts on shots; the Tone curve draws Contrast; mono Tone keys as colour (D75, D76).
  0031: Necro's review of the registry PR (OM Kit #7): mkmod refuses the platform's name, service docs and the int rule (D77).
  0035: safe mode without the last run's profile and stills hold (D91).
  0036: the fourth OM Kit review round (Drawing, Settings and profile) and safe mode as it goes upstream (D92).
  0037: the stills effects' files read after the modules, one a pass of the core loop; the modules' first periodic calls at
  once: Studio can open 1-2 s sooner after power-on (D94).
  0038: one card write before the last run's profile is in, for a fast first shot (D95).
  0039: a run whose OMKIT folder was replaced over USB logs to the new one (D97).
  0040: nothing is written while a computer has the card, and the camera restarts when its OMKit files were replaced (D99).
  0041: a first still that waits for its effects gets their files, and the effects' memory is asked for with the last run's
  profile (D100).
- `UPSTREAM-ORDER.md` - the order of the PRs to Necro once the camera trial is done.
- `ext/caddrv/` - CADDRV, the Caduceus platform extension (`OMKIT\EXT\CADDRV.OMX`): picture mode keys and control
  panel entry, visits, profile writes and reads, picture mode picks and names, the screen timeout, stills sharpness.
  `caddrv.h` is its public side (service `caddrv.ui`, events `caddrv.pm_key`, `caddrv.pm_entry`,
  `caddrv.prof_change`).
- `modules/` - CADCOLOR, CADWB, CADPMTO and the test modules CADKEYT, CADDRAWT as native 0.3.0 modules: OMKit's API,
  CADDRV's service `caddrv.ui` (`caddrv_find`) and its named events. Forked from `omkit/modules` (the 0.2.0 line) on
  2026-12-17; changes there are ported by hand (DECISIONS.md D27).
- `cards/` - the OM-Emu and camera cards, `[extensions] CADDRV = on`, LIVEND in place of CADND.
- `build.py OUT --test` - checkout, host and module tests, core, CADDRV, modules, card folders, manifest.
- `pack-card.py OUT card.zip [--debug] [--effects on]` - a camera trial ZIP (card folder, trial INI with Studio off, `CAMERA-TRIAL.md`, SHA256SUMS.txt) into `trial/` (not committed).

## Status (2026-12-17)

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
  The plan behind the cases: `STRIP-TEST-PLAN.md`.
