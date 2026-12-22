# Caduceus for OM-5 Mark II v0.3.0-alpha1

**An alpha for people who want to try it and say what they think.** It has run on one camera, the developer's. Read
[Safety](../../docs/SAFETY.md) first: it is unofficial firmware and you use it at your own risk.

For the **OM SYSTEM OM-5 Mark II on firmware 1.1 only**. Not the original OM-5, not another firmware version.

Caduceus now runs on **[OMKit](https://github.com/necrostaz/omkit)**, Necro's open-source kit for this camera. OMKit's
small loader is flashed once; everything else is files in an `OMKIT` folder on the SD card. Take the card out and the
camera is stock.

## What's new

- **Studio**, a full-screen recipe editor on the camera, opened from the control panel's Picture Mode cell. Recipes for
  colour and monochrome, the camera's own modes and Art filters in one place.
- Tools for each recipe: base, HSL, colour grade (four wheels), white balance, tone curve, channel mix and detail.
- **Effects in the photo:** grain, halation, glow and clarity, plus sharpness.
- White balance per profile, Live ND32 and ND64 (OMKit's module), and a Picture Mode screen that stays open 30 seconds.

## Install

[Install guide](../../docs/INSTALL-OMKIT.md). In short:

- **New to OMKit:** download this release's source code, run `python3 patch.py`, flash the loader once, copy `OMKIT` to
  the card. No Python 3.9, or you prefer not to build? Flash the loader with OMKit's own release and use the card ZIP.
- **Already running OMKit:** download `caduceus-om5-v0.3.0-alpha1-card.zip` and use its `OMKIT` folder.

## Using Studio

Open it: **OK** (control panel), **Picture Mode**, **OK**.

| In the recipe list | |
|---|---|
| Front dial, Left / Right | choose a recipe |
| Rear dial | Colour, Mono, Camera, Art |
| Up | options |
| Down | edit |
| INFO | recipe card |
| OK | use it and shoot |
| MENU, half-press | back to shooting |

In the tools: **MENU** goes a step back and to the tool rail, **INFO** changes the view, trash resets. Where a screen has
two numbers for one item, each dial has one. Everything also works by touch.

## Your own recipes

Pick or build up to ten in [LookLab](https://xulfr.github.io/caduceus-om5/looklab/), press **Save STUDIO.BIN**, and
replace `OMKIT/CADCOLOR/STUDIO.BIN` on the card with it. They take the place of the built-in colour recipes. Recipes
you saved on the camera stay; favourite marks on built-in ones are cleared.

## Known issues

- **A frozen camera does not restart itself:** take the battery out. Send the log afterwards.
- A shot taken in the first 1 to 2 seconds after switching on has the camera's own look.
- Halation, glow and clarity show only in the photo, not on the screen, and the photo takes longer to save.
- "Saving to card" can stay on the screen until the next key.
- After copying a newer card over USB, if the old one still shows, switch off, wait 10 seconds and switch on.
- The graduated ND effect is not built.
- Colour accuracy of the adjustments has not been measured. Shoot RAW + JPEG for anything that matters.

## Going back

Take the card out, or hold **OK** while switching on: the camera starts as stock. Holding **INFO** instead starts OMKit
without extensions (safe mode). To remove the loader, flash OM's own firmware 1.1 (`patch.py` leaves a copy in
`card/restore`).

## Report a problem

[Open an issue](https://github.com/xulfr/caduceus-om5/issues/new) with what you did, what you saw, and the file
`OMKIT/LOG/CORE.LOG` from the card. Copy the log off before you delete or replace the folder. Feedback on how Studio
feels to use is just as welcome.

## Thanks

To **Necro** and the OMKit authors: the loader, core, profiles and film grain this is built on are theirs. See
[NOTICE](../../NOTICE) for everything that was taken from where.

## Checksums

`card.zip` and OMKit's loader update are checked by `patch.py` against [patch.json](patch.json).
