# From CADCOLOR 0.7 Studio to the spec: migration plan

This plan maps [STUDIO-UX-SPEC.md](STUDIO-UX-SPEC.md) onto the current code, as small steps that can each be tested. Each step is one commit. Each step
keeps `omkit/modules/cadcolor/tests/test_studioflow.c` green and adds frames to it. It changes nothing in core, the patches
or `firmware/`, except where a step is marked **FW** (new firmware or core work; those are listed in section 4 and not
designed around).

The files involved:
- `studioui.c` / `studioui.h`: drawing and page state;
- `cadcolor.c`: keys (`studio_edit_key`, `shelf_keys`), actions, archive jobs and apply;
- `editui.c` / `editui.h`: the instrument pages;
- `mono.c` / `mono.h`: the mono library and its own key machine;
- `recipemix.c`: blending;
- `studioarchive.c`: copies;
- `tools/profile-studio/frame-gallery.py`: the gallery.

## 1. What exists today, and what becomes of it

### 1.1 `enum studio_page`

| Today | What it is | Becomes |
|---|---|---|
| `ST_LIBRARY` | the canister, name, "Currently applied" and five hints | **Looks** tab (`ST_LOOKS`): carousel, standing, diagram, two hints. Keys are the same except INFO. |
| `ST_MANAGE` | INFO's action list (Edit (replace), Edit as new copy, Mix with..., Rename, Delete, New neutral, Capture) | **Removed.** Each choice becomes a row: Edit → the Recipe tab itself; Edit as new copy → *Make a copy* / *Save as new*; Mix → *Blend with*; Rename and Delete → recipe actions; New neutral → the **+ New recipe** card and *Start from: Neutral*; Capture → *Start from: Colour n now* and the Profiles sheet. |
| `ST_EDITOR` | the twelve tools cycled by Up/Down (`style.tool`) | **Recipe tab** (`ST_RECIPE`, the list) plus one sub-screen per row (`ST_TOOL` with a fixed `style.tool`). Up/Down no longer cycles tools. |
| `ST_NAME` | twelve character cells | **Name** (kept). Restyled; its keys are unchanged. Up/Down now also step the character (today: dials and Up/Down; unchanged). |
| `ST_CONFIRM` | delete confirmation | a **sheet** (`ST_SHEET`, `SH_DELETE`), with the cursor on *Keep it*. |
| `ST_MIX_PICK` | choose B with the dials | the **Look picker** (`ST_PICK`, purpose `PK_BLEND`). It also serves `PK_BASE` and `PK_OVERWRITE`. |
| `ST_MIX` | B's share, the result in three lines | **Blend** (`ST_BLEND`): three rows and three swatch strips. The share keys are kept (dials ±1, L/R ±10, INFO 50). |
| `ST_DEST` | Apply to: Colour Profile 1–3 | a **sheet** (`SH_APPLY_TO`). Each row now shows what the profile holds (`stepped[k]`, `gone_name[k]`). |
| (none) | | `ST_PROFILES` (tab), `ST_SHEET` (unsaved, delete, not available, library full, overwrite, profile, stock modes) |

### 1.2 Editor pages: reused as they are, or merged

| Today (`style.tool`) | In the spec | Reuse |
|---|---|---|
| `EP_HUE`, `EP_LIGHT` (editui), `ST_SAT` (studio) | **Colour by hue**: one wheel; Left/Right colour, Up/Down setting | The value storage (`EV_HUE`, `EV_LIGHT`, `look.sat`) and the `EDIT_WHEEL` scene, as is. A new key mapping (Up/Down = setting, not page) and a new right-hand panel. |
| `EP_MIX` | **Colour mix** | `edit_instrument` and `edit_key` for the page, as is (Left/Right channel → Up/Down channel is the only change). |
| `EP_SHADOWS`, `EP_MIDTONES`, `EP_HIGHLIGHTS`, `EP_BALANCE` | **Split tone** | Values as is (`EV_TINTS`, `EV_BALANCE`). A new page drawing (ramp and four rows, boxes and type only). |
| `ST_WB` | **White balance shift** | As is (`EDIT_WB`, front A-B, rear G-M, INFO off). |
| `ST_TONE`, `ST_CONTRAST`, `EP_TONE` (blacks/whites) | **Tone curve** with six controls | `EDIT_CURVE`'s anchors gain black and white (`anchors[0] = 4 * blacks`, `anchors[4] = 192 + 4 * whites`, clamped) and a contrast bend. A new key mapping (Left/Right control, Up/Down value). |
| `EP_SHARP` | the **Sharpness** value row on the list | `edit_sharp` and core API 29 (−5..−3 stills only) as is. The `  stills` suffix is shown below −2. |

### 1.3 Mono

`mono.c` keeps its own state machine (`mono_ui`, `MP_*`, `mono_key`). `mono_draw` already maps `MP_*` onto `ST_*` for
drawing.

| Today | Becomes |
|---|---|
| `MP_LIBRARY` | Looks (mono library), unchanged keys |
| `MP_EDITOR` (ten rows, dials) | Recipe list, mono rows: filter, strength, toning as value rows; **Tone curve ›** (Shadows, Midtones, Highlights, Contrast); Sharpness; Film grain and Vignette (Shading) under EFFECTS; Halation and Glow greyed out |
| `MP_MANAGE` | removed, as `ST_MANAGE` |
| `MP_NAME`, `MP_CONFIRM` | Name; Delete sheet |

## 2. New state

| State | Where | Why |
|---|---|---|
| `enum studio_tab { TAB_LOOKS, TAB_RECIPE, TAB_PROFILES }`, `style.tab` | `studioui.h` | The header and INFO at tab level. |
| `struct studio_draft { int mode; int src; int from; struct recipe base; int blend_b, share; struct recipe adj; int dirty; int row, scroll; char base_label[...]; }` | `cadcolor.c` (static), passed to `studio_frame` | §5.2 of the spec. `mode` is one of `BUILT`, `SAVED`, `EDIT` or `NEW`; it replaces `style.editing`, `style.draft` and `ed.v` as the source of truth. The value is `clamp(recipe_mix(base, B, share) + adj)`. Mono uses a `struct mono_look base` and `adj` the same way, with no blend. |
| `style.sheet`, `style.sheet_row` | `studioui.h` | The generic sheet. |
| `style.pick_purpose`, `style.pick_row` | `studioui.h` | Generalises `mix_b` (Start from, Blend with, Overwrite). |
| `style.for_dest` (a profile id, or none) | `cadcolor.c` | "Choose a look for Monochrome 2" from Profiles: the destination is not the visit's profile. |
| `applied_sum[PROFILES]` and `mono_applied_sum[PROFILES]` (CRC of the values applied) | `cadcolor.c` | Profiles' `(older version)`: compared with the copy's current values. RAM only; after power-off the existing matching (`mono_match`, and `stepped` for colour) decides. |
| A draft kept across visits (do not clear in `shelf_over` / `library_open` when `dirty`) | `cadcolor.c` | §5.4 of the spec: half-press keeps the draft until power-off. |
| A per-frame record count, asserted ≤ 480 | `test_studioflow.c` | Budget (spec §1). The CANI header's record count is at offset 8 (`frame-gallery.py`'s frames already have it). |

`struct recipe` (from `recipemix.h`) is already the right unit: the look's cells plus `EV_*`. `resolve()` turns a library
entry into one.

## 3. Steps

Each step lists what changes, what it reuses, and the host test that proves it. The camera trial
(`FULLSCREEN-TRIAL.md`) is updated once the visible structure has changed, after step 4.

**Step 1. Tokens, primitives and the record budget.**
- `studioui.c`: the colour tokens of spec §7.1 replace `BASE`, `PAPER`, `MUTED`, `GOLD` and `LINE`.
- New helpers: `header(tab, chip)`, `statement()`, `crumb()`, `row()` (label, value, chevron), `section()`, `sheet()`, `hints(≤3)`,
  and the path signs (`chevron`, `triangle`, `star`, `dot`).
- `hint()`'s two-row blocks go.
- Every current page keeps its layout but uses the new header and at most three hints.
- Test: frames for every current page; records ≤ 480; `frame-gallery.py` lists all captured frames, not 11 of them.

**Step 2. Tabs and the Looks tab.**
- `style.tab`. INFO on `ST_LIBRARY` goes to `TAB_RECIPE` (a read-only Recipe placeholder until step 3) instead of `actions_open()`.
- The Looks drawing:
  - the carousel (`shelf_cassette` at three scales);
  - the standing line;
  - the hue swatch strip computed from `look.hue/light/sat`;
  - the mini curve from `look.shadows/midtones/highlights` and `EV_BLACKS/WHITES`;
  - the ingredient words.
- The **+ New recipe** card at the end of the list. Its index is `nlooks`; `view.count` gains one, and OK on it never applies.
- `ST_DEST` becomes `SH_APPLY_TO` with each profile's holding.
- Keep: Up favourite (`OP_STAR`), Down next favourite, OK apply (`shelf_apply`) and `from_scp`'s leave, MENU Stock modes,
  `no_dest`, and the "never CP1 by default" rule.
- Test: the existing library, favourite, Apply to and apply-failure cases, with the new frames.

**Step 3. The Recipe list, read only, with drill-in to the existing pages.**
- `ST_RECIPE`, drawn from a row table (`{section, label, value(), kind: drill / value / disabled / action, target}`).
- Values come from `resolve(view.cursor)`.
- Right or OK on a drill row calls `open_draft()` with `style.tool` fixed to that row's tool. MENU in the tool returns to
  `ST_RECIPE` (in `studio_edit_key`'s MENU branch), not to the library. Up/Down in a tool no longer change `style.tool`.
- Disabled rows open `SH_NOT_AVAILABLE`.
- `ST_MANAGE` and `actions_open()` are deleted; the action rows call the same functions (`open_copy`, `open_new`,
  `open_capture`, mix, rename, `ST_CONFIRM` → `SH_DELETE`).
- Test: every row opens its page and comes back. No profile write happens anywhere in the Recipe tab except the apply actions.

**Step 4. The draft, the badge, saving and the unsaved sheet.**
- `struct studio_draft`. Edits change `adj`; the list and the pages show `value(draft)`.
- The badge line (spec §2.2) and the gold dot on the tab.
- The action rows:
  - Save → `queue_library(OP_REPLACE)` on `src`;
  - Save as new → `ST_NAME` → `OP_COPY`;
  - Rename → `OP_RENAME`;
  - Delete → `SH_DELETE` → `OP_DELETE`;
  - Discard.
- **Save and apply** applies the draft's values in the same OK press and queues the archive write. Today `shelf_apply(k, i)`
  applies `looks[i]` and `copy_values[i]`, which the archive job updates only after a verified write. Refactor it to
  `apply_recipe(k, const struct recipe *)`, called by `shelf_apply` and by Save and apply. If the write then fails, report
  "Applied, not saved".
- MENU on a dirty draft opens `SH_UNSAVED`.
- Keep `tail` (OK and MENU releases swallowed). Keep "a second OK acknowledging Save never applies". MENU during `archive_job == 1` still leaves.
- Test: edit in place keeps name, place and star, and the applied profile keeps its settings until applied again. Save as new names
  and adds. Save and apply writes once. Discard restores. A dirty MENU opens the sheet. Library full → `SH_FULL` → overwrite. Read only → save rows refused.

**Step 5. Merged instrument pages.**
- Colour by hue (Left/Right = `ed.lane` over 12 sectors, Up/Down = hue / saturation / lightness), Split tone, and Tone curve
  with black/white and contrast (spec §4.2).
- `editui.c` gains a way to step one value directly (`edit_set(e, index, value)`), so the key mapping lives in `cadcolor.c`. `edit_key`'s
  page cycling stays for the compact (non-Studio) editor, which this plan does not change.
- Sharpness becomes the list's value row.
- Test: `test_editui.c` range checks for each control; a frame for each page; INFO resets one control only.

**Step 6. Pickers and blend.**
- `ST_PICK` (purpose base / blend / overwrite) replaces `ST_MIX_PICK`. `ST_BLEND` replaces `ST_MIX` and holds `draft.blend_b` and `share`.
- *Start from* replaces `draft.base`. *Neutral* and *Colour n now* (today's `open_new` and `open_capture` bodies) are its first two items.
- `recipe_mix()` is unchanged. Its vectors (`mix_vectors.h`, `mix.mjs`) still pass.
- Test: 0 % is A and 100 % is B exactly. Changing the base or the share keeps `adj`. Remove the blend. Mix and save a `Mix NN` copy.

**Step 7. The Profiles tab.**
- `ST_PROFILES` rows from `stepped[k]` and `gone_name[k]` (colour) and `mono_applied[k]`, `mono_own[k]` and `mono_gone[k]` (mono), plus the
  `applied_sum` comparison for `(older version)`.
- The profile sheet:
  - Choose a look sets `style.for_dest` and opens Looks. Its OK is `dest_apply` generalised: `pm_select(OMK_PROF_COLOR(n) or OMK_PROF_MONO(n))`, then the apply, in the same OK.
  - Apply again.
  - Edit sets `for_dest` and opens Recipe.
  - Capture.
  - Switch is `pm_select` only.
- **Mono and colour in one visit.** Today the visit is either mono (`mono_visit`) or colour, chosen at open. "Choose a look for
  Monochrome 2" from a colour visit needs both libraries loaded and switchable inside one visit. Load `mono_lib` at open as `mono_read`
  does now, and let `for_dest` pick which library Looks draws and which apply runs.
- *Natural, Vivid, ART...* is the same as MENU from Looks (Stock modes).
- Test: the rows reflect apply, edit and delete. Choose for CP3 from CP2 selects CP3 once and applies. The `pm_select` refusal path keeps Studio
  open. **FW-5** for the mono case on the camera.

**Step 8. The mono recipe list.**
- `MP_EDITOR` and `MP_MANAGE` give way to the shared list (step 3) with mono rows, the mono tone-curve page (four controls) and the effect rows.
- Filter strength is greyed out while the filter is None.
- `mono_step` keeps the camera's filter order.
- Mono archive ops (`MO_COPY`, `MO_RENAME`, `MO_DELETE`, `MO_STAR`) are reached from the action rows; a replace op is new (mono has no edit in place today).
- Test: the existing mono cases (presets, copies, apply writes the ten cells, `mono_match`), plus edit in place and the frames.

**Step 9 (optional, owner decision: Open questions 5 and 9). Archive v2.**
- Store `base` identity, `blend_b` identity, `share` and `adj` with each copy, so a saved Mix keeps its slider.
- Version the format and update `studioarchive.c`, the mono archive and `tools/profile-studio/camera-copies.mjs` together.
- Read v1; preserve the last good generation during migration; leave unknown data intact (IMPLEMENTATION-PLAN.md §3). Reuse the recovery fixtures.

**Step 10. Resume and effects availability.**
- Keep a dirty draft across `shelf_over` and reopen on `TAB_RECIPE` (spec §5.4).
- A single capability table, `effect_on(profile_kind, effect)`, drives the EFFECTS rows. Halation and Glow are off for both kinds; grain and
  vignette are on for mono only. A row turns live by changing that table once the firmware work lands (FW-1, FW-2), never before.
- Test: half-press, then re-entry, restores tab, row and values. Every disabled effect opens its sheet and writes nothing.

## 4. Behaviours that must survive

Each one has a host test today or gets one in the step that touches it.

| Behaviour | Where today | Guarded in step |
|---|---|---|
| Favourites: Up toggles (`OP_STAR`, `library.stars` / mono `stars`), Down jumps to the next | `shelf_keys`, `mono_key` | 2, 8 |
| Apply to on a non-profile mode: never CP1 by default; `pm_select` then `prof_write` in one OK; leave to shooting | `ST_DEST`, `dest_apply` | 2, 7 |
| Capture of the Colour Profile in use: cells through `prof_read`, CADCOLOR's own settings, `Capture CPn` name | `open_capture` | 6, 7 |
| Mix: `recipe_mix` rules, exact endpoints, independent new copy | `recipemix.c`, `mix_open` | 6 |
| Edit in place: name, place and favourite kept; profiles keep the old settings until applied again | `OP_REPLACE` | 4 |
| Mono: presets and copies, the ten native cells, the filter order, `mono_match` on entry | `mono.c` | 8 |
| OK and MENU tails swallowed; the acknowledging OK never applies; MENU during a save leaves | `shelf_keys` | 4 |
| Browsing, the editor and library actions write nothing to the camera | flow test counters (`writes`) | every step |
| `scp = off`, `fullscreen = off` and the compact shelf unchanged | INI, `shelfui.c` | every step (the compact path is not touched) |
| Archive alternation, read-only on an unrecognised pair, torn-write recovery | `studioarchive.c`, `mono.c` | 4, 9 |

## 5. Work that needs firmware or core changes (not designed around)

| Id | Feature in the spec | What is missing | Until then |
|---|---|---|---|
| **FW-1** | Halation and Glow on Colour (and Monochrome) Profiles | The optics layer runs only in the Film Look's still jobs. A Colour Profile still has job key 11, a mono still key 12. A key-11 route needs the grain hooks, the look's white point and strengths, and a camera bisection (`tools/profile-studio/ROADMAP.md`, `research/OM5II-CP-JOB-KEY-2026-12-05.md`). | Rows greyed out "Film Look only" with the sheet. |
| **FW-2** | Grain and vignette on Colour Profiles | No carrier or processing path. OM5F has a shading byte that CADCOLOR does not apply. | Row greyed out "Mono only". |
| **FW-3** | Apply to a profile *without* switching the camera to it | `prof_write` on another profile's cells and CADCOLOR's per-profile tables are unverified. The proven path is `pm_select` + `prof_write` in one OK. | The spec switches the camera (Open question 6). |
| **FW-4** | OK-hold as its own action | Core delivers OK before OK_HOLD. `prof_write` is allowed in the OK, OK_HOLD and INFO presses, but `pm_select` only in OK, and none of them on OK_UP. So OK's own action cannot wait to see whether a hold follows. | OK-hold has no meaning. |
| **FW-5** | `pm_select(OMK_PROF_MONO(n))` from a Studio visit | API 34 accepts it; only colour has been exercised in OM-Emu, and neither on the camera. | Built in step 7; camera trial required. |
| **FW-6** | Serif headings | A second vector glyph set in CADCOLOR (size, start-up time). | Sans (Open question 2). |
| **FW-7** | Capture of a Colour Profile that is not in use | `prof_read` of other profiles' cells is unverified. | Offered only on the profile in use. |
| **R-1** | A true tone curve | The drawn curve is a schematic of the settings, not the camera's measured response. Measuring it is research, not UI. | The schematic, labelled as the camera's settings. |

None of these blocks steps 1 to 8.
