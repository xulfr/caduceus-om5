# Using it

> For **v0.3.0-alpha1**. [Install](INSTALL-OMKIT.md) it first. On a flashed v0.1 or v0.2 build, read
> [Using it, old builds](USING.md) instead.

## Studio

Open it: **OK** (control panel), **Picture Mode**, **OK**.

| In the recipe list | |
|---|---|
| Front dial, Left / Right | choose a recipe |
| Rear dial | Colour, Film, Mono, Camera, Art. Film has the film presets, which never change; Colour and Mono have your own recipes. Camera and Art hold the picture modes ticked in the camera's own menu |
| Up | options: a new recipe from this one, favourite, rename, delete, see it on a photo, and Add recipes (the starters, and looks from an OM-3 or E-P7 card) |
| Down | edit |
| INFO | recipe card |
| OK | use it and shoot |
| MENU, half-press | back to shooting |

In the tools: **MENU** goes a step back and to the tool rail, **INFO** changes the view, trash resets. Where a screen has
two numbers for one item, each dial has one. Everything also works by touch.

## A saved photo instead of Live View

In the recipe list press Up and choose **See it on a photo**, or in the tools open **More** and **Photo**. Studio shows the newest JPEG of
the card; the front dial goes to older ones, the rear dial between Live View and the photo. Press OK and choose or edit recipes: the photo
follows. The file on the card is never changed. Next time Studio opens on Live View again.

The photo is a preview. It keeps its own white balance (only a recipe's amber/green shift shows), and grain, glow, halation, clarity and
sharpness are not shown on it. Use a photo taken in a plain picture mode, such as Natural: one taken with a recipe, an ART filter or in
black and white already has that look, and the new one comes on top. A card with RAW files only has nothing to show.

## Your own recipes

All your recipes are in one file, `OMKIT/CADCOLOR/RECIPES.TXT`, which [LookLab](https://xulfr.github.io/caduceus-om5/looklab/) opens and saves too:
[Your recipes](RECIPES.md). On v0.3.0-alpha1 there is no such file, and the LookLab that goes with it saves `STUDIO.BIN`.

`[CADCOLOR] remember = off` in `OMKIT/OMKIT.INI` keeps recipes out of new photos.

**An OM-3 or E-P7 card.** If the card also has the OM-3's folder `OM3MOD` or the E-P7's `EP7MOD`, Studio lists the recipes there
under **Add recipes** in the options. It never writes to those folders. Changes made on the other camera itself are not in its file
([what carries over](FORMATS.md#looks-from-other-cameras)).

## Known issues

- **A frozen camera does not restart itself:** take the battery out. Send the log afterwards.
- A shot taken in the first 1 to 2 seconds after switching on has the camera's own look.
- Halation, glow and clarity show only in the photo, not on the screen, and the photo takes longer to save.
- "Saving to card" can stay on the screen until the next key (fixed after v0.3.0-alpha1).
- After copying a newer card over USB, if the old one still shows, switch off, wait 10 seconds and switch on.
- The graduated ND effect is not built.
- Colour accuracy of the adjustments has not been measured. Shoot RAW + JPEG for anything that matters.

## Report a problem

[Open an issue](https://github.com/xulfr/caduceus-om5/issues/new) with what you did, what you saw, and the file
`OMKIT/LOG/CORE.LOG` from the card. Copy the log off before you delete or replace the folder. Feedback on how Studio
feels to use is just as welcome.
