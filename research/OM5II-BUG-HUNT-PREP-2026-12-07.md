# Bug-hunt prep: static traces of the four open camera bugs (2026-12-07)

Status: static reading of OMKit core (patches 0001–0025) and CADCOLOR, with
two changes made from it. Nothing here has been confirmed on a camera; every
conclusion needs the owner's next log. The bugs are the four rows in
ROADMAP §1.

## 1. Log lines lost before a restart

**Trace.** `src/core/log.c` formats each line into a 32 KB ring. The service
loop runs every 250 ms (`SERVICE_MS`), and `log_service` writes the ring to
`LOG/CORE.LOG` only after `LOG_QUIET_MS` (500 ms) without a new line, or
after `LOG_MAX_WAIT_MS` (3 s) of steady logging. A reset inside that window
loses everything still in the ring. With Studio drawing and logging, the log
is rarely quiet, so up to 3 s of lines can go. This explains why restarts
like `74EC2D51`, `DE84EC2E` and `90C4AC9F` end with nothing after `ready`.
`log_checkpoint` flushes at once, but only in debug builds at the debug
level.

**Fix (patch 0026).** A WARN or ERROR line sets a flag, and the next service
writes the ring regardless of quiet, so within 250 ms. A steady stream is
written every 1 s instead of every 3 s. The retry pause for a missing card
still applies, so a card that is out does not get a write attempt at every
tick. Each write is one `fwrite` plus `fflush` of an open file, at the same
cost at any length (log.c header). The extra card traffic is at most one
portion a second.

**What it cannot fix.** A fault that resets the CPU within the same 250 ms
tick still loses its last lines. For those, the debug core's NMI record
(`redesign-11-debug`) remains the tool.

## 2. `isp: override refused: -2` when stepping CP3 → CP2 → CP1

**Trace.** `drv_isp_set` (`ispdrv.c`) allows one slow table change per
second (`MIN_CHANGE_US`). A change within that second returns -2 ("too
soon"). Core logs this at DEBUG only, because it is the owner module's
retry, not a fault. CADCOLOR's `publish` keeps `dirty` set on -2, and its
250 ms `step` publishes again for whatever profile is current by then.

The owner's log (`AD3AA5C6`) shows:

```
55899 profiles: the user chose colour 2
56156 D isp: override refused: -2
56246 profiles: the user chose colour 1
```

CP2 was on screen for 350 ms, inside the 1 s window that CP3's own change
had opened. By the next step the camera was on CP1, so the retry rightly
published CP1, not CP2.

**Conclusion.** This is expected behaviour, not a lost look. A profile passed
through in under a second is skipped. One that stays shows its tables at
most 1 s after the window opens. No change is proposed. If the gap is still
visible on screen when a profile is held, the throttle itself
(`MIN_CHANGE_US`) is the next thing to look at, and that is a core change.

## 3. Restart on SCP → Picture Mode right after power-on (`90C4AC9F`)

**Trace.** No log line came after Studio's entry, and the next run's NMI
record was empty (all `ffffffff`). In the first seconds after `ready`:

- The modules' boot work is still finishing: tables are loaded and the stock
  list is captured.
- The 0016 picture-mode-key entry arms on the SCP key.
- Studio's first visit begins and allocates.

Finding 1 means the lines that would place the fault were very likely still
in the ring.

**Proposal.** No code change until a log with patch 0026 exists. With 0026
on the card, the owner should repeat "power on, SCP, Picture Mode at once"
about five times with `[log] level = info`. If it restarts again, the last
lines now reach the card unless the fault is within one tick.

Since 4e2d887, CADCOLOR installs OMKit's grain hooks at boot on every card.
That is new start-up work this run did not have. If the restart rate rises,
`[CADCOLOR] effects = off` takes it out and is the first switch to try.

## 4. Photo crash after Studio changed the picture mode (`E0CB4C6A`, `0A9356F4`)

**Trace.** In one OK press, `home_apply` does all of these:

- calls `pm_select` (core API 34, through `drv_ui_select`);
- writes the recipe's cells (`write_look`, now with WB and Kelvin too);
- sets the profile's effects (API 38);
- in the next 250 ms step, publishes CADCOLOR's colour tables (`isp_override`).

The stills path then meets a new mode, new cells and new tables at the
first shot. When the camera was already on CP2, the same apply took 4
photos without a crash (`AD3AA5C6`). That points at the mode change, or at
its overlap with the tables, rather than at the tables alone.

**Test switch (CADCOLOR, this commit).** `[CADCOLOR] settle_ms = N` (0–5000,
default 0 = off) holds the tables back for N ms after Studio changes the
picture mode. This applies to the home profile, a monochrome profile chosen
from Studio, and a stock mode. While held, `publish` keeps `dirty` set and
returns, and the next step after N ms publishes as before. The log line
`studio: tables held N ms after the mode change` marks each hold.

How to use it:

- Run with `settle_ms = 1500`, apply from Natural, and wait 2 s before
  shooting.
- **No crash:** the overlap is the cause. Make the hold the default, or
  better, hold until the camera reports the profile change.
- **Still crashes:** the mode change alone is the cause. The next cut is
  `[CADCOLOR] effects = off`, then a run with no tables at all, from an
  empty profile.

## Summary

| Bug | Finding | Change |
|---|---|---|
| Log loss | Lines wait 0.5–3 s in RAM | Patch 0026: urgent flush, 1 s stream cadence |
| `-2` refusal | Designed 1 s throttle; CP2 only passed through | None |
| Early SCP restart | No evidence in the log; finding 1 is why | None until a 0026 log |
| Photo crash after mode change | Mode change, cells and tables in one press | `settle_ms` test switch, off by default |

## Camera, 2026-12-07: the debug card's log (`caduceus-bughunt-0026-debug.zip`)

The owner shot and changed profiles; the camera restarted five times (runs `27DBEF7B`, `386325BA`, `352886D7`,
`C3457FD3`, `4407CD98`). No `NMI record` line appeared at the next start.

- **Every start logged `E grain: the look's grain hooks not installed, step 92`.** Step 92 is `drv_code_jump`
  refusing the 0023 shading hook at `0x6038a5ad`. Its 5 bytes cross a 16-byte line (`0x6038a5b0`), so the guard
  refuses it (rc 2).
- **Half the hooks stayed live.** By then SET, SEL, H2, H3 and D were already in, and W was never put in.
  `install()` returned the step but left those hooks live. `grain.c` then gave up (`ngrn = 0`) with half a set
  running on Natural's stills key.
- **The first restart fits it.** Run `27DBEF7B` restarted right after a shot in Natural, with no Studio change.
- **Why only now.** This came in with CADCOLOR taking the grain route at boot on every card (4e2d887 / 0025).
  Before that, only FILMLOOK cards ever ran `install()`.
- **Fix, patch 0028.** G moves to the gate's mode test, `0x6038a5a1`: 5 bytes in one line, with nothing branching
  into them. The trampoline does the displaced dispatch on P+8: 1 goes to the planner call, 0 or 2 to the key
  test, anything else out. `install()` now removes the hooks already in when a later step fails.
- **Not every crash may be this one.** The earlier photo crashes (redesign-10, before the grain route) remain open.
  The next log should show `grain: the look's grain by CADCOLOR` instead of `step 92`.

**WB.** A recipe saved with Daylight left the camera on Underwater, although `CADCOLOR wrote 3 values, from
setting 1578`. CADCOLOR's WB mode numbers had been taken from the shift table's order (`0, 18, 3, 1, …`). Setting
1578's own descriptor lists the WB menu's order (`0, 6, 8, 7, 1, 3, 18, 17, …`), so 18 is Underwater. Daylight,
Shade and Cloudy are now 6, 8 and 7. The shift cells keep the shift table's order.
