# Test plan: the Studio strip in OM-Emu

For the thread that writes and runs the tests. It covers every screen, key, dial and touch of the strip (D81 to D89)
and needs no knowledge of the design's history. `omkit/emu/strip/` holds the first cases; add the rest beside them.

Rules: the emulator is not the camera, so never write "camera-tested". A failing step is a finding, not a number to
adjust: change an expectation only when this plan or the sources show that it was wrong, and say so in the commit. Do
not change the module in the test thread; report faults with the case, the step and the frame. No firmware bytes in git.

## Running

1. Tools: `python3 tools/dev/mn10300.py ensure`. OM-Emu: clone `xulfr/om-emu`, branch `fix/e148-ipi-stride`.
2. Images: `python3 tools/fetch_stock.py E148`, then `omkit/apply_loader.py` writes `omkit_0100.bin` and `stock_0101.bin`
   (`-h` for its arguments). Keep them outside the repository.
3. Build: `python3 omkit3/build.py BUILD --src OMKIT` (about 40 s; `--src` is an OMKit checkout).
4. Run: `python3 omkit/emu/run_strip.py --emu OM-EMU --img IMAGES --build BUILD --out OUT --jobs 3 [--case NAME] [--frames]`.
   OUT must not exist. A case costs about 35 s to start and 1 s a step. Three at a time is right for 4 cores: about 8
   cases of 20 to 30 steps in 3 minutes. Group steps into cases by tool, not one case a key.
5. Pictures: `node tools/dev/strip-frames.cjs OUT/CASE PICTURES` draws each frame of a `--frames` run.

Every case starts with Studio opened from the control panel in Natural: tab Stock, item -18, visit 1. The first `info`
goes to Colour. The card has four colour looks, no saved copies and an empty library, new for every case.

### Steps

`up down left right ok menu info delete s1` (s1: half-press), `main+N` the front dial, **`sub-N` the rear dial to the
right, `sub+N` to the left** (the emulator counts that dial the other way round), `wait:MS`, `on:KIND,IDX[,SECTOR]` a tap on something the strip
drew, `slide:ROW,PICK,PERCENT` a slider dragged there, `soon:main+N` a dial read after 0.3 s (while the strip is hidden, `peek` 1), `tap:X,Y`, `drag:X0,Y0,X1,Y1`, `eye:1` the EVF. The `AREAS` lines
of a session.log list what can be touched on each screen.

### What each step can check

| Field | Meaning |
|---|---|
| `state` | 0x418 the picture mode screen (Studio is drawn over it), 0x108 shooting, 0x403 the control panel, 0xb02 the menu |
| `visit` | Studio's visit number, 0 once it has closed |
| `kind` | 0 Colour, 1 Mono, 2 Stock |
| `place` | the place on the rail, from 0; `rail` 1 while the keys are on the rail; `fold` 1 folded to one line |
| `sub` | 0 none, 1 Recipe, 2 Copy from, 3 Settings, 4 Name, 5 Delete? |
| `tool`, `view`, `row`, `pick` | the tool (place - 1), INFO's view, the row, the place picked along the row |
| `param`, `value` | the number the front dial changes (tables below) and its value; -1 there is none, 1000 a blend's share in % |
| `item` | the look: colour index from 0, mono 4 and up (4 is Neutral), -5 the New look, stock modes below that |
| `now` | the choice shown as chosen on a line of choices |
| `grid`, `choice`, `letter` | More's item, Delete's answer (1 deletes), the letter of a name |
| `can` | More's items that can be done, a bit each in the order below |
| `dirty`, `job`, `copies` | an unsaved change; a save under way (0: none); saved colour copies + 65536 x mono copies |
| `sheet` | 6 the question which Colour or Monochrome Profile to use |
| `home`, `homeMono`, `palette` | More's Settings |
| `message` | the line of text shown |

The record is written when the strip draws. A background save (MENU or the rail after an edit) does not redraw, so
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

Test each rule on every screen where it applies, not on one example. `R` means the rail, `L` the line of a row.

| Input | Expected |
|---|---|
| rear dial, Left, Right on L | the pick moves by that many places and stops at both ends (HSL's 12 colours go round); no number changes |
| front dial on L | `value` changes by that many steps and stops at its limits; `row`, `pick` and `param` stay; `dirty` 1 if it changed |
| front dial where `param` is -1, and on R | nothing changes, `dirty` stays |
| Down | the next row; from the last row `rail` 1; on R nothing |
| Up | the row before; from the first row `fold` 1; on R `rail` 0, back in the tool at the row it was on |
| folded: Down or MENU | `fold` 0, all else as before; Up nothing; the front dial still changes the number |
| INFO on L | the next view, back to the first after the last; a tool with one view: nothing; the picked colour or zone stays |
| INFO on R, in More and its screens | nothing |
| Left, Right, rear dial on R | the next place, its tool shown behind, stopping at both ends; the keys stay on the rail |
| MENU | fold, then the open screen of More, then the tool to R, then R to Looks, then Looks to the camera (`visit` 0, `state` 0x418, the camera's own screen) |
| OK in Looks, a tool or R | shoots with that look: `visit` 0, after `wait:3000` `state` 0x108, a changed look saved |
| half-press anywhere | `visit` 0, `state` 0x108 |
| trash on L | the picked number or choice as the look has it; the others stay |
| trash on R (a tool) | the whole tool as the look has it, "Reset" |
| tap on the rail (`on:rail,N`) | that place, `rail` 0 |
| tap on a view, a row label (`ctl`), a pick (`sector`), a choice (`item`) | the same as reaching it by keys |
| tap or slide on a slider (`bar`) | its row and pick, the value there; both ends give the limits exactly |
| tap on the picture | folds, again unfolds; not on R, in More or on a question |
| a slide that starts beside a slider | nothing |
| any step | the frame is under its limit (the runner checks) and the session ends `ASSERTIONS passed` |

## Screen by screen

### Looks (place 0)
- INFO: Colour, Mono, Stock, Colour. Views 0 to 2 by touch. Opening after a look was applied starts on that look.
- Colour and Mono: rear dial through every look to both ends (New look first, item -5 in Colour). Front dial: nothing.
- Trash on the camera's or the card's looks: "Only your own can be deleted". On your own copy: `sub` 5, `choice` 0; OK there keeps
  it; right and OK deletes (`copies` down by one, "Copy deleted"). MENU leaves the question. A deleted copy of a card look
  that replaced it gives "Card version restored".
- OK on New look opens it in Base (`place` 1, `rail` 0). MENU MENU from an untouched New look adds nothing (`copies` same).
- Stock: two rows. Down and Up move between them without changing `item`; the rear dial changes `item` on the row it is on; the front dial on an ART filter with
  variants goes I, II, III and stops; the row left keeps its place. OK chooses the mode and closes.

### Colour tools
| Place | Tool | Views | Rows | Along the line |
|---|---|---|---|---|
| 1 | Base | 1 | Start from; Blend with | looks (`now` = look + 8, None 7); front dial on Blend with: share by 5, only when one is chosen (`param` 1000) |
| 2 | White balance | Sliders, Grid | Mode; Tint | six modes, Kelvin has a number (65); Tint: amber, green. Grid by touch: corners give the limits of both |
| 3 | Tone curve | Curve, Sliders | RGB, Red, Green, Blue | RGB six picks (contrast last), a channel five |
| 4 | HSL | One, All, Wheel | Hue, Saturation, Lightness | twelve colours, round; the same colour and row in all three views |
| 5 | Channel mix | 1 | Hue, Strength | red, green, blue |
| 6 | Colour grade | Wheels, Sliders | Hue, Saturation, Luminance | shadows, midtones, highlights, all, blending, balance |
| 7 | Detail | 1 (2 with effects on) | Sharpness; Grain | grain: five types, front dial its strength. Second view: halation, glow, clarity |
| 8 | Effects | 1 | 1 | None, Vignette, Pin Hole, White Edge, Shade T+B, Shade L+R, Frame; a number on the first three effects only |
| 9 | More | | | see below |

For each number of each tool: up one, down past the minimum, up past the maximum, trash back to the look's own. HSL has 36,
Tone 21, grade 14, mix 6.

### Mono tools
Base (1, `now` = look + 8), Filter (2, None and eight filters, strength only with a filter), Toning (3, five, no number), Tone curve (4,
two views: shadows, midtones, highlights, contrast), Detail (5, Sharpness; Grain; a second view with effects on), Effects (6, as colour), More (7).

### Stock
Its settings (1): each row or slider of the mode shown; the front dial changes it when the mode has sliders, the rear dial
picks; for a mode with choices only the rear dial chooses. Trash: the default of the one picked, on R of all. A mode with none says
"No settings of its own" and draws an empty screen. More (2): only Undo changes and Settings can be done.
Try Natural, Monotone, Color Creator, i-Enhance, Custom, a Colour Profile, a Monochrome Profile and two ART filters.

### More
Items by `grid`: 0 Recipe, 1 Favourite, 2 Save as new, 3 Copy from, 4 Undo changes, 5 Rename, 6 Delete, 7 Settings; four to a row (Up and
Down by four). OK or a second tap does the item. One whose `can` bit is 0 does nothing.
- `can`: Rename and Delete only for your own copies; Undo only after a change since the look was opened.
- Recipe: shows every setting. OK shoots, as anywhere (D90); MENU and Down leave it; every other key but a half-press does nothing.
- Favourite: "Favourite updated"; the same again takes it off. In Looks favourites come first, New look stays first of all.
- Save as new: Name. OK saves, ends in Looks on the copy, "Copy saved", `copies` + 1. MENU leaves without one.
- Name: rear dial the letter (stops at both ends), front dial the character (goes round), trash clears it; an empty name "Choose a
  name", a name in use "Name already in use".
- Copy from: Up/Down between Setting and From; Base is not offered; OK copies: "Copied" or "Already the same". Only that tool changes.
- Undo changes: every number as when the look was opened, "As it was opened"; `can` bit 4 goes.
- Rename: the name kept in the letters, "Copy renamed", still in More. Unchanged: "Name unchanged".
- Delete: as in Looks.
- Settings: Colour Profile 1-3 (`home`), Monochrome Profile 1-3 (`homeMono`), palette; each by the rear dial and by touch. They hold
  after Studio is closed and opened again.

## Longer runs
- **Saves.** Edit a look, then leave by each way in turn: MENU, along the rail, INFO, OK, half-press. Open again: the
  number is there, on a card look as one new copy, on a copy in that copy. Seen but not changed: `copies` stays, `dirty` 0.
- **OK after a save.** After an edit and MENU MENU, then `wait:3000`, one OK shoots. After Save as new or Delete, the first
  OK only clears the message and the second shoots. OK while `job` is not 0: "Saving to card".
- **Which profile.** Mono from Natural: OK asks (`sheet` 6); rear dial 0 to 2, MENU leaves, OK applies.
- **Opening** in Natural, a Colour Profile, a Monochrome Profile, an ART filter and Color Creator: the tab is that kind's.
- **EVF.** `eye:1` with Studio up: the strip stays and answers keys. One switch a case; the emulator stops at a second.
- **Classic.** A copy of card-studio with `[CADCOLOR] ui = classic`: `STRIP` is null or unchanged, the old panels answer.
- **Effects on**, as on the owner's card. A copy of card-studio with `[CADCOLOR] effects = on` (leave `[optics]` off: the emulator
  stops at boot with it): Detail's second view in Colour and Mono, every number of it, by keys and touch.
- **Fast input.** `sub-9`, `main+9` and `quick:KEY` in bursts: the last state is the sum, no stop.
- **Frames.** Run each screen once with `--frames`, draw them, and compare with the ten slides of
  the design (`studio-redesign/round2` in the project files): nothing cut off, no text over text, the white pick and the
  peach number where the record says.
- After all: `run_scp.py` and `run_pmto.py`. Known failures there, older than the strip: `studio-scp-mono-home`, `studio-scp-cp1`.

## What the emulator cannot show
It has no second CPU and no picture engine. These stay on the owner's list in `CAMERA-TRIAL.md`:
the picture behind the strip and the look in it, photos, the first photo after power-on, reading the strip in
daylight, how fast it follows quick dials, which way each dial turns, whether the trash button reaches Studio and only once, how touch
feels, the real card's save times and a library of 100 looks on it, and any freeze, black screen or restart when Studio closes.

## Reporting
One table: case, steps, result. Then each fault with its case, step, what the record said and a frame. Then what was not tested and why.
