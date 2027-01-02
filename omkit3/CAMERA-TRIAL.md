# One card, one list (2 January 2027)

Card `0089-67f88e13-recipe-files`, the last one planned before the release. It takes the place of every earlier card, and this list of every earlier list.
**New since `0088-653cc12c-studio`**: your recipes are in two files (test F). Nothing else changed.
**In place of `0089-681a0b7a`**, the same with two faults fixed: in Mono, Base's list could freeze the camera; and Studio did not open on a card with no recipe and no film at all.
**New since `0088-cd6766b6-busy-fix`**: Photo in Studio no longer says "Not enough memory" (test M), the new Base (test B), the Play button hides Studio (test P).
**New since `0088-9036477e-studio-in-play`**: **Update preview** on a RAW in Play no longer freezes the camera at "Busy" (test R). Nothing else changed.
**New since `0088-da806c0f-groups` and `-b5d601f3`**: on a RAW in Play, **RAW Data Edit** now has an entry **Studio** that opens it by itself (test R), and one tap is enough when your finger moves a little (test T).
**New since `0088-fa09e763-raw-studio`**: your groups, films among the recipes, the seven larger tools (tests G and T), and two faults of GitHub issue 39 (test G, last point).
**New since `0087-f66eac63-photo-update`**: Studio on a RAW in Play (test R), nothing else.
**New since `0087-26f44182-raw-animals`**: choosing and editing a saved photo in Studio (test A).
**New since `0085-b183a23e`** (your bird walk): OM-3 style frames and a sign on the live view (test 1), the arrow pad between birds (test 2), detection that gets in the way of C-AF less (test 3),
Birds no longer switching itself off, and its icons there sooner (test 4), names for the three crops (test 5). **And switched on at your word**: in Studio, a saved photo is developed from its own RAW (test 6). Nothing else changed.
**Since `0086-7bbb5b19-raw`**: one fault fixed. A saved photo in Studio, seen from its JPEG, came out too light and did not follow Highlights, Midtones and Shadows (test 6). And a first **Animals** detector in the same list as Birds (test 7).
**Not camera-tested**: the emulator has no lens, no autofocus and develops no picture. Nothing to flash.

**Put it on**
1. Move the `OMKIT` folder from your present card to your computer: it is your way back. Put this card's `OMKIT` folder on in its place.
2. To keep your recipes, copy `OMKIT/CADCOLOR/RECIPES.TXT` from the old folder to the same place in the new one. Studio moves them by itself (test F).
   Keep the old folder on your computer: an older card cannot read the new files.
3. After a copy over USB: lever off, wait 10 seconds, on, twice. P mode, RAW+JPEG, Image Aspect 4:3.

"Off and on" means lever off, wait 10 seconds, on. **Stop** at a restart, a freeze, a black screen that stays or wrong colours, and send `OMKIT/LOG/CORE.LOG` with the
number of the test. If that happens with Birds on, do not choose Birds again.

**Short of time? Do F first, then M, B and P if you have not done them on the card before.** Then A, G and 1 to 7, if not yet done. What you have already seen work on an earlier card need not be done again.

## New on this card

F. **Two recipe files.** In `OMKIT/RECIPES`: `IMPORT.TXT` is what comes with the card (16 starters) or from LookLab, `CAMERA.TXT` is yours, and the camera makes it with the first save.
   - Open Studio. Are the starters and your own recipes from the last card there, and your groups? A recipe that both have is there once, as yours.
   - Change a starter (Down, a tool) and wait until it is saved. It has a small pencil. Off and on: still changed? Front dial to **Restore**: is it as it came?
   - Take a starter off with **Remove**, and bring it back with **Add recipes**.
   - On the computer: is `CAMERA.TXT` there? Open `IMPORT.TXT` in `looklab-next-alpha.html`, change one recipe, add one, Save, put it back. Off and on: are both there, and your own untouched?
   - If you like: take `IMPORT.TXT` away. Off and on: are only your own there? Put it back afterwards.

M. **Photo in Studio.** Subject Detection on **Birds**, as on your last card. Studio over Live View, front dial to the picture sign (Photo), OK. Is your photo there, with no "Not enough memory"?
   - Turn through a few recipes, press the red record button, go to another photo, and leave. Then the same once more, and once with a photo that has a RAW.
   - Change a recipe while the photo is shown and wait until it is saved. Does the photo still follow after that?

B. **Base.** Down from a recipe, then the first tool. There is a tile for each part: All, WB, Tone, Colour, Grade, Finish, ISO. Under each is the recipe it is from.
   - Pick a tile with the rear dial and press **OK**, or tap it. Your recipes open, large, then the films. Does the picture change as you pass each one? The rear dial goes through your groups.
   - **OK** keeps it and you are back on Base. **MENU** puts back what was there. Is it clear which does which?
   - **ISO** opens its numbers in the same way. Mono has All, Tone, Filter, Finish and ISO.
   - A recipe that you blended earlier: does it still look as it did?

P. **The Play button hides Studio** (D460). Press **Play** in Studio over Live View: is the whole picture free? Turn the front dial: does the look change with Studio still hidden? Press Play again: is Studio back, where you left it?
   - **Hold** Play for a second or two and let go: is Studio hidden only while you hold?
   - Hidden, press INFO or tap the picture: Studio comes back, and nothing else happens.
   - **MENU** from the recipes, and a half-press: each leaves Studio. After that, does Play open your photos as always?
   - The same in Play: a RAW, RAW Data Edit, Studio. Play, short and held. After letting go, are you still on that photo?

## From the card before

G. **Recipes and groups.** Open Studio. The **rear dial** goes round: the star, your groups, Colour, Mono, Art, Stock.
   - **Make a group**: on a recipe, front dial to the **star**, OK, **New group**, OK, a name, OK. Put a film and an Art filter in it too (star, OK, the group, OK). It is on the rear dial: are all three in it, and do they look right?
   - **Rename and delete**: star, OK, on the group press **INFO** for its name, then the **trash** button. It asks first; the recipes stay.
   - **Films** are in Colour and Mono, after your recipes. Change one (Down): yours stands in its place with a small pencil. Front dial to **Restore**: it is as it was. **Remove** one, and bring it back with **Add recipes**.
   - Off and on: are the groups, the changed film and the removed one still as you left them?
   - Set a Colour Profile of your own in the camera, open Studio from it, look through a few recipes, MENU: the profile is **unchanged**. The same from Natural: the camera is in Natural.

T. **The seven tools.** Down from a recipe. Are the signs and words large enough, and does **one** tap open the right one each time, also with a thumb or a careless finger (on the last card many taps were lost: fixed, D435)? **INFO** goes through a tool's pages. Is anything you use hard to find?

R. **Edit a RAW in Play.** Play, a RAW, OK, RAW Data Edit, **Studio** (it was called Current). Wait a second: Studio comes up over the photo **by itself**. Does it, every time?
   - Turn through a few recipes, then press the **red record button**. The label at the top left names the recipe the photo now has, and the strip shrinks to one line. This froze at "Busy" on the last card: now no "Busy" comes up, and the dials work again after it. **How many seconds?** Do it for three recipes, one of them a film and one Mono, and press some keys while one is being made.
   - **Down** for the tools: change the tone curve or a colour, press red. Does the photo follow? OK, then **Yes**. Is there a new JPEG that looks like the preview?
   - **By touch:** MENU once: Yes / No. Tap the photo: Studio is back. Tap a recipe beside the middle one, Update preview, a tool, drag a slider, and Use this look. Does each do what it says, and does the camera's own screen stay out of it?
   - Studio over Live View afterwards: that recipe is **not** changed.
   - Once more, and with Studio up over the photo **half-press**: the camera is ready to shoot, and its screens look as always. Once more, and switch **off** there.
   - If the screen stays wrong (Yes / No missing, Studio's strip left behind), stop and send the log.

A. **A saved photo in Studio.** Studio, front dial to the picture sign (Photo), OK. Go through your photos with the front dial, Left / Right or a swipe: is it like Play, and quick enough? OK, then Down and change
   something: the sign at the top right turns red. Press the **red record button**. How long until the photo changes, from a JPEG alone and with a RAW beside it (`RAW` shows at the top left)? MENU out, half-press, shoot:
   the red button is the camera's own again.

Real birds if you can: a monitor's fine stripes hide them. **OK** for the control panel, Subject Detection, **Birds**.

1. **Frames and sign.** One bird, then two. The chosen bird has a white frame on its **head** with marks at the corners, and a small one on its eye; the others have a grey frame on the head. The whole
   bird is framed only when neither head nor eye is found. Do the marks follow without flicker or a trail?
   On the right, under the AF mode, a small **bird in corners** shows that detection is on, in the viewfinder too. Subject Detection Off: it goes.
2. **Between birds.** Menu, Button Settings, Rec button: **Subject Selection**. With two birds, a press puts "Lock" over the white frame, and it stays on that bird. The **arrow pad** goes to the other
   bird, and so does a dial with the button held. OK or another press lets go: no "Lock", and the arrows move the focus target again.
3. **C-AF with Birds on**, half-press held on a moving bird, then the same with Subject Detection Off. Does it feel quicker than on the last card, and does the camera now keep up as well as with it off?
   Does the focus stay on the bird behind a twig and at the edge, and is the eye sharp in the photos?
4. **Bursts, then off and on.** Birds on, several bursts one after the other, then off and on; five times or so. Is Birds still on each time, and do the frames come back after each burst?
   After one start, go straight to the control panel: are the bird icons there, and in the list after OK?
5. **Crop names.** On Aspect in the control panel turn the dial: after 3:4 come **5:4, 21:9 and XPan**, each now with its name in the bar. The lines in Live View change each time. In XPan take a photo (the
   JPEG is 5184 x 1920, the RAW whole). Off and on: still XPan. Then 4:3.

6. **Your RAW in Studio.** It was off because shooting while the camera develops a RAW has never been tried on a camera. **Use a spare SD card, or copy your photos off first.** Do it with Subject Detection
   Off, then the first and third step once more with Birds on. Take a few RAW+JPEG photos in **Natural**: fine detail, something red, a face, a bright sky. Leave the white balance as it is.
   - Studio, front dial to the picture sign (Photo), OK, OK, and wait. The label goes from `JPEG - ...` to `RAW`. **How many seconds?** Are the colours true, and is the picture whole and the right way up?
     If not, stop there and send a phone picture of the screen and the log.
   - **Do the two match?** With one recipe, look at the photo while the label says JPEG and again when it says RAW. Then the same with a strong recipe. What differs: colour, brightness, contrast, grain?
     Then turn **Highlights, Midtones and Shadows** up and down: each changes its own part of the picture, the same way in both.
   - **Shoot while it works.** Turn to another recipe, and as soon as the dial rests half-press and shoot; then the same with a short burst. About ten times. Is every photo there in Play, whole, RAW and
     JPEG? Is the camera slower to be ready again?
   - Lever off while the label says `RAW to follow`: the camera goes off and comes back as usual. If it does not go off, wait four minutes before you take the battery out.

7. **Animals, a first try.** Subject Detection, **Animals**: a dog, cat, sheep, horse or cow, near and far. It frames the whole animal: it knows no heads or eyes yet. Small and far ones are its weak spot,
   and it reacts to birds too. Then choose **Birds** again, off and on: still Birds, with its head and eye frames?

## Birds, if not yet seen

8. **Half-press.** With a white frame on a bird, half-press in C-AF, then in S-AF. The white frames stay, and **one** small green frame shows where it is in focus. No flicker, no flash of green frames at
   the start or the end? In S-AF with the focus target away from the bird, the focus still goes to the bird. No bird in the picture: the camera's own green frames as always.

## Studio and photos

9. **Moving around Studio.** Off and on, open Studio at once: it opens and stays open.
   - On the recipes: the **rear dial** goes through the lists, the **front dial** through the signs beside them (New, Rename... Photo, Settings), OK does it. **Left / Right** is the recipe.
   - **Down** from a recipe: you are in a tool at once. **Touch the signs at the foot**: does the right one open each time, also with a thumb? Then the same with the keys (MENU, a dial, OK).
   - Do you always know where you are and how to get back? Do the two dials feel right? Is too much of the picture covered?
   - The same on Mono, a film and a camera mode.
10. **A recipe in the photo.** Give a recipe grain, glow, **ISO 320** and a **white border**
   (ISO in Base; the border in Finish, INFO to Effects, Down). Take a burst of about 20 and, while the card light is on, change the recipe once more and half-press. A minute later, off and on, and shoot at once: the photo has the change,
   the grain, the glow and an even border. Then the stock mode Natural: your own ISO is back and the border is gone.
11. **Film.** Portra 400 from Colour and Tri-X 400 from Mono, a photo of each: as in Live View?
12. **Photos you have taken.** Studio, front dial to the picture sign (Photo), OK: see test A. Then Play, a RAW, OK, RAW Data Edit, Studio: see test R.

## Once, when it suits you

13. **LookLab.** Recipe from a photo with one of your new JPEGs: does it show its recipe? (Opening and saving `IMPORT.TXT` is in test F.)
14. **Night and tripod.** Star Light 5 on a white and a warm lamp: thin rays in each lamp's colour. Clarity -5 alone: no pink round the white lamp. Focus stacking, 5 shots, with a lens that could not do it
    before: are the edges soft or doubled?

At the end send `OMKIT/LOG/CORE.LOG`.

**Known, not faults**
- A recipe without a white balance of its own is developed with the one the camera is set to now, not the photo's. Art and High Res Shots stay the JPEG.
- The green frame is one of the camera's own focus points, the nearest to the eye or head, so it can sit a little beside it. A bird with a grey frame is out of the autofocus's reach: there the camera's own green frames come, as always.
- With a white bird, a touch elsewhere on the screen still focuses on the bird. Say so if it annoys you.
- High Res Shot and movies ignore the crop and the border.
- Before you take this card out for good, use a stock mode, or the camera stays on the recipe's ISO. A crop leaves Image Aspect at 16:9, 5:4 at 4:3.

**To switch a part off**, in `OMKIT/OMKIT.INI`: `photo_raw = off` under `[CADCOLOR]` (test 6), `single = off` under `[CADBIRD]` (S-AF on the bird), `focus_stack = off` under `[CADDRV]`, `iso = off` under `[CADCOLOR]`.
