# Old OMKit files after a USB Storage copy (E148 1.1)

Owner, 2026-12-22: Storage mode, delete `OMKIT`, copy the new one, unplug, lever off, a few seconds, lever on - the camera always
shows the previous card. A second off and on loads the new files. **Fixed in patch 0040 (D99), not camera-tested.** The cause (the
old run goes on in memory) fits every log so far; the cancelled power-off itself has not been seen in one.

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

## Card 0039's logs (17:24 to 17:34; `logs/2026-12-22-card0039*`)

- New files on the first real start after the copy: fits the cause.
- **The volume stays mounted in Storage.** Four sessions (F110729F, 5E6E215F, 64190A28, 3A73972A): `(0xa26423c8)` never left 1, so D97's
  "not mounted now" line never came, and core wrote its log about every 10 s while the computer had the card. Two writers on
  one file system. In a debug build the log file was open all the time (a line every 10 s, closed after 30 s of quiet).
- Firmware, static: Storage hands the card over in `0x60873ef3` ("Mount_USB_Strage": `0x602f6f9b`, `0x602f6ff9` -> `0x60cd512e`, bit 0 of the
  LUN's word `0x621b9f48` cleared). Nothing there unmounts the volume. The link's type and end are `0x620dfa2e` and `0x61e3a4a0`
  (`0x602e5285`, `0x602e545a`). Some ways out (a cable pulled) skip the clearing, so core uses the application instead: the
  choice `0x621bcb1c` = 1 and its state chain broken (PC mode). After the cable the state is readable again (`2001`, `5100`).
- F110729F: last line at 80.7 s, in Storage; no lever, no power-off, no store saved, and a 60 s photo taken later is in no run.
  The next start is the next boot number. **Why is not known**: the run was cut there and the photo's run left no trace on the card, or
  the run went on unable to write. Two writers can lose files either way; that part is removed.
- 64190A28: cable in at the start, last heartbeat 24.4 s, in Storage. Core's task idle, not in a card call; no lever, power-off,
  rescue or crash record. Its RAM log came back damaged in 24 places, as after an ordinary power-off, so power was lost: not
  core's rescue, not the watchdog as far as the records tell. Battery or camera cannot be told apart.
  **Corrected:** a freeze ended by the watchdog fits better, see [the two cuts](OM5II-USB-CUTS-2026-12-22.md).
- 3A73972A (the red icon flashing long after plugging in): core's file reading ended at 3.8 s, then two small log writes (5.1 and
  10.2 s), Storage at 14.3 s. No continuous use by OMKit; the open log file as the reason for the wait is not shown.

## The fix (patch 0040)

1. Storage chosen: the log is closed, nothing is written until the camera has the card back (`drv_card_lent`).
2. Card back, or a power-off that did not happen (the cable out of Storage is one, about 5 s later): the card's files are
   compared with the ones in memory, and on a difference the camera restarts itself.
3. Found on the way: the firmware's `0x606ab659` (`drv_exists`) answers for folders only. The host's stand-in answered for files too.

Checks: host tests of both builds; OM-Emu: the same files, no restart; another CORE.BIN, the firmware's `shutDown(1, 11)` reached.
On a camera: copy a card in Storage, unplug, leave the lever on. Within about 10 s it should restart by itself with the new files.
