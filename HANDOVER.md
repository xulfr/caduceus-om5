# OM-5 firmware development handover

On `spike/standalone-profiles` (continued on `ccr-ec1f7aa6-3mp5up`), CADCOLOR 0.5 added a full-screen recipe library, twelve editor pages and named SD copies. 0.6 on core API 32 (patch 0012) adds in-camera rename/delete of copies and monochrome recipes through the Monochrome Profiles' native settings. It is built and host-tested (reproducible), but not camera-tested. The owner will test once features are complete. The [camera trial guide](tools/profile-studio/CAMERA-TRIAL.md) records entry, controls, hashes, rollback and the camera pass. The [Profile Studio roadmap and Claude handoff](tools/profile-studio/ROADMAP.md) lists the unfinished work: optics on Color Profiles, and native/ART selection with preview. Both are camera-gated.

The previous handover, covering alpha8 through v0.3.0-dev14 and the camera history, is
[docs/archive/HANDOVER-2026-12-03.md](docs/archive/HANDOVER-2026-12-03.md). Read it for older camera results and
the reasoning behind earlier decisions.

## Camera baseline

- **v0.2.0-alpha1** (E148 1.1, `c3bc45c`): the owner reports it works (20 November).
  [Release notes](releases/v0.2.0-alpha1/README.md).
- **v0.3.0-dev9 / dev10 / dev11**: boot and work on the camera (owner, 2 December), with every GPU drawing present.
- **v0.3.0-dev12, dev13 and dev14**: not camera-tested. dev14 (package `bebe5651…c7a8`, card file `c275b79b…4af1`)
  was to become v0.3.0-alpha1 once checked. [releases/v0.3.0-dev14](releases/v0.3.0-dev14/README.md).

## Frozen: the card-only loader's lock fix (branch `claude/om-5-caduceus-continuation-radpvn`, 2026-12-04)

Design, owner decisions and the implementation summary:
[research/OM5II-CARD-ONLY-LOADER-2026-12-03.md](research/OM5II-CARD-ONLY-LOADER-2026-12-03.md), §6 and §8. The
camera fault and its fix: [research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md](research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md).

**Owner decisions (2026-12-03):**

1. Base option:
   - The flashed part is FastEndCb's hook, the loader and its patch engine, the settings-schema data and resource
     component 0x101.
   - Everything else is on the card.
   - With the card, the camera should behave exactly as dev14.
2. No OK-held bypass. A crash marker skips the card once after a start that crashed. OM's OK-held updater must be
   unaffected: the loader does nothing while `DCOLYMP/E1489999.BIN` is on the card.
3. Run-time image writes are approved: once per power-on, through the uncached alias, after every stock byte is
   checked.
4. (2026-12-04) The lock fix (the diagnosis note's steps 1–3) is approved; built as dev2, then dev3.

**v0.4.0-dev1** (merged to main in #23; [README](releases/v0.4.0-dev1/README.md)): the loader, card format 2, the card
file, the stage files, the diagnostic files and the probe base. On the camera the base without a card file and
`stage1` are clean. Every file with a non-empty table restarts, loops or freezes on some starts.
- **Cause:** `ld_busy` held `f_lock` about 14 ms with one entry (measured), reading the card table uncached for
  every saved-stack word. A lock held that long by card code fails with or without a store (`diag2u` / `diag2v`).
- **The probe base** (`firmware/om5ii-probe`, `LD_PROBE`, base id `0x50524f42`) timed it. It refuses ordinary card
  files. Its hashes were re-recorded with the loader change.

**Dev candidate `releases/v0.4.0-dev3`** ([README](releases/v0.4.0-dev3/README.md)): a reflash, not camera-tested.
It supersedes dev2 (same fix without the cached table reads), which was never flashed.
- Package `b8a3ea88…a7e2`, full card `2cad25b1…8c7f`. The base id is unchanged (`0xc2b2e682`), so dev1's, dev2's
  and dev3's card files are interchangeable.
- `loader.s`:
  - Before the lock, `ld_sites` copies the hook sites to cached memory at `0x63700000` (an 8 KiB hashed line map and
    a site list). Under the lock, `ld_busy` reads only that copy.
  - After the CRC check, `f_dcache_inv` drops the header and table lines. From then on the table is read through the
    cached view. Under the lock, the only uncached accesses left are the image's: 680 recheck reads and 680 stores
    for the full card.
  - Every install stores its lock time at `0xa377ff20..2b`. At most 512 hooks (step 10; `patch.py` and `card2`
    refuse them too).
- New camera files: `diag2w` (2k's entry) and `diag2x` (all 70 entries written back unchanged). Both log the lock
  time to `OM5MOD/PROBE.TXT` with the probe's body.
- `tools/mkrelease.py`: the same base id with another package is now a new base release, because the id leaves out
  the loader. A card-only release still needs the exact package.

**Validation of dev3** (OM-Emu only, 2026-12-04): static rules, `check_card`, `run_loader` 15/15, `run_boot_arm`
26/26, `check.py full` (reproduces the package) and every dedicated runner pass, except `run_ui_activity`'s old `idle`
case. Details: the [dev3 README](releases/v0.4.0-dev3/README.md), `generated/runners3/`.

**Next:**

1. The owner flashes dev3. Camera order: `diag2w`, then `diag2x`. Send back the `PROBE.TXT` lines. Then `stage2`,
   `stage3` and the full card.
2. If `diag2x`'s lock is in milliseconds, scan under a dispatch-only lock (diagnosis note, step 4), with
   `f_lock` only for a final check and the stores. That needs another base.
3. Once the full card behaves like dev14, make an alpha, but only with the owner's approval. Feature work is
   card-file only from then on, unless the settings schema or resources change.
4. Optionally have a card body log the lock words on every start, so the full card reports them too.

**Still camera-only:** sleep / wake, Wi-Fi / USB starts, the OK-held updater with the base flashed, CPU 1's I-cache
for `c3d_hook`.

## Portable colour profile shelf (W2, Codex)

Portable C in `firmware/om5ii/cardblock/c/shelf/` (state, panel, CANI display list, editors) with a browser preview and
host adapter in `tools/shelf/` ([guide](tools/shelf/README.md), [camera needs](tools/shelf/CAMERA-NEEDS.md)). CADCOLOR
0.2 uses the state, panel and display list on OMKit; the editors (phase 7b) are not wired yet.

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
- **Built:** [omkit/](omkit/README.md), phases 1, 3, 4 and 5. Patches 0001 screen timeout, 0002 sector
  shifts, 0003 camera gamma, 0004 Picture Mode key event (G2), 0005 Color Profile value write during OK / INFO (G1),
  0006 profile change event and WB in `prof_read` / `prof_write`, 0007 visits (G4), 0008 a module's drawing on the
  Picture Mode strip (G3; emulator only: OM-Emu does not run the renderer, frames are camera-only).
  Modules `CADPMTO`, `CADCOLOR` (Hue / Lightness, Color Mix, tints, Black / White; looks from
  `OMKIT\CADCOLOR\LOOKS.BIN`; since 0.2 INFO on a Color Profile opens the shelf, phase 7, Codex's portable code; since 0.3 INFO on the shelf opens the editor for its own settings, phase 7b; since 0.4 both full screen, patch 0010), `CADND` (Live ND16 as ND32 / 64, patch 0011), `CADWB` (WB per profile, legacy `wb.s`), `CADKEYT`, `CADDRAWT` (test only). `check.py omkit`:
  13 OM-Emu cases. Colour on a picture is camera-only.
- Designs: [G1](research/OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md), [shelf services](research/OM5II-OMKIT-SHELF-SERVICES-2026-12-05.md),
  [phase 6](research/OM5II-OMKIT-PHASE6-DESIGN-2026-12-05.md), [phase 8](research/OM5II-OMKIT-VIRTUAL-SETTINGS-2026-12-05.md).
  Camera test 2 (owner photos, 2026-12-05; CADCOLOR 0.3): the shelf and the editor draw and work on the camera, in the
  256 x 256 surface at the right with the native column, strip and labels around them. Owner: INFO should open a
  **full-screen** Caduceus. Patch 0010 / CADCOLOR 0.4 do (geometry swap, widgets hidden; OM-Emu checks the widgets
  only). Phase 8: Sharpness -5..+2 (patch 0009) and Live ND32 / 64 (patch 0011, `CADND`; selector jmp seen in OM-Emu,
  shots camera-only) built. Next: camera test 3 (full screen, Sharpness, ND64).
  **Camera 2026-12-06: full screen showed garbage** (0010 stretched the 256 x 256 C3D surface). **Patch 0013** (CORE.BIN only, not
  camera-tested) starts the strip's drawing as the camera's full-screen kind 7 instead (the earlier note's hook point was the
  debug shell; corrected in [the diagnosis](research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md)). Card ZIP: `pack-card.py`; trial:
  [FULLSCREEN-TRIAL.md](tools/profile-studio/FULLSCREEN-TRIAL.md). Working fallback: no STUDIO.BIN, `fullscreen = off`.
- Shelf UI: Codex's `ui/colour-profile-shelf` is merged into this branch; Claude carries it on (owner, 2026-12-05).
  Codex is on a separate spike: hand it nothing (owner, 2026-12-05).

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
