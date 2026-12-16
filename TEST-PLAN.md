# Test plan (round 65, CADCOLOR 0.63; core 0093)

Debug card. Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.

New: the 2.5 s half-press block and the 0.5 s entry wait are gone (guards, not fixes). A freeze now records the
camera's own trace of its last steps - that is what finds the causes.

## 1. Normal use
- Change profiles from the control panel, go back in quickly, change again: any flash of the camera's carousel?
- Use Studio as you normally would, Stock previews included.

## 2. If it freezes (the most useful thing this round)
- Do not pull the battery. Power switch off and leave it: the camera restarts itself within about 20 s (90 s at most).
  Then send the log - it holds the trace.

## 3. First start after copying the card
- Say what you see and when (black screen, the camera's own start, Live View, or later), and how you got out of it.
  If you can, switch off and wait 30 s before pulling the battery.

Report: number + OK / not OK + one line.
