# Test plan (round 56, CADCOLOR 0.61; core 0082)

Debug card. Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.
**On a freeze or a stuck card write: power switch off, wait about 60 s, then on** (no battery pull: it keeps the log).

New: Soft Focus, Blur and Star Light are offered only with `[CADCOLOR] art_effects = on` (their photos hung).

## 1. Default (art_effects off)
- Effects list: None ... Frame only? Shade and Frame still fine?

## 2. Live View log (art_effects = on)
- Colour Profile 1, Effect Soft Focus, then Blur T+B: 10 s of Live View each. **No photo.** Send the log.

## 3. Optional: the hang
- One Soft Focus photo. If the card write sticks, power switch off, wait 60 s, on. Send the log.

Report: number + OK / not OK + one line.
