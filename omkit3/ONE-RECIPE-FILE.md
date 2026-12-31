# One recipe file: design for the build

Status 2026-12-31: a proposal, not built, waits for the owner's go. Read from the code only. The owner's aim: one word,
"recipe", and one file that Studio and LookLab both read and write. No support for older cards' files (the owner,
2026-12-31: nobody uses them beyond testing).

## Today

| File in OMKIT/CADCOLOR | Written by | Why it exists | After |
|---|---|---|---|
| `STUDIO.BIN`, `LOOKS.BIN` (OM5F, 10 looks) | pack-card, old LookLab | the starter looks; the second is a fallback | gone: starters are data in the module |
| `RECIPES.TXT` (up to 32 lines) | LookLab | whole recipes, takes the starters' place (D242) | the one file |
| `STUDY2A/B.DAT` (100) | `studioarchive.c` | recipes made in the camera; two slots in turn, so a failed write leaves one | gone |
| `MONO2A/B.DAT` (100) | `mono.c` | the same for black and white | gone |
| `CURRENT`, `MONOFX`, `CUSTOM`, `STYLE`, `ISO.DAT` | CADCOLOR | what each profile and C1-C4 has on, by value, screen colours, the lent ISO | stay: camera settings, not recipes |

Two lists laid over each other are the cause of the confusing rules: "your version" standing in for a look (SEC_ORIGIN,
`stand_in`), Restore, favourites cleared when the look file's CRC changes, and names that clash.

## The file

`RECIPES.TXT`, the lines of docs/FORMATS.md "The recipe in a photo", one a recipe, in list order. `pn_*` and
`looklab/photocode.js` already hold every value of a colour recipe. To add, for this file only (a photo's line stays):

- favourite mark;
- a black and white recipe (`struct mono_look`), a line kind of its own;
- a blend's parts (SEC_BLEND), so a mix still opens as a mix. LookLab passes it through; `ws_open_entry` already opens the
  values alone when they no longer match it;
- a last line with the number of recipes and a check sum, so a file cut short is recognised. LookLab writes it too;
- the home profiles (`home`) move to `STYLE.DAT`: they are a setting, not a recipe.

Limits: 100 colour and 100 black and white, in LookLab too (32 today). `BANK_FILE_MAX`, `LOOK_MAX` indexes and
`bank_recipes` go with the bank. Unknown later fields: LookLab must keep them, not drop them.

## Saving safely

FAT, no rename in the module API, so two slots become a file and its safety copy, `RECIPES.BAK`, never both at risk:

1. write the new list to `RECIPES.BAK`, read it back;
2. write it to `RECIPES.TXT`, read it back.

At start: `RECIPES.TXT` whole: use it. Not whole, or missing: use `RECIPES.BAK` and write the file again. Neither
whole: read only, nothing written over. Neither there: the starters, no file until the first save. If the file is
whole and differs from the safety copy, a computer wrote it: when recipes of the safety copy are missing from it, Studio asks
once, "N recipes are not in the new file. Bring them back?". Only after the answer is the safety copy written over. As
today, nothing is saved over a file that changed since it was read. Cards never ship a `RECIPES.TXT`, so an update cannot
replace the owner's.

A cut in step 2 leaves a whole safety copy; in step 1, a whole main file. A main file that is not whole must never be
treated as a computer's.

## The list and "Add"

- New card: the ten starters and the six black and white presets are ordinary recipes: edit, rename, delete.
- Up, options, **Add recipes**: Starters; From an OM-3 card, From an E-P7 card (only when `OM3MOD` / `EP7MOD` are there,
  readers in `lookbank.c` as they are). Copies are added; a name in use gets the next number (`name_after`).
- Their files in OMKIT/CADCOLOR itself, `other_looks` and the order of sources go.
- Film presets stay on the Film tab, used as they are; an edit is saved as a recipe in the list. Same for "New recipe from
  this". No "your version", no Restore.
- C1-C4 and the profiles keep values, so replacing the file does not change what they shoot with.

## LookLab

"Look" becomes "recipe". **Open recipes** and **Save recipes** on `RECIPES.TXT`. Where the browser has
`showOpenFilePicker` it writes back to the opened file; elsewhere a download, copied by hand. Black and white
recipes are listed and kept, not edited (no preview for them). Add from: library, starters, a photo, a code, an OM-3 or E-P7
file. Export for OM-3 and E-P7 stays; `STUDIO.BIN` export goes, with the public LookLab changing only at the release, as
v0.3.0-alpha1 reads nothing else.

## Parts, in order

1. File reader and writer with host tests, among them a cut at every step of a save, and the same lines in C and JS.
2. Studio: one list, Add recipes, the question after a replaced file. Remove origin, Restore, bank.
3. LookLab.
4. pack-card, docs/FORMATS.md, LOOKS-AND-RECIPES.md rewritten short.
5. Emulator cases `omkit3/emu/pick.py` names; then one trial card for the owner.

To check in the build: the start-up time with 200 lines, and memory against today's (`rec_buf`, `studio_archive`).
