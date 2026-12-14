# OM-5 firmware development handover

## Current task and copy-paste prompt for Claude

```text
Continue xulfr/caduceus-om5 on main (or the branch the session names; merge it
from there). Pull first. Read AGENTS.md, then ROADMAP.md (the one roadmap) and
docs/BOOT-PRIORITY-PLAN.md. State at 2026-12-11: round 15 on the camera (no
crashes; R5-13's tool screen right; touch log read, research note). Since then
host only: CADCOLOR 0.19 (R5-14: one rule for the keys in a tool - rear dial
the tool, Up/Down the panel's parts incl. the view switch, the colour row and
each bar of a pair, Left/Right along rows else the rail, front dial the part);
core 0047/0048 (round 16/16b: touch over Studio hung the picture mode
screen under it - no crash, core ran on; 0048 holds touch back over a
whole-screen drawing by default, [core] touch = hold | pass).
Open, in order:
1. Round 18 camera check (docs/CAMERA-DAY-CHECKLIST.md): B the half-press
   crash (core 0049), A the keys, then the round 14 items (1-5) unconfirmed.
2. R5-7/R5-12 touch: from B's log, the GUI route for OMK_EV_TOUCH (a drawing
   shows only after a GUI-task repaint); studio_touch is ready.
3. R5-2 Studio crashes soon after power-on: test A/B on the debug card.
4. R4-12 restarts in the camera's own Art list: module-off test.
R4-14 OMKit 0.3.0: owner says stay on 0.2.0.
Card-only, no loader changes, no force-push, no PR. Build only when the owner
asks; run only the quick flow test plus renders. Report tests, hashes and what
needs the owner's camera.
```

**2026-12-14 (round 36: the tool panels redesigned, owner).** Four rounds of mock-ups (`tools/design`-style HTML in the
scratchpad; final sheet `trial/panel-mockups-final.png`, not committed). CADCOLOR 0.44 (R5-39): studioui.c `g_head`
(views as icons, `g_views`), `g_footer` (context + dial legend), `g_row`/`row_hit` one-line controls, `g_column` (the
trash column: Colour All/Wheel H S L, Split H M S); keys in cadcolor.c `ws_has_column` (Left onto it, Up/Down, Right
back), `ws_stops` for Tone curve (curve + Contrast, `tone_pt`) and the WB grid (Kelvin + grid); Points row removed
(workspace.c). 0.45: `draw_mono_live` and `draw_stock_ed` the same (`g_title`/`g_slider` removed; a stock choice its places on
the line, `row_hit`). 0.46 (owner review): `FS_*` type scale, `g_lw`/`g_vw` group widths, `sector_before`, notes trimmed,
the tint's auto-strength 3 removed (cadcolor.c CK_PAIR and touch). 0.47: `v_detail_grain`/`grain_swatch` (Detail with
effects off: Sharpness, Grain strength, type tiles; touch in studio_touch HIT_CTL p WP_GRAIN_TYPE). Checklist V.

**2026-12-14 (round 34 read; round 35 cards).** Trash never reached Studio: in the picture mode screen's action table
the Delete word (0x61234464 = 0x60ed6476) calls past core's key hook. Core 0069 points it at the hook during a visit
(`drv_pm_trash_route`, back at end/revoke). CADCOLOR 0.43: every trash press a step (no release comes; held Live View
gone) - Colour One view H/S/L highlight, All/Wheel tabs, Split bands; WB grid front A-B, rear G-M, F/R dial signs;
`step()` holds apply/commit jobs while `card_busy`. Stuck power-off (run 6D719B4C): a recipe saved during app 0x200c;
core 0068 makes 0x200c/0x2001/0x2002 transient UI states. Cause not proven. Checklist U, ROADMAP R5-38.

**2026-12-14 (round 33d read; round 34 card).** Freeze then reboot (run FD5EAC05, owner: Kodachrome edited, back, OK
again, froze on the control panel): Studio's full screen starting from the control panel 1.2 s after CREATPRF set its
40 pictures, late (52 s, 156 waits under Studio's screens). Same as DC0A58E6, R5-28, R5-2. Camera card now
`[CREATPRF] pictures = boot` (R5-37, checklist T). CADCOLOR unchanged (0.42). Mechanism unknown.

**2026-12-14 (round 33d: switching reviewed as a whole, owner).** Owner, after 33-33c each fixed one case: "can we
not review the code". `switch_matrix` (test_studioflow.c, R5-36): 9 modes x 39 strip paths x 6 ways out x 1-2 entries,
3042 cases, one set of rules. CADCOLOR 0.42 fixes what it found: `found_mode` (a lend left by sleep/power-off is the
mode lent from, given back as the next visit opens), `library_focus` gives the lend back on the found kind, sleep and
power-off adopt as a half-press (`shelf_over`), `mono_apply` to shooting when the mode changed, INFO on the strip
takes a stale lend's profile. Checklist S; TEST-PLAN round 33d.

**2026-12-14 (round 32 read; round 33 cards).** Log: on a fresh store `pm_stock_now` did not know the stock mode
until the camera's own screen drew it (Studio stands in for the panel's drawing), so `sp_follow` returned (from ~0u):
Stock scrolled without showing modes and a half-press kept nothing; Vivid (UI 0) was never known; Color Creator in
force (`OMK_PROF_CC`) gave no `stock_item_now`, so Studio landed on the first look. Core 0066: `drv_pm_ui_mode` falls
back to the firmware group read of 111 (`drv_setting_get`, CPU 0), ~0u not known. CADCOLOR 0.39: `STOCK_CC` in
`stock_item_now`/`sp_follow`; stock list traced in one line. Core 0067: 60 lines of a restarted run. The restart
(run DC0A58E6) is open: R5-35, checklist R. CADCOLOR 0.40 (33b): `cp_lend` lends from any mode found
(`cp_lent_from`: Natural, stock, CC), `cp_give_back` selects it again; before, over i-Enhance nothing was lent. 0.41 (33c): also from a profile of the
other kind (Hard Mono over Portra 400). Freeze F1504CCD: app 5101 stuck 30 s after a half-press (checklist R 6).

Earlier: 2026-12-08, the 12-10 boot work and 12-11 up to round 15 are in
[docs/archive/HANDOVER-2026-12-10.md](docs/archive/HANDOVER-2026-12-10.md); 2026-12-06 and 12-07 (Color Creator home, recipe format v2, effects, C1-C4 recall, Studio redesign
steps 1-11, the restarts) are in [docs/archive/HANDOVER-2026-12-07.md](docs/archive/HANDOVER-2026-12-07.md).

The previous handover, covering alpha8 through v0.3.0-dev14 and the camera history, is
[docs/archive/HANDOVER-2026-12-03.md](docs/archive/HANDOVER-2026-12-03.md). Read it for older camera results and
the reasoning behind earlier decisions.

## Camera baseline

- **v0.2.0-alpha1** (E148 1.1, `c3bc45c`): the owner reports it works (20 November).
  [Release notes](releases/v0.2.0-alpha1/README.md).
- **v0.3.0-dev9 / dev10 / dev11**: boot and work on the camera (owner, 2 December), with every GPU drawing present.
- **v0.3.0-dev12–dev14**: not camera-tested ([dev14](releases/v0.3.0-dev14/README.md), package `bebe5651…c7a8`).

## Frozen card-only loader work

The separate v0.4.0-dev3 loader candidate is documented in [its README](releases/v0.4.0-dev3/README.md) and the [lock diagnosis](research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md). Its physical diagnostics remain pending. Current Studio work uses the already installed OMKit loader.

Portable shelf C (Codex): `firmware/om5ii/cardblock/c/shelf/`, preview in `tools/shelf/` ([guide](tools/shelf/README.md)).

## Direction: Caduceus on OMKit (owner, 2026-12-05)

- [Conversion roadmap](docs/OMKIT-CONVERSION-ROADMAP.md): OMKit's loader and core, Caduceus features as modules,
  the shelf as the interface. The card-only loader below is **frozen** (camera-driven fixes only).
- Owner decisions (2026-12-05): settings model **A** (camera stores Natural; virtual profiles); OMKit contacted, no
  reply yet; dev3 not flashed. Keep porting; the owner will camera-test a later build. Watch start-up time.
- Spike evidence (OM-Emu and host tests only): [report](research/OM5II-OMKIT-SPIKE-2026-12-05.md),
  [omkit/](omkit/README.md).
- **Camera (OMKit), owner 2026-12-05:** [test 1](research/OM5II-OMKIT-CAMERA-1-2026-12-05.md): card `cards/camera.ini`
  (69b1d81) works: CREATPRF, CADPMTO, looks, WB per profile. Open: legacy resource component still flashed (reflash
  official 1.1, then OMKit's file).
- **Built:** [omkit/](omkit/README.md) lists every patch (0001-0027) and module with its evidence; designs
  [G1](research/OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md), [phase 6](research/OM5II-OMKIT-PHASE6-DESIGN-2026-12-05.md),
  [phase 8](research/OM5II-OMKIT-VIRTUAL-SETTINGS-2026-12-05.md); the full-screen history in
  [the diagnosis](research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md). Card ZIP: `pack-card.py`.
- Shelf UI: Codex's branch is merged here; Claude carries it on. Hand Codex nothing (owner, 2026-12-05).

## How things fit now

- **The base build:**
  - `python3 tools/oly_patch.py firmware/om5ii --stock STOCK --out BUILD --decoded`;
  - `firmware/om5ii/patch.json` holds one assembly group, `base`, linked by `base.ld`.
  - After changing `data_edits`, `resource_aliases` or `base.s`, run `python3 tools/base_id.py --write`. The
    static rules check it.
- **The card file:**
  - `python3 tools/mkcardblock.py --build BUILD [--release NAME]` writes `BUILD/card/OM5MOD/CADUCEUS.BIN`,
    `BUILD/card.json` and `BUILD/assembly/card/patch.elf`, which the emulator tests read for symbols.
  - New code goes to `firmware/om5ii/*.s` or `cardblock/*.s`.
  - A section at a main-image address becomes a table entry. A hook may be at most one jump or call inside one
    16-byte line, and must not overlap the base or a range stock writes.
- **Releases:**
  - `python3 tools/mkrelease.py NAME BUILD STOCK` makes a base release.
  - When a release with the same base id and package exists, it makes a card-only release instead (or use
    `--card-only`).
  - `patch.py --release NAME` checks the card file the way the loader does.
- **Emulator:**
  - `tools/dev/sess.mjs` auto-starts the loader for `…/decoded/0100.bin` (turn it off with `--no-loader`).
  - It puts the build's card file on the emulated card unless the `--card` folder has its own, or `OM5_NO_CARD=1`
    is set. It also adds `GPU.TXT` 0 unless the folder has a switch.
  - The loader's diag word is `0xa377ff08`: 14 done, 13 installed, 2 crash marker, 3 no medium, 4 update file,
    5 no file, 6 too large, 7 another base, 9 CRC, 10 table, stock bytes or over 512 hooks, 11 init refused,
    12 busy. The last lock's counter readings and attempts left are at `0xa377ff20..2b`.
- **`check.py full`:**
  - Needs `OM5_STOCK` (for example `generated/stock/OLY_E_148_1100_0000_0000.BIN`) and `OM_EMU_DIR`.
  - It runs the unit tests, the strict build, `run_emulator` and the audit.
  - The dedicated runners (`tests/run_*.py --emu … --build …`) are separate. List: [docs/TESTING.md](docs/TESTING.md).

## Rules that bind this work

- The owner does all flashing.
- Never claim anything is camera-tested without the owner's evidence.
- No releases without explicit approval.
- Never force-push.
- Do not distribute stock or full patched firmware.
- Do not weaken the installer's safety checks.
- Keep this file to about 150 lines.

## Development

- Tools:
  - GNU `mn10300-elf` binutils 2.42;
  - OM-Emu `xulfr/om-emu`, branch `fix/e148-ipi-stride` (`bdb3347`, node 24);
  - the official E148 1.1 file (SHA-256 starts `9de5d77e`; `tools/fetch_stock.py E148`).
- Ghidra: `python3 tools/ghidra/cache.py ensure` ([workflow](tools/ghidra/README.md)). For cross-body questions,
  use the Atlas workbench (AGENTS.md).
- [AGENTS.md](AGENTS.md), [docs/INDEX.md](docs/INDEX.md), [docs/TESTING.md](docs/TESTING.md).
