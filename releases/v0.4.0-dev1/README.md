# Caduceus v0.4.0-dev1: the card-only loader (NOT a release, NOT camera-tested)

For the OM-5 Mark II (E148), stock firmware 1.1. A development candidate for the owner's staged camera checks. It
has been checked only in OM-Emu. **A new firmware package**: dev14's package and card file do not work with it, and its
card file does not work with dev14's package.

## What changed since dev14

Phase 2 of the card-only loader (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md, owner's decisions of 2026-12-03).

- **The flashed part is now only the base.** That is FastEndCb's hook, the loader and its patch engine, the
  settings-schema data (Color Profiles 1–3 / MONO 1–3, ND32 / ND64, Sharpness −5..+2) and resource component 0x101.
- **Everything else is in `OM5MOD/CADUCEUS.BIN`**, a card file of format 2. That covers every hook, the UI words and
  the code bodies. At each power-on the loader:
  - reads the file;
  - checks its base id, CRC-32, bounds and the stock bytes of every site;
  - writes the 70 table entries through the uncached view: the data first, then the hooks, one jump or call inside
    one 16-byte line each;
  - starts the card's code.
- **With the card file, the behaviour is meant to be dev14's.** Every OM-Emu runner gives dev14's results; see Checks.
- **Without the card, without the file, with a file for another base, or with a damaged file**, the camera is stock
  plus the base. The new profile and ND entries are still selectable, and stored values stay valid. Nothing of
  Caduceus runs, and half-press arms nothing.
- **No OK-held bypass** (owner's decision). A crash marker is set while the card's code starts. If the camera
  restarts before the marker is cleared, the next power-on skips the card once.
- **OM's updater is unaffected.** While `DCOLYMP/E1489999.BIN` is on the card, the loader does nothing. **Delete
  it after flashing**, or Caduceus stays off.

## Install

1. Run `python patch.py --release v0.4.0-dev1`. It checks OM's firmware 1.1, or downloads it, and writes
   `DCOLYMP/E1489999.BIN`, `OM5MOD/CADUCEUS.BIN`, `OM5MOD/LOOKS.BIN` and `restore/`.
2. Flash `DCOLYMP/E1489999.BIN` as usual.
3. **Delete `DCOLYMP/E1489999.BIN` from the card.**
4. For the staged checks below, replace `OM5MOD/CADUCEUS.BIN` with the stage's file from this folder,
   `stageN/OM5MOD/CADUCEUS.BIN`. Stage 4 is the full file. A leftover `OM5MOD/GPU.TXT` from older builds should
   be deleted, as for dev14.

## Files and checksums

| File | SHA-256 |
|---|---|
| `DCOLYMP/E1489999.BIN` (the base; flash, then delete from the card) | `e25c57cc6173d91b2abf2653f026802f7163fe342ac594c6815f85bed123afb1` |
| `OM5MOD/CADUCEUS.BIN` (stage 4, the full card file; base id `0xc2b2e682`) | `1cfb31ce3a9b4aa7c88bdf42353af878ae03ad61af795b61f9f57a9aa1595281` |
| `stage1/OM5MOD/CADUCEUS.BIN` (the loader alone: an empty table, a stub body) | `756c9e25924ed6ff52bbcb11eb5093187b43f5a5cd2f24cfdd3c95595614ced8` |
| `stage2/OM5MOD/CADUCEUS.BIN` (the body and the 42 data entries, no hooks) | `646ddd772623655389ed190f2f3dc66d813fa794d67db061521a76445fa03620` |
| `stage3/OM5MOD/CADUCEUS.BIN` (stage 2 plus the 22 UI hooks) | `8c36b30fb80aabdd2b3a20b3457ecc2f2deb3ca4a4ed8034bcd6c545e0c42bdc` |
| `OM5MOD/LOOKS.BIN` (as dev1) | `5e72b197c6d1519b3d580abcf9a97223a98c4a7ea8b03257c119125d0432522c` |
| `restore/DCOLYMP/E1489999.BIN` (OM's 1.1, to go back) | `9de5d77e1d290fa2ed4ebc7d75cee0ed490befbc89566722467d1d421d66d637` |

Stages 1–3 are made from the full file by `tools/mkcardblock.py --stage N`
(`stage_file`). They have the same header fields, and only the table is filtered. Stage 1 also has a stub body.

## Camera checks wanted (staged; research note §4.5)

Flash the base once, then go through the stages by swapping only `OM5MOD/CADUCEUS.BIN`. Stop at the first stage that
misbehaves, and note what the screen showed. If the camera hangs, take the battery out and remove the card file.
Without the file, the base is plain stock behaviour.

**At every stage**, check these:

- **a.** Power-on and normal shooting, with menus, Picture Mode and a few frames.
- **b.** No card in the camera: it starts and shoots as stock. CP1–3 / MONO1–3 can still be picked.
- **c.** Sleep and wake, and power-off and power-on.
- **d.** Wi-Fi (smartphone connection) and USB (connect to a computer), once each, then back to shooting.
- **e.** The OK-held card updater path still works as OM's own. Do **not** flash anything for this. Start it with
  no update file on the card and back out, or check only that it is not blocked.

The stages:

1. **`stage1`: the loader alone.** It writes nothing and starts nothing of Caduceus, so the camera should behave
   exactly as with no card file. This checks the read at start-up, the checks and the timing.
2. **`stage2`: the data entries and the body.** The card's code runs: looks are read, and the state block is
   allocated in the background. No hook is installed, so the menus and photos should still look stock.
3. **`stage3`: the UI hooks.** Caduceus's menus should appear as in dev14:
   - the Color Profile rows, the film roll and INFO stepping looks;
   - the colour wheel and curves;
   - the WB grid and Hold OK.

   Photos are not yet affected: the half-press and image-path hooks are not in this stage.
4. **`OM5MOD/CADUCEUS.BIN` (full): the image-path hooks and `c3d_hook`** (the Color Creator renderer, CPU 1).
   This should behave as dev14 in every respect: photos take the look, tint, gamma, saturation and colour mix.
   Repeat dev14's camera checks (Hold OK to the look, no false "*" on RGB Curves, the GPU drawings).

## Checks (OM-Emu only)

All from 2026-12-03 on this build:

- The strict build of the base and the static rules. These include the hook-line rule and no table entry in a range
  stock writes.
- The build audit and the Python unit tests.
- `run_loader`, which covers:
  - no medium, no file, another base, a bad CRC, a file too large, an altered stock byte (nothing written);
  - the update file present, a late mount, the crash marker, the init refusing, the stores during install;
  - OK held (it still loads).
- `check.py full` passed: 77 tests, 4 skipped; the strict build; the emulator suite; the audit. Its fresh build
  reproduces this package, `e25c57cc…afb1`.
- Every dedicated runner on the base plus this card file passes. `run_ui_activity` fails only its `idle` case, as
  before.
- Three runners needed test updates for the new design: `run_bw_tint`, `run_colour_mix` and `run_tone_icons`. No
  firmware change was needed.
- `run_boot_arm`, with the three stage files.

OM-Emu shows nothing of the caches, DbgSup, CPU 1 / 2 or the real start-up timing. Those are what the camera stages
are for.

## Camera result and diagnostic files (owner, 2026-12-03)

- **The full file restarts the camera** about a second after live view appears.
  - After the restart it starts as stock: the crash marker works.
  - Opening Picture Mode before the restart showed Caduceus's pages, then the camera froze. The battery had to be
    taken out.
- **`stage1` is fine. `stage2` restarts. `diag2b` restarts.** `diag2b` writes back the stock bytes, so it changes
  nothing.
  - The fault is therefore in the install mechanism, not in what Caduceus changes.
  - Stage 1 went through the lock, the checks and the unlock with nothing to write. That leaves two suspects: the
    uncached writes, or the data-cache call that follows them.
- **The first `diag2a` was invalid, and it has been withdrawn.** It used the stub body, but 22 of the data entries
  point into the real body.

**Leading suspect: the data-cache call `0x608442e6`.**

- It is OM's internal routine.
- OM's public wrapper (`0x60844392`) refuses any address or length that is not a multiple of 128 bytes.
- The routine itself works on whole 16-byte lines, then on whole 64-byte lines through `0x60844208`. That second step
  is the call OM-Emu could not run (a sub-CPU command).
- The loader calls it directly on small, unaligned ranges, bypassing that check.
- If that is the cause, the fix is in the flashed loader and needs a reflash.

These diagnostic files all use stage 1's stub body:

| File | What it does | SHA-256 |
|---|---|---|
| `diag2b/OM5MOD/CADUCEUS.BIN` | Stage 2's data writes and the cache call, each writing back the stock bytes (restarts on the camera) | `fda4241a6bc1908d360de327a4588bc7f61ffe8c1f405497a1f78c20ee0ee043` |
| `diag2g/OM5MOD/CADUCEUS.BIN` | The same no-change writes, cut at 16-byte lines and marked as hooks: **no cache call** | `79bc824906338d7efe7c76bce498ce4d14d731be88a7d57e491cd1697889d8a4` |
| `diag2h/OM5MOD/CADUCEUS.BIN` | One no-change data byte in write-protected section 2: **one cache call** | `ca033c73abd78cb1722a44a2c8a12a2ff25b94d0e931dc6c36aee7af4b30d656` |
| `diag2c/OM5MOD/CADUCEUS.BIN` | The 19 data changes that need no body, as written (for later) | `0dc03e7584269b1d2288ab3814abe91660a1ea70109de631a129811ff86eb448` |

**`diag2g` restarts too** (owner): the cache call is not the only fault. `diag2h` was skipped, since it also writes in
the protected range. Since stage 1, the remaining suspects are:

- **(a) DbgSup's write protection** (`0x60000200..0x60cbe7ff`) catching uncached writes as well.
- **(b) The time spent under `f_lock`.** That lock masks interrupts and dispatch. `ld_busy` compares 512 bytes of
  every task's saved stack against every table entry while holding it. That costs nothing with stage 1's empty table,
  but is long with 42–68 entries. OMKit checks only each task's saved PC.
- **(c) Any uncached image write.**

| File | What it does | SHA-256 |
|---|---|---|
| `diag2i/OM5MOD/CADUCEUS.BIN` | 2g's no-change writes above the protected range only: 56 entries | `3c122c7d650a5cdeb71940f8c29374f4cc6b0e603d395affdaa7ce6f0f3ee72e` |
| `diag2j/OM5MOD/CADUCEUS.BIN` | 2g's no-change writes inside the protected range only: 12 entries | `7cb76843f78efc5e911e80884e268abd7e7101bfc3b3c57b763b481b45a32388` |
| `diag2k/OM5MOD/CADUCEUS.BIN` | One no-change byte above the protected range | `bb4d8eb1c147cace23699fbb664f52baed472dfbf418b4a4f65dfba7d6f4078f` |

How to read the results:

- **(a)** predicts that 2j restarts and that 2i and 2k are fine.
- **(b)** predicts that 2i restarts, that 2k is fine, and that 2j (a fifth of the scan) is most likely fine.
- **(c)** predicts that all three restart.

**Results:** `diag2k` restarts. `diag2j` was fine on its first start and looped on its second. `stage1` started cleanly
five times out of five. So one no-change write is enough to trigger the fault, intermittently, with loops that begin
after the loader has finished.

OMKit writes the same way: lock, check, uncached bytes, byte 0 last (`src/platform/om5m2/fw1100/drv.c`
`drv_code_jump`). What differs is where and when:

| File | What it does | SHA-256 |
|---|---|---|
| `diag2m/OM5MOD/CADUCEUS.BIN` | One no-change 5-byte write at OMKit's camera-verified site `0x602d7964`, at the usual time | `5e761d0c24a957a598ff491b802054efaa12e711faeeb35412c0b2b4f0b35d0e` |
| `diag2n/OM5MOD/CADUCEUS.BIN` | 2k's no-change byte, written 15 s later: the stub's `init` sleeps first | `311221f7243f3129a5cd60e0320ff42d69f02b66334a203ac434c2f2bb8e2ef0` |

**Results:** `diag2n` did not loop, but the camera stopped responding after about 40 s and needed a battery pull.
`diag2m`, OMKit's own site, looped on one start out of two. Neither when nor where explains the fault.

| File | What it does | SHA-256 |
|---|---|---|
| `diag2r/OM5MOD/CADUCEUS.BIN` | Records the crash: its `init` appends the previous start's crash record to `OM5MOD/CRASH.TXT` (see below), then the loader makes 2k's no-change write | `2b106bd8f1e0ee293d023c3e0eb563755334ad4baed013579609013020c117cb` |

What `CRASH.TXT` holds for each start:

- the loader's last step word;
- for each of CPUs 0–2, the 16 words of OM's NMI record at `0x62ad5580` + 0x40 n: task, sp, psw, pc, cause, … and
  the registers (OMKit `drv.c` `drv_crash_read`).

The record survives a restart but not a battery pull. Source: `tools/dev/diag2r_body.s`. OM-Emu shows the record built
and the install completing (diag 14). It cannot show the file being written, because its card does not reach the host.

**Results:** `diag2r` froze rather than restarting, and its records show no NMI on any CPU. With no card file and with
`stage1`, the camera stayed responsive through menus, OK and INFO, a photo and power-off. Every file that makes even
one write hangs or restarts it.

| File | What it does | SHA-256 |
|---|---|---|
| `diag2s/OM5MOD/CADUCEUS.BIN` | An empty table, so the flashed engine writes nothing. The card's own `init` makes 2k's no-change write itself, OMKit's way: `f_lock`, check, one uncached byte, `f_unlock` | `0b344368c907a1f7aaed1954407521a7017771ac4d25a1057fa0a923962efc0f` |

**Results:** the owner reports `diag2s` looked healthy on all three runs (2026-12-03). How long the UI was used on
those runs is not recorded. Nothing in `diag2s` records its own path, so these three runs do not show that its compare
matched and its store ran. If the compare mismatched, it skips the store and `init` still returns 0. Nor do they rule
out a start where the crash marker made the loader skip the card: stock plus base looks the same. What makes a match
likely: on each `diag2r` start that wrote `CRASH.TXT`, the loader had already compared the same byte with the same
value, `0x18`, before calling `init`. `diag2s` also changes three things at once: where the writing code is (card body,
not the flashed engine), when the write happens (inside `init`, before the loader's lock) and how much work the lock
covers (no stack scan, no table walk).

| File | What it does | SHA-256 |
|---|---|---|
| `diag2t/OM5MOD/CADUCEUS.BIN` | `diag2s` with a record for each start. Under the lock, `init` is `diag2s`'s write plus four instructions that keep the outcome on the stack. After `f_unlock` returns, it appends one line to `OM5MOD/DIAG2T.TXT`. `start` then appends `T` | `5aae0a2038ed0033ab08e85423c75869fa4f59f26172b75b971a4faaaf506696` |

Each start's lines in `DIAG2T.TXT`:

- **`P<8 hex> B<2 hex> S`, then `T`:** the compare matched, the byte was stored, `f_unlock` returned, and `start` ran.
  - `P` is the loader's step word from the previous start, if it survived: 14 means the previous start finished.
    `00000002` means the previous start skipped the card because of the crash marker. 0 or other values mean it did
    not survive.
  - `B` is the byte read under the lock.
- **`X` instead of `S`:** the compare mismatched and nothing was written. That start was a stage 1 start, and its
  behaviour says nothing about the write.
- **`S` with no `T` after it:** something between `init` and `start` went wrong, or `start` could not write the file.
- **No line for a power-on:** the card did not run. Either the crash marker skipped it (the next start's `P` shows
  `00000002` if it survived), or the loader stopped earlier.

OM-Emu runs both paths: `P00000000 B18 S` as built, and `X` with the compare changed to `0x19` (`run_boot_arm`
`diag2t-omkit-write-logged`). Source: `tools/dev/diag2t_body.s`.

**Results:** `diag2t` gave four starts, each `P00000000 B18 S` then `T`. The owner reported three power-ons, all
healthy (2026-12-03); the fourth record is not yet explained. So the compare matched, the byte was stored and the lock
was released on every start recorded. A no-change write made OMKit's way from card code, in `init`, was harmless on
those starts. `P` was 0 every time, so the step word does not survive a normal power cycle; don't rely on it.

## The probe base (a camera diagnostic, reflash; never a release)

This is a read-only control for the flashed engine. 2s and 2t changed three things at once: where the writing code
lives, when the write happens and how much the lock covers. The probe base keeps the flashed engine's whole path and
removes only the store.

**What changed:**

- `firmware/om5ii-probe`: `loader.s` built with `LD_PROBE`. The normal base still builds to package `e25c57cc…afb1`.
- On the lock's last attempt it reads OMKit's microsecond down-counter (`0x9890014c`) once after `f_lock` returns and
  once before `f_unlock`. After `f_unlock` returns, it stores both readings and the attempts left (d2, from 250) at
  `0xa377ff20..2b`.
- An entry flagged `0x80` is traversed and its new bytes read, but the store to the image is skipped. The stack scan,
  the locked recheck, the table walk, the unlock, `start` and the task's end are unchanged. The few added instructions
  are the same in both files below.
- Base id `0x50524f42`: it refuses ordinary card files, and the ordinary base refuses these (step 7, nothing runs).
  `sharp_values` moved 18 bytes (the engine grew); the schema pointers follow it.

**Files:**

| File | What it does | SHA-256 |
|---|---|---|
| Probe base package (`DCOLYMP/E1489999.BIN`, not distributed; built by `tools/oly_patch.py firmware/om5ii-probe`) | The flashed probe base | `096bae45df079005683604495bcab4f6f768b8619115ff508dae3b8e56e9fc74` |
| `probe-dry/OM5MOD/CADUCEUS.BIN` | 2k's one no-change entry (`pm_act_ptr`'s first byte), flagged dry: everything but the store | `d9a485a476c5cb54a860291a83480275a973ec80d98fa8e98c7b30080d5c70aa` |
| `probe-write/OM5MOD/CADUCEUS.BIN` | The same entry, written, as 2k | `22cf8d7bfc22e0be668261fd3b117725ffc3de0443dc82ebe792407db63a2f38` |

Both files' `init` clear the probe words. `start` appends `P<step word> D|W T<t0> <t1> R<attempts left>` to
`OM5MOD/PROBE.TXT`; no card I/O happens under the lock. The lock was held `(t0 - t1) & 0x3fffffff` µs. `R000000FA`
means the first attempt succeeded.

**OM-Emu:** `run_boot_arm --probe` passes all four cases:

- `dry` and `write` log their line and install (diag 14);
- a test-only dry entry changing a spare byte (`0x604ef400`) leaves it unchanged;
- the same entry, written, changes it.

**Reading `PROBE.TXT`** (corrected after an outside review, 2026-12-03):

- `T` covers only the final attempt that got the lock. It runs from just after `f_lock` returns to just before
  `f_unlock`, so the lock and unlock calls themselves are not included.
- A busy attempt (`lt_wait`) unlocks without the second reading and stores nothing. `250 - R` counts busy attempts but
  says nothing about how long they took.
- **No row** can mean: every attempt was busy; the locked recheck failed (the loader unlocks, never calls `start`);
  the camera froze before `start`; or the append failed. The current record cannot tell these apart.
- **A fresh row followed by a freeze** means the loader had already returned from `f_unlock` and reached `start`, so
  the fault comes later.
- The probe adds a timer read between the store and `f_unlock`. A peripheral read may stall the core or change the
  order of pending memory traffic. It is the same in `dry` and `write`, but it is one way the probe differs from
  dev1's 2k.

**Camera order:**

1. Three `probe-dry` runs. Note the log's length first, or start a fresh one. Film each run on a phone from power-on,
   through the same 60 s of use, to power-off. The video ties each row to a run and catches an unnoticed restart.
2. If all three are healthy, three `probe-write` runs under the same conditions.
3. Stop when a result changes the decision:
   - **`dry` fails:** pause the `write` runs, and check whether that run appended its own row. Also note whether the
     freeze came before or after the first button press.
   - **Only `write` fails:** run `dry` once more on the same base, to check that the symptom follows the file.
   - **Both are healthy:** reflash dev1 and run plain `diag2k` as the control.

**Probe results (owner, 2026-12-03):**

| Line | Start | Lock held | When |
|---|---|---|---|
| `P00000000 D T3FE79432 3FE75DD3 R000000FA` | `probe-dry`: healthy (one start) | 13 919 µs | 1.60 s after the counter started |
| `P0000000C W T3FE59F64 3FE568F4 R000000FA` | `probe-write` | 13 936 µs | 1.73 s |
| `P00000000 W T3FDC07CE 3FDBD176 R000000FA` | `probe-write` | 13 912 µs | 2.36 s |

What this shows:

- `probe-write` froze. Its rows show that the loader got the lock on the first attempt, wrote the byte, returned
  from `f_unlock` and reached `start`. So the camera does not hang inside the lock; the fault comes afterwards.
- `dry` and `write` held the lock equally long, so in this pair the store is the only difference.
- The engine holds the lock, with interrupts and dispatch off, for about **14 ms**. 2t's card store held it for
  microseconds.
- `P0000000C` means some start before that row ended at step 12, without calling `start`. It also means the word
  survived into the next start, which happens on a restart without power loss. That points to an unrecorded start
  that then restarted on its own.

After this, the owner reflashed the dev1 base.

**The next pair (card only, dev1 base).** It separates "a store at the end of a long interrupts-off window" from "a
store by the flashed engine". Both files have an empty table, so the engine writes nothing and holds its lock only
briefly. `init` does 2t's store inside a lock that the card body itself holds as long as the engine's: f_lock, then
spin on the counter until 13 900 µs have passed, then the store, then f_unlock. `diag2v` is the same without the
store. After `f_unlock`, `init` appends `P<step> L B<byte> S|N T<t0> <t1>` to `OM5MOD/PROBE.TXT`; `start` appends
`E`. Source: `tools/dev/probe_spin_body.s` (`--defsym NOSTORE=1` for 2v). OM-Emu: both log and install. `probe-spin`
is the same `diag2u` body for the probe base.

| File | What it does | SHA-256 |
|---|---|---|
| `diag2u/OM5MOD/CADUCEUS.BIN` | Lock 13.9 ms, then 2t's store | `10e8b9ea27d70fc9a350b2aae51cae8540cdaf0f3def9b23bf5325d66527f7e2` |
| `diag2v/OM5MOD/CADUCEUS.BIN` | Lock 13.9 ms, no store | `a8cd7f4ec023d0be723f671983480030506ca53c686f81e8b19c202a51204bae` |
| `probe-spin/OM5MOD/CADUCEUS.BIN` | `diag2u`'s body for the probe base | `891efcfd6bbb12044356834bd5974fab7c4e5cf228674ff48c1c9c6d9eb74623` |

**Results (owner, 2026-12-03):**

- **`diag2u`:** three starts. The first was healthy, with lock held 13 900 µs at 2.38 s. On the second and third the
  camera froze for a moment and restarted by itself, then was fine. Those two starts logged no line.
- **`diag2v`:** two starts. The first was healthy, with lock held 13 900 µs at 2.41 s. The second froze briefly and
  restarted, then was fine, and logged no line.

Reading:

- The failing starts left no line, so the fault came during `init`: while the lock was held or soon after it. It may
  also have come just after the line was written but before the card's file system saved it.
- "Fine afterwards" is the crash marker at work: the restart that followed skipped the card once.
- **The store is not needed.** 2v holds the lock 13.9 ms without storing anything, and it failed too.
- The pattern over every file so far:
  - those whose lock is short were clean on every start: no card file, `stage1` (empty table), 2s and 2t (a store
    under a lock held for microseconds);
  - every file with a non-empty table (the engine's stack scan runs per entry: about 14 ms for one entry) or with a
    deliberately long lock failed on some starts.
- Leading hypothesis: holding `f_lock` (interrupts and dispatch off on CPU 0) for about 14 ms, in the busy
  start-up period about 2 s after power-on, breaks something.
- Caveat: the numbers are small. 2u failed 2 of 3, 2v 1 of 2, and `probe-dry` passed its only run.
