# OMKit 0.3.0 line: first camera trial (written 2026-12-17)

Host-built and OM-Emu only. Nothing here has run on a camera. Card files only: OMKit 0.3.0's loader stub is
byte-identical to the 0.2.0 queue's, so the loader already on the camera stays as it is. Nothing to flash.

## Before you start
- Keep your old card's `OMKIT` folder (copy it off). Copy `STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT`
  and `STYLE.DAT` from its `OMKIT/CADCOLOR` into this card's `OMKIT/CADCOLOR`.
- Use the debug card (`caduceus3-...-debug.zip`): log level debug and the RAM log that outlives a restart.
  The answers are in `OMKIT/LOG/CORE.LOG`. Going back is copying the old `OMKIT` folder back.
- Studio is on (`[CADCOLOR] studio = on`; the debug card also logs each Studio key as `trace:` lines). Its screens
  are drawn by core's renderer again (core 0017); touch over Studio is not routed yet: every touch is the camera's.

## What to try, in order
1. **Boot** (priority 1). Power on, wait for Live View, power off. In the log: CADDRV loaded from `OMKIT\EXT`,
   `CADDRV: the modules are ready`, and the line `boot: ready at ... ms` (each module's load and init times beside it).
   Compare with a 0.2.0 log: is ready the same or earlier?
2. **Quick picture** (priority 2). Power on and shoot at once. Does the first still have the Caduceus look (the
   profile's recipe), not stock? The log says `boot: first still at ... ms, ... ms before/after ready`.
3. **Picture Mode screen**. Open it from the control panel (OK on Picture Mode). Step through the profiles, OK on one,
   leave. Does the profile stick, with the right name in the control panel? Does the screen stay 30 s (CADPMTO)?
4. **White balance per profile** (CADWB): change WB on one profile, change profile and back.
5. **Live ND32/64** comes from OMKit's own LIVEND module now, not CADND: check it still works as before.
6. **Sharpness below -2** on a profile (stills).
7. A half-press while the Picture Mode screen is open, and power off with it open: no hang, no restart.
8. **Studio from the control panel** (priority 3). OK on the Picture Mode cell: does Studio open straight away, with no
   stock screen first? Step through the library, OK on a look, MENU back; INFO on the strip. Leave with a half-press.
   In the log: `ui: full screen started: kind 7` and `ui: full screen over: kind tables back` each time.

## What is not on this card (see omkit3/DECISIONS.md)
- Touch over Studio (D24); Color Creator as home (D8); glow, halation and clarity (D9).
- If anything restarts or hangs: send `OMKIT/LOG/CORE.LOG` (it holds the run before a restart).
