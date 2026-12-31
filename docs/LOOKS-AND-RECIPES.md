# Looks and recipes

> For the release after **v0.3.0-alpha1**. On the alpha itself, see [what is different](#on-v030-alpha1).

**In short:** recipes live in files on the SD card, not in the camera. LookLab writes one file, the camera writes others, and
neither writes over the other's. To keep everything safe, copy the whole `OMKIT` folder to your computer.

## The words

| Word | What it means |
|---|---|
| **Recipe** | A named set of settings in Studio: colours, tone, white balance, grain, glow and so on. |
| **Look** | A recipe that came from a file, such as the ten on the card or the ones you made in LookLab. |
| **Your recipe** | A recipe you saved on the camera. |
| **Film** | A film preset on Studio's Film tab (`.ISP` files from OMKit). Studio and LookLab can use one as the base of a recipe, but they never change the preset file. |
| **Mono** | A black and white recipe. These are made on the camera only. |
| **Camera, Art** | The camera's own picture modes and ART filters. They are not recipes, and their settings stay in the camera, not on the card. |

Some look names are film names, such as Portra 400. A look of that name in the Colour list and a film of that name on the
Film tab are two different things and will not look the same.

## The files

All are on the SD card. You never need to open one by hand.

| File, in `OMKIT/CADCOLOR` | What is in it | Who writes it |
|---|---|---|
| `STUDIO.BIN` | The ten starter looks | Comes with the card |
| `LOOKS.BIN` | A spare copy of the starter looks | Comes with the card |
| `RECIPES.TXT` | Your looks from LookLab, up to 32 | LookLab, when you press **Save for OM-5** |
| `STUDY2A.DAT`, `STUDY2B.DAT` | Your colour recipes, your versions of looks and films, and colour favourites | The camera |
| `MONO2A.DAT`, `MONO2B.DAT` | Your black and white recipes and their favourites | The camera |
| `CURRENT.DAT`, `MONOFX.DAT` | The recipe each Colour or Monochrome Profile is using now | The camera |
| `CUSTOM.DAT` | The recipe each of C1 to C4 keeps | The camera |
| `STYLE.DAT`, `ISO.DAT` | Studio's screen colours, and your own ISO while a recipe has borrowed it | The camera |

The film presets are in `OMKIT/FILMLOOK`.

The pairs of `.DAT` files (A and B) take turns: each save goes to the older one, so a failed write does not lose everything.
Keep both together.

**LookLab cannot open the camera's `.DAT` files.** A recipe you make on the camera does not appear in LookLab by itself
([how to get it there](#from-the-camera-to-looklab)).

## Saving on the camera

There is no Save button. Studio saves when you leave a tool or leave Studio.

| What you do | What happens |
|---|---|
| Edit a **look** or a **film** | Studio saves **your version** under the same name. It takes the original's place in the list. The file or preset is not changed. |
| **Restore** (Up, options) on your version | Your version is deleted and the original is back. |
| Edit **your own recipe** | It is saved over itself. |
| **New recipe from this** (Up, options) | A separate copy, for example "Portra 400 2". The one you copied stays as it was. |
| **Undo changes** (in the edit screen's options) | Back to how the recipe was when you opened it. |
| Edit a **Camera** or **Art** mode | The camera's own setting changes. No recipe is saved. |

You can keep up to 100 colour and 100 black and white recipes of your own.

## Making looks in LookLab

[LookLab](https://xulfr.github.io/caduceus-om5/looklab/) runs in your web browser. The list you are working on is kept in that
browser only, and nothing reaches the camera until you save a file and copy it over.

1. Choose **OM-5** and build your list.
2. Press **Save for OM-5**. You get `RECIPES.TXT`.
3. Copy it into `OMKIT/CADCOLOR`. If the browser named it something like `RECIPES (1).TXT`, rename it.
4. After a copy over USB, switch off, wait 10 seconds and switch on.

To carry on later, press **Open a saved file** and choose your `RECIPES.TXT`. This **replaces** the list in LookLab, and so does
**Starter looks**. Save first if you want to keep what is there.

## What a new RECIPES.TXT does

The file is the **whole** list of looks, not an addition. If you want to keep the starter looks, leave them in your list.

| On the camera | After you copy a new `RECIPES.TXT` |
|---|---|
| The starter looks | Hidden. Delete `RECIPES.TXT` to get them back. |
| Looks from your previous `RECIPES.TXT` | Gone, unless they are in the new file too. |
| Your own recipes | Kept. |
| Favourites on your own recipes | Kept. |
| Favourites on looks | Cleared. |
| The recipe you are shooting with | Stays as it was until you choose one again. |

**Your versions of looks need a check.** Studio matches your version to a look by its name **and its place in the list**.

- Same name in the same place: your version still covers the look, **even if you changed that look in LookLab**. Use
  **Restore** to see the new one (this deletes your version, so use **New recipe from this** first if you want to keep it).
- Renamed, removed or moved: your version stays as a recipe of its own, and the look appears separately if it is still in the file.

A recipe made on a film needs that film's file in `OMKIT/FILMLOOK`. Without it, Studio says **Not on card**.

## From the camera to LookLab

Take a photo with the recipe. In LookLab press **Recipe from a photo** and choose the camera's own JPEG or ORF. The recipe joins
your list. LookLab's preview does not show every setting, but they are all kept in the file.

This works for colour recipes, not black and white. Apps and websites often remove the recipe when they make a copy of a photo.

Once it is in your list you can save it in `RECIPES.TXT` or press **Copy this look's code** to send it to someone. Your recipe
on the camera is still there too, so you will see both.

## Backing up

**Copy the whole `OMKIT` folder to your computer.** That has your looks, your recipes and your settings. To go back, copy it to
the card again. Also keep your latest `RECIPES.TXT`.

Do this before:

- **Updating the card.** Copy the new files **into** the existing `OMKIT` folder. Do not delete the folder first. On a Mac,
  choosing **Replace** for a folder in Finder deletes what was in it, including your recipes.
- **Going back to an older Caduceus.** Once you have saved a recipe with a film or its own ISO, older versions cannot read the
  newest library. They may show an earlier one, and saving there can write over the newer file.
- **Moving to another SD card.** Recipes are on the card, so copy `OMKIT` across.

## Cards from the OM-3 or E-P7

Studio can also read their look files (`FILMS.BIN`, `LOOKS.BIN`). One source of looks is used at a time, in this order:

1. `RECIPES.TXT` in `OMKIT/CADCOLOR`
2. `FILMS.BIN` or another camera's `LOOKS.BIN` in `OMKIT/CADCOLOR`
3. the folder `OM3MOD`, then `EP7MOD`
4. the starter looks

So a `RECIPES.TXT` hides the others. Your own recipes stay in every case. [What carries over](FORMATS.md#looks-from-other-cameras).

## On v0.3.0-alpha1

- There is no Film tab, no `RECIPES.TXT` and no recipe in photos.
- In LookLab open **Caduceus v0.3.0-alpha1 or older?** and press **Save STUDIO.BIN** (up to ten looks). It **replaces**
  `OMKIT/CADCOLOR/STUDIO.BIN`, so keep a copy of the old one.
- Updating the card writes over `STUDIO.BIN` too. Keep your own copy and put it back.
- The rest about saving on the camera and keeping your recipes is the same.
