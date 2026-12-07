# Play card, round 4 (2026-12-07)

This card changes only files on the card (the OMKIT folder). No firmware is flashed and there are no loader changes. It
holds everything from round 3, plus the changes below. None of them has been on a camera yet.

## New since round 3

- **Glow, halation and clarity are on.** The card turns on OMKit's optics layer (`[optics] layer = on`).
  - The Detail tool's Glow, Halation and Clarity rows now reach stills on Color Creator and the Colour Profiles.
  - They don't show in live view: look at the photos.
  - To turn them off, set `layer = off` under `[optics]` in `OMKIT/OMKIT.INI`.
- **Two tabs on Studio's home: Recipes | Camera.**
  - Recipes lists + New recipe, then YOUR RECIPES, then BUILT-IN.
  - The rear dial switches between the two tabs.
  - For the old three tabs, add `tabs = 3` under `[CADCOLOR]`.
- **The recipe Color Creator holds is marked even over another mode.** It gets a muted dot and the line "Color
  Creator holds it; OK uses it". With Color Creator up, it still has the gold dot and "Active".

## Known gap

With Color Creator as the home (the default), a recipe's saturations, Contrast, Sharpness and Highlights / Midtones /
Shadows are saved but not yet applied. Colour, the tone curve, WB and effects are applied. Next on the list.

## Two cards

| ZIP | Core | `log_level` | Use |
|---|---|---|---|
| `caduceus-round4-debug.zip` `cc1d6a8d…f5c0` | debug, `a63141f6…7c5e` (as round 3) | debug | if something goes wrong |
| `caduceus-round4.zip` `8a6038ec…ac6f` | release, `2fb3cab7…9ed0` (as round 3) | info | playing around |

## Install

1. **Back up.** Copy the card's `OMKIT` folder to your computer as `OMKIT-before`. This is your rollback.
2. **Replace.** Delete `OMKIT` from the card, then copy this ZIP's `OMKIT` folder to the card root.
3. **Keep your recipes.** Copy these from `OMKIT-before/CADCOLOR` into `OMKIT/CADCOLOR`:
   - `STUDY2A/B.DAT` and `MONO2A/B.DAT`;
   - `CUSTOM.DAT` and `CURRENT.DAT`, if you have them.

To go back to before, restore `OMKIT-before`.
