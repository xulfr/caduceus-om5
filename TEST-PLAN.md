# Test plan (round 48, CADCOLOR 0.54; core 0075)

Debug card preferred. Send `OMKIT/LOG/CORE.LOG` after. Restart/freeze: note what you did, carry on.

New: Effects is one choice - None, Vignette, Pin Hole, White Edge, Soft Focus, Star Light, Blur T+B, Blur L+R,
Shade T+B, Shade L+R, Frame (front dial along the tiles; Strength for the first three). One at a time.
If Live View freezes with an effect: power off, set `[grain] live_art = 0` in OMKIT.INI, carry on, tell me which.

## 1. Live View (a Colour Profile), each effect for a few seconds
- Does it show? Like the ART filter's own (Blur: the band where Diorama has it)?
- Colours of the profile still right with it on? Stutter, freeze, black?
- Back to None: plain again?

## 2. Stills
- One shot each of Soft Focus, Star Light, Blur T+B, Shade T+B, Frame: matches Live View? (No grain on these.)
- Pin Hole 3, White Edge 3, Vignette -3 (with grain Medium): as round 47.
- Any shot black, stuck "busy", or a restart: say which.

## 3. Older items
- Round 47's if not done.

Report: number + OK / not OK + one line. CORE.LOG lines "ART effect" show what ran.
