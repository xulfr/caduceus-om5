# Studio redesign: camera trial (patches 0001–0018; CADCOLOR redesign steps 1–11)

**Camera-tested by the owner: the redesign up to step 9 (the redesign-9 card), with two restarts in its CORE.LOG still
being diagnosed. Not yet camera-tested: steps 10 and 11 (this card), and patches 0016, 0017 and 0018 have no dedicated
camera result.** For the OM-5 Mark II (E148), firmware 1.1, with OMKit's loader already installed. The ZIP holds only
card files. Nothing is flashed, and the loader is unchanged.

## What this card is

- **Core.** As the redesign-9 card (the 0017 fix core plus patch 0018). CORE.BIN is byte for byte the same.
- **Since the redesign-9 card: your notes (step 10).**
  - **Your recipes and Looks.** The library has two sections. YOUR RECIPES starts with **+ New recipe**, then the
    recipes you saved (favourites first, with a star). LOOKS holds the built-in looks such as Portra 400. A look is a
    starting point: OK applies it as it is, and Right opens a *new recipe* started from it (the header says "New
    recipe" and "From the look Portra 400"). Saving it puts it under YOUR RECIPES.
  - **New recipe from scratch.** OK on + New recipe opens a workspace with neutral settings.
  - **No Colour Profile question.** Studio applies to one working profile per kind: Colour Profile 2 and Monochrome
    Profile 2, unless you choose another in INFO → More → Profile slots. From Natural or another picture mode, OK
    switches the camera to that profile and applies, without asking. To change look, open Studio and OK on another.
    Colour Profile 1 is never chosen for you: it is the profile the camera's reset restores.
  - **The picture first.** Choosing a tool shows its picture on the right, with the values in shorthand below it
    (for Colour, lines such as `Red H-1 S+4 L-2`). Moving right into the tool names each control.
  - **Colour as bands.** In the Colour tool: a row per colour, each a band of what that setting does to it, and a
    marker at the recipe's value; tabs for Hue, Saturation and Lightness. Up/Down choose the colour, the **rear dial**
    the tab, the **front dial** moves the marker. Left still goes back to the tools, as in every other tool.
  - **New pictures:** a smoother, filled tone curve with its points; the one you are adjusting is gold, with a gold
    bar under the part of the curve it moves. The channel mix shows six colours before and after. The CAMERA/RECIPE
    swatches (drawn white on your camera) are gone.
  - **Colour wheel overview (step 11).** Choosing the Colour tool shows a wheel: a small dot where the camera puts each
    colour and a line to the large dot where the recipe moves it (round the wheel for hue, outwards for saturation).
    Lightness is in the lines below it.
  - **Split tone as grading wheels (step 11).** Three wheels, shadows, midtones and highlights, with a dot at the
    band's colour, further out the stronger it is; the band you are adjusting is ringed in gold. The tinted grey ramp
    under them shows the result.
  - **White balance as sliders (step 11).** Moving into White balance shows Temperature (cooler – warmer) on the front
    dial and Tint (magenta – green) on the rear, both at once; INFO resets both. The grid stays on the tool list.
  - **Where you started (step 11).** A faint marker shows the value the recipe opened with: on each colour band, on
    the grading wheels, and as a thin line under the tone curve.
- **Still from the redesign-9 card:** the recipe archive (`STUDY2A/B.DAT`, `MONO2A/B.DAT`, 100 per kind), blends that
  reopen as blends, the folding workspace, and the mono workspace.

## The design, in short

- **Library.** YOUR RECIPES (+ New recipe first), LOOKS, then Picture modes. The right side summarises the highlighted
  recipe. OK applies it and goes back to shooting; Right opens it in the workspace; INFO opens **More**.
- **Workspace.** The tool list on the left, the tool's picture and shorthand on the right. Right enters the tool; Left
  goes back. The header says what OK will do:
  - **Apply**: unchanged, or the card is read only;
  - **Save and apply**: your recipe, changed; it is saved in place;
  - **Save new and apply**: a look or a new recipe, changed; it is saved as a new recipe named from its base, for
    example `Portra 01`.
- **One OK** writes the profile, saves the recipe and goes back to shooting. Nothing is asked after Studio closes.
- **If the save fails** (card busy or read only), the profile is still applied and your changes are kept: the next
  visit opens the workspace on them with **Applied, not saved**.
- **Leaving with changes:** Left or MENU asks **Keep these changes?** (Save and apply, Discard, Keep editing). A
  half-press or the screen's timeout keeps the changes for the next visit.
- **Sheets.** MENU or Left closes a sheet and does nothing else. More in the library: favourites, Duplicate, Profile
  slots, and for your recipes Rename and Delete. More in the workspace: Save as new, Discard changes, Rename.

## Files

Built from this branch with OMKit `cc55893` plus patches 0001–0018 (`omkit/expected.json`), and packed with
`tools/profile-studio/pack-card.py`. The ZIP is not committed; the owner gets it from the session.

| File | SHA-256 | Bytes |
|---|---|---|
| `caduceus-studio-redesign-11.zip` | in the session report (not in the ZIP's own copy) | |
| `OMKIT/CORE.BIN` | `28982e21cfb75e80e0f652bc1cd524e774d63165b5ac98633fa2566fdd214e97` | 140,416 |
| `OMKIT/MODULES/CADCOLOR.OMM` | `81809590f1ed0c3f295c58882f4cb087004ec154f297a84b5427651a7a175ed9` | 87,256 |

The previous card was `caduceus-studio-redesign-10.zip` (`bb3a2c35…b7a7`). Only CADCOLOR.OMM differs from it: the
drawing uses less of the camera task's stack (see A below), and Profile slots' HOME mark no longer overlaps the
longer names. The archive files are the same format as redesign-9 and -10.

**A debug variant, `caduceus-studio-redesign-11-debug.zip`, is the one to use this round.** It is the same card with
the debug core (`a799a646…8613`, the same core sources) and `log_level = debug`. If the camera restarts, its next start
writes an `NMI record` line with where it stopped.

## Install (fresh card folder)

1. Copy the card's `OMKIT` folder to your computer as `OMKIT-before`. This is your rollback, and it also keeps each
   module's settings.
2. Delete `OMKIT` from the card. Copy this ZIP's `OMKIT` folder to the card root. Check `SHA256SUMS.txt` if you can.
3. Copy `STUDY2A/B.DAT` and `MONO2A/B.DAT` from `OMKIT-before/CADCOLOR` back into `OMKIT/CADCOLOR` to keep the
   recipes you saved with the redesign-9 card. Older `STUDYA/B.DAT` and `MONOA/B.DAT` are not read.

## Controls

| Where | Up / Down, dials | Right | Left | OK | INFO | MENU |
|---|---|---|---|---|---|---|
| Library | Up/Down and the front dial step through the list; the rear dial jumps a section | Workspace (on a look: a new recipe from it) | — | Apply to the working profile, then shooting. On + New recipe: a neutral workspace. On Picture modes: the camera's screen | More | Stock modes (the camera's screen) |
| Workspace, tool list | Up/Down choose a tool; a dial enters the tool and changes its first control (Colour: enters only) | Into the tool (the list folds away) | Leave (asks if changed) | Apply / Save and apply / Save new and apply | More | Leave (asks if changed) |
| Workspace, in a tool | Up/Down choose a control; the front dial changes the value; on paired rows the rear dial changes the second value | — | Back to the tools | Back to the tools | Reset this control | Back to the tools |
| Workspace, in White balance | The front dial: Temperature (amber – blue); the rear dial: Tint (green – magenta); Up/Down do nothing | — | Back to the tools | Back to the tools | Reset both | Back to the tools |
| Workspace, in Colour | Up/Down choose the colour; the rear dial the tab (Hue, Saturation, Lightness); the front dial moves the marker | — | Back to the tools | Back to the tools | Reset this colour's value on this tab | Back to the tools |
| A sheet | Up/Down or a dial choose | — | Close | Do it | — | Close |
| Name | Left/Right position; dials or Up/Down character | | | Save | | Back |

Only these write profile settings: OK in the library, OK in the workspace, and Save and apply on **Keep these
changes?**. Browsing, editing, every sheet and the name page write nothing to the camera. Sheets and the
name page write only the card.

## Camera pass (about fifteen minutes)

Note the `SHA256SUMS.txt` you installed, LCD or EVF, and what you see at each step. Photograph the screen when
something looks wrong. If the camera restarts, note what you pressed just before, and send `CORE.LOG`.

**A. Restarts.** Your redesign-9 and redesign-10 logs each had two kinds of restart: one a few seconds after start-up
with nothing pressed (seen before the redesign too, runs `74EC2D51`, `DE84EC2E`), and one while Studio was up after
opening it from the control panel. Redesign-10 drew with about twice the stack of redesign-8; redesign-11 draws with
less than redesign-8 did. That is a guess at the second kind, not a finding: the debug card's log will say.
1. Cycle the Colour Profiles on the Picture Mode strip a few times, then INFO. Repeat five times. Expected: Studio
   opens every time, no restart.
2. Open SCP → Picture Mode, then leave it with no input for 35 s. Expected: back to shooting.
3. Half-press while Studio is up. Expected: shooting, no restart.
4. Photos (your redesign-10 log: a restart taking a photo just after Pro 400H was applied to CP2). With Kodachrome64
   on CP2, take five photos. Then apply Pro 400H and take five more. Note which restarts. Pro 400H differs from
   Kodachrome64 by hue shifts, a white balance shift (A-2, the 19 values written instead of 17) and Sharpness -1, so
   if only Pro 400H restarts, also try a recipe with hue shifts and no white balance shift.
With the debug card, a restart is recorded on the next start: switch the camera off and on after one, and send
`CORE.LOG` with a note of what you pressed.

**B. The library.**

4. On CP2, open SCP → Picture Mode. Expected: YOUR RECIPES with **+ New recipe** first and your saved recipes (if you
   copied the `.DAT` files back), then LOOKS. Starred recipes show a star.
5. Highlight a look and press OK. Expected: back to shooting within about half a second, CP2's own settings show the
   look's values.
6. Switch to Natural, open Studio, OK on a look. Expected: no question; the camera is on Colour Profile 2 with the
   look. Do the same from a Monochrome Profile with a mono look: Monochrome Profile 2.

**C. The workspace.**

7. Highlight Portra 400 (or any look): the hint says › New from it. Press Right. Expected: header **New recipe**, "From the look Portra 400". Step through the
   tools with Up/Down. Expected: each tool shows a picture on the right with short values below it.
8. On Colour, press Right. Expected: twelve colour rows with bands, the Hue tab underlined. Up/Down move between
   colours; the front dial moves the marker and the value; the rear dial switches to Saturation and Lightness. INFO
   resets the value under the marker. Left goes back to the tools.
9. On Tone curve, Right, then Up/Down. Expected: the point that control moves is gold with a gold bar under its part of
   the curve; Contrast makes the whole curve gold. Change Shadows: a thin line stays where the curve started. On Split
   tone, Right: the wheel of the band you are on is ringed gold, and the front dial moves its dot round the wheel.
   Back on the tool list, Colour shows the wheel with a line from each small dot to its large dot. On White balance,
   Right: turn the front dial (Temperature) and the rear (Tint); check the camera's own WB fine-tune matches after OK.
10. Press OK. Expected: **Save new and apply**: back to shooting, CP2 changed, and the next visit lists the new recipe
    under YOUR RECIPES.
11. OK on **+ New recipe**. Expected: a workspace with neutral settings. Change something and press OK.
12. Right on one of your recipes, change one value, OK. Expected: **Save and apply**, in place.
13. Change something, half-press, open Studio again. Expected: the workspace with your change.

**D. Sheets, slots and monochrome.**

14. INFO on one of your recipes. Expected: More with favourites, Duplicate, Profile slots, Rename and Delete. Delete
    opens on Keep.
15. INFO → Profile slots, make Colour Profile 3 home. OK on a look. Expected: applied to CP3 now. Make CP2 home again.
16. On a Monochrome Profile, Right on a mono recipe, Tone curve. Expected: the curve on the right while choosing,
    larger with its controls once you press Right.
17. Look at the upper right of every Studio page. Expected: no "Color · Vivid" hints.
18. Send back `OMKIT/LOG/CORE.LOG`, the `.DAT` files from `OMKIT/CADCOLOR`, your notes and photos.

### Lines to look for in CORE.LOG

| Line | Meaning |
|---|---|
| `color profile N: recipe NAME saved and applied` | OK in the workspace wrote the draft to profile N |
| `studio: applied, not saved (...)` | The profile was written but the save was refused; the draft was kept |
| `pm: keys dropped while a full screen comes down` | 0017 at work |
| `full screen over … N ms after the end` | 0016: Studio came down before the screen closed |
| `profiles: CADCOLOR chose the picture mode: colour N` | OK from a picture mode switched the camera to Colour Profile N |
| `control panel entry: colour library (visit N)` / `mono library` | Studio opened from the control panel |
| `ui: full screen: the screen's dial hints may show over it (hook N)` | 0018 could not install: the hints may still show (send the log) |

## Still open: opening Picture Mode before Caduceus has started

If you open SCP → Picture Mode before Caduceus has started, Caduceus never opens until the camera is switched off and
on. Nothing is logged after `ready` in that run, not even the power-off.

To help find it, use the debug card from the 0017 trial (`caduceus-studio-0017-debug.zip`). It has the same core with
debug logging; its older CADCOLOR does not matter for this. Then:
1. Reproduce the problem once.
2. Switch the camera off and on.
3. Send `CORE.LOG`.

Use the debug card only for this, then go back to this card.

## Roll back

- **Exactly the earlier card:** delete `OMKIT`, then copy `OMKIT-before` back as `OMKIT`.
- **The redesign-9 CADCOLOR, keeping this core:** copy `OMKIT-before/MODULES/CADCOLOR.OMM` over the card's own. It reads
  the same `STUDY2A/B.DAT` and `MONO2A/B.DAT`; unless you chose a profile in Profile slots, it asks again which Colour Profile to apply to from Natural.
- **Without 0018 only:** copy `OMKIT-before/CORE.BIN` over the card's own (the hints may show again).
- **Camera's screen behind the cell, Studio still on INFO:** `[CADCOLOR] scp = off` in `OMKIT.INI`.
- **Compact shelf without full screen:** delete `OMKIT/CADCOLOR/STUDIO.BIN` and set `[CADCOLOR] fullscreen = off`.
- **Without OMKit:** remove the `OMKIT` folder; the camera then runs stock.

If the camera freezes or restarts, take the battery out, roll back as above, and send `CORE.LOG` if it was written.

## Not in this trial (after redesign step 10)

- **Effects and processing.** Bloom, halation, clarity, colour grain and colour shading on Colour Profiles: no processing
  path yet, so their rows say why they are off.
- **No screen timeout while Studio is up** (FW-8): the camera's 30 s timeout still closes Studio; the draft is kept.
