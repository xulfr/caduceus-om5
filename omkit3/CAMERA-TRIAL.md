# One card, one list (31 December 2026)

Everything built so far is on this card: Studio with all its features, one file for all your recipes, films, recipes from other cameras, saved photos and RAW, crops, borders, ISO in a recipe, focus stacking, and
the bird and eye detector. It replaces every earlier card and list. **Not camera-tested**: the emulator has no lens, no autofocus and develops no picture. Nothing to flash.

**Before you start**
1. Move the whole `OMKIT` folder from your present card to your computer. It is your way back.
2. Put this card's `OMKIT` folder on in its place. From the cards named `0083-` your recipes can come along: copy `OMKIT/CADCOLOR/RECIPES.TXT` from the old folder into the new one.
   **Recipes from cards before that do not come along**: this card starts with ten colour and six mono recipes. To keep an old colour recipe,
   open a photo taken with it in `looklab-next-alpha.html` (Recipe from a photo), and save it for the OM-5.
3. P mode, RAW+JPEG, Image Aspect 4:3. After a copy over USB: lever off, wait 10 seconds, on, twice.

**Stop** at a restart, a freeze, a black screen that stays or wrong colours, and send `OMKIT/LOG/CORE.LOG` with the number of the test. "Off and on" means lever off, wait 10 seconds, on.
**Test 4 first**: Birds has not worked on any card yet. The last one stopped before it looked at a picture. Then the rest of the first eight, which matter most. The rest can wait for another day.

## The first eight

1. **Start.** Off and on, open Studio at once, three times. It opens, stays open and shows the recipes.
2. **Recipe and photo.** Use a recipe with grain and glow, and take a photo: it looks like Live View, with grain and glow. Off and on, shoot at once: the first photo has them too. The same with a mono recipe.
3. **Saving.** Take a burst of about 20. While the card light is on, change a recipe in Studio and half-press to leave. A minute later, off and on: the change is there, and `OMKIT/CADCOLOR` on the card has `RECIPES.TXT`.
4. **Bird.** First only this: off and on, choose Birds as below **once**, and leave the camera alone for a minute in the shooting screen. The camera tests its image engine step by step and writes each step in the log. Then point it at a bird.
   If no frame comes, or at a freeze or a restart: **do not choose Birds again**, send the log. It says which step failed. The next start has Subject Detection at Off by itself, and the other tests can go on without it.
   If frames come: off and on, and see that they come again. Then on with the test.
   Press OK for the control panel. Where Face & Eye Detection was is now Subject Detection: turn it to **Birds**. Point at a bird, or at a large bird photo on a computer screen. Is there a
   frame round the bird, and a small one on its eye? Do they follow when you pan? Is Live View as smooth as before? If no frame comes within 10 seconds, send the log.
   Then point at a few things without a bird: how often does a frame come up there?
5. **Focus on the eye.** C-AF, all focus targets, a bird that does not fill the picture. Half-press and hold: is the eye sharp in the photo? The same with Subject Detection **Off**, to compare.
6. **Shooting with it on.** Three single photos, then a burst of 20 with C-AF. All are saved, and the frame comes back afterwards.
7. **Crop**, now in the camera's own Aspect control, no longer in Studio. OK for the control panel, on Aspect (4:3) turn the dial: after 3:4 come **5:4, 21:9 and XPan**. Go through them, and back to 16:9 and 4:3, with a look at Live View after each: the lines
   change every time, XPan is flatter than 21:9, and the sign at the top says the shape. OK on Aspect gives the row of choices, and Image Aspect in the menu has them too. In XPan the focus target stays between the lines, and the JPEG is 5184 x 1920, the RAW whole. Off and on: still XPan. Then 4:3.
8. **Your own ISO comes back.** Set ISO 800. Use a recipe with ISO 320 (Studio, the ISO tool): the camera shows 320. Off and on: still 320. Then the stock mode Natural: 800 again.

## The others

9. **Border.** Studio, Effects, Down, Border, White 3: an even white border on all four sides of the JPEG. The next recipe without one has none.
10. **Focus stacking** with an autofocus lens that could not do it before: the menu lets you choose it. Tripod, 5 shots. Look at the stack at full size, the edges above all: soft or doubled?
11. **Saved photo in Studio.** Take the same scene with a strong recipe and in Natural. Studio, Up, See it on a photo, the first one, then the stock mode Natural: does it look like the second?
12. **Recipe on a RAW.** Play, a RAW, OK, RAW Data Edit, Current. The front dial changes the recipe and the preview. Yes makes a JPEG that looks like it. How many seconds does a preview take?
13. **Recipe from a photo.** Open `looklab-next-alpha.html` on your computer, Recipe from a photo, one of your new JPEGs: its recipe is there, with the right settings.
14. **Lamps in the dark**, one white and one warm. Star Light 5: thin rays in each lamp's colour. Then Clarity -5 alone: the light round the white lamp is not pink.
15. **Film.** Studio, rear dial to Film: 32 films. Choose Portra 400, OK, a photo: as in Live View. Off and on: still Portra 400. Then edit Portra 400: your version is in Colour as Portra 400 2, and the film is as before. The same with Tri-X 400: yours is in Mono.
    Delete a starter in Colour: it goes. Up, Add recipes brings it back.
    If you have the OM-3's `FILMS.BIN`, put it in a folder `OM3MOD` at the top of the card: its recipes are under Add recipes too.
16. **LookLab and the camera.** Open `RECIPES.TXT` from the card in `looklab-next-alpha.html`: all your recipes are there, mono too. Change one, add one, Save, card back in the camera: Studio shows both.
17. **The question.** Copy `RECIPES.TXT` to your computer, make a new recipe on the camera, then copy the older file back. Studio asks "Add 1 newer recipe?". Add them: it is in the list again.
18. **Rec button.** Button Settings, Rec button, Subject Detection: a press turns it off and on again.

At the end send `OMKIT/LOG/CORE.LOG`, `SEEN0.BMP` and `SEEN1.BMP` from `OMKIT/CADFIND` (what the detector saw), one XPan JPEG and the focus stack.

**Known, not faults**
- Nothing is detected until you choose Birds, nor with the dial at movie. Please start no movie from P mode while Birds is on: that has not been looked at.
- C-AF+TR and S-AF do not follow the bird, only C-AF.
- High Res Shot and movies ignore the crop and the border.
- Before you take this card out for good, use a stock mode: otherwise the camera stays on the recipe's ISO. A crop leaves Image Aspect at 16:9, 5:4 at 4:3.

**To switch a part off**, in `OMKIT/OMKIT.INI`: `detect = off` under `[CADFIND]`, `follow = off` under `[CADBIRD]`, `focus_stack = off` under `[CADDRV]`, `iso = off` under `[CADCOLOR]`.

The older, longer lists are in the repository, `docs/archive/CAMERA-TRIAL-2026-12-30.md`.
