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

**2026-12-12 (round 26 read; round 27 cards).** Fresh card (no CORE/CREATPRF store) = plain Natural, so the strip
had no Colour Profile to write a look's cells into until the first OK (the owner's "first boot for each card").
Core 0059 (API 47): `drv_pm_select` also in any key of a visit (`pmk_active && ui_visit_any()`, not `pc_busy`);
`pm_natural()`. CADCOLOR 0.31: `cp_lend` puts plain Natural on the home CP for the preview (`cp_lent`, `lent_get` keeps
the visit no_dest); `cp_give_back` on MENU / Stock modes; `home_apply` keeps it. The SCP restart 4.6 s after boot came
while CREATPRF set pictures: core 0060 `prof_picture` -4 under app 0x5704/0x5911/transition or a visit; CREATPRF redoes
the step. RAM log of that run not recovered. Checklist L, ROADMAP R5-28.

**2026-12-12 (round 25 read; round 26 cards).** No restart, but each OK took ~1.5 s to leave (core flip waited for the
screen to close, the screen's timeout waited for the flip; only KT_KEYS_HELD_MS ended it), and once a half-press then
left app 0x5704 with no key or lever answering (battery pull). Core 0058: `kt_settle(2)` from `drv_edp_settle_key` at
the screen's own PMK_TIMEOUT in the pm key hook. From Natural the strip cannot write CP1's cells (not the mode in use):
the owner's "only after selecting". Checklist K.

**2026-12-12 (round 24 read; round 25 cards).** Restart after OK on a strip look (3 of 4; round 23 once): each run's
last line the core task's `kind tables back` while the screen closed. Core 0057: `kt_settle(gui)`; the core task flips
only out of the picture mode screen (app not 0x5704, not leaving, not passing) for 300 ms; GUI path not while leaving;
the line names the task. CADCOLOR 0.30: `cp_preview` keeps a table of every setting it wrote (`cp_cell/own/now`, up to
48) incl. the WB mode, Kelvin and the shift as write_look gives them, so a look's WB shows with the camera on Auto;
`preview_cells` skips the WB gains then; `cp_applied` puts back what an apply did not write; `wb_snapshot` and Capture
read the own values (`cp_own_of`). Checklist J.

**2026-12-12 (round 23 read; round 24 cards).** Owner: the green on Colour Profiles is fixed. Scrolling the strip
showed a look only partly (tables yes, the profile cells no) until OK. Core 0056 (API 46): `prof_window()` also open
for any picture mode screen key while a visit is up. CADCOLOR 0.29: `cp_preview()` writes the highlighted look's (or
the draft's) changed cells into the home profile, keeps `cp_own` (read first) and puts it back when the preview ends
without an apply; `cp_due` for a half-press (no window: back at the next key; logged); `write_look` clears it
(`cp_applied`); Capture reads `cp_own`; `[CADCOLOR] lib_cells`. A possible crash on the strip: log inconclusive (the
run ended without a power-off record, RAM log empty). Checklist I.

**2026-12-12 (host only, R5-25 a).** CADCOLOR 0.28 + core 0055 (API 45 `isp_mode_base`): the ISP writer keeps each
development job's mode fields and own Cb/Cr; the core calls the firmware's tone/gain choice (thunks `drv_fw_mode_tone`,
`drv_fw_mode_k`) with another mode code. RX_BASE/RX_BASE2/RX_BASE_MIX (RX_COUNT 20, WP_BASE.., STUDIO_ADJ 78, CDCM 4,
`mix_base` + mix.mjs `mixBase`, shared vectors); `camera_base()` in cadcolor.c: tone delta over Natural's, gains ratio
(P_GAINS). Base page rows 3-4. research/BASE-MODES-2026-12-12.md; checklist H. In the round 24 cards.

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
