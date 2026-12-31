# One card, one list (31 December 2026)

Everything built so far is on this card: Studio with all its features, one file for all your recipes, films, recipes from other cameras, saved photos and RAW, crops, borders, ISO in a recipe, focus stacking, and
the bird and eye detector. It replaces every earlier card and list. **Not camera-tested**: the emulator has no lens, no autofocus and develops no picture. Nothing to flash.

**Before you start**
1. Move the whole `OMKIT` folder from your present card to your computer. It is your way back.
2. Put this card's `OMKIT` folder on in its place. From the cards named `0083-` and `0084-` your recipes can come along: copy `OMKIT/CADCOLOR/RECIPES.TXT` from the old folder into the new one.
   **Recipes from cards before that do not come along**: this card starts with ten colour and six mono recipes. To keep an old colour recipe,
   open a photo taken with it in `looklab-next-alpha.html` (Recipe from a photo), and save it for the OM-5.
3. P mode, RAW+JPEG, Image Aspect 4:3. After a copy over USB: lever off, wait 10 seconds, on, twice.

**Stop** at a restart, a freeze, a black screen that stays or wrong colours, and send `OMKIT/LOG/CORE.LOG` with the number of the test. "Off and on" means lever off, wait 10 seconds, on.
The first seven matter most, the rest can wait for another day. **Bird detection has not worked on any card yet**: test 7 says what to do if it fails again.

## The first seven

1. **Start.** Off and on, open Studio at once, three times. It opens, stays open and shows the recipes.
2. **Recipe and photo.** Use a recipe with grain and glow, and take a photo: it looks like Live View, with grain and glow. Off and on, shoot at once: the first photo has them too. The same with a mono recipe.
3. **Saving.** Take a burst of about 20. While the card light is on, change a recipe in Studio and half-press to leave. A minute later, off and on: the change is there, and `OMKIT/CADCOLOR` on the card has `RECIPES.TXT`.
4. **Crop**, now in the camera's own Aspect control, no longer in Studio. OK for the control panel, on Aspect (4:3) turn the dial: after 3:4 come **5:4, 21:9 and XPan**. Go through them, and back to 16:9 and 4:3, with a look at Live View after each: the lines
   change every time, XPan is flatter than 21:9, and the sign at the top says the shape. OK on Aspect gives the row of choices, and Image Aspect in the menu has them too. In XPan the focus target stays between the lines, and the JPEG is 5184 x 1920, the RAW whole. Off and on: still XPan. Then 4:3.
5. **Your own ISO comes back.** Set ISO 800. Use a recipe with ISO 320 (Studio, the ISO tool): the camera shows 320. Off and on: still 320. Then the stock mode Natural: 800 again.
6. **Film.** Studio, rear dial to Film: 32 films. Choose Portra 400, OK, a photo: as in Live View. Off and on: still Portra 400. Then edit Portra 400: your version is in Colour as Portra 400 2, and the film is as before. The same with Tri-X 400: yours is in Mono.
   Delete a starter in Colour: it goes. Up, Add recipes brings it back.
   If you have the OM-3's `FILMS.BIN`, put it in a folder `OM3MOD` at the top of the card: its recipes are under Add recipes too.
7. **Bird.** Off and on. OK for the control panel: where Face & Eye Detection was is now Subject Detection. Turn it to **Birds** once, and leave the camera alone in the shooting screen for a minute: it tests its image engine first.
   Then point it at a bird, a large photo or a video of one on a screen will do. Is there a frame round the bird, and a small one on its eye? Do they follow, and is Live View as smooth as before? Then C-AF with all focus targets and half-press: is the eye sharp in the photo?
   If no frame comes, or at a freeze or a restart: **do not choose Birds again**, send the log. The next start has it Off by itself, and the other tests can go on.

## The others

8. **Border.** Studio, Effects, Down, Border, White 3: an even white border on all four sides of the JPEG. The next recipe without one has none.
9. **Focus stacking** with an autofocus lens that could not do it before: the menu lets you choose it. Tripod, 5 shots. Look at the stack at full size, the edges above all: soft or doubled?
10. **Saved photo in Studio.** Take the same scene with a strong recipe and in Natural. Studio, Up, See it on a photo, the first one, then the stock mode Natural: does it look like the second?
11. **Recipe on a RAW.** Play, a RAW, OK, RAW Data Edit, Current. The front dial changes the recipe and the preview. Yes makes a JPEG that looks like it. How many seconds does a preview take?
12. **Recipe from a photo.** Open `looklab-next-alpha.html` on your computer, Recipe from a photo, one of your new JPEGs: its recipe is there, with the right settings.
13. **Lamps in the dark**, one white and one warm. Star Light 5: thin rays in each lamp's colour. Then Clarity -5 alone: the light round the white lamp is not pink.
14. **LookLab and the camera.** Open `RECIPES.TXT` from the card in `looklab-next-alpha.html`: all your recipes are there, mono too. Change one, add one, Save, card back in the camera: Studio shows both.
15. **The question.** Copy `RECIPES.TXT` to your computer, make a new recipe on the camera, then copy the older file back. Studio asks "Add 1 newer recipe?". Add them: it is in the list again.

At the end send `OMKIT/LOG/CORE.LOG`, one XPan JPEG and the focus stack.

**Known, not faults**
- Subject Detection does not find anything yet: leave it Off.
- High Res Shot and movies ignore the crop and the border.
- Before you take this card out for good, use a stock mode: otherwise the camera stays on the recipe's ISO. A crop leaves Image Aspect at 16:9, 5:4 at 4:3.

**To switch a part off**, in `OMKIT/OMKIT.INI`: `focus_stack = off` under `[CADDRV]`, `iso = off` under `[CADCOLOR]`.

The older, longer lists are in the repository, `docs/archive/CAMERA-TRIAL-2026-12-30.md`.
