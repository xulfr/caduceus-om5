# Next camera day: what to check (round 15, written 2026-12-10)

Everything below is host-built only. None of it has been on a camera. The owner flashes nothing: these are card files
(the `OMKIT` folder) on top of the loader already on the camera. Use the **debug** card throughout: the answers are in
`OMKIT/LOG/CORE.LOG`.

Build and pack (host, the owner asks first): `python3 omkit/build.py OUT --check` (it builds the debug core
too); then `python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip` and again
with `--debug-core OUT/OMKit/build/debug/CORE.BIN` for `card-debug.zip` (log_level debug, and `[debug] enabled = on`: a
RAM log that outlives a restart). This note goes in each ZIP as `CAMERA-TRIAL.md`. Keep the recipes: copy
`STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT` and `STYLE.DAT` from the old card's `OMKIT/CADCOLOR`.

## 0. Round 14 read (host): what changed for round 15
- Blacks crept down a step a second and went on after Studio closed: core 0045. The core took the gamma Studio had
  published for the camera's own, so Studio laid its curve over itself at every publish (the log: tables republished
  every 1.1 s from 60 s to 131 s with no key).
- Controls (owner round 14): the D-pad moves, the dials change, MENU goes back on its press (on its release it did
  nothing on the camera). Left/Right along a row of controls (Base, Split, WB, Tone, Mix, Colour's H S L, mono's
  tools); Up/Down down a column (Detail, the colours, the tools). Curve points: OK on Points, Left/Right a point, the
  front dial moves it in, the rear out, MENU out.
- Reset: INFO on the tools, first row "Reset <tool>" (hold MENU never reached Studio).
- The camera's WB is read in OK/INFO presses only (round 14 logged a refused read at every key).
- Check: Blacks to -7 is immediate, stops when the dial stops; no `values read only` lines while editing.

## 1. Effects on Color Creator (core 0044) - round 13: none seen
Round 13's log: the optics worker did "0 requests done" and grain said "job key 11", while Color Creator's stills are
job 9. Core 0044 gives Color Creator's effects job key 9.
- Color Creator, a recipe with Glow 5, Clarity 5, Vignette 5, a GND: take a still. Expect the effects in the JPEG.
- Log: `job key 9`, and the optics worker's requests done above 0.

## 2. Edit = in force, saved as you go (CADCOLOR 0.15, owner round 13)
No Save or Apply step. Each change shows over Live View at once and is in force on Color Creator. It is saved to the card
when you leave a tool (MENU) or the visit ends (half-press). One card write per tool visit, not per step.
- Into Colour: Up/Down = colour, Left/Right = value, rear dial = H/S/L, MENU = back. Left never leaves the tool.
- Every other tool: Up/Down = row, Left/Right = value, dials adjust, HOLD OK = reset that control, MENU = back.
- Curve: on Points, OK opens Points mode over Live View (Up/Down a point, Left/Right and the dials move it,
  OK add/remove, MENU done).
- Change Contrast and Saturation: Live View follows at once (chip "Live").
- Half-press mid-edit, then INFO again: expect the same tool over Live View (no full-screen panel), the change kept.
- Power off and on: the change still there (saved), the recipe in force.
- A built-in look edited: becomes a new recipe on the first MENU back; later edits save into that one.
- Library full: "Not saved: too many recipes", the change still in force.
- Hold MENU in the workspace: the Reset sheet (this tool / every change back to the recipe as opened).

## 3. White balance (FW-4: the camera takes it only in an OK or INFO press)
- WB tool, change Mode or Fine tune: chip "INFO sets the WB"; press INFO. Expect the camera's WB to change.
  Log: `wb: mode N written, the camera reads N`. **Report the numbers** (Daylight 6, Shade 8, Cloudy 7 are inferred).
- OK anywhere in a tool also sends it. A half-press straight after a WB change: the recipe keeps it; the camera's WB
  follows at the next OK/INFO in Studio, or when the recipe is applied from the library.
- Library OK on a look: Daylight written (round 13 used the camera's WB by mistake).

## 4. Live Color Creator values (round 13: refused every time)
Saturation beyond +-2 made the core refuse the whole set (`its camera settings not given (-1)`). Now clamped.
- Edit Saturation/Contrast/Sharpness on Color Creator: no `not given` lines; Live View follows.

## 5. Next card only: mono in Color Creator (R5-9 experiment)
Not on the round-14 cards. When asked: `[CADCOLOR] cc_mono = red` in OMKIT.INI. Color Creator then renders black and
white through Studio's tables. Shoot a JPEG and a RAW: is the JPEG clean grey (no colour tint, no blotches in the sky,
skin smooth)? The RAW stays colour. Log: `experiment: Color Creator in monochrome, filter red`.
If clean: remove `cc_mono`, set `[CADCOLOR] mono_home = cc` (0.17). OK on a Monochrome recipe then stays on Color
Creator (log `color creator: monochrome <name>`); a colour recipe after it is colour again; power off and on keeps it.

## 5b. Next debug card only: touch (R5-7, core 0046)
`[debug] touch = log` in OMKIT.INI. Log: `touch: gestures logged`. On the shooting screen, in the camera's own menus and
with Studio open: tap each corner, slide left and right, long-press, double-tap. Each gives `touch: gesture <code> at x,
y ... on cpu N`. Is x, y the screen (0..719, 0..479) and the right way round with the screen flipped out? Nothing should
behave differently with it on.

## 5c. Next card: the new tool screen (CADCOLOR 0.18, R5-13 phases 1-3)
In a tool over Live View: the tools down the left as icons, the one in use marked; one panel on the right from the top,
titled with the tool and, in gold, the control and its value (Colour: the colour too). No Live chip, no keys pill; when
the picture is not the change (WB before OK/INFO, effects, Color Creator cells) a small gold note at the bottom left.
- Rail: Left from the first control (Detail: any) puts the rail's edge gold and the tool's name beside it; Up/Down
  changes tool, the name following; Right, OK or a dial goes back into the controls; MENU the tools list. Does the
  name ever stay after leaving the rail?
- Gradient sliders: each bar shows what moving it does (a colour's hue / saturation / lightness, Kelvin, fine tune,
  tints, balance, the tone bands' greys, the mix channels); a round knob, a dim tick where it started. Readable in sun?
- Views (INFO the next, kept per tool, shown by the switch under the title): Colour one colour / all colours / wheel;
  Split sliders / wheel; WB sliders / grid; Tone curve / sliders. Base: cards and the amount; Mix one view. Detail
  scrolls its sliders about the one adjusted (arrows where there are more). Monochrome's tools the same way (rail,
  title, sliders, filter and toning as chips). Compare with research/r5-11-mockups/idea-11-all.jpg.
- Any lag drawing (the heaviest frame is about 345 records, all colours)?

## 6. Still open
- R5-2 crashes soon after power-on (round 12: Studio opened 3.0-5.4 s after power-on, died 3-8 s later, each right
  after a Studio frame; opened at 10.6 s it lasted 3 minutes). A: power on, open Studio at once, scroll Looks then Art
  30 s, three times. B: wait 15 s first, the same. After a restart leave the camera on 10 s. Rename the logs
  `CORE-A.LOG`, `CORE-B.LOG`.
- R4-12 restarts in the Art list.
- Round 13's restart at ~21 s had no Studio activity before it (as R4-12).
