# Photo walk restarts (owner's CORE.LOG, 2026-12-17)

Host analysis only. Nothing here is camera-tested; the cause below is an inference, with the test that would
confirm or rule it out.

## The log

- Build: `OMKit core 1.46 debug (caduceus-0094-2a85c61f)`, the round 66 debug card
  (`caduceus-0094-round66-debug.zip`, SHA-256 `fe45a8ba…f015`; CORE.BIN `c6520cbc…592a`, which carries the stamp).
  0.2.0 line, branch `claude/gracious-hawking-m2yccw` at core 0094 (`8e3fee6`), CADCOLOR 0.64.
- 15 power-ons (one at 00:09, the walk 14:48-15:31, camera clock). 12 ended with a power-off. Three did not, and
  each next run starts 1-3 s later with the RAM log of the run before, so they are restarts, not battery pulls.

| Run | Power-on | What was done | Last records (RAM log) | Core task |
|---|---|---|---|---|
| `D63EAAFA` | 1 | Studio from the control panel, OK on Portra 400 over Kodachrome64 | 12756 `full screen over: kind tables back (…; core)`, 12757 `look 1, Portra 400` | place 13 (modules) at 12756 |
| `FC7F463C` | 1 | control panel Picture Mode cell (item 111) to Studio | 26430 `strip's C3D drawing starts as kind 7`, 26435 `controls left out` | place 1 (idle) at 26345 |
| `1A2B6879` | 2 | the same again, 2.5 s after ready | 6126 `starts as kind 7`, 6130 `controls left out` | place 1 (idle) at 6029 |

- `FC7F463C` and `1A2B6879` are one signature: Studio opened from the control panel's Picture Mode cell (item 111; the log's "trash button to the module's visit" only notes that the visit took over the trash key, not a press), the camera gone within about
  10-15 ms of the kind-7 swap (the core task's power probe, 10-50 ms after an entry in every good entry, never came).
  The same frame (25,748 bytes, 200 records) and panel addresses opened fine in five other runs.
- `D63EAAFA` is the leave: the core task put the kind tables back (12756) and the camera was gone before the next
  record (in a good leave, `colour tables on` follows 7 ms later).
- Common to all three: the last record is 1-5 ms after `kt_write` (editor.c), the rewrite of mode 1's word in the
  five C3D kind tables at 0x6051cccc. The log has about 24 such writes (13 swaps to kind 7, 11 back) and 3 restarts.
  Earlier unexplained restarts end the same way: round 24 (tables back, "the RAM log stops within a millisecond"),
  round 28 (tables back after a shot), R5-35 `DC0A58E6` (20 ms into a control panel entry), R5-37 `FD5EAC05`
  (kind 7 start the last line), round 63 (back and swapped again 88 ms apart).
- Not involved: CREATPRF pictures (set at boot, 3.4 s and more before), memory (no fails, arena half free), stacks
  (2 KB of 16), frame size, the grain allocator (`D63EAAFA` turned grain off at the leave, as two good runs did).

## The firmware call in kt_write (static, Ghidra E148-1100)

`kt_write` writes the words through the uncached alias, then calls `drv_dcache_inv_fw(0x6051cccc, 0xdc)` =
`f_dcache_inv` 0x608442e6. The same call opens every frame of the Color Creator renderer hook on CPU 1
(`drv_edp_draw`, "the kind tables (never dirty): CPU 1 reads them afresh, if it does").

- 0x608442e6 is the body of the kernel's invalidate service, SVC 0x15c00024 (dispatcher 0x60844584, table
  0x60845970 entry 35 -> 0x6084464a -> 0x60844392). The service refuses any address or size that is not a multiple
  of 128 (0x60844392: `divu 0x80`, -1). Stock code reaches it only through that check (wrapper 0x600512e9, one caller
  0x60055dae). Core calls the body directly with an unaligned range (0x6051cccc, 0xdc), outside the service's entry
  and exit (0x60844468 / 0x60844519, which also refuse a caller in the wrong state with -2).
- L1 half, 0x60844093: per 16-byte line, by tag, with interrupts off and the D-cache off on this CPU. Range-bound.
- L2 half, 0x60844208 -> 0x60844160 with bit 1: for a cached address (0x60000000-0x80000000) it **ignores the
  range** - it sets bit 1 of the calling CPU's L2 control register (0x98100000 + CPU x 0x400, CPU id at 0x8050) and
  spins until it clears. Only uncached addresses (0xa0000000-0xc0000000) use the range windows at 0x98100c00..c2c.
- The firmware's own "flush everything" (0x60069fbf) uses bit 0x10 on the same register (with the L1 written back
  first), never bit 1. Clean (0x60844291) and clean+invalidate (0x60844232) also use 0x10 for L2.
- OMKit's own profiles code (pictprof.c, `fw_cache_inv`) avoids this function by default: "on the camera it has not
  been tried"; it pushes lines out by reading instead (proven since core 0.64).

**Inference (not proven):** bit 1 is the invalidate op of the calling CPU's whole L2. If that L2 holds data not yet
written back, each `kt_write` (CPU 0: the GUI task at an entry, the core task at a leave) throws away whatever the
camera's tasks on CPU 0 had just written, and the camera restarts a few ms later - the three restarts here. The
per-frame call on CPU 1 would give the rarer restarts in the middle of a visit (R2-13; R5-2 "each right after a
Studio frame"). Against it: a whole-L2 drop of a write-back cache would be expected to crash far more often than
about 1 write in 8, so the L2 may be mostly write-through, or bit 1 may be something else. The register's meaning is
not documented anywhere we have.

## What would settle it (owner's camera, one debug card)

Remove the call, not add a guard: the kind tables are read by the five display functions on CPU 0; nothing found on CPU 1
reads them (the bridge takes the kind from the request), so the per-frame call there looks purposeless. Write the words through the uncached
alias as now, then drop CPU 0's stale lines by reading (as pictprof's `evict_cache`), or with the L1-only routine
0x60844093, and drop the call in `drv_edp_draw`. If the restarts at control panel entries and leaves stop, the cause
is confirmed; if they go on at the same rate, the cache op is ruled out and the next suspect is the swap itself (a
drawing ordered under one kind and finished under the other).

## 0.3.0 line

`omkit3/patches/0017-feat-om5m2-A-drawing-on-the-picture-mode-screen-for-.patch` carries `kt_write` with the same
`drv_dcache_inv_fw(kt[0].table, KT_SPAN)` and the same call at the top of `drv_edp_draw`. Upstream OM Kit (pin
`cb0eab7`) has no such call. So the cause, if confirmed, is still there, and only in patch 0017's editor.c.
