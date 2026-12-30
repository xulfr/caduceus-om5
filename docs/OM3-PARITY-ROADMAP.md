# Roadmap: OM-3 Caduceus parity on the OM-5 Mark II (drafted 2026-11-28)

> **Superseded (owner, 2026-12-06).** The one roadmap is [ROADMAP.md](../ROADMAP.md). Kept for its links.

A plan, not a result. Nothing here has been built. Compared from
[androidfanman/caduceus-om3](https://github.com/androidfanman/caduceus-om3): `main` at `2c56343` (v0.40.3) and the
test branch `try/v0.41-beta4`. The OM-5 Mark II side is this repo's `main` after PR #15. OM-3 statuses are that
project's own reports on the OM-3 (E147). They are **not** evidence for the OM-5 Mark II (E148).

**Scope (owner, 2026-11-28).** Picture Mode controls and UI first, starting with the colour wheel's graphics.
- After parity: one look format and one editor with the other Caduceus projects (issue #4).

**Owner decisions (2026-11-28):**
- Split toning moves to its own row, as on the OM-3. This reverses the 2026-11-20 decision.
- Ranges match the OM-3.
- Keys copy the OM-3 v0.41.
- The Midtone Tint is deferred.
- Feature parity comes first, look compatibility afterwards.
- Out of scope: Film Rolls.
- Out of scope, as the OM-3 itself has done: video features.

## Where the two stand

### Picture Mode controls

| OM-3 (v0.41-beta4) | OM-5 Mark II now | Gap |
|---|---|---|
| **Colour wheel graphic** drawn by the camera's GPU (stock `DRAW_PROFILE` background, various-draw type 11) | Drawn by our code on the CPU with OM's OSD pen, as axis-aligned blocks (`gfx_wheel`, now in `CADUCEUS.BIN`). OMKit's GPU wheel (and the tone curve) behind `OM5MOD/GPU.ON` since 2026-11-29 (probe g1, emulator only) | E148 has no `DRAW_PROFILE`, but OMKit borrows the Color Creator drawing on E148. See phase 1 |
| **H / S / L bar** under the wheel: the selected colour's Hue, Saturation and Lightness together. INFO steps H → S → L. Front dial past the first colour gives "Sat. All". Delete does nothing on the wheel. "H/S/L INFO" hint | Key map and hint as the OM-3 v0.41 since 2026-11-28; the bar since 2026-11-29 (emulator only; the colour dial is the rear one on this body) | Camera test |
| **Split toning on its own row**: Shadows, Balance, Highlights, with a bar for the tint colour. Strength 0–10 in half steps. Tone Balance −5..+5. "Split Tone INFO" hint | Own row since 2026-11-28 (phase 3): Shadows, Balance, Highlights, strength 0–10, Tone Balance (emulator only) | Camera test. Midtone Tint deferred |
| **Highlight & Shadow as one five-point curve**: pages Sh / Hi, Mid, Blk / Wht, with all five values in the top line. Reset and "*" follow the film's values | INFO steps Sh/Hi → Mid → Bl/Wh, all five values in the top line, −7..+7. Hold OK goes to the look's values (emulator only) | Camera test |
| **Color Mix** row: R, G, B dots on a ring, Sat and Hue −7..+7, INFO picks the colour | Built 2026-11-28 (phase 4, emulator only) | Camera test |
| **RGB curves** row: five points per channel, −7..+7 | **Built 2026-11-28 (emulator only):** a row under the tone curve (OM's tone editor again), INFO pages per channel, the OM-3 model in the split-tone tables | Camera test |
| **WB Compensation** row in Picture Mode, with OK opening the camera's grid. Each film keeps its own A-B / G-M, and the camera's own modes keep the camera's | Per-profile WB (not camera-checked); the row since 2026-11-28, its page previews the shift (emulator only) | Camera test |
| **"*" changed marks** on the profile name and on each changed row | Marks on every row since 2026-11-29, drawn by our pages only (emulator only) | Marks while OM paints the page (mode, slider rows) |
| Sharpness −5 (off) .. +2. Noise Filter and Vignette Correction rows per film | Sharpness −5..+2 since 2026-11-28 (emulator only); Contrast −2..+2, Shading −5..+5 | Noise Filter, Vignette rows (later) |

### Behind Picture Mode

| OM-3 | OM-5 Mark II now | Gap |
|---|---|---|
| Films and edits kept in the camera's own memory, so any card works (v0.29) | Profile values are kept in the camera. Looks and graphics come from the card at each switch-on | Looks in camera memory (later) |
| Ready at switch-on, no half-press (v0.30) | Same since PR #15 (emulator only) | Camera check |
| Super control panel dial steps COLOR 1–4, then FILM 1–20 | It shows the look's name. Looks are picked by trash on the Picture Mode row | Dial stepping (later) |
| Film name and recipe in each JPEG (photo code `om3.2.`) | None | Later |
| Effects: Glow / Clarity, Halation (+ Radius), colour Film Grain (1–5, size), Border, crop modes | Clarity is blocked on the Soft Focus weight getter. Colour grain is shelved: the stock grain pass is monochrome-only | Out of this roadmap's first phases |

## Why the OM-3's wheel can't simply be copied

- **On the OM-3**, the wheel is free: stock firmware already has the Color Profile editor. Its page controller asks the
  GPU layer for the profile wheel (`chgBackGround DRAW_PROFILE`, background `0xffec`). The OM-3 project reuses that
  wheel and adds pages and labels around it.
- **On the OM-5 Mark II**, OM removed the Color Profile feature. Caduceus restores it.
  - E148's controller sends only `0xfffd`, and its background table has no `0xffec`.
  - c3d's START switch accepts only kinds 1, 2, 6, 8 and 9: Part Color, Color Creator, ART, Scene top and Select shooting.
  - [WIP UI3](../research/OM5II-WIP-UI3-2026-11-16.md) and the
    [c3d note](../research/OM5II-C3D-GPU-WHEEL-2026-11-27.md) give the details.
- So a GPU wheel here means **putting a renderer back** that E148 no longer has. It is new code on the second CPU,
  on a GPU path OM-Emu cannot run, and only a camera test can prove it. This is the riskiest item on this page, not
  the easiest.
- **New, 2026-11-28:** OMKit (necrostaz/omkit) does exactly that on E148 1.1, camera-measured for OMKit: it makes the
  GUI order the **Color Creator** drawing for the profile items and draws its own editors in Color Creator's renderer
  on CPU 1. In OM-Emu our pages reach the same sites and order that drawing after one panel write.
  [Study and probe plan](../research/OM5II-OMKIT-GPU-EDITORS-2026-11-28.md).

## Phases

Each phase ends with an emulator-checked build, the owner's camera test and a camera report with the package
SHA-256, before the next phase builds on it.

### Phase 1: the colour wheel's graphic (research done 2026-11-28: go, as a switchable probe)

1. **Static trace and study: done.** [OMKit GPU editors note](../research/OM5II-OMKIT-GPU-EDITORS-2026-11-28.md):
   borrow the Color Creator kind as OMKit does. No clash with our hooks; hooks static in flash rather than OMKit's run-time
   writes; the renderer in C from OMKit's `editor.c`, compiled with OMKit's GCC and committed as assembly, in
   `CADUCEUS.BIN`; the H / S / L bar on the OSD; the curve sampled on CPU 0.
2. **Emulator tooling: not needed for the probe.** OM-Emu tests the GUI half; a host bench tests the renderer's
   geometry. The `c3drun` port stays optional.
3. **Probe g1: built 2026-11-29 (emulator only).** Only with `OM5MOD/GPU.ON` on the card. Without it, today's CPU
   drawing exactly. `1`: OMKit's Color/Vivid wheel with our values and calibration marks, under the CPU wheel. `2`:
   the GPU wheel alone. In OM-Emu the GUI orders the drawing and the compiled renderer draws on a bench. The Split
   toning row turns it off. The tone row's GPU curve (same switch, the CPU curve's own shape) is in the same build.
   Camera test by the owner with the parity set
   ([probe note and camera checklist](../research/OM5II-GPU-PROBE-G1-2026-11-29.md)). Then g2 (place the drawing where
   the photo says) and the Monochrome filter ring.

**Fallback, if the probe fails on the camera:** make the CPU wheel look closer to OM's.
- The card block gives the drawing code room now. The limit is OM's OSD command buffer, about 1,000 commands per
  repaint.
- Options: filled colour sectors in the screen's palette, a ring as stacked spans instead of dots, the H / S / L bar
  from phase 2.
- This needs no second CPU and no GPU, and OM-Emu shows the result.

### Next, from the owner's OM-3 photos (2026-11-29, after the GPU wheel worked on the OM-5 Mark II)

The GPU path works on the camera (v0.3.0-dev5, [report](../research/OM5II-V030DEV1-CAMERA-2026-11-29.md)). Side by side
with the OM-3, still different:

1. **RGB curves and Color Mix on the GPU: done (v0.3.0-dev6, emulator only).** The channel's curve in its colour; the
   Mix circle with three spokes and handles.
2. **Split toning on the GPU: done (dev7, emulator only).** The 12-gon in 8 flat bands a colour fading to white, the
   tint point, a cursor mark, "Color" / "Tint" drawn as strokes. **WB Compensation on the GPU: done (dev9)**, OM's
   grid with the shift framed. Every Color Profile row with a graphic now has a GPU drawing. Monochrome Profiles: their
   rows call neither hooked item, so a GPU drawing there needs a flash hook (not done).
3. **Colour cells in the H / S / L strip and a Split toning strip: done (dev8, emulator only).** The OSD palette (read
   in OM-Emu) has a grey ramp but no hue ramps: cells, not gradients
   ([note](../research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md)).
4. **Graphic column icons: Split toning, RGB curves and Color Mix done (dev10 candidate, a reflash, emulator only).**
   `tools/mkcolicons.py` draws them in OM's icon style (white, anti-aliased, dark outline); they replace the text
   icons 0x3e84 / 0x3e86 / 0x3e87 in place, padded to the same packed size, so no image pointer moves (record 0 has
   3 bytes of room, not enough for new image IDs). The wheel row keeps OM's "Color / Vivid" (no flash room for a
   case in `col_icon`; it also shows the value).
5. Owner decisions pending: the GPU drawing on by default (firmware change); the diagnostic line removed.

### Phase 2: the v0.41 colour wheel and tone page controls (CPU drawing)

Everything here is UI over values the OM-5 Mark II already has. The risk is in Picture Mode screen code, not the
image path.

1. **H / S / L bar** under the wheel: **done 2026-11-29 (emulator only).** The selected colour's Hue, Saturation and
   Lightness as "H+2 S+3 L-1", each with a −7..+7 slider; the field INFO is on framed. Drawn with OM's pen and font
   in `CADUCEUS.BIN` (`cardblock/hslbar.s`), not with Sat. All or on Split toning. OM's font has no "±", so 0 reads
   "H 0". No flash change. `run_page_graphics` checks it.
2. **Key map as on the OM-3 v0.41: done 2026-11-28 (emulator only).** INFO steps H → S → L; the colour dial past the
   first colour gives "Sat. All" (OM's own ring; the colour dial is the **rear** dial on this body, the front on the
   OM-3), skipped on Hue and Lightness; Delete does nothing on the wheel; hint "H/S/L [INFO]". Test
   `tests/run_wheel_keys.py`. **The tints have no key until phase 3**: stored tints still apply. Phase 2 should not
   go to the camera without phase 3.
3. **Tone page:** INFO order Sh / Hi → Mid → Blk / Wht, as on the OM-3: **done 2026-11-28 (emulator only)**; the
   hint names the next page ("Mid", "Bl/Wh", "Sh/Hi"). **All five values in the top line: done 2026-11-29 (emulator
   only).** "Bl Sh Mid Hi Wh" on the tone and RGB curves rows: OM's Sh and Hi label groups move into their slots
   (or the Bl / Wh slots on that page, dial icons with them), and the two values off the page are drawn with OM's
   own pictures and OM's grey palette map (`cardblock/toneline.s`, research/OM5II-TONE-TOP-LINE-2026-11-29.md).
4. **"*" changed marks** on the profile name and rows: **done in part 2026-11-29 (emulator only).** A "*" at the
   top right of each Color Profile row whose values differ from the slot's look (or from 0 without a look), and on
   the mode row when any row does, as the OM-3's stock "COLOR*" (`cardblock/stars.s`). Drawn by the pages the card
   block paints (wheel, Split toning, tone, RGB curves, Mix), whose paint context reaches the column. **Limitation:**
   while the focus is on the mode row, a slider row (Shading, Sharpness, Contrast) or the WB row, OM paints the page
   and the column without the marks; they come back when the focus returns to one of ours. Drawing them on every
   column paint needs a wrapper on the column's paint method (about 20–30 bytes of always-loaded flash), and the
   flash has no such room (sections 3, 9 and 10 are armed-only). A flash-free route (the card block storing a
   wrapper into the column's vtable at run time, as OMKit does) is a store into the loaded image and waits for the
   owner's decision. The WB row is marked since the later 2026-11-29 build (its shift against the look record's).
   **Owner, 2026-11-29: leave it as it is** if that is how the camera behaves by default. No run-time store.
   [Note](../research/OM5II-CHANGED-MARKS-2026-11-29.md), `tests/run_changed_marks.py`.

Tests: new OM-Emu cases per key path, as `run_bw_tint.py` and `run_look_defaults.py` do. `check.py fast`, then `full`
before the camera build.

### Phase 3: split toning on its own row, as on the OM-3

**Step 3a done 2026-11-28 (emulator only):** the row under the wheel (OM's colour editor a second time), Shadows ↔
Highlights by INFO, "Split [INFO]" hint, Picture Mode reopening on the wheel row, Midtone values cleared.
[Note](../research/OM5II-SPLIT-TONE-ROW-2026-11-28.md). **Step 3b done:** strength 0–10 and Tone Balance (907 / 911 / 915). **Step 3c done:** the row's own icon, OM's
value label hidden on the tint pages, "Split Tone [INFO]" hint in OM's hint font (emulator only).

- **The row:** Split toning, under the colour wheel. INFO steps Shadows → Balance → Highlights. A bar shows the tint's
  colour. Hint "Split Tone INFO". On Balance only the bar shows, and the rear dial sets Tone Balance (−5..+5).
- **Ranges as on the OM-3:** strength 0–10 in half steps, 0 = off.
- **The wheel's Tint group goes away.** INFO on the wheel is then H / S / L only (phase 2).
- **Midtone Tint (deferred):** not offered on the camera for now. A Midtone value saved by earlier builds is cleared,
  so nothing applies that can't be seen. The engine code for it can stay if space allows, for when it comes back.
- **Image path:** unchanged, the camera-proven R/G/B curve route.
- **Main risk, the row itself.** An earlier row (`claude/split-tone-row`, 2026-11-19) worked in the emulator and was
  dropped at the owner's call on 2026-11-20. No technical fault is recorded.
  - An 18 Nov scratch test found that a row needs entries in more than the dispatch table and the row list
    ([Black / White note](../research/OM5II-BLACKS-WHITES-2026-11-18.md)).
  - The row record table holds 17 entries
    ([rows note](../research/OM5II-PICTURE-MODE-ROWS-2026-11-19.md)).
  - Start from that branch, and settle how rows are added once, because phase 4 adds three more.

### Phase 4: new image controls on the camera-proven R/G/B route

[Scoping note (2026-11-28)](../research/OM5II-PHASE4-SCOPING-2026-11-28.md): flash room is nearly gone, so step 0 is
moving armed-only UI code into `CADUCEUS.BIN`; then RGB curves, Sharpness, WB row, Color Mix.

1. **RGB curves** row: five points per channel, −7..+7, into the R/G/B tables that tints and Black / White already
   write. It needs per-profile storage for 15 more values. Where they live is a research step: settings storage
   versus the card versus the heap.
2. **Color Mix** row: needs its own hook. The OM-3 moves R, G and B toward their neighbours while greys stay grey.
   Its E148 site is not located yet. Static trace first.
3. **WB Compensation row** in Picture Mode, on top of the existing per-profile WB. **Done 2026-11-28/29 (emulator
   only):** OK or a dial opens OM's WB grid editor; the row's page shows the shift (a grid with OM's axes and a mark,
   "B1 G2"). [Note](../research/OM5II-WB-COMP-ROW-2026-11-28.md).
4. **Sharpness −5 (off) .. +2**, as on the OM-3.

During parity these values are kept in the camera, per Color Profile. `LOOKS.BIN` stays version 1 until the
compatibility work below, so a look does not carry them yet.

### After parity: one look format with the other Caduceus projects (issue #4)

**Why later costs little:** the new controls copy the OM-3's ranges and meanings, and the shared panel already knows
the OM-3's versions of them (`tone_balance`, `rgb`, `mix`, `split`). Mapping them later should be a translation, not
a redesign.

**The aim:** a look made or shared for one Caduceus body opens on the others. That means one editor, the shared
Control Panel in [cakelesscoder/caduceus-ep7](https://github.com/cakelesscoder/caduceus-ep7), with the OM-5 as a
camera profile and an export target, instead of a third separate LookLab.

**Background:**
- The owner agreed on #4 on 18 Nov.
- The study is [SHARED-CONTROL-PANEL](../research/SHARED-CONTROL-PANEL-2026-11-18.md) (PR #10).
- cakelesscoder answered its five open questions on #4 on 23 Nov:
  - Contrast and Sharpness come from `advice`, and Shading from `vignette`.
  - Hue arrays are copied unchanged. The sign is still open for the OM-3 too.
  - The OM-5 target must refuse leading and trailing spaces in names.
  - The OM-3 films are already in the panel.
  - The preview has not been compared with an OM-5 photo.
- The OM-3 still has its own LookLab. Its roadmap lists one shared panel (its #71) as in progress.

**What the shared look format already has**, read from caduceus-ep7 `6b421a4` (`webapp/src/pack.ts`):

| Our control (this roadmap) | Shared field | In packs and share codes? | OM-5 `LOOKS.BIN` today |
|---|---|---|---|
| Hue, Lightness, Saturation ×12 | `hue`, `light`, `sat` | Yes | Yes (v1) |
| WB shift | `wb` | Yes | Yes |
| Shadows, Midtones, Highlights | `tone` | Yes | Yes |
| Black / White | `tone.blacks`, `tone.whites` | Yes | **No**: not part of a look yet |
| Split toning | `split`: Shadows and Highlights, colour 0..11, strength −5..5 | Yes | **No**. Ours also has a Midtone Tint, which the shared format lacks |
| Tone Balance | `tone_balance` | **No**: OM-3 bank looks only | No |
| RGB curves | `rgb` (5 points × R G B, −7..7) | **No**: OM-3 bank looks only | No |
| Color Mix | `mix` | **No**: OM-3 bank looks only | No |
| Contrast, Sharpness, Shading | `advice.contrast`, `advice.sharpness`, `vignette` | Yes | Yes |

**Steps:**
1. **OM-5 target in the shared panel, on today's file (OM5F v1).** This is the study's order:
   - A PR to caduceus-ep7 adding a `cameras.ts` profile and `targets/om5.ts` at `status: 'soon'`.
   - Byte-for-byte fixtures from `card/mklooks.py`: the starter looks, no WB, all extremes, a 12-character name, 10 looks.
   - An optional `LOOKS.BIN` import.
2. **Owner camera check** of one panel-exported `LOOKS.BIN`, with its SHA-256 recorded. Then the target goes `ready`.
3. **Point OM-5 users at the shared panel.** Switch the links in README, USING, FAQ and the site. Keep LookLab as a
   local preview and debug page, and keep `looklab/films.json` and the Python / JavaScript parity tests: release
   builds and tests depend on them.
4. **New fields go to the shared format first.** Before any phase 2–4 control is saved in a look:
   - Use the shared field where one exists: Black / White and split toning.
   - Open a "Look field" issue on caduceus-ep7 to promote Tone Balance, RGB curves and Color Mix from OM-3-only
     fields into packs and share codes, with neutral defaults. The OM-3 project should be part of that agreement too.
   - Then add an **OM5F version 2** record that carries them. The camera must keep accepting version 1 files.
5. **Shared open question:** the direction of + hue. One same-scene camera test here answers it for this body. The
   OM-3 and E-P7 projects have the same question open.

PRs and issues on the other projects go out only with the owner's go-ahead.

### Later (not scheduled)

- Looks kept in the camera's memory, so the card is needed only to bring in new looks.
- Super control panel dial stepping through the profiles and looks.
- A photo code in the JPEG, with LookLab reading it: built 2026-12-30 (`omkit3/DECISIONS.md` D240-D242), not camera-tested.
- Noise Filter and Vignette Correction rows.
- Midtone Tint: bring it back, as a shared field or as an OM-5 extra.
- Effects: Clarity (blocked on the Soft Focus weight), Glow, Halation, colour grain (shelved).

## Decisions (owner, 2026-11-28)

1. **Split toning:** its own row, as on the OM-3 (phase 3). The Midtone Tint is deferred.
2. **Ranges:** match the OM-3.
3. **Key map:** copy the OM-3 v0.41, including trash doing nothing on the wheel.
4. **Order:** feature parity first, then look compatibility (#4).

## Decisions (owner, 2026-11-29)

1. **"*" marks on OM-painted rows:** leave them missing there (no run-time store into the image).
2. **GPU wheel:** try for OMKit's graphics (probe g1 built; camera test with the parity set).
3. **Look compatibility (#4):** wait; no PRs or issues on caduceus-ep7 yet.
4. **Camera test:** once the parity features are finished.

## Enablers already in place

- `OM5MOD/CADUCEUS.BIN` (PR #15): Picture Mode drawing code is loaded from the card, so UI work no longer competes
  for the last bytes of flash (`.ext2b` 390 bytes free, section 10 154). Emulator only.
- Background start-up (PR #15): controls are live without a half-press. Emulator only.
- The R/G/B curve route reaches live view and JPEGs on this camera (tints, Black / White).
