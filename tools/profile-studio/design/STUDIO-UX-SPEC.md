# Caduceus Studio: menus and screens (design spike)

**Status:** design only. Nothing here is implemented or camera-tested. The target is the OM-5 Mark II (E148, firmware
1.1), with Studio opened from **SCP → Picture Mode** (patches 0014 and 0015, CADCOLOR 0.7).
Clickable mockups: [mockups.html](mockups.html). Migration plan from the current code: [MIGRATION.md](MIGRATION.md).

The owner's camera test of CADCOLOR 0.7 found three problems:
- it is hard to tell whether you are picking, editing or creating a look;
- the colour controls are three presses deep (INFO, an action, OK);
- every screen carries a block of key legends.

This spec answers them with three tabs, a single drill-in list for a recipe, and context hints only where needed
(at most three).

## 1. Ground rules from the camera

These rules bind every screen below, and the mockups follow them.

| Constraint | Consequence |
|---|---|
| One 720 × 480 surface on LCD and EVF; the camera's picture is not visible behind it | Studio has no live preview. **Apply goes back to shooting** so the photographer sees the result in live view. Re-entering Studio returns to where they were (section 5.4). |
| Display list: filled boxes (optionally rounded), paths and one sans vector font; up to 512 records and 96 KB per frame; **each glyph is one record** | Previews are diagrams only: hue swatches, a curve, bars, a tonal ramp. The target is **≤ 400 records per frame** (480 at most). The mockups count records the same way and show the count under the screen. The busiest mockup frame has 357. |
| The font is ASCII 32–126 | Chevrons, arrows, stars and dots are drawn as paths, never typed. Text uses `-`, not `−` or `·`. |
| Keys: D-pad, OK, OK-hold, MENU, INFO, front and rear dials. Half-press always leaves. | OK-hold arrives only **after** OK has already been delivered, so it cannot be a separate action without deferring OK (MIGRATION.md, FW-4). This spec gives OK-hold no meaning. |
| Effects other than the native mono ones have no processing path on Colour or Monochrome Profiles (halation and glow render only inside OMKit's Film Look) | Their rows are shown greyed out with the reason. A greyed-out row opens a sheet explaining why. Nothing silently does nothing. |
| Saved copies are flattened (`studioarchive.c` v1: `look_t` plus `EV_*`), with 8 colour and 8 mono copies | The blend source and the "start from" choice live only in the draft until saving. Keeping them editable after a save needs archive format v2 (MIGRATION.md, step 9). |

## 2. Information architecture

```
SCP > Picture Mode
 └─ Studio ─┬─ Looks      CHOOSE: browse and apply                   (home; MENU here = the camera's own screen)
            │   ├─ Apply to (sheet, on Natural)
            │   └─ "New recipe" card ─────────────┐
            ├─ Recipe     CREATE / EDIT: one recipe as an ingredient list
            │   ├─ Start from          › Look picker (Neutral, "Colour n now", every look)
            │   ├─ Blend with          › Look picker › Blend (B's share)
            │   ├─ Colour by hue       › 12-colour wheel: hue, saturation, lightness
            │   ├─ Split tone          › Shadows / midtones / highlights tint, balance
            │   ├─ Colour mix          › Red / green / blue: hue, strength
            │   ├─ White balance shift › A-B / G-M grid
            │   ├─ Tone curve          › Curve: black, shadows, midtones, highlights, white, contrast
            │   ├─ Sharpness           value
            │   ├─ Effects             Halation, Glow (Film Look only), Grain and vignette (mono only)
            │   └─ Recipe actions      Save and apply / Save / Save as new › Name / Rename › / Delete › sheet / Discard
            └─ Profiles   WHAT HOLDS WHAT: Colour Profile 1-3, Monochrome 1-3, other modes
                ├─ Profile sheet: Choose a look for it › Looks (for that profile) / Edit its recipe › Recipe /
                │                  Apply again / Capture as a new recipe / Switch the camera to it
                └─ Natural, Vivid, ART... › sheet › the camera's own Picture Mode screen
```

The mono recipe list has the same shape. It uses the Monochrome Profile's own controls (section 4.3) and has no Blend.

### 2.1 What tells you which mode you are in

Every screen answers three questions.

| Question | Where it is answered |
|---|---|
| Which mode? | The header's tab is underlined in gold: **Looks** (choose), **Recipe** (create or edit) or **Profiles**. Sub-screens keep the tab and dim the tab bar: you are inside the Recipe. |
| What is this screen for? | One line under the header. In Looks it is a sentence, e.g. "Choose a look for Colour Profile 2." In Recipe it is a **mode badge** and a sentence (2.2). In sub-screens it is a breadcrumb, "< Study 04 / Tone curve". |
| What will be changed? | The chip at the top right shows the destination: `COLOUR 2`, `MONO 1` or `NATURAL`. It turns gold as `FOR MONO 2` when a look is being chosen for another profile (from the Profiles tab). |

### 2.2 The Recipe tab's four states

The badge and statement line under the header always show one of four states.

| Badge | When | Statement | What saving does |
|---|---|---|---|
| `BUILT-IN` (grey) | A built-in look, unchanged | "Portra 400 - changes make a new recipe" | (no save) Apply it or Make a copy. |
| `YOUR RECIPE` (grey) | A saved copy, unchanged | "Study 04 - changes save in place" | Apply, Make a copy, Rename, Delete. |
| `EDITING` (gold, filled) | A saved copy with changes | "Study 04 - saves in place" | Save and apply / Save changes (in place: name, place and favourite kept) / Save as new / Discard. |
| `NEW RECIPE` (cream, filled) | A changed built-in, the New card, a capture | "from Portra 400 - not saved yet" | Save and apply (names it first) / Save as a new recipe / Discard. |

A gold dot beside the **Recipe** tab marks an unsaved draft, from any tab.

## 3. Global key model

These are the same everywhere. Each screen's table in section 4 lists only its own meanings.

| Key | Meaning |
|---|---|
| D-pad **Up / Down** | Move between rows. Lists wrap, so Up from the first row reaches the recipe actions at the bottom. |
| D-pad **Right**, or **OK** | Go into a row with a **›**. OK also runs an action row. |
| D-pad **Left**, or **MENU** | Come back out one level. In a sub-screen where Left/Right choose something (a colour, a curve point, a letter), only MENU goes back. |
| **Front / rear dial** | Change the value of a value row (right-aligned, gold). Where a screen has two values side by side, the column headings say "FRONT DIAL" and "REAR DIAL". |
| **INFO** | At tab level: the next tab (Looks → Recipe → Profiles → Looks). The header shows a small `INFO` keycap after the tabs. In a sub-screen: reset the control under the cursor to zero (or off). |
| **MENU** at tab level | Recipe and Profiles: back to Looks. A changed draft first gets the **Unsaved changes** sheet. Looks: the camera's own Picture Mode screen (Stock modes, as today). |
| **OK-hold** | No meaning (section 1). |
| **Half-press** | Leaves to shooting from anywhere, as today. An unsaved draft is kept in memory and reopens on the Recipe tab next time (until power-off). |

**Hints.** At most three, bottom left, only for what the layout does not show:
- Looks: `OK Apply` and `▲ Favourite`.
- Sub-screens where the D-pad picks something: `◀▶ Colour`, `▲▼ Setting`, `INFO Reset`.
- A value row in a list: `DIAL Change`.
- A changed draft: `MENU Save or discard`.
- A greyed-out effect: `OK Why?`.
- The Name screen: `◀▶ Move`, `▲▼ Letter`, `OK Save`.

Drill rows (›), sheets and the Profiles list show no hints.

**Messages.** These are one short line, bottom right: gold for status, coral for a problem. Examples: "Saving to card...",
"Saved as Study 05", "Not applied. Press OK to try again", "Card read only".

## 4. Screens

Each screen below gives its purpose, the line it shows, its layout and its key map. Coordinates refer to the 720 × 480 frame.

### 4.1 Looks: choose

*"Choose a look for Colour Profile 2."* On Natural: *"Choose a look. OK asks which Colour Profile it goes on."* From the
Profiles tab: *"Choose a look for Monochrome 2. The camera switches to it."* (gold).

- **Carousel** (y 98–250): the chosen canister is large in the centre, with two dimmed neighbours either side. It reuses
  `shelf_cassette`. The library's last card is **+ New recipe**.
- **Name** (cap 26, centred), with a gold star if it is a favourite. **Standing** under it: `ON COLOUR 2 NOW` (gold),
  `YOUR RECIPE`, `BUILT-IN LOOK` or `DELETED`.
- **Diagram** (y 336–380): twelve hue swatches, the camera's colour above and the recipe's below, plus a mini tone
  curve. Mono looks show a grey ramp through the recipe's curve and toning instead of the swatches.
- **Ingredients** in words: "5 colours / Split tone / WB A+2 G-1 / S-curve / Sharp -1". Mono: "Red filter / Sepia /
  Grain Standard".
- The position `07 / 10` sits at the top left.

| Key | Action |
|---|---|
| Left / Right, dials | Browse. |
| OK | Apply to the destination and go back to shooting. On Natural: the **Apply to** sheet. From Profiles: switch the camera to that profile and apply. On **New recipe**: open the Recipe tab with a neutral draft. |
| Up | Favourite on or off. |
| Down | Jump to the next favourite. |
| INFO | Recipe tab, for the look under the cursor (or the unsaved draft, if one exists). |
| MENU | The camera's Picture Mode screen. When choosing for another profile: back to Profiles. |

**Apply to** (a sheet, from Natural only). *"Apply Harbour Night to"* lists Colour Profile 1–3, each with what it holds now
("Portra 400", "Camera settings"), so nothing is overwritten unknowingly. Up/Down or a dial chooses; OK switches and
applies (patch 0015, `pm_select` then `prof_write` in the same OK); MENU goes back. Hint: `OK Switch and apply`.

### 4.2 Recipe: create / edit (colour)

The badge line is described in 2.2. The list (y 96–432, row height 31, section labels 24) scrolls under a thin
scrollbar.

| Section | Row | Kind | Value shown |
|---|---|---|---|
| BASE | Start from | › Look picker | `Portra 400`, `Saved settings` (a saved copy), `Neutral`, `Colour 2 now` |
| | Blend with | › Look picker, then Blend | `Off` or `Harbour Night 30%` |
| COLOUR | Colour by hue | › | `5 colours changed` or `Unchanged` |
| | Split tone | › | `Shadows, Highlights` or `Off` |
| | Colour mix | › | `On` or `Off` |
| | White balance shift | › | `A+2  G-1` or `Off` |
| TONE | Tone curve | › | `S-curve`, `Soft`, `Faded`, `Custom` or `Straight` |
| | Sharpness | value, −5..+2 | `-1`. Below −2 it reads `-4  stills` (core API 29: stills only). |
| EFFECTS | Halation | greyed out | `Film Look only` |
| | Glow | greyed out | `Film Look only` |
| | Grain and vignette | greyed out | `Mono only` |
| RECIPE | (by state, 2.2) | actions | Save and apply to Colour 2 · Save changes to Study 04 · Save as a new recipe › · Discard changes · Apply to Colour 2 · Make a copy › · Rename › · Delete |

| Key | Action |
|---|---|
| Up / Down | Rows, wrapping. |
| Right / OK | Go into a › row, or run an action. On a greyed-out row: the **Not available** sheet. |
| Dials (and Left / Right) on a value row | Change it. |
| INFO | Next tab (the draft is kept). |
| MENU | Unchanged: back to Looks, on this recipe. Changed: the **Unsaved changes** sheet. |

**Why one list.** Every colour control is two presses from Looks (INFO, then Right on a row), down from three to five.
Every row says what it holds before you go in, and the actions say exactly what will happen to which recipe.

**Look picker** (Start from, Blend with, Overwrite). A list on the left (x 28–330) with `built-in`, `yours` or
`camera` beside each name. On the right is a panel with the name, its standing, the hue swatches, a mini curve and up to four
ingredient words. Start from begins with **Neutral** and, on a Colour Profile, **Colour n now**: the camera's
settings, read the way **Capture** reads them today. Up/Down or a dial moves; OK or Right uses the look; Left or MENU goes back. Hint:
`OK Use`. Changing the base keeps the draft's own adjustments on top (section 5.2).

**Blend.** The rows are `Look B ›`, `B's share 30%` (value) and `Remove the blend`. Below them are three swatch strips, A,
**RESULT** and B, with a 0–100 % bar and the result's curve. B's share: dials ±1 %, Left/Right ±10 %, INFO 50 %, as
today's `ST_MIX`. 0 % is A exactly and 100 % is B exactly (`recipemix.c`). The hints `DIAL 1%` and `◀▶ 10%` appear only on the
share row.

**Colour by hue.** On the left is the 12-sector wheel. The outer ring shows the camera's colour, the inner ring the
recipe's, and the ring of dots shows the chosen setting across all twelve colours. The chosen colour's wedge is outlined in gold. On the
right are the colour's name (cap 24) and three value rows: Hue (−7..7), Saturation (−5..5) and Lightness (−7..7), each
with a small slider. Below them, "CAMERA" and "RECIPE" swatches.

| Key | Action |
|---|---|
| Left / Right | The colour, round the wheel. |
| Up / Down | The setting: Hue, Saturation or Lightness. |
| Dials | Change that setting for that colour. |
| INFO | That setting back to 0. |
| MENU or OK | Back to the list. |

This merges today's Hue, Lightness and Saturation pages.

**Split tone.** At the top is a 24-step tonal ramp tinted where each band reaches, labelled SHADOWS / MIDTONES / HIGHLIGHTS.
The rows are Shadows, Midtones and Highlights (a colour swatch and its name under "FRONT DIAL: COLOUR", the strength 0–10 or
`Off` under "REAR DIAL: STRENGTH") and Balance −5..5 ("toward highlights"). Up/Down picks the band. Turning the front
dial on a band that is off also turns it on at strength 3. INFO turns the band off. This merges the shadow, midtone and highlight tint pages and the tint balance page.

**Colour mix.** The rows are Red, Green and Blue. "FRONT DIAL: Hue" and "REAR DIAL: Strength" are column values (−7..7). On the right of each row
are a before and an after swatch. Up/Down picks the channel; INFO resets the channel. This is `EP_MIX` as it is.

**White balance shift.** A 15 × 15 grid on the left (B–A across, G–M up), with a gold target marker. On the right, "FRONT DIAL Amber -
blue A+2" and "REAR DIAL Green - magenta G-1", and the note "On top of the camera's white balance, whichever mode is
set." INFO means no shift (`wb_on` 0). This is `ST_WB` as it is.

**Tone curve.** This is a curve you shape directly. On the left is a 268 px square: a grid, the identity diagonal,
the curve, a grey ramp under it, and five handles at 0, ¼, ½, ¾ and 1. Below it, a **CONTRAST** slider (−2..2, with ticks). On the right is the
readout of six rows: Black point, Shadows, Midtones, Highlights, White point and Contrast. A note says which are whose: "Black and white points are Caduceus's; the rest are the camera's own settings."

| Key | Action |
|---|---|
| Left / Right | The handle, along the curve. After White point comes Contrast. |
| Up / Down | Raise or lower that handle by one step (on Contrast: more or less). |
| Dials | The same, by the dial's steps. |
| INFO | That control back to 0. |
| MENU or OK | Back to the list. |

The handles map to: Shadows, Midtones and Highlights, the camera's own −7..7 cells, and Contrast (−2..2); Black and White,
CADCOLOR's `EV_BLACKS` / `EV_WHITES`. The drawn shape is a **schematic** of those settings (a smooth curve through the
five handle heights, bent by contrast). It is not the camera's measured transfer curve. This merges `ST_TONE`, `ST_CONTRAST` and
`EP_TONE`.

### 4.3 Recipe: mono

The badge line works as in 2.2. The rows:

| Section | Row | Kind | Range |
|---|---|---|---|
| BASE | Start from | › Look picker (mono library and Neutral) | |
| MONOCHROME | Colour filter | value | None, Yellow, Orange, Red, Magenta, Blue, Cyan, Green, Yellow-Green (the camera's dial order) |
| | Filter strength | value; greyed out with "No filter" while the filter is None | 0..3 (the camera shows `+n`) |
| | Toning | value | None, Sepia, Blue, Purple, Green |
| TONE | Tone curve | › Curve with Shadows, Midtones, Highlights and Contrast (no black or white point) | −7..7, −2..2 |
| | Sharpness | value | −2..2 |
| EFFECTS | Film grain | value (**works**: native) | Off, Low, Standard, High |
| | Vignette | value (**works**: native Shading) | −5..5 |
| | Halation | greyed out | `Film Look only` |
| | Glow | greyed out | `Film Look only` |
| RECIPE | actions as for colour | | |

Mono has no Blend row: the filter and toning are discrete (`recipemix.h`).

### 4.4 Profiles

*"What each picture mode holds. The gold mark is the one the camera uses now."*

The rows are grouped COLOUR PROFILES (1–3), MONOCHROME PROFILES (1–3) and OTHER PICTURE MODES ("Natural, Vivid, ART..."). Each row shows what that
profile holds: a recipe's name, `Camera settings` (nothing applied by Studio), `Study 04  (older version)` (the
recipe was edited in place after it was applied) or `Study 02  (deleted)` (its settings remain in force). The profile in use
has a gold dot.

OK or Right on a profile opens its **profile sheet**:

| Row | Shown when | Does |
|---|---|---|
| Choose a look for it › | always | Looks, with the chip `FOR MONO 2`. OK there switches the camera to that profile (`pm_select`) and applies, then shooting. |
| Apply Study 04 again | it holds an older version | Switch (if needed) and apply the current version. |
| Edit Study 04 › | it holds a library recipe | The Recipe tab on that recipe, with `FOR …` as the destination. |
| Capture as a new recipe › | it is the profile in use (Colour only) | A NEW RECIPE draft from the camera's settings (today's `SC_CAPTURE`). |
| Switch the camera to it | not in use | `pm_select` only, then shooting. |

"Natural, Vivid, ART..." opens a sheet: *"The camera's Picture Mode screen. Natural, Vivid, Muted, Portrait, ART and
the rest stay on the camera's own screen. Studio opens again from SCP > Picture Mode."* The options are Open the camera's screen
(the same as MENU from Looks) and Stay in Studio.

Keys: Up/Down rows; OK/Right opens; INFO next tab; MENU back to Looks.

### 4.5 Sheets

A sheet is a centred panel 470 px wide over the screen's header (the content under it is not drawn, which saves records).
It has a title (cap 19), up to three body lines (cap 13) and option rows. Up/Down or a dial moves; OK runs the option; MENU closes.
A destructive sheet has a coral border and title, and its cursor starts on the safe option.

| Sheet | Title and body | Options |
|---|---|---|
| Unsaved changes | "Unsaved changes". "Study 04 has changes that are not on the card." | Save and apply to Colour 2 · Save changes · Save as a new recipe › · Discard changes · Keep editing (MENU) |
| Unsaved, new recipe | "This new recipe has changes that are not on the card." | Save and apply to Colour 2 › · Save as a new recipe › · Discard changes · Keep editing |
| Delete | "Delete Study 04?". "It leaves this card's library. Colour Profile 2 keeps its settings." | **Keep it** · Delete |
| Not available | "Halation: not available here". "Halation renders only in the Film Look mode today. Colour and Monochrome Profiles need new firmware support first; this row turns on when it lands." | OK |
| Library full | "Recipe library full". "8 of 8 saved recipes. Choose one to overwrite, or keep editing and delete one first." | Overwrite a recipe › (Look picker over saved copies, then a confirmation) · Keep editing |
| Overwrite | "Overwrite Harbour Warm?". "Its name and favourite stay; its settings become this recipe's." | **Cancel** · Overwrite |
| Apply to | 4.1 | |
| Profile | 4.4 | |

### 4.6 Name

The heading reads "NAME THE NEW RECIPE", "NAME IT; IT IS SAVED AND APPLIED" or "A NEW NAME FOR STUDY 04". There are twelve character cells
(44 × 64); the cursor cell is outlined in gold with small up and down triangles. The default is the next free `Study NN`, `Mix NN`
(after a blend) or `Mono NN`. The character set is today's: space, A–Z, a–z, 0–9 and `-`.

| Key | Action |
|---|---|
| Left / Right | Cell. |
| Up / Down, dials | Character. |
| OK | Save (or rename). Refused in place with "Choose a name" or "Name already in use". |
| MENU | Back, without saving. |

Hints: `◀▶ Move`, `▲▼ Letter`, `OK Save`.

## 5. Flows

Each flow can be walked in [mockups.html](mockups.html). The **Walk a flow** buttons play exactly these keys. P is SCP → Picture
Mode and H is a half-press.

| # | Flow | Keys (from shooting) | What the photographer sees |
|---|---|---|---|
| 1 | Apply a look | P, Right, OK | Looks opens on the applied look. Browse, OK: "Applied to Colour 2", shooting. |
| 2 | Favourites | P, Right, Up, Down, Down | Star on; Down jumps between favourites. |
| 3 | Edit the applied recipe, save in place | P, INFO, Down ×2, OK, Right, dial, Down, dial, MENU, MENU, OK | Recipe on Study 04 (`YOUR RECIPE`). Colour by hue: orange hue +2 and saturation +1. Badge `EDITING`. MENU, MENU: Unsaved sheet, then **Save and apply to Colour 2**, then shooting. |
| 4 | Create a recipe from a look, save and apply | P, Left ×6, INFO, Down ×3, OK, dials, MENU, MENU, OK, OK | Portra 400 (`BUILT-IN`). Split tone shadows. Badge `NEW RECIPE`. The sheet's Save and apply, Name `Study 01`, OK, applied, shooting. |
| 5 | New recipe from neutral | P, Right ×3 (the + card), OK, … White balance shift, dials, MENU, MENU, Down, OK, OK | The neutral draft, a WB shift, Save as a new recipe, then the Recipe tab on the new copy. |
| 6 | Mix two looks | P, INFO, Down, OK, Down, OK, Right ×2, dial, MENU, MENU, Down ×2, OK, OK | Blend with › picker › Harbour Night › Blend at 30 → 51 %. Save as a new recipe `Mix 02`. |
| 7 | Add or remove an effect | P, INFO, Down ×8, OK | Halation is greyed out "Film Look only"; OK opens the reason. On mono: Film grain and Vignette are live value rows (flow 12). |
| 8 | Edit the tone curve | …, Tone curve, OK, Down ×2, Right ×2, Up ×2, Right ×2, dial, Left ×5, Up | Shadows lowered, highlights raised, contrast up, black point lifted, all on the curve. |
| 9 | Rename | P, INFO, Up ×2 (Rename), OK, Right ×8, dial, OK | "Study 04A". "Renamed". |
| 10 | Delete a recipe in use | P, INFO, Up (Delete), OK, Down, OK, INFO ×2 | The sheet starts on Keep it. After the delete, Profiles shows `Study 04  (deleted)` on Colour Profile 2. |
| 11 | Apply to on Natural | (Natural) P, Right, OK, Down ×2, OK | The header chip reads `NATURAL`. The Apply to sheet shows each profile's holding. Colour Profile 3, switched, shooting. |
| 12 | Monochrome recipe | (Mono 1) P, INFO, Down, dial (filter), Down ×2, dial (toning), Down ×3, dials (grain), MENU, OK, OK | Mono library. Recipe with mono rows. Save as `Mono 02`. |
| 13 | Give Monochrome 2 a recipe | P, INFO ×2, Down ×4, OK, OK, Right ×2, OK | Profiles, Monochrome 2, Choose a look: Looks `FOR MONO 2` (mono library). OK switches and applies. |
| 14 | Capture | P, INFO ×2, Down, OK, Down ×2, OK | Colour Profile 2, Capture as a new recipe: a `NEW RECIPE` draft based on "Colour 2 now". |
| 15 | Stock modes | P, INFO ×2, Up, OK, OK | Natural, Vivid, ART..., then the camera's own screen. (Or MENU from Looks.) |
| 16 | Unsaved changes on MENU | …, change something, MENU, MENU | The sheet. MENU there means Keep editing. |
| 17 | Half-press keeps the draft | …, change, H, P | Back on the Recipe tab, on the same row, with the gold dot. |
| 18 | Library full | (full card) …, change, MENU, MENU, Save as new | The Library full sheet. Overwrite a recipe, then the picker, the confirmation and "Overwrote Harbour Warm". |
| 19 | Card library read only | (unreadable pair) … | `READ ONLY` in the badge line. The save options are greyed out "read only"; Discard and Keep editing remain. |
| 20 | No looks on the card | (no STUDIO.BIN, no copies) P | "No looks on the card yet. Create one, or add STUDIO.BIN to OMKIT\CADCOLOR." Only the + card. |
| 21 | Apply fails | (failing) P, Right, OK, OK | "Not applied. Press OK to try again" (coral). Studio stays open. The second OK applies. |

### 5.1 Apply

Apply is **OK on a look** (Looks), **Apply to Colour 2** (Recipe, unchanged recipe), or **Save and apply**. Each one
writes the profile during that OK press, the only window core grants (`prof_write`, `pm_select`). Each then leaves to shooting through the
screen's own timeout, as 0014 does today. A failure keeps Studio open with the coral message, and browsing writes nothing, as today.

### 5.2 Drafts, bases and blends

A draft is the recipe being created or edited. It holds:
- a **base** (a library recipe's resolved values, Neutral, or a capture);
- an optional **blend** (B and B's share);
- the photographer's **adjustments**, stored as differences from base ⊕ blend.

The value of every control is `clamp(mix(base, B, share) + adjustment)`. So the base or the share can change at any time
without losing the edits made on top of it. The mix follows `recipemix.c`'s rules, including the shorter way round for tint colours.
Saving flattens the draft into today's copy format. After a save, the copy's "Start from" reads `Saved settings` and its
Blend reads `Off` until archive v2 stores the provenance (Open question 5).

### 5.3 Save in place versus a new recipe

- Changing a **saved copy** edits it in place (`EDITING`). Its name, place and favourite stay (`OP_REPLACE`). A profile that
  applied the old version keeps it, and Profiles marks it `older version`. **Save and apply** writes the new version to the destination in
  the same OK.
- Changing a **built-in** look, or starting from New or Capture, makes a `NEW RECIPE`. Saving always names it first.
- **Make a copy** on an unchanged recipe goes straight to Name.

### 5.4 Leaving and coming back

Half-press, the camera's timeout, or Apply leaves Studio. Unchanged: the next entry opens Looks on the destination's
applied look (today's behaviour). Changed: the draft, its tab and its row are kept in module memory until power-off. The next entry opens the Recipe
tab with the gold dot. MENU from the Recipe tab then offers to save or discard. Drafts are not written to the card.

## 6. Empty, error and full states

| State | Where | What is shown |
|---|---|---|
| No looks on the card | Looks | The statement above and only the **+ New recipe** card. Recipe and Profiles work. |
| Copy library full (8 of 8) | Save as new, Make a copy | **Library full** sheet, then the overwrite picker and confirmation. Edit in place still works. |
| Mono library full | the same, mono | the same, over the mono copies |
| Card library read only (unrecognised pair) | Recipe | `READ ONLY` in coral at the right of the badge line. Save rows greyed out "Card read only"; the sheet's save options greyed out "read only". Apply still works. |
| Saving | any save | "Saving to card..." blocks keys except MENU (which leaves; the job finishes, as today's `archive_job`). Then "Saved", "Saved as …", "Renamed", "Deleted …" or "Overwrote …". |
| Save failed | any save | "Not saved - card error" (coral). The draft stays. |
| Apply failed | any apply | "Not applied. Press OK to try again" (coral). Studio stays open. |
| Unsaved changes on MENU | Recipe | **Unsaved changes** sheet. |
| Effect not available | Recipe | The greyed-out row with its reason, and the **Not available** sheet on OK. |
| Applied recipe deleted | Looks, Profiles | The `DELETED` tag; `Study 02  (deleted)` on its profile. Its settings stay in force. |
| Applied recipe edited since | Profiles | `(older version)`, and **Apply … again** in its sheet. |
| No Colour Profile to capture (Natural) | Start from, Profiles | The `Colour n now` item and the Capture row are not offered. |
| Name taken or empty | Name | Coral line in place of the character-set note. |
| Studio cannot draw (frame too large, no visit) | entry | As today: the camera's own screen stays usable; core.log says why. |

## 7. Tokens

### 7.1 Colour

The palette is dark and warm, after the owner's sheet. Each value is an exact RGB the display list takes as `0xRRGGBBFF`.

| Token | Hex | Use | On `bg` |
|---|---|---|---|
| `bg` | `#12100C` | the whole surface | |
| `surface` | `#1C1913` | panels, sheets, the curve and WB fields | |
| `raised` | `#29241B` | the selected row's fill | |
| `line` | `#3B352A` | dividers, unselected keycaps, the identity line | |
| `cream` | `#F3EDDB` | primary text, labels | 16.2 : 1 |
| `muted` | `#A99F8B` | secondary text, drill values | 7.3 : 1 |
| `dim` | `#6F6757` | inactive tabs, greyed-out rows | 3.4 : 1 |
| `gold` | `#E2B866` | selection outline, value text, active tab, destination chip | 10.2 : 1 |
| `goldDeep` | `#9A7A43` | section labels, dial column headings | 4.7 : 1 |
| `ink` | `#14110D` | text on gold or cream badges | |
| `alert` | `#E8876A` | destructive options, problems | 7.3 : 1 |

The **selection** is a 2 px gold outline (two rounded boxes: gold, then `raised` inset by 2) with cream text. The outline
does not flood the row, so the label stays cream and readable at EVF scale, and the current value stays gold. A
greyed-out row's selection uses a `muted` outline instead.

### 7.2 Type

The camera has one sans vector font (`display_type`, sized by cap height and squeezed only horizontally). Sizes are cap
heights in px at 720 × 480.

| Role | Cap | Weight in the mockups | Example |
|---|---|---|---|
| Look name (Looks) | 26 | semibold | Harbour Night |
| Sub-screen title | 22–24 | semibold | Orange, Portra 400 |
| Sheet title | 19 | semibold | Unsaved changes |
| Tab | 16 | semibold | Recipe |
| Row label | 15 | regular (actions semibold) | Colour by hue |
| Row value | 14–16 | regular; value rows semibold gold | 5 colours changed, -1 |
| Statement, body, hint | 13 | regular | Choose a look for Colour Profile 2. |
| Section label, standing, dial heading | 10–11 | bold caps | COLOUR, YOUR RECIPE, FRONT DIAL |
| Keycap | 9–10 | bold caps | OK, INFO |

The minimum is cap 9, and only on keycaps and swatch labels. The EVF shows the same 720 × 480 frame scaled to its own panel;
nothing that must be read is below cap 13. The font has one weight on the camera. "Semibold" and "bold" in the
mockups stand for **cream versus muted** and a larger cap, the two levers the camera has. The owner's sheet had serif headings;
that needs a second vector font (Open question 2).

### 7.3 Layout grid

| Element | Position |
|---|---|
| Margins | 28 px left and right (content 664 wide) |
| Header | 0–52: the wordmark at x 28 (cap 12, gold); tabs from x 168, 30 apart; the destination chip right-aligned to 692; a 1 px divider at y 52 |
| Statement or badge line | baseline 80 |
| Content | 96–432 |
| Hints and messages | baseline 462 |
| List rows | 31 px (selection box 28); section labels 24 px; values right-aligned at 664, or 678 without a chevron; chevron at 678 |
| Sheets | 470 wide, centred; option rows 36 |

## 8. Open questions for the owner

1. **Try before saving.** Studio cannot show a preview. Should a draft be applicable *unsaved* ("Try on Colour 2": write the
   draft to the profile, go to shooting, come back to the same draft)? This would remove most save-then-look round trips. CADCOLOR
   already applies unsaved editor values in its compact mode, so it looks feasible. Recommended.
2. **Serif headings.** The camera has one sans vector font. A serif display face for look names and titles means a second
   glyph set in CADCOLOR (size and start-up cost to measure). Worth it, or keep sans?
3. **INFO cycles the tabs.** Is that acceptable? On stock screens INFO means "more"; the alternative is a dedicated Recipe entry
   from Looks (Right at the end of the carousel), which is less discoverable.
4. **Apply goes back to shooting.** Is that right for *Save and apply* too, or should saving stay in Studio and only OK on a look leave?
5. **Keep blends editable after saving?** Today a saved copy is flattened. Storing "start from", B and the share (archive v2) lets
   a saved Mix keep its slider. It costs a format migration across C and JS.
6. **Profiles: apply without switching.** "Choose a look for Colour Profile 3" switches the camera to CP3, since that is the proven
   `pm_select` + `prof_write` path. Writing another profile's cells without switching is unverified. Is switching acceptable?
7. **Favourites on Up/Down.** Keep "Up = favourite, Down = next favourite", or drop the jump and use Down for nothing?
8. **Disabled effects.** Show Halation and Glow greyed out on every recipe (as designed), or hide them until a firmware path exists?
   Should Caduceus cards carry OMKit's Film Look so that the effects have somewhere to work?
9. **Library size.** Is 8 colour and 8 mono copies enough? A larger archive is a format change (MIGRATION.md step 9).
10. **Capture other profiles.** Capture is offered only for the profile in use. Should it read Colour Profile 1–3 regardless? This needs
    a `prof_read` check on other profiles' cells.
11. **Stock modes key.** Keep MENU from Looks opening the camera's Picture Mode screen? Or should MENU there leave to shooting, with stock modes
    reached only from Profiles → Natural, Vivid, ART...?
12. **Names.** Keep the twelve-cell character wheel, or offer a short list of suggested names first (the look's name plus a number,
    "Warm", "Cool", "Night", ...)?
