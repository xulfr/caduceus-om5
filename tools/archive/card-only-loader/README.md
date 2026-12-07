# Archived: the card-only loader's own tooling (v0.4.0-dev1..dev3)

The card-only loader line is closed and was never flashed as a whole (ROADMAP.md, "Closed or parked"). Caduceus now
runs on OMKit's loader and core (`omkit/`). This folder keeps the tools that served only that line, so its research
stays reproducible. Nothing here is run by `scripts/check.py` or `omkit/build.py`.

| Path | Was | What it did |
|---|---|---|
| `run_loader.py`, `loader_pre.mjs`, `loader_assert.mjs` | `tests/` | OM-Emu regressions of the flashed loader and its patch engine (card format 2): 15 cases at dev3 |
| `om5ii-probe/` | `firmware/om5ii-probe/` | the probe base (`loader.s` with `LD_PROBE`, base id `BORP`): the camera diagnostic that timed the 14 ms lock. Its paths now point at `../../../../firmware/om5ii/`; built from here it reproduces its recorded component hashes (`oly_patch.py`, 2026-12-06) |
| `bodies/probe_body.s`, `probe_spin_body.s`, `diag2r_body.s`, `diag2s_body.s`, `diag2t_body.s` | `tools/dev/` | sources of the diagnostic card bodies; `tools/mkcardblock.py` carries their assembled bytes |

Research notes (unchanged, not moved): [card-only loader](../../../research/OM5II-CARD-ONLY-LOADER-2026-12-03.md),
[lock diagnosis](../../../research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md), the release folders
`releases/v0.4.0-dev1..dev3`.

## Left in place (still used, or not certainly dead)

These belong to the legacy line too, but `scripts/check.py integration` / `full` (the strict legacy build,
`run_emulator`, the audit), the fast tests, the installer `patch.py` (which serves the published legacy releases) or
the OMKit build still use them. Retiring them needs an owner decision (see the release-notes draft's open questions):

- `firmware/om5ii/` with `loader.s`, `boot.s`, `base_id.s`, `card.ld`: the legacy tree in `main` is the dev3 tree.
  `firmware/om5ii/cardblock/c/shelf/` is compiled into CADCOLOR (`omkit/modules/cadcolor/*.c` include it).
- `tools/mkcardblock.py` (card format 2, `CADUCEUS.BIN`), `tools/base_id.py`, `tools/mkrelease.py` (base and card-only
  releases): used by `run_emulator.py`, `test_card_file.py`, `test_card_block_guard.py`, `test_release.py`.
- `patch.py`'s card-file checks (`card_block`, `base_id`): needed to reproduce v0.3.0-devN and v0.4.0-devN packages.
- `tests/run_boot_arm.py` and `boot_arm_assert.mjs` (dev14 arming and the dev1..dev3 diag cases; its `--probe` cases
  build from `om5ii-probe/` here), `tools/dev/sess.mjs`'s automatic loader start, `tools/dev/static_rules.py`.
- `releases/v0.4.0-dev3/LOOKS.BIN`: `tools/profile-studio/pack-card.py` packs it as `STUDIO.BIN`.
