# Tiered development checks

Run from the repository root:

    python scripts/check.py fast
    python scripts/check.py integration
    python scripts/check.py full
    python scripts/check.py omkit

## Fast

Runs the existing Python unittest suite.

This is the default for ordinary source and tooling changes.

Some existing tests may report skips when external firmware
is unavailable. Review the summary rather than treating
skipped tests as successful validation.

## OMKit

Caduceus on OMKit ([omkit/README.md](../omkit/README.md)): OMKit's host tests with the patch queue applied, the
build checked against `omkit/expected.json`, OMKit's own loader on the stock image and the OM-Emu cases. Needs
`OM5_STOCK`, `OM_EMU_DIR`, OMKit's MN10300 toolchain (`OMKIT_TC`, default `~/opt/mn10300/bin/mn10300-elf-`) and access
to OMKit (or `OMKIT_SRC`). `full` runs it after the legacy checks. `fast` checks `omkit/`'s static rules only
(`tests/test_omkit_layout.py`).

## Integration

Requires the official stock firmware file, a configured
assembler and an existing OM-Emu checkout.

Set:

    OM5_STOCK=/path/to/official/firmware.BIN
    OM_EMU_DIR=/path/to/om-emu

On Windows, use the equivalent environment variables.

Integration performs a strict build and runs the existing
emulator regression entry point.

The script refuses to claim integration success when the
required environment is missing.

## Full

Runs integration checks and the existing static build audit.

It is not a replacement for physical-camera testing.

Additional release-specific tests described in tests/README.md
may still be required. This runner is an initial consolidation,
not a claim of complete release validation.

## A trial card (`omkit3/`)

A new card gets the host tests and the emulator cases for what changed, not the whole set (owner, 2026-12-22):

1. `python3 omkit3/build.py OUT --test`: every host test, a minute or two.
2. `python3 omkit/emu/pick.py`: the cases for the changes since HANDOVER's "Emulator-tested to" commit, why each was picked,
   and the commands. Add a case with `--case` if you know of a risk that it does not.
3. Run those on the build that is packed. After a fix, run only the cases that failed and those `pick.py --since` gives for the fix.
4. Put the tested commit in HANDOVER's "Emulator-tested to" line, so that the next card starts from there. Say in the reply to
   the owner which cases ran, not that "all tests pass".

A change to the RAW edit in Play (`raw.c`, `rawshot.h`, `rawedit.h`) also gets `python3 omkit/emu/raw_edit.py`, fourteen cases in about three
minutes with `--jobs 4` (`effects` on a card packed with `--effects on`), on OM-Emu's `main` with `omkit/emu/om-emu-raw-play.patch`.
A change to a photo's RAW in Studio (`rawphoto.c`, `photoraw.h`, core patch 0058) gets `node omkit/emu/studio_raw.mjs EMU BUILD OUT` and the same with `colour` and with `off` after `OUT`, about 40 seconds each (`SCREENS=1` draws
the real screens). `BUILD` holds `OMKit/` and an unpacked debug card as `card-camera-debug/`.

A change to `core.card_read` or `replaced.c` (patch 0060), or to `folder_looks` in `cadcolor.c`, also gets `python3 omkit/emu/usb_looks.py`: a look file
in `OM3MOD` changed over the USB cable, four cases in under a minute.

| Change | What `pick.py` gives | Time |
|---|---|---|
| documentation, host tests | nothing | 0 |
| a core patch | three smoke cases, the card's start, OM Kit's own cases for the files it touches | 5 to 10 min (estimate) |
| one tool or key of Studio | smoke and the cases of that tool | 2 to 5 min |
| code that every screen shares | a case or two a screen | about 7 min |
| most screens rebuilt | about half; here `run_strip.py --all` is worth it | 17 min; all: 50 min |

`run_strip.py` asks for `--case` or `--all`. The table from code to cases is in `pick.py` (`AREAS`, `FILES`, `OMKIT`): a new tool or
case gets its line there. Code that no line covers gets a case or two a screen, never nothing.

## The dedicated emulator runners: when to run which

These are the base build's (frozen). For a card, see above.

The `tests/run_*.py` scripts each boot the strict build and its card file in OM-Emu, press keys and check
screens, memory and settings for one feature. Each case boots the whole firmware, so the full set takes most of an
hour. Run them in tiers (owner, 2026-12-03):

1. **While developing:**
   - run `check.py fast` and the static rules, `python3 tools/dev/static_rules.py BUILD STOCK`;
   - then run **only the runners for the feature you changed**, from the table below, with `--case` for single
     cases while iterating.
2. **Before a build goes to the owner to flash** (a `releases/` candidate):
   - `check.py full`;
   - **every** runner, once, on the exact build that is packaged.
   - Record the results in the release README and HANDOVER.
3. **Changes that touch everything** need the full set at that point too. Examples: the loader, the patch engine,
   `card.ld` / `base.ld`, the card format, `tools/dev/sess.mjs`, or the arming code in `boot.s` / `hsl.s`
   (`arm_*`, `hp_entry`).

| Changed | Runners |
|---|---|
| `loader.s`, `base.ld`, `base.s`, card format (`tools/mkcardblock.py`), `patch.py` card checks | `run_loader` (archived: `tools/archive/card-only-loader/`), `run_boot_arm`, `run_emulator`, then the full set |
| `boot.s`, `films.s` (start-up, looks) | `run_boot_arm`, `run_look_defaults`, `run_emulator` |
| Colour wheel, H / S / L (`hsl.s` wheel code, `cardblock/hslbar.s`) | `run_wheel_keys`, `run_page_graphics`, `run_ui_activity` |
| Tone page, Black / White, split tone (`hsl.s` tone code, `cardblock/toneline.s`, `st_hook`, `gs_hook`) | `run_bw_tint`, `run_tone_icons`, `run_page_graphics` |
| GPU drawings (`gpu.s`, `cardblock/gpu*.s`, `cardblock/c`) | `run_gpu_wheel` |
| RGB curves (`cardblock/rgb*.s`) | `run_rgb_row`, `run_bw_tint` (its RGB cases) |
| Color Mix (`cardblock/mix.s`, `mix_hook`) | `run_colour_mix` |
| WB row and grid (`wb.s`, `cardblock/wbrow.s`, `cardblock/wbprev.s`) | `run_wb_row` |
| "*" marks, Hold OK resets (`cardblock/stars.s`, `cardblock/pmext.s`) | `run_changed_marks`, `run_look_defaults` |
| Sharpness, Shading, Film Grain, Color Filter rows | `run_sharpness`, `run_profile_rows`, `run_mono_filter` |
| `omkit/` (patches, modules, cards, `build.py`) | `check.py omkit` |
| Settings schema, resources (`color_profiles.py`, `cp_nd.py`, `nd64.py`, `pm_timeout.py`, `resource_aliases`) | `run_profile_icons`, `run_tone_icons`, `run_emulator`; a new base id means a reflash |

`hsl.s` is large and shared. When a change there is not clearly inside one feature, run the full set.

Known failure: `run_ui_activity`'s `idle` case fails on `main` too (pre-existing). Every other failure counts.

## Logs

Detailed output is saved under generated/check-logs/.

The console shows concise results.

The runner does not automatically cache firmware builds.
Caching can be introduced after establishing reliable input
fingerprints and dependency tracking.
