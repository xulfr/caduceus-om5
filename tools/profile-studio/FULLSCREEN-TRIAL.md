# Full-screen Studio: camera trial (patch 0013)

**Not camera-tested.** This card fixes the full-screen garbage seen on 2026-12-06 (CADCOLOR 0.6, core API 32). It
contains only card files. Nothing is flashed, and the loader is unchanged.

## What changed

Only `CORE.BIN` (patch 0013). The five modules are byte-identical to the 0.6 trial.

- The strip's drawing now starts as the camera's own full-screen C3D kind 7, not as the Color Creator's small layer
  stretched over the screen.
- That gives it a 720 x 480 surface, kind 7's display plane and its own renderer.
- The geometry-row swap that caused the garbage is removed.

Diagnosis: `research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md`.

## Install

1. Back up the card's current `OMKIT` folder (the working compact setup) as `OMKIT-compact`.
2. Copy this ZIP's `OMKIT` folder to the card root, replacing the old one.
3. Check the hashes against `SHA256SUMS.txt` if you can.

`OMKIT.INI` has `[CADCOLOR] fullscreen = on`. `OMKIT/CADCOLOR/STUDIO.BIN` is present, so INFO opens Studio.

## Test (one pass, about two minutes)

1. Start the camera with the card in it. Open the Picture Mode strip and go to Color Profile 1.
2. Press **INFO**. Expected: Studio covers the whole LCD, with its own dark background.
   - No font-table band.
   - No noise.
   - Ideally no native C3 / "Color Vivid" column. See step 5 if it is still there.
3. Move with the arrows and dials, and open an editor page with INFO. The screen should redraw cleanly at each step.
4. Press **MENU** until you're back on the stock strip. Expected: the stock strip and live view, with no leftover layer.
   Then open the native Color Creator (the colour wheel) once. It must draw normally.
5. Repeat steps 2 to 4 once with the EVF. HDMI is optional.
6. Send back `OMKIT/CORE.LOG`, and a photo of the screen at step 2 if anything is wrong.

### Lines to look for in CORE.LOG

| Line | Meaning |
|---|---|
| `profiles: full-screen renderer hook at 60ccfaa7` | The second renderer hook was checked. A following `no full-screen renderer hook` or `no full-screen drawings` line means full screen is refused: Studio frames are then not shown (`frame not shown ... code -4`), and nothing is stretched. |
| `ui: full screen: the strip's C3D drawing starts as kind 7` | The kind tables were swapped at INFO. |
| `ui: full screen started: kind 7, C3D id 8, EGL surface 720x480 (renderer 720x480), plane row ...` | The key line: the kind, the surface and the display plane actually used. On the LCD, expect `out 720x480 at 0,0`. |
| `ui: full screen: no kind-7 frame of ours was drawn` | The drawing didn't reach our renderer hook. Report it. |
| `ui: full screen over: kind tables back` | After MENU: the tables were restored after the kind-7 drawing ended. |
| `ui: the screen's widgets hidden (... visible 1 ... visible 1)` and `... showed its widgets again ... hidden again` | Step 4 of the fix: which widgets were found and hidden, and whether the screen showed them again. `window ... is not as on this firmware` means the column could not be hidden. |

## Roll back

- **Compact shelf (the working state on 2026-12-06):**
  - Delete `OMKIT/CADCOLOR/STUDIO.BIN`.
  - Set `[CADCOLOR] fullscreen = off` in `OMKIT.INI`.

  The 256 x 256 shelf doesn't use the new code path.
- **Exactly the earlier card:** delete this `OMKIT` folder and rename `OMKIT-compact` back to `OMKIT`. The earlier
  0.6 `CORE.BIN` is SHA-256 `9348a1fffaec33253531bc59d3f932851bd31e92b6c96254e769292c2d9107d9` (136,576 bytes).
- **Without OMKit:** remove the `OMKIT` folder. The camera then runs stock.

If the camera freezes or restarts at INFO, take the battery out, roll back as above, and send `CORE.LOG`, if it was
written.
