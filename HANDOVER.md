# OM-5 firmware development handover

## Current task and copy-paste prompt for Claude

```text
Continue xulfr/caduceus-om5 on main (or the branch the session names; merge it
from there). Pull first. Read AGENTS.md, then ROADMAP.md (the one roadmap) and
docs/BOOT-PRIORITY-PLAN.md. State at 2026-12-10: round 11 (b50) was the last card
on the camera; 0035-0039 and CADCOLOR 0.8 are host-built only.
Open, in order:
1. R4-12 restarts: round 11's log has one while scrolling the camera's own
   Picture Mode Art filters with no CADCOLOR activity. Await the owner's
   module-off test (OMKIT.INI [modules]: CADCOLOR, then CADPMTO, then
   CREATPRF off).
2. R4-13 boot priority: camera-read the new `boot:` line (0035) with 0036, 0037
   and CADCOLOR 0.8 (docs/CAMERA-DAY-CHECKLIST.md).
3. R4-14 OMKit 0.3.0: owner chose to stay on 0.2.0 for now (2026-12-10;
   research/OMKIT-0.3.0-REBASE-2026-12-10.md).
4. L-1 graduated ND (core 0034, CADCOLOR Detail): camera check of row order and
   key-11 stills.
Card-only, no loader changes, no force-push, no PR. Build only when the owner
asks; run only the quick flow test plus renders. Report tests, hashes and what
needs the owner's camera.
```

**2026-12-10 (boot work, host only, no camera).** Branch `ccr-dd0c03c5-xb0xh1` (0001-0034) was deleted unmerged on
12-07; restored and merged (PR #28). Then: core 0035 boot timing log; CREATPRF 1.7 (0036) sets its icons after ready;
CADCOLOR 0.8 drops the unused compact shelf, its editor and INFO look-stepping (owner: "if it's not used then remove
it"), reads the mono library and palette after ready, adds `[CADCOLOR] studio = off`; core 0037/0038 set the optics layer up at its first use, never at boot (`[optics] start = boot` to undo); 0039 mode names swapped in whole; 0040 CREATPRF 1.8 packed pictures (72 → 27 KB file); CADCOLOR 0.9 WB preview, 0.10 mono preview experiment (`mono_preview = on`), 0.11 fewer boot file opens; OM-Emu cases
`omkit-cadcolor-looks/-shelf/-edit` and cards `looks`/`shelf` removed with it. Host tests and `--check` pass; OM-Emu
not run. [Progress](docs/BOOT-PRIORITY-PLAN.md#progress-2026-12-10-host-only).

**2026-12-08 (roadmap without camera tests; owner: "we will not camera test, debug etc. until then").** Last card:
round 8 (b47, core 0033, `caduceus-round8(-debug).zip`). Since then, host only (`test_studioflow.c`, renders), no
build: colour wheel blobs one size; R4-8 WB shift previewed in Live View (`col_put_mix_wb`, cells 1578/1580/1593);
R4-9 mono hold-MENU Reset sheet and Live View editing (`mono_ui.live`); R4-10 library as RECIPES (Colour, Mono) and
INGREDIENTS (Looks, Mono, Camera, Art) on the rear dial, `tabs =` config removed. R4-1 (effects never on) diagnosed
statically, not fixed: suspect `drv_pm_is_cc` reading setting 111 off CPU 0; at the next build add `drv_cpu()` and
`prof_pm_mode()` to core 0033's per-still line. Later section of the ROADMAP: L-1 Live GND (static: the OM-5 II's
Shade Effect mask sits beside core 0023's vignette route; the mask is a 160 x 120 16-bit resource, so a core patch can
fill it after `e148_band_mask_load`), L-2 subject detection (parked; ask nsud). [Note](research/OM5II-LIVE-GND-SUBJECT-DETECT-2026-12-08.md).
Next: the next build only when the owner asks; then the camera round for R4-1, R4-8..10.

**2026-12-07 (owner asleep; roadmap work without camera tests, bug hunt afterwards).** Merged from parallel
work, all host-tested, OM-Emu 11 cases: Color Creator home (`[CADCOLOR] home = cc`, default), recipe format v2
(effects, WB mode/Kelvin; archive v3 only when used), Camera tab with the camera's own modes (core 0020, API 36),
ND32/ND64 marks (core 0021), release tooling (`tools/migrate_legacy_card.py`, `tools/return_to_stock.py`,
[draft notes](docs/RELEASE-NOTES-DRAFT.md)), research notes on tone curve, optics, colour grain, Clarity/Shading.
Later: freeform tone curve (core 0022, API 37) and halation/glow on Color Creator's stills (core 0023, API 38),
host only. Backup branches `ccr-ec1f7aa6-3mp5up-ag*` hold the agents' raw work; delete once reviewed. No camera tests yet.
Then the "can start now" list, all built and host-tested, none on the camera: colour grain (front strength, rear
colour), halation/glow radius and threshold per recipe, Clarity (optics PAIR route) and Shading as Vignette (the
firmware's shading pass on key-11 stills, new hook at the setup gate `0x6038a5ad`) - all in core 0023 (API 38,
unreleased); [INSTALL-OMKIT.md](docs/INSTALL-OMKIT.md); FW-8 (core 0024: no screen timeout over a full-screen
visit). Then (owner: "work through those"): WB mode/Kelvin written on Apply (cells 1578/1632), mono recipe
mixing (C + JS), effects without grain files (core 0025; CADCOLOR takes the grain route, `effects = off` to opt out),
C1–C4 recall [design](research/OM5II-CUSTOM-MODE-RECALL-2026-12-07.md), [bug-hunt traces](research/OM5II-BUG-HUNT-PREP-2026-12-07.md)
(core 0026: WARN/ERROR flushed at once; `[CADCOLOR] settle_ms` test switch); trial cards `caduceus-bughunt-0026(-debug).zip`
(b33) with the owner. Then C1–C4 recall implemented (core 0027, API 39 `pm_custom`; CADCOLOR `CUSTOM.DAT` links), host
only. Round 1 crashed (half-installed grain hooks, fixed in core 0028); round 2 (`caduceus-bughunt2`, b35) had no
crashes, and the owner's six notes are R2-1..R2-6 in the ROADMAP. All six are in, host-tested and on OM-Emu b37/b38 (11
cases); none is camera-tested. Core 0029 hides the Picture Mode screen's controls during the 0.3 s leave; core 0030 (API 40
`pm_name`) shows the recipe's name on the control panel. `CURRENT.DAT` keeps each profile's applied recipe. Studio home
[design spike](research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md): step A (wording) is in, step B (two tabs) awaits the owner.
Build `b38`, `expected.json`; round-3 card `caduceus-round3(-debug).zip`.

**State (2026-12-06).** [ROADMAP.md](ROADMAP.md) is the only roadmap. Older plans are marked superseded and kept for
their links.

- **Camera, owner:** card `868b1c05…f6` (0014/0015, CADCOLOR 0.7). Full-screen entry, keys and MENU back work.
- **Two restarts fixed** on host and emu ([report](research/OM5II-STUDIO-CAMERA-1-2026-12-06.md)): 0016 (timeout
  with Studio up leaves as OK does), 0017 (Picture Mode keys dropped ~0.3 s while Studio's drawing comes down).
- **Open:** opening Picture Mode before core starts leaves Studio unavailable until the camera is switched off and
  on, with no log after `ready`. A debug card was sent to capture it.
- **Fix card:** `caduceus-studio-0017.zip` `c7d98e84…c1f163`, CORE.BIN `4d73a45f…ad50`. Modules unchanged. Debug variant
  `8296cb79…cab3`. [Trial](tools/profile-studio/FULLSCREEN-TRIAL.md).
- **Emulator:** `run_scp.py` (eleven cases, about 10 min). OM-Emu runs no C3D, so 0017's drop is not exercised there.
- **Studio redesign** (design agreed; `tools/profile-studio/design/`): steps 1–4 of MIGRATION.md built, host-tested,
  pushed (`5eb00b4`, `616b383`, `781c034`, `a63d931`); [trial](tools/profile-studio/FULLSCREEN-TRIAL.md).
  - Step 5 landed in `79b9688`. Step 6 now has a shared library and separate homes for colour and monochrome.
    A cross-kind OK switches mode and writes the selected recipe. Both kinds offer Profile slots.
  - Step 7 (Codex): the mono five-tool workspace, edit in place, Save and apply with draft recovery. Step 8: Detail
    rows from the effects table. The owner camera-tested steps 6–8 (Codex's work).
  - Step 9a: the recipe archive (`recfile.h`), `STUDY2A/B.DAT` and `MONO2A/B.DAT`: 100 recipes per kind, a favourite
    flag per record, homes kept across power-off. No v1 migration (owner: nobody holds v1 libraries; old files are
    neither read nor removed). Step 9b: a recipe saved from a blend keeps base, B, amount and adjustments as values in
    a record section and reopens as the blend. Host (`test_archive.c`, `test_studioflow.c`, JS) and OM-Emu; camera
    pending. CADCOLOR bss 130,004 bytes (arena about 3 MB): live and pending libraries with blends, one file buffer.
  - Card `caduceus-studio-redesign-9.zip` `85f8cf97…8d7f` (CORE.BIN `28982e21…4e97`): camera-tested by the owner.
    Its CORE.LOG had two restarts with Studio, not reproduced on OM-Emu; debug variant `4296d82d…897` sent to catch
    the NMI record (open). Owner's notes then became step 10 (MIGRATION.md): YOUR RECIPES / LOOKS, + New recipe,
    one working profile per kind (Profile 2, `home_of()`) with no Apply to question, the picture first with shorthand,
    Colour as HSL bands (Up/Down colour, rear dial tab, front dial value), prettier curves, mix and split pictures.
  - Step 11 (owner agreed): colour wheel overview, grading wheels, start markers, curve regions, WB sliders.
  - Card `caduceus-studio-redesign-10.zip` `bb3a2c35…b7a7` (steps 10–11): the owner's log has two restarts (one
    early with no input, one with Studio up). Redesign-11 (CADCOLOR `81809590…5ed9`, 87,256 bytes) makes the
    drawing buffers static (`studio_frame` stack 768 → 376 bytes) and fixes HOME's overlap; use its debug variant
    (debug core `a799a646…8613`, log_level debug; ZIPs `0f592d06…699e`, debug `518382a3…dbba`) for the NMI record.
  - Debug log `44144d4e` (owner): both photo crashes followed Studio's own mode change from Natural (`pm_select`);
    runs already on CP2 shot fine. **Owner, 2026-12-06: finish the roadmap first, then bug-hunt; no trial cards until
    then.** Color Creator becomes Caduceus's mode ([research](research/OM5II-COLOR-CREATOR-AS-HOME-2026-12-06.md)):
    core patch 0019 (API 35, `pm_select(OMK_PROF_CC)`, `pm_mode`) is in the queue, CADCOLOR does not use it yet.
    Since then (host, frames; emulator 11 cases on b25): tone curve as a monotone cubic, library tabs on the rear
    dial with larger rows and type, Paste <tool> from, see-through (OK while adjusting) with a live preview of the
    draft's colour tables. Next: CADCOLOR on Color Creator (needs setting names from the camera), WB mode/Kelvin.
  - Rules kept: profile writes only on OK presses (`prof_write`, `pm_select`), never on OK_UP; nothing asked after
    Studio closes; ≤ 480 display records per frame (asserted in `test_studioflow.c`); compact shelf unchanged.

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
