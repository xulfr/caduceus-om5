# Old OMKit files after a USB Storage copy (E148 1.1)

Owner, 2026-12-22: Storage mode, delete `OMKIT`, copy the new one, unplug, lever off, a few seconds, lever on - the camera always
shows the previous card. A second off and on loads the new files. **Cause not confirmed**; no fix for it yet.

## Observed

- The new card's first logged run is always "boot 1" with `CORE.STA` made, and no trace of a run before it on the card
  (cards 0028, 0034, 0036 and the OM Kit card).
- Log of card 0028: the run before the first logged one, 0646B88A ("power-on 1", 67.7 s), ended with a power-off; its last
  line is `store CORE: cannot open C:\OMKIT\STORE\CORE.STA`. This line comes only for a slot that this run had already read or written
  (`in_place`) with the volume mounted. So that run began on the old folder and was still going after it was replaced.
- Run 7CAAC425 (log c4ad3027) is the same shape: "power-on 1", 63 s, the old core, nothing on the card.
- Ordinary lever-offs reach the card-off gate 0.9-1.5 s after the lever flag. The owner's usual wait is several seconds.

## Inference

The old run stays in memory: the first lever-off after Storage does not end it. The loader reads the card only at a full
start, so reading a stale card is unlikely. Why the lever-off does not end it is open.

## Firmware, static reading

- `executePowerOffSubAppStateMisc` `0x60d1327e`: with the lever off (`0x60d06576`) it asks the charge source (`0x60d080d3`).
  A source of 1, 2, 5, 9, 10 or 11 goes to state `0x200f` (charging, no `shutDown`), and the lever on there resumes the same run
  (`0x60d14db4`, stopCharging, state `0x2011`). This is the "cable in" case of OMKit's troubleshooting page.
- **Ruled out: a charge source remembered after unplugging.** `0x6085bd84` -> `0x603141ef` -> `0x60062279` -> `0x60063061` reads the
  key `0x400` level at each call; nothing is kept.
- After `shutDown` returns without a power-off, the lever on restarts the shooting application (`0x60d0e1ec(1)`); the lever off asks for
  the power-off again. `0x60062952` checks the wake keys (the lever among them) before and after the card is switched off.
- `shutDown`'s work part `0x608977d6` can wait up to 10 s for an answer (`0x60899187(10000)`). A slow power-off after Storage,
  cancelled by the lever coming back on, would fit. Hypothesis only, not measured.

## Two USB sessions seen to the end (log of the OM Kit card, step 15; the folder was not replaced)

| Run | `shutDown` with the lever still on (cable out) | Lever flag seen | State `0x200c` | Card off | Next power-on |
|---|---|---|---|---|---|
| 7BDF7479 | 59.49 s | 60.16 s | 61.24-64.02 s | 64.65 s | about 1 s later |
| DC3AD849 | 98.00 s | 99.72 s | 99.97-102.51 s | 103.13 s | about 4 s later |

- Taking the cable out starts a power-off, which the lever, still on, cancels (application back in `0x5100`). The lever then starts a
  second one. The card goes off about 5.1 s after the cable is out and 3.4-4.5 s after the lever, against 0.9-1.5 s in ordinary
  power-offs of the same log. The extra time is in `0x200c` (2.5-2.8 s against about 0.3 s). What it waits for is not known.
- Both runs did end, and the next start was a full one. So a cancelled power-off after a copy has **not been seen** yet.
- 0646B88A has the same slow end (4.15 s from its last heartbeat). It was the USB session itself, and it did end there: that copy
  shows the run outliving the folder, not the lever failing to end it.
- Leading hypothesis: the lever back on inside those 3.4-4.5 s cancels the power-off and the old run goes on. In 7BDF7479 the margin was
  about 1 s. Check: wait 10 s after the lever.

## Next

1. Owner's check: 10 s between lever off and on after a copy (or the battery out). New files at once = the old run stayed in memory.
2. Patch 0039 (D97): such a run now writes its log to the new folder, with the card's hand-over to the computer and back, so the log
   has the lever, power-off and cancel times. LOG was made once per run only, and card ZIPs come without it.
3. Then the fix. A restart when the files loaded are no longer the card's stays a fallback.
