# Bug-hunt trial card, round 2 (2026-12-07)

This card changes only files on the card (the OMKIT folder): no firmware is flashed, and there are no loader
changes. Nothing new on it has been on a camera yet.

## What changed since round 1

- **The restarts at shots (core patch 0028).**
  - Every start of the round-1 card logged `grain: the look's grain hooks not installed, step 92`. One of the new
    effect hooks (shading) sat where the firmware would not take it.
  - By then five other grain hooks were already in, so half a set stayed live and the stills could restart the camera.
  - The hook is now in a place the firmware takes, and an install that fails takes out what it put in.
  - **Look for** `grain: the look's grain by CADCOLOR` near the start of the log, instead of `step 92`.
- **White balance in recipes.** Daylight was written as the camera's code for Underwater, which is what you saw.
  Daylight, Shade and Cloudy now use the camera's own codes.
  - A look from LOOKS.BIN (Portra 400 and the rest) still leaves the camera's WB as it is. The WB tool calls this
    "Camera's". To make a recipe set the WB, choose a mode in its WB tool and Save.
- **C1–C4 recall (new, core API 39).** A recipe you apply while the mode dial is on C1–C4 is kept for that C mode
  (`OMKIT/CADCOLOR/CUSTOM.DAT`).
  - Back on P, the colours from before the custom mode return; back on that C mode, its recipe returns.
  - A recall from the menu is not seen. `[CADCOLOR] custom = off` turns it off.
- Still on the card: `settle_ms = 1500`, and the log written within about 0.25 s (patch 0026).

## Two cards

| ZIP | Core | `log_level` | Use |
|---|---|---|---|
| `caduceus-bughunt2-debug.zip` | debug, `85090e26…dd8f` | debug | **this round** |
| `caduceus-bughunt2.zip` | release, `31e4f7e1…6180` | info | everyday shooting |

## Tests

1. **Shooting.** In Natural, then on a Studio recipe, take 10 photos each. Note any restart and its time.
2. **WB.**
   1. Set the camera to Underwater.
   2. In Studio, open a recipe, choose Daylight in its WB tool, and Save and apply.
   3. The control panel should now show Daylight (sun).
   4. Repeat with Shade and Cloudy.
3. **C1–C4.**
   1. Turn the dial to C1 and apply a recipe there.
   2. Turn to P: the colours should be the ones from before.
   3. Back to C1: the recipe should return.
   4. Try C2 with no recipe applied there: it should show P's colours.
4. As before, what you like: profile changes, Studio, shots.

Send back `LOG/CORE.LOG`.

## Install

1. **Back up.** Copy the card's `OMKIT` folder to your computer as `OMKIT-before`. This is your rollback.
2. **Replace.** Delete `OMKIT` from the card, then copy this ZIP's `OMKIT` folder to the card root.
3. **Keep your recipes.** Copy `STUDY2A/B.DAT` and `MONO2A/B.DAT` from `OMKIT-before/CADCOLOR` into `OMKIT/CADCOLOR`.

To go back to before, restore `OMKIT-before`.
