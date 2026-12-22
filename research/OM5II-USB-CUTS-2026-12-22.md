# Two runs cut short in USB Storage (card 0039, E148 1.1, 2026-12-22)

Runs F110729F and 64190A28 ended in USB Storage with no power-off. Log: `logs/2026-12-22-card0039-usb/CORE.LOG`; camera clock
(London + 1 h). **Best fit for 64190A28: the camera froze and its own watchdog restarted it. Not proven.** F110729F: open.
This corrects [the USB copy note](OM5II-USB-COPY-OLD-FILES-2026-12-22.md), which took 64190A28 for a loss of power.

## Observed

| | F110729F | 64190A28 |
|---|---|---|
| Last sign of life | log line at 80.7 s (18:24:15); the next was due about 10 s later | heartbeat at 24.435 s (18:33:50); core idle, waiting (place 1) |
| Last thing core wrote to the card | that line | the line of 20.1 s |
| Lever | on in every probe that reached the card | on; no change in the RAM log |
| Next start's zero | 18:31:06 | 18:34:00, **9.9 s (+-1 s) after the last heartbeat**, cable in |
| RAM log at the next start | gone (7 min) | there, 24 damaged places; the W1 marks whole |

- Of five Storage sessions with a later start in the logs of 22 December, three ended normally (7BDF7479, DC3AD849, 5E6E215F).
- In every session, core 0039 and older wrote to the card while the computer had it.

## What it was not

- **Not a power-off, by lever or otherwise.** `shutDown` and the card-off step, which every path passes (code), are both hooked and
  put a line in the RAM log. 64190A28 has none.
- **Not core's rescue**: it needs the lever off for 8 s, and logs itself.
- **Probably not the battery taken out.** The owner took it out once. Step 1 of card 0039's list asked for that, right after the copy
  (about 17:58), and he reported step 1 as done. That is an inference: he has not said when. If it was at 18:33 instead, that explains
  64190A28 (10 s is what the step asked for).

## Inference: a freeze and the watchdog (64190A28)

- The firmware feeds the subprocessor's watchdog every 3 s with a 10 s limit (OMKit `hardware.md`, code). A frozen CPU 0 is
  restarted 7-10 s after it stops, plus the restart. The gap seen is 9-11 s.
- The heartbeat is written at every pass of core's loop, 250 ms apart at most when idle, so core stopped at 24.4-24.7 s.
- The RAM log survived. After an ordinary power-off with more than 6 s to the next start it did so in 1 of 16 cases in our logs
  (the 1, 5237C688, 48 s, was also a start with the cable in). So the memory was probably powered for most of the 10 s.
- The "damaged places" do not separate the two: 7CAAC425, a freeze, had 21. Whether that one ended by the watchdog or the battery is unknown.

## OMKit's part

- **Possible, not shown.** Two writers used one card: the computer through USB, core through the camera's file system. Both cuts are
  in such sessions, but so are the three normal ones, and core had been idle about 4 s when 64190A28 stopped.
- **Card 0041** (patch 0040) closes core's log and writes nothing in Storage. It removes this cause if it is the cause. Its test of
  Storage (USB choice 1, application in PC mode) covers the state both runs were in. A freeze from the camera's own USB code, or
  from another hook of ours, would remain.
- At 2 cuts in 5 sessions, about 6 clean sessions in a row on card 0041 would be fair evidence (0.6^6 = 5 %).

## The clunk

Not explained by these two: the lever was on in 64190A28, and the clunk is heard at switch-off. The other 14 finished runs of this log all
ended with a complete power-off. No record of a crash goes with a switch-off.

## To record next time (not built)

1. The firmware's power-on cause, `0x61e43ce0` (written in `0x60897388`, decoded by `0x6089731e`, "POWER_ON FACTOR"): a key code
   (lever `0x0c`, PLAY `0x87`) or `0x1000001..4`. At core's start, one line. What it holds after a watchdog restart is not known.
2. The clock's time next to the heartbeat in RAM, so the gap is exact to milliseconds.
3. A second heartbeat from a high-priority task or an interrupt of CPU 0: core stopped alone, or the whole CPU.
4. From the owner: whether the camera came back by itself, and when the battery or the cable was taken out.

Since 0041 writes nothing in Storage, the card log will stop at "Storage chosen". The RAM log then carries the evidence, and only if
the next start comes soon.
