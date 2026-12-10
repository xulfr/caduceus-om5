# OM-5 firmware development handover

## Current task and copy-paste prompt for Claude

```text
Continue xulfr/caduceus-om5 on main (or the branch the session names; merge it
from there). Pull first. Read AGENTS.md, then ROADMAP.md (the one roadmap) and
docs/BOOT-PRIORITY-PLAN.md. State at 2026-12-10: round 12 was the last card on
the camera (log read: ROADMAP R5-1..9). Since then host only: core 0042-0044
(Color Creator raw 9, sub_load, CC effects job key 9), 0045 (camera gamma never
ours), 0046 (touch gestures logged, debug), CADCOLOR 0.17 (saved as you go;
D-pad moves, dials change, MENU on press; mono_home = cc puts Monochrome
recipes on Color Creator, R5-9); looks carry a WB mode (R5-3).
Open, in order:
1. Round 14 camera check (docs/CAMERA-DAY-CHECKLIST.md): CC effects, auto-save,
   WB numbers; then R5-9 mono in Color Creator.
2. R5-2 Studio crashes soon after power-on: test A/B on the debug card.
3. R4-12 restarts in the camera's own Art list: module-off test.
4. R5-7 touch: the debug card logs gestures (0046); then OMK_EV_TOUCH.
5. R5-11 design spike (moving between tools): owner to choose.
R4-14 OMKit 0.3.0: owner says stay on 0.2.0.
Card-only, no loader changes, no force-push, no PR. Build only when the owner
asks; run only the quick flow test plus renders. Report tests, hashes and what
needs the owner's camera.
```

**2026-12-10 (evening, host only).** R5-9: CADCOLOR 0.17 `mono_home = cc`; CURRENT.DAT v2 keeps the mono. R5-3:
LOOKS.BIN bytes 39-40 give a look its WB mode (mklooks.py, LookLab; shipped films unchanged). R5-7: gesture callback
word 0x620c8984 found (note in research/), core 0046 logs it; Ghidra `find_str` and `disasm` queries. R5-11 spike added.

**2026-12-10 (round 14 read, host only).** No stills in the log. WB write read back 6; cc_values accepted. Tone
tables republished every 1.1 s with no key (60-131 s): the core's camera-gamma capture took our published gamma
(an S not rebuilt), so CADCOLOR stacked its curve: core 0045. MENU in tools did nothing: it acted on MENU_UP, never
confirmed on camera; now on the press, Reset on INFO's sheet. WB read only in OK/INFO presses (cam_wb cache).

**2026-12-10 (round 13 read, host only).** Effects: optics did 0 requests (grain used job key 11, CC stills are 9):
core 0044. cc_values refused (saturation beyond +-2): clamped. Library OK on a look kept the camera's WB: fixed, and the
WB read-back is logged. CADCOLOR 0.15: each change goes live in RAM (core-task `live_done`), saved by `ws_commit` on
MENU-back or visit end (one write); WB via `ws_wb_flush` in OK/INFO presses; see-through forced, no panel.

**2026-12-10 (round 12 read, host only).** The log: three Studio crashes, each soon after power-on; every still
`stored mode 9 (Color Creator 0)`. Core 0042: Color Creator is raw 9 (was 11, so R4-1 effects, tables and cc_values
never reached it). CADCOLOR 0.13: rear dial halves, front dial pages, banner removed; wheel colours 30° apart; looks
on Daylight; cc_values from the draft while previewing on Color Creator; mono preview on by default. ROADMAP R5-1..7.

**2026-12-10 (boot work, host only, no camera).** Branch `ccr-dd0c03c5-xb0xh1` (0001-0034) was deleted unmerged on
12-07; restored and merged (PR #28). Then: core 0035 boot timing log; CREATPRF 1.7 (0036) sets its icons after ready;
CADCOLOR 0.8 drops the unused compact shelf, its editor and INFO look-stepping (owner: "if it's not used then remove
it"), reads the mono library and palette after ready, adds `[CADCOLOR] studio = off`; core 0037/0038 set the optics layer up at its first use, never at boot (`[optics] start = boot` to undo); 0039 mode names swapped in whole; 0040 CREATPRF 1.8 packed pictures (72 → 27 KB file); 0041 + debug card `[debug] enabled = on`: a restarted run's last 20 lines in the next CORE.LOG; CADCOLOR 0.9 WB preview, 0.10 mono preview experiment (`mono_preview = on`), 0.11 fewer boot file opens; OM-Emu cases
`omkit-cadcolor-looks/-shelf/-edit` and cards `looks`/`shelf` removed with it. Host tests and `--check` pass; OM-Emu
not run. [Progress](docs/BOOT-PRIORITY-PLAN.md#progress-2026-12-10-host-only).

**2026-12-08 (roadmap without camera tests; owner: "we will not camera test, debug etc. until then").** Last card:
round 8 (b47, core 0033, `caduceus-round8(-debug).zip`). Since then, host only (`test_studioflow.c`, renders), no
build: colour wheel blobs one size; R4-8 WB shift previewed in Live View (`col_put_mix_wb`, cells 1578/1580/1593);
R4-9 mono hold-MENU Reset sheet and Live View editing (`mono_ui.live`); R4-10 library as RECIPES (Colour, Mono) and
INGREDIENTS (Looks, Mono, Camera, Art) on the rear dial, `tabs =` config removed. R4-1 (effects never on) diagnosed
statically, not fixed: suspect `drv_pm_is_cc` reading setting 111 off CPU 0; core 0033's per-still debug line
already gives the CPU and `prof_pm_mode()`: read it from the next debug log. Later section of the ROADMAP: L-1 Live GND (static: the OM-5 II's
Shade Effect mask sits beside core 0023's vignette route; the mask is a 160 x 120 16-bit resource, so a core patch can
fill it after `e148_band_mask_load`), L-2 subject detection (parked; ask nsud). [Note](research/OM5II-LIVE-GND-SUBJECT-DETECT-2026-12-08.md).
Next: the next build only when the owner asks; then the camera round for R4-1, R4-8..10.

Earlier: 2026-12-06 and 12-07 (Color Creator home, recipe format v2, effects, C1-C4 recall, Studio redesign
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
