# Your recipes

> For the release after **v0.3.0-alpha1**.

**In short:** a **recipe** is a named set of settings: colours, tone, white balance, grain and so on. A **film** is what you start from; a
**recipe** is what you make. All your recipes are in one
file on the SD card, `OMKIT/CADCOLOR/RECIPES.TXT`. Studio on the camera and LookLab on your computer open the same file, and
both save to it. To back up, copy that file.

## On the camera

Turn the rear dial to change the list:

- **Film** is what you pick from: 32 film presets, black and white included. They never change. **OK** and shoot.
- **Colour** and **Mono** are what you have made: your own recipes. A new card starts with ten colour and six black and white ones,
  and those are yours too: change, rename or delete any of them.

If you edit a film, the result is saved as a recipe of your own with the next number, such as **Portra 400 2**, and the film stays as
it was. A colour film's recipe goes to **Colour**, a black and white film's to **Mono**. Its picture is the film's cassette, with the
film's name on it. (A recipe made on a black and white film opens with the colour tools, because the film turns the colours into greys.)

| You want to | Do this |
|---|---|
| Change a recipe | Choose it, press **Down**, edit. It saves by itself when you leave the tool or leave Studio. |
| Keep the old one too | **Up**, **New**, then edit the copy. |
| Go back to how it was | **Undo**, the last on the row of tools, before you go back to the recipes. |
| Change a film | Choose it in **Film**, press **Down**, edit. Your version is saved as a new recipe. |
| Get a starter back, or a recipe from an OM-3 or E-P7 card | In Colour or Mono press **Up**, then **Add recipes**. **OK** puts the one you choose in your list and uses it. **MENU** goes back. |

You can have 100 colour and 100 black and white recipes. **Camera** and **Art** are the camera's own picture modes, not recipes;
changes to them stay in the camera. A recipe made on one of OM Kit's films needs that film's file, so leave the `OMKIT/FILMLOOK` folder on the card. One made from a LUT needs no file.

A recipe can also hold its own **ISO** (the ISO tool) and a **border** (Effects, then Down).

## Coming from v0.3.0-alpha1

Recipes from that version do not come across, and it cannot read `RECIPES.TXT`. Copy your whole `OMKIT` folder to your computer before
you update. [What to do](RELEASE-NOTES-NEXT.md#before-you-update-from-v030-alpha1).

## On your computer

1. Put the card in the computer and open [LookLab](https://xulfr.github.io/caduceus-om5/looklab/).
2. **Open a file**, and choose `OMKIT/CADCOLOR/RECIPES.TXT`. (There is no such file until you have saved a recipe on the camera.
   Then start from the starter recipes in LookLab.)
3. Add, change or remove recipes, and press **Save**.

In Chrome and Edge, LookLab saves straight into the file you opened. In other browsers you get a download: copy it over the one on
the card, and make sure that it is called `RECIPES.TXT`.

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
4. Give it a name and press **Add to your recipes**. Then save `RECIPES.TXT` as usual. The colours are in it, so there is no other file to copy.

If you have a recipe for a Lumix, paste its text: LookLab takes over the LUTs' strengths, tone, saturation, white balance, grain and sharpness. They are
all in the one recipe.

An `.ISP` film file opens in LookLab too, with **Open a file**. The card has room for about 20 films of your own.

The camera cannot copy every LUT exactly, because it has a few curves and twelve colour ranges where a LUT has thousands of points. The
numbers are calculated, not measured from photos.

## What happens to my recipes if...

| | |
|---|---|
| **I copy a file from LookLab to the card** | It becomes your list, exactly as you saved it. |
| **I changed recipes on the camera in the meantime** | Studio notices that they are not in the new file and asks once: **Add them** or **Leave out**. If your list is too full for them it says so: delete some, and it asks again the next time. |
| **I delete a recipe I am shooting with** | Your photos stay the same until you choose another one. |
| **The card comes out during a save** | Studio keeps a safety copy beside the file, `RECIPES.BAK`, and uses it by itself. |
| **I edited the file by hand and a line went wrong** | Studio says that `RECIPES.TXT` is damaged and shows the safety copy. Your file stays as it is until you save something in Studio; then it is first kept beside it as `DAMAGED1.TXT` (the next one `DAMAGED2.TXT`, up to 9). LookLab opens it with every recipe that can be read. |
| **I update Caduceus** | Copy the new files into the `OMKIT` folder you have. They hold no recipe file, so yours stays. On a Mac, do not choose **Replace** for a folder: that deletes what is in it. |
| **I use another SD card** | Copy `RECIPES.TXT` to the same folder there. |

## From a photo

A photo taken with a colour recipe carries it. In LookLab press **Recipe from a photo** and choose the camera's own JPEG or
ORF. **Copy this recipe's code** gives a line of text to send to someone, and **Paste a code** takes one. Apps and websites often
remove the recipe when they make a copy of a photo.
