# One card, one list (1 January 2027)

This card takes the place of every earlier one, `0085-73cf819d` too, and this list of every earlier list.
**New since `0085-73cf819d`**: the white frame stays while you half-press (test 2). Nothing else changed.
**Since `0085-de9039f7`** also: a new bird detector, which finds more birds, small ones above all, and knows a bird's head (tests 1 to 4).
**Since `0085-06953373`** also: moving around Studio (test 5). **Since `0084-ee7ba2fa`** also: S-AF focuses on the bird, a button that locks one bird, and four recipe faults fixed.
**Not camera-tested**: the emulator has no lens, no autofocus and develops no picture. Nothing to flash.

**Put it on**
1. Move the `OMKIT` folder from your present card to your computer: it is your way back. Put this card's `OMKIT` folder on in its place.
2. To keep your recipes, copy `OMKIT/CADCOLOR/RECIPES.TXT` from the old folder into the new one. (Only the cards named `0083-`, `0084-` and `0085-` have that file.)
3. After a copy over USB: lever off, wait 10 seconds, on, twice. P mode, RAW+JPEG, Image Aspect 4:3.

"Off and on" means lever off, wait 10 seconds, on. **Stop** at a restart, a freeze, a black screen that stays or wrong colours, and send `OMKIT/LOG/CORE.LOG` with the
number of the test. If that happens with Birds on, do not choose Birds again.

**Short of time? Do 1 to 5; for Studio alone, 5.** What you have already seen work on an earlier card need not be done again.

## Birds

Real birds if you can: a monitor's fine stripes hide them. **OK** for the control panel, Subject Detection, **Birds**.

1. **Frames.** One bird, then two. The one it goes for is white with a small frame on its eye, or on its head when no eye shows; the others are grey. It goes for the bird at your focus target, else the one nearest
   the middle. Try a small bird too: does the frame go round the bird, and how long does it take?
   Then a scene without a bird: does a frame come up where there is none?
2. **Half-press, new.** With a white frame on a bird, hold half-press in C-AF, then in S-AF. The white frames stay and follow the bird, and **one** small green frame shows where it is in focus: on the eye or
   head? Do the frames flicker, or does a group of green frames flash up at the start or the end? Then no bird in the picture: the camera's own green frames as always.
   In S-AF also with the focus target away from the bird: the focus goes to the bird. Move the target by hand: it is where you put it.
3. **C-AF**, half-press held, then C-AF+TR. The bird moves, goes behind a branch for a moment, goes to the edge: the focus stays on it, and another bird does not take over. Take a few
   photos: is the eye sharp?
4. **Lock, new.** Menu, Button Settings, Rec button: **Subject Selection**. With two birds, a press puts "Lock" over the white frame, and it stays on that bird when the other comes nearer the middle.
   Hold the button and turn a dial: the other bird. Press again: no "Lock". At the end, Subject Detection Off: the frames go.

## Studio and photos

5. **Moving around Studio, new.** Off and on, open Studio at once: it opens and stays open.
   - On a recipe press **Down** (the tools), turn each dial along them, **OK** on one: it opens. **Up** from its first row: the tools; **Up**: the recipes; **Up**: New from this, Rename... **Up** again: the second row.
   - Is it always clear what is picked and what the next press does? Is there enough room between a name and the word under it ("Edit", "OK")? Is everything easy to read over a bright and a dark scene?
   - Rename a recipe, undo a change (the last tool), copy a tool in. The same on Mono, a film, and a camera mode. Then by touch: the icons under the recipes, the tabs, the words "Edit" and "New, rename".
   - Note what you reach for and do not find, or what takes one press too many.
6. **A recipe in the photo.** Give a recipe grain, glow, **ISO 320** and a **white border**
   (Effects, OK, Down, Border). Take a burst of about 20 and, while the card light is on, change the recipe once more and half-press. A minute later, off and on, and shoot at once: the photo has the change,
   the grain, the glow and an even border. Then the stock mode Natural: your own ISO is back and the border is gone.
7. **Crops.** On Aspect in the control panel turn the dial: after 3:4 come 5:4, 21:9 and XPan. The lines in Live View change each time. In XPan take a photo (the JPEG is 5184 x 1920, the RAW whole); a
   bird above or below the lines gets no frame. Off and on: still XPan. Then 4:3.
8. **Film.** Studio, rear dial to Film, Portra 400, a photo: as in Live View. Edit it (Down, OK): your version is in Colour as Portra 400 2, the film is as before. The same with Tri-X 400: yours is in Mono.
9. **Photos you have taken.** Studio, Up, Up, Photo: the recipe shows on it. Then Play, a RAW, OK, RAW Data Edit, Current: the front dial changes the recipe, Yes makes a JPEG that looks like the
   preview. How many seconds does a preview take?

## Once, when it suits you

10. **LookLab.** Copy `RECIPES.TXT` from the card to your computer as a spare. Open it in `looklab-next-alpha.html`, change a recipe, Save, put it back on the card: Studio shows the change. Make a new recipe
    on the camera, then put the spare back: Studio asks "Add 1 newer recipe?", and Add brings it back. Recipe from a photo with one of your new JPEGs shows its recipe.
11. **Night and tripod.** Star Light 5 on a white and a warm lamp: thin rays in each lamp's colour. Clarity -5 alone: no pink round the white lamp. Focus stacking, 5 shots, with a lens that could not do it
    before: are the edges soft or doubled?

At the end send `OMKIT/LOG/CORE.LOG`.

**Known, not faults**
- The green frame is one of the camera's own focus points, the nearest to the eye or head, so it can sit a little beside it. A bird with a grey frame is out of the autofocus's reach: there the camera's own green frames come, as always.
- With a white bird, a touch elsewhere on the screen still focuses on the bird. Say so if it annoys you.
- High Res Shot and movies ignore the crop and the border.
- Before you take this card out for good, use a stock mode, or the camera stays on the recipe's ISO. A crop leaves Image Aspect at 16:9, 5:4 at 4:3.

**To switch a part off**, in `OMKIT/OMKIT.INI`: `single = off` under `[CADBIRD]` (S-AF on the bird), `focus_stack = off` under `[CADDRV]`, `iso = off` under `[CADCOLOR]`.
