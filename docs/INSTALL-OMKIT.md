# Install Caduceus on OMKit

> **Experimental alpha.** It has run on one camera. Read [Safety](SAFETY.md) first, and the
> [release notes](../releases/v0.3.0-alpha1/README.md) for known issues.

> Looking for the old flashed v0.1 or v0.2 builds? [Install, old builds](INSTALL.md).

Caduceus on OMKit has two parts:

- **OMKit's loader**, a small patch to the camera's firmware. You flash it **once**.
- **The card**: the folder `OMKIT` with OMKit's core (with Caduceus's patches), the modules and their settings.
  Everything else is installed, updated and removed by copying files.

About 20 minutes the first time, a minute for an update.

## You need

- An **OM-5 Mark II** on firmware **1.1** (Menu › Setup › Firmware). Not the original OM-5, not another version:
  flashing over another version can brick the camera.
- A fully charged battery, an SD card, a card reader, a computer with [Python 3.9](https://www.python.org/downloads/)
  or newer.
- The source code of the [v0.3.0-alpha1 release](https://github.com/xulfr/caduceus-om5/releases/tag/v0.3.0-alpha1).

## 1. Coming from a legacy Caduceus build

Skip this if the camera has never had Caduceus, or already runs OMKit.

Legacy builds (v0.1, v0.2 alphas, v0.3.0-devN, the v0.4.0-devN card-only loader) are **flashed** into the camera, and
they replace more than OMKit's update does: OMKit's file is the main code only, so the legacy resource part would stay
and OMKit's icons are then refused (first OMKit camera test, 2026-12-05). So:

1. Copy your legacy card to the computer.
2. Set **Natural** in the current mode and in **C1–C4**.
3. Flash **OM's own firmware 1.1** ([Safety › Going back](SAFETY.md#going-back-to-oms-firmware)), then delete
   `DCOLYMP` from the card.
4. Note the values the legacy build kept in the camera (the look each profile held, Hue / Lightness, WB per profile,
   tints, curves, ND choice): they cannot be read from the card ([Return to stock](RETURN-TO-STOCK.md)).

Recipes from a legacy build (`OM5MOD`) do not come across to versions after v0.3.0-alpha1.

## 2. Make the card files

In the unzipped source folder run `python3 patch.py` (or double-click **Make SD card files**) and type `UNTESTED` when
asked. It downloads OM's official firmware 1.1 from OM's server, checks it, applies OMKit's loader patch with OMKit's
own firmware tool and writes:

| | |
|---|---|
| `card/OMKIT/` | the card folder |
| `card/DCOLYMP/E1489999.BIN` | the loader update, flashed once |
| `card/restore/DCOLYMP/E1489999.BIN` | OM's own firmware 1.1, to go back. **Keep it** |

If OM's server no longer serves 1.1, put `OLY_E_148_1100_0000_0000.BIN` next to `patch.py` and run again.

## 3. Flash the loader (once)

Skip this if the camera already runs OMKit and no OM firmware was installed since (`python3 patch.py --card-only`
then makes just the card folder, or download the release's card ZIP).

1. Copy `card/DCOLYMP` to the top of the SD card.
2. Camera off, **hold OK**, switch on, and follow the camera's update. Do not switch off while it runs.
3. Check that the camera starts normally, then **delete `DCOLYMP`** from the card: with an update file there, the
   loader does nothing.

OMKit's [guide for this camera](https://github.com/necrostaz/omkit/blob/main/docs/platform/om5m2/fw1100/install.md)
describes the loader in full.

## 4. Copy the card folder

1. If the card already has an `OMKIT` folder (OMKit's own release, or an earlier Caduceus), copy it to the computer.
2. Copy `card/OMKIT` to the top of the SD card. When updating, copy the new files **into** the folder you have: the recipes you
   made on the camera (`OMKIT/RECIPES/CAMERA.TXT`) and `OMKIT/STORE/` stay. If you made your own `OMKIT/RECIPES/IMPORT.TXT` in LookLab, leave out the new one. On a Mac, do not choose **Replace** for a folder.
   Coming from v0.3.0-alpha1, read [the release notes](RELEASE-NOTES-NEXT.md#before-you-update-from-v030-alpha1) first:
   recipes from it do not come across.

## 5. First start

1. Switch on. The card's code starts about 1 to 2 seconds after power-on.
2. Press **OK** for the control panel, move to **Picture Mode**, press **OK**: Studio opens.
   [How to use it](USING-OMKIT.md).

If the camera misbehaves, switch off and take the battery out. Then start with **OK held** (stock), with **INFO held**
(no extensions) or without the card, and report it with `OMKIT/LOG/CORE.LOG`.

## Settings

`OMKIT/OMKIT.INI`, a plain text file. Turn a module off with `NAME = off` under `[modules]`. The settings Caduceus
adds:

| Section | Setting | |
|---|---|---|
| `[CADCOLOR]` | `scp = off` | the control panel's Picture Mode cell opens the camera's own screen, not Studio |
| | `home = cc` / `cp` | colour recipes go to Color Creator or to Colour Profiles 1–3 (`cp`, the default since 2026-12-12) |
| | `studio = off` | no Studio: no key or entry handler, no drawing buffer, no library read. The recipes last applied keep applying (`CURRENT.DAT`); the camera's own screens stay. (`shelf` and `fullscreen` went with the old shelf on 2026-12-10) |
| | `effects = off` | no effects on stills (grain, glow, halation, clarity, vignette): CADCOLOR leaves OMKit's grain route alone. Grain needs tiles in `OMKIT/GRAIN` (in the package from CADCOLOR 0.25); glow, halation and clarity need `[optics] layer = on` |
| | `mono_preview = off` | a mono tool's filter and toning previewed in Live View before Save (R4-9; on by default since CADCOLOR 0.13) |
| | `lib_preview = off` | the strip's highlighted look not shown over Live View (R5-16; on by default since CADCOLOR 0.23) |
| | `remember = off` | the recipe's name and values not written into the EXIF comment of new photos (after v0.3.0-alpha1, CADCOLOR 0.70; not camera-tested) |
| | `iso = off` | a recipe's own ISO is not set. The ISO it had already replaced still comes back from `ISO.DAT` (after v0.3.0-alpha1, CADCOLOR 0.74; not camera-tested) |
| | `photo_raw = on` | a saved photo in Studio is also developed from its own RAW when the dial rests; off without it, until photos taken meanwhile have been checked (after v0.3.0-alpha1, CADCOLOR 0.72; not camera-tested) |
| | `raw_studio = off` | on a RAW in Play (**RAW Data Edit**) the first entry is the camera's Current again and the dials change the recipe at once, without Studio's screens over the preview (after v0.3.0-alpha1, CADCOLOR 0.86; not camera-tested) |
| | `lib_cells = off` | on a Colour Profile home, the strip's highlighted look (and a draft) shown with its tables only: its saturations, Contrast, Sharpness and Highlights / Midtones / Shadows not written into the profile while shown (round 24, CADCOLOR 0.29, on by default; the profile's own come back when the preview ends without OK) |
| | `half_press_keeps = off` | a half-press (or the screen's timeout) over a look highlighted on the strip does not keep it: the profile's own settings come back at the next key, as before CADCOLOR 0.32 (on by default: the highlighted look becomes the profile's, as OK; round 27) |
| | `stock_live = off` | Stock as before CADCOLOR 0.33: a camera mode changes only with OK, and Studio opened over a camera mode lands on a look (on by default: a highlighted stock mode is the camera's at once, MENU puts back the one found, a half-press keeps it; Studio lands on the mode in force) |
| | `camera_base = on` | the Base page's Camera base and Mix in rows, and the camera base a recipe holds (off by default since 0.33: Natural) |
| | `effects = on` | the stills-only effects on Detail (halation, glow, clarity, vignette, the graduated ND) and their rendering; also set `[optics] layer = on` (off by default since 0.33: grain only) |
| | `palette = navy` | Studio's colours: `navy` (navy and peach, the default), `slate` (slate and teal), `graphite` (graphite and blue) or `warm` (the first brown and gold) |
| | (no setting) | Studio colours chosen in the camera (library → INFO → More → Studio colours; OK steps through Navy, Warm, Slate, Graphite) are kept in `STYLE.DAT` beside `CURRENT.DAT` and win over `palette`. Delete `STYLE.DAT` to go back to the setting |
| | `names = off` | the camera's own mode names: without it, the control panel and the picture mode caption show the recipe a mode holds |
| | `custom = off` | no C1–C4 recall: a recipe applied while the dial is on C1–C4 is not kept for that mode (`CUSTOM.DAT`) |
| | (no setting) | Studio keeps the recipe applied to each colour profile in `CURRENT.DAT`, beside `CUSTOM.DAT`, so it is still in use, and marked in Studio, after power-off |
| | `settle_ms = 0..5000` | bug-hunt test: hold the colour tables back this long after Studio changes the picture mode (0, off) |
| | `trace = on` | bug hunt (R4-12): each library key and the camera's answers about its picture modes logged as warnings, which reach the card at once; off by default |
| `[CADDRV]` | `focus_stack = off` | focus stacking only with the camera's own list of lenses (after v0.3.0-alpha1; not camera-tested) |
| `[CADFIND]` | `panel = off` | the Super Control Panel keeps Face & Eye Detection; Subject Detection stays available to a button (after v0.3.0-alpha1) |
| `[CADBIRD]` | `single = off` | S-AF ignores the bird and uses your AF target; C-AF still follows the bird (after v0.3.0-alpha1) |
| `[CADPMTO]` | `timeout = 0..32` | seconds the Picture Mode screen stays open after the last input (30) |
| `[CADND]` | `nd16 = 16`, `32`, `64` | what Live ND16 shoots as (the camera's menus still say ND16) |
| `[CADWB]` | `mono = off` | Monochrome Profiles share one white balance |
| `[optics]` | `start = boot` | the glow and halation layer set up at boot (before 0037), not at its first use (a recipe or look with glow, halation or clarity, 8 s after start at the earliest) |
| `[optics]`, `[grain]` | OMKit's | glow, halation and grain settings ([OMKit's config](https://github.com/necrostaz/omkit/blob/main/docs/config.md)) |
| `[grain] live` | ours (core 0052) | a colour mode's grain in Live View, percent of the Monochrome Profile's Live View strength: 100 by default, 0 off, up to 400 |

## Your own recipes

In `OMKIT/RECIPES`: `IMPORT.TXT` has those you load, from a release or from [LookLab](https://xulfr.github.io/caduceus-om5/looklab/), and `CAMERA.TXT` those you make on the camera. [Your recipes](RECIPES.md).

## Updating

Copy the new release's files into the `OMKIT` folder you have, then switch off for 10 seconds.
The loader is not flashed again unless the release notes say so.

## Going back

- **For a while:** take the card out, or start with **OK held**. The camera behaves as stock.
- **For good:** delete `OMKIT` from the card, then flash OM's own firmware 1.1 (`card/restore`) to remove the loader
  ([Safety](SAFETY.md#going-back-to-oms-firmware)).

## For developers: a card from source

```sh
python3 omkit3/build.py OUT --test                                   # OMKit's MN10300 toolchain
python3 omkit3/pack-card.py OUT card.zip --debug --effects on        # a trial card
python3 omkit3/pack-release.py card.zip releases/NAME/card.zip --omkit OUT/OMKit
```
