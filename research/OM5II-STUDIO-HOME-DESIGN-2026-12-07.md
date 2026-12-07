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
