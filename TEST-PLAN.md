# Test plan (round 57, CADCOLOR 0.62; core 0083)

Debug card. The card's `OMKIT/OMKIT.INI` now ends with `[CADCOLOR]` / `art_effects = off`: change `off` to `on`.
Power the camera off and on after swapping cards. Send `OMKIT/LOG/CORE.LOG` after.
**On a freeze or a stuck card write: power switch off, wait about 60 s, then on** (no battery pull).

New: Soft Focus and Blur in Live View from a small copy of the last frame; their photos plain (no effect, no hang).

## 1. Live View (Colour Profile 1)
- Soft Focus: a glow? Colours right (not green/purple)? Smooth when panning?
- Blur T+B, Blur L+R: sharp band in the middle, blurred edges?

## 2. Photo
- One photo with Soft Focus: saves normally (expected: no effect on it)?

Report: number + OK / not OK + one line.
