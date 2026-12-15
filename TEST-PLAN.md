# Test plan (round 50, CADCOLOR 0.56; core 0076)

Debug card preferred. Send `OMKIT/LOG/CORE.LOG` after. Restart/freeze: note what you did, carry on.

Round 49 read: the Live View mask works. The ART effects (Soft Focus .. Frame) are off: a Star Light still hung the
card. They only come back with `[CADCOLOR] art_effects = on` in OMKIT.INI - don't, for now.

## 1. Effects from a stock mode
- Camera on Natural (or Vivid). Open Studio, pick a look, Effects: Vignette, Pin Hole, White Edge show in Live View?
- MENU back out: Natural plain again (no effect left)?
- Half-press out of Studio instead: crash again? (round 49's first crash came here) Note the steps.

## 2. Stills on a Colour Profile
- Vignette -3, Pin Hole 3, White Edge 3: one shot each. Effect in the picture? Play works, the card write ends?

## 3. Effects page
- Only None, Vignette, Pin Hole, White Edge offered?

Report: number + OK / not OK + one line.
