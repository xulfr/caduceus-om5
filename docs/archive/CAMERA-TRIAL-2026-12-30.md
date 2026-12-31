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

## The refactored card of 28 December 2026: Studio made leaner (D185 to D191)

Card `caduceus3-0070-4ecdfae2-refactor-debug-effects-strip.zip`. It is the combined card below (0070-`25cdf6e6`) with the second stage of the Studio refactoring, and
nothing new to see. Emulator and host tests only: **not camera-tested.** The combined card is still the one to test first; this one takes its place only when that one is good. To go from
one to the other copy the whole `OMKIT` folder off, put the other card's files on, and copy your seven files back into `OMKIT/CADCOLOR` as described below. Both read the same recipe files.

L1. **first** Off and on, open Studio as soon as you can, three times, on each of the two cards. It opens, stays open and has your own recipes. Keep `OMKIT/LOG/CORE.LOG` of **both** cards: they
    tell what the start gained (the line `boot: ready at`, `modules .. ms`). The estimate is about 0.04 seconds, so you will hardly feel it.
L2. **first** Steps 1 to 10 of the list below: starts, dials, saving. These are the parts that changed most inside.
L3. A recipe with a tone curve, a colour grade and tints, then one without, back and forth, slowly and fast: each always has its own tones, in Live View and in a photo.
L4. Studio, Up, **See it on a photo**, the first time after a start: the photo comes as quickly as on the combined card. If Studio says **Not enough memory.**, send the log.
L5. Photos: turn the front dial fast, turn the rear dial to Live View and at once back to Photo, several times. The newest photo is there, and each step of the dial counts.
L6. Take a recipe, change it, and while the card light is on after a burst open **another** recipe and change that too. A minute later, off and on: both changes are there.
L7. Three mono recipes of your own: change one, delete the one before it in the list, off and on: the change is in the recipe you changed, and in no other.

If a step fails here, try the same step on the combined card before you report it: that tells whether the refactoring did it.
## Focus stacking with more lenses (30 December 2026)

Card `caduceus3-0070-3df918c8-stack-debug-effects-strip.zip`: the combined card of 28 December (`0070-25cdf6e6`) with one thing more, so everything in the next list is
on it too, and the same backup and seven files apply. Emulator only: **not camera-tested.** You need an autofocus lens that shows Focus Stacking greyed out today, for
example the 17mm F1.8. A tripod and a still subject with something near and something far.

- **F1.** Switch on with that lens and open the menu at once: Focus BKT, and in it Focus Stacking. It can be chosen. (Without this card it is grey.)
- **F2.** Focus Stacking on, 5 shots, a middle focus differential, RAW+JPEG. Focus on the nearest part and shoot. The focus moves between the shots, and at the end
  there is one more JPEG, the stack. If it freezes or says that the stack failed, stop here and send `OMKIT/LOG/CORE.LOG`.
- **F3.** Look at the stack at full size, the edges of the frame above all. The camera has no focus breathing data for these lenses, so soft or doubled edges are what
  could go wrong. A smaller differential should be better. Please keep the stack and its single shots.
- **F4.** The same with 10 or more shots, then an ordinary photo and a photo with a recipe. All as usual.
- **F5.** If you have a lens that could already stack (the 12-40mm F2.8 or the 60mm Macro, say): it still can. Switch off before changing the lens.
- **F6.** No lens, or a manual one: Focus Stacking stays grey.

To turn it off: `focus_stack = off` under `[CADDRV]` in `OMKIT/OMKIT.INI`.
## Crop modes and borders (30 December 2026)

Card `caduceus3-0081-aff925a6-debug-effects-strip.zip`: the combined card of 28 December (0070-`25cdf6e6`) plus photos in XPan, 21:9 and 5:4 and a white or black border per recipe
(D220 to D226, core patches 0080 and 0081, CADCOLOR 0.76, CADDRV 0.7). Test 0070-`25cdf6e6` first if you have not: this card has all of it. **Not camera-tested**, and the emulator develops no
picture, so crops and borders in real photos are seen here for the first time.

**First** copy your whole `OMKIT` folder to your computer. Put this card's files on, then copy `STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT`, `STYLE.DAT` from the copy into the new
`OMKIT/CADCOLOR`. Nothing to flash. Set RAW+JPEG and Image Aspect 4:3. Stop at a restart, a freeze or a blank screen that stays, and send `OMKIT/LOG/CORE.LOG` with the step's number. The steps marked **first** are the ones that matter most.

To go back: put your old `OMKIT` folder back, and set Image Aspect to 4:3 in the camera's menu (a crop leaves it at 16:9). A card from before opens your recipes and leaves the borders out.

**Crop: in Studio, a recipe, the last place on the bottom row (More), Crop**
1. **first** Turn either dial: Off, XPan, 21:9, 5:4. The name changes at once, and beside it stands "The JPEG; the RAW keeps it all". Choose XPan, OK, half-press to leave.
2. **first** Live View shows lines for the long narrow picture. In the viewfinder too? (With viewfinder Style 1 or 2 you see the 16:9 lines instead: known.)
3. **first** Take a photo. In playback and on the computer the JPEG is 5184 x 1920 and shows what was between the lines. The RAW opens with the whole sensor.
4. The same with 21:9 (5184 x 2224) and with 5:4 (4864 x 3888).
5. **first** With XPan on, move the focus target up and down as far as it goes: it stays between the lines. With all targets on, focus on something in the cut-away part: the camera does not choose it.
6. Put a small target at the very top, crop off, then choose XPan: the target moves to the nearest place inside.
7. In the camera's own menu set Image Aspect to 4:3: photos are plain 4:3, and Studio's Crop says it waits for 16:9. Set 16:9 again: XPan is back.
8. Film a few seconds with a crop on: the film is as always. Back to photo: the crop is back.
9. **first** Lever off, wait 10 seconds, on: the lines are there within a few seconds and the next photo is XPan. (A photo in the first second or two can be 16:9: known.)
10. Portrait format, a burst of 10, and one bracketing series (exposure or focus) with XPan: all in XPan.
11. High Res Shot with XPan: a normal photo in the camera's own shape and no fault. Tell me what shape it has.
12. Crop off: the lines go. Image Aspect stays at 16:9 until you change it.

**Border: Effects (the ninth sign on the bottom row), Down to Border**
13. **first** Turn either dial: black to the left, white to the right, five widths. Press Up twice to fold the panel: the border is all round the picture in Live View. Its inner edge is soft there; in the photo it is sharp.
14. **first** White 3, OK, take a photo: the JPEG has an even white border on all four sides. The RAW has none. The same with Black 1.
15. White border with XPan, 21:9 and 5:4: the border goes round the crop, not round the whole sensor.
16. A border with grain and glow, and one with the vignette: the photo has both. (In Live View a white border hides the vignette: known.)
17. A black and white recipe with a border: the same.
18. Another recipe without a border: the border is gone at once in Live View and in the next photo.
19. Lever off and on, shoot at once: the border is in the first photo.
20. A burst of 10 with a border: every photo has it, and the burst is about as fast as without. A film: no border.

At the end send `OMKIT/LOG/CORE.LOG`, one XPan JPEG and one JPEG with a border.
## A recipe with its own ISO (30 December 2026)

Card `caduceus3-0070-80497d56-iso-debug-effects-strip.zip`: the combined card of 28 December (below) with one new thing, an ISO in a recipe (D230-D234). Test that card first if you have
not: a fault of the older one shows here too. Emulator and host tests only: **not camera-tested.** Nothing to flash.

**First back up** `OMKIT` from your present card, put this card's files on, and copy `STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT`, `MONOFX.DAT` and `STYLE.DAT` from the
backup into the new `OMKIT/CADCOLOR`. Once a recipe with an ISO is saved, older cards open the library but do not save to it: the backup is the way back.

**Good to know.** A recipe's ISO is for photos only. It is set when the recipe is used (OK or a half-press), and yours comes back with the next recipe that has none, or with a stock mode. Before
you take this card out for good, or put an older one in, change to a stock mode: a camera started without this card stays on the recipe's ISO.

**Your own ISO comes back**
1. **first** P mode, ISO **800** on the camera. Studio, a colour recipe, Down, to **ISO** (the last tool before the three dots), turn to 320, OK. The shooting screen shows ISO 320, and a photo's
   details say 320. Open Studio, use a recipe **without** an ISO: ISO 800 is back.
2. **first** ISO **Auto**, then the recipe with 320, then one without: Auto is back.
3. **first** With the 320 recipe in use: lever off, wait 10 seconds, on. Still 320. Now a stock mode (Natural): 800 is back, although the camera was off in between. Once more, but take the
   battery out while 320 is on.
4. From a recipe with 320 straight to one with 1600, then to one without: 320, 1600, then your **800**, not 320.
5. With the 320 recipe in use, turn the ISO on the camera's dial to 400: it stays 400. Then a recipe without an ISO: **800**, your ISO from before the recipe.

**Everywhere else**
6. A black and white recipe with ISO 3200: the same as step 1.
7. With the 320 recipe in use, turn the mode dial to movie, to AUTO, and back to P: the movie's and AUTO's ISO are as always, and P still has 320.
8. If you use C1 to C4: ISO 320 recipe on C1, then P, then C1. P keeps its own ISO, C1 has 320.
9. Change the recipe a few times fast, shooting in between: no freeze, no restart, and the ISO on the screen is always the one in the photo.

**Studio**
10. The row of tools now has ISO in it, a little closer together: is each still easy to hit with a finger? In ISO, both dials move along the numbers and the trash goes to None.
11. Save the recipe, off and on: its ISO is still there. Mix it with another recipe (Base): the ISO is that of the larger share.
12. Only if you have an OM-3 `FILMS.BIN` with film ISOs: in `OM3MOD` as before, those looks come with their ISO.

If something goes wrong: `OMKIT/LOG/CORE.LOG` (lines that start with `iso:`) and the step's number. `iso = off` under `[CADCOLOR]` in `OMKIT/OMKIT.INI` turns it off and gives your ISO back.
## Recipes from photos (30 December 2026): after the combined card

Card `caduceus3-0070-f9203ca6-debug-effects-photo-recipes.zip`: the combined card 0070-`25cdf6e6` with D240 to D242, nothing else. Test the combined card first; its steps are not repeated here. Emulator
and host tests only: **not camera-tested.** Keep the seven files of your library as described below. LookLab with the new buttons is not online yet: open the file
`looklab-photo-recipes.html` on your computer, in a browser.

P1. In Studio pick a recipe with grain or halation, a white balance of its own and some saturation, and use it. Take a photo (RAW+JPEG).
P2. In LookLab, **Recipe from a photo**, the JPEG straight from the card: the recipe is added with its name, and its settings are Studio's. The same with the ORF.
P3. The same with a photo on an edited film preset: LookLab names the film, and a Tone curve if there is one.
P4. LookLab, **Save RECIPES.TXT**, into `OMKIT/CADCOLOR`. Switch on, open Studio: the list has LookLab's looks, the two from the photos with every setting (the film one on the Film list). Use one, take a photo: it looks as the first did.
P5. Studio on that photo, and on one taken with the combined card before: both say the recipe's name and that its look is taken off.
P6. Delete `RECIPES.TXT`, switch off and on: the usual looks are back, your saved recipes were there all along.
P7. Send a photo the way you would share one (a chat app, a website), and try the copy in LookLab. Which ones keep the recipe is worth knowing.

## The combined card of 28 December 2026: one list for everything new

Card `caduceus3-0070-25cdf6e6-debug-effects-strip.zip`. **It replaces `caduceus3-0062-2b23f20c`**: the same features, with four faults fixed that a review of the
code found (D200 to D203). New in this list: the second half of steps 7 and 9, and the note before step 13. It is card 0056-`f19f827a` with: saved photos in Studio and recipes on a RAW in Play (the photo card), photos that
remember their recipe, one card in several cameras, the save line and the pink halo, and Studio's speed and nine faults (D118 to D168, D180 to D184). The RAW preview in Studio is on it too, switched off: steps R, at the end. It takes the place of
cards 0055 to 0061. Emulator and host tests only: **not camera-tested.** The emulator develops no picture, so colours are seen here for the first time.

**First back up.** Copy the whole `OMKIT` folder from your present card to your computer. In it `OMKIT/CADCOLOR` is your recipe library: once
you have edited a film, cards before 0055 can no longer open it, so the copy is the way back. Then put this card's files on, and copy these seven
files from your backup into the new `OMKIT/CADCOLOR`: `STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT`, `STYLE.DAT`. If there is a `FILMS.BIN` in your old
`OMKIT/CADCOLOR`, leave it out. Copy photos you care about off the card too. Nothing to flash. Set the camera to **RAW+JPEG**.

"Off and on" is: lever off, wait 10 seconds, lever on. Stop at a restart the steps do not ask for, a freeze, a blank screen that stays or wrong colours, and
send `OMKIT/LOG/CORE.LOG` with the step's number. If the camera stops answering: lever off, and wait up to four minutes before taking the battery out.
Otherwise send the log once, at the end. If time is short, do the steps marked **first**.

**Start and basics**
1. **first** Off and on, open Studio as soon as you can. Three times. It opens, stays open, and has your own recipes. Is it ready sooner than on the last card?
2. **first** Use a mono recipe, off and on, shoot at once: the photo is mono. The same with a recipe with glow and grain: the first photo has both.
3. **first** Any slider, one dial step at a time, then fast: the picture follows each step at once and the last step is the one you see. Drag in Colour grade and the Tone
   curve. Leave by MENU, by a half-press and by OK: nothing flickers or hangs, and the camera's own screens look normal.
4. Live ND: one photo with ND16, one with ND32.
5. In the camera's own menu untick a picture mode and an ART filter: neither is in Studio's lists. Tick them again: both are back.

**Saving**
6. On a recipe open More and **tap** Favourite twice, then touch nothing: "Saving to card" goes by itself within about a second. The same with a mono recipe.
7. **first** A burst of about 20 RAW+JPEG. While the card light is on, open Studio, change a recipe and stay there: "Saving to card" may stay until the photos are written, then goes by
   itself, with no "Not saved". A minute later, off and on: the change is there.
   Then again: a burst, change a recipe, go down to the row of tools ("Saving to card"), back up, change it once more, and half-press at once to leave. **Do not open Studio again.** Wait until the card light is out and a minute more, off
   and on: the **second** change is there.
8. Change a recipe, press OK, open Studio again at once and change it more. Off and on: the later change is there, and the recipe is there once.
9. Save a new recipe with a short name, off and on: Studio marks it as the one in use. Rename it (More, Rename), wait a few seconds, off and on: still marked, with the
   new name.
10. Change a colour recipe, go straight to the Mono list, open one, come back: the colour change is kept.

**Films, and looks from the other cameras**
11. Rear dial to **Film**: 32 films. Turn slowly, then fast: Live View follows within about a second. Use Portra 400 and take a photo: it looks like Live View did. Off and on,
    shoot at once: still the film. Tri-X 400 gives black and white.
12. Portra 400 film, Down, HSL: Red's saturation up, then Blue's hue. Only those colours move. Trash, Restore: the plain film again.
Before 13: **your stars on the built-in looks are lost** once you save anything while another camera's looks are in use, because the library keeps stars for one set of looks. Your recipes
and their stars stay. The copy of `STUDY2A.DAT` and `STUDY2B.DAT` from your backup brings them back.

13. **first** Camera off, card in the computer: make a folder `OM3MOD` at the top of the card and put the OM-3's `FILMS.BIN` in it (there is one to use in `cards/look-files/om3`). On, and shoot at
    once: is the first photo as quick as before? Colour now lists that file's 20 looks in place of the built-in ones; your recipes and the films are still there.
14. Use Velvia 50 and take a photo: it agrees with Live View. Edit it and give it a star, back to the list, off and on: both are still there.
15. **USB cable**, camera on, Storage: change nothing, eject, unplug: no restart. Again, now with another `FILMS.BIN` in `OM3MOD`: the camera restarts by itself once and has the new
    looks. On the computer, `OM3MOD` holds only the file you put there.
16. Add a folder `EP7MOD` with the E-P7's `LOOKS.BIN` (`cards/look-files/ep7`): the OM-3's looks stay. Write `other_looks = ep7` under `[CADCOLOR]` in `OMKIT/OMKIT.INI`: the E-P7's come.
    Use CineStill50D: glow and halation, in the photo only.
17. **Hue direction**, with the E-P7's Classic Neg: blue sky and green leaves both go towards cyan. If the sky goes violet and the leaves yellow, say so.
18. Take the `other_looks` line out and delete both folders: the built-in looks are back, with your recipes.
19. Only with an OM-3 or E-P7 at hand: the same card in both, a few photos in each, in turn. Each camera's looks, settings and photos are as they were left.

**Effects** (all others off unless named)
20. In the dark, a white lamp and a warm one in one picture, Star Light 5: the rays are thin single lines in the colour of each lamp, with no solid red patches.
21. Light and shade, Clarity +5, then -5. At +5 the shadows get deeper and the lights brighter, with no black rim beside a bright edge. At -5 the picture is softer.
22. **first** A bright **white** lamp, blown out, dark around it, Clarity 0 and -5: the light round it at -5 is white or grey, not pink. A coloured lamp keeps its colour.
23. The lamps with Star Light 3, Glow 3, Halation 3 and Clarity +3 together: the photo is saved, and no effect is missing.

**Photos that remember their recipe**
24. **first** A strong colour recipe, OK, close Studio, wait a second, photograph something colourful (**photo A**). It looks right in Play and opens on a computer or phone as usual. Its EXIF field
    User Comment reads `Caduceus`, the recipe's name and a short code; the ORF has it too. Then the same scene and light in the camera's **Natural** (**photo B**).
25. **first, the most important colour check** Studio, Up, **See it on a photo**, photo A: below it stands "Taken with .. Its look is taken off first." Camera list, Natural: it looks like photo B. Say what
    differs.
26. Back to the recipe of photo A: it looks like photo A in Play. Another strong recipe: it looks the same on A as on B.
27. 24 and 25 with a film, with Color Creator, with a look from `OM3MOD`, and with a recipe that has a tone curve, colour grade and an amber or green shift.
28. A burst and a bracket with a recipe: all photos are there, no slower than before.
29. A photo in a stock mode, one with a black and white recipe, and one from before this card: no "Taken with".

**A saved photo in Studio**
30. **first** Photos in **Natural**: a garden with many colours, a face, a bright sky, something dark. Studio, a colour recipe, Up, See it on a photo. The newest is there within about two seconds, the
    right way up. How long did it take? Front dial: older and newer photos. Rear dial: Live View and back.
31. OK, then turn through the recipes slowly and fast: the photo follows within about a quarter of a second. The same in the Film and Mono lists.
32. Down, HSL, a colour that is in the photo: hue, saturation, lightness. Tone curve, Colour grade, white balance amber and green: each shows on the photo.
33. Camera list, Natural, on photo B: as it looks in Play. A strong recipe on it, then OK and take the same scene with that recipe: say what differs.
34. **Hue direction**: a plain red object, HSL, Red-orange hue +7. In the emulator the photo goes to pink while Studio's slider shows yellow-orange at that end. Which of the two do Live
    View and a new photo follow?
35. Leave by MENU, by a half-press and by OK: the camera's own screen is normal, Live View is back. Half-press and shoot with the photo still showing: the new photo is saved, with
    the recipe in use, and its User Comment names that recipe.
36. Photos from another folder, one taken upright, one from another camera, one edited on a computer: each is shown or Studio says why not.

**Recipes on a RAW, in Play**
37. **first** Play, a RAW photo, OK, **RAW Data Edit**, **Current**: the preview with Yes / No. **Front dial** one step: the heading names a recipe and the preview is made again in its colours. How many seconds?
38. A few recipes on, then the **rear dial**: Film, Mono, and back. The preview follows the heading. A turn while a preview is being made does nothing; that is meant.
39. **Yes** on a colour recipe, a film, a mono recipe, and one with glow, grain or halation: a new JPEG each. The colours agree with a photo taken with it, and the effects are in it (at 100 %).
40. In Studio, the new JPEG from photo A's RAW with another recipe says that **other** recipe's name. Once more with Custom 1 and Yes: no name.
41. Leave with No, MENU, a half-press, and once with the lever while the preview shows. Afterwards the picture mode, Live View and the next photo are as they were.
42. Off and on straight into Play, and step 37 at once: the recipe shows. If a preview takes about 8 seconds and comes without the recipe, send the log.
43. Studio on a saved photo with a **mono** recipe, half-press, straight to Play, a RAW, RAW Data Edit, Current, rear dial to Mono: black and white. Yes.

Not faults: on a photo seen from its JPEG, its white balance stays as it was taken (a recipe's Kelvin number or preset shows no change), grain, glow, halation, clarity and sharpness
are not shown, and blown parts stay white. A photo from before this card, one with an ART filter or in black and white keeps its look and the new recipe comes on top. A shot within a
quarter of a second of a change of recipe can have the other one's name. `[CADCOLOR] remember = off` in `OMKIT.INI` writes no recipe into photos: whoever gets the file can read the name.

**Last, on a spare SD card: the photo's own RAW in Studio**

This part is on the card but switched off, because a photo taken while the camera develops a RAW shares memory with it. Reading the code says that is safe; only the camera can
show it. Do it after everything above, on a **spare SD card with no photos you need**: copy this card's `OMKIT` folder to it, open `OMKIT/OMKIT.INI` in a plain text editor and change
`photo_raw = off` to `photo_raw = on`. RAW+JPEG, a few photos in Natural (fine detail, a red object, a face, a bright sky).

R1. See it on a photo, one with a RAW, and wait. The JPEG is there at once with the label `JPEG - reading the RAW`; then the label turns to `RAW` and the picture changes a little.
    **How many seconds?** True colours, the right way up, not torn? If not, stop there: a phone picture of the screen, and the log.
R2. **first, the most important step of this part** Turn a recipe, and as soon as the dial rests half-press and shoot. About ten times, some of them a short burst. In Play **and on a computer** every
    photo is there and whole, RAW and JPEG, with the recipe in use. Does the camera take longer than usual to be ready again? If one photo is missing or damaged, stop and send the log.
R3. Turn through the recipes slowly and fast: the JPEG follows as in step 31. Rest: **how many seconds from the last turn to the RAW?** Turn while it works: nothing hangs, and the newest recipe comes.
R4. The JPEG and the RAW of one recipe: which looks more like a new photo taken with it? Photo A of step 24 too: its RAW needs nothing taken off.
R5. **Close-up** (rear dial past Photo, or tap it): the middle at full size. Recipes with grain, clarity and sharpness show there; glow and halation on the whole picture.
R6. Rear dial through Film, Mono and Camera: the RAW follows each. Art stays the JPEG; that is meant.
R7. Leave with MENU, with the Play button, and with the lever **off** while the label says `JPEG - RAW to follow`. The camera goes off as usual and comes back normal.
R8. Older and newer photos, quickly and slowly: each gets its own RAW. One without a RAW has no label and no Close-up; a High Res Shot says it is seen from its JPEG alone.
R9. Afterwards a photo with glow and grain, and step 37 in Play: both as before. Then ten minutes of going back and forth between photos, recipes, Live View and shooting, and send the log.

Not faults: a recipe without a white balance of its own is developed with the white balance the **camera is set to now**, so the RAW can be warmer or cooler than the JPEG. A development cannot
be broken off, so after a fast change the RAW may take the time of two. In the log: `raw photo: NAME read in ..`, `raw photo: NAME look .. developed in ..`, `raw photo: NAME waits for ..`.

What we read in the log: the time from `module CADCOLOR` read to started, `built in` and `shown in` of Studio's frames; 2 `boot: first picture mode rebuild`, `stills ready: ..
waited`; 11 `32 films in OMKIT\FILMLOOK`, `colour tables on, film ..`; 13 `OM3MOD\FILMS.BIN: 20 looks from the OM-3`; 15 `card: the OMKit files were replaced while this run
went on`, or `its OMKit files are the ones this run loaded`; 24 `EXIF UserComment: Caduceus ..`; 25 `photo: .. shown, .. its recipe taken off`; 30 `coloured in .. ms`; 37 `raw
edit: made with the look (look .., waited .. ms)`, or `raw edit: without the look: ..` and why; nowhere `rescue` or `colour tables refused`.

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
