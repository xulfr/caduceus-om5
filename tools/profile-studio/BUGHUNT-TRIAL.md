# Bug-hunt trial card (2026-12-07)

This card tests the bug-hunt fixes. Nothing on it has been on a camera before. It changes only files on the card
(OMKIT folder): no firmware is flashed, and there are no loader changes.

## What is new since redesign-11

- **Core patch 0026, the log.** A warning or an error now reaches `LOG/CORE.LOG` within about 0.25 s, and a steady
  stream is written every second (before: after 0.5 s of quiet, or every 3 s). A restart should now leave its
  last lines in the log.
- **`[CADCOLOR] settle_ms = 1500`** in `OMKIT.INI`. After Studio changes the picture mode, Studio's colour tables
  wait 1.5 s. The log says `studio: tables held 1500 ms after the mode change`. This is a test of the photo-crash
  suspect, not a fix.
- The work since redesign-11, all untested on a camera:
  - Color Creator as Studio's home (`[CADCOLOR] home = cc`, the default).
  - WB mode and Kelvin written on Apply.
  - Mixing monochrome recipes.
  - Grain, halation, glow, clarity and vignette per recipe (core 0023 and 0025).
  - No screen timeout while Studio is up (core 0024).
  - The Camera tab and the ND32/ND64 marks.

## Two cards

| ZIP | Core | `log_level` | Use |
|---|---|---|---|
| `caduceus-bughunt-0026.zip` | release, `4112ede9…2076` | info | everyday shooting |
| `caduceus-bughunt-0026-debug.zip` | debug, same sources, `122d7a75…da19` | debug | **this round**: a restart writes an `NMI record` at the next start |

## Tests, in order

1. **Early restart.** Power on. Then, as soon as the screen is up, open SCP and choose Picture Mode. Do this 5 times.
   If it restarts, note the time and keep the card's `LOG` folder.
2. **Photo crash.**
   1. Set the camera to Natural.
   2. Open Studio and apply a look with OK.
   3. Wait 2 s, then take a photo.
   4. Repeat 3 times.

   Then do the same again, but shoot at once (within 1 s of OK).

   What the results would mean:
   - No crash in either case: settle_ms is not the cause.
   - A crash only when shooting at once: the tables changing in the same press as the mode is the suspect.
   - A crash both ways: the mode change itself is the suspect.
3. **CP stepping.** On the strip, step CP3 → CP2 → CP1 quickly, then stop on CP2 for 2 s. Each profile you stop on
   should show its look within about 1 s.
4. **Optional, C1–C4.** Turn the mode dial through C1…C4 and back to P, a few seconds on each. This gives a log for
   the custom-mode recall design.

Send back the card's `LOG/CORE.LOG`.

## Install (fresh card folder)

1. **Back up.** Copy the card's `OMKIT` folder to your computer as `OMKIT-before`. This is your rollback.
2. **Replace.** Delete `OMKIT` from the card, then copy this ZIP's `OMKIT` folder to the card root. Check the files
   against `SHA256SUMS.txt` if you can.
3. **Keep your recipes.** Copy `STUDY2A/B.DAT` and `MONO2A/B.DAT` from `OMKIT-before/CADCOLOR` into `OMKIT/CADCOLOR`.

To turn the test switch off, set `settle_ms = 0` in `OMKIT.INI`. To go back to before, restore `OMKIT-before`.
