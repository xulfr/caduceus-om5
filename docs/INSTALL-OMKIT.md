# Install Caduceus on OMKit

> **Experimental, not released.** No Caduceus package for OMKit has been published yet: the first alpha waits for the
> owner's approval and a camera report ([release notes draft](RELEASE-NOTES-DRAFT.md)). This guide describes how the
> OMKit line is installed so that it is ready for that release. Read [Safety](SAFETY.md) first.

Caduceus on OMKit has two parts:

- **OMKit's loader**, a small patch to the camera's firmware. You flash it **once**, with OMKit's own firmware tool.
  Caduceus does not change the loader.
- **The card**: the folder `OMKIT` with OMKit's core (`CORE.BIN`, with Caduceus's patch queue), the modules
  (`MODULES/*.OMM`), their settings (`OMKIT.INI`) and Caduceus's files. Everything else is installed, updated and
  removed by copying files.

About 20 minutes the first time, a minute for an update.

## You need

- An **OM-5 Mark II** on firmware **1.1** (Menu › Setup › Firmware). Not the original OM-5, not another version:
  flashing over another version can brick the camera.
- A fully charged battery, an SD card, a card reader, a computer with [Python 3](https://www.python.org/downloads/).
- The Caduceus card package for OMKit (a ZIP with an `OMKIT` folder and `SHA256SUMS.txt`), once released.

## 1. Coming from a legacy Caduceus build

Skip this if the camera has never had Caduceus, or already runs OMKit.

Legacy builds (v0.1, v0.2 alphas, v0.3.0-devN, the v0.4.0-devN card-only loader) are **flashed** into the camera, and
they replace more than OMKit's update does: OMKit's file is the main code only, so the legacy resource part would stay
and OMKit's icons are then refused (first OMKit camera test, 2026-12-05). So:

1. Copy your legacy card to the computer (keep `OM5MOD/LOOKS.BIN`).
2. Set **Natural** in the current mode and in **C1–C4**.
3. Flash **OM's own firmware 1.1** ([Safety › Going back](SAFETY.md#going-back-to-oms-firmware)), then delete
   `DCOLYMP` from the card.
4. Note the values the legacy build kept in the camera (the look each profile held, Hue / Lightness, WB per profile,
   tints, curves, ND choice): they cannot be read from the card ([Return to stock](RETURN-TO-STOCK.md)).

Your looks move over in step 3 below.

## 2. Flash OMKit's loader (once)

Follow OMKit's own guide for this camera: [install.md for the OM-5 Mark II, firmware
1.1](https://github.com/necrostaz/omkit/blob/main/docs/platform/om5m2/fw1100/install.md). In short:

1. Download the OMKit release ZIP for the OM-5 Mark II, firmware 1.1 ([releases](https://github.com/necrostaz/omkit/releases))
   and extract it.
2. Run its firmware tool (double-click launcher on Windows and macOS, a shell script on Linux). It downloads OM's
   official firmware, checks it, applies OMKit's loader patch on your computer and checks the result. Keep the copy of
   the official firmware it leaves: it is your way back.
3. Update the camera from the card with the patched file (the camera's own card update: **OK held** at power-on).
   Switch on again and check that it starts normally, then **delete `DCOLYMP`** from the card.

Already flashed OMKit before (and no official firmware since)? The loader stays in the camera: skip this step.

Caduceus is built and tested against OMKit release 0.2.0's loader (`omkit/OMKIT_PIN`).

## 3. Put the Caduceus card on the SD card

1. Check the package: every line of `SHA256SUMS.txt` must match (`shasum -a 256 -c SHA256SUMS.txt` on macOS and
   Linux, `Get-FileHash` on Windows).
2. If the card already has an `OMKIT` folder (OMKit's own modules, or an earlier Caduceus card), copy it to the
   computer first.
3. Copy the package's `OMKIT` folder to the top of the card. Keep your own files when one is there already:

| File | What |
|---|---|
| `OMKIT/CORE.BIN` | OMKit's core with Caduceus's patches. **Always the package's.** |
| `OMKIT/MODULES/*.OMM` | the modules: CREATPRF (OMKit's profiles), CADCOLOR (looks, Studio), CADWB (WB per profile), CADPMTO (Picture Mode open 30 s), CADND (Live ND16 as ND32 / 64). **Always the package's.** |
| `OMKIT/OMKIT.INI` | the settings. The package's; if you changed yours, make the changes again in the new one (settings come and go) |
| `OMKIT/CADCOLOR/STUDIO.BIN` | Studio's built-in looks. The package's |
| `OMKIT/CADCOLOR/LOOKS.BIN` | the looks of the shelf without Studio. Keep yours if you made your own |
| `OMKIT/CADCOLOR/STUDY2A.DAT`, `STUDY2B.DAT`, `MONO2A.DAT`, `MONO2B.DAT` | your saved recipes, written by the camera. **Keep yours**; never mix one pair's A file with another's B file |
| `OMKIT/GRAIN/*.GRN` | OMKit's 11 film grain tiles (CC BY 4.0, `README.TXT` there): Studio's grain types. The package's |
| `OMKIT/STORE/` | what each module remembers (the look on each profile, WB records). **Keep yours** |
| `OMKIT/LOG/CORE.LOG` | the log. Delete it when it gets long |

4. Coming from a legacy build: move your looks with

   ```sh
   python3 tools/migrate_legacy_card.py LEGACY_CARD NEW_CARD --dry-run    # see what it would do
   python3 tools/migrate_legacy_card.py LEGACY_CARD NEW_CARD
   ```

   It copies `LOOKS.BIN` and adds your own looks to Studio as saved recipes ([details](RETURN-TO-STOCK.md#moving-from-a-legacy-build-toolsmigrate_legacy_cardpy)).
   Delete `OM5MOD/` afterwards: OMKit does not read it.
5. No `DCOLYMP` folder on the card: with an update file there, the loader does nothing.

## 4. First start

1. Switch on. The shooting screen comes up as usual; the card's code starts about 1–2 s after power-on.
2. Open the super control panel and choose **Picture Mode**: Studio opens full screen with its library. **MENU** there
   is *Stock modes*: the camera's own Picture Mode screen.
3. Switch off, take the card to the computer and read `OMKIT/LOG/CORE.LOG`. Its first start should show
   `modules: 5 running, 0 failed` and `ready, api …`; no line with `failed` or `refused`.

If the camera misbehaves: switch off, take the battery out, and start with **OK held** or without the card. The camera
then starts as stock, and you can send `CORE.LOG` with a description.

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
| | `lib_cells = off` | on a Colour Profile home, the strip's highlighted look (and a draft) shown with its tables only: its saturations, Contrast, Sharpness and Highlights / Midtones / Shadows not written into the profile while shown (round 24, CADCOLOR 0.29, on by default; the profile's own come back when the preview ends without OK) |
| | `half_press_keeps = off` | a half-press (or the screen's timeout) over a look highlighted on the strip does not keep it: the profile's own settings come back at the next key, as before CADCOLOR 0.32 (on by default: the highlighted look becomes the profile's, as OK; round 27) |
| | `stock_live = off` | Stock as before CADCOLOR 0.33: a camera mode changes only with OK, and Studio opened over a camera mode lands on a look (on by default: a highlighted stock mode is the camera's at once, MENU puts back the one found, a half-press keeps it; Studio lands on the mode in force) |
| | `camera_base = on` | the Base page's Camera base and Mix in rows, and the camera base a recipe holds (off by default since 0.33: Natural) |
| | `effects = on` | the stills-only effects on Detail (halation, glow, clarity, vignette, the graduated ND) and their rendering; also set `[optics] layer = on` (off by default since 0.33: grain only) |
| | `cc_mono = red` | experiment (R5-9): Color Creator rendered as monochrome through Studio's tables, the filter named (none, yellow, orange, red, green, yellow-green, magenta, blue, cyan); off by default |
| | `mono_home = cc` | R5-9 (0.17, home = cc only): OK on a Monochrome recipe applies it to Color Creator - no switch to Monochrome n. Off (`mono`) by default until the camera shows clean grey stills |
| | `palette = navy` | Studio's colours: `navy` (navy and peach, the default), `slate` (slate and teal), `graphite` (graphite and blue) or `warm` (the first brown and gold) |
| | (no setting) | Studio colours chosen in the camera (library → INFO → More → Studio colours; OK steps through Navy, Warm, Slate, Graphite) are kept in `STYLE.DAT` beside `CURRENT.DAT` and win over `palette`. Delete `STYLE.DAT` to go back to the setting |
| | `names = off` | the camera's own mode names: without it, the control panel and the picture mode caption show the recipe a mode holds |
| | `custom = off` | no C1–C4 recall: a recipe applied while the dial is on C1–C4 is not kept for that mode (`CUSTOM.DAT`) |
| | (no setting) | Studio keeps the recipe applied to each colour profile in `CURRENT.DAT`, beside `CUSTOM.DAT`, so it is still in use, and marked in Studio, after power-off |
| | `settle_ms = 0..5000` | bug-hunt test: hold the colour tables back this long after Studio changes the picture mode (0, off) |
| | `trace = on` | bug hunt (R4-12): each library key and the camera's answers about its picture modes logged as warnings, which reach the card at once; off by default |
| `[CADPMTO]` | `timeout = 0..32` | seconds the Picture Mode screen stays open after the last input (30) |
| `[CADND]` | `nd16 = 16`, `32`, `64` | what Live ND16 shoots as (the camera's menus still say ND16) |
| `[CADWB]` | `mono = off` | Monochrome Profiles share one white balance |
| `[optics]` | `start = boot` | the glow and halation layer set up at boot (before 0037), not at its first use (a recipe or look with glow, halation or clarity, 8 s after start at the earliest) |
| `[optics]`, `[grain]` | OMKit's | glow, halation and grain settings ([OMKit's config](https://github.com/necrostaz/omkit/blob/main/docs/config.md)) |
| `[grain] live` | ours (core 0052) | a colour mode's grain in Live View, percent of the Monochrome Profile's Live View strength: 100 by default, 0 off, up to 400 |

## Updating

Copy the new package's `CORE.BIN`, `MODULES/` and `STUDIO.BIN` over the old ones and take its `OMKIT.INI` (your
changes made again). Keep `STORE/`, the recipe files and your `LOOKS.BIN`. The loader is not flashed again, unless
the new release's notes say so.

## Going back

- **For a while:** start with **OK held**, or take the card out. The camera behaves as stock; the stored picture mode
  is always a stock one (a Caduceus profile shows as Natural without the card).
- **For good:** `python3 tools/return_to_stock.py CARD` lists what to delete and what to copy off first, then flash
  OM's own firmware 1.1 to remove OMKit's loader ([Return to stock](RETURN-TO-STOCK.md),
  [Safety](SAFETY.md#going-back-to-oms-firmware)).

## For developers: a card from source

Until a package is released, a card is built from this repository (OMKit's MN10300 toolchain, see
[omkit/README.md](../omkit/README.md)):

```sh
python3 omkit/build.py OUT --check                                     # core + modules, hashes as expected.json
python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip      # the OMKIT folder, Studio, SHA256SUMS.txt
```

`OUT/card-camera/OMKIT` is the camera card; the other `card-*` folders are OM-Emu test cards, never for a camera
(`CADKEYT` and `CADDRAWT` are test modules). Nothing here is flashed and nothing contains firmware.
