# Caduceus Studio: library and recipe workspace (design, iteration 2)

**Status:** design only. Nothing here is implemented or camera-tested. The target is the OM-5 Mark II. Studio is the
full-screen 720 × 480 visit that opens from **SCP → Picture Mode** on a Colour or Monochrome Profile.

- Mockups: [mockups.html](mockups.html). Open it in a browser, click the screen and use the keys, or play one of the
  23 journeys in section 4. Every screen is drawn only with what CADCOLOR's display list can draw.
- Migration: [MIGRATION.md](MIGRATION.md) maps this design onto `cadcolor.c`, `studioui.c`, `editui.c`, `mono.c` and the archives.
- Iteration 1 (three tabs: Looks, Recipe, Profiles) is in git history at `a0daf5d`. Section 2 explains what changed and why.

Iteration 2 aims to be simpler, not bigger: two screens instead of three tabs with sub-screens, one key for each
everyday job, and less text.

## 1. What the design has to work within

### 1.1 The screen

- **Size.** 720 × 480 pixels on a 3-inch LCD. On a desktop monitor that is about 480 × 320 CSS pixels; the mockups'
  checkbox shows it at that size.
- **Text size.** At that size, a cap height of 12 px is the smallest readable text. Use 15–16 px for anything the
  photographer reads while choosing.
- **Font.** One sans font, ASCII 32–126 only. Arrows, stars, chevrons and dots are drawn as paths or discs.
- **Display list.** At most 512 records and 96 KiB. Each glyph is one record. **The budget is 480 records per frame.**
  The mockups count records as they draw; the busiest frame (a sheet over the library) uses 390.
- **Drawing primitives.** Boxes, rounded boxes, paths and type only. No images, gradients, blur or transparency, so a
  sheet covers what is behind it with a solid surface.

### 1.2 The controls

| Control | In Studio |
|---|---|
| D-pad Up / Down | Moves within the focused column. |
| D-pad Right | Goes into the selected item: a recipe (to edit it) or a tool (to adjust it). |
| D-pad Left | Comes back out: from a tool's controls to the tool list, or from the tool list to the library. |
| OK | Does the main action of the current place: Apply, Save and apply, or choose a row. |
| MENU | In the library, opens the camera's picture modes. Elsewhere, goes out one level. |
| INFO | Opens More (the actions for the selected recipe), or resets the selected control. |
| Front dial | Changes the value. In the library or a sheet, moves the cursor. |
| Rear dial | Changes the second value of a pair row (tint strength, saturation), or takes a coarser step. In the library, jumps to the next or previous section. |
| Shutter half-press | Returns to shooting at once. Nothing is lost (section 6.4). |

OK-hold has no meaning. Core delivers OK first, so OK's action cannot wait to see whether a hold follows (FW-4).

### 1.3 The firmware

- **Write windows.** `prof_write` is allowed during the OK, OK-hold and INFO presses. `pm_select` (switching the
  camera's picture mode, API 34) is allowed only during OK. Nothing is allowed on OK's release. So every apply happens
  inside one OK press, and every action that switches the camera to another profile is on OK.
- **After Studio closes.** Since patch 0017, keys pressed in the first 1.5 s after Studio closes can be lost while the
  camera's colour tables come back (research/OM5II-STUDIO-CAMERA-1-2026-12-06.md). So the design never closes Studio
  and then waits for a key. Apply leaves to shooting in the same OK, and leaving is always the last step of a journey.
- **The screen's timeout.** About 30 s without a key closes Studio (patch 0016). For now the design treats it like a
  half-press: the draft survives. The aim is to remove the timeout while Studio is up, later (FW-8).
- **Effects.** Halation and glow run only in the Film Look's still jobs (FW-1). Grain and vignette exist only for mono
  (FW-2). Their rows are shown greyed out, so the photographer learns where they will be.
- **Switching to a mono profile.** API 34 accepts `pm_select(OMK_PROF_MONO(n))`, but it has not been tried on the
  camera yet (FW-5).
- **Storage.** Recipes are small: about 100 bytes each, as a `look_t` plus its values. Today's eight-copy limit
  (`STUDIO_COPIES` and `MONO_COPIES`) comes from fixed arrays in the v1 archive format, not from the card. The design
  has no recipe limit. The archive becomes variable-length (MIGRATION step 9). The practical bounds are the module's
  RAM and the card itself; see section 7.

## 2. Review of the iteration 1 journeys

Iteration 1 was complete but heavy. Walking each journey on the 3-inch screen showed these costs:

1. **Three tabs plus sub-screens.** Looks, Recipe and Profiles were peers. To edit, the photographer pressed INFO to
   reach a list, OK to enter a tool page, MENU to return to the list, and MENU again to reach saving. They always had
   to know which of five levels they were on.
2. **The carousel showed one recipe at a time.** Choosing between ten looks meant walking through ten screens.
   Favourites were a filter rather than a place.
3. **Saving was a separate decision.** Every change ended in an "Unsaved changes" sheet, then a name screen.
4. **Profiles were a concept the photographer had to manage.** "Apply to Colour Profile 2" appeared in every apply.
5. **Words everywhere.** Badges (`BUILT-IN`, `EDITING`, `NEW RECIPE`), statements, breadcrumbs and rows of five hints.
6. **An arbitrary cap of eight recipes,** with a "Library full" sheet.

The table counts keys for the everyday journeys, starting with Studio open and leaving out the value changes:

| Journey | Iteration 1 | Iteration 2 | How |
|---|---|---|---|
| Switch recipe | Left/Right for each look (one visible), then OK | Down/Up (eight visible), then OK | The list shows the favourites first. |
| Edit the applied recipe and go back to shooting | INFO, Down ×2, OK, … MENU, MENU, OK (7) | Right, Down, Right, … Left, OK (5) | Studio opens on the applied recipe, and OK saves and applies. |
| Create a recipe from a look, save and apply | Left ×6, INFO, Down ×3, OK, … MENU, MENU, OK, OK (14) | Down ×2, Right, Down ×2, Right, … Left, OK (8) | Edits to a built-in look are saved as a new recipe, named automatically. |
| Move to another tool | MENU, Down, OK (3) | Left, Down (2), or a dial at once | The tool list stays on screen. |
| Blend two looks | INFO, Down, OK, Down, OK, Right ×2, dial, MENU ×2, Down ×2, OK, OK | Right ×2, Down, dial, Down, dial, Left, OK | Blend is a row of the Base tool. |
| Save and return to shooting | MENU, MENU, OK, then a name | OK | Save and apply is OK, the default. |
| Open the camera's picture modes | INFO ×2, Up, OK, OK (or MENU) | MENU | One key. |

## 3. Navigation model

The design has two screens, with a few sheets drawn over them.

```
 shooting ──P──▶ LIBRARY (home) ──Right──▶ WORKSPACE (one recipe) ──Right──▶ the tool's controls
    ▲              │  ▲   OK = apply          │  ▲  OK = save and apply        │ dials change values
    │              │  └────Left/MENU──────────┘  │                             │ Left / OK / MENU: back
    │              │                             └─────────Left────────────────┘
    │              ├─ INFO: More sheet (favourite, duplicate, rename, delete, profile slots)
    │              └─ MENU or "Picture modes": the camera's own Picture Mode screen
    └──── OK that applies, or half-press, from anywhere ────┘
```

- **Library.** This is home. Studio always opens here, on the recipe the camera is using, unless a draft is waiting
  (section 6.4).
- **Workspace.** One continuous editing session for one recipe. The tool list on the left stays on screen while the
  right side shows the selected tool. There are no overview or detail screens, and no global navigation while
  editing.
- **Sheets.** Short choices drawn over either screen: More, Keep these changes?, Delete?, and Which profile?. MENU or
  Left closes any sheet and does nothing else.
- **Name and Profile slots.** The only other full screens. Both are reached from More, and MENU leaves both.

### 3.1 Focus: navigating or editing

The workspace has two focus states, and the screen always shows which one is active:

| | Navigating (tool list) | Editing (the tool's controls) |
|---|---|---|
| Gold bar | On the selected tool | On the selected control; the tool keeps a plain highlight |
| Tool names | Cream | Muted, except the selected tool |
| Value of the selected control | — | Gold |
| Up / Down | Selects a tool | Selects a control |
| Right | Enters the tool | — |
| Left, MENU | Back to the library (asks first if there are changes) | Back to the tool list |
| OK | Save and apply | Back to the tool list |
| Dials | Enter the tool and change its first control, in one step | Change the value |
| INFO | More (save as new, discard, rename) | Resets this control |
| Hints | OK *Save and apply*, ▶ *Adjust*, INFO *More* | ◀ *Tools*, INFO *Reset* |

The rule is that **the gold bar is where the D-pad acts**. There is only ever one gold bar on screen.

Because of the dial shortcut, the fastest edit is: Down to the tool, turn the dial, OK.

### 3.2 Coming back without losing anything

Left always returns one level and keeps everything:
- **From the controls to the tool list.** The change stays, and so does the control the cursor was on. Each tool
  remembers its own control.
- **From the tool list to the library.**
  - With no changes, this is immediate.
  - With changes, a sheet asks **Keep these changes?** It offers *Save and apply* (selected), *Discard* (coral) and
    *Keep editing*. MENU or Left on the sheet means Keep editing.

## 4. Journeys

Each journey can be played in the mockups: the **Walk a journey** buttons play exactly these keys. In the Keys column,
P stands for SCP → Picture Mode and H for a half-press. `]` and `[` turn the front dial; `=` and `-` turn the rear
dial.

| # | Journey | Start | Keys | What happens |
|---|---|---|---|---|
| 1 | Switch recipe | CP2 | P, Down, OK | The library opens on Study 04 (applied). Down to Harbour Warm, then OK: it is applied to Colour Profile 2, back to shooting. |
| 2 | Edit the applied recipe, save and apply | CP2 | P, Right, Down, Right, ], Down, ] ], Left, OK | The workspace opens on Study 04. In Colour, the dial moves from orange to red-orange, and its hue goes from +1 to +3. OK saves it in place and applies it. |
| 3 | Make a new recipe from a built-in look | CP2 | P, Down ×2, Right, Down ×2, Right, ] ], =, Left, OK | Harbour Night shows "Built-in: saves as a new recipe". Split tone shadows go to green. OK shows "Saved as Harbour 01" and applies it. |
| 4 | Move between tools | CP2 | P, Right, Down ×4, ] ], Left, Up ×2, ], =, Left | The front dial on Tone curve goes straight into its controls. Left, then Up to Split tone, then the dial again. |
| 5 | Blend two looks | CP2 | P, Right ×2, Down, ] ], Down, ] ×10, Left, OK | In Base, blend with Harbour Night from 30 to 40 %, with the A, RESULT and B swatches. Saved as Mix 01. |
| 6 | See why halation is off | CP2 | P, Right, Up, Right, Down, ] | In Detail, Halation is greyed out with "Film Look only". The dial does nothing, and one line explains why. |
| 7 | Make a new recipe from neutral | CP2 | P, Up ×3, OK, Down ×3, ] ], -, Left, OK | New recipe (from Neutral), with white balance A+1. Saved as Study 01 and applied. |
| 8 | Save as new, with a name | CP2 | P, Right, Down, Right, Down, ], Left, INFO, OK, Right ×8, ], OK | More → Save as new recipe → Name, pre-filled with Study 01. Changed to Study 01A, then saved and applied. Study 04 is unchanged. |
| 9 | Leave with changes | CP2 | P, Right, Down, Right, Down, ] ], MENU, MENU | The first MENU goes back to the tools. The second asks "Keep these changes?". |
| 10 | Add a favourite, then delete | CP2 | P, Down ×3, INFO, OK, Down, INFO, Down ×3, OK, Down, OK | Ektar 100 joins the favourites. "Delete Study 04?" says "Colour Profile 2 keeps its settings." Then it is deleted. |
| 11 | Apply for the first time from Natural | Natural | P, Down, OK, Down, OK | "Which Colour Profile?" is asked once. Colour Profile 2 is chosen, the camera switches, the recipe is applied, back to shooting. |
| 12 | Apply a mono recipe from a Colour Profile | CP2 | P, Up ×4, OK | Mono 01 goes to Monochrome 1 (its home), and the camera switches. |
| 13 | Edit a mono recipe | Mono 1 | P, Right, Down, Right, ], Down, ] ], Left, Down ×3, Right, Down, ] ], Left, OK | Red Filter: filter to Magenta, strength +3; in Detail, grain Standard. Saved as Red 01. |
| 14 | Open the picture modes | CP2 | P, Up ×2, OK, Right, OK | The camera's own Picture Mode screen opens, and Vivid is chosen. MENU in the library does the same. |
| 15 | Half-press keeps the draft | CP2 | P, Right, Down, Right, Down, ] ], H, P | Back in the workspace on the same tool and control, with the gold dot. |
| 16 | Profile slots | CP2 | P, INFO, Up, OK, Down ×2, OK | More → Profile slots. Colour Profile 3 becomes home. |
| 17 | Browse a long library (60 recipes) | 60 recipes | P, = =, ] ×6, =, -, Up, OK | The rear dial jumps to Colour, then to Monochrome. The front dial steps through recipes. The rear dial goes on to New recipe and back. |
| 18 | Card full | full card | P, Down ×2, Right, Down, Right, Down, ], Left, OK | The write fails: "Applied, not saved: card full". The draft is kept for the next visit. |
| 19 | Card read only | read-only card | P, Right, Down, Right, Down, ], Left, OK | The header says "Card read only". OK shows "Applied, not saved". |
| 20 | No recipes | empty card | P | Only New recipe and Picture modes, and "No recipes on the card yet." |
| 21 | Apply fails | failing | P, Down, OK, OK | "Not applied. OK to try again" (coral). Studio stays open. The second OK applies. |
| 22 | Capture the profile in use | CP2 | P, Up ×3, OK, Right, ], Left, OK | New recipe, with Base set to Start from **Colour 2 now**. Saved as Capture 01. |
| 23 | Reopen a saved blend | CP2 | P, Down, Right ×2, Down ×2, ] ], Left, OK | Harbour Warm opens as it was saved: Start from Harbour Night, Blend with Gold 200, Amount 40 %. Amount to 42 %, saved in place. |

## 5. Screens

### 5.1 Library (home)

```
 CADUCEUS                                                 ● Study 04
 ─────────────────────────────────────────────────────────────────────
 FAVOURITES                         │ [can] Study 04
  [c] Portra 400                    │       Your recipe ★           Active
 ▌[c] Study 04                 ●    │ ▀▀▀▀▀▀▀▀▀▀▀▀ (12 hue swatches: camera / recipe)
  [c] Harbour Warm                  │ ┌────────┐ 5 hues adjusted
 COLOUR                             │ │  curve │ Split tone, 2 bands
  [c] Harbour Night                 │ └────────┘ WB A+2 G-1
  [c] Ektar 100 …                   │            Curve: S-curve
 MONOCHROME …                       │ Applies to Colour Profile 2
 ───────────
  +  New recipe
  ▢  Picture modes               ›
 OK Apply    ▶ Edit    INFO More
```

- **One list for colour and mono.**
  - The sections are *Favourites*, *Colour* and *Monochrome*, followed by *New recipe* and *Picture modes*.
  - A recipe in Favourites does not appear again in its own section.
  - Up and Down wrap, so one Up from the top reaches Picture modes.
  - The front dial moves one recipe at a time. The rear dial jumps to the next section, which keeps a long library
    quick to cross.
- **Rows.** Each row is 38 px high: a small film can (24 px, in the look's jacket colour) and the name at cap 16. The
  applied recipe has a gold dot at the right of its row, and the header names it with the same dot.
- **Selected versus applied.** The selected row has the raised fill and the gold bar; that is where OK acts. The
  applied row has the gold dot. They never look alike, and when Studio opens they are the same row.
- **The summary of the selected recipe:**
  - the can and the name (cap 22);
  - *Built-in* or *Your recipe*, with a star if it is a favourite and *monochrome* for mono;
  - *Active* in gold if it is applied;
  - the 12 hue swatches: the top half shows the camera's colour, the bottom half the recipe's. For mono, a 12-step
    grey ramp in its toning colour instead;
  - the curve;
  - up to four plain lines from the recipe's settings;
  - one muted line saying where OK will apply it.
- **Keys.** OK applies and returns to shooting. Right opens the workspace to edit. INFO opens More. MENU opens the
  camera's own Picture Mode screen.
- **Scrolling.** About eight rows are visible. The list scrolls with a thin bar and only ever draws whole rows.

### 5.2 Workspace

```
 Study 04 ●                                                Your recipe
 ─────────────────────────────────────────────────────────────────────
  Base              Study 04 │   (colour wheel)       ▌Colour   Orange
 ▌Colour             5 hues  │                         Hue          +2
  Split tone        2 bands  │                         Saturation   +1
  White balance    A+2 G-1   │                         Lightness     0
  Tone curve        S-curve  │                        [camera][recipe]
  Channel mix           Off  │
  Detail           Sharp -1  │
 OK Save and apply   ▶ Adjust   INFO More
```

- **Header.** The recipe's name, with a gold dot when there are unsaved changes. On the right, in muted text, it says
  what OK will do with the recipe:
  - *Your recipe* (saves in place);
  - *Built-in: saves as a new recipe*;
  - *From Portra 400* (a new recipe);
  - *Card read only*.
- **Tool list** (236 px wide, rows 44 px apart). Each tool shows a compact summary of its current value on the right.
  The list is therefore the recipe's overview, and there is no separate overview screen.
- **Panel** (392 px wide). It shows the tool's picture where one helps, then its controls as one column of rows.

Colour recipes have seven tools, which group the camera's settings:

| Tool | Picture | Controls (front dial; rear dial for pairs) | Summary |
|---|---|---|---|
| Base | A, RESULT and B swatch strips | Start from: Neutral, *Colour n now*, or any recipe. Blend with: Off or a recipe. Amount: 0–100 % (the rear dial steps by 10). Camera base (R5-25): Natural, Vivid, Muted or Portrait, four chips; the camera's own tone and saturation of that mode under the recipe. Mix in: a second camera base and its share in tens (choosing a mode gives 30 %). A blend of two recipes blends their camera bases. | `Study 04`, or `Blend 30%` |
| Colour | A 12-sector wheel, with the selected sector outlined in gold; camera and recipe swatches | Colour (one of 12); Hue −7..7; Saturation −5..5; Lightness −7..7 | `5 hues` / `Off` |
| Split tone | The grey ramp, tinted by the three bands | Shadows, Midtones, Highlights: colour (front) and strength 0–10 (rear). Balance −5..5. | `2 bands` / `Off` |
| White balance | The A–B / G–M grid, with the point | Amber–blue −7..7; Green–magenta −7..7 | `A+2 G-1` / `Off` |
| Tone curve | The curve and its handles; the selected handle is gold | Black point, Shadows, Midtones, Highlights, White point −7..7; Contrast −2..2 | `S-curve`, `Soft`, `Faded`, `Straight` |
| Channel mix | — | Red, Green, Blue: hue (front) and saturation (rear) | `On` / `Off` |
| Detail | — | Sharpness −5..2; below −2 it says "applies to stills only". Halation and Glow (Film Look only). Grain (mono only). | `Sharp -1` / `Standard` |

Mono recipes have five tools:
- Base: Start from.
- Filter: the filter, in the camera's order, and strength 0–3. Strength is greyed out while the filter is None.
- Toning.
- Tone curve: Shadows, Midtones, Highlights, Contrast.
- Detail: Sharpness, Grain and Vignette. Halation and Glow are greyed out.

**Grouping.** The camera's twelve pages became seven tools by putting together what a photographer thinks of
together:
- the hue, saturation and lightness of one colour;
- the three tints and their balance;
- the tone points and contrast.

The start, the blend and its amount moved into one Base tool.

When the cursor is on a greyed-out control, its reason shows as one line at the foot of the panel. The dial does
nothing there.

### 5.3 Sheets

A sheet is 420 px wide and centred, on a solid surface with a 2 px border (coral for destructive sheets). It has a
title, at most one line of body text, then rows. When the action is destructive, the cursor starts on the safe choice.

| Sheet | Opened from | Rows |
|---|---|---|
| More (recipe) | INFO in the library | Add to / Remove from favourites; Duplicate; Rename; Delete (your recipes only); Profile slots |
| More (workspace) | INFO on the tool list | Save as new recipe; Discard changes (if there are any); Rename (your recipes only) |
| Keep these changes? | Left or MENU on the tool list, with changes | Save and apply (or Save new and apply); Discard; Keep editing |
| Delete *name*? | More → Delete | If a profile holds the recipe: "Colour Profile 2 keeps its settings." Then Keep (selected) and Delete. |
| Which Colour Profile? | The first apply of a colour (or mono) recipe from a mode that is not a profile | Colour Profile 1–3, each with what it holds now |

### 5.4 Name

- Twelve character cells.
- Left and Right move between cells. Up, Down and the dials change the character: space, A–Z, a–z, 0–9 and hyphen.
- OK saves. MENU goes back without saving.
- A name that is taken or empty gets one coral line.

Names are suggested automatically (section 6.2), so this screen is reached only from Save as new and Rename.

### 5.5 Profile slots

Profile slots is under More. It lists the three Colour Profiles and the three Monochrome Profiles, with what each one
holds:
- a gold dot marks the profile in use;
- **HOME** marks the profile each kind of recipe goes to by default.

OK makes the selected profile home for its kind. This is the only place where profile numbers are something to manage.

### 5.6 Picture modes

*Picture modes* in the library, and MENU, both hand over to the camera's own Picture Mode screen: Natural, Vivid, ART
and the profiles themselves. Studio does not redraw the camera's modes.

## 6. Behaviour

### 6.1 Apply goes to the right place without asking

- **Colour recipes.** A colour recipe goes to the Colour Profile the camera is using. If the camera is not on a Colour
  Profile, it goes to the **home** Colour Profile, and the camera switches to it in the same OK.
- **Mono recipes.** The same, with the Monochrome Profiles.
- **Home profiles.**
  - Home is asked once, the first time it is needed (journey 11).
  - After that, the library's summary line shows it ("Applies to Colour Profile 2"), and Profile slots changes it.
  - The default home is never Colour Profile 1, the camera's reset profile. This is the same rule as today's Apply to.
- **Leaving.** Applying always ends the visit: OK applies, a short gold toast shows the name, then the camera returns to
  shooting.

### 6.2 Save and apply is the default

- **What OK does.** OK on the workspace's tool list commits the recipe:
  - **Apply** when nothing changed;
  - **Save and apply** for your own recipe, which is saved in place;
  - **Save new and apply** for a built-in look or a new recipe.

  The header has already said which one.
- **Automatic names.** New recipes are named after their base: `Harbour 01`, `Study 01`, `Mix 01` (blended),
  `Mono 01` and `Capture 01`. The number keeps counting past 99. To name one now, use More → Save as new recipe; to
  rename later, use More.
- **Saved blends stay editable.** A recipe saved with a blend keeps its base, B, amount and adjustments (archive v2), so
  reopening it shows the Base tool as it was left (journey 23).
- **Profiles keep the old version.** A saved recipe that a profile holds keeps its old settings in that profile until
  it is applied again. Save and apply does that in the same press.

### 6.3 Confirmation only where something can be lost

- No confirmation for apply, save, favourite or duplicate.
- Delete opens a sheet, with the cursor on Keep.
- Leaving a changed recipe opens Keep these changes?, with the cursor on Save and apply.
- Discard is coral and is never the default.

### 6.4 Leaving and coming back

- **Half-press and timeout.** A half-press, or the screen's 30 s timeout, returns to shooting at once.
  - A changed recipe is kept as a draft, in RAM until power-off. The next P opens the workspace on the same tool and
    control, with the gold dot.
  - With no changes, the next P opens the library.
- **MENU in the library** hands over to the camera's Picture Mode screen.
- **Apply** leaves to shooting in the OK that applies. Keys can be lost for 1.5 s after that, so nothing is ever asked
  then.

## 7. Empty, error and limit states

| State | What is shown |
|---|---|
| No recipes on the card | The library has only New recipe and Picture modes. The summary says "No recipes on the card yet." |
| Apply fails (`prof_write` or `pm_select` refused) | A coral toast: "Not applied. OK to try again". Studio stays open, and nothing changed. |
| Card full (the archive write fails) | The draft is applied anyway in the same OK, then the toast says "Applied, not saved: card full". The draft is kept for the next visit. There is no recipe count limit and no "library full" state. |
| A very large library | The list scrolls, and the rear dial jumps between sections. If the module's RAM ceiling (MIGRATION step 9, in the hundreds) is ever reached, Save as new reports "Not saved: too many recipes". That is a safety net, not a design limit. |
| Card read only (unrecognised archive pair) | The workspace header says "Card read only". OK shows "Applied, not saved". More hides the save rows. |
| A profile's recipe was deleted | Profile slots shows the recipe's name as it was, in muted text, and the profile keeps its settings. |
| Effects not available | Greyed-out rows with one line of reason. They are never hidden. |
| Disabled controls (filter strength with no filter, amount with no blend) | A dim label and the value `-`, with one line of reason. |

## 8. Visual language

### 8.1 Colour

| Token | Hex | Use | Contrast on bg |
|---|---|---|---|
| bg | `#12100C` | Screen | — |
| surface | `#1C1913` | Sheets; the curve and grid fields | — |
| raised | `#2A251C` | Selected row | — |
| line | `#3B352A` | Dividers, keycaps, scrollbar | — |
| cream | `#F3EDDB` | Text and values | 16.2:1 |
| muted | `#A99F8B` | Secondary text and summaries | 7.3:1 |
| dim | `#6F6757` | Disabled items | 3.4:1 |
| gold | `#E2B866` | Only: the focus bar, the applied dot, the unsaved dot, the focused value, the main hint, Active, HOME | 10.2:1 |
| alert | `#E8876A` | Destructive rows and errors | |

Gold is kept for meaning: where the D-pad acts, what is applied, what is unsaved, and what OK does. Section labels and
headings are not gold, except the CADUCEUS mark.

### 8.2 Type

| Use | Cap height |
|---|---|
| Recipe name (library summary), workspace and screen titles | 20–22 |
| List rows | 15–16 |
| Values and control labels | 14 |
| Summaries, hints and secondary lines | 12–13 |
| Section labels (FAVOURITES, FRONT/REAR) | 9–10, bold, muted |

### 8.3 Layout

- **Margins and baselines.** Margins are 28 px on the left and right. The header baseline is at 32–36, the divider at
  46–52, and the hints at baseline 458.
- **Columns.**
  - Library: the list runs from 28 to 330, and the summary starts at 360.
  - Workspace: the tools run from 28 to 264, the divider is at 280, and the panel runs from 300 to 692.
- **Rows.** Lists and sheets use 38 px rows, controls 40 px, and tools a 44 px pitch.
- **Selection.** A raised fill with radius 5, and a 3 px gold bar on the left when it has focus.
- **Hints.** At most three, always on the same line, always in the order OK, D-pad, INFO.

### 8.4 Fewer words

Iteration 1's badges (`BUILT-IN`, `EDITING`, `NEW RECIPE`, `READ ONLY`), statements, breadcrumbs and tab bar are gone.
What they said is now carried by:
- the gold dot (unsaved);
- the muted header line (what saving does);
- the tool list (where you are);
- the gold bar (what has focus).

### 8.5 The dial sign

Added in round 22: the owner asked for a picture instead of "front dial" and "rear dial" in words. They chose style A
from four mock-ups (`research/dial-sign-options.png`).
- It marks a value that one of the camera's two dials sets: a small knurled dial, in the label's colour (gold when the
  control has focus), with **F** for the front dial or **R** for the rear.
- It is 22 x 22 px and sits after a control's name, or before a value at the right.
- `g_dial_sign` in `studioui.c` draws it; `g_slider_dial` draws a slider with it.
- First use: Split tone, where the band's colour has R and its strength F.
- Use the sign wherever the two dials do different things on one control. Don't use it where only the front dial changes
  values, which is the default rule.

## 9. Where this design departs from the owner's suggestions

- **MENU is not "Exit".**
  - The shutter half-press already returns to shooting from anywhere, as on the camera's own menus.
  - The 1.5 s key drop after Studio closes would turn a dedicated exit key into a trap for the next press.
  - In the library, MENU opens the camera's picture modes, which is what MENU meant from Picture Mode before Studio
    existed. In the workspace, MENU means "back", like Left.
- **OK in a tool's controls returns to the tool list rather than saving.** A tool can have six controls, and a stray OK
  there should not end the session. From the tool list, OK saves and applies. This costs one extra key (Left or OK,
  then OK) and makes OK much more predictable.
- **The dials edit straight from the tool list.** The owner's model is Right to enter a tool. The design keeps it and
  adds the dial as a shortcut, because that is where a camera user's thumb already is.
- **Profile slots are abstracted, not hidden.** Apply needs no profile choice. But a photographer who keeps a different
  look in each of CP1–CP3 (bound to custom modes, for example) still needs to see and choose which profile holds what.
  That lives under More → Profile slots.
- **The stock picture modes are the camera's own screen.** Drawing Natural, Vivid and the ART filters again inside
  Studio would duplicate the camera's UI for no gain.
- **Film identity at a small size.** The film can stays, at 24 px in the list and 52 px in the summary, beside the name
  rather than in a carousel.
- **The recipe library has no fixed size** (as the owner pointed out). The cap of eight was a property of the v1
  archive format.

## 10. Decisions

The owner asked for these to be settled with the designer's recommendation; each can be changed later.

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Where apply goes from Natural, Vivid or ART | **Ask once, then remember** a home profile per kind; change it under Profile slots. Never Colour Profile 1 by default. | One question in the lifetime of the card, then zero. "Last used" would move silently. |
| 2 | A mono recipe chosen from a Colour Profile (and the reverse) | **Switch the camera** to the home profile of that kind in the same OK. | One library, no mode to remember. If the camera trial of FW-5 fails, mono rows are shown greyed out in colour visits until it is fixed. |
| 3 | Editing a built-in look | **Always makes a new recipe**; built-ins never change. | The built-ins stay a known reference, and a mistake never destroys one. |
| 4 | Naming | **Automatic names** (`Harbour 01`, `Mix 01`, `Capture 01`), rename later, or name now with More → Save as new. | Naming on a 12-cell screen is the slowest step on the camera; most recipes never need a better name. |
| 5 | Favourites | **At the top only**, not repeated in their section. | Shorter list, and each recipe has one place. |
| 6 | Very large libraries | **Rear dial jumps sections**; no sorting or folders for now. | Enough for the hundreds the module can hold. Revisit with a "recent" section if a real card needs it. |
| 7 | Saved blends | **Keep base, B, amount and adjustments** in archive v2 (MIGRATION step 9). | The format changes anyway for the unlimited library; a blend that reopens as a blend is what a photographer expects. |
| 8 | Halation, glow, colour grain before the firmware work | **Greyed out with one line of reason**, not hidden. | It shows where they will be, and costs no keys. |
| 9 | The 30 s screen timeout | **Draft survives it now; remove the timeout while Studio is up later** (FW-8). | Agreed with the owner. |
| 10 | Channel mix | **Its own tool.** | Folding it into Colour would put seven rows on one panel and mix two ideas. |
| 11 | Capture | **The profile in use only** ("Colour 2 now"). | The only read path that is proven (FW-7). |
| — | Headings | **Sans** for everything. | A serif needs a second glyph set (FW-6) for little gain at this size. |
