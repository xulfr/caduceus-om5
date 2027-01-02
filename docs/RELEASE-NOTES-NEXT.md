# Caduceus for OM-5 Mark II: the next alpha

> **Draft.** Not released, and the version number is not chosen. For the **OM-5 Mark II on firmware 1.1 only**.
> It is unofficial firmware: read [Safety](SAFETY.md) first.

**Nearly everything below is new and has not been tried on a camera.** It has been checked on a computer, which cannot
take a photo, move a lens or run autofocus. Where something has been tried on a camera, this page says so. Shoot
RAW + JPEG for anything that matters.

## Before you update from v0.3.0-alpha1

**Your recipes from v0.3.0-alpha1 do not come across.** Recipes are now kept in new files, in the folder `OMKIT/RECIPES`. The
new version does not read the old recipe files, and v0.3.0-alpha1 cannot read the new ones.

- **Copy your whole `OMKIT` folder to your computer first.** With it you can go back to v0.3.0-alpha1 with everything as it was.
- Recipes you made or changed on the camera cannot be converted. Write down the settings of the ones you want to make again.
- Recipes you made in LookLab: the old `STUDIO.BIN` file cannot be opened any more. But LookLab keeps your list in your
  web browser. Open it in the same browser, check that your list is there, press **Save** for the OM-5, and copy
  `IMPORT.TXT` to `OMKIT/RECIPES` on the card.

To update, copy the new files **into** the `OMKIT` folder on your card, then switch off for 10 seconds. Do not delete
the folder first, and on a Mac do not choose **Replace** for a folder. If you changed settings in `OMKIT/OMKIT.INI`,
make those changes again. You should not need to flash anything: OMKit's loader is the same.

## Films and recipes

- **Colour** and **Mono** hold your recipes, up to 100 each, and after them 32 films and the looks you brought in.
- Change a film and your version takes its place. **Restore** brings it back as it came, **Remove** takes it off the list.

The release comes with ten colour and six black and white recipes. You can change them, take them off the list, and get them back
as they came with **Restore** or **Add recipes**. [More about recipes](RECIPES.md).

## New

**Recipes**

- **Your own groups.** A star for favourites and up to six groups with names you choose, on the rear dial. A recipe, film or picture
  mode can be in several. Deleting a group never deletes what is in it.
- **Fewer, larger tools.** Seven signs with their names. Base shows which recipe or film each part comes from, and lets you swap it.
- **Two files, and each has one owner.** `OMKIT/RECIPES/IMPORT.TXT` has the recipes you load, from this release or from LookLab. `CAMERA.TXT` has what
  you make or change on the camera, with your groups. You can replace or delete either without touching the other. LookLab opens both, and keeps black
  and white recipes as they are; you edit those on the camera.
- **Recipe from a photo.** A new JPEG or ORF taken with a colour recipe carries it. LookLab can open it from the photo,
  or copy it as a line of text to send to someone. Anyone you give the original photo to can read it too.
- **See a recipe on a saved photo.** In Studio, show one of your JPEGs in place of Live View. It is a preview: the photo
  is not changed, and not every setting is shown.
- **Use a recipe on a RAW.** In playback, on a RAW: **OK**, **RAW Data Edit**, **Studio**.
  Studio opens over the photo: go through your recipes, press the red record button to see one, change it with the tools for this photo only, and
  save a new JPEG.
- **ISO in a recipe.** A recipe can have its own ISO. Your own ISO comes back when you change to a recipe without one.
- **Border in a recipe.** White or black, in five widths.
- **OM-3 and E-P7 recipes.** Studio can read the files of Caduceus for those cameras from the same SD card.

**Shooting**

- **Bird detection.** Turn on **Subject Detection**, **Birds**. Frames mark the bird's head and eye, a small bird on the right
  of the screen shows that it is on, and the camera focuses on
  it, in S-AF and in C-AF. It misses some birds and sometimes frames things that are not birds.
  *Tried on a camera: it found birds. The newest frames and the focus changes have not been tried.*
- **Lock on to one bird.** Give a button the function **Subject Selection**. A press locks the bird with the white frame,
  the arrow pad goes to the next bird, and OK or another press lets go.
- **5:4, 21:9 and XPan** in the camera's own Aspect setting. The JPEG is cropped; the RAW keeps the whole picture.
  *An earlier version gave correct photos on a camera but showed the wrong frame lines. The fix has not been tried.*
- **Focus stacking with more lenses.** Lenses the camera did not offer it for can be chosen. Look closely at the result:
  edges may be soft or doubled with these lenses.

## Changed

- **Moving around Studio is new.** The lists and what you can do with a recipe (**New**, **Rename**, **Favourite** and so on) are one line above
  the recipes, the tools one line below. **Down** from a recipe is in the tool you used last, and the other tools stay in sight, one tap
  away. A white line shows where the keys are.
- Five starter recipes that had the names of films have new names: **Soft Warm**, **Soft Natural**, **Golden Hour**,
  **Bold Colour** and **Cool Pastel**.
- LookLab asks which camera you have. For the OM-5 it saves `IMPORT.TXT`, and it no longer makes `STUDIO.BIN`.
- Studio leaves out the picture modes and ART filters that you have unticked in the camera's menu.
- In the Super Control Panel, **Subject Detection** takes the place of **Face & Eye Detection**, which is still in the AF
  menu.
- Built on a newer version of [OMKit](https://github.com/necrostaz/omkit) (0.4.0).

## Fixed or improved

- Studio responds faster.
- A recipe changed while the camera is still writing photos is now saved afterwards. "Saving to card" no longer stays on
  the screen.
- Star Light keeps the colour of each lamp, with thinner rays.
- Clarity also deepens shadows, and no longer puts a pink halo round a bright white light.
- Several rare ways to lose a change to a recipe.
- If `CAMERA.TXT` is damaged, for example by an edit by hand, Studio tells you and keeps your file as `DAMAGED1.TXT` before
  it saves.

## Known issues

- The camera can now and then keep hold of the SD card when you plug in the USB cable. If it does, use a card reader.
- **A frozen camera does not restart itself:** take the battery out, then send the log.
- A photo taken in the first 1 to 2 seconds after switching on may not have your recipe or crop.
- Halation, glow and clarity show only in the photo, and the photo takes longer to save.
- If you take the card out while a recipe with its own ISO is in use, the camera stays on that ISO. Choose a camera
  picture mode, such as Natural, first.
- Movies and High Res Shot ignore the crop and the border.
- With viewfinder Style 1 or 2, the frame lines do not show a new crop.
- A crop applies to the whole camera and is not kept separately for C1 to C4.
- After copying a newer card over USB, if the old one still shows, switch off, wait 10 seconds and switch on.
- The graduated ND effect is not built.
- Colour accuracy has not been measured.

## Turning things off

In `OMKIT/OMKIT.INI`: `remember = off` under `[CADCOLOR]` keeps recipes out of your photos, `iso = off` there stops
recipes setting the ISO, `focus_stack = off` under `[CADDRV]` gives the camera's own lens list, `panel = off` under
`[CADFIND]` puts Face & Eye Detection back in the Super Control Panel, and `single = off` under `[CADBIRD]` leaves S-AF to
the camera.

Without the card, or with **OK** held while switching on, the camera is stock.

## Report a problem

[Open an issue](https://github.com/xulfr/caduceus-om5/issues/new) with what you did, what you saw, and the file
`OMKIT/LOG/CORE.LOG` from the card.

## Not finished, and not in these notes' feature list

Being worked on; do not expect them yet:

- A new bird model, and aiming at a bird's head when its eye cannot be seen.
