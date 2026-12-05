# Profile Studio camera trial · CADCOLOR 0.5

For the **OM-5 Mark II (E148), firmware 1.1**, with Caduceus OMKit already installed. This is a module-only trial. It requires the API 31 build of CORE.BIN from Claude's branch, SHA-256 `c0e2eb867210b6091b987d216741036dfecfb54622a7dbfcdba750824d3be860`, with CREATPRF and CADCOLOR enabled and the CADCOLOR shelf enabled. An earlier working compact shelf alone does not establish that this core is installed.

## Install on a copy of the working card

1. Power the camera off. Back up the card's current `OMKIT/MODULES/CADCOLOR.OMM` and any existing `OMKIT/CADCOLOR/STUDIO.BIN`. Before testing Apply, record the working Color Profile's settings and the current WB shift if you want them back.
2. Merge the trial's two files into the existing OMKIT folder. The archive includes a ten-look starter bank. Keep your current OMKIT.INI, CORE.BIN and LOOKS.BIN. The module loads the Studio bank at startup. A missing or invalid Studio bank falls back to LOOKS.BIN and the earlier shelf if available.
3. Start the camera, open **Super Control Panel → Picture Mode**, move to **Color Profile 1, 2 or 3**, then press **INFO**. The profile number in the header identifies where Apply will write.

## Physical controls

| Screen | Browse or adjust | Confirm | Leave |
|---|---|---|---|
| Library | Either dial or Left/Right browses. Up toggles a favourite. Down jumps to the next favourite. | OK applies to the indicated Color Profile. INFO starts an editable copy of the highlighted look. | MENU returns to the native mode strip with stock, mono and ART choices. |
| Editor | Up/Down changes tool. Left/Right selects a channel where applicable. The labels beside the instrument explain each dial. INFO resets the selected adjustment. | OK opens the name screen. | MENU discards the draft. |
| Name | Left/Right moves the cursor. Either dial or Up/Down changes the character. | OK saves a new copy to the card. The library highlights the copy after the write. Press OK in the library to apply it. | MENU returns to the draft before saving. |

Half-press is the camera's normal exit back to shooting. Browsing, favouriting and saving a copy leave the shooting settings alone. The twelve editor pages cover hue, lightness, colour mix, shadow tint, highlight tint, tint balance, black/white points, sharpness, saturation, tone curve, contrast and WB shift. The tone curve represents three editable bands. The frame gallery includes actual module draw lists captured on the host.

## First camera pass

1. Browse on the rear LCD. Check the profile name, active label, left and right screen edges and footer. Repeat in the EVF, where OMKit documents a narrower visible area. Exit with MENU and confirm the stock Picture Mode strip redraws.
2. Edit one colour sector and one tone band. Discard. Reopen and check that the original values remain. Repeat and save under the suggested name. Check the source and copy can be browsed separately and the active label has not changed.
3. Apply the copy on a spare Color Profile. Reopen and confirm it is marked active for this session. Inspect the native settings, take a JPEG of a fixed subject and compare with the original. Include a WB shift in this test if desired. The 17 native cells and optional two WB cells use one settings write. CADCOLOR publishes its ISP adjustments on its subsequent core step.
4. Favourite the copy, half-press, reopen and jump to the favourite. Power-cycle after card activity settles. The copy and favourite should still exist. Reapply the copy to restore the complete Studio rendering after startup.
5. Record model, firmware, core and module hashes, screen/EVF mode, key sequence and observed result. In particular, note clipping, lingering stock widgets, redraw delay, an unexpected setting change, or a favourite/save that disappears after restart.

## Persistence and recovery

The imported bank is read-only on camera. Studio holds up to ten imported recipes and eight named copies per card. Copies include their editor values; favourites and copies alternate between STUDYA.DAT and STUDYB.DAT in OMKIT/CADCOLOR. Each save checks the mounted bank, previous generation, write length and checksum. One valid generation can recover a damaged newer one. Two damaged generations leave editing read-only. Preserve both files when moving a Studio library. Power down before swapping cards and restart to load the new library.

An applied recipe's name and extended ISP settings belong to the module session. The native Color Profile cells and current WB mode's shift can persist independently. To revert, power down, restore your backed-up module and Studio bank (remove the trial bank if there was none), then restore any native settings you changed. Keep the two archive files if you want the saved copies later.

## Scope and build evidence

The API delivers Picture Mode keys once the native strip is open. Direct SCP tile takeover, arbitrary stock/ART profile selection through CADCOLOR, monochrome recipe editing, live preview while browsing, and in-camera deletion are outside this camera build. Stock and ART remain available through the camera. The browser experiments with a broader library. Its **Export camera bank** action writes compatible Natural-based recipes to STUDIO.BIN. Other bases and unsupported names are rejected. The updated web editor can recover camera copies from both archive generations and can seed a new copy library with extended colour controls. See the [web workflow](README.md).

The 0.5 module built byte-for-byte identically in two fresh output directories using the pinned OMKit SDK with the API 31 headers and GCC 13.3.0. Its SHA-256 is `c761cc27390b034ed0fa762351487bd09f8bc3a9e443db7a15210ce603b2d1fd` (40,608 bytes). Host tests feed the module strip events, validate generated 720 × 480 frames against core limits, exercise busy-card and damaged-generation handling, and verify the saved copy's settings write. Physical display, shutter behaviour and JPEG rendering of this build await the camera trial.

In this environment a rebuild of the earlier 0.4 module had SHA-256 `9adeea7d514d75e52dba77a703e9d5a19873d398ebb01ce2414056a3e98ed9ef`, different from the recorded 0.4 release hash. The trial therefore uses the owner's backed-up module for rollback. The full core build and integration audit were not run for this spike.
