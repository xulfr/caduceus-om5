# Studio from the control panel: camera trial (patches 0014, 0015; CADCOLOR 0.7)

**Not camera-tested.** OM-5 Mark II (E148), firmware 1.1, with OMKit's loader already installed. This ZIP holds only
card files. Nothing is flashed, and the loader is unchanged.

**SCP → Picture Mode** now opens Caduceus Studio full screen, from any picture mode. **MENU** in Studio is
**Stock modes**: the camera's own Picture Mode screen and strip.

## What changed since the 0013 trial

- **Direct entry (patch 0014, core API 33).** The control panel's Picture Mode cell opens Studio once the camera has
  built its screen:
  - on a Color Profile: its colour library;
  - on a Monochrome Profile: its mono recipes;
  - on any other mode (Natural, an ART mode, ...): the colour library, with OK asking which Color Profile to use.
- **No camera controls over Studio (0014).** While Studio is up, the screen's column, strip and title are left out of
  its panel updates. The 0013 widget hiding is gone; it hid nothing on the camera.
- **Reliable exit (0014).**
  - OK applies and goes back to shooting: Studio comes down, the camera redraws its screen, and the screen's own
    timeout then closes it about 0.3 s later.
  - MENU gives the camera's own screen, which stays usable until it closes.
  - A half-press leaves as before.
- **Picture mode chosen inside Studio (patch 0015, core API 34).** On Natural or another non-profile mode, OK →
  **Apply to** → Colour Profile 1, 2 or 3. The camera switches to that profile the way the strip's own OK does, and
  the recipe is written to it, in one press.
- **Library actions (CADCOLOR 0.7).** INFO on any library entry opens **Actions**:
  - **Edit (replace)** a saved copy in place: its name, place and favourite stay. A profile using it keeps its
    applied settings until you apply it again.
  - **Edit as new copy**.
  - **Mix with...**: choose recipe B, set B's share from 0 to 100 %, inspect the result in the editor, then name and
    save it as a new copy.
  - **New neutral recipe**.
  - **Capture Colour Profile n**: that profile's camera settings and Caduceus settings, as a draft.
  - **Rename** and **Delete**, for saved copies.
- **Midtone tint page** in the colour editor, between the shadow and highlight tints.

`[CADCOLOR] scp = off` in `OMKIT.INI` keeps the camera's own screen behind the cell. INFO on the strip still opens
Studio either way.

## Files

Built from this branch with OMKit `cc55893` plus patches 0001–0015 (`omkit/expected.json`), packed with
`tools/profile-studio/pack-card.py`. The ZIP is not committed; the owner gets it from the session.

| File | SHA-256 | Bytes |
|---|---|---|
| `caduceus-studio-fullscreen-0014-0015.zip` | `868b1c05f74a88f6f202226461ffa0830a7c96eda23af0b83b2f43218b6c4a6f` | 144,886 |
| `OMKIT/CORE.BIN` | `f528bca454b7eb9c3cdeb021f7252152ea1e36ad66c35f0c0602c122b3bed290` | 139,840 |
| `OMKIT/MODULES/CADCOLOR.OMM` | `316353571cefa7fdb40268b700e7bddd03820de4f1e495e0736e685aca2fbe81` | 57,488 |
| `OMKIT/CADCOLOR/STUDIO.BIN` | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` | 832 |

## Install (fresh card folder)

1. Copy the card's `OMKIT` folder to your computer as `OMKIT-before` (rollback; it also keeps your copies
   `STUDYA/B.DAT`, `MONOA/B.DAT` and each module's settings).
2. Delete `OMKIT` from the card. Copy this ZIP's `OMKIT` folder to the card root. Check `SHA256SUMS.txt` if you can.
3. To keep your saved copies, copy those four `.DAT` files from `OMKIT-before/CADCOLOR` back into `OMKIT/CADCOLOR`.

## Controls

| Screen | Browse or adjust | OK | MENU |
|---|---|---|---|
| Library | Dials or Left/Right browse. Up: favourite. Down: next favourite. INFO: Actions. | Applies, then shooting. On a non-profile mode: **Apply to**. | Stock modes (the camera's screen) |
| Apply to | Up/Down or a dial: Colour Profile 1–3 | Switches the camera to it, applies, then shooting | Back to the library |
| Actions | Up/Down or a dial | Opens the action. Delete asks again. | Back |
| Mix: choose B | Dials or Left/Right | Next: B's share | Actions |
| Mix: B's share | Left/Right ±10 %, dials ±1 %, INFO 50 % | Opens the result in the editor | Choose B |
| Colour editor | Up/Down page, Left/Right channel, dials value, INFO reset | Edit (replace): saves. Otherwise: the name page. | Discards |
| Name | Left/Right position, dials or Up/Down character | Saves the copy | Editor |

Only these write profile settings: OK in the library, OK on Apply to, and OK on Capture (which only reads).
Browsing, the editor and every library action write nothing to the camera; library actions write only the card.

## Camera pass (about ten minutes)

Note the model, firmware, `SHA256SUMS.txt`, LCD or EVF, and what you see at each step. Photograph the screen when
something looks wrong.

1. **Natural entry.** Start on Natural. Press SCP → Picture Mode. Expected:
   - Studio covers the screen: no C3 / Color Vivid column, no strip, no title, no garbage;
   - the header reads `NO PROFILE`.
2. **Stock modes.** Press MENU. Expected: the camera's own Picture Mode screen, identical to stock, with the strip
   moving normally. MENU again leaves it.
3. **Apply to.** SCP → Picture Mode, browse to a look, OK. Expected: the **Apply to** page. Choose Colour Profile 2
   and press OK. Expected:
   - back to shooting within about half a second;
   - the camera's mode indicator shows Color Profile 2;
   - its own settings (Sharpness, Contrast, saturations) show the look's values.
4. **Profile entry and exit.** SCP → Picture Mode again: Studio opens on COLOUR 2 with the look marked applied. OK on
   another look returns to shooting. Repeat once with a half-press, and once leaving the screen to time out.
5. **Monochrome.** Switch to a Monochrome Profile on the camera's strip, then SCP → Picture Mode: the mono library
   (header `MONO n`). Apply one recipe and check that the camera's own Monochrome Profile settings match.
6. **EVF.** Repeat steps 1 and 2 looking through the EVF, and switch between LCD and EVF once while Studio is up.
   Note whether the picture is cropped. Note it again if you switch back after MENU.
7. **Actions.** INFO on a saved copy → Edit (replace): change one hue, OK. The copy keeps its name and favourite.
   Then:
   - INFO → New neutral recipe; save it.
   - INFO → Mix with...: choose B, set 30 %, OK, check a page or two of the editor, save as `Mix 01`.
   - INFO → Capture Colour Profile n (on a profile): its values must match that profile's own screens.
   - Power-cycle; everything saved must still be there.
8. **Midtone tint.** In the colour editor, set a midtone tint (page between Shadow and Highlight tint) and apply it.
   Take a JPEG of a neutral grey subject with and without it.
9. **Other cells.** In the control panel open another cell (for example the one next to Picture Mode). It must behave
   exactly as stock.
10. Send back `OMKIT/CORE.LOG` and the notes.

### Lines to look for in CORE.LOG

| Line | Meaning |
|---|---|
| `pm: entry N from the control panel (item 111, M ms): a module's visit` | The cell's entry reached Studio (N counts entries). `the camera's screen`: nobody took it. |
| `control panel entry: colour library (visit N)` / `mono library` | Studio opened. `Studio not opened, the camera's screen` means a fallback. |
| `ui: full screen: the screen's own controls left out (panel ...)` | The camera's controls were removed from the panel. |
| `ui: full screen started: kind 7 ... out 720x480 at 0,0` | The full-screen surface and output in use (EVF may differ). |
| `ui: full screen restarted (N)` | The drawing restarted while up (an LCD/EVF switch, for example). |
| `ui: full screen over: kind tables back (...)` | Studio came down cleanly. |
| `profiles: CADCOLOR chose the picture mode: colour N` | Apply to switched the camera to Colour Profile N. |

## Roll back

- **Camera's screen behind the cell, Studio still on INFO:** `[CADCOLOR] scp = off` in `OMKIT.INI`.
- **Compact shelf without full screen:** delete `OMKIT/CADCOLOR/STUDIO.BIN` and set `[CADCOLOR] fullscreen = off`.
- **Exactly the earlier card:** delete `OMKIT` and copy `OMKIT-before` back as `OMKIT`.
- **Without OMKit:** remove the `OMKIT` folder; the camera then runs stock.

If the camera freezes or restarts, take the battery out, roll back as above, and send `CORE.LOG` if it was written.

## Not in this trial

- Bloom and halation on Color Profiles: the optics layer runs only for the film look's stills. The Color Profile route
  (job key 11) needs its own core change and camera bisection, so no control is shown.
- Clarity, colour grain and colour shading: no processing path yet, so no control.
- Mixing monochrome recipes: their filter and toning are discrete.
- Blending two named stock modes (for example Natural and Vivid): this needs measured stock renderings first.
- Selecting an ART or stock mode from inside Studio: Stock modes (MENU) covers them.
