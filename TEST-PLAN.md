# Test plan (round 62, CADCOLOR 0.63; core 0089)

Debug card. Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.

New: the effect should stay in Live View right after a photo (it vanished for about a second).

## 1. After a photo
- Vignette, Pin Hole, White Edge, Shade, Frame (and grain if you use it): take a photo; does the effect stay in Live
  View through the moment after the shot? Anything odd in that second (wrong colours, flicker)?
- One Monochrome profile photo too: Live View normal after it?

## 2. Studio straight after power-on
- Switch on and open Picture Mode from the control panel at once: the camera's own screen for a moment, then Studio
  by itself (no backing out)?

## 3. A photo straight after power-on
- With a colour profile and an effect on: switch on and shoot as soon as the camera lets you (2-3 times, a power-off
  between). Does each photo have the profile and the effect?

## 4. A freeze (if one comes)
- Power switch off and wait: the camera should restart itself within about 20 s. Then send the log.

Report: number + OK / not OK + one line.
