# Color Creator as Caduceus's mode: what the core already does (2026-12-06)

**Static reading of the OMKit core sources (fw 1100 driver) and the owner's debug log `44144d4e`. No camera
test.** Owner decision, 2026-12-06: Studio's recipes go to Color Creator, not to a Colour Profile.

## How the Colour Profiles work today

From `platform/om5m2/fw1100/pictprof.c`, header comment and defines:

- The Colour and Monochrome Profiles are **virtual**. The stored picture mode (setting 111) holds **Natural**
  while a profile is active. The UI settings object's read method answers 54..59 for the profile, and live view
  and shooting are patched in memory:
  - live view: the trampoline at `0x6034f966` turns Natural's raw 2 into raw **11**
    (`MODE_COLORTONE_COLOR_CREATOR_2`) or raw **12** (`MODE_COLORTONE_MONOCHROME_CREATOR`). This is the
    `mode 11.0` in every `lv slot` debug line;
  - stills: the shooting hook `0x602c8ad6` writes the profile's fields into the shot's parameter buffer;
  - the image memory allocator is told about mono separately (`ALLOC_SITE`), because the stored mode says
    Natural.
- So a Colour Profile *is* Color Creator's rendering path, run with Natural stored underneath.

## What this explains in the owner's log

- **The Natural flash after OK.** Studio's apply calls `pm_select`, which goes through `drv_ui_select(54..59)`.
  The stored mode stays Natural, so the stock carousel shows Natural for a moment before the profile shows.
- **The photo crash (suspect, not proven).** The two crashed runs (`E0CB4C6A`, `0A9356F4`) both had a
  `pm_select` from Natural to CP2 in a Studio press, then a crash at the next shot. Several things change in
  that one press: the virtual profile (live view substitution, allocator, shooting hook) and CADCOLOR's tables
  override.

## Why Color Creator is a better home

Color Creator is a **real stock mode** (UI mode 21, its editor item 5029, dial cells 615 hue 0..29 and
616 vividness). Selecting it stores it in setting 111, so:

- the firmware's own live view, allocator and shooting paths run unchanged: no virtual-profile substitution
  under Studio's recipes;
- CP1–3 and MP1–3 stay the camera's (and CREATPRF's) own settings, as the owner wants;
- the strip shows Color Creator itself, so there is no Natural flash.

## What is needed

1. **Core API: select a stock mode.** `drv_pm_select` (drv.c) only takes Natural or a profile
   (`53 + n` / `56 + n`). It needs Color Creator (UI mode 21) as a choice. This is a core change on the card
   (a CORE.BIN patch, like 0016–0018), not a change to the flashed loader.
2. **Tables override keyed to the mode.** CADCOLOR turns its ISP tables on for "colour profile n"
   (`prof_get`). It must key on "picture mode is Color Creator" instead. The core needs to report that:
   `prof_get` answers only for the virtual profiles today.
3. **Neutral Color Creator settings.** Color Creator applies its own hue and vividness on top. Studio either
   writes them neutral on apply (hue at its centre, vividness 0) or folds them into the recipe. On the camera,
   check which hue value is neutral and whether 0 vividness is the unchanged rendering.
4. **The camera's Color Creator screen.** The OM-5 II has a full-screen hue ring for Color Creator. Leave it
   for now. Later, Studio could take its place (the core already hooks its renderer for the editors).
5. **Monochrome.** Color Creator is colour only. Monochrome recipes keep Monochrome Profile 2 until a stock
   monochrome mode (Monochrome Creator, raw 12) is found to be selectable on this camera.
6. **Studio.** The home becomes Color Creator, and the "applies to Colour Profile n" text and the Profile slots
   page are dropped for colour. The archive keeps `home` for mono.

## Done so far

- **Core patch 0019 (API 35):** `pm_select` takes `OMK_PROF_CC` and writes UI mode 21 as the strip's OK does.
  The UI write turns any profile off and stores Color Creator itself. `pm_mode()` answers the active profile,
  else `OMK_PROF_CC` while the stored raw 111 is 11, else `OMK_PROF_NONE`. Host tests cover both.
  CADCOLOR does not use it yet.

## The camera settings in a recipe

A Studio recipe is two parts:
- the colour tables Studio overrides (hue and lightness per sector, the channel mix, the tone curve). These do not
  depend on the picture mode, so they work under Color Creator as they are;
- camera settings written with `prof_write` in the OK press: Sharpness 904..906, Contrast 908..910, the 12
  saturations 928..963 and Highlights / Midtones / Shadows 976..984, **one set per Colour Profile**. The setting
  name at 904 is `MODE_COLOR_CREATOR_2_SHARP_SET1`, so CP1..3 are "Color Creator 2" sets 1..3.

Under the stock Color Creator these cells do nothing, and writing them would change CP1..3, which must stay the
camera's. Options, in order of preference:
1. **Color Creator's own cells**, if it has them. The gaps 907, 911 and 915 next to the three profile sets
   (Sharpness, Contrast, Shading) are candidates. The setting-name table (component 0x106, 52 bytes a name at
   `0xae563750`) is not loaded in OM-Emu, so the names have to come from the camera: a debug core that logs the
   names of 900..1030 and 5029 once.
2. **The ISP for the saturations:** each sector record has a chroma addition (`OMK_ISPB_REC_CHROMA`) next to the
   hue and luma Studio already writes. Matching the camera's saturation steps needs stills measured on the
   camera.
3. Sharpness and contrast without a cell: no ISP route known.

## Update 2026-12-07: the camera settings under Color Creator (core 0031)

The stock Color Creator's picture mode column is only [111, 5029] (Color/Vivid): it has no Sharpness, Contrast, saturation
or tone cells, so option 1 above does not exist. It is raw 11, the renderer the Colour Profiles run with their cells
substituted (pictprof.c: LVA for live view, the shooting filter for stills). Core 0031 (API 41 `cc_values`) uses the same
substitution for Color Creator itself while it is the stored mode and no profile is active: the module's 17 values in
place of a profile's cells, LV_CC 0, saturation 0 and gradation normal as for the profiles. CADCOLOR gives the values of
the recipe Color Creator holds at apply, at a C1-C4 recall and at the start. Host-tested; whether the renderer reads the
12 saturations with profile number 0 is for the camera.

## Not established

- Whether the stills tables CADCOLOR overrides are used the same way in stock Color Creator as under a virtual
  profile (static reading says both are raw 11; camera check needed).
- Whether `drv_ui_select(21)` from a module's OK press behaves on the camera as the stock strip's OK does.
