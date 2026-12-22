# Safety

**Caduceus is experimental, unofficial firmware.** v0.3.0-alpha1 is an alpha that has run on one camera. Read this page before you install.

## The current release

- The only firmware change is OMKit's loader, flashed once. Everything else runs from the SD card.
- Without the card, or with **OK held** at switch-on, the camera is stock. Holding **INFO** instead starts OMKit without extensions (safe mode).
- Flash only an **OM-5 Mark II** on firmware **1.1**. Flashing over another version can brick the camera.
- **A frozen camera does not restart itself:** take the battery out.
- Colour accuracy of the adjustments has not been measured. Shoot RAW + JPEG for anything that matters.

## What can go wrong

- **The camera does not start, or starts and then freezes.** Try without the card. If that does not help, put OM's firmware back (below). That has worked every time so far, on one camera. Nothing proves it always will.
- **The camera cannot be recovered from the card.** Then it needs OM service, and they may charge, or decline.
- **Warranty.** Unofficial firmware may affect it.

No responsibility is accepted for any damage or loss.

## Before you flash

1. Fully charged battery. Do not interrupt the update.
2. Keep `card/restore/DCOLYMP/E1489999.BIN`, and a second SD card with that `DCOLYMP` folder already on it.
3. Note your camera's settings (or save them with OM Workspace): a full reset may be part of recovery.

## Going back to OM's firmware

To stop using Caduceus for a while, take the card out or hold **OK** while switching on: the camera starts as stock.
To remove it for good, delete `OMKIT` from the card, then flash OM's own firmware:

1. Copy the `DCOLYMP` folder from `card/restore` to the top of an SD card (so the card has `DCOLYMP/E1489999.BIN`).
2. Camera off. Card in **slot 1**. Hold **OK** and switch on. Let go when the orange light is steady.
3. Steady light = writing (about two minutes; touch nothing). Blinking = done. Switch off, then on.
4. If the light blinks fast straight away, the file was refused: check the file and its place on the card. If the
   camera just starts normally, OK was not held early enough: try again.
5. A steady **red** light, or nothing: switch off, take the battery out for a minute, try again, and again with the
   second card. That is what recovered the first failure.

## History of the old flashed builds

Everything below is about the earlier builds (v0.1 and v0.2), which changed much more of the firmware. It is not about the current release. Before going back from one of them, set a normal picture mode (Natural) in every custom mode C1–C4, so no saved mode points at a Color Profile that OM's firmware hides. Their test plan is the [first-flash checklist](FIRST_FLASH.md).

### What was known

| | |
|---|---|
| Emulator (OM-Emu, OM-5 Mark II firmware 1.1) | The camera starts, the Picture Mode screens work, looks load from the card and reach the slot's settings, nothing writes into the firmware image. |
| Real OM-5 Mark II | **Alpha12, the last of the v0.1 builds, ran on the owner’s camera.** The owner reports that all known defects are fixed. No step-by-step record was given ([alpha12 findings](../releases/v0.1.0-alpha12/README.md)). Alpha8 and alpha9 booted, and Color Profiles, SD-card looks and Live ND32/64 were exercised ([alpha8](../research/OM5II-ALPHA8-CAMERA-2026-11-15.md), [alpha9](../research/OM5II-ALPHA9-CAMERA-2026-11-16.md)). Alpha10 booted but restarted on the Monochrome Color Filter page ([report](../research/OM5II-ALPHA10-CAMERA-2026-11-17.md)). Alpha11 fixed that ([report](../research/OM5II-ALPHA11-CAMERA-2026-11-16.md)). **Alpha5 and alpha6 boot-looped** on 15 November 2026, and the owner restored OM's 1.1 from the card. The installer refuses alpha1–alpha7. |
| Earlier builds on a real OM-5 Mark II | **Three more failures**, 4, 5 and 8 November 2026. Two never started (black screen, the lens hunting). The third started, then froze when the Picture Mode screen was used, and looped on every start after. |
| Going back | After each failure OM's firmware was put back from the card (hold **OK**, switch on). The first attempt after the first failure showed a steady red light and did not work; the second did. |

The third failure was traced to the patch storing its working values inside the firmware's own memory, which OM's
program never does ([the analysis](../research/OM5II-IMAGE-STORE-FAULT-2026-11-11.md)). Later flashed builds kept them in a
block of ordinary memory instead and touched nothing until the first half-press of the shutter button. The first
two failures were builds with a different loading scheme that is no longer used; their exact cause was never found.

The emulator did not predict the earlier failures. It has no real loader, no second processor, no image
processor. Passing it means "no fault that the emulator can show".
