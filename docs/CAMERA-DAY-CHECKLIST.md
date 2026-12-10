# Next camera day: what to check (written 2026-12-10)

Everything below is host-built only. None of it has been on a camera. The owner flashes nothing: these are card files
(the `OMKIT` folder) on top of the loader already on the camera. Use the **debug** card for items 1–3: their answers
are in `OMKIT/LOG/CORE.LOG`.

Build and pack (host, the owner asks first): `python3 omkit/build.py OUT --check` (it builds the debug core
too); then `python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip` and again
with `--debug-core OUT/OMKit/build/debug/CORE.BIN` for `card-debug.zip` (log_level debug, and `[debug] enabled = on`: a RAM log that outlives a restart). This note goes in each ZIP
as `CAMERA-TRIAL.md`. Keep the recipes: copy `STUDY2A/B.DAT`,
`MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT` and `STYLE.DAT` from the old card's `OMKIT/CADCOLOR`.

## 1. Boot (R4-13; core 0035-0041, CREATPRF 1.8, CADCOLOR 0.12)

- Power on, wait 10 s, half-press, take one still. Do it three times.
- Send `CORE.LOG`. The lines wanted:
  - `boot: ready at N ms; the camera's own start ended at F ms; core from C: log, store, hooks, modules [...]`
  - `boot: first half-press seen at ...` and `boot: first still at ...`
  - `CREATPRF: N pictures set in ... ms of work, ... ms after the first`
  - `optics: the layer set up at N ms for the first effects that need it` (only once a recipe with glow, halation or
    clarity is in force; never without one)
- Look for: strip icons right after start (they now appear within a few seconds of ready, not before it), drawn as
  before (CREATPRF 1.8 packs them; no `packed data damaged` warning in the log).
- Compare with round 10: ready 1.55 s after the camera; CREATPRF load 124 ms (now a 27 KB file, was 72 KB) and init
  371 ms; CADCOLOR load 161 ms and init 85 ms (now fewer file opens).

## 2. Effects on stills (R4-1)

- Studio: a colour recipe with glow 4, halation 4, clarity 4 on Color Creator. Take two stills, more than 10 s after
  power-on (before that the layer and its worker are not up: by design).
- Send `CORE.LOG`. The line wanted: `profiles: shot N effects: cpu ..., pm mode ..., stored mode ... (Color Creator
  ...), look ..., owner ..., in force ...`. `in force 0` with `Color Creator 1` points at the owner or the look;
  `Color Creator 0` with Color Creator on the dial points at the mode read.

## 3. Restart while scrolling Art filters (R4-12)

- Camera's own Picture Mode list (not Studio): scroll the Art filters for 30 s. Repeat with, in `OMKIT/OMKIT.INI`
  under `[modules]`, `CADCOLOR = off`, then `CADPMTO = off`, then `CREATPRF = off` (one at a time, the others on).
- Note which run restarts. Send each run's `CORE.LOG` (rename each, e.g. `CORE-cadcolor-off.LOG`, before the next run).
- Use the debug card for this. After a restart, leave the camera on for 10 s at the next start: its log then holds
  `debug: the run before ... did NOT end with a power-off` and that run's last 20 lines (`debug: < ...`, core 0041),
  even when the restart left nothing on the card. No computer needed. If those lines say "no RAM log of a run
  before", the restart cleared the RAM too: say so, it narrows the cause.

## 4. Studio (host done since round 8: R4-2 to R4-11, L-1)

One pass, release card is fine:

- [ ] OK confirms or goes forward everywhere; Right on a look says "New recipe" (R4-2, R4-3).
- [ ] Leaving a recipe saves it; hold MENU opens Reset (R4-4, R4-9 mono too).
- [ ] Experiment, add `mono_preview = on` under `[CADCOLOR]` in `OMKIT/OMKIT.INI`: in a mono recipe's Filter or Toning tool, Live View turns grey with the filter's and toning's effect, chip "Preview (test)"; compare with the photo after Save; off again on leaving (CADCOLOR 0.10).
- [ ] INFO closes any sheet INFO opened (R4-5).
- [ ] Settings row at the end of Recipes: Profile slots, Studio colours (R4-6).
- [ ] A tool opens on Live View; INFO toggles its two views only (R4-7, R4-11 colour bars over Live View).
- [ ] WB shift previewed in Live View (R4-8); with the camera on Daylight, choosing Shade or a Kelvin in the WB tool
      warms or cools Live View before Save (CADCOLOR 0.9; approximate: compare with the photo).
- [ ] Rear dial: RECIPES (Colour, Mono) and INGREDIENTS (Looks, Mono, Camera, Art) (R4-10).
- [ ] Debug card: scroll the Colour recipes list and the Looks page for 10 s each. The log's `studio: frame ...`
      lines now end `built in N ms, shown in M ms` (CADCOLOR 0.12): that is the list's frame time.
- [ ] Graduated ND (Detail): row order; a still with it on (L-1).

## 5. New in CADCOLOR 0.8 to 0.12

- [ ] Studio opens from the control panel and with INFO on a Colour Profile, as before (the old compact shelf is gone).
- [ ] Open Studio within 2 s of power-on, Mono page: presets only, a mono save says "Library read only". Close, open
      again: your mono recipes are there.
- [ ] Studio colours chosen in the camera (`STYLE.DAT`) are back after a restart.
- [ ] Optional: `[CADCOLOR] studio = off`: no Studio, the last applied recipe still on stills.

Order if time is short: 1 and 2 (debug card, 5 minutes), then 4 on the release card, then 3 (the longest).

Report: what was done, the ZIP hash, and the logs. Nothing here is a release.
