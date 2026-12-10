# Next camera day: what to check (round 13, written 2026-12-10)

Everything below is host-built only. None of it has been on a camera. The owner flashes nothing: these are card files
(the `OMKIT` folder) on top of the loader already on the camera. Use the **debug** card throughout: the answers are in
`OMKIT/LOG/CORE.LOG`.

Build and pack (host, the owner asks first): `python3 omkit/build.py OUT --check` (it builds the debug core
too); then `python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip` and again
with `--debug-core OUT/OMKit/build/debug/CORE.BIN` for `card-debug.zip` (log_level debug, and `[debug] enabled = on`: a
RAM log that outlives a restart). This note goes in each ZIP as `CAMERA-TRIAL.md`. Keep the recipes: copy
`STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT` and `STYLE.DAT` from the old card's `OMKIT/CADCOLOR`.

## 1. Color Creator is raw 9 (core 0042): effects, tables and settings (R4-1)

Round 12's log: every shot said `stored mode 9 (Color Creator 0)`. The core looked for 11, so nothing of a recipe
reached Color Creator: no glow or halation, no colour tables, no saturations or tone. Core 0042 looks for 9.

- Studio: apply a colour recipe with strong, easy-to-see changes (one colour's Hue +7, Saturation +2 on two colours,
  Contrast +2) and glow 4, halation 4. Wait more than 10 s after power-on. Take two stills of something bright on dark.
- Expected: Live View and the stills show the colour changes; the stills show glow and halation.
- Log lines wanted: `profiles: shot N, ... its picture mode M, Color Creator values K` (M should be 9, K counts the
  stills that took the recipe's saturations and tone) and `shot N effects: ... (Color Creator 1) ... in force 1`.
- If Live View or the stills look wrong (colour noise, a hang), note it: Color Creator's own renderer now gets the
  recipe's cells for the first time.

## 2. Studio crashes (round 12: three, scrolling Looks, Art and across the pages)

All three came 3-5 s after Studio opened soon after power-on (3.0-5.4 s); the run that opened it at 10.6 s lasted
3 minutes. Each crash came right after a Studio frame was drawn.

- A: power on, open Studio at once (control panel), scroll Looks then Art for 30 s. Repeat three times.
- B: power on, wait 15 s, then the same. Repeat three times.
- After each restart leave the camera on 10 s at the next start (the run before's last 20 lines go in the log).
- Rename `CORE.LOG` after A and after B (`CORE-A.LOG`, `CORE-B.LOG`).

## 3. Studio changes (CADCOLOR 0.13)

- [ ] No "Caduceus" banner: the top row is RECIPES | INGREDIENTS (rear dial), a line, then that half's pages (front
      dial). Each half comes back on the page it was left on; Up / Down move in the list.
- [ ] Colour wheel (Colour tool over Live View): the twelve colours evenly spaced, Yellow at the top.
- [ ] A built-in Look opens with WB mode Daylight (was "Camera's"); applying it sets the camera's WB to Daylight.
- [ ] On Color Creator, in a recipe's tool over Live View: Saturation, Contrast, Sharpness, Shadows / Midtones /
      Highlights show "Live" and change Live View before Save (up to about a second late). Leaving the tool without
      saving puts the applied recipe's back.
- [ ] Mono recipe, Filter or Toning tool: Live View turns grey with the filter and toning, chip "Live" (on by
      default now; `[CADCOLOR] mono_preview = off` turns it off).
- [ ] Effects (glow, halation, grain, clarity, shading, graduated ND) say "Stills only": they are processed on the
      still, not in Live View.

## 4. Boot (as round 12)

- Power on, wait 10 s, half-press, take one still. Three times. Lines: `boot: ready at ...`, `boot: first still at ...`.

Order if time is short: 1, then 2A, then 3.

Report: what was done, the ZIP hash, and the logs. Nothing here is a release.
