# Test plan (round 64, CADCOLOR 0.63; core 0091)

Debug card. Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.

New: the effect should stay in Live View right after a photo (it vanished for about a second).

## 1. After a photo
- Vignette, Pin Hole, White Edge, Shade, Frame (and grain if you use it): take a photo; does the effect stay in Live
  View through the moment after the shot? Anything odd in that second (wrong colours, flicker)?
- One Monochrome profile photo too: Live View normal after it?

## 2. Studio straight after power-on
- Switch on and open Picture Mode from the control panel at once, then touch nothing: the camera's carousel for a
  moment, then Studio by itself (no kick back to shooting)? 3 times, a power-off between.

## 3. The two crash paths of round 63
- Control panel, Picture Mode cell: turn the rear dial a step or two, then OK at once. Studio opens (maybe half a
  second late), no restart?
- In Studio's library: scroll left into Stock (an ART mode, e.g. Partial Color II), back right to your look, then
  half-press at once. The first half-press may do nothing (held for 2.5 s, logged); the next leaves. No freeze?

## 4. A photo straight after power-on
- With a colour profile and an effect on: switch on and shoot as soon as the camera lets you (2-3 times, a power-off
  between). Does each photo have the profile and the effect?

## 5. A freeze (if one comes)
- Power switch off and wait: the camera should restart itself within about 20 s. Then send the log.

Report: number + OK / not OK + one line.
