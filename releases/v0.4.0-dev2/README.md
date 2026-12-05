# Caduceus v0.4.0-dev2: the loader's lock fix (NOT a release, NOT camera-tested)

**Superseded by [v0.4.0-dev3](../v0.4.0-dev3/README.md) before it was flashed** (dev3 also reads the table through the
cached view). Kept for the record; flash dev3 instead.

For the OM-5 Mark II (E148), stock firmware 1.1. A development candidate for the owner's camera checks. It has been
checked only in OM-Emu. **A new base package (reflash).** The base id is unchanged (`0xc2b2e682`), so dev1's card files
work with this base and these card files work with dev1's base.

## What changed since dev1

The fix for the camera fault diagnosed in
[research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md](../../research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md). With
dev1, the loader held the firmware lock about 14 ms with one entry, and the camera restarted or hung on some starts.
The card's code is unchanged; only the flashed loader (`firmware/om5ii/loader.s`) changed.

- **Before the lock**, the new `ld_sites` copies the hook entries' sites into cached memory at `0x63700000`. That
  memory is the old card-block place, free since the buffer moved, and inside OMKit's tested gap. It holds:
  - an 8 KiB map, one byte per 16-byte line, hashed by address;
  - the list of sites.
- **Under the lock**, `ld_busy` tests each saved-stack word against the map. It walks the site list only when the
  map byte is set. It no longer reads the card table at all; dev1 read it uncached for every stack word.
- **Every install is timed.** The microsecond counter is read after `f_lock` and before `f_unlock` on the last
  attempt. The two readings and the attempts left are stored after `f_unlock` at `0xa377ff20..2b`, the probe
  base's words. The diagnostic card files below log them.
- **At most 512 hooks.** A table with more is refused before the card's `init` runs (step 10). `patch.py` and
  `mkcardblock.py` refuse such a file too. The full card has 28.

Still under the lock: `ld_check`'s recheck and `ld_write`. For the full table that is about 3,000 uncached reads and
680 byte stores. dev1's `ld_busy` made about 5 uncached reads for every stack word of every task. The `diag2x` file
below measures the full table's lock time on the camera.

## Install

1. Run `python patch.py --release v0.4.0-dev2`. It writes `DCOLYMP/E1489999.BIN`, `OM5MOD/CADUCEUS.BIN`,
   `OM5MOD/LOOKS.BIN` and `restore/`.
2. Flash `DCOLYMP/E1489999.BIN` as usual.
3. **Delete `DCOLYMP/E1489999.BIN` from the card.** While it is there the loader does nothing.
4. For each check below, replace `OM5MOD/CADUCEUS.BIN` with that step's file from this folder.

## Files and checksums

| File | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` (the base; flash, then delete from the card) | `da1dcb408855f223db14de38acefd6cb54eee1ee584ada04565b89828c9c6217` |
| `OM5MOD/CADUCEUS.BIN` (the full card file, 70 entries, 28 hooks) | `0e184cb84e5a310a60eae55d4eb5c9d85d3021ba590dca3d98bb75d9c03c0c65` |
| `diag2w/OM5MOD/CADUCEUS.BIN` (2k's one no-change entry, lock time logged) | `55676a1ad131d7d21e2c4261606ebb7d4a2858fc95de3d2e720b904b8a153bae` |
| `diag2x/OM5MOD/CADUCEUS.BIN` (all 70 entries written back unchanged, lock time logged) | `b9f5227d9567715eb68ea6b3d9543b77f0667a57c3bcb61c79e5538d26d66dc7` |
| `stage1/OM5MOD/CADUCEUS.BIN` (the loader alone: an empty table, a stub body) | `0decbdd82bfad22bdbe6479d1b40298470fd38b88abf5c0227d4b08c03b02c86` |
| `stage2/OM5MOD/CADUCEUS.BIN` (the body and the 42 data entries, no hooks) | `b3fb8c144c11f58f151e004131d70210637a01f473938b74c6c9a90796f72537` |
| `stage3/OM5MOD/CADUCEUS.BIN` (stage 2 plus the 22 UI hooks) | `cbfa5dacef24ec9a6186ce09164f08dba2828a58234ca60e9ee63a10f13968c7` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

The stage and diagnostic files are made from the full file (`tools/mkcardblock.py`: `stage_file`, `diag_file`).
`diag2w` and `diag2x` use the probe's logger body (`tools/dev/probe_body.s`). Neither changes any behaviour: they only
write back stock bytes and log.

## Camera checks wanted (in order)

Stop at the first file that misbehaves, and note what the screen showed. If the camera hangs, take the battery out
and remove the card file. Without the file, the base is plain stock behaviour. At each step: power on several
times, shoot a few frames and use the menus, as with dev1's diagnostic files.

1. **`diag2w`: one no-change entry.** This is dev1's `diag2k` entry, which failed on dev1. It should now be clean.
   Each start appends one line to `OM5MOD/PROBE.TXT`:
   `P<step word from the previous start> W T<t0> <t1> R<attempts left>`.
   - The lock was held for (t0 − t1) & 0x3fffffff µs. Expect microseconds, not dev1's 13,900.
   - `R000000FA` (250) means no task was inside a site, so the loader did not wait.
2. **`diag2x`: the full table, unchanged.** It has every entry and hook site of the full card, each writing back
   its stock bytes. It shows the lock time with the full table, and should behave exactly as no card file. It logs
   the same `PROBE.TXT` line.
3. **`stage2`**, then **`stage3`**, then **the full `OM5MOD/CADUCEUS.BIN`**, with dev1's per-stage checks (power
   on, shooting, menus; for the full file, dev14's checks). These files do not log the lock time. The words stay at
   `0xa377ff20..2b` until the next power-off.

Please send back the `PROBE.TXT` lines from steps 1 and 2. If `diag2x`'s lock time is in milliseconds, the next
change is to move `ld_check` and `ld_write` off the uncached table, or to scan with only task switching stopped
(the diagnosis note's step 4). That would need another base.

## Checks (OM-Emu only, 2026-12-04, strict build of this package)

- The strict build reproduces this package (`da1dcb40…6217`). The static rules pass. The base id is unchanged.
- `check_card` accepts the full, stage and diagnostic files.
- The Python unit tests pass. A new test covers the 512-hook limit in `patch.py` and `card2`.
- `run_loader`: dev1's 13 cases pass, plus 2 new ones:
  - `many-hooks`: 512 hooks install;
  - `too-many-hooks`: 513 are refused at step 10, before `init`.

  The `busy` case still finds a task inside a site, through the new map.
- `run_boot_arm`: 26 of 26 pass, including stages 1–3, dev1's diagnostic files and the new `diag2w` and `diag2x`
  (logged line, words set, 250 attempts left).
- The probe base (`run_boot_arm --probe`, re-recorded with the same loader change): 5 of 5.
- `check.py full` passed: 78 tests, 4 skipped; the strict build; `run_emulator` 20 of 20; the build audit.
- Every dedicated runner on this exact build passes, as for dev1. `run_ui_activity` fails only its old `idle` case.
  `run_gpu_wheel` passed 65 of 65.

OM-Emu's counter does not model the camera's uncached reads, so its lock times say nothing about the camera. The
caches, DbgSup, CPUs 1 and 2 and the real start-up timing are camera-only.
