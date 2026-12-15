# Test plan (round 59, CADCOLOR 0.63; core 0085)

Debug card. Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.

New: a watcher that restarts a frozen camera by itself and keeps the log of the freeze.

## 1. Normal use
- Studio, effects, photos, sleep and wake (leave it until the screen goes off), power off and on: anything odd?

## 2. A freeze (the half-press after Studio, or any)
- Switch the power off and **wait**: the camera should restart by itself within about 20 s (screen blinks or the
  start-up shows), then switch off again on its own. If nothing after 2 minutes, take the battery out.
- Switch on, send the log (it then has the freeze's task list).

Report: number + OK / not OK + one line.
