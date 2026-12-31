# One card, one list (31 December 2026)

Everything built so far is on this card: Studio with all its features, films, looks from other cameras, saved photos and RAW, crops, borders, ISO in a recipe, focus stacking, and
the bird and eye detector. It replaces every earlier card and list. **Not camera-tested**: the emulator has no lens, no autofocus and develops no picture. Nothing to flash.

**Before you start**
1. Copy the whole `OMKIT` folder from your present card to your computer. It is your way back: older cards cannot save to a library that this card has saved.
2. Put this card's files on. From the copy, put these back into the new `OMKIT/CADCOLOR`: `STUDY2A.DAT`, `STUDY2B.DAT`, `MONO2A.DAT`, `MONO2B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT`, `STYLE.DAT`, and `MONOFX.DAT` if it is there.
3. P mode, RAW+JPEG, Image Aspect 4:3. After a copy over USB: lever off, wait 10 seconds, on, twice.

**Stop** at a restart, a freeze, a black screen that stays or wrong colours, and send `OMKIT/LOG/CORE.LOG` with the number of the test. "Off and on" means lever off, wait 10 seconds, on.
The first eight matter most. The rest can wait for another day.

## The first eight

1. **Start.** Off and on, open Studio at once, three times. It opens, stays open and has your recipes.
2. **Recipe and photo.** Use a recipe with grain and glow, and take a photo: it looks like Live View, with grain and glow. Off and on, shoot at once: the first photo has them too. The same with a mono recipe.
3. **Saving.** Take a burst of about 20. While the card light is on, change a recipe in Studio and half-press to leave. A minute later, off and on: the change is there.
4. **Bird.** Press OK for the control panel. Where Face & Eye Detection was is now Subject Detection: turn it to **Birds**. Point at a bird, or at a large bird photo on a computer screen. Is there a
   frame round the bird, and a small one on its eye? Do they follow when you pan? Is Live View as smooth as before? If no frame comes within 10 seconds, send the log.
   Then point at a few things without a bird: how often does a frame come up there?
5. **Focus on the eye.** C-AF, all focus targets, a bird that does not fill the picture. Half-press and hold: is the eye sharp in the photo? The same with Subject Detection **Off**, to compare.
6. **Shooting with it on.** Three single photos, then a burst of 20 with C-AF. All are saved, and the frame comes back afterwards.
7. **Crop.** Studio, More, Crop, **XPan**, OK. Lines show the shape, the focus target stays between them, and the JPEG is 5184 x 1920. The RAW is whole. Off and on: still XPan. Then crop Off, and Image Aspect back to 4:3.
8. **Your own ISO comes back.** Set ISO 800. Use a recipe with ISO 320 (Studio, the ISO tool): the camera shows 320. Off and on: still 320. Then the stock mode Natural: 800 again.

## The others

9. **Border.** Studio, Effects, Down, Border, White 3: an even white border on all four sides of the JPEG. The next recipe without one has none.
10. **Focus stacking** with an autofocus lens that could not do it before: the menu lets you choose it. Tripod, 5 shots. Look at the stack at full size, the edges above all: soft or doubled?
11. **Saved photo in Studio.** Take the same scene with a strong recipe and in Natural. Studio, Up, See it on a photo, the first one, then the stock mode Natural: does it look like the second?
12. **Recipe on a RAW.** Play, a RAW, OK, RAW Data Edit, Current. The front dial changes the recipe and the preview. Yes makes a JPEG that looks like it. How many seconds does a preview take?
13. **Recipe from a photo.** Open `looklab-next-alpha.html` on your computer, Recipe from a photo, one of your new JPEGs: its recipe is there, with the right settings.
14. **Lamps in the dark**, one white and one warm. Star Light 5: thin rays in each lamp's colour. Then Clarity -5 alone: the light round the white lamp is not pink.
15. **Films and other cameras.** Studio, Film, Portra 400, a photo: as in Live View. Then put the OM-3's `FILMS.BIN` in a folder `OM3MOD` at the top of the card: the Colour list has its looks.
16. **Rec button.** Button Settings, Rec button, Subject Detection: a press turns it off and on again.

At the end send `OMKIT/LOG/CORE.LOG`, `SEEN0.BMP` and `SEEN1.BMP` from `OMKIT/CADFIND` (what the detector saw), one XPan JPEG and the focus stack.

**Known, not faults**
- Nothing is detected until you choose Birds, nor with the dial at movie. Please start no movie from P mode while Birds is on: that has not been looked at.
- C-AF+TR and S-AF do not follow the bird, only C-AF.
- High Res Shot and movies ignore the crop and the border.
- Before you take this card out for good, use a stock mode: otherwise the camera stays on the recipe's ISO. A crop leaves Image Aspect at 16:9.

**To switch a part off**, in `OMKIT/OMKIT.INI`: `detect = off` under `[CADFIND]`, `follow = off` under `[CADBIRD]`, `focus_stack = off` under `[CADDRV]`, `iso = off` under `[CADCOLOR]`.

The older, longer lists are in the repository, `docs/archive/CAMERA-TRIAL-2026-12-30.md`.
