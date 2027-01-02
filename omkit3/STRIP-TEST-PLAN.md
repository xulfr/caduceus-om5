# Test plan: the Studio strip in OM-Emu

For the thread that writes and runs the tests. It covers every screen, key, dial and touch of the strip (D81 to D101, its sections D336)
and needs no knowledge of the design's history. `omkit/emu/strip/` holds the first cases; add the rest beside them.

Rules: the emulator is not the camera, so never write "camera-tested". A failing step is a finding, not a number to
adjust: change an expectation only when this plan or the sources show that it was wrong, and say so in the commit. Do
not change the module in the test thread; report faults with the case, the step and the frame. No firmware bytes in git.

## Running

1. Tools: `python3 tools/dev/mn10300.py ensure`. OM-Emu: clone `xulfr/om-emu`, branch `fix/e148-ipi-stride`.
2. Images: `python3 tools/fetch_stock.py E148`, then `omkit/apply_loader.py` writes `omkit_0100.bin` and `stock_0101.bin`
   (`-h` for its arguments). Keep them outside the repository.
3. Build: `python3 omkit3/build.py BUILD --src OMKIT` (about 40 s; `--src` is an OMKit checkout).
4. Run: `python3 omkit/emu/run_strip.py --emu OM-EMU --img IMAGES --build BUILD --out OUT --jobs 3 (--case NAME ... | --all) [--frames]`.
   `python3 omkit/emu/pick.py` prints the cases that a change needs; `--all` is for a rebuilt Studio or when the owner asks.
   OUT must not exist. A case costs about 45 s to start and 1.3 s a step. Three at a time is right for 4 cores: about 8
   cases of 20 to 30 steps in 3 minutes. Group steps into cases by tool, not one case a key.
5. Pictures: `node tools/dev/strip-frames.cjs OUT/CASE PICTURES` draws each frame of a `--frames` run.

Every case starts with Studio opened from the control panel in Natural: list Stock, item -18, visit 1. `sub-1`
with no groups goes to Colour (the dial goes round; the star is empty and is passed over: check `kind`). The card has the `RECIPES.TXT` of `look_file.cjs card`, four colour recipes and six in black and white, new for every case. An item is told by its place in its list, 1000 and up under Add recipes (`run_strip.py`'s docstring).

### Steps

`up down left right ok menu info delete s1` (s1: half-press), `main+N` the front dial, **`sub-N` the rear dial to the
right, `sub+N` to the left** (the emulator counts that dial the other way round), `wait:MS`, `on:KIND,IDX[,SECTOR]` a tap on something the strip
drew, `roll:KIND,IDX[,SECTOR]` the same with a finger that moves 14 pixels while it is down (D435), `slide:ROW,PICK,PERCENT` a slider dragged there, `soon:main+N` a dial read after 0.3 s, `tap:X,Y`, `drag:X0,Y0,X1,Y1`, `eye:1` the EVF. The `AREAS` lines
of a session.log list what can be touched on each screen.

### What each step can check

| Field | Meaning |
|---|---|
| `state` | 0x418 the picture mode screen (Studio is drawn over it), 0x108 shooting, 0x403 the control panel, 0xb02 the menu |
| `visit` | Studio's visit number, 0 once it has closed |
| `kind` | 0 Colour, 1 Mono, 2 a mode of the camera's (the lists Stock and Art; `item` tells which) |
| `place` | 0 in the lists, else the place on the tools' row, from 1; `rail` 1 while the keys are on the row, 0 in the tool's page; `fold` 1 folded to one line |
| `hide` | 0 Studio is drawn, 1 hidden while Play is held (or just pressed), 2 hidden until something brings it back (D460) |
| `sub` | 0 none, 2 Copy a tool in, 3 Settings, 4 Name, 5 Delete?, 6 a recipe's actions, 7 the recipe card, 8 Photo, 9 the question about newer recipes, 10 the groups, 11 Delete the group? (D430) |
| `tool`, `view`, `row`, `pick` | the tool (its number, `enum ws_tool` or `mono_tool`, not its place since D434), INFO's view, the row, the place picked along the row |
| `param`, `value` | the number the front dial changes (tables below) and its value; -1 there is none, 1000 a blend's share in % |
| `item` | the look: colour index from 0, mono 4 and up (4 is Neutral), -5 New recipe, camera modes and ART filters below that |
| `now` | the choice shown as chosen on a line of choices |
| `grid`, `choice`, `letter` | the action picked (0 New from this, 1 Rename, 2 Delete, 3 Favourite, 4 Recipe card, 5 Photo, 6 Add recipes, 7 Settings), Delete's answer (1 deletes), the letter of a name |
| `can` | what can be done, a bit each: 1 New from this, 2 Copy a tool in, 4 Undo changes, 8 Recipe card, 16 Favourite, 32 Rename, 64 Delete, 128 Settings, 256 Photo, 512 Add recipes |
| `dirty`, `job`, `copies` | an unsaved change; a save under way (0: none); saved colour copies + 65536 x mono copies |
| `sheet` | 6 the question which Colour or Monochrome Profile to use |
| `home`, `homeMono`, `palette` | Settings |
| `message` | the line of text shown |
| `photo` | a sum: 1 a photo is chosen, 2 it is on the screen, 4 work on it under way, 8 a change waits for the red button (D382); from bit 8 why there is none (1 no JPEG on the card, 2 it cannot be read, 3 no memory, 4 not on this camera) |
| `iso`, `isoYours` | the camera's ISO setting as the module saw it last (0 Auto, 256 a stop, 1280 is ISO 100; -1 not a photo mode); the photographer's own while a recipe's is on, -1 none held (D230). These two follow without a key |
| `photoNum`, `photoSeen` | the number in the file's name; the state of the recipe it is coloured with (another number after a change) |

The record is written when the strip draws. A background save (MENU or Up after an edit) does not redraw, so
`job` and `dirty` still read 1 after a `wait:`; check them on the next key.

### Parameters

Colour: Hue 12-23, Saturation 0-11, Lightness 24-35, each from Yellow; hue -7..7, saturation -5..5, lightness -7..7. Channel mix
36-41 (red, green, blue: hue then strength). Colour grade 42-47 (shadows, midtones, highlights: hue then
saturation). Tone 49 black, 51 shadows, 52 midtones, 53 highlights, 50 white, 54 contrast. White balance 55 amber, 56
green, 65 Kelvin. Sharpness 57 (-5..2). Any other number is in `workspace.h`, `enum ws_param`; limits are `ws_lo` and
`ws_hi` in `workspace.c`.
Mono: 0 filter, 1 its strength (0..3), 2 toning, 3 grain (0..3), 4 contrast (-2..2), 5 sharpness (-2..2), 6 shading, 7
highlights, 8 midtones, 9 shadows (each -7..7).

## Rules that hold on every screen

Test each rule on every screen where it applies, not on one example. `R` means the tools' row, `L` the line of a row on a tool's page.

| Input | Expected |
|---|---|
| rear dial, Left, Right on L | the pick moves by that many places and stops at both ends (HSL's 12 colours go round); no number changes |
| front dial on L | `value` changes by that many steps and stops at its limits; `row`, `pick` and `param` stay; `dirty` 1 if it changed |
| front dial where `param` is -1 | nothing changes, `dirty` stays; on a line that never has a number (mono Toning, Copy a tool in, Settings, a mode's choices) it goes along as the rear dial does (D337) |
| Down | the next row; past the last one the row (`rail` 1); on R nothing |
| Up | the row before; from the first row the lists (`place` 0); on R `rail` 0, the page at the row it was on; where there is no page (Undo changes, a mode without settings) the lists |
| folded: Up, Down or MENU | `fold` 0, all else as before; the front dial still changes the number |
| INFO on L | the next page of the place, back to the first after the last (D434: `tool` changes with it in Base, Colour and Finish); a place with one page: nothing; the picked colour or zone stays within a tool |
| INFO on R, in the actions and their screens | nothing |
| Left, Right, rear dial on R | the next place, its ends joined: the tools, Undo changes. The front dial goes three |
| MENU | fold, then the open screen (back to the actions if they opened it), then the tool to R, then R to the lists, then the lists to shooting (`visit` 0, after `wait:2000` `state` 0x108, the mode found back; D93) |
| OK on R | goes into the page, as Up; on Undo changes it does that |
| OK in a list or a tool | shoots with that recipe: `visit` 0, after `wait:3000` `state` 0x108, a changed look saved |
| half-press anywhere | `visit` 0, `state` 0x108 |
| Play, short, anywhere | `hide` 2 and nothing of Studio on the screen; again: `hide` 0, all else as before (D460) |
| Play held | `hide` 1 from the press, 0 on letting go, whatever it was before |
| hidden, in the lists | front dial, Left, Right: the next recipe, still hidden. Any other key, or a finger: `hide` 0 and nothing else |
| hidden, in a tool, or over a RAW in Play | any control but Play: `hide` 0 and nothing else. Half-press as always |
| front dial on L, or a finger on a slider | the whole screen stays (`nhits` the same; D98) |
| trash on L | the picked number or choice as the look has it; the others stay |
| trash on R (a tool) | the whole tool as the look has it, "Reset" |
| tap on a tool's sign (`on:rail,N`), anywhere | that place, `rail` 0; Undo changes is picked first, done by a second tap. `on:home,0`, the recipe's name over a page: the lists |
| tap on a view, a row label (`ctl`), a pick (`sector`), a choice (`item`) | the same as reaching it by keys |
| tap or slide on a slider (`bar`) | its row and pick, the value there; both ends give the limits exactly |
| tap on the picture | folds, again unfolds; not on R or on a question; over the actions or the card, it closes them |
| a slide that starts beside a slider | nothing |
| any step | the frame is under its limit (the runner checks) and the session ends `ASSERTIONS passed` |

## Screen by screen

### The lists (place 0; D96)
The tables above are for the tools. In a list the keys are these:

| Input | Expected |
|---|---|
| Left, Right | the next recipe or mode (`item`), stopping at both ends; an action picked is left (`sub` 0) (D337) |
| front dial | the actions (`sub` 6, `grid` the place, from the first); it stops at the last, and back past the first none is picked (`sub` 0) |
| rear dial | round and round: the star, the groups with something in them, Colour, Mono, Art, Stock (D430); each is found where it was left. No picture mode unticked in the camera's menu is in Stock or Art; no Art with every filter unticked (case `unticked-modes`) |
| Up | nothing (D337). With an action picked: Down leads back to the recipe, the rear dial changes the list (`sub` 0), MENU closes, OK does it |
| Down | in the page of the tool entered last (`rail` 0; before there is one HSL, or the mono Tone curve), its first row and place (D336); New recipe in Base; a mode's own settings |
| INFO | the recipe card (`sub` 7); there Left and Right go through the recipes, the front dial to the actions, INFO, MENU and Down close it |
| OK | shoots with it; New recipe: the tools, on Base |
| trash | the question: Delete? on your own, Remove? on a film, Restore? on a changed film or import (D431 to D433); on a mode "Only your own can be deleted" |
| MENU | the card or the actions closed; else shooting |
| tap on a tile, on the chosen one, on a list's name, on "Edit", on an action's sign, on a tool's sign, on the picture | it; its card; that list; Down; picked, a second time done; that tool's page; folds |

- **Actions.** Two rows of four, the one in use on the line. Both dials, Left and Right go along it, its ends joined; OK or a second tap does it. `can` is 1017 on a recipe of
  your own, others on a film, 400 on a camera mode (404 after a change), 640 on New recipe. What can't be done says why.
- **New from this**: `copies` + 1, `rail` 1 on the tool entered last, "Your copy: NAME 2", no question, `now` and the applied recipe unchanged.
  The next copy is "NAME 3".
- **Rename**: Name (below), ends in the list, "Renamed"; unchanged "Name unchanged". **Delete**: `choice` 0 first; OK there goes back to the actions; 1
  deletes, "Deleted". Both dials go along a question's answers. A deleted copy of a card recipe that replaced it gives "Card version restored".
- **Groups** (the star): `sub` 10. OK on a group puts the recipe in or takes it out; on New group asks for its name (prefilled "Group N", six at most). INFO renames, not Favourites;
  the trash asks (`sub` 11), its answer "no" first; the recipes stay. The last thing taken out of an open group: the list goes to Colour.
- **Films** stand in Colour and Mono after your own, with the imports, A to Z. An edit takes the film's place (`copies` + 1, the list no longer). Restore: `copies` - 1, the film. Remove: gone, first under Add recipes, where OK puts it back.
- **Name**: rear dial the letter (stops at both ends), front dial the character (goes round), trash clears it; an empty name "Choose a
  name", a name in use "Name already in use".
- **Settings**: Colour Profile 1-3 (`home`), Monochrome Profile 1-3 (`homeMono`), palette; each by the rear dial and by touch. They hold
  after Studio is closed and opened again.
- OK on New recipe opens its tools on Base. MENU from an untouched one adds nothing (`copies` same).
- **Stock and Art**: each filter's variants are tiles of their own. OK chooses the mode and closes.

### Colour tools
| Place | Tool | Pages (INFO) | Rows | Along the line |
|---|---|---|---|---|
| 1 | Base | one (with `camera_base = on` also Camera) | one: the tiles All, WB, Tone, Colour, Grade, Finish, ISO (`pick` 0-6) | rear dial, Left / Right the tile; OK, front dial or a tap opens its recipes (`sub` 2, `row` the group, `pick` the place: 0 As it was, 1 None, then yours, then the films A to Z); there Left / Right / front dial / a swipe the recipe, rear dial the groups; OK or a tap on the one picked keeps it (`sub` 0), MENU gives back what was. The ISO tile: `pick` is the value, either dial, 0 none, 1 L64, 2 L100, 3 200 .. 24 25600 (D230). Trash on a tile: as it was opened (D462) |
| 2 | White balance | Sliders, Grid | Mode; Tint. The grid: grid, Mode (D104) | six modes, Kelvin has a number (65); Tint: amber, green. Grid by touch: corners give the limits of both |
| 3 | Tone curve | Curve, Sliders | RGB, Red, Green, Blue | RGB six picks (contrast last), a channel five |
| 4 | Colour | One, All, Wheel, Overall | Hue, Saturation, Lightness. The wheel: wheel, Lightness (D104). Overall: Saturation, and the channel mix's Hue and Strength | twelve colours, round; the same colour and row in the first three pages. The mix: red, green, blue |
| 5 | Colour grade | Wheels, Blend | the wheel, Luminance; in Blend: Blending, Balance | the four wheels: shadows, midtones, highlights, all (D101). A tap on another wheel (`on:wheel,N`) only picks it; a drag on a wheel sets hue and saturation. Rear dial hue, front dial saturation (D104) |
| 6 | Finish | Detail, Effects | Detail: the tile; for Halation and Glow Threshold under it. Effects: the effect, the border | tiles: Sharpness, Grain, with effects on also Halation, Glow, Clarity; front dial strength, rear dial grain's type or the radius (D103, D105). Effects: None, Vignette, Pin Hole, White Edge, Shade T+B, Shade L+R, Frame; a number on the first three only |
| 7 | Undo changes | | no page | OK: every number as when the recipe was opened, "As it was opened"; `can` bit 4 goes |

For each number of each tool: up one, down past the minimum, up past the maximum, trash back to the look's own. HSL has 36,
Tone 21, grade 14, mix 6.

### Mono tools
Base (1, tiles All, Tone, Filter, Finish, ISO, as in Colour), Tone curve (2, two views: shadows, midtones, highlights, contrast), Filter (3, None and eight filters, strength only with a filter; INFO: Toning,
five, no number), Finish (4, Detail's tiles; INFO: Effects), Undo changes (5).

### A camera mode or ART filter
Its settings (1, Down): each row or slider of the mode shown; the front dial changes it when the mode has sliders, the rear dial
picks; for a mode with choices only the rear dial chooses. Trash: the default of the one picked, on R of all. A mode with none says
"No settings of its own" and has no page. Undo changes (2).
Try Natural, Monotone, Color Creator, i-Enhance, Custom, a Colour Profile, a Monochrome Profile and two ART filters.

### Photo
From the actions: a saved photo in place of Live View (D118). Cases with `"photos": true` have two on the card.
- It opens on the newest photo, or on the one looked at last. Rear dial: Live View, Photo, Close-up. Front dial, Left and Right, a swipe:
  the next (right) or the one before, stopping at both ends; from Live View the photo again. INFO: the line about it. OK and MENU close it; the photo stays under the lists and the tools.
- `photoSeen` changes after another recipe, list or mode. An edit in a tool: `photo` has 8 and `photoSeen` stays until `rec` (or `on:key,17`, its sign).
  `rec` without a photo leaves Studio, as before. Leaving Studio puts Live View back, also for the next visit.
- No JPEG on the card: said so, `photo` 257.

## Longer runs
- **Saves.** Edit a look, then leave by each way in turn: MENU, Up, OK, half-press. Open again: the
  number is there, on a card look as one new copy, on a copy in that copy. Seen but not changed: `copies` stays, `dirty` 0.
- **OK after a save.** After an edit and MENU MENU, then `wait:3000`, one OK shoots. After Rename or Delete in a list, the first
  OK only clears the message and the second shoots. OK while `job` is not 0: "Saving to card".
- **Which profile.** Mono from Natural: OK asks (`sheet` 6); rear dial 0 to 2, MENU leaves, OK applies.
- **Opening** in Natural, a Colour Profile, a Monochrome Profile, an ART filter and Color Creator: the list is that kind's.
- **EVF.** `eye:1` with Studio up: the strip stays and answers keys. One switch a case; the emulator stops at a second.
- **Classic.** A copy of card-studio with `[CADCOLOR] ui = classic`: `STRIP` is null or unchanged, the old panels answer.
- **Effects on**, as on the owner's card. A copy of card-studio with `[CADCOLOR] effects = on` (leave `[optics]` off: the emulator
  stops at boot with it): Detail's Halation, Glow and Clarity in Colour and Mono, every number, by keys and touch.
- **Fast input.** `sub-9`, `main+9` and `quick:KEY` in bursts: the last state is the sum, no stop.
- **Frames.** Run each screen once with `--frames`, draw them, and compare with the ten slides of
  the design (`studio-redesign/round2` in the project files): nothing cut off, no text over text, the white pick and the
  peach number where the record says.
- After a full run: `run_scp.py` and `run_pmto.py`. Known failures there, older than the strip: `studio-scp-mono-home`, `studio-scp-cp1`.

## What the emulator cannot show
It has no second CPU and no picture engine. These stay on the owner's list in `CAMERA-TRIAL.md`:
the picture behind the strip and the look in it, photos, the first photo after power-on, reading the strip in
daylight, how fast it follows quick dials, which way each dial turns, whether the trash button reaches Studio and only once, how touch
feels, the real card's save times and a library of 100 looks on it, and any freeze, black screen or restart when Studio closes.

## Reporting
One table: case, steps, result. Then each fault with its case, step, what the record said and a frame. Then what was not tested and why.
