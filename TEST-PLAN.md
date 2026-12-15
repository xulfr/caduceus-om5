# Test plan (round 49, CADCOLOR 0.55; core 0076)

Debug card preferred. Send `OMKIT/LOG/CORE.LOG` after. Restart/freeze: note what you did, carry on.

Round 48 read: Vignette/Pin Hole/White Edge never reached Live View (a buffer check refused the core's memory; fixed).
The ART effects (Soft Focus .. Frame) are now **stills only**: in Live View they reached almost no frames, and Star
Light made it jump. The half-press freeze looks like round 33's (no effect involved).

## 1. Live View (a Colour Profile)
- Vignette -3, Pin Hole 3, White Edge 3: each shows in Live View? Colours right? Back to None: plain?
- Soft Focus .. Frame: Live View stays plain and steady (no jumping) - expected.

## 2. Stills
- One shot each: Soft Focus, Star Light, Blur T+B, Shade T+B, Frame. Effect in the picture? (No grain on these.)
- Vignette -3, Pin Hole 3, White Edge 3 (grain Medium): in the picture?
- Any shot black, stuck "busy", or a restart: say which.

## 3. Half-press freeze
- If the half-press freezes again: note the effect, the steps, send the log.

Report: number + OK / not OK + one line.
