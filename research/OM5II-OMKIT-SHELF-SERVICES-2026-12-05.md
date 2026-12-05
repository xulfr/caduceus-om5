# The colour-profile shelf on OMKit: what it needs, what OMKit has, what is missing (roadmap phase 6, draft)

Draft, 2026-12-05, written before the shelf branch's own needs list (`tools/shelf/CAMERA-NEEDS.md`, asked for in
[the note for Codex](../docs/CODEX-SHELF-ON-OMKIT.md)) exists. Sources: the shelf guide and `camera.inc` on
`ui/colour-profile-shelf` (`3c90fae`); OMKit's SDK and docs at the pin plus patches 0001..0003 (code). Nothing here is
built or tested. It is meant to be corrected by Codex's list.

## 1. What the shelf needs (from its guide)

| # | Need | Shelf today (legacy adapter) |
|---|---|---|
| N1 | Open on INFO on the Picture Mode screen when a Color Profile slot is focused | legacy `hsl_container` / `pm_act_ptr` hooks |
| N2 | Own the input while open: dial, OK (apply), MENU (cancel, give focus back), half-press (to the shooting task); close on the native timeout and page changes | same |
| N3 | A drawing surface: the GPU surface 256 × 256 under the native OSD (compact layout, y = 0..195) | `gpu_wheel.c` on CPU 1 through `c3d_hook` |
| N4 | The look bank: the validated OM5F records (today `LOOKS.BIN`, P+184 in the state block) | `films.s` loads it |
| N5 | The current Color Profile slot and the look applied to it | shared words `SH_CUR` |
| N6 | Apply: write the highlighted recipe into the slot, then mark it applied | the slot cells through OM's writer |

## 2. What OMKit already has

| OMKit facility | Covers | Notes |
|---|---|---|
| Profile service (`prof_get`, CREATPRF's choice callback) | N5 (which profile) | under settings model A the profile is virtual; CREATPRF owns it |
| File API (`file_open`, `file_read`, `file_list`) and stores | N4 | the bank is a card file; a module reads it at start or on demand |
| CADCOLOR (this repo) | half of N6 | HSL, mix, tints, Black / White are CADCOLOR's settings, so "apply" for those is CADCOLOR changing its own values and republishing |
| The film look service (`look_enable`, `look_list`, `look_set`, `look_name`, `look_art`, `look_edits`) | N1–N3 for a different UI | a picture mode slot shows a module's named entries; the dials step through them; OMKit draws the column and pictures (camera-tested by OMKit). One owner (FILMLOOK on OMKit's own cards) |
| OMKit's GPU editor drawing (`editor.c`, the `c3d` site) | the mechanism of N3 | draws OMKit's own editors; **no module drawing API** |
| Events (`omk_events.h`) | — | only `PICTMODE_CHECK` and a preliminary S1 event |

## 3. Gaps (each an OMKit contribution, written like patches 0001..0003)

| Gap | For | Shape | Size |
|---|---|---|---|
| G1 **Profile value write** | N6 (saturations, contrast, sharpness, tone of a Color Profile) and per-profile white balance (roadmap phase 5) | a core service over the firmware's own setting writer, owner-checked, only for the profile cells and WB ids, run in the task the firmware expects | medium; needs static analysis of the writer and its task (Ghidra or the Atlas workbench) |
| G2 **Key events on the Picture Mode screen** | N1, N2 | **built (2026-12-05, patch 0004, API 24, OM-Emu only):** `OMK_EV_PM_KEY` at the screen's action `0x60ed5c18`, NOTIFY_BEFORE / REPLACE / NOTIFY_AFTER; OK, its release and hold, MENU and release, INFO, four arrows, both dials with steps. Key numbers traced on stock in OM-Emu | medium |
| G3 **Module drawing surface** | N3 | a module-owned GPU surface (rectangle, palette, the four drawing primitives the shelf uses), drawn on CPU 1 the way OMKit's editors are; ownership and teardown by core | large |
| G4 **Screen life events** | N2 (native timeout, page change) | closing is covered by G2's NOTIFY_AFTER (`leave` not 0) for anything the action handles; still open: whether the native timeout goes through the action, and an "opened" event | small |

## 4. Two ways to put the shelf on OMKit

**Option 1: the shelf as designed (modal, its own drawing).** Needs G1–G4. G3 is the largest and the riskiest: it
moves the shelf's GPU drawing into an OMKit service that every module could use.

**Option 2: the shelf's bank through OMKit's existing look UI first.** A Caduceus looks module owns the film look
service: its entries are the bank's records, `look_art` gives each a picture (the shelf's jacket artwork rendered at
build time), and OK / dials are OMKit's camera-tested path. It needs G1 (apply into the Color Profile) and no G2–G4,
but it is not the shelf's own look: the column, not cassettes. A conflict to resolve: a film look keeps the stored
mode Natural with the colour from the ISP owner, while a Color Profile is CREATPRF's; a recipe would have to apply
to a profile, not be a look of its own.

Recommendation (inference, for the owner and Codex): build G1 first in either case ([design](OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md): it rides on a user commit, so it comes with G2 or the look service) (it also unlocks per-profile white
balance and looks), then decide between options with Codex's list. Option 2 is the faster route to something on the
camera; option 1 is the intended product.

## 5. What this means for the shelf branch now

Nothing changes in [the note for Codex](../docs/CODEX-SHELF-ON-OMKIT.md). Its needs list should say for each of N1–N6
whether the above is right, and add what is missing (for example: what "apply" must change besides the six profile
values, and whether the look name must survive a power-off).
