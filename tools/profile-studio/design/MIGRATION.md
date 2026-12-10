# From CADCOLOR 0.7 Studio to the iteration 2 design: migration plan

This plan maps [STUDIO-UX-SPEC.md](STUDIO-UX-SPEC.md) (iteration 2: library and recipe workspace) onto the current code.

- **Small steps.** Each step can be tested on its own and is one commit.
- **Host test.** Each step keeps `omkit/modules/cadcolor/tests/test_studioflow.c` green and adds frames to it.
- **No firmware changes.** Nothing changes in core, the patches or `firmware/`. Work that needs them is marked **FW**,
  listed in section 5 and not designed around.

The files involved:

| File | Role |
|---|---|
| `studioui.c` / `studioui.h` | Drawing and page state |
| `cadcolor.c` | Keys (`studio_edit_key`, `shelf_keys`), actions, archive jobs and apply |
| `editui.c` / `editui.h` | The instrument pages |
| `mono.c` / `mono.h` | The mono library and its own key machine |
| `recipemix.c` | Blending |
| `studioarchive.c` / `studioarchive.h` | Copies |
| `tools/profile-studio/frame-gallery.py` | The gallery |
| `tools/profile-studio/camera-copies.mjs` | The archive's tooling |

## 1. What exists today, and what becomes of it

### 1.1 `enum studio_page`

| Today | What it is | Becomes |
|---|---|---|
| `ST_LIBRARY` | The canister carousel, the name, "Currently applied" and five hints | **Library** (`ST_LIBRARY` kept). A vertical list with sections (favourites, colour, mono, New recipe, Picture modes) and the summary panel. OK applies; Right edits; INFO opens More; MENU opens the stock modes; the rear dial jumps between sections. |
| `ST_MANAGE` | INFO's action list | **Removed.** Edit becomes Right. Edit as new copy is automatic for built-in looks, and also More → Save as new. Mix becomes Base → Blend with. New neutral becomes the New recipe row. Capture becomes Base → *Colour n now*. Rename and Delete move to the More sheet. |
| `ST_EDITOR` | Twelve tools, cycled by Up/Down (`style.tool`) | **Workspace** (`ST_WORKSPACE`). The tool list and the panel on one page, with `ws.focus` (navigating or editing), `ws.tool`, and `ws.ctl[tool]`. |
| `ST_NAME` | Twelve character cells | **Name** (kept, restyled). Reached only from Save as new and Rename. |
| `ST_CONFIRM` | The delete confirmation | A **sheet** (`SH_DELETE`), with the cursor on Keep. |
| `ST_MIX_PICK`, `ST_MIX` | Choosing B, and B's share | **Removed.** These become the Base tool's rows. The front dial cycles B and steps the share by ±1; the rear dial steps the share by ±10. |
| `ST_DEST` | Apply to: Colour Profile 1–3 | **Removed** from the apply path, which uses home profiles (section 2). Its drawing is reused for the one-time **Which profile?** sheet (`SH_HOME`). |
| (none) | | `ST_SLOTS` (Profile slots), `ST_SHEET` with `SH_MORE`, `SH_WSMORE`, `SH_LEAVE`, `SH_DELETE`, `SH_HOME` |

### 1.2 Editor pages become seven tools

| Today (`style.tool`) | Tool | Reuse |
|---|---|---|
| (base, `mix_open`, `open_new`, `open_capture`) | **Base** | `recipe_mix()` unchanged. The bodies of `open_new` and `open_capture` supply *Neutral* and *Colour n now*. |
| `EP_HUE`, `EP_LIGHT` (editui), `ST_SAT` (studio) | **Colour** | The value storage (`EV_HUE`, `EV_LIGHT`, `look.sat`) and the `EDIT_WHEEL` scene, unchanged. The rows are Colour, Hue, Saturation and Lightness. |
| `EP_SHADOWS`, `EP_MIDTONES`, `EP_HIGHLIGHTS`, `EP_BALANCE` | **Split tone** | The values, unchanged (`EV_TINTS`, `EV_BALANCE`). Pair rows: the front dial sets the colour, the rear dial the strength. |
| `ST_WB` | **White balance** | Unchanged (`EDIT_WB`). |
| `ST_TONE`, `ST_CONTRAST`, `EP_TONE` | **Tone curve** | `EDIT_CURVE`'s anchors gain the black and white points (`anchors[0] = 4 * blacks`, `anchors[4] = 192 + 4 * whites`, clamped) and a contrast bend. |
| `EP_MIX` | **Channel mix** | `edit_instrument` values. Pair rows: hue on the front dial, saturation on the rear. |
| `EP_SHARP`, effects | **Detail** | `edit_sharp` and API 29 (−5..−3 stills only), unchanged. Halation, Glow and Grain rows come from the capability table (step 8). |

`editui.c` gains `edit_set(e, index, value)`, so that the key mapping lives in `cadcolor.c`. `edit_key`'s page cycling
stays for the compact (non-Studio) editor, which this plan does not change.

### 1.3 Mono

`mono.c` keeps its archive and its apply (the ten native cells and `mono_match`). Its UI states go:

| Today | Becomes |
|---|---|
| `MP_LIBRARY` | Rows in the shared library's Monochrome section |
| `MP_EDITOR` (ten rows) | Workspace with five tools: Base, Filter, Toning, Tone curve, Detail |
| `MP_MANAGE` | Removed, like `ST_MANAGE` |
| `MP_NAME`, `MP_CONFIRM` | Name; `SH_DELETE` |

**One visit for both kinds.** Today a visit is either mono (`mono_visit`) or colour, decided at open. The unified
library needs both libraries loaded in every visit, so:
- `mono_read` runs at every open;
- each list row carries its kind;
- apply dispatches on that kind (step 6).

## 2. New state

| State | Where | Why |
|---|---|---|
| `struct studio_draft { u8 kind; int src; int base_src; struct recipe base; int blend_b, share; struct recipe adj; int dirty; }` (mono: `struct mono_look` `base` and `adj`, no blend) | `cadcolor.c` (static) | The workspace's source of truth: value = `clamp(recipe_mix(base, B, share) + adj)`. It replaces `style.editing`, `style.draft` and `ed.v`. |
| `ws.focus`, `ws.tool`, `ws.ctl[8]` | `studioui.h` | The two focus states, and each tool's remembered control. |
| `style.sheet`, `style.sheet_row`, `style.lib_scroll` | `studioui.h` | The generic sheet; the list's scroll position. |
| `home[2]` (a colour and a mono profile, or none) | `cadcolor.c`, saved in the archive header (v2) | Where a recipe goes when the camera is not on a profile of its kind. Asked once. |
| A dirty draft kept across visits (not cleared in `shelf_over` / `library_open`) | `cadcolor.c` | Half-press and the 30 s timeout keep the draft until power-off. |
| A record count per frame, asserted ≤ 480 | `test_studioflow.c` | The budget. The CANI header's record count is at offset 8. |

## 3. Steps

The camera trial (`FULLSCREEN-TRIAL.md`) is updated after step 3, once the visible structure has changed.

**Step 1. Tokens, primitives and the record budget.**
- The colour tokens of spec §8.1 replace `BASE`, `PAPER`, `MUTED`, `GOLD` and `LINE`.
- New helpers: `row()`, `section()`, `sheet()`, `hints(≤3)`, `can(x, y, h)`, and the path signs (chevron, triangle,
  star, dot).
- `hint()`'s two-row blocks go.
- Test: frames for every current page; records ≤ 480; `frame-gallery.py` lists every captured frame.

**Step 2. The library list.**
- `ST_LIBRARY` is drawn as the sectioned list with the summary panel:
  - the hue swatches, computed from `look.hue/light/sat`;
  - the mini curve;
  - up to four summary lines.
- Favourites come first and are not repeated. Up and Down wrap. The front dial moves one row; the rear dial jumps a
  section.
- *New recipe* and *Picture modes* are rows. Their indices are past the recipes, and OK on them never applies.
- Unchanged: OK applies (`shelf_apply`), then leaves as `from_scp` does today; MENU opens the stock modes; and
  `no_dest`.
- Test: browse, apply, apply failure and favourites, with the new frames. Browsing writes nothing.

**Step 3. The workspace, read only.**
- `ST_WORKSPACE`, drawn from a per-kind tool table: `{name, summary(), controls[]}`. Each control is
  `{label, text(), front(), rear(), reset(), off()}`.
- Focus handling, Left/Right/OK/MENU as in spec §3.1, and the dials entering a tool from the tool list.
- `ST_MANAGE`, `actions_open()`, `ST_MIX_PICK` and `ST_MIX` are deleted.
- Test: every tool opens and returns; the focus frames; no profile write anywhere in the workspace.

**Step 4. The draft, Save and apply, and the leave sheet.**
- `struct studio_draft`. Edits change `adj`; the list and the panel show `value(draft)`.
- **Refactor `shelf_apply(k, i)` into `apply_recipe(k, const struct recipe *)`.** Today `shelf_apply` applies
  `looks[i]` and `copy_values[i]`, which the archive job updates only after a verified write. Save and apply must apply
  the draft's values in the same OK press and then queue the archive write. If that write fails (card full), report
  "Applied, not saved" and keep the draft.
- OK on the tool list:
  - Apply, when the draft is unchanged;
  - `OP_REPLACE` on your own recipe, then apply;
  - `OP_COPY` with an automatic name (`autoname(base)`: `Harbour 01`, `Mix 01`, `Capture 01`), then apply.
- `SH_LEAVE` on Left or MENU with a dirty draft. `SH_WSMORE` for Save as new (to `ST_NAME`), Discard and Rename.
- Unchanged: `tail` (OK and MENU releases swallowed); MENU during `archive_job == 1` still leaves.
- Test:
  - editing in place keeps the name, place and favourite;
  - a profile keeps the old settings until the recipe is applied again;
  - Save and apply writes the profile once;
  - Discard restores;
  - a read-only card applies without saving.

**Step 5. The merged tools.**
- Colour (`ed.lane` over the 12 sectors), Split tone (pair rows), and Tone curve with the black and white points and
  contrast.
- Base: *Start from* cycles Neutral, *Colour n now* (when on a Colour Profile; FW-7) and the library. *Blend with* and
  *Amount* drive `recipe_mix()`; changing the base or the share keeps `adj`.
- Test:
  - range checks for each control in `test_editui.c`;
  - a frame for each tool;
  - INFO resets one control only;
  - mixing at 0 % gives exactly A, and at 100 % exactly B (`mix_vectors.h`, `mix.mjs`).

**Step 6. Home profiles, unified apply, and Profile slots.**
- **Choosing the profile.** `apply_recipe` picks the profile:
  - the one in use, if it is of the recipe's kind;
  - otherwise `home[kind]`, with `pm_select(OMK_PROF_COLOR(n) or OMK_PROF_MONO(n))` and then the write, in the same OK;
  - with no home yet, `SH_HOME` first, and its OK does the apply.
- The default home is never Colour Profile 1.
- `ST_SLOTS` rows come from `stepped[k]` and `gone_name[k]` (colour), and from `mono_applied[k]`, `mono_own[k]` and
  `mono_gone[k]` (mono). OK sets `home`.
- Test:
  - from Natural, the first apply asks, and the second does not;
  - from CP2, a mono recipe selects its home Monochrome Profile once and applies;
  - when `pm_select` refuses, Studio stays open.
- **FW-5**: the mono case needs a camera trial.

**Step 7. The mono workspace.**
- Mono's five tools on the shared workspace. Filter strength is greyed out while the filter is None. `mono_step` keeps
  the camera's filter order.
- Mono copies gain edit in place (a new `MO_REPLACE`); `MO_COPY`, `MO_RENAME`, `MO_DELETE` and `MO_STAR` are reached
  from the sheets.
- Test: the existing mono cases (presets, copies, applying writes the ten cells, `mono_match`), plus edit in place and
  the frames.

**Step 8. Resume and effects availability.**
- A dirty draft survives `shelf_over` (half-press, and the timeout of patch 0016). The workspace reopens on the same
  tool and control.
- A single capability table, `effect_on(kind, effect)`, drives the Detail rows. Halation and Glow are off for both
  kinds; Grain and Vignette are on for mono only. A row becomes live by changing that table once the firmware work
  lands (FW-1, FW-2), never before.
- Test: half-press, then reopening, restores the tool, the control and the values. The disabled rows write nothing.

**Step 9. Archive v2: no fixed number of recipes.**

*Status (9a, host and OM-Emu):* `recfile.h/.c`, `studioarchive.c`, `mono.c` and `camera-copies.mjs` write and read the
format below as `STUDY2A/B.DAT` and `MONO2A/B.DAT`. The ceiling is 100 per kind (`STUDIO_COPIES`, `MONO_COPIES`), kept as
separate arrays per kind rather than one pool (the arena is about 3 MB; CADCOLOR's bss is 130 KB with 9b); both kinds
share one file buffer, and a write is checked by reading it back in 256-byte pieces. The home profiles live in each header and survive power-off. By the owner's decision
(2026-12-06) there is no v1 migration: nobody holds v1 libraries, so v1 files are neither read nor removed. 

*Status (9b, host):* a colour record saved from a blend carries a section after its 98 bytes
(`{u8 tag 1, u8 0, u16 255}`: the base and B as copies with the names the workspace showed, the amount, the 58
adjustments). Reopening it restores Start from, Blend with and Amount as `WS_KEPT` values, but only if they still give the
saved values; otherwise the recipe opens on its values alone. Duplicate keeps the section; an edit outside the workspace
drops it. Unknown section tags are skipped. Profile Studio's recovery reads the recipe's values and skips the section. Tests: `tests/test_archive.c` (300 round-trip, refusals, a later record, the ceiling) and
`test_studioflow.c`.

*Recipe format v2 (host, ROADMAP section 3):* a recipe also holds eight fields (`recipemix.h` `x[]`, in this order):
the WB mode (0 the camera's = not set, 1 Auto, 2 Daylight, 3 Shade, 4 Cloudy, 5 Kelvin), Kelvin mode's temperature as
the camera's step from 5400 K (−35 = 2000 K .. 20 = 14000 K, setting 1632's 56 values), then halation and glow, each
strength 0..5 (0 off), radius −2..2 and threshold −2..2 (0: the film look's default). All 0 in older copies and in
LOOKS.BIN looks (which stays version 1). A record whose fields are not all 0 carries section
`{u8 tag 2, u8 0, u16 2 + parts × n}`: u8 format (2), u8 n (fields per part, 8), then the recipe's own n fields and, with
a blend, the base's, B's and the adjustments of those fields (four parts). A reader takes the first n it knows (a later
format appends) and refuses a part count other than 1 or 4. The colour archive header says version 3 only when some
record has the section, so a module from before reads every library without the new fields and leaves one with them
alone (read only) instead of dropping them on its next save; mono archives stay version 2. Mixing: an effect is on as
the larger share (B's above 50 %) has it, its strength blended with an off effect counted as 0 (at least 1), radius and
threshold blended when both are on, else the one on's; the WB mode is the larger share's, except two different modes
with a temperature (Daylight 5300, Shade 7500, Cloudy 6000 K as the manual gives them, or two Kelvins) give Kelvin, the
temperatures blended and held to a step. Applying writes only the A-B / G-M shift as before: the mode and Kelvin wait for
the move to Color Creator (TODO in `cadcolor.c` `apply_recipe`); the camera numbers of the modes (Auto 0, Daylight 18,
Shade 3, Cloudy 1, Kelvin 9) are inferred from the shift table's order and need a camera check. Tests: `test_archive.c`
(`format_v2`), `test_recipemix.c` and `mix_vectors.h` (shared with `mix.test.mjs`), `test_workspace.c`,
`test_studioflow.c` (Detail and White balance by keys, a save read back, `STUDY2V3.DAT` for `camera-copies.test.mjs`).

The cap of eight (`STUDIO_COPIES`, `MONO_COPIES`) is a property of the v1 format, not of the card. A colour copy is a
`look_t` plus `EV_COUNT` values, about 100 bytes, so 200 recipes are about 20 KB per bank.

- **Format.**
  - A header with the version (2), the generation, the bank, `count`, `home[2]` and a CRC.
  - Then `count` variable records, each `{u16 length, u8 kind, u8 flags (favourite), payload}`.
  - Favourites become a per-record flag. The u32 `stars` bitmask limited them to 32 list positions, counting presets.
  - A colour record that was saved with a blend also stores its base values and name, B's values and name, the
    amount and the adjustments (spec §10, decision 7), so it reopens as a blend. Storing values rather than references
    means deleting or editing A or B never changes it.
  - The record length lets later fields be appended, such as effects.
- **Memory.** The module's static arrays (`copy_values`, `shelf_names`, `library.copies`, the mono copies) become one
  record pool, sized by `RECIPES_MAX`. That is a RAM ceiling for the module, in the low hundreds, chosen from the
  module's memory budget. It is not a design limit. Reaching it gives "Not saved: too many recipes", and there is no
  "library full" sheet.
- **Writing.** It stays the same: the A/B alternation writes a whole generation in the archive job, never in the OK
  press. A larger file therefore costs write time in the background only. A failed write (card full) leaves the last
  good generation in place.
- **Migration.**
  - Read v1 and write v2 at the first save.
  - Keep the last good v1 generation until a v2 generation has been verified.
  - Leave unknown data intact (IMPLEMENTATION-PLAN.md §3).
  - Update `studioarchive.c`, the mono archive and `camera-copies.mjs` together.
  - Reuse the recovery fixtures (torn write, stale bank, full card, unrecognised pair).
- **Automatic names** keep counting past 99 (`Study 100`). They must stay within `LOOK_NAME`.
- Test:
  - 300 copies round-trip;
  - v1 to v2 migration;
  - a full card while writing leaves the previous generation readable;
  - the RAM ceiling is reported, not overrun;
  - a saved blend reopens with its base, B, amount and adjustments;
  - a frame of a long library (records ≤ 480; only whole rows are drawn).

This step can come before steps 4–7 if a larger library is wanted early. Nothing in those steps depends on the count.

**Step 10. The owner's redesign-9 notes: what a recipe is, and the picture first.**

*Status (host and OM-Emu; camera pending):* from the owner's redesign-9 photos and notes (2026-12-06).

- **Your recipes and Looks.** The library is two sections. YOUR RECIPES has "+ New recipe" first, then your saved
  recipes (favourites first, starred). LOOKS holds the built-in looks, which are read only: Right on a look opens a
  new recipe started from it (header "New recipe", "From the look Portra 400"). Picture modes stays last.
  `liblist.c` (`LR_YOURS`, `LR_NEW`, `LR_LOOKS`).
- **One working profile, no question.** Studio applies to the working Colour Profile and Monochrome Profile: Colour
  Profile 2 and Monochrome Profile 2 unless the archive header stores another (never Profile 1, the camera's reset
  profile). On Natural or any stock mode, OK switches to it and applies without the Apply to sheet. Profile slots
  stays under More for choosing another. `home_of()` in `cadcolor.c`.
- **The picture first.** Navigating, the panel shows the tool's picture with its values in shorthand under it: the
  twelve colours before and after with `Red H-1 S+4 L-2` lines, the tone curve, the white balance grid, the split-tone
  ramp, the channel mix's six colours before and after, and the mono tone curve. Adjusting names the controls.
- **Colour as bands (after Lightroom's HSL panel).** Adjusting Colour shows a tab per property (Hue, Saturation,
  Lightness) and a row per colour, each with a band of what the property does to that colour and a marker at the
  recipe's value. Up and Down pick the colour, the rear dial picks the tab, and the front dial moves the marker. Left
  stays "back to the tools", as in every tool, so the dial rather than Left/Right moves the marker. A hue step is drawn
  as 4 degrees (the camera's scale is not measured).
- **Prettier curves.** Quarter grid, the straight line for reference, the curve filled beneath it and smoothed over 40
  points, its five points marked; the point the selected control moves is gold (the whole curve for Contrast).
- Removed: the CAMERA/RECIPE swatches (the owner's camera drew them white; not explained).
- Tests: `test_studioflow.c` (sections, New recipe, no-question apply, Colour rows and tabs, ≤ 480 records per frame),
  `test_workspace.c` (Colour's three tabs); frames `library-*`, `ws-*`, `mono-tone*`.

**Step 11. Lightroom-style pictures (owner, 2026-12-06).**

*Status (host and OM-Emu; camera pending):*
- **Colour wheel overview** while choosing tools: a vectorscope with each colour's camera position (small dot, on the
  62 % saturation ring) and a line to the recipe's (large dot: hue round the wheel at 4 degrees a step, saturation
  outwards). Lightness stays in the shorthand lines. No toggle between wheel and bands (owner agreed): the wheel is the
  overview, the bands are for adjusting.
- **Split tone as colour-grading wheels:** a wheel per band, the dot at the tint colour's hue and strength x 10 % of the
  radius; the selected band ringed in gold; the tinted ramp underneath.
- **Start markers:** the draft's values before adjustments (`adj` zeroed through `ws_value`) shown dim: on the HSL
  bands, the grading wheels and as a line under the tone curve. Not on the mono workspace yet.
- **Curve regions:** the selected tone point's part of the curve marked with a gold floor bar and dim edges.
- **White balance sliders:** adjusting shows Temperature (blue - amber, front dial) and Tint (magenta - green, rear
  dial) as bands in the camera grid's colours, both live at once (no Up/Down), INFO resets both; the ends say Cooler /
  Warmer, not Kelvin, since the shift is relative to the camera's WB and its step is not measured. The grid stays as the
  overview while choosing tools. A WB mode and Kelvin in the recipe are on the roadmap (recipes as ingredients).
- Next for this direction: "Paste from…" per tool (roadmap 3), and research on seeing the photo while editing.

## 4. Behaviours that must survive

Each behaviour has a host test today, or gets one in the step that touches it.

| Behaviour | Where today | Guarded in step |
|---|---|---|
| Favourites (`OP_STAR`, `library.stars`, mono `stars`), now shown as a section | `shelf_keys`, `mono_key` | 2, 9 |
| Applying from a mode that is not a profile: never CP1 by default; `pm_select` then `prof_write` in one OK; then leave to shooting | `ST_DEST`, `dest_apply` | 6 |
| Capture of the Colour Profile in use: the cells through `prof_read`, and CADCOLOR's own settings | `open_capture` | 5 |
| Mixing: the `recipe_mix` rules, exact endpoints, a new copy independent of A and B | `recipemix.c` | 5 |
| Editing in place keeps the name, place and favourite; profiles keep the old settings until applied again | `OP_REPLACE` | 4 |
| Mono presets and copies, the ten native cells, the filter order, `mono_match` on entry | `mono.c` | 7 |
| OK and MENU releases swallowed; MENU during a save leaves | `shelf_keys` | 4 |
| Browsing, the workspace and the library actions write nothing to the camera | flow test counters (`writes`) | every step |
| `scp = off`, `fullscreen = off` and the compact shelf unchanged | INI, `shelfui.c` | every step (the compact path is not touched) |
| Archive alternation, read-only on an unrecognised pair, torn-write recovery | `studioarchive.c`, `mono.c` | 4, 9 |
| Nothing is asked after Studio closes (keys are dropped for up to 1.5 s, patch 0017) | `from_scp` leave | 2, 4, 6 |

## 5. Work that needs firmware or core changes (not designed around)

| Id | Feature in the spec | What is missing | Until then |
|---|---|---|---|
| **FW-1** | Halation and Glow on Colour (and Monochrome) Profiles | The optics layer runs only in the Film Look's still jobs. A Colour Profile still has job key 11, and a mono still key 12. A key-11 route needs the grain hooks, the look's white point and strengths, and a camera bisection (`tools/profile-studio/ROADMAP.md`, `research/OM5II-CP-JOB-KEY-2026-12-05.md`). | The rows are greyed out with "Film Look only". |
| **FW-2** | Grain and vignette on Colour Profiles | There is no carrier or processing path. OM5F has a shading byte that CADCOLOR does not apply. | The row is greyed out with "Mono only". |
| **FW-3** | Applying to a profile *without* switching the camera to it | `prof_write` on another profile's cells, and CADCOLOR's per-profile tables, are unverified. The proven path is `pm_select` + `prof_write` in one OK. | Apply switches the camera to the home profile. |
| **FW-4** | OK-hold as its own action | Core delivers OK before OK_HOLD. `prof_write` is allowed in the OK, OK_HOLD and INFO presses, but `pm_select` only in OK, and neither on OK_UP. So OK's action cannot wait to see whether a hold follows. | OK-hold has no meaning. |
| **FW-5** | `pm_select(OMK_PROF_MONO(n))` from a Studio visit | API 34 accepts it. Only colour has been exercised in OM-Emu, and neither on the camera. | Built in step 6; a camera trial is required. |
| **FW-6** | Serif headings | A second vector glyph set in CADCOLOR (size, start-up time). | Sans. |
| **FW-7** | Capturing a Colour Profile that is not in use | `prof_read` of other profiles' cells is unverified. | Offered only for the profile in use. |
| **FW-8** | No screen timeout while Studio is up (owner agrees; later) | The 30 s timeout (CADPMTO) closes Studio; patch 0016 made that safe, not longer. Suppressing event `0x972b` while a visit is open, without leaving the camera unable to sleep, needs core work and a camera trial. | The draft survives the timeout (step 8). |
| **R-1** | A true tone curve | The drawn curve is a schematic of the settings, not the camera's measured response. Measuring it is research, not UI. | The schematic. |
