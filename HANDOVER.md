# OM-5 firmware development handover

The previous handover, covering alpha8 through v0.3.0-dev14 and the camera history, is
[docs/archive/HANDOVER-2026-12-03.md](docs/archive/HANDOVER-2026-12-03.md). Read it for older camera results and
the reasoning behind earlier decisions.

## Camera baseline

- **v0.2.0-alpha1** (E148 1.1, `c3bc45c`): the owner reports it works (20 November).
  [Release notes](releases/v0.2.0-alpha1/README.md).
- **v0.3.0-dev9 / dev10 / dev11**: boot and work on the camera (owner, 2 December), with every GPU drawing present.
- **v0.3.0-dev12, dev13 and dev14**: not camera-tested. dev14 (package `bebe5651…c7a8`, card file `c275b79b…4af1`)
  was to become v0.3.0-alpha1 once checked. [releases/v0.3.0-dev14](releases/v0.3.0-dev14/README.md).

## Current work: the card-only loader (branch `claude/busy-ritchie-jfiflk`, 2026-12-03; camera diagnosis done)

Design, owner decisions and the implementation summary:
[research/OM5II-CARD-ONLY-LOADER-2026-12-03.md](research/OM5II-CARD-ONLY-LOADER-2026-12-03.md), §6 and §8.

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

**Done (steps 1–4 of the note's §5):**

- `ab5aa97`: the 7 line-crossing hooks were re-sited, so every hook writes one jump or call inside one 16-byte line.
- `0450671`: the loader (`loader.s`), the patch engine and card format 2 (`mkcardblock.card2 / parse2`), and
  `tests/run_loader.py` (13 cases).
- `9a31fb8` and later commits:
  - the hooks, UI words and bodies moved to the card (`card.ld`, `boot.s card_init / card_start`), with
    `card_data_edits`;
  - `base.s` and `base_id.s` (`tools/base_id.py`);
  - `patch.py check_card`, `mkrelease.py` schema /2 (base and card-only releases);
  - `static_rules` for both units;
  - `sess.mjs` starts the loader in OM-Emu.
  - All runners were moved over.
- `mkcardblock.py --stage 1..3` makes the camera-stage files. Stage 1 is the loader alone, with a stub body.
  Stage 2 is the body plus data. Stage 3 adds the UI hooks.
- **Dev candidate `releases/v0.4.0-dev1`** (not a release; its base is on the camera, see Camera status):
  - package `e25c57cc…afb1`;
  - card file `1cfb31ce…5281`;
  - base id `0xc2b2e682`;
  - `stage1..3/OM5MOD/CADUCEUS.BIN`;
  - a staged camera checklist in its [README](releases/v0.4.0-dev1/README.md).

**Validation (OM-Emu only, 2026-12-03, strict build `generated/b4`):**

- These pass: static rules, the build audit, the Python unit tests and `run_loader` (13/13).
- `run_boot_arm` passes, including the three stage cases and no-medium, which now waits 12 s.
- These pass too: `run_emulator` 20, `run_gpu_wheel` 66/66, page graphics 26, WB row 13, RGB row 14, wheel keys
  18, changed marks 8, sharpness 4, mono filter, profile rows / icons and look defaults 6.
- `run_bw_tint`, `run_colour_mix` and `run_tone_icons` pass after test updates for the new design. The gamma gate
  now runs in the card body. Without the card nothing is armed. The tone-icon check masks the row's "*" mark. Each
  failing case was re-run and passes.
- `run_ui_activity` fails only its pre-existing `idle` case.
- `check.py full` passed: 77 tests, 4 skipped; the strict build; the emulator suite; the audit. Its fresh build
  reproduces package `e25c57cc…afb1`.
- When to run which runner: [docs/TESTING.md](docs/TESTING.md) (owner, 2026-12-03). Use the feature's runners while
  developing, and every runner once before a build goes to the owner.

**Camera status (owner, 2026-12-03; dev1 base flashed now).** Full diagnosis:
[research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md](research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md). Every
diagnostic file and result: the [v0.4.0-dev1 README](releases/v0.4.0-dev1/README.md).

- The base without a card file and `stage1` are clean with use. Every file with a non-empty table restarts, loops or
  freezes on some starts, as does the full card.
- **Cause:**
  - the loader holds `f_lock` (interrupts and dispatch off on CPU 0) for about 14 ms with a single entry, measured
    on the camera;
  - the time goes to `ld_busy`'s stack scan, which reads the card table uncached for every stack word;
  - a lock held 13.9 ms by card code fails with or without a store (`diag2u` / `diag2v`). The same store under a lock
    held for microseconds (`diag2t`) is clean;
  - the "no-change write" theories (data cache, DbgSup, site, timing) are not needed to explain any result.
- **The probe base** (`firmware/om5ii-probe`, `LD_PROBE` in `loader.s`, base id `0x50524f42`, package `096bae45…`)
  times the lock with OMKit's counter (`0x9890014c`) and can skip stores (entry flag `0x80`). It refuses ordinary
  card files. The owner flashed it, then went back to dev1.

**Next (the owner has not yet approved the fix):**

1. Shorten the lock. Before `f_lock`, copy the hook sites into a cached array with their overall lowest and highest
   address. Under the lock, test each stack word against that bound and the array: no uncached table reads. Keep the
   timing, stored after `f_unlock`, in the normal loader. If 70 entries are still too slow, scan under a
   dispatch-only lock and take `f_lock` only for a final check and the stores. Design in the diagnosis note.
2. After `loader.s` changes, re-record the hashes:
   `python3 tools/oly_patch_record.py firmware/om5ii --stock STOCK --work DIR`. Then run `run_loader`,
   `run_boot_arm` and `run_boot_arm --probe` on a probe build. Card files stay valid, because the base id excludes
   the loader.
3. The owner reflashes. Camera order: 2k's file, which should be clean with the lock in microseconds; then `stage2`,
   `stage3`, the full card.
4. Once the full card behaves like dev14, an alpha, but only with the owner's approval. Feature work is card-file
   only from then on, unless the settings schema or resources change.

**Still camera-only:** sleep / wake, Wi-Fi / USB starts, the OK-held updater with the base flashed, CPU 1's I-cache
for `c3d_hook`.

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
    5 no file, 6 too large, 7 another base, 9 CRC, 10 stock bytes, 11 init refused, 12 busy.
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
