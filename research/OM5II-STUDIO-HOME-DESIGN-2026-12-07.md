# Studio home: what is being chosen (design spike, R2-4 and R2-5)

Date: 2026-12-07. Status: steps A and B are implemented on the host; B, two tabs, is the default (owner, 2026-12-07). Step C is not planned.

## The owner's feedback (round-2 card)

- **R2-4.** It is unclear what is being chosen: a look, a "stock" profile, or a recipe.
- **R2-5.** The home shows "Yours", "Looks" and "Camera". The last two are prebuilt starting points that the first is made
  from. Right on a look (for example Portra 400) does not edit that look: it starts a new recipe. That is the intended
  behaviour, but the UX makes it confusing.

## What the home holds today

The home has three tabs, and the rear dial moves between them:

| Tab | Rows | OK | Right | Detail pane says |
|---|---|---|---|---|
| Yours | + New recipe, the user's recipes (favourites first) | applies it | **Edit** (the recipe itself) | "Your recipe" |
| Looks | the built-in looks (colour, then mono) | applies it as is | **New from it** (a draft headed "New recipe") | "Look" |
| Camera | the camera's own picture modes, then "Picture Mode screen" | chooses the mode and goes to shooting | – | "Picture mode" |

Three things make this hard to read:

1. **Three nouns for one action.** A look and a recipe are both things that OK applies to a colour profile or Color
   Creator. A camera mode is a different kind of thing: it selects the camera's own processing, and no Studio settings
   are written. The screen gives no sign of that difference. All three tabs look alike, and all three answer OK.
2. **Right means two things.** On a recipe it edits that recipe. On a look it makes a new recipe from the look, and the
   workspace header then reads "New recipe" with a small "From the look Portra 400" beside it. Nothing says the look
   stays as it is, or that saving makes a copy.
3. **Where it lands is far from the choice.** The control panel said "Color Creator" (R2-2, now fixed: it shows the
   recipe's name). Studio did not mark the recipe in use when it opened (R2-3, now fixed).

## The model to present

There are two kinds of thing, and one word for each:

- **Recipe.** Studio settings applied to a colour profile, or to Color Creator with home = cc. There are two
  sources:
  - **built-in**: ships on the card and is read-only;
  - **yours**: made in Studio and editable.

  Both are applied with OK, and both can be the base of a new recipe.
- **Camera mode.** The camera's own picture mode (Natural, Vivid, the ART filters and so on). Choosing one leaves
  Studio's settings out of the picture.

"Look" stays as the name of the built-in set only where the camera already uses it (the shelf on the strip). In Studio,
a look is a **built-in recipe**.

## Step A: words and hints (implemented, host)

No change to structure or keys, only what the screen says:

| Where | Before | After |
|---|---|---|
| Middle tab | Looks | **Built-in** |
| Section heading in Yours | YOUR RECIPES / LOOKS | unchanged (the tab groups them) |
| Detail kind, built-in row | Look / Look, mono | **Built-in, read-only** (mono: **Built-in mono, read-only**) |
| Detail kind, your row | Your recipe | **Your recipe** (unchanged) |
| Detail kind, camera row | Picture mode / ART filter | **Camera mode** / **Camera ART filter** |
| Right hint, built-in row | New from it | **Copy and edit** |
| Right hint, your row | Edit | Edit (unchanged) |
| Workspace title from a built-in | New recipe | **Copy of Portra 400** (truncated to fit) |
| Workspace right-hand note | From the look Portra 400 | **Saves as a new recipe** |
| Camera row text | "The camera's own mode, as its settings have it." | "The camera's own mode: no Studio recipe is used." |
| + New recipe text | "or Right on a look to start from it." | "or Right on a built-in to copy it." |

No host test matched on the old wording. The display font is ASCII, so no middle dot is used.

## Step B: two tabs (the default from 2026-12-07, owner; `[CADCOLOR] tabs = 3` for the old three)

**Recipes | Camera.**

- **Recipes** lists the following, in order:
  - + New recipe;
  - YOUR RECIPES, favourites first;
  - BUILT-IN.
- **Camera** stays as it is.

The rear dial then switches between two kinds instead of three. A built-in recipe is one row below your own, just as it
is the base your own are made from.

Cost: `liblist.c` builds both lists into one tab (the section rows exist already: `LR_YOURS` and the looks heading).
`tab_item` drops to two. Also needed: a host test of the order, and the emulator's `studio-strip-info` case to re-check.

Risk: a long list. There are 26 built-ins plus up to 100 of the user's own. Favourites and the opening focus on the
recipe in use (R2-3) keep the common case short.

## Step C: edit in place for built-ins (proposal, not recommended)

Right on a built-in would open the built-in itself. The first change would ask "Save as your own copy?" at Save, not at
entry.

This removes the only surprise in R2-5, at the cost of a question at the end of every edit of a built-in. Step A already
says "Copy and edit" before the press and "Copy of …" after it, which gives the same honesty without the question.

## Recommendation

Ship step A on the next trial card and ask the owner whether the three tabs still read as confused. If they do, step B
is about half a day's work and needs no core change.

## One key model (owner, 2026-12-07: consistency between screens)

Studio is a ladder: camera, library, tools, a tool. A tool shows as Live View, see-through in the code (the default, where Right lands), or as
the full panel; INFO switches between the two, as INFO cycles the camera's own live view display.

| Key | Everywhere |
|---|---|
| MENU | Back one step: a tool (either view) → tools → library → leaves Studio. Points mode: out of it. Sheets, Slots and the name page: close or back. |
| Left | The same as MENU wherever nothing lies further left: tools, the panel, the first control in see-through, Points mode, sheets, Slots. On the name page it moves the letter. In the library it does nothing, so Studio is never left by accident. |
| Right | In, or the next control: library → tools → see-through; the next control in see-through; Points mode on the curve row. |
| INFO | Library and tools: More. In a tool: Live View ⇄ panel. |
| OK | Library: Apply. Tools: Save. Sheets: choose. In a tool it acts on release: see-through hides everything (the dials still adjust; any key shows it again); Points mode adds or removes a point. |
| Hold OK | In a tool (colour or mono): reset the control, as holding OK resets on the camera (the AF target). |
| Up / Down, dials | The row or the colour; the dials adjust. |

Holding OK has not been tried on the camera in Studio yet: OMKit delivers OK, then OK_HOLD, then OK_UP, and the tool's OK
waits for the release or the hold (only the draft changes, so FW-4's limit, which is about pm_select and profile writes,
does not apply).


## Round 3: keys, options

Owner, 2026-12-07: INFO opens a menu on the lists but switches views in a tool; OK applies, saves, chooses or hides.

The constraint: on the library and the tool list, OK applies or saves at once, because the camera only lets the mode be
chosen inside that press (FW-4). So a held OK can only be its own action inside a tool.

- **A. INFO is "more" everywhere (recommended).** Lists: INFO opens More. In a tool: INFO opens a small More too:
  Live View or Full panel, Reset this control, Reset the tool, Paste from. A held OK stays as a quick reset. One rule
  (INFO = more, MENU = back, OK = the main action), but switching views takes two presses (INFO, OK).
- **B. INFO is "view" everywhere, as on the camera's live view.** Library: INFO shows the recipe big over live view
  (a preview). In a tool: Live View or panel. The More menus move to a held OK inside tools, and to a More row at the
  end of the library list and the tool list. One press to switch views; More becomes a row.
- **C. As now:** INFO = More on lists, views in a tool. Each hint says what it does.

OK keeps one meaning in each place: lists apply or save; sheets choose; in a tool it hides the UI (Live View), adds a
point (Points), nothing in the panel.

## Round 3: one picture per tool

Owner, 2026-12-07: Colour has three pictures (the summary wheel with the dots moving, the page of bands, the Live View
wheel); each is good, but moving between them is a load.

Direction proposed: **one picture per tool, the same in all three places, only its size changes.**
- Colour: the summary wheel (the dots moving from the camera's place to the recipe's) everywhere. The colour being
  adjusted is ringed on it; the panel lists the twelve colours as plain rows (name, H S L values) beside the wheel
  instead of twelve gradient bands; Live View shows the same wheel.
- Split tone: one wheel, shadows / midtones / highlights as three markers (R3-5).
- White balance: the grid. Tone: the curve. Mix: the before / after pairs. Detail: the sketch. Base: the blend bar.
The bands (the colour's hue, saturation or lightness as a gradient) stay only as each control's slider.

## Round 4: design sprint (owner feedback on the round-6 card)

Proposals for the roadmap's R4-2, R4-3, R4-4, R4-6 and R4-7. Nothing here is built yet; each needs the owner's yes.

### One key model for every screen (R4-2, R4-7)

| Key | Everywhere | Notes |
|---|---|---|
| OK | Confirm: shoot with the selected recipe (library), choose a row (sheets), done (Name) | Never "hide". In a tool, OK is "Done": back to the tool list, the edit already kept (R4-4) |
| Right | Forward: into the selected thing (recipe → its tools → a tool's Live View) | Already how most screens work |
| Left | Back one step | MENU no longer needed to go back; MENU kept as a synonym where the camera user expects it |
| INFO | Cycle the views of the screen you are on, or open/close the More sheet where a screen has no second view | Library: More sheet. Tool: its views (Colour: wheel, then H/S/L bars) |
| Hold OK | Reset the control under the cursor | As now |
| Hold MENU | Reset sheet: this tool, or the whole recipe from the tool list (R4-4) | Needs a check that MENU_HOLD reaches Studio (OK_HOLD did) |
| Hide UI | Moves from OK to a long press of INFO, or goes | Hide was useful to see the picture clean; the owner decides if it stays |

Breadcrumbs: the header names the path, "Library › Portra 01 › Colour", the current step in cream, the rest muted. It
replaces "Saves as a new recipe" in the header's right; that note moves to R4-3's wording.

### Editing only in Live View (R4-7)

- The full panel goes. Right on a tool opens its Live View; INFO cycles that tool's views where a second one adds
  something. Proposed views: Colour (wheel by colour → H/S/L bars), Tone (curve → points), WB (grid only), Split tone
  (one wheel only), Mix (before/after only), Detail (sketch only), Base (picture only).
- The tool list stays as the summary with each tool's small picture (the nav panel), so the "overview" is still there.
- Cost: Live View frames are the heaviest (glass boxes over the photo); the frame budget (400 records) holds today for
  every Live View frame in the test.

### Looks read-only, recipes your own (R4-3)

Agreed: built-in looks and camera modes stay read-only; they are bases. Proposal:
- Library sections: "Your recipes" (editable in place) and "Looks" (read-only).
- On a look: OK = shoot with it; Right = "New recipe from Portra 400" (the hint says that, not "Copy and edit"). The
  editor header shows "New recipe · from Portra 400" until it is named.
- On your own recipe: Right = edit it in place, no copy. Duplicate stays in its More sheet.

### Save as you go (R4-4)

- Every change is kept in the recipe at once (the draft is the recipe); leaving a tool needs no Save.
- The recipe is applied to the camera when you leave Studio with OK on it (or at once if it is the one in use, as
  "Live" shows now).
- A look's new recipe is created (named "Portra 01") the moment you change something, not before.
- Undo: Hold MENU → "Reset this tool" / "Reset recipe to its look" / "Undo changes since opening".
- Risk: a card write per change is too many; writes stay deferred to the visit's end, as now.

### Studio colours out of the item's More sheet (R4-6)

The item's More sheet holds only actions on that item. Proposal: a "Studio" row at the end of the library (or a
"Settings" sheet from INFO on the library header) holding Studio colours and Profile slots.

## Round 5: recipes and ingredients (owner, 2026-12-08)

Owner: "treat recipes as things you create, and looks, natural etc., art filters, mono stuff all as ingredients";
subcategories for mono, colour and art filters. Confirmed by the owner (2026-12-08) and built on the host; starting a recipe from a camera mode is not built yet:

**Two halves, six pages.** The rear dial steps through the pages; the header names the half and the page:

| Half | Pages | What is there |
|---|---|---|
| Recipes | Colour, Mono | What you made. "+ New recipe" first; favourites first; Settings ends the last page |
| Ingredients | Looks, Mono, Camera, Art filters | Read-only starting points: film looks (built-in and loaded), the mono presets, the camera's own modes (Natural, Vivid, Muted, Portrait, i-Finish, Color Creator), its ART filters |

Header: `RECIPES  Colour · Mono` or `INGREDIENTS  Looks · Mono · Camera · Art`, the page in gold.

**One key model on both halves.**

| Key | On a recipe | On an ingredient |
|---|---|---|
| OK | Shoot with it | Shoot with it as it is |
| Right | Edit it (in place) | New recipe from it |
| INFO | More: favourite, duplicate, rename, delete | More: favourite |

**What can start a recipe.** Film looks and mono presets: yes (as now). Camera modes: Natural, Vivid, Muted and Portrait
are tone and saturation settings Studio can read from the camera (the Capture route, "Colour 1 now", already does this for
a Colour Profile); to check per mode on the camera. ART filters are whole processing chains, not settings, so a recipe
cannot start from one: Right there says "Shoot only" (a filter as an effect on a recipe is a separate, larger question).

**Names, alternatives.** Recipes / Ingredients (recommended: the owner's words, and the Base tool's "Start from" lists
ingredients). Others: Mine / Starting points; Recipes / Bases.

**Changes underneath.** The Colour / Mono split today follows the profile you came from (a Monochrome Profile opens the
mono library). With one library, a recipe's kind decides where it goes: colour to Color Creator (or a Colour Profile),
mono to a Monochrome Profile, each kind's home as Profile slots sets it.

## Round 6: moving between tools in Live View (owner, 2026-12-10; design spike R5-11)

**The problem.** In a tool over Live View there is no direct way to another tool (HSL to the tone curve, say). Today it
takes MENU (back to the tool list), Down, then Right. The camera's own colour profile editor lets you move between kinds
of edit with the vertical icons on the left, and it is always clear which one you are editing. Studio is missing that,
and going in and out of the editing screens feels like dropping in and out of something.

**A second problem.** A tool's controls run along the bottom four at a time (`draw_see_through`: `k = n <= 3 ? n : 4`,
scrolled about the selected one). The tone curve has more than four, and nothing shows that more lie off either end.

**Options (owner's, with notes from the code):**

1. **Rear dial changes tool, with dots along the top** for which screen you are on. Fastest, and the page dots carry
   it. Against: it breaks the round-14 rule that the D-pad moves and the dials change values, because the rear dial
   is already a value dial (Points mode's "out", the second value on two-value controls). A tool would lose its rear
   dial, or the rule gets an exception.
2. **Tabs, like the camera's own MENU.** The tools become a third row of tabs under Recipes / Ingredients and the
   pages, kept on screen in the editor too, so the library and the editor read as one place. Consistent with the
   library. Against: the biggest rethink (the tool list page goes; tabs over Live View take height from the picture);
   and which key moves along the tabs, when Left / Right already move along a tool's row?
3. **Icons on the left again, Caduceus-styled**, as the stock editor: a narrow rail over Live View with the tool
   highlighted. Closest to what the camera teaches. The rail could *be* the tool list (no separate page): Up / Down on
   the rail changes the tool and its view at once, Right goes into its controls, Left from the first control (or MENU)
   back to the rail. Switching is then Left, Down rather than MENU, Down, Right. Against: Up / Down inside the column
   tools (Detail, Colour's colours) mean something else, so a key leaves the rail; and the rail takes about 60 px of
   the picture's width.

**For the controls row, whichever option is chosen:** show that there are more, with an edge arrow or a part-chip at
each end that has more, and "3 of 7" in the tool's title chip (mono's chip already shows it). Or fit them all, two
rows or narrower chips for the tone curve.

**To decide in the spike:** one of 1-3 (or a mix, such as 3's rail with 1's dots); the key for "next tool" and how
it fits the D-pad / dial rule; mock frames of each over a real Live View capture before any rebuild.
