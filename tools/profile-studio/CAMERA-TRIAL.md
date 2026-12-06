# Profile Studio camera trial · CADCOLOR 0.6 on core API 32

> **Superseded for controls by [FULLSCREEN-TRIAL.md](FULLSCREEN-TRIAL.md)** (CADCOLOR 0.7, core API 34): the control
> panel's cell opens Studio directly, INFO opens **Actions** on every entry, and Mix, New, Capture, Edit (replace) and
> Apply to are new. The persistence, recovery and mono notes below still apply.

For the **OM-5 Mark II (E148), firmware 1.1**, with Caduceus OMKit already installed and CREATPRF, CADCOLOR and the CADCOLOR shelf enabled in OMKIT.INI. **Not camera-tested.** This is a card-only trial: it replaces `OMKIT/CORE.BIN` and `OMKIT/MODULES/CADCOLOR.OMM` on the card. Nothing is flashed.

| File | SHA-256 | Bytes |
|---|---|---|
| `OMKIT/CORE.BIN` (pin `cc55893` + patches 0001–0012, API 32) | `9348a1fffaec33253531bc59d3f932851bd31e92b6c96254e769292c2d9107d9` | 136,576 |
| `OMKIT/MODULES/CADCOLOR.OMM` 0.6 | `5c78e7e40bda75f6e9d23f04c3053c5a2bdb52c8698ea08ddc7b5db86d927069` | 50,044 |

The comparison and rollback point is the 0.5 trial: core `c0e2eb867210b6091b987d216741036dfecfb54622a7dbfcdba750824d3be860` (API 31) and module `c761cc27390b034ed0fa762351487bd09f8bc3a9e443db7a15210ce603b2d1fd`. The owner has not tested 0.5 either.

## Install on a copy of the working card

1. Power the camera off. Back up `OMKIT/CORE.BIN`, `OMKIT/MODULES/CADCOLOR.OMM` and the whole `OMKIT/CADCOLOR` folder. Before testing Apply, note the settings of the Color Profile and Monochrome Profile you will use, and the current WB shift.
2. Merge the trial's three files into the existing OMKIT folder: core, module and the ten-look starter bank `STUDIO.BIN`. Keep your OMKIT.INI and LOOKS.BIN. A missing or invalid Studio bank falls back to LOOKS.BIN and the earlier shelf.
3. Start the camera. Open **Super Control Panel → Picture Mode**, move to **Color Profile 1, 2 or 3** or **Monochrome Profile 1, 2 or 3**, and press **INFO**. The header names the profile Apply writes to (`COLOUR n` or `MONO n`).

**Rollback.** Power down and restore the three backed-up items. The 0.6 module does not start on an older core: it requires API 32. The 0.5 module runs on either core. Keep `STUDYA/B.DAT` and `MONOA/B.DAT` if you want the saved copies later. Native profile settings written by Apply stay until you change them on the camera.

## Physical controls

| Screen | Browse or adjust | Confirm | Leave |
|---|---|---|---|
| Library (colour or mono) | Either dial or Left/Right browses. Up toggles a favourite. Down jumps to the next favourite. | OK applies to the profile in the header. INFO on a built-in look starts an editable copy; INFO on a saved copy opens **Manage**. | MENU returns to the native strip with stock, mono and ART choices. |
| Colour editor | Up/Down changes page. Left/Right selects a channel. INFO resets the adjustment. | OK opens the name screen. | MENU discards the draft. |
| Mono editor | Up/Down selects one of ten rows. A dial or Left/Right changes it. INFO resets the row. | OK opens the name screen. | MENU discards the draft. |
| Name | Left/Right moves the cursor. Either dial or Up/Down changes the character. | OK saves a new copy, or renames when it came from Manage. | MENU returns to the editor, or to Manage. |
| Manage | Up/Down or a dial chooses Edit as new copy, Rename or Delete. | OK selects. Delete asks again; OK deletes, MENU keeps. | MENU returns to the library. |

Half-press is the camera's normal exit to shooting. Browsing, favouriting, saving, renaming and deleting leave the shooting settings alone; only OK in the library writes profile settings.

The mono rows are the camera's own Monochrome Profile settings: colour filter and its level, toning, film grain, contrast, sharpness, shading, highlights, midtones and shadows. Six presets are built in: Neutral, Red Filter, Yellow Sky, Sepia Print, Grain Std and Hard Mono. A mono recipe never uses CADCOLOR's colour tables.

## Camera pass

Record the model, firmware, both hashes, LCD or EVF, the key sequence and what you saw for each step.

1. **Display.** Browse the colour library on the LCD, then the EVF. Check the edges, footer and active label. MENU must redraw the stock strip. Repeat after entering through the Super Control Panel tile and through the camera's own Picture Mode route, if you use both.
2. **Colour copies.** Edit one sector and one tone band, discard, reopen; the source must be unchanged. Save under the suggested name. Apply it to a spare Color Profile and take a JPEG of a fixed subject; compare it with the source look. Favourite it, half-press, reopen, jump to it with Down. Power-cycle once card activity settles: the copy and favourite stay.
3. **Manage.** On that copy press INFO → Rename, change one character, OK. Then favourite a second copy, apply a third, and delete the first. The favourite and the "Currently applied" label must follow their copies. Delete the applied copy: the label reads "deleted copy" and the photos keep its look. Power-cycle; nothing deleted may come back.
4. **Mono settings.** On Monochrome Profile 2, apply **Red Filter**. Leave Studio and open the camera's own Monochrome Profile 2 settings: expect Color Filter Red, level +2, Contrast +1, everything else at its neutral value. Monochrome Profiles 1 and 3 must be unchanged. Take a JPEG.
5. **Mono names.** Apply **Sepia Print** and **Grain Std** in turn, checking on the camera's own screens that the toning is Sepia and the film grain Standard. Then apply **Hard Mono** and open the camera's own settings for that profile. Expect Color Filter Orange at +3, Film Grain Low, Contrast +2, Sharpness +1, Shading −2, and on the tone page **Highlights +2, Midtones 0, Shadows −2**. These value orders (toning, grain, and the mono tone cells 1021+3p as Highlights/Midtones/Shadows) come from static analysis and are the most likely to be wrong. Note any mismatch exactly; each is a one-line table fix.
6. **Mono combinations.** Save a copy with a colour filter, toning and grain High together. Apply it, take a JPEG and check playback. Reopen Studio after a power-cycle: the library must mark that copy as applied, recognised from the profile's own settings. Change one setting on the camera's own screen and reopen: it must say "Profile's own settings".
7. **Card.** With a full eight-copy library, INFO on a built-in look says the library is full; Manage still works. Swap cards only with the camera off.

## Persistence and recovery

Studio holds up to ten imported colour looks plus eight colour copies, and six mono presets plus eight mono copies, per card. Colour copies alternate between `STUDYA.DAT` and `STUDYB.DAT`, mono copies between `MONOA.DAT` and `MONOB.DAT`, all in `OMKIT/CADCOLOR`. Each save checks the card still holds what was read, writes the other slot and reads it back; the previous generation stays in the first slot until the next save. A damaged newer slot falls back to the older one. If neither slot is readable, that library is read-only so a computer can recover it (Profile Studio: **Recover camera copies** reads either pair).

A colour recipe's extended settings belong to the module session; the native Color Profile cells and the WB shift persist on their own. A mono recipe is only native settings, so it persists entirely in the camera.

## Not in this build

Bloom and halation on Color Profiles: core's optics layer runs only for the film look's stills. Color Profile stills are now identified statically (job key 11), but the route needs a core change and its own camera bisection (see the roadmap). Selecting stock or ART modes from inside Studio, and live preview while browsing, both wait for camera evidence. The stock strip remains available through MENU.

## Build evidence

Built in a cloud session on 2026-12-05 with `omkit/build.py --test`. The test run covers OMKit's host tests for both build kinds, the module host tests, and binutils 2.45 / GCC 13.3.0 built with OMKit's `toolchain/build-toolchain.sh`. A second build in a fresh output directory produced an identical manifest. The same toolchain reproduces the 0.5 baseline's CORE.BIN and six of its seven modules exactly from `ed3b66c`. CADCOLOR from that commit built at 40,396 bytes instead of the recorded 40,608 (`c761cc27…`). The 0.5 trial module therefore cannot be regenerated from its commit here: keep the owner's backed-up module for rollback. OM-Emu integration and the stock-firmware audit were not run (no stock image or emulator in that environment).
