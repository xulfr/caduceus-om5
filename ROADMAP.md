# Roadmap

**One roadmap from 2026-12-06 (owner): Caduceus Studio on OMKit.** Caduceus on the OM-5 Mark II (E148, firmware 1.1)
is a full-screen Studio, opened from **SCP → Picture Mode**. It runs as OMKit modules on OMKit's installed loader and
core, with Caduceus's patch queue (`omkit/patches/`). Every other line of work is closed or parked (below). Older plans
keep their files for their research links, each marked as superseded by this page.

The owner does all flashing and camera tests. Evidence is labelled **host**, **emu** (OM-Emu), **static** or
**camera**. Emulator results are never called camera results.

## Where it stands (2026-12-06)

- **Camera, owner, 2026-12-06** (card `868b1c05…f6`, patches 0001–0015, CADCOLOR 0.7). Studio opens full screen from
  SCP → Picture Mode, responds to keys, and MENU goes back to the camera's own screen.
- **Two crashes found on the camera:**
  - Leaving Studio idle until the screen's 30 s timeout: the screen went back, stopped responding, then restarted.
  - Moving between Colour Profiles just after leaving Studio: a restart, not every time.
  - Fixes: patches 0016 and 0017, see [Stabilise](#1-stabilise-now).
- **Built and emulator-tested, not yet judged on the camera:**
  - Apply to (Natural → Colour Profile n);
  - library actions: edit in place, edit as copy, mix, new, capture, rename, delete;
  - the midtone tint;
  - monochrome recipes.
- **Studio redesign, steps 1–8 (host, OM-Emu):** library list, workspace (folds the tool list while adjusting), one-OK
  Save and apply, sheets, home profiles and Profile slots, the mono workspace. Trial card
  `caduceus-studio-redesign-8.zip` (`59609293…af7c`): the 0017 core plus patch 0018 (the camera's dial hints left out),
  so it also carries the 0016/0017 re-test.

## 1. Stabilise (now)

| Work | State |
|---|---|
| The screen's timeout with Studio up leaves the way OK does: the drawing comes down first, then the screen closes (patch 0016) | host, emu; camera pending |
| No Picture Mode key reaches the camera while Studio's drawing comes down, about 0.3 s on the camera (patch 0017) | host, emu; camera pending |
| A half-press while Studio is up: check on the camera that it never restarts | camera pending |
| Runs that restarted with no log line after start-up (runs `74EC2D51`, `DE84EC2E` in the 2026-12-06 log): check whether core loses its last log lines before a restart. It did: up to 3 s waited in RAM; patch 0026 writes WARN/ERROR at the next 250 ms service and a stream every 1 s ([trace](research/OM5II-BUG-HUNT-PREP-2026-12-07.md)) | host; camera pending |
| Bug hunt after the roadmap is done (owner, 2026-12-06: no trial cards until then). Photo crash after Studio changed the picture mode (debug log `44144d4e`, run `E0CB4C6A`; also `0A9356F4`): both crashed runs show `CADCOLOR chose the picture mode: colour 2` (from Natural) and then a crash at the next shot, with no log line. Runs where the camera was already on Colour Profile 2 took 4 photos with 3 looks without a crash (`AD3AA5C6`). The stock carousel showing Natural for a moment after OK is the same path. Suspect: the core's `pm_select` together with the tables override in the same press. Card-side test: no mode change from Studio, or the override held back until the camera reports the profile change. Test switch `[CADCOLOR] settle_ms = 1500` ([trace](research/OM5II-BUG-HUNT-PREP-2026-12-07.md)). Debug card log, 2026-12-07: five restarts; every start had the grain hooks half-installed (`step 92`, the 0023 shading site crossed a cache line). Patch 0028 re-sites it and rolls a failed install back | fix built; camera pending |
| `isp: override refused: -2` when stepping CP3 → CP2 → CP1 quickly on the strip: CP2's look was not put back (run `AD3AA5C6`). By design: one slow table change a second; CP2 was on screen 350 ms and the retry published CP1 ([trace](research/OM5II-BUG-HUNT-PREP-2026-12-07.md)) | closed (static) |
| Power on, SCP → Picture Mode at once: a restart before Studio's entry was logged (run `90C4AC9F`); the NMI record in the next run is all `ffffffff`, so it is empty. Patch 0026 should now keep the last lines; repeat with 0026 ([trace](research/OM5II-BUG-HUNT-PREP-2026-12-07.md)) | open (camera) |

## 2. Studio's design and user experience

The owner's camera test: it is unclear whether you are choosing a recipe, editing one or creating one; the colour
controls take several presses to reach; and every screen carries a block of key legends.

| Work | State |
|---|---|
| Design spike: a library and a recipe workspace, lists that open with a › arrow and D-pad right, few key hints, mockups at 720 × 480 ([spec](tools/profile-studio/design/STUDIO-UX-SPEC.md), [mockups](tools/profile-studio/design/mockups.html), [migration](tools/profile-studio/design/MIGRATION.md)) | agreed (owner, 2026-12-06) |
| Redesign steps 1–4 ([migration](tools/profile-studio/design/MIGRATION.md)): tokens and primitives; the library list with sections and a summary; the workspace (seven tools, editable); the draft with one-OK Save and apply, sheets (More, Keep these changes?, Delete?), Applied-not-saved and kept drafts | host (frames, flow tests); trial card `19222f9f…6ffc` ([trial](tools/profile-studio/FULLSCREEN-TRIAL.md)); camera pending |
| Step 5: merged tools' range tests and `mix_vectors` checks | host (79b9688) |
| Step 6: home profiles for both kinds, shared recipe list, cross-kind apply, Profile slots from either kind | camera (owner) |
| Step 7: the mono workspace (Base, Filter, Toning, Tone curve, Detail), edit in place, Save and apply with draft recovery | camera (owner; Codex, 40805d1..aee3806) |
| Step 8: effect rows from a capability table (2aea998); resume of tool and control with a kept draft | camera (owner) |
| Owner, redesign card photo: adjusting folds the tool list away and the tool's picture (colour wheel, WB grid, tone curve; mono tone curve) comes in at 340 px with its controls beside it; navigating shows the list and the values only | host (frames `ws-*-adjust`, `mono-tone-adjust`) |
| Owner, redesign card photo: the camera's "Color · Vivid" dial hints over every Studio page; patch 0018 hides them while Studio's drawing is up | host, OM-Emu (no crash); camera pending |
| Step 9a: the recipe archive (`recfile.h`): records with a favourite flag, 100 per kind, homes kept across power-off, `STUDY2A/B.DAT` and `MONO2A/B.DAT`, `camera-copies.mjs`; no v1 migration (owner: nobody holds v1 libraries) | host, OM-Emu; camera pending |
| Step 9b: a recipe saved from Blend reopens as the blend (base, B, amount, adjustments in the record), even after A or B is deleted | host, OM-Emu; camera pending |
| Owner, redesign-9 notes (step 10): YOUR RECIPES (with + New recipe) and LOOKS sections; one working profile per kind (Profile 2) used without asking; the picture first with shorthand values; Colour as Lightroom-style bands (row per colour, tab per property); prettier tone curves; channel mix and split-tone pictures | host, OM-Emu; camera pending |
| Owner, redesign-9 and redesign-10 CORE.LOGs: restarts a few seconds after `ready` with no input (as runs `74EC2D51`, `DE84EC2E` before the redesign), and restarts while Studio is up after a control-panel entry; not reproduced on OM-Emu. Redesign-10 drew with 768 + 452 bytes of stack (redesign-8: 472 + 152); redesign-11 makes the drawing buffers static (376). Redesign-10 also restarted taking a photo just after Pro 400H was applied to CP2 through Studio (run `0A9356F4`, Studio closed, colour tables on); CADCOLOR's ISP publishing is unchanged since `323ffad`, so the stills colour path in core is the first suspect, unproven. Debug card `redesign-11-debug` (debug core `a799a646…8613`) to capture the NMI record | open (owner's debug log) |
| Step 11, Lightroom-style pictures: colour wheel overview (camera dot → recipe dot), split tone as three grading wheels, faint markers at the starting values, the tone point's part of the curve marked; white balance adjusted as Temperature and Tint sliders (front and rear dial together; the grid stays as the overview) | host, OM-Emu; camera pending |
| Seeing the photo while editing: now see-through (OK while adjusting) with the colour tables previewed; camera settings still reach the profile only on OK | see the see-through row |
| FW-8: no screen timeout while Studio is up: core patch 0024 starts the screen's timer again while a module's full-screen drawing is up (a small drawing over the strip still leaves as 0016 has it); OM-Emu `studio-scp-timeout` now expects Studio to stay | host, OM-Emu; camera pending |

### Owner feedback, 2026-12-06 (debug session)

| Work | State |
|---|---|
| One working profile: **Color Creator becomes Caduceus's mode** (owner, 2026-12-06). Studio applies its recipe to Color Creator, whatever mode is up; CP1–3 and MP1–3 stay the camera's own. Static findings: [research](research/OM5II-COLOR-CREATOR-AS-HOME-2026-12-06.md) (the Colour Profiles are already Color Creator's rendering run with Natural stored, which is the Natural flash). Steps: (1) core API to select and report Color Creator: patch 0019 (API 35), host-tested; (2)+(3) done: CADCOLOR `[CADCOLOR] home = cc` (default; `cp` restores the Colour Profile home) applies colour recipes to Color Creator from any mode in the one OK press, the tables follow `pm_mode()`, CP1–3 render and stay the camera's own (no CP cell written, only the WB shift), the recipe is kept in slot 2's data, Profile slots shows a Color Creator row; OM-Emu selects Color Creator (run_scp natural, dest, mono-home, cp1). Until (1b), the recipe's saturations, Contrast, Sharpness and tone are saved but not applied; (1b) the recipe's camera settings (Sharpness, Contrast, the 12 saturations, Highlights / Midtones / Shadows) are Colour Profile cells: find Color Creator's own (setting names from a debug core on the camera) or carry the saturations in the ISP's chroma field; (2) the colour tables override keyed to Color Creator instead of a Colour Profile; (3) Studio's home is Color Creator, the Profile slots page and the CP homes retired; (4) mono recipes: Color Creator is colour only, so mono keeps MP2 for now; (5) the camera's own Color Creator screen: replaced by Studio or left as is | steps (1)–(4) host and OM-Emu; (1b) done another way: the stock Color Creator has no cells for them (its column is only Color/Vivid), so core 0031 (API 41 `cc_values`) feeds the recipe's 17 values to Color Creator's renderer as a profile's cells are fed; CADCOLOR gives them at apply, C1–C4 recall and start (host); camera pending |
| Tone curve drawn with a smoothstep between points, so it went flat at each point; now a monotone cubic (no steps, no overshoot) | host (frames) |
| Larger type: library names 16 → 20 px in 50 px rows (six at once), its summary and the key hints 13 → 15–16 px; the tools' small captions (sections, FRONT / REAR, dial names, HOME) 9–10 → 11–12 px. The tool list keeps 17 px names; the 12 HSL bands stay at 12 px to fit | host (frames) |
| Home list slow to scroll. Static: each key draws the whole frame again (about 45 KB of records for the GPU), and only the rows in view were drawn already; crossing between colour and mono rows also reopens the mono state. Done: tabs Yours / Looks / Camera, the rear dial moves between them and comes back to the row a tab was left on, so fewer rows and no colour/mono crossing within a step. The Camera tab lists the camera's own picture modes (Natural, Vivid, Muted, Portrait, i-Enhance, Monotone, Custom, e-Portrait, Underwater, Color Creator, the ART filters and variants); OK chooses one and goes back to shooting, modes the camera refuses now are dimmed, a last row opens the camera's Picture Mode screen. Core patch 0020 (API 36: `pm_stock`, `pm_select` of `OMK_PROF_STOCK`). Still to do: time a frame on the camera (debug log) | host (flow tests, frames); camera pending |
| See-through mode, first form (OK left a bar at the foot): replaced by Live View, rows R2-8 to R2-12. Still true: the draft's colour tables (hue, lightness, channel mix, split tone, black and white points) are previewed live; saturations, tone points, contrast, WB and sharpness are camera settings written only on Save. Camera checks: live view under the clear surface, and the preview's timing | superseded; camera pending |

### Owner feedback, 2026-12-07 (round-2 card: no crashes)

Log `560534f9`: the grain hooks went in whole (`the look's grain by CADCOLOR`), with no restart over two runs.

| # | Work | State |
|---|---|---|
| R2-1 | After choosing from Studio, the camera briefly shows Color Creator and the picture mode carousel, then live view. It should go straight to live view | OM-Emu: patch 0029 keeps the screen's own controls (strip, column, title) out of its updates for the 0.3 s before it closes. The Color Creator background is the screen's own and may still show for that moment on the camera (OM-Emu does not draw it). Camera pending |
| R2-2 | The control panel shows "Color Creator", not the recipe's name | OM-Emu: core API 40 (patch 0030) and CADCOLOR name the mode after the recipe it holds (Color Creator with home = cc, else Colour Profile 1–3); the control panel and the caption over the strip read the recipe's name, and the camera's own name comes back when no recipe is held. `names = off` turns it off. Camera pending |
| R2-3 | Studio opens on the list without the recipe in use in focus. Open with the applied recipe selected (scrolled to) and marked as the one in use | host (flow test): Studio now keeps each profile's applied recipe in `CURRENT.DAT`, so it survives power-off; opening focuses and marks it in Color Creator home over any mode. With Color Creator up it has the gold dot and "Active"; over another mode, a muted dot and "Color Creator holds it; OK uses it". Camera pending |
| R2-4 | Unclear what is being chosen: a look, a stock picture mode or a recipe | host: design spike [`research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md`](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md). Step A is in: one word per kind (Your recipe; Built-in, read-only; Camera mode). Camera pending |
| R2-5 | The home's Yours / Looks / Camera mixes bases with recipes: Right on a look (Portra 400) makes a new recipe rather than editing the look. Needs a design spike | host: step A is in. The middle tab is Built-in, Right on a built-in reads "Copy and edit", and the workspace says "Copy of Portra 400" and "Saves as a new recipe". Step B (two tabs: Recipes and Camera) is the default (owner, 2026-12-07; host flow test, frame `library-merged`); superseded by R4-10 (Recipes and Ingredients), `tabs` removed |
| R2-6 | See-through: OK on Base shows "See through" but does nothing; see-through belongs on every tool where it helps (Colour, Split, Tone, Mix and others). Cause: see-through switched itself off when Studio was opened over a mode that is not Color Creator. Now OK always shows the picture, the draft's tables are laid over the mode in use while it is on, and every tool's hints show OK (Colour too) | host (flow test); camera pending |
| R2-7 | See-through bar as graphics (owner, 2026-12-07: "instead of HSL text, a mini gradient, like the OM-3 colour wheel"): each tool's picture in small on the left (Colour: the twelve colours as a wheel, Yellow at the top, the one adjusted pulled out and ringed gold, camera and recipe swatches; Split tone: the three grading wheels and the tinted ramp; WB: the A-B / G-M grid and the mode or Kelvin light; Tone: the curve with the moved point; Mix: before and after), and the controls as sliders whose bands are the control's own colours (the colour's hue, saturation and lightness; Kelvin's light; the WB casts; the tint colours and strength; the WB modes as cells), a dim tick where the value started. Detail and Base: two columns of sliders | host (flow test, frames st-*); camera pending |
| R2-8 | Transparent see-through and reskin (owner, 2026-12-07: no OK back and forth; truly transparent, bigger, readable; "not sure about all this brown and yellow"). Choosing a tool goes straight to see-through (Base, Points and monochrome: the panel); OK is the full panel. No bar: floating chips over live view - the colour or tool with its place ("4 of 8") and Live / Shows after Save at the top, the tool's picture at the bottom left (the OM-3-style twelve-colour wheel, the band's grading wheel, the WB grid, the curve, the mixer), the controls as chips along the bottom (three, or four without a picture, about the adjusted one, ringed in the accent), the keys on a pill. Text 14 px and up (names 16, values 18, title 22). Palette: neutral slate with a teal accent by default; graphite and blue, navy and peach, and the first warm brown kept as build options (STUDIO_PALETTE) | host (flow test, frames); camera pending: legibility over a real picture, and whether the clear surface shows live view |
| R2-9 | Palette as a setting and glass chips (owner, 2026-12-07: navy and peach; "a setting so users can choose"; "just a hint of being able to see through them"): `[CADCOLOR] palette = navy` (default), slate, graphite or warm, read at start; the see-through chips' background at 85 % with a faint light edge, the adjusted one outlined in the accent. In camera: library → More → Studio colours, OK the next palette at once, kept in `STYLE.DAT` (over the setting) | host (flow test, frames); camera pending: whether the plane's alpha shows live view through the chips |
| R2-10 | See-through picture large and middle right, Hide UI (owner, 2026-12-07: "move the wheel/tone curve up to the middle right and make it bigger ... this is all about the editing"; "a 'hide UI' button"). The tool's picture is a 232 px chip at the middle right (the colour wheel 100 px in radius, the grading wheel, the WB grid at 14 px a cell, the curve, the mixer); the controls use the full width below. Right hides everything (Points keeps Right for its points); the dials still adjust and the preview follows; any other key only brings the UI back. Detail has a sketch (a low sun over a hill: glow, halation, the ridge's edge for sharpness and clarity, grain specks, vignette corners), since Live View shows none of them before Save; Base shows Start from, Blend with, the share as a bar and the result's twelve colours | host (flow test, frames); camera pending |
| R2-11 | See-through keys follow the layout, round pictures unboxed (owner, 2026-12-07: "the UI elements are spread left to right, so you'd expect left and right to move between them"; "the round stuff doesn't need a box"). Left / Right the control (Colour: Hue, Saturation, Lightness; Left on the first: back to the tools), Up / Down the colour (else the control), the dials adjust, OK hides everything (the dials still adjust; any other key only shows it again), MENU the full panel (MENU again: the tools), INFO resets. The colour wheel and the grading wheel float on a faint glass disc, no box | host (flow test, frames); camera pending |
| R2-12 | One key model across Studio (owner, 2026-12-07: "consistency with what each button does ... pressing menu to go back"). A tool opens in Live View (see-through); INFO switches Live View ⇄ the full panel, as INFO cycles the camera's display; MENU is back one step everywhere (a tool → tools → library → the camera), Left the same where nothing lies further left; OK taps hide the UI (Points: add a point), a held OK resets the control (colour and mono), as a held OK resets on the camera. See-through is called Live View in the hints. [Key table](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md#one-key-model-owner-2026-12-07-consistency-between-screens) | host (flow test, frames); camera pending: that OK_HOLD reaches Studio |
| R2-13 | Restart while editing a recipe (owner, 2026-12-07, round-4b debug log, run `08EFA67A`): Studio open from 3.4 s, a restart at about 51 s moving between Base and Colour in the tool list; no log line, the NMI record empty, the optics worker idle, memory and stacks well inside (GUI task 16 KB, Studio's deepest key path about 1.7 KB). Not explained. Suspect, unproven: the heaviest frames for the camera's renderer (OpenVG; every glyph a path): up to 80 KB and 458 records against core's 96 KB and 512. Now a test budget of 400 records and 64 KB a frame (no page under a sheet, the White balance grid at two steps a cell, a lighter Colour overview), and debug cards log every frame's size (`studio: frame ...`) | host; camera pending (debug card) |

### Owner feedback, 2026-12-07 (round-5 card: no crashes)

Round 5 (b45) ran without a restart. Design consistency, next:

| # | Work | State |
|---|---|---|
| R3-1 | Base opens on the panel while every other tool opens in Live View: Base opens in Live View too | host (flow test); camera pending |
| R3-2 | Keys still mean different things on different screens: INFO opens a menu on the lists but switches views in a tool; OK applies, saves, chooses or hides. Options in the [design note](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md#round-3-keys-options) | owner, 2026-12-07: option A, INFO means "more" (menu or panel) everywhere and OK means "do it"; to do |
| R3-3 | One picture per tool across the summary (tool list), the panel and Live View: Colour has three (the wheel with moving dots, the page of bands, the Live View wheel), which is a lot to read between screens. Direction to choose ([note](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md#round-3-one-picture-per-tool)) | owner, 2026-12-07: one picture per tool, the same in the panel and Live View, except where two add something: Colour keeps both the wheel (summary) and the gradient rows (adjusting); to do |
| R3-4 | Text too small on many pages (Split tone's panel especially): a minimum of 14 px for anything read, 16 for names and values | host done: every label read on the Studio pages is 14 px or more (keycaps stay 12); camera untested |
| R3-5 | Split tone as one wheel with the shadows, midtones and highlights markers together (the split in one place), the same in the panel and in Live View | host done: one wheel with S, M, H markers in the panel (wheel right, controls left), the Tools list and Live View; camera untested |
| R3-6 | Colour wheel in Live View: replace the pie with the selected slice pulled out (owner, 2026-12-07: "not a fan of the pie"). Start from the Tools list summary wheel (owner: "something like this one ... the hue shift is really handy here"): each colour a dot moved round by its hue shift, a line from where the camera has it. Make better use of the area: larger colour shapes that fill the wheel, growing outward with saturation and brighter or darker with lightness, the camera's position a faint mark; the selected colour ringed. Use the same wheel in the Tools list summary, so Colour has two pictures in all (this wheel and the gradient rows, per R3-3). Keep one or two records per colour (frame budget). Design first, then build | host done: one wheel in Live View and the tools list: each colour a blob moved round by its hue shift and out by its saturation, larger when lighter, in its new colour, a line from a dot where the camera has it; the colour adjusted ringed in gold with a tick on the rim. The pie is gone; camera untested |

### Owner feedback, 2026-12-07 (round-6 card): design sprint

Round 6 (b46) ran without a restart. The owner asked for a whole-UI design sprint; the items below need design
decisions unless marked host work. Proposals in the [design note](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md),
"Round 4: design sprint".

| # | Work | State |
|---|---|---|
| R4-1 | Effects (vignette, glow, halation, grain) set in Studio showed neither in Live View nor in a picture taken. From the round-6 CORE.LOG: the recipe's effects reached the core ("effects of Color Creator 0: glow 4, halation 4, grain 3, clarity 4, shading -5"), but no still took them: neither the grain route nor the optics route ever saw the picture mode's effects in force (no "subject colour profile" or "job key 11" line), so the core did not count the picture mode as Color Creator, or a look was active, at those times. Grain alone also needs tile files in OMKIT\\GRAIN, absent on the card. The effects are stills-only by design: Live View cannot show them (Studio's Detail sketch now says "SHOWS ON PICTURES ONLY"). Core 0033 logs, at each still, the stored mode, Color Creator or not, the look, the owner and the effects in force: the next debug card answers it Static reading (2026-12-08, host): the effects reach a still only when the grain service's `prof_fx_now` gives them, and the round-6 log never says "the effects of the picture mode in force on its stills (job key 11)", so it gave nothing at any service step after the save, shot or not. It needs (1) CADCOLOR as the effects' owner (logged), (2) no film look active (no look owner is logged, so likely none), and (3) the picture mode read as Color Creator: no colour profile held (the log's "active profile 0") and setting 111 read as 11. (3) is the suspect: `drv_pm_is_cc` reads 111 through the firmware's raw reader from the core task, and the driver elsewhere reads settings on CPU 0 only ("the settings getter is called on CPU 0 only", pictprof.c `hue_base`). Core 0033 logs the stored mode, Color Creator, the look and the owner at each still; at the next build add the CPU and `prof_pm_mode` to that line. If the read is the fault, the fix is for the GUI task to note Color Creator in the shared block, as `sh->still` is noted | static diagnosis; the debug card's log to confirm |
| R4-2 | OK means confirm or go forward everywhere (choose, apply, next screen); never "hide". Opening the editor needs its own key (Right, as "Copy and edit" now). Breadcrumbs along the top so Left/Right as back/forward reads as a path | owner yes (2026-12-08); building. Done: in a tool OK is Done (back to the tools). No INFO or MENU long press reaches Studio (only OK has a hold), so hide is dropped and hold MENU is timed from MENU to its release. Also done: the path in the header ("New recipe › Split tone"); hold MENU opens Reset (R4-4) |
| R4-3 | Looks are read-only bases; Right on one should say plainly it starts a new recipe from it, not edit the look. Separate "choose to shoot with" (OK) from "start a recipe from" (Right). Own recipes edit in place | owner yes (2026-12-08); host done: on a look Right says "New recipe"; editing from a look is titled "New recipe", "From Portra 400"; your own recipes edit in place ("Edit"); camera untested |
| R4-4 | Edits save as you go: no MENU, MENU, Save to keep a change. Reset by holding MENU: the whole recipe from the tool list, one tool from inside it | owner yes (2026-12-08); host done for colour recipes: leaving a recipe saves its changes (your recipe in place, a look's as a new recipe under its automatic name), not applied; no Keep these changes? sheet. MENU acts on release; held 600 ms or more it opens Reset: "Reset <tool>" and "Undo all changes". OK on the tool list still saves and applies. Monochrome keeps the old sheet for now; camera untested |
| R4-5 | INFO opens a sheet but only MENU closes it: INFO must close what INFO opened | host done: INFO closes any sheet (MENU and Left still do); sheets now show "OK Choose, INFO Close"; camera untested |
| R4-6 | Studio colours (palette) out of the item's More sheet: that sheet is options for the selected thing; app settings go elsewhere | host done: a "Settings" row (owner, 2026-12-08: "call it Settings") ends the Recipes list, colour and mono; it opens Profile slots and Studio colours. An item's More holds only that item's actions; camera untested |
| R4-7 | Edit only in Live View: the panel goes; a tool opens on its Live View, and INFO cycles that tool's views only where a second one adds something (Colour: wheel by colour, then the gradient bars by H, S, L). The tool list keeps each tool's small picture. Supersedes R3-2's INFO = panel | owner yes (2026-12-08); host done: a tool opens on Live View; INFO toggles a tool's two views where it has two (Colour: Live View and the bars), else does nothing. Hide UI dropped (owner, 2026-12-08: "only toggle between two ... drop the hidden functionality"). The panel stays only as Colour's bars and the curve's Points mode; camera untested |
| R4-8 | White balance and effects in Live View (owner, 2026-12-08: "we should also show white balance and effects in the live view, no?"). WB: Studio writes the camera's WB only on apply (an OK press, FW-4), so Live View shows "Shows after Save"; a preview through the colour tables (a WB shift as a matrix in the ISP override Studio already uses for Live View) is likely possible. Effects: glow, halation, grain and clarity run on the still's job only (a CPU step per picture), far too slow for Live View's frames; vignette (the firmware's shading) may have a Live View path, to research. Options: preview WB in the tables; approximate vignette; a "Preview picture" key that takes nothing but shows one processed frame. Research (2026-12-07, host only): Studio's Live View block already carries GAMMA with per-channel deltas (split tone's path, `col_tone_deltas` into `col_put_gamma`) and a MATRIX part, so an A-B / G-M shift can be previewed as per-channel gains on top of the camera's own WB, the same as split tone shows now; a Kelvin change needs the camera's current WB to compute its ratio, which Studio does not read yet. Vignette: the atlas notes (nsud, Live GND, 2026-12-07) find the E-M5 III's Shade Effect multiplies photos by a stored 160 x 120 gain mask; whether that mask reaches Live View on the OM-5 II is to test. Built (host): while the draft keeps the camera's WB mode, Live View shows its A-B / G-M as the matrix's per-channel gains over the shift in force (read from the camera's cells), and the WB chip reads "Live"; a change of mode or Kelvin still shows after Save. A step is taken as 3/128 of a channel's gain, an approximation to judge on the camera. Vignette in Live View: still to test on the camera | WB preview host done; camera untested |
| R4-9 | Monochrome needs the same care (owner, 2026-12-08: "some TLC to the monochrome stuff soon"): Live View editing, OK Done, save as you go and hold-MENU Reset as colour now has; one picture per tool; the 14 px text floor on its pages | part done (host): in a mono tool OK is Done (on release; held, Reset as before); leaving a changed mono recipe saves it (in place, or a new "Mono NN"), not applied, no Keep these changes? sheet; a failed save keeps the draft ("Not saved"); its text is 14 px or more. Also done (host): a mono tool opens over Live View, its controls as chips along the bottom (Left / Right the control, Left on the first back to the tools; the tone curve at the middle right); hold MENU opens Reset (Reset <tool>, Undo all changes). A Monochrome Profile's settings are the camera's own cells, written only on Save (FW-4), so Live View shows the recipe in use until then and the chip says "Shows after Save". A real mono preview would need CADCOLOR's tables over a Monochrome Profile (today it lays none there): whether the camera's mono pass comes after the matrix and tone parts is a camera test. The R4-10 library changes are in R4-10 | host done; camera untested; a mono preview is research |
| R4-10 | Recipes and ingredients (owner, 2026-12-08): recipes are what you make; looks, the camera's modes, mono presets and ART filters are read-only ingredients a recipe can start from (ART filters: shoot only). Library as two halves, Recipes (Colour, Mono) and Ingredients (Looks, Mono, Camera, Art filters), the rear dial through the pages; OK shoots, Right edits a recipe or starts one from an ingredient. Proposal in the [design note](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md), "Round 5" Owner confirmed (2026-12-08: "all sounds good"). Host done: the library is two halves, six pages, stepped by the rear dial: RECIPES (Colour, Mono: New recipe first, your recipes favourites first, Settings last) and INGREDIENTS (Looks, Mono, Camera, Art: the film looks, the mono presets, the camera's own modes then its Picture Mode screen, its ART filters). An empty page (Art with no filter offered) is passed. OK reads "Shoot" everywhere; Right edits your recipe or starts a new one from a look or mono preset; on a camera mode or ART filter Right says "Shoot only". Each page comes back on the row it was left on. `[CADCOLOR] tabs` is gone (the old two- and three-tab layouts). Starting a recipe from a camera mode (Natural, Vivid...) is not built: the camera's per-mode settings are to read on the camera first; camera untested | host done; camera untested |


## 3. Recipes as ingredients

A recipe is one object: a base, its looks (two mixed by share today), colour and tone settings, and effects. Saved
recipes carry every field, even one the camera cannot render on a Colour Profile yet. A control is never shown as if it
worked when it does nothing.

| Work | State |
|---|---|
| Recipe format v2: effect fields (halation, glow: strength, radius, threshold) and WB mode/Kelvin in a new record section (tag 2); the archive is written as version 3 only when a recipe uses them, older modules keep a v3 library read-only; older copies load with defaults; Detail rows editable (noted "renders with the Film Look only"); the browser copy library reads and writes it | host |
| Mixing rules for effects: on/off from the larger share (B above 50 %, a tie goes to A), strengths blend by share (an effect that is off counts as 0), radius and threshold blend when both are on; WB mode from the larger share, two temperatures blend as Kelvin snapped to a camera step. C and browser on shared vectors | host |
| Halation and glow on Colour Profiles and Color Creator (raw mode 11): core patch 0023 (API 38, `prof_effects`) gives a profile's stills the film look's grain and optics route while it is the picture mode; CADCOLOR sends the strengths of the recipe a slot holds (on apply, a look replacing it, at start). Radius and threshold per recipe: steps -2..2 over OMKIT.INI's [optics] (a radius step scales the sigmas by a quarter, a threshold step moves it 16 codes of Y), one Detail row per effect (front radius, rear threshold); it refuses (the profile's own picture) whenever the route cannot run ([note](research/OM5II-CP-OPTICS-2026-12-06.md)) | host; not run in OM-Emu or on the camera |
| Paste from…: in a tool, copy only that tool's settings from another recipe (Portra's colour with Velvia's curve), as Lightroom's sync. INFO on the tool list → More → Paste <tool> from → Up, Down or a dial chooses the recipe, OK pastes into the draft (nothing saved until Save) | host (flow test, frames) |
| White balance in the recipe: Mode (Camera's, Auto, Daylight, Shade, Cloudy, Kelvin) and a Kelvin slider (2000–14000 K in the camera's 56 steps, orange → white → blue) in the WB tool, with A-B / G-M as fine tune; saved in the recipe and mixed. Save and apply writes the mode (setting 1578) and, for Kelvin, the temperature (1632) in the same press, the A-B / G-M shift into that mode's cells; CADWB then keeps it as the profile's WB. Camera 2026-12-07: Daylight was written as 18, which is Underwater; the mode numbers now follow setting 1578's descriptor (menu order: Daylight 6, Shade 8, Cloudy 7, Kelvin 9) | host (flow test); camera pending |
| Mixing monochrome recipes: the mono workspace's Base tool has Start from, Mix with (None or any entry) and its share (0–100 % in tens); the filter with its level and the toning come whole from the larger share (a tie: A), grain, Contrast, Sharpness, Shading and the tone points blend by share. C (`mono_mix`) and browser (`mixMono`, `mixRecipes` for two mono recipes) on shared vectors | host (flow test, vectors) |
| Blending two named stock modes, such as Natural and Vivid (needs measured stock renderings) | parked |

## 4. Colour and tone controls

| Work | State |
|---|---|
| Tone curve view over the camera's Highlights, Midtones, Shadows (−7..7) and Contrast: what you shape is what the camera applies. The workspace's Tone curve tool draws these (with Black and White points), now as a monotone cubic | host (frames); whether the drawing matches the camera's own curve is a camera check |
| A freeform tone curve: up to 8 points in the recipe (archive section tag 3, version 4 when used; C and browser), mixed by share; the Tone curve tool's Points row (Right edits, Up / Down a point, FRONT in, REAR out, OK adds or removes, a held OK resets). Published as the ISPB tone part laid over the camera's own tone (core patch 0022, API 37, `isp_camera_tone`), only once that is known, so Contrast and the sliders stay ([note](research/OM5II-FREEFORM-TONE-CURVE-2026-12-06.md)) | host (flow tests, frames); camera pending |
| Hue and lightness for twelve colours, colour mix, shadow, midtone and highlight tints, black and white points, white balance | built (CADCOLOR); colour accuracy on JPEGs not yet judged on the camera |

## 5. Original Caduceus features on OMKit

The legacy build's features (v0.2 and v0.3 alphas), carried over as OMKit modules:

| Feature | OMKit | State |
|---|---|---|
| Colour Profile 1–3, Monochrome Profile 1–3 | CREATPRF (upstream) | camera, 2026-12-05 |
| Looks from `LOOKS.BIN` | CADCOLOR | camera, 2026-12-05 |
| Twelve-colour hue and lightness tables | CADCOLOR, patches 0002, 0003 | camera, tables on; accuracy not judged |
| White balance per profile | CADWB, patch 0006 | camera, 2026-12-05 |
| Picture Mode open 30 s | CADPMTO, patch 0001 | camera, 2026-12-05 |
| Live ND32 / ND64 | CADND, patch 0011 (Live ND16 shoots as ND32 or 64) | built; camera pending. The camera still shows ND16 |
| ND32 / ND64 marks on the shooting screen | CADND 0.2, core patch 0021 (the Live ND16 mark picture shows ND32 / ND64, built at run time from the camera's own pictures; 0011's reader swap now also runs without CADCOLOR) ([note](research/OM5II-ND-MARKS-2026-12-06.md)) | built; OM-Emu only, camera pending. The Live ND menu and control panel cell may still say ND16 |
| Sharpness −5..+2 | patch 0009 | built; camera pending |
| Split toning, black and white points | CADCOLOR tints and tone | built; camera pending |
| Shading on Colour Profiles (Vignette) | CADCOLOR recipe field `RX_SHADING` (Detail › Vignette, -5..5), core 0023 `omk_prof_fx.shading` | built: no descriptor needed. The profile's still takes key 12's list already (grain driver); with a level it ends with the stock shading pass (`0x60391b8f`, callback `0x60391d48` → `0x60391649` reads the level at h+5588 and the map at h+14236), and a hook at the setup gate's key test (`0x6038a5ad`) writes flag 0x80000 and the level and passes the job as key 12 so the ART setup builds the map; the cleanup gate releases it the same way. Not with Bloom / Halation on the recipe (their own output pass). Since core 0025 no grain tile is needed (the list alone builds no texture), and CADCOLOR takes the grain service itself at start (`[CADCOLOR] effects = off` leaves it alone): before that, a Caduceus card without FILMLOOK had none of these effects. Static and host only; camera pending ([note](research/OM5II-CLARITY-SHADING-2026-12-06.md)) |
| C1–C4 custom-mode recall of Caduceus profiles | core 0027 (API 39 `pm_custom`, setting 41); CADCOLOR links a recipe applied under C1–C4 to that mode (`CUSTOM.DAT`), puts the base back on P or an unlinked C mode ([research](research/OM5II-CUSTOM-MODE-RECALL-2026-12-07.md)); menu recall not seen | host; camera pending |
| Effects route on a Caduceus card: core 0025 installs the grain service's hooks without tiles; CADCOLOR asks for the service at start. Glow, halation and clarity need `[optics] layer = on`: on in the camera card from 2026-12-07 (owner) | host; camera pending |
| Clarity | CADCOLOR recipe field `RX_CLARITY` (Detail › Clarity, -5..5), core 0023 `omk_prof_fx.clarity` | built: the optics layer's PAIR route blends the picture with its blurred luminance layer (way 2: + the inverted layer for crisper, the layer for softer; gain 64 a step); only on a recipe without Bloom / Halation. Host only; camera pending (edge overshoot on a test chart) ([note](research/OM5II-CLARITY-SHADING-2026-12-06.md)) |
| Colour grain on Colour Profiles | CADCOLOR recipe fields `RX_GRAIN`, `RX_GRAIN_COLOUR` (Detail › Grain: front strength Off..High, rear its colour), core 0023 | built: mixed by share, archived (format v2), sent with the profile's effects (chroma = colour × 1024 / 3). Host only; camera pending. Clumped colour grain not established ([note](research/OM5II-CP-COLOUR-GRAIN-2026-12-06.md)) |

## 6. Release

| Work | State |
|---|---|
| Migration of legacy cards: `tools/migrate_legacy_card.py` copies `OM5MOD/LOOKS.BIN` to CADCOLOR and adds your own looks to Studio's archive as recipes; what a legacy build kept in the camera cannot be read from the card ([note](docs/RETURN-TO-STOCK.md)) | host |
| Return-to-stock check: `tools/return_to_stock.py` (files to delete, data to copy off, no firmware image, stock values in looks, recipes and CADWB records) | host; a camera return pending |
| Card-only loader tooling archived (`tools/archive/card-only-loader/`); `loader.s`, card format 2 and the base-id tooling stay while `check.py integration`/`full` and `patch.py` use them | owner decision on the rest |
| First OMKit-based alpha: [draft notes](docs/RELEASE-NOTES-DRAFT.md); needs the camera re-tests, the open crashes and the owner's approval. Install guide: [INSTALL-OMKIT.md](docs/INSTALL-OMKIT.md) | draft |

## Later (owner, 2026-12-06)

- **Core scope.** Make core changes as Studio needs them, even while Caduceus maintains its own patches. Once Studio is
  complete, refactor:
  - which services stay in core (loading, logs, settings, firmware hooks and their checks, shared building blocks);
  - what moves to modules;
  - how Studio meets OMKit's film look;
  - what goes upstream to OMKit.
- **Settings model A** stays (2026-12-05): the camera stores Natural, and Caduceus profiles are virtual picture modes.

## Later: camera features (owner, 2026-12-07)

Unrelated to Studio; after it. From nsud's research in the [atlas](https://github.com/xulfr/om-firmware-atlas)
(Oly Firmware Notes, round 31, retrieved 2026-12-07). Nothing is built; each needs its own feasibility note first.

| # | Item | Notes | State |
|---|---|---|---|
| L-1 | Live GND | Stock OM-5 II 1.1 carries Live GND's settings and UI only; the shooting API methods are empty stubs. The OM-1 II and OM-3 merge 2^k shorter frames, then apply a gain that fades in along a line you place; their TruePic X gain curve has no equivalent here. nsud's proposed port reuses the Live ND capture with its own gain pass; the E-M5 III's Shade Effect, a stored 160 x 120 gain mask applied to photos, is a possible home for a GND at any angle (to check on the OM-5 II), with a data-only camera test proposed. Caduceus already has Live ND work to build on (CADND, patch 0011) | research |
| L-2 | Subject detection | Stock OM-5 II 1.1 has AI subject detection AF as dormant code (code and menu present, not reachable). nsud runs their own engine program and bird model on OM-5 II-based test firmware: 14.4 ms a pass at 480, 35 to 41 passes a second beside Live View, bit-exact on the camera, the AF point following a detected bird in C-AF; re-finding a lost subject is in progress. Neither the firmware nor the model is published. Supersedes the parked [bird detection feasibility](research/OM5II-BIRD-DETECT-FEASIBILITY-2026-11-28.md) as the starting point | research |

## Closed or parked

| Line | State |
|---|---|
| Legacy builds v0.2.0-alpha1 to v0.3.0-dev14 (flashed, card format 2) | closed: camera-driven fixes only, no new features |
| Card-only loader v0.4.0-dev1..dev3 (`claude/om-5-caduceus-continuation-radpvn`) | closed, never flashed |
| [OMKit conversion roadmap](docs/OMKIT-CONVERSION-ROADMAP.md), phases 0–8 | done or folded into this page; its rules for `omkit/` still apply |
| [Studio implementation plan](tools/profile-studio/IMPLEMENTATION-PLAN.md), [Profile Studio handoff](tools/profile-studio/ROADMAP.md) | done (CADCOLOR 0.7); what remains is here |
| [OM-3 parity roadmap](docs/OM3-PARITY-ROADMAP.md), [v0.2.0 plan](docs/V0.2.0-PLAN.md), [next-session note](docs/NEXT-SESSION-2026-11-29.md), Codex handoffs ([shelf](docs/CODEX-SHELF-ON-OMKIT.md), [full screen](docs/CODEX-FULLSCREEN-HANDOFF.md)) | superseded |
| Colour grain experiment (`claude/cp-grain-experiment`) | parked; folded into section 5 |
| LookLab Cube stacks (`looklab-cube-groundwork`, one commit not merged) | parked |
| Original OM-5 (E144) transplant pre-alpha ([note](docs/OM5_PREALPHA.md)) | parked |
| Bird detection autofocus ([feasibility](research/OM5II-BIRD-DETECT-FEASIBILITY-2026-11-28.md)) | parked |

Remote branches whose work is already in this branch can be deleted by the owner; none is deleted from a session.
These have unmerged commits:
- `claude/cp-grain-experiment`
- `claude/om-5-caduceus-continuation-radpvn`
- `looklab-cube-groundwork`
- `claude/v0.3.0-alpha1`
- `claude/v0.3.0-alpha1-dev14`

## Community handover

Keep builds reproducible (`omkit/expected.json`) and upstream attribution intact, and keep the emulator's limits
visible. Contributions should include commands, hashes and evidence. Report camera observations separately from
emulator observations.
