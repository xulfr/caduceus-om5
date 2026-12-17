# Caduceus on OMKit 0.3.0 (omkit3/)

The 0.3.0 line, built ahead of Necro's review of the extension proposal (omkit3/DECISIONS.md for every choice).
Nothing here has run on a camera. `omkit/` (the 0.2.0 line) is unchanged and still builds.

- `OMKIT_PIN` - OMKit `main` at `cb0eab7` (v0.3.0 + LIVEND).
- `patches/` - the core queue, anonymous (author `caduceus-omkit`), each an upstream PR candidate:
  0001-0004 the proposal (service registry API 23, hook broker and taps, platform extensions, named events API 24);
  0005-0014 general fixes (log flush, USB storage, power states, frozen-state rescue, grain index, CREATPRF boot,
  boot timing); 0015 the ISP owner's extras (API 25); 0016 the om5m2 taps CADDRV uses.
- `ext/caddrv/` - CADDRV, the Caduceus platform extension (`OMKIT\EXT\CADDRV.OMX`): picture mode keys and control
  panel entry, visits, profile writes and reads, picture mode picks and names, the screen timeout, stills sharpness.
  `caddrv.h` is its public side (service `caddrv.ui`, events `caddrv.pm_key`, `caddrv.pm_entry`,
  `caddrv.prof_change`).
- `shim/shim030.c`, `sdk020/` - CADCOLOR, CADWB, CADPMTO (and the test modules) from `omkit/modules`, unchanged,
  built against the 0.2.0 queue's API and handed a table of that layout at run time.
- `cards/` - the OM-Emu and camera cards, `[extensions] CADDRV = on`, LIVEND in place of CADND.
- `build.py OUT --test` - checkout, host and module tests, core, CADDRV, modules, card folders, manifest.
- `pack-card.py OUT card.zip [--debug]` - a camera trial ZIP (card folder, trial INI with Studio off, `CAMERA-TRIAL.md`, SHA256SUMS.txt) into `trial/` (not committed).

## Status (2026-12-17)

- Host: OMKit's host tests (release and debug, with the new groups for services, the broker, extensions, named events and the ISP extras), `test_mkmod`, the modules' own tests - pass (`build.py --test`).
- OM-Emu (`omkit/emu/run_pmto.py`): module-off, cadpmto, cadpmto-tampered, cadkeyt-keys, camera-card, cadwb-wb pass; caddrawt-draw fails as expected (no drawing yet, D16).
- Not done: CADDRV's drawing (Studio's screens, the strip, touch), so the trial cards have Studio off (D21).
- First camera trial: `CAMERA-TRIAL.md` (boot time, quick picture's look, Picture Mode keys and names).
