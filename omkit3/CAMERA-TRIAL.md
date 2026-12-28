# OMKit 0.3.0 line: first camera trial (written 2026-12-17)

Host-built and OM-Emu only. Nothing here has run on a camera. Card files only: OMKit 0.3.0's loader stub is
byte-identical to the 0.2.0 queue's, so the loader already on the camera stays as it is. Nothing to flash.

## Before you start
- Keep your old card's `OMKIT` folder (copy it off). Copy `STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT`
  and `STYLE.DAT` from its `OMKIT/CADCOLOR` into this card's `OMKIT/CADCOLOR`.
- Use the debug card (`caduceus3-...-debug.zip`): log level debug and the RAM log that outlives a restart.
  The answers are in `OMKIT/LOG/CORE.LOG`. Going back is copying the old `OMKIT` folder back.
- Studio is on (`[CADCOLOR] studio = on`; the debug card also logs each Studio key as `trace:` lines). Its screens
  are drawn by core's renderer (the service `core.draw`); a touch over Studio's whole screen goes to Studio, not to the
  camera's screen under it (`[CADDRV] touch = pass` gives every touch back to the camera).
- **Safe mode.** Core records each start in its store. If the camera stops twice while the same extension or module
  starts, with no completed start in between, it is turned off and the log says so at every start (copy a new version of
  the file, or start once with INFO held, to try it again). Holding **INFO** while the camera starts loads no extension at all (not the half-press any more: a shot
  taken at once after power-on held it, and that start ran without Studio, D53).

## Photos that remember their recipe (2026-12-28)

Card `caduceus3-0057-0b9c9c59-debug-effects-strip.zip`: the photo card 0057-`fc88f5a3` with one thing more (D130 to D134). A photo taken with a colour recipe has the recipe in its EXIF comment,
and "See it on a photo" takes it off before it shows another. Steps 39 to 46 here; 18 to 38 in the next section, 1 to 17 in the one after. Nothing to flash. Emulator and
host tests only: **not camera-tested.** Copy your `OMKIT/CADCOLOR` folder to your computer first, as always. Camera on RAW+JPEG.

39. Studio, a strong colour recipe, OK, close Studio, wait a second, take a photo of something colourful. Look at it in Play, then on a computer or phone: it opens
    everywhere as usual. Its EXIF field **User Comment** (exiftool, Lightroom, macOS Preview's inspector) reads `Caduceus`, the recipe's name and a short code. The ORF has it too.
40. The same scene, same light, in the camera's **Natural**.
41. Studio, Up, See it on a photo, the photo from 39: below it stands "Taken with .. Its look is taken off first." Camera list, Natural: it looks like the photo from 40.
    Say what differs. **This is the step that matters most.**
42. Back to the recipe of 39: it looks like the photo from 39 in Play. Another strong recipe: it looks the same on the photo from 39 as on the one from 40.
43. 39 and 41 with a film, with Color Creator, and with a recipe that has a tone curve, colour grade and an amber or green shift.
44. A burst and a bracket with a recipe: all photos are there, no slower than before.
45. Play, the RAW from 39, RAW Data Edit, Current, another recipe, Yes. In Studio the new JPEG says that other recipe's name. Once more with Custom 1 and Yes: no note.
46. A photo in a stock mode, a black and white recipe, and an old photo from before this card: no "Taken with", and shown as before.

Not faults: glow, grain, halation, clarity, sharpness and a recipe's Kelvin number stay in the photo. A shot within a quarter of a second of a change of recipe can have the other
one's name. `[CADCOLOR] remember = off` in `OMKIT.INI` writes nothing into photos (the name can be read by whoever gets the file).
In the log: `EXIF UserComment: Caduceus ..` at a change of recipe; `photo: .. shown, .. its recipe taken off`.
## One card in several cameras (2026-12-28)

Card `caduceus3-0060-e5b26db3-debug-effects-strip.zip`: the photo card `0057-fc88f5a3` with patch 0060, by which Studio reads the OM-3's and the E-P7's look files in those
cameras' own folders on the card (D140 to D142). Nothing to flash. Emulator and host tests only: **not camera-tested.** C1 to C8 need no other camera: the folder
and a look file are enough (`FILMS.BIN` from Caduceus for OM-3, `LOOKS.BIN` from Caduceus for E-P7, or either saved by LookLab).

Copy `OMKIT/CADCOLOR` from your present card first (your recipes). Delete `FILMS.BIN` there if you had put one in: it goes before the folders.

C1. The card as it is, no `OM3MOD` and no `EP7MOD`: start-up, the first photo and Studio's lists are as on the photo card.
C2. Camera off, the card in the computer: make a folder `OM3MOD` at the top of the card and put `FILMS.BIN` in it. Colour lists that file's looks, in
    place of the built-in ones; your recipes and the films are still there. Switch on and shoot at once: is the first photo as quick as before?
C3. Use one of the looks and take a photo. Edit another, go back to the list, off and on: the edit, and a star, are still there.
C4. On the computer: `OM3MOD` holds the same one file, with its old date.
C5. **USB cable**, the camera on, Storage: replace `OM3MOD/FILMS.BIN` with another one, eject, pull the cable. The camera restarts by itself once and Studio has the new looks.
    The same again with nothing changed: no restart.
C6. Add `EP7MOD` with the E-P7's `LOOKS.BIN`: the OM-3's looks stay. `other_looks = ep7` under `[CADCOLOR]` in `OMKIT/OMKIT.INI`: the E-P7's come. Take that line out again.
C7. The OM-3's file from its v0.42 or later with a black and white film in it: that film is not listed, the others have their curves.
C8. Delete both folders: the built-in looks are back, with your recipes.
C9. Only with an OM-3 or an E-P7 at hand: the same card in both, a few photos in each, in turn. Each camera's looks, settings and photos are as they were left.

In the log: C2 `OM3MOD\FILMS.BIN: 20 looks from the OM-3`; C5 `card: the OMKit files were replaced while this run went on (C:\OM3MOD\FILMS.BIN)`, or without a change
`its OMKit files are the ones this run loaded`.
## The save line and the pink halo (2026-12-28)

Two fixes on top of the photo card (branch `claude/project-thread-m0d1pr`, D150, D151), three checks. Emulator and host tests only: **not camera-tested.**

S1. In Studio, on a recipe, open More and **tap** Favourite twice with a finger (the first tap picks it). Touch nothing: "Saving to card" becomes "Favourite updated"
    by itself, within about a second. The same with a mono recipe.
S2. Change a number, press MENU twice and turn the front dial at once, then wait: "Saving to card", if it comes, goes by itself. The change is there after off and on.
S3. At night or in a dark room, a bright **white** lamp or a lit shop front, blown out, dark around it. The same photo with Clarity -5 and Clarity 0: the light round
    the lamp at -5 is white or grey, not pink. A coloured lamp keeps its colour. One photo at Clarity +5: as on the card before.
## Studio's speed and the faults found on 2026-12-28 (D160 to D168)

Not a card of its own: these go into the next combined card. Emulator and host tests only: **not camera-tested.**

F1. Any slider with the dial, one step at a time, then fast: the picture follows each step at once, and the last step is always
    the one you see. Did it feel quicker than the last card?
F2. Take a burst of about 20 RAW+JPEG, open Studio while the card light is still on, change a recipe and close Studio. No "Not saved";
    a minute later, off and on: the change is there.
F3. Change a recipe and press OK, open Studio again at once and change it more. Off and on: the later change is there, once.
F4. Save a new recipe with a short name, off and on, open Studio: it is marked as the one in use.
F5. Change a colour recipe and go straight to the Mono list, open one, come back: the colour change is kept.

What we read in the log: the time from `module CADCOLOR` read to started, `built in` and `shown in` of Studio's frames, against card 0057's.

## Both photo features on one card (2026-12-27)

Card `caduceus3-0057-fc88f5a3-debug-effects-strip.zip`: card 0056-`f19f827a` with two things more, recipes on a RAW in Play (D120) and a saved photo in place of Live View in
Studio (D118, D119). It takes the place of 0056-`13fcebd5` and 0057-`6b5b250d`, which have one of them each. This is the one list for it: 18 to 38 here, and
1 to 17, card 0056's own, in the next section. Nothing to flash. Emulator and host tests only: **not camera-tested.** The emulator develops no picture, so the
colours of a new JPEG are seen here for the first time.

**First copy the whole `OMKIT/CADCOLOR` folder from your present card to your computer** (your recipe library), as for 0056. Set the camera to RAW+JPEG. No photo on
the card is ever changed; a Yes in Play makes a new JPEG.

**Recipes on a RAW, in Play**
18. Picture mode Natural, Studio's own recipes not in use. Play, a RAW photo, OK, **RAW Data Edit**, **Current**: the camera's preview with
    Yes / No, as before. Turn the **front dial** one step: the heading says "Colour: Portra 400" (or your first recipe) and the preview is made
    again in its colours. Say about how many seconds that takes.
19. On through a few recipes, then the **rear dial**: Film, Mono, and back. The preview follows the heading each time. A turn while a preview is
    still being made does nothing; that is meant. If a Mono preview stays in colour, turn once more, and send the log.
20. **Yes** on a colour recipe: a new JPEG. Take the same scene with that recipe in Studio, or compare with a photo that was taken with it: the
    colours agree. The same with a film and with a **mono** recipe.
21. A recipe with glow, grain or halation: they are in the new JPEG (look at 100 %).
22. Leave with No, with MENU, with a half-press, and once with the lever while the preview shows. Afterwards the picture mode, Live View and
    the next photo are as they were.
23. Put a recipe on a Colour Profile in Studio, then Play, a RAW, RAW Data Edit, Current without turning a dial: the preview has that
    recipe now (it was plain Natural before). Custom 1, Custom 2 and ART BKT work as the camera always did.
24. Off and on straight into Play (the Play button right after switching on), and step 18 at once: the recipe shows, as before. If a
    preview takes about 8 seconds and comes without the recipe, say so and send the log.

If a preview never comes: lever off, wait up to four minutes before taking the battery out, then send the log. What we read in it: `raw edit:
starts ..`, `raw edit: made with the look (look .., waited .. ms)`; a problem says `raw edit: without the look: ..` and why.

**A saved photo in Studio**
25. Take four photos in the picture mode **Natural**: a street or a garden with many colours, a face or skin, a bright sky, something dark. Open Studio,
    turn to a colour recipe, press Up, choose **See it on a photo**. The newest photo is there within about two seconds, the right way up, and
    beside it nothing of Live View shows. How long did it take?
26. Front dial: older and newer photos. It stops at the first and the last. Rear dial: Live View, then the photo again, at once.
27. OK, then turn through the recipes slowly and then fast: the photo follows within about a quarter of a second, nothing hangs or flickers.
28. Down, HSL, a colour that is in the photo: hue, saturation, lightness. Tone curve. Colour grade. White balance amber and green. Each shows on the photo.
    Up from the first row folds the tools away: more of the photo is seen.
29. **The colours.** Camera list, Natural: a photo taken in Natural looks as it does in Play. Then choose a strong recipe and look at the photo (a picture of the
    screen with a phone helps), press OK and take the same scene again with that recipe. Compare with the new photo in Play. Say what differs:
    lighter, darker, a colour that is off.
30. **Hue direction.** On the photo, HSL, Red-orange (a plain red object) hue +7: in the emulator it goes to pink, while Studio's own slider shows yellow-orange
    at that end. Now the same on Live View with a red object. Which of the two does Live View follow, and does a new photo agree?
31. Mono list and, with film presets on the card, the Film list: the photo follows there too.
32. In the tools, More, **Photo**: the same screen. MENU goes back.
33. Leave by MENU, by a half-press and by OK: the camera's own screen is normal and Live View is back. Open Studio again: it is on Live View.
34. Take a photo with the photo still showing in Studio (half-press, then shoot): it is saved, with the recipe in use.
35. Photos from another folder, a photo taken upright, one from another camera, one edited on a computer: each is shown or Studio says why not.

Not faults: the photo's own white balance stays (a recipe set to a Kelvin number or a preset shows no change); no grain, glow, halation, clarity or sharpness on the photo; blown
parts stay white; a photo taken with an ART filter or in black and white, or with a recipe on an older card, keeps that look and the new one comes on top.

In the log: `services: core.photo`, and for each photo `photo: .. shown, mode .., its preview; read in .. ms, coloured in .. ms`.

**The two together**
36. Studio on a saved photo with a **mono** recipe, leave with a half-press, straight to Play, a RAW, RAW Data Edit, Current, rear dial to Mono: the preview is black and
    white. Yes. Then off and on, and the same with a recipe with glow and grain.
37. Straight from there into Studio, Up, See it on a photo: the newest photo is the JPEG just made in Play. After a colour recipe it says "Taken with .. Its look is
    taken off first."; a black and white one stays black and white.
38. Choose one recipe. See it on a photo taken in Natural in Studio, and put it on that photo's RAW in Play. The two agree but for grain, glow, halation, clarity,
    sharpness and a recipe's white balance preset or Kelvin number, which only the new JPEG has. Say what else differs.

## The combined card (2026-12-24): newest OM Kit, film presets, looks from the OM-3 and the E-P7, Star Light and Clarity

Card `caduceus3-0056-f19f827a-debug-effects-strip.zip`. **It replaces cards 0054, 0055 (both), `0041-looks` and 0056-`81c2cf8b`**, and every 0041 card. Nothing to flash. Emulator and host
tests only: **not camera-tested.**

**First copy the whole `OMKIT/CADCOLOR` folder from your present card to your computer.** It holds your recipe library (`STUDY2A.DAT`,
`STUDY2B.DAT`). Once you save an edited film, older cards cannot read that library. To go back to an older card, put the copy back.

Copy your recipes over as described above. Stop at a restart the steps do not ask for, a freeze, a blank screen that stays or
foreign colours, and send `OMKIT/LOG/CORE.LOG` with the step's number. Otherwise send the log once, at the end. "Off and on" is: lever off, wait
10 seconds, lever on.

**The new base**
1. Off and on, open Studio as soon as you can. Three times. It opens, stays open, and lists your own recipes.
2. Use a mono recipe, off and on, shoot at once: the photo is mono. The same with a recipe with glow and grain: the first photo has both.
3. Turn a dial fast and drag in HSL, Colour grade and the Tone curve. Leave by MENU, by a half-press and by OK. Nothing flickers or hangs,
   and the camera's own screens look normal.
4. Live ND: one photo with ND16, one with ND32.
5. Connect in Storage mode, change nothing, eject, unplug: no restart.

**Film presets**
6. Turn the rear dial to **Film** (between Colour and Mono): 32 films. Turn through them, slowly and then fast: Live View follows within about
   a second and nothing hangs. A film whose name a look already has shows a number ("Portra 400 2").
7. Use the Portra 400 film and take a photo: it looks like Live View did. Off and on, shoot at once: still the film. Tri-X 400 gives black and white.
8. Portra 400 film, Down, HSL: Red's saturation up, then Blue's hue. Only those colours move. MENU to the list: it stays in its place with a dot.
   Trash, Restore: the plain film again.

**Looks from the other cameras** (off and on after each change to the card)
9. With the Portra 400 film in use, copy the OM-3's `FILMS.BIN` into `OMKIT/CADCOLOR`. Colour lists 20 looks, from Portra 400 to Natura 1600; the
   films and your recipes are still there, and Studio opens on the film, not on the look of that name.
10. Use Velvia 50 and take a photo: it agrees with Live View. Edit it, go back to the list, off and on: the edit is still there.
11. Swap `FILMS.BIN` for the E-P7's `LOOKS.BIN`. Use CineStill50D: glow and halation, in the photo only.
12. **Hue direction**, which no test here can settle: with the E-P7's Classic Neg, a blue sky and green leaves both go towards cyan. If
    the sky goes violet and the leaves yellow, the direction is wrong: say so.
13. Delete `LOOKS.BIN`: the looks of step 1 are back.

**Star Light and Clarity** (new on this card; four photos, all other effects off unless named)
14. In the dark, a white lamp and a warm one (a street lamp, a lit window) in one picture, Star Light 5: the vertical ray is one thin line like the
    horizontal one, each star has the colour of its lamp, and there are no solid red patches.
15. A scene with light and shade, Clarity +5, then -5. At +5 the shadows get deeper as well as the lights brighter, with no black rim beside a bright
    edge. At -5 the picture is softer; a pink glow round a blown white light is known.
16. The lamps again with Star Light 3, Glow 3, Halation 3 and Clarity +3 together: the photo is finished and saved, and no effect is missing.

**Picture modes unticked in the camera's menu** (D117)
17. In the camera's own menu untick a picture mode and an ART filter, then open Studio: neither is in Camera or Art, and nothing says
    "Not available now". Tick them again: both are back.

There is no step for a frozen camera: if it ever stops answering, put the lever off and wait up to four minutes before taking the battery
out, then send the log.

What we read in the log: 1 `pm: entry`; 2 `boot: first picture mode rebuild`, `stills ready: a still of key .. waited`; 5 `card: back after`;
6 `32 films in OMKIT\FILMLOOK`; 7 `colour tables on, film ..` and no `colour tables refused`; 9 `FILMS.BIN: 20 looks from the OM-3`; 11 `LOOKS.BIN: .. looks
from the E-P7`; nowhere a line with `rescue`. The longer lists of cards 0054, 0055 and `0041-looks` are in this file's history.

## Earlier: card 0041 (2026-12-22, night): Colour grade, the start-up faults, old files after a USB copy

Card `caduceus3-0041-dd836365-debug-effects-strip.zip`. **It replaces cards 0039 and the earlier 0041s, `cf16fc67`, `8b484e62` and `a923c978`** (the same but for steps 6 to 9 and 16 to 19). Host tests only when it was handed over: not camera-tested.
Copy your recipes over as described above. Do the steps in order. Stop at a restart that the steps do not ask for, a freeze, a
blank screen that stays or foreign colours, and send `OMKIT/LOG/CORE.LOG` with the step's number. Otherwise send the log once, at the end.

"Open Studio" means: from shooting, press OK for the control panel, move to Picture Mode, press OK.

**Copying the card**

1. Copy the card over USB as usual and unplug. Card 0039 is still the one running, so once more: lever off, wait 10 seconds, lever
   on. Open Studio, press **Down** in any recipe, and go along the rail to Colour grade: four large wheels. That is the new card.

**Switching on**

2. Lever off, wait 10 seconds, lever on, open Studio as soon as you can. Five times. It opens and stays open each time.
3. In Studio, half-press the shutter: Studio closes.
4. Choose a recipe with **glow**, press OK, take one photo. Lever off, wait 10 seconds, lever on, shoot at once. That first photo has
   the glow, and saves without the long wait of last time.
5. The same with a recipe with **grain**.

**Colour grade**

6. Open Studio, choose a recipe, press **Down**, then **MENU** for the rail, turn to Colour grade, press **Up**. **Left / Right** pick a
   wheel. The **rear dial** moves the point round (hue), the **front dial** out from the middle (saturation).
7. Press **Down**: the front dial now changes luminance, the slider below. Trash on a wheel puts its hue and saturation back.
8. With a finger: tap another wheel to pick it, then drag on it. Drag the luminance slider.
9. Press **INFO**: Blending and Balance. Press INFO again: the wheels.
   - **HSL**: press **INFO** until Wheel is underlined. Left / Right pick a colour, the dials move its point, Down is lightness. Drag the
     point with a finger.
   - **White balance**: press **INFO** for the grid. The rear dial (and Left / Right) goes between blue and amber, the front dial between
     magenta and green. Down is the mode: the rear dial picks it, the front dial sets the Kelvin.

**The other changes in Studio**

10. Turn a number in any tool, by dial and by finger: everything stays on the screen.
11. Leave a recipe in the Tone curve, go back to the list, choose another one and press **Down**: it opens on HSL. A new copy too (Up, OK).
    A mono recipe opens on Tone curve.
12. In the tools press **MENU** for the rail and turn left to the end: the recipe sign is highlighted. Press **Up**: your recipes.

**USB, with this card running**

13. Connect in Storage mode, delete OMKIT, copy this same card again, eject, unplug, and leave the lever on. The camera restarts by itself
    within about 10 seconds.
14. Connect in Storage mode, change nothing (copy the log off if you like), eject, unplug. The camera does **not** restart.
15. Then take a photo and switch off.

**Detail**

16. In a colour recipe open Detail: five tiles. **Left / Right** pick a tile, the **front dial** is always its strength. The **rear
    dial** is grain's type, or the radius of Halation and Glow; on Sharpness and Clarity it does nothing. On Halation and Glow **Down**
    puts the front dial on the threshold, **Up** back on the strength.
17. With a finger: tap a tile, drag the slider under it, tap the arrows beside the grain type.
18. Set Halation or Glow high, press OK, photograph a bright light: the photo shows it (the screen does not).
19. A mono recipe's Detail: the same five tiles, one number each; there the rear dial picks the tile too.

If an earlier 0041 (`cf16fc67`, `8b484e62`, `a923c978`) is in the camera, copying this one over it is step 13. Steps done on those need no repeat, but for 6 to 9.

Please also say: do the wheels follow your finger well, and is the text on the Colour grade screen large enough?

What we read in the log: 2 and 3 `the camera's half-press call with the shutter not pressed`, `pm: entry`; 4 and 5 `fx: set up`, `grain:
allocator large layout from the start`, `stills ready: a still of key .. waited`; 13 `the OMKit files were replaced while this run went on`;
14 `card: back after`; 15 the photo after it in the log; 18 the effects on that still.

## Two cards (2026-12-22): the list for the maintainer's Drawing and Settings and profile

Host and OM-Emu only so far. Go through the list in order; each check is there once. Stop and send `OMKIT/LOG/CORE.LOG`
at any restart, freeze, blank screen that stays, or foreign colours, with the step's number. Otherwise send the log of each
card once, at its end.

**Card A**, `caduceus3-0036-bf3d82e3-debug-effects-strip.zip`: Caduceus with the new Studio. **It replaces card 0035**, and with
it the strip card and card 0034 (D92). Copy your looks over as described above.
Done: **the one card above replaces it.**

1. Choose a Monochrome Profile. Off, then on, and touch nothing: the profile's sign is on the screen, not a blank.
2. Off, then on and shoot as fast as you can: the photo is monochrome. Once more with the shutter half-pressed while you
   switch on.
3. Hold **INFO** from before the lever until Live View, three times: no profiles in the stock carousel, no Studio, no colour
   shift after about 2 seconds. Then off, and on without INFO: the profile and Studio are back.
4. Open and close Studio ten times: five with MENU, five with OK. Twice, open it again as fast as you can after closing.
5. With Studio open: half-press and shoot. Then close it with MENU and shoot at once.
6. With Studio open, one after another: MENU to the stock menus after closing, playback, let the screen time out (30 s), let
   the camera go to sleep and wake it, switch off with the lever.
7. With Studio open, put your eye to the viewfinder and take it away again, three times.

Results of card A, 2026-12-22 (owner, with the log): 1, 3, 4, 6 and 7 pass; 15 drawings taken down, none with a blank frame
or a restart; INFO seen at the first question in all three safe starts. 2 fails: both fast shots in colour (D95, patch 0038;
to be repeated on the next card). 5 as asked is not possible: a half-press leaves Studio, on purpose; the shot after it worked.

**Card B**, `omkit-both-prs-e4f33a4-debug.zip`: OM Kit alone with both pull requests, for what Studio does not have. Put your card A `OMKIT`
folder aside first; the two must not be mixed. No Studio on this one. INFO on the Picture Mode strip puts a test drawing on
the whole screen (a panel and a bar), INFO again takes it off.

8. Open Picture Mode, INFO on and off ten times.
9. Drawing on, then leave it with the cursor: once with Color Creator chosen in the strip, once with a Color Profile (its
   editors). The row you land on may be blank for a moment, or until you move again.
10. Drawing on: half-press and shoot. Then drawing off and shoot at once.
11. Drawing on, one after another: MENU, playback, wait 8 seconds for the timeout, sleep and wake, viewfinder and back,
    switch off with the lever.
12. Choose a Color Profile. Off, then on, and touch nothing: its sign appears (Natural's may show for a moment first).
13. Choose a film look with grain. Off, then switch on half-pressed and shoot: the photo has the look and its grain.
14. Change the film look twice quickly and shoot at once. The photo should have the last look; if it has the one before, say so. Then
    turn the look off and shoot at once: stock colours. **Keep these JPEGs**: the look's name is written inside them.
15. Rename `OMKIT/OMKIT.INI` to `ALL.INI` and `OMKIT/LIVEND.INI` to `OMKIT.INI`: Live ND alone. Choose Live ND32 or ND64 from the
    camera's settings and check it works. Again after sleep, and again after changing the camera's language and back.

## Strip card (2026-12-22): the new Studio

Card `caduceus3-0034-c4c2ba64-debug-effects-strip.zip`. It holds everything of card 0034 and the new Studio screens (D81-D89).
Host and OM-Emu only. Its Studio is on card A above; this list still applies there. To see the old Studio on this card,
write `ui = classic` under `[CADCOLOR]` in `OMKIT/OMKIT.INI`; your looks are the same files either way.

The keys, on every screen: rear dial or Left/Right picks (white), front dial changes the number (peach), Up/Down rows,
Down past the last row is the tool rail, Up past the first row folds the strip, INFO the next view, OK shoots, MENU one
step back, trash resets (in Looks, deletes).

What only the camera can tell:
- **The trash button.** In a tool it should put the picked setting back to the look's own; on the rail the whole tool. In
  Looks it should ask before deleting. If a press does nothing, or acts twice, say which screen.
- **OK from inside a tool.** It should take you to shooting with the look on, from any tool, the rail and Looks.
- **Half-press while browsing.** The look on the screen should be the one in the next photo.
- **Dial directions.** Right turns should move right and raise the number, on both dials.
- **Reading it in daylight,** above all the muted grey labels and the thin grey rows on the rail.
- **Speed.** Turn both dials quickly in HSL Wheel, Colour grade and Tone curve: does the picture and the strip keep up?
- **Touch.** Tap a tool, a view, a colour; drag a slider and the white balance grid; tap the picture to fold.
- **Stock.** Camera modes and ART filters shown live, then their own settings from the rail's second place.
- **After an edit, MENU to Looks, then OK:** it should shoot at the first OK once the card has written.

## Card 0034 (2026-12-21): Drawing run in the emulator

Card `caduceus3-0034-a67691cb-debug-effects.zip`. **Use this one instead of card 0033**: the same, with one fault fixed that
the emulator showed (D80). After Studio closes, core waits a moment before it puts the camera's own display back; every
other time that wait was skipped. It is in cards 0032 and 0033, and older ones, too. The list under card 0033 is the
list for this card. Also look at:
- **Closing Studio, several times in a row.** Each close may take up to about half a second before the camera's own screen
  answers keys, every time alike. Longer than that, or a freeze or a restart, is worth telling, with the log.
- `ui: full screen over` in the log ends in `N ms after the end`. N is never a number in the billions any more.

## Card 0033 (2026-12-21): the second OM Kit review round

Card `caduceus3-0033-2f54eeb8-debug-effects.zip`. Host tests only; nothing should look different from card 0030 (D79). Everything under card 0032 still
applies. Please look at these first:
- **Studio opening and closing.** Open it, close it with MENU, apply a look with OK, leave with a half-press, a few times
  each. The log has `ui: full screen: the strip's C3D drawing starts as kind 7` at each opening and `ui: full screen over`
  after each close, with `0 blank frames`. A black screen for a moment on closing, or a number above 0, is worth telling.
- **Moving away under Studio.** If any key or dial moves the picture mode screen while Studio is up, the log says
  `ui: full screen: taken down, the strip is not the current item any more`. That should not happen: send the log.
- **The first shot.** The very first power-on with this card does not set the last profile at once. From the second
  power-on it does, as before: `profiles: the last run's ... in force from the start, until its owner CREATPRF takes the
  service`.
- **A half-press at power-on.** With the shutter half-pressed while the camera starts, the look or profile is there.

## Card 0032 (2026-12-21): the OM Kit reviews folded back

Card `caduceus3-0032-dc99ecc5-debug-effects.zip`. Nothing should look different from card 0030; the changes are inside
core (D78). Please check:
- **The usual round** (items below): boot, the quick picture, Studio, the effects. Anything that worked on 0030 and
  does not now is a regression of this card.
- **Safe mode, INFO.** Hold INFO from before the lever until Live View. The log says `safe mode (the platform's safe key
  held at start): no extension or module loads`, and the camera runs stock. Power off and on without INFO: everything
  is back. Tell me whether INFO was seen every time (the OM Kit maintainer asked whether it is reliable at a cold
  start). `OMKIT\START.REC` from older cards is no longer used: it can be deleted.
- **The log at start**: `hooks: core: N sites` is larger now (core's whole list), `CADDRV: ... sites in` as before, and
  no `is held by core` or `in its region is core's` line. Each module's load and init times are on their own line,
  `boot: modules (load+init ms): ...`.

## What to try, in order
1. **Boot** (priority 1). Power on, wait for Live View, power off. In the log: CADDRV loaded from `OMKIT\EXT`,
   `CADDRV: the modules are ready`, and the line `boot: ready at ... ms` (each module's load and init times beside it).
   Compare with a 0.2.0 log: is ready the same or earlier?
2. **Quick picture** (priority 2, stills ready: D49-D51). On a Colour Profile with a recipe and grain, power on and
   shoot at once. The first JPEG may take a moment longer; does it have everything (colours, tone, grain, effects),
   not stock and not a mix? The log says `boot: first still at ... ms`, `stills ready: CADCOLOR ready, N ms` and
   `CADDRV ready, N ms`, and `stills ready: a still of key 11 waited N ms` if it had to wait. Then the same on a plain
   profile and on Natural: no wait line. A `released by the ceiling` warning means a hold never cleared: send the log.
   From the second power-on with this card, core holds those stills from its own start (`stills ready: the stills of
   keys ... held from the start for CADDRV`, D54), so even a shot in the first two seconds should come out right; the
   very first power-on after copying the card cannot know its holders yet. The same goes for the profile itself: from
   the second power-on, core puts the last Colour or Monochrome Profile back at about 1.8 s (`profiles: the last run's
   ... profile N in force from the start`), so a fast first shot on a Monochrome Profile should be mono (D55).
3. **Picture Mode screen**. Open it from the control panel (OK on Picture Mode). Step through the profiles, OK on one,
   leave. Does the profile stick, with the right name in the control panel? Does the screen stay 30 s (CADPMTO)?
4. **White balance per profile** (CADWB): change WB on one profile, change profile and back.
5. **Live ND32/64** comes from OMKit's own LIVEND module now, not CADND: check it still works as before.
6. **Sharpness below -2** on a profile (stills).
7. A half-press while the Picture Mode screen is open, and power off with it open: no hang, no restart.
8. **Studio from the control panel** (priority 3). OK on the Picture Mode cell: does Studio open straight away, with no
   stock screen first? Step through the library, OK on a look, MENU back; INFO on the strip. Leave with a half-press.
   In the log: `ui: full screen started: kind 7` and `ui: full screen over: kind tables back` each time.
   **Photo walk restarts (D52)**: open and close Studio this way ten times or more, from Live View and from the
   viewfinder. The cache call suspected of the three restarts is gone; does the camera ever restart now?
9. **Touch over Studio**: tap and slide on Studio's screen. Does the screen under it stay put? The log says
   `CADDRV: touch: held back from the camera over a whole-screen drawing` at start and `touch: N held back` after.
10. **The broker** (in the log at start): `hooks: CADDRV: 19 sites in`, no `held by` or `differs` lines. Set a Picture
   Mode timeout in CADPMTO and check the screen keeps it (the timer's words now switch through the broker, with the
   cache written back and dropped - the first time this runs on CPU 0).
11. **Grain on a profile** (D43). Apply a recipe with grain (Studio's grain types) to a Colour Profile or to Color
   Creator, shoot JPEG and RAW+JPEG. Does the JPEG have the grain, the RAW none? The log says `stills fx: subject key 11`
   (9 for Color Creator), `the subject's stills (key 11) take the effects`, a `grain: shot N ... route mask ... built`
   line per still in the debug log, and no `no grain` line. Then a profile without grain and a stock mode: no grain.
   The first stills with the new route on this line: if one stops the camera, send the log.
12. **Glow and halation** - only on the effects card (`caduceus3-...-debug-effects.zip`: `[optics] effects = on`,
   `[CADCOLOR] effects = on`, OMKit's programs in `OMKIT/DSP` and lens tables in `OMKIT/LENS`). A recipe with glow and halation on a profile: are they
   on the JPEG? The log: `stills fx: owned by CADDRV (effects in RAW on)`, `fx: effects in RAW: Bloom, Halation`, and a
   phase line per still. Boot time with the effects card next to the debug card's (the engine's programs load at start).
13. **Masks and the ART effects on a profile** (D46): a recipe with vignette, then Pin Hole, White Edge, Shade and
   Frame. In Live View and on the JPEG? The log: `stills fx: masks in Live View and on the stills`.
14. **Monochrome Profiles' effects** (D47, D70): a mono look's Effects tab (one effect at a time) and Detail's Halation,
   Glow and Clarity (with effects on). Apply to a Monochrome Profile, shoot: on the JPEG? The log: `subject key 12`.

15. **The new effects on a profile** (effects card only; D61-D66). These run on the image engine with programs that
   have only run on the film look's stills so far, so try them one at a time and send the log after each:
   - **Glow and halation shape**: Studio's Glow shape and Halation shape (radius, threshold) at -2 and +2: the halo
     wider or tighter, starting from brighter or dimmer light. Log: `fx: still: Star Light 0, clarity 0, shape ...`.
   - **Clarity** +5 then -5 on a recipe without glow: + crisper mid-size detail (edges of buildings, faces), - softer;
     no halo or dark ring around bright edges, no colour shift, nothing at the frame's edges.
   - **Soft Focus**: the whole picture soft and glowing (OMKit's soft lens, f/4.3). Log: `fx: lens soft f/4.3 on the
     stills`.
   - **Blur top/bottom** and **left/right**: a sharp band across the middle (or down the middle), blurred towards the
     edges. Left/right's band is narrower near the top and bottom by design (D64); tell me if it looks wrong. Log: `fx:
     lens blur top and bottom on the stills` (or `left and right`).
   - **Star Light**: night lights or sun glints get 8-point stars (rays about 190 px, diagonals longer). It is the
     riskiest one (its program runs on a grid it has not run on before): check the right edge of the frame for odd
     streaks, and whether the still finishes writing. If it hangs, pull the battery, send `CORE.LOG`, and set the
     recipe's effect back to none (nothing turns it off by itself). A refused still says `(Star Light refused)`.
   Each still's log has `fx: still: Bloom ..., lens ...; N ms` - send that time too (these add engine time per still).

16. **Card 0028's fixes** (the owner's 0027 log, D67-D72):
   - **Contrast**: Tone curve's Contrast at -2 and +2, colour and mono: visible in Live View and on the JPEG? To
     compare, set `[core] profile_gradation = 0` in `OMKIT.INI` (debug card) and try again.
   - **Fast mono shot**: Monochrome Profile in force, power off, on, shoot at once. Live View mono from the start, and
     the JPEG mono (with its filter)?
   - **Control panel at power-on**: open it straight away. Is C1's picture there, and Studio ready, sooner?
   - **Mono Effects tab**: a mono look's Effects tab as colour's, one effect at a time; Detail has Halation, Glow and
     Clarity. Apply, shoot: the log has `stills fx: subject key 12`.
   - **Soft Focus, Blur, Star Light, Clarity** now appear (they were missing because 0027's module was stale).

17. **Card 0029** (D73, D74):
   - **Fast first shot**: on a Monochrome Profile, power on and shoot as fast as you can. The log's `profiles: shooting
     hook at` and `in force from the start` lines should now come sooner after `core from` (the `boot: ready` line)
     than the 0.2-0.6 s on card 0028. A shot before core starts (in the first 1-2 s) is still the camera's own: say if you can still get one.
   - **Carousel early**: open the control panel and Picture Mode as soon as you can. Studio should open by itself once
     the modules are ready; the log says `its entry, late` and then `the entry given`.

18. **Card 0030** (D75, D76):
   - **Contrast**: on a colour and a mono profile's Tone curve, move Contrast: a gold line over the curve now shows the
     tone with Contrast (steeper for +, flatter for -) as you move it. Save and shoot at Contrast +2 and -2: the photos
     should differ clearly in shadows and highlights (they did not on cards 0028-0029).
   - **Mono Tone curve keys**: the rear dial picks the point, Down goes to Contrast, Up back to the point, as colour.

## What is not on this card (see omkit3/DECISIONS.md)
- The graduated ND on profiles (left out, the owner 2026-12-17); Color Creator as home (D8). Profile Studio on the desktop
  does not carry mono effects (D47). Soft Focus, Blur and Star Light are stills only (no Live View preview).
- If anything restarts or hangs: send `OMKIT/LOG/CORE.LOG` (it holds the run before a restart).
