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

## Not established

- Whether the stills tables CADCOLOR overrides are used the same way in stock Color Creator as under a virtual
  profile (static reading says both are raw 11; camera check needed).
- Whether `drv_ui_select(21)` from a module's OK press behaves on the camera as the stock strip's OK does.
