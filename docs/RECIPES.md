# Your recipes

> For the release after **v0.3.0-alpha1**.

**In short:** a **recipe** is a named set of settings: colours, tone, white balance, grain and so on. A **film** is what you start from; a
**recipe** is what you make. They are in the folder `OMKIT/RECIPES`
on the SD card, in two files:

| File | What is in it | Who writes it |
|---|---|---|
| `IMPORT.TXT` | The recipes you **loaded**: the starters that come with a release, or your own list from LookLab. | LookLab, never the camera |
| `CAMERA.TXT` | Everything you **made or changed on the camera**, with your favourites and groups. | The camera, never LookLab |

Studio shows both as one list. So you can put a new `IMPORT.TXT` on the card whenever you like without losing what you did on the camera. To back up, copy the folder.

## On the camera

Turn the rear dial to change the list. It goes round:

- **The star**: your favourites. After it come **your own groups**, if you have made any.
- **Colour** and **Mono**: your recipes first, then the 32 films and the looks you brought in, from A to Z. A release comes with ten
  colour and six black and white recipes in its `IMPORT.TXT`.
- **Art** and **Stock**: the camera's own picture modes.

If you edit a film or a loaded recipe, your version takes its place in the list and gets a small pencil. **Restore** brings it back as it came.
A loaded recipe keeps its name. To have one with a name of your own, choose **New** first.
(Black and white films open with the colour tools, because the film turns the colours into greys.)

| You want to | Do this |
|---|---|
| Change a recipe | Choose it, press **Down**, edit. It saves by itself when you leave the tool or leave Studio. |
| Keep the old one too | Front dial to **New**, **OK**, then edit the copy. |
| Go back to how it was | **Undo**, the last on the row of tools, before you go back to the recipes. |
| Change a film or a loaded recipe | The same. Front dial to **Restore** brings it back. |
| Make a group | Front dial to the **star**, **OK**, **New group**, **OK**. Give it a name, **OK**. The recipe you were on is in it. |
| Put a recipe in a group, or take it out | Front dial to the **star**, **OK**, choose the group, **OK**. A recipe can be in several. |
| Rename or delete a group | In the same list of groups: **INFO** renames, the **trash** button deletes. Only the group goes, never the recipes in it. |
| Take a film or a loaded recipe off the lists | Front dial to **Remove**, **OK**. It comes back with **Add recipes**. |
| Get back what you removed, or a recipe from an OM-3 or E-P7 card | In Colour or Mono turn the front dial to **Add recipes**, **OK**. **OK** puts the one you choose in your list and uses it. **MENU** goes back. |

You can have 100 colour and 100 black and white recipes. You can make six groups. **Stock** and **Art** are the camera's own picture modes, not recipes;
changes to them stay in the camera. A recipe made on one of OM Kit's films needs that film's file, so leave the `OMKIT/FILMLOOK` folder on the card. One made from a LUT needs no file.

A recipe can also hold its own **ISO** (Base, then **INFO**) and a **border** (Finish, **INFO** to Effects, then **Down**).

## Coming from v0.3.0-alpha1

Recipes from that version do not come across, and it cannot read the new files. Copy your whole `OMKIT` folder to your computer before
you update. [What to do](RELEASE-NOTES-NEXT.md#before-you-update-from-v030-alpha1).

## On your computer

1. Put the card in the computer and open [LookLab](https://xulfr.github.io/caduceus-om5/looklab/).
2. **Open a file**, and choose `OMKIT/RECIPES/IMPORT.TXT`.
3. Add, change or remove recipes, and press **Save**.
4. Put the card back and switch the camera on.

In Chrome and Edge, LookLab saves straight into the `IMPORT.TXT` you opened. In other browsers you get a download: copy it over the one on
the card, and make sure that it is called `IMPORT.TXT`.

To work on the recipes you made on the camera, open `CAMERA.TXT` instead. LookLab saves them as an `IMPORT.TXT` that has these alone, so keep a copy of the one on the card. Then delete `CAMERA.TXT` from the card:
while it is there, its recipes stand in place of those with the same name in `IMPORT.TXT`. Your groups come along.

**Add a recipe** lists everything you can start from: LookLab's own recipes, OM Kit's films, and the LUTs you brought in. They all become recipes, and you
edit them with the same sliders, in LookLab and in Studio.

A recipe made on a film or a LUT looks exactly like it until you change something. Its sliders and curves already show what the film does. When you
move one, that part of the film (each colour, saturation, colour mix or tone curve) becomes sliders. That is close to the film, but not exactly it; the
other parts stay exact. **Back to the film** undoes it. Solarised has no slider values, and some black and white films have them for the tone only.

LookLab keeps the black and white recipes you made in Studio as they are; you edit those on the camera.

## Bring in a LUT

LookLab can turn a LUT (a `.cube` file) into a recipe for the OM-5. Open the **LUTs and mixes** page in LookLab.

1. Drop in the file. With more than one, they go over each other in order, each at its own strength. You can also choose one of your recipes here, to
   mix it with a LUT or with another recipe.
2. Check **What the first LUT is made for**: a finished picture, or a log format such as V-Log. Many files say so themselves.
3. Compare the two halves of the picture: the LUT on one side, the OM-5's version on the other. LookLab also says how close it is.
4. Give it a name and press **Add to your recipes**. Then save `IMPORT.TXT` as usual. The colours are in it, so there is no other file to copy.

If you have a recipe for a Lumix, paste its text: LookLab takes over the LUTs' strengths, tone, saturation, white balance, grain and sharpness. They are
all in the one recipe.

An `.ISP` film file opens in LookLab too, with **Open a file**. The card has room for about 20 films of your own.

The camera cannot copy every LUT exactly, because it has a few curves and twelve colour ranges where a LUT has thousands of points. The
numbers are calculated, not measured from photos.

## What happens to my recipes if...

| | |
|---|---|
| **I put a new `IMPORT.TXT` on the card** | Its recipes take the place of the loaded ones. What you made or changed on the camera stays. |
| **I delete `IMPORT.TXT`** | The loaded recipes are gone. Yours stay, and so does your version of a loaded one. |
| **I delete `CAMERA.TXT`** | You are back to the recipes in `IMPORT.TXT`, as they came. Your own recipes, favourites and groups are gone. |
| **Both files have a recipe of the same name** | The camera's one is in the list. **Restore** changes it to the one in `IMPORT.TXT`. |
| **I delete a recipe I am shooting with** | Your photos stay the same until you choose another one. |
| **The card comes out during a save** | Studio keeps a safety copy of its own file, `CAMERA.BAK`, and uses it by itself. |
| **I edited the file by hand and a line went wrong** | In `IMPORT.TXT`, Studio leaves that recipe out. In `CAMERA.TXT`, it says that the file is damaged and shows the safety copy. Your file stays as it is until you save something in Studio; then it is first kept beside it as `DAMAGED1.TXT` (the next one `DAMAGED2.TXT`, up to 9). LookLab opens it with every recipe that can be read. |
| **I update Caduceus** | Copy the new files into the `OMKIT` folder you have. Your `CAMERA.TXT` stays. The release brings its own `IMPORT.TXT`: if you made yours in LookLab, leave that file out. On a Mac, do not choose **Replace** for a folder: that deletes what is in it. |
| **My card has an older `RECIPES.TXT`** | Studio shows its recipes as your own, and moves them to `CAMERA.TXT` when it next saves. LookLab opens it too. |
| **I use another SD card** | Copy the folder `OMKIT/RECIPES` to it. |

## From a photo

A photo taken with a colour recipe carries it. In LookLab press **Recipe from a photo** and choose the camera's own JPEG or
ORF. **Copy this recipe's code** gives a line of text to send to someone, and **Paste a code** takes one. Apps and websites often
remove the recipe when they make a copy of a photo.
