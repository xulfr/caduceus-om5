# Test plan (round 53, CADCOLOR 0.58; core 0079)

Debug card. Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.

**If the camera freezes: don't pull the battery.** Turn the power switch off and wait about 30 s (up to a minute if it
was saving a picture). The camera restarts itself and goes off. Then switch it on: the log keeps what led to the freeze.

## 1. Repeat the freeze
- Vignette on, take a picture from Studio, half-press back to shooting. A few times. Note any freeze and what you did.

## 2. Anything else
- Use it normally; on any freeze, the switch-off procedure above.

Report: number + OK / not OK + one line.
