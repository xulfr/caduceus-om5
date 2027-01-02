# Using it

> For the release after **v0.3.0-alpha1** ([what is new](RELEASE-NOTES-NEXT.md)). Much of it has not been tried on a camera.
> [Install](INSTALL-OMKIT.md) it first. On a flashed v0.1 or v0.2 build, read
> [Using it, old builds](USING.md) instead.

## Studio

Open it: **OK** (control panel), **Picture Mode**, **OK**.

| In the recipe list | |
|---|---|
| Left / Right | choose a recipe |
| Rear dial | your favourites (the star) and groups, then Colour, Mono, Art, Stock, round and round. Colour and Mono have your recipes, then the films. Art and Stock hold the picture modes ticked in the camera's own menu |
| Front dial | what you can do with it, the signs beside the lists: **New** (a copy to change), **Rename**, **Delete** (on a film or a loaded recipe **Remove**, on one you changed **Restore**), **Groups** (the star), **Photo**, **Add recipes** (what you removed, and looks from an OM-3 or E-P7 card), **Settings**. **OK** does it |
| Down | edit: the tool you used last |
| INFO | recipe card |
| OK | use it and shoot |
| MENU, half-press | back to shooting |
| Play | hide Studio to see the whole picture; press again to bring it back. Held, it hides only until you let go |

While Studio is hidden the front dial still changes the recipe; any other control brings Studio back first.

The white line shows where the keys are. Above the recipes are the lists and the signs, below them the tools, and **Up** and **Down**
go from one to the next. With a tool open the tools stay along the bottom: tap another and it opens. With the keys, **MENU** or **Down** past
the last row goes to the tools, either dial or Left / Right goes along them, and **Up** or **OK** goes in. **Up** from a tool's first row, or
a tap on the recipe's name, is back at the recipes. The last is **Undo**
(everything since you opened the recipe). A gold dot marks the tools that a recipe uses.

The tools are **Base**, **WB**, **Tone**, **Colour**, **Grade** and **Finish**. Some have several pages, named at the top: **INFO** goes to the
next. **Base** has a tile for each part of the recipe, with the recipe it is from: **All**, **WB**, **Tone**, **Colour**, **Grade**, **Finish**
and **ISO**. Pick a tile and press **OK** (or tap it): your recipes and the films open, and the picture shows each as you pass it. **OK** takes that
part and goes back to Base, **MENU** leaves it as it was. Mono has **Filter** (with toning) in place of WB, Colour and Grade.

In a tool: **INFO** changes the page, trash resets, **OK** uses the recipe and shoots. Where a screen has two numbers for one item, each
dial has one. Everything also works by touch.

## Films and recipes

A **film** is what you start from and never changes. A **recipe** is what you make. Choose either and press **OK** to shoot with it.
Change a film and your version stands in its place, until you press **Restore**: [Your recipes](RECIPES.md).

## Three colour and three mono slots

The camera has Color Profiles 1 to 3 and Monochrome Profiles 1 to 3 (C1 to C3 and M1 to M3), and a recipe is put into one of them.
Studio starts with C1 and M1.

- **To fill C2 or C3:** in the recipe list, front dial to **Settings**, **OK**, **Colour**: choose 1, 2 or 3 (**Mono** for M1 to M3). Opened from one of the
  camera's own picture modes, Studio puts the next recipe there.
- **From a profile that is already on,** Studio puts the recipe into that one.
- **To change between them:** the camera's menu, **Picture Mode**. Turning a dial on Picture Mode in the Super Control Panel does not reach
  them: the camera's list there has only its own modes.

## ISO and border

Both belong to a recipe.

- **ISO:** in the edit screen, **Base**, **INFO** to the **ISO** page. Choose **None** to leave the ISO alone. Your own ISO comes back with the next recipe
  that has none, or with a camera picture mode. Choose one before you take the card out, or the camera stays on the recipe's ISO.
- **Border:** **Finish**, **INFO** to **Effects**, press **Down**, **Border**. White or black, five widths. It is in the JPEG.

## Crops: 5:4, 21:9 and XPan

They are in the camera's own **Aspect** setting, after 3:4: in the Super Control Panel (**OK** from shooting) and under **Image Aspect**
in the menu. The JPEG is cropped and the RAW keeps the whole picture. Movies and High Res Shot ignore the crop. With viewfinder Style 1
or 2 the frame lines do not show it. It applies to the whole camera, not to one of C1 to C4.

## Bird detection

Set **Subject Detection** to **Birds** in the Super Control Panel. It takes the place of Face & Eye Detection there, which is still in the
AF menu. You can also give Subject Detection to a button: a press turns it on or off, and holding it while turning a dial chooses the
subject.

- A white frame marks the bird it has chosen, with a small one on the eye. Other birds have grey frames.
- It chooses the bird at the AF target, or else the one nearest the middle.
- In **C-AF** and **C-AF+TR** the camera focuses on it. The white frame stays while you hold half-press, and one small green frame shows where it is in focus.
- In **S-AF** it focuses on the bird too, even if your AF target is somewhere else. Without a bird, S-AF works as usual.
- With a 5:4, 21:9 or XPan crop, birds outside the crop are ignored.

**Lock on to one bird.** In the menu under **Button Settings**, give a button (the Rec button, for example) **Subject Selection**.

- Press it: the bird with the white frame is locked, and **Lock** stands over it. Other birds do not take over.
- Hold it and turn a dial: the next bird.
- Press it again: the lock is off. It also ends when the bird is lost, when you open the menu or Play, and when you switch off.

It works for photos, not movies. It misses some birds and sometimes frames other things.

## Focus stacking

More autofocus lenses can be used than the camera offers by itself. The camera has no correction for the way these lenses change the
size of the picture while focusing, so look at edges closely.

## Recipes in your photos, and on a RAW

A new JPEG or ORF taken with a colour recipe carries it, and LookLab can open it: [From a photo](RECIPES.md#from-a-photo).

To use a recipe on a photo you have already taken: play it (it needs the RAW), **OK**, **RAW Data Edit**, **Studio** (the
entry the camera calls Current). The camera makes its preview, then Studio opens over the photo.

- The front dial goes through the recipes, the rear dial through the lists (your groups, Colour, Mono). Nothing changes yet.
- The **red record button** updates the preview: the camera develops the RAW with that recipe. The recipes shrink to one line so that you see
  the photo. Press it again, or Up or Down, to have them back.
- **Down** opens the tools. What you change is for this photo only: the recipe stays as it is. Press the red button to see it.
- **OK** uses the look and goes back to Yes and No. **Yes** saves a new JPEG. **MENU** goes back a step.
- On Yes and No, turn a dial or tap the photo to go back into Studio.
- **Play** hides Studio and brings it back, as over Live View.

The RAW is never changed. The ISO is the one the photo was taken with. Touch works as in Studio over Live View: recipes, lists, tools and
sliders, **Update preview** and **Use this look**; a tap on the photo hides the recipes or tools, or brings them back.

## A saved photo instead of Live View

In the recipe list turn the front dial to **Photo** and press **OK**. Studio shows the newest JPEG of
the card. The front dial, Left and Right or a swipe go through the photos as in Play; the rear dial goes between Live View, the photo and its middle at full size
(with a RAW). INFO says more about the photo. Press OK and choose a recipe: the photo follows. When you edit one, press the **red record button** to update the
preview; the sign at the top right is red while there is something to update. On Live View the red button is the camera's own. The file on the card is never changed. Next time Studio opens on Live View again.

The photo is a preview. It keeps its own white balance (only a recipe's amber/green shift shows), and grain, glow, halation, clarity and
sharpness are not shown on it. Use a photo taken in a plain picture mode, such as Natural: one taken with a recipe, an ART filter or in
black and white already has that look, and the new one comes on top. A card with RAW files only has nothing to show.

## Your own recipes

They are in `OMKIT/RECIPES`: `IMPORT.TXT` has those you load, from a release or from [LookLab](https://xulfr.github.io/caduceus-om5/looklab/), and `CAMERA.TXT`
those you make or change on the camera. [Your recipes](RECIPES.md). On v0.3.0-alpha1 there are no such files, and the LookLab that goes with it saves `STUDIO.BIN`.

`[CADCOLOR] remember = off` in `OMKIT/OMKIT.INI` keeps recipes out of new photos.

**An OM-3 or E-P7 card.** If the card also has the OM-3's folder `OM3MOD` or the E-P7's `EP7MOD`, Studio lists the recipes there
under **Add recipes** (Up, from a recipe). It never writes to those folders. Changes made on the other camera itself are not in its file
([what carries over](FORMATS.md#looks-from-other-cameras)).

## Known issues

- **A frozen camera does not restart itself:** take the battery out. Send the log afterwards.
- A shot taken in the first 1 to 2 seconds after switching on may not have your recipe or crop.
- Halation, glow and clarity show only in the photo, not on the screen, and the photo takes longer to save.
- "Saving to card" can stay on the screen until the next key (fixed after v0.3.0-alpha1).
- After copying a newer card over USB, if the old one still shows, switch off, wait 10 seconds and switch on.
- The graduated ND effect is not built.
- Colour accuracy of the adjustments has not been measured. Shoot RAW + JPEG for anything that matters.

## Report a problem

[Open an issue](https://github.com/xulfr/caduceus-om5/issues/new) with what you did, what you saw, and the file
`OMKIT/LOG/CORE.LOG` from the card. Copy the log off before you delete or replace the folder. Feedback on how Studio
feels to use is just as welcome.
