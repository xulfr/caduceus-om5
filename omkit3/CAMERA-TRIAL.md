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
The first seven matter most, the rest can wait for another day. **New on this card: test 7 alone** (the bird). What you have already tested on `0084-20008dbd` need not be done again.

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
7. **Bird.** Off and on. OK for the control panel, Subject Detection, **Birds**. The shooting screen, a real bird if you can: a monitor's fine stripes hide birds from the detector.
   a. **Frames.** The bird it goes for has a white frame, a second one round it and a small one on its eye. Other birds have grey frames. None of these is green.
   b. **Which bird.** Two birds: the one nearest the middle is white. Then one small focus target over the other bird: that one turns white.
   c. **Size.** A bird in the middle that is not very big: does the frame go to the bird, not round the whole picture? How long does it take?
   d. **C-AF, half-press held.** The bird moves, or a branch passes in front for less than a second: does the focus stay on it? While you hold, another bird must not take over. Take a few photos: is the eye sharp?
   e. **Edges.** A bird at the very edge: the focus goes to its nearest part. If it is out of reach, its frame is grey.
   f. **C-AF+TR**, half-press held: does the focus go to the bird and stay with it?
   g. Subject Detection **Off**: the frames go and stay away.
   While you hold half-press the camera draws its own green frames, and ours are hidden. In S-AF the camera does not ask for a bird: the frames are there, the focus is the camera's own.
   **Not on card `0084-ee7ba2fa`, for the next one:**
   g. **S-AF.** A small focus target away from the bird, half-press: does the focus go to the bird, with the green frame on it? Then move the target by hand: is it where you put it?
   h. **Lock.** Menu, Button Settings, Rec button: Subject Selection. Two birds: a press puts "Lock" over the white frame, and it stays on that bird when the other comes nearer. Hold the button and turn a dial: the other bird. Press again: no "Lock".
   i. **XPan.** A bird above or below the lines has no frame.
   At a freeze or a restart do not choose Birds again and send the log: the next start has it Off by itself.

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
- High Res Shot and movies ignore the crop and the border.
- Before you take this card out for good, use a stock mode: otherwise the camera stays on the recipe's ISO. A crop leaves Image Aspect at 16:9, 5:4 at 4:3.

**To switch a part off**, in `OMKIT/OMKIT.INI`: `focus_stack = off` under `[CADDRV]`, `iso = off` under `[CADCOLOR]`.

The older, longer lists are in the repository, `docs/archive/CAMERA-TRIAL-2026-12-30.md`.
