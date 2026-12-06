# Studio redesign: camera trial (patches 0001–0018; CADCOLOR redesign steps 1–8)

**Nothing on this card is camera-tested yet: not the redesign, and not patches 0016, 0017 and 0018.** For the OM-5 Mark II
(E148), firmware 1.1, with OMKit's loader already installed. The ZIP holds only card files. Nothing is flashed, and the
loader is unchanged.

## What this card is

- **Core.** The 0017 fix card's core plus patch 0018: the camera's "Color · Vivid" hints at the upper right are left
  out while Studio is up (your photo of the redesign-4 card). The 0016/0017 re-test below still applies.
- **The Studio redesign, steps 1–8.** This answers the first camera test: it was unclear whether you were choosing,
  editing or creating a recipe, the colour controls were several presses deep, and every screen carried a block of key
  legends. Design: [spec](design/STUDIO-UX-SPEC.md), [mockups](design/mockups.html), [migration](design/MIGRATION.md).
- **Since the redesign-4 card.**
  - Home profiles and **Profile slots** (step 6).
  - Monochrome recipes in the same library, with their own five-tool workspace (step 7).
  - Detail rows from the effects table (step 8).
  - The workspace layout you asked for: moving right into a tool folds the tool list away and brings the tool's picture
    in at full height, with its controls beside it. Left brings the list back.
- **Saved copies.** The card format of saved copies (`STUDYA/B.DAT`, `MONOA/B.DAT`) is unchanged, so your copies carry
  over.

## The new design, in short

- **Library.** One list with sections: Favourites, Colour, New recipe and Picture modes. The right side summarises the
  highlighted recipe: its colours, its tone and a few plain lines.
  - OK applies the recipe and goes back to shooting.
  - Right (›) opens it in the workspace.
  - INFO opens **More**.
- **Workspace.** While you choose a tool, the page holds the tool list on the left and the tool's values on the right.
  Right (›) enters the tool: the list folds away, and the colour wheel, the white balance grid or the tone curve fills
  the left of the screen, with the controls beside it. Left goes back to the list. The tools are Base,
  Colour, Split tone, White balance, Tone curve, Channel mix and Detail. The header says what OK will do with the
  recipe:
  - **Apply**: unchanged, or the card is read only;
  - **Save and apply**: your recipe, changed; it is saved in place;
  - **Save new and apply**: a built-in or new recipe, changed; it is saved as a new recipe named from its base, for
    example `Portra 01`.
- **One OK.** That one OK writes the profile, saves the recipe and goes back to shooting. Nothing is asked after Studio
  has closed.
- **If the save fails** (card busy, library full, card read only), the profile is still applied and your changes are
  kept. The next time you open Studio, the workspace opens on them with **Applied, not saved**.
- **Leaving with changes.**
  - Left or MENU asks **Keep these changes?**, with the choices Save and apply, Discard and Keep editing.
  - A half-press or the screen's timeout keeps the changes for the next visit.
- **Sheets.** These replace the Actions page. MENU or Left closes a sheet and does nothing else.
  - **More in the library:** Add to (or Remove from) favourites, Duplicate, and, for your recipes, Rename and Delete.
  - **Delete?** opens with the cursor on Keep. It says when a Colour Profile keeps the deleted recipe's settings.
  - **More in the workspace:** Save as new (the name page; saves without applying), Discard changes, and, for your
    recipes, Rename.

## Files

Built from this branch with OMKit `cc55893` plus patches 0001–0018 (`omkit/expected.json`), and packed with
`tools/profile-studio/pack-card.py`. The ZIP is not committed; the owner gets it from the session.

| File | SHA-256 | Bytes |
|---|---|---|
| `caduceus-studio-redesign-8.zip` | in the session report (not in the ZIP's own copy) | |
| `OMKIT/CORE.BIN` | `28982e21cfb75e80e0f652bc1cd524e774d63165b5ac98633fa2566fdd214e97` | 140,416 |
| `OMKIT/MODULES/CADCOLOR.OMM` | `e59fb9cb236f863c0f6cd888ad575ea560595b0c78a3b9e7e7915321434e61fa` | 76,480 |
| `OMKIT/CADCOLOR/STUDIO.BIN` | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` | 832 |

The previous card was `caduceus-studio-redesign-4.zip` (`19222f9f…1b4c`). CORE.BIN (patch 0018) and CADCOLOR.OMM differ
from it; STUDIO.BIN and the other modules are the same.

## Install (fresh card folder)

1. Copy the card's `OMKIT` folder to your computer as `OMKIT-before`. This is your rollback, and it also keeps your
   copies (`STUDYA/B.DAT`, `MONOA/B.DAT`) and each module's settings.
2. Delete `OMKIT` from the card. Copy this ZIP's `OMKIT` folder to the card root. Check `SHA256SUMS.txt` if you can.
3. To keep your saved copies, copy those four `.DAT` files from `OMKIT-before/CADCOLOR` back into `OMKIT/CADCOLOR`.

## Controls

| Where | Up / Down, dials | Right | Left | OK | INFO | MENU |
|---|---|---|---|---|---|---|
| Library | Up/Down and the front dial step through the list; the rear dial jumps a section | Workspace | — | Apply, then shooting. On New recipe: a neutral workspace. On Picture modes: the camera's screen. On Natural: **Apply to** | More | Stock modes (the camera's screen) |
| Workspace, tool list | Up/Down choose a tool; a dial enters the tool and changes its first control | Into the tool (the list folds away) | Leave (asks if changed) | Apply / Save and apply / Save new and apply | More | Leave (asks if changed) |
| Workspace, in a tool | Up/Down choose a control; the front dial changes the value; on paired rows the rear dial changes the second value | — | Back to the tools | Back to the tools | Reset this control | Back to the tools |
| A sheet | Up/Down or a dial choose | — | Close | Do it | — | Close |
| Apply to | Up/Down or a dial: Colour Profile 1–3 | — | — | Switch the camera to that profile, apply (and save a changed draft), then shooting | — | Back to the library or the draft |
| Name | Left/Right position; dials or Up/Down character | | | Save | | Back |

Only these write profile settings: OK in the library, OK in the workspace, Save and apply on **Keep these changes?**,
and OK on **Apply to**. Browsing, editing, every sheet and the name page write nothing to the camera. Sheets and the
name page write only the card.

## Camera pass (about fifteen minutes)

Note the `SHA256SUMS.txt` you installed, LCD or EVF, and what you see at each step. Photograph the screen when
something looks wrong.

**A. The 0016/0017 re-test.** This is unchanged from the fix card; do it first.
1. Open SCP → Picture Mode, then leave it with no input for 35 s. Expected: back to shooting, and the camera keeps
   responding.
2. On CP1, open SCP → Picture Mode. Press MENU, then right at once, several times. Do the reverse from CP2. Expected: no
   restart. The first press may do nothing.
3. On CP2, open Studio, OK on a recipe, then go straight across to CP1 and back. Expected: no restart.
4. Half-press while Studio is up. Expected: shooting, no restart.

**B. The library.**

5. On CP1, open SCP → Picture Mode. Expected: the list, with the applied recipe marked and its summary on the right.
   Step through it with Up/Down, then jump sections with the rear dial. Up from the top wraps to Picture modes.
6. Highlight a different recipe and press OK. Expected: back to shooting within about half a second, and the camera's
   own CP1 settings show the recipe's values.

**C. The workspace.**

7. Open Studio. Highlight a built-in recipe and press Right. Expected: the header says `Built-in: saves as a new
   recipe` and the hint says OK Apply. Then:
   - Down to Colour, then turn the front dial. Expected: you are in Colour, and the dial changes the colour sector.
   - Down twice to Saturation and change it. Expected: the hint now says **Save new and apply**.
8. Press Left, then Left again. Expected: **Keep these changes?** Choose Keep editing. Then press OK. Expected: back to
   shooting, CP1 changed, and a new recipe `<Base> 01` in the library next time.
9. Open Studio, press Right on that new recipe, change one value, and press OK. Expected: **Save and apply**, saved in
   place with the same name and place.
10. Open Studio, Right on any recipe, change one value, then half-press. Open Studio again. Expected: the workspace
    with your change, on the same tool.
11. Press INFO, then Discard changes, then MENU. Expected: the library, with nothing written.
12. Optional: lock the card or fill the library (8 copies), then change a recipe and press OK. Expected: applied, and
    the next visit opens the workspace with **Applied, not saved**.

**D. Sheets and Apply to.**

13. In the library, press INFO on one of your recipes. Expected: More with favourites, Duplicate, Rename and Delete.
    Choose Delete. Expected: the question opens on Keep. Keep it.
14. On Natural, open SCP → Picture Mode. Right on a recipe, change a value, and press OK. Expected, with no home Colour
    Profile yet: **Apply to**, showing `Changed, not yet saved`. MENU returns to the draft. OK again, choose Colour
    Profile 2, then OK. Expected: the camera is on CP2 with the change, and the new recipe is in the library. With a
    home Colour Profile, the library line says `Applies to Colour Profile n (home)` and OK applies there without asking.

**E. Monochrome and the rest.**

15. Switch to a Monochrome Profile, then SCP → Picture Mode. Expected: the mono recipes in the library. Apply one, and
    check that the camera's own Monochrome Profile settings match. Right on a mono recipe opens its workspace (Base,
    Filter, Toning, Tone curve, Detail); Right on Tone curve brings the curve in.
16. Repeat step 5 through the EVF.

**F. Since the redesign-4 card.**

17. On every Studio page (library, workspace, a sheet), look at the upper right. Expected: no "Color · Vivid" hints and
    no other camera control over Studio. If anything of the camera's still shows, photograph it.
18. In the workspace, Colour tool: press Right. Expected: the tool list goes, the colour wheel is about twice as large on
    the left, and Colour, Hue, Saturation and Lightness are on the right. Left: the tool list is back, with the values
    only. Do the same on White balance and Tone curve.
19. In the library, INFO → **Profile slots**. Expected: the three Colour and three Monochrome Profiles, what each holds,
    and HOME on one of each kind. OK on another one makes it home.
20. Send back `OMKIT/LOG/CORE.LOG` and your notes.

### Lines to look for in CORE.LOG

| Line | Meaning |
|---|---|
| `color profile N: recipe NAME saved and applied` | OK in the workspace wrote the draft to profile N |
| `studio: applied, not saved (...)` | The profile was written but the save was refused; the draft was kept |
| `pm: keys dropped while a full screen comes down` | 0017 at work |
| `full screen over … N ms after the end` | 0016: Studio came down before the screen closed |
| `profiles: CADCOLOR chose the picture mode: colour N` | Apply to switched the camera to Colour Profile N |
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
- **Only the redesign, keeping 0016/0017:** copy `OMKIT-before/MODULES/CADCOLOR.OMM` over the card's own.
- **Without 0018 only:** copy `OMKIT-before/CORE.BIN` over the card's own (the hints may show again).
- **Camera's screen behind the cell, Studio still on INFO:** `[CADCOLOR] scp = off` in `OMKIT.INI`.
- **Compact shelf without full screen:** delete `OMKIT/CADCOLOR/STUDIO.BIN` and set `[CADCOLOR] fullscreen = off`.
- **Without OMKit:** remove the `OMKIT` folder; the camera then runs stock.

If the camera freezes or restarts, take the battery out, roll back as above, and send `CORE.LOG` if it was written.

## Not in this trial (redesign step 9 and beyond)

- **Archive v2** (step 9). Until then, 8 copies at most.
- **Effects and processing.** Bloom, halation, clarity, colour grain and colour shading on Colour Profiles: no processing
  path yet, so their rows say why they are off.
- **No screen timeout while Studio is up** (FW-8): the camera's 30 s timeout still closes Studio; the draft is kept.
