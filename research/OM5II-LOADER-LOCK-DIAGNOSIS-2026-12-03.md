# OM-5 Mark II card-only loader: why the camera hung or restarted (camera diagnosis, 2026-12-03)

Status: diagnosis from camera evidence (owner, 2026-12-03). The fix (steps 1–3 below) is built in
`releases/v0.4.0-dev3` (2026-12-04, owner-approved; dev2 was the same without the cached table reads and was
superseded before it was flashed), OM-Emu only; not camera-tested.
Branch `claude/busy-ritchie-jfiflk`. Dev candidate `releases/v0.4.0-dev1`; every file and result is in its
[README](../releases/v0.4.0-dev1/README.md). Design of the loader: [OM5II-CARD-ONLY-LOADER-2026-12-03.md](OM5II-CARD-ONLY-LOADER-2026-12-03.md).

## Finding

The flashed loader holds the firmware lock `f_lock` (0x6006e645, d0 = 0: interrupts and dispatch off on CPU 0) for
about **14 ms**, measured on the camera, with a table of **one** entry. Holding the lock that long, about 2 s after
power-on, makes the camera restart or hang on some starts. The image store is not needed for the fault: a lock held
13.9 ms with no store failed too.

The time goes to `ld_busy`. Under the lock, it walks every CPU-0 task's saved stack (128 words each) and, for every
stack word, walks the card table. The table is read through the uncached view (`LD_BUF_U`), several loads per entry
per word. With the full card's 70 entries the lock would be held far longer, which fits the full card failing about
1 s into live view.

The "no-change write" theories tested earlier were wrong, and not needed to explain any result:

- the data cache;
- DbgSup;
- the protected range;
- the site;
- the write's timing.

Every file that failed had a non-empty table (so a long `ld_busy`) or a deliberately long lock.

## Evidence (camera, owner, 2026-12-03)

| File | Lock held | What runs | Result |
|---|---|---|---|
| no card file, `stage1` | short (empty table) | everything but writes | clean (stage 1: 5 of 5, with use) |
| `diag2s` | µs (card code) | OMKit's no-change store from card `init` | 3 healthy runs (unrecorded) |
| `diag2t` | µs (card code) | 2s, recorded | 4 × `B18 S` + `T`, healthy (3 power-ons reported) |
| 2b, 2g, 2j, 2k, 2m, 2n, 2r | engine, ≈14 ms+ | 1 to 68 no-change stores by the flashed engine | restarts, loops or freezes on some starts |
| probe base, `probe-dry` | 13 919 µs | 2k's entry, store skipped | 1 start, healthy |
| probe base, `probe-write` | 13 936 / 13 912 µs | 2k's entry, stored | froze, after writing its rows |
| `diag2u` (dev1 base) | 13 900 µs, card `init` spins | empty table; card store after the spin | 1 healthy; 2 brief freezes then a restart, no row |
| `diag2v` (dev1 base) | 13 900 µs, card `init` spins | the same, **no store** | 1 healthy; 1 brief freeze then a restart, no row |

How the lock was timed:

- OMKit's microsecond down-counter at `0x9890014c` (`drv_ticks` = 0x3fffffff − value) was read just after `f_lock`
  returned and just before `f_unlock`.
- The probe base (`firmware/om5ii-probe`, base id `0x50524f42`) stored both readings after `f_unlock` at
  `0xa377ff20..2b`. The card's `start` logged them to `OM5MOD/PROBE.TXT`.
- `diag2u` / `diag2v` time their own lock in the same way.

The numbers are small: 2u failed 2 of 3 starts, 2v 1 of 2, and `probe-dry` passed its only run. But the split
between short and long locks holds across every file run so far.

Side observations:

- After a failed start the camera restarts, then runs normally: the crash marker (`0xa377ff00`) skips the card once.
  Starts that fail early leave no log row.
- The loader's step word (`0xa377ff08`) usually reads 0 at the next start after a normal power cycle. Once it read
  `0x0000000C` after a restart without power loss, from an unrecorded `probe-write` start that ended at step 12.
- `probe-write`'s rows show its freeze came after `f_unlock` and the call to `start`. Those starts failed later than
  the 2u/2v ones. The mechanism behind either symptom is not known: possibly another CPU, a watchdog, or a start-up
  task with a deadline. Nothing was recorded in OM's NMI record (2r).

## The fix (steps 1–3 built in v0.4.0-dev3; needs one reflash)

Keep the locked part to microseconds, as OMKit does:

1. **Before `f_lock`:** copy each hook entry's site (start, start + 16) into a small array in cached memory, such as
   the task's stack or a DRAM-gap block read through the cached view. Record the overall lowest and highest address.
2. **Under the lock, `ld_busy`:** per stack word, a range test against the lowest and highest address, then the
   array. No uncached table reads.
3. **Keep the probe's timing in the normal loader** (two counter reads, stored after `f_unlock`), so every start
   reports how long the lock was held. Plan to log it from the card.
4. **If the scan is still too long with 70 entries:** run the full scan under a lock that only stops task switching
   (to be found in the firmware: what `f_lock`'s dispatch-off call `0x60031397` does). Then take `f_lock` only for a
   final quick scan, the recheck and the stores.

   **Found (static, E148 1.1 disassembly, 2026-12-04; not run):**
   - `f_lock` (`0x6006e645`, d0 = level) first turns dispatch off, through `k_dis_dsp` `0x60031397`. It does that only
     when the kernel is running (`0x8ff006fc` = `0x77777777`), the caller is not a handler, and dispatch is still on.
     `k_dis_dsp` sets the CPU's dispatch-off byte (`[kcb+0x1c]+2`) and status bit 4.
   - Then `psw_raise_im` (`0x60054dbf`) sets the PSW interrupt mask to `d0 << 8`, but only when that is below the
     current mask.
   - It returns the old PSW, with bit 31 set when this call turned dispatch off.
   - `f_unlock` (`0x6006e68e`) restores the PSW (`0x60054de0`). When bit 31 is set it turns dispatch back on, through
     `k_ena_dsp` `0x6003147f`, which also runs any pending dispatch.
   - So **`f_lock` with d0 = 7 should be the dispatch-only lock**: task switching stops and the interrupt mask is left
     alone. d0 = 0, as now, masks every maskable interrupt too.
   - The step-4 scan would run under `f_lock(7)`, then `f_lock(0)` for the final check and the stores. Names are in
     `tools/ghidra/annotations/`.

**As built (2026-12-04, `loader.s`):**

- `ld_sites` runs once, after the first `ld_check` and before `init`. It fills an 8 KiB byte map at `0x63700000`
  (cached view): one byte per 16-byte line, index `(address >> 4) & 0x1fff`. A site marks the lines of its range
  `[start + 1, start + 15]`, at most two. It also writes a list of `start + 1` at `0x63702010`, with its end at
  `0x63702000`.
- Under the lock, `ld_busy` reads one map byte per stack word. It walks the list only on a hit. A hash collision
  only costs a walk.
- At most 512 hooks: a longer table ends at step 10, before `init`. `patch.py check_card` and `card2` enforce the
  same limit.
- Timing: `LD_T0_U` / `LD_T1_U` / `LD_TRY_U` = `0xa377ff20` / `24` / `28`, stored on every install, as the probe
  stored them.
- dev3: after the CRC check, `f_dcache_inv` drops this CPU's lines for the header and table (outside the lock).
  From then on `ld_check`, `ld_sites` and `ld_write` read the table through the cached view (`LD_BUF_C`). dev2 still
  read it uncached under the lock, about 1,800 + 1,200 reads for the full card. A stale line could only fail the
  stock-byte check, so nothing would be written (step 10).
- Under the lock, the uncached accesses left are the image itself: the recheck reads (680 bytes for the full card) and
  the 680 byte stores.
- The camera files `diag2w` (2k's entry) and `diag2x` (all 70 entries, unchanged) log the lock time to `PROBE.TXT`.
  If `diag2x` reads milliseconds, go to step 4.

The base id does not cover the loader code, so every existing card file stays valid. After the loader changes:

- `python3 tools/oly_patch_record.py firmware/om5ii --stock STOCK --work DIR` re-records the hashes;
- `run_loader` and `run_boot_arm` must still pass;
- the probe cases (`run_boot_arm --probe`) must still pass.

Camera order after the reflash:

1. 2k's file: clean, and the lock should read in microseconds.
2. `stage2`, then `stage3`.
3. The full card.

## Where things are

- **Card files:** `releases/v0.4.0-dev1/diag2*/`, `probe-*/`.
- **Card-body sources:** `tools/dev/diag2r_body.s`, `diag2s_body.s`, `diag2t_body.s`, `probe_body.s`,
  `probe_spin_body.s` (assembled at 0x63601000; hex in `tools/mkcardblock.py`).
- **Probe base:**
  - `firmware/om5ii-probe/` (its own `patch.json` and base id);
  - the probe code is `LD_PROBE` in `firmware/om5ii/loader.s`;
  - `tools/oly_patch.py` now passes `-I <source folder>` so the probe's `loader_probe.s` can `.include` the shared
    loader.
- **Emulator:**
  - `python3 tests/run_boot_arm.py --emu OM_EMU --build B --case diag2t... / diag2u... / diag2v...`;
  - `--probe --build <probe build>` runs the probe cases.
  - `tests/boot_arm_assert.mjs` checks the logged line (`line`, `line_re`), the probe words and an image byte.
- **Reviews:** two outside reviews (ChatGPT) were prompted from `generated/review-prompt-*.txt`. They are not in the
  repository. The second agreed with the probe design and corrected how `PROBE.TXT` is read. Those notes are in the
  README.
