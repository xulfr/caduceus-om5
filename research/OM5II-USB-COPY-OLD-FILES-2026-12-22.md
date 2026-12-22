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

## Next

1. Owner's check: battery out for 10 s after the copy. New files at once = the old run stayed in memory.
2. Patch 0039 (D97): such a run now writes its log to the new folder, with the card's hand-over to the computer and back, so the log
   has the lever, power-off and cancel times. LOG was made once per run only, and card ZIPs come without it.
3. Then the fix. A restart when the files loaded are no longer the card's stays a fallback.
