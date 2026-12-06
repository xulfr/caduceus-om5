# Studio from Picture Mode: first camera test (owner, 2026-12-06)

Card `868b1c05…f6`: patches 0001–0015, CADCOLOR 0.7 ([trial](../tools/profile-studio/FULLSCREEN-TRIAL.md)). The
owner's report plus [CORE.LOG](camera-logs/OMKIT-STUDIO-1-CORE.LOG). The log's runs before 11:27 used the earlier
card (API 32, CADCOLOR 0.6).

## Works (camera, owner)

- SCP → Picture Mode opens Studio full screen. Keys work, and MENU goes back to the camera's own screen.
- The log shows the expected sequence: `pm: entry N from the control panel`, `full screen started … out 720x480`,
  `the screen's own controls left out`, `full screen over`.
- An applied look switches the live colour tables. The log shows `color profile 2: look 3, Gold 200`, then
  `colour tables on`, then the camera's own tables when CP1 is chosen.

## Crash 1: the screen's timeout with Studio up

The owner left Studio up with no input. At about 30 s (CADPMTO) the screen went back, stopped responding for a few
seconds, then the camera restarted.

- **Cause (emu trace, inference for the camera).** The inactivity timer reaches the screen's action, where core's key
  hook sits, as event `0x972b` (d1 1). Patch 0014 passed it to the camera, which closed the screen with Studio's
  full-screen drawing still up. Patch 0014 had already moved OK off this path for the same reason: closing over the
  drawing left the C3D plane up in OM-Emu.
- **Emu.** OM-Emu, which runs no C3D, closes cleanly on this path (`run_scp.py` case `studio-scp-timeout`), so it
  cannot show the crash.
- **Fix, patch 0016.** With a visit open, the timeout takes the drawing down first, lets the screen draw itself again,
  and closes it 0.3 s later through its own timer, as OK does.

## Crash 2: moving between Colour Profiles just after Studio

The owner's steps:
1. SCP → Picture Mode on a Colour Profile.
2. MENU.
3. Move across to CP2.
4. Change the film with the dials.
5. OK.
6. Move across. The camera restarts, not every time, in either direction.

- **Log, run `3B7674D4`.** `the user chose colour 1` at 23198 ms, and `full screen over: kind tables back` only at
  23450 ms. The strip moved to another profile while the five C3D kind tables were still swapped to kind 7.
  - The next run starts with `the previous run … did not end with a power-off`.
  - Run `926BD886` ends the same way, its last line just after a full screen started on CP1.
- **Cause (inference).** After a visit ends, core keeps the tables swapped until our kind-7 drawing has been quiet
  for 400 ms. A strip move inside that window has the camera's strip drawing started as kind 7, with nothing of ours
  behind it. The window is about 0.3–0.5 s on the camera, which explains why the crash is not reproducible every time.
- **Fix, patch 0017.**
  - While the tables are on their way back, no Picture Mode key reaches the camera or a module. The drop is logged
    once.
  - The screen's timeout is armed again for 0.3 s.
  - On the camera a key in that window is lost; the drop lasts 1.5 s at most.
  - OM-Emu runs no C3D, so the tables come back at once there and the drop is not exercised. `studio-scp-quick` is
    only a no-crash check; the fix is camera-only.

## Not fixed yet: Picture Mode opened before Caduceus has started

The owner's report, with a second log ([CORE.LOG, 2](camera-logs/OMKIT-STUDIO-2-CORE.LOG)): opening SCP → Picture Mode
right after switching on, before Caduceus has loaded, means Studio never opens, even after going back to live view.
Switching the camera off and on fixes it.

- **Run `53D74D3F`.**
  - Core started late, at 3921 ms; it usually starts at about 2000 ms.
  - Every hook installed: `pm_entry`, `pm_key`, `prof_change`, then `ready, api 34`.
  - Nothing is logged after that, not even the power-off line every other run ends with.
- **Two explanations fit.** Either core's service loop stopped, or it held its card writes, log included, for the
  rest of the run (`power_writes_wait`: card busy, a picture just taken, a passing UI state, the lever).
- **The emulator does not decide it.** OM-Emu cannot open Picture Mode before core starts without stopping at a cache
  operation it does not model.
- **Next.** The same steps with the debug core (its record of the previous run is written at the next start).

## Open

- **Runs with no log lines.** `74EC2D51` (the earlier card) and `DE84EC2E` have no log line after `ready`, and the
  next run reports no power-off. This is probably the same state as the early Picture Mode case above.
- **A half-press while Studio is up.** It leaves through another hook; check it on the camera.
- **The end line.** `full screen over … ms after the end` printed the time since start. Fixed in 0017.
