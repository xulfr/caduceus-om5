# Using it

> For **v0.3.0-alpha1**. [Install](INSTALL-OMKIT.md) it first. On a flashed v0.1 or v0.2 build, read
> [Using it, old builds](USING.md) instead.

## Studio

Open it: **OK** (control panel), **Picture Mode**, **OK**.

| In the recipe list | |
|---|---|
| Front dial, Left / Right | choose a recipe |
| Rear dial | Colour, Film, Mono, Camera, Art. Camera and Art hold the picture modes ticked in the camera's own menu |
| Up | options |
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

New to this? [Looks and recipes](LOOKS-AND-RECIPES.md) explains the files, what saving does and what to back up.

Pick or build up to 32 in [LookLab](https://xulfr.github.io/caduceus-om5/looklab/), choose **OM-5**, press **Save for OM-5**, and
put the file, `RECIPES.TXT`, in `OMKIT/CADCOLOR` on the card. They take the place of the built-in colour recipes; delete the file to
go back. Recipes you saved on the camera stay; favourite marks on built-in ones are cleared. v0.3.0-alpha1 cannot read this file: open
**Caduceus v0.3.0-alpha1 or older?** in LookLab, press **Save STUDIO.BIN** (up to ten) and replace `OMKIT/CADCOLOR/STUDIO.BIN`.

From the release after v0.3.0-alpha1, a look file from Caduceus for OM-3 (`FILMS.BIN`) or for E-P7 (`LOOKS.BIN`) works too:
copy it into `OMKIT/CADCOLOR` as it is, beside `STUDIO.BIN`. Studio then lists its looks; delete it to go back. LookLab
opens and saves these files ([what carries over](FORMATS.md#looks-from-other-cameras)).

**A recipe from a photo.** From the release after v0.3.0-alpha1, a photo taken with a colour recipe carries it. In LookLab press **Recipe from a photo** and
choose the JPEG or ORF: the recipe joins your looks. **Copy this look's code** gives a line of text to send to someone, **Paste a code** takes one. **Save for OM-5** keeps
all of it, film preset and tone curve included. Apps and
sites that make a new copy of a photo often drop the recipe, so share the camera's own file. `[CADCOLOR] remember = off` keeps recipes out of new photos.

**One card in several cameras.** On a card that also has the OM-3's folder `OM3MOD` or the E-P7's `EP7MOD`, copy nothing: Studio
reads the look file there, never writes to it, and lists its looks in place of the built-in ones. With both folders the OM-3's
is used. A look file in `OMKIT/CADCOLOR` goes before either: delete an old copy there. To choose, put `other_looks = om3`,
`ep7` or `off` under `[CADCOLOR]` in `OMKIT/OMKIT.INI`. Changes made on the other camera itself are not in its file.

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
