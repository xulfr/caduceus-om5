# Subject autofocus: first camera trial (2026-12-24)

This card does **not** recognise birds. It tests the link a detector will need: whether plain C-AF focuses where an
extension tells it to. A stand-in box sits on the right of the frame. Card files only, nothing to flash.
Emulator-tested (the start, and the hooks against the camera's own functions); not camera-tested.

The profiles' effects in RAW (glow, halation, Soft Focus and the rest) are off on this card.

## Before you start
- Keep your present card's `OMKIT` folder: copy it off. Copy your recipe files (`*.DAT`) from its `OMKIT/CADCOLOR` into
  this card's `OMKIT/CADCOLOR`. Going back is copying the old folder back.
- After a copy over USB: lever off, wait 10 seconds, lever on, twice.
- Put one thing with clear detail about 0.5 m away on the **right** half of the picture, and a detailed background at
  3 m or more on the left and in the middle. Lens at a long focal length and wide open, so the difference is easy to see.

## Steps
Stop at a restart, a freeze or a black screen that stays, and send `OMKIT/LOG/CORE.LOG` with the step's number.

1. Focus mode **C-AF** (not C-AF+TR), subject or face detection off, a single small AF point on the **left**. Hold the
   half press for 5 seconds. Does it focus on the near thing on the right, or on the background at the left?
   Does the AF frame on the screen move to the right as well?
2. Still in C-AF, half press again and pan slowly, so that the near thing leaves the right half and comes back.
   Does focus go with what is at the right?
3. Take three photos in C-AF. Are they sharp at the right?
4. **S-AF**, the same left point. It should focus on the left, as always.
5. **C-AF+TR**, on anything. It should track as always.
6. On a computer, set `follow = off` under `[CADBIRD]` in `OMKIT/OMKIT.INI` (nothing is hooked then), copy it back
   and do step 1 again. It should focus on the left.
7. Send `OMKIT/LOG/CORE.LOG`.

The log has a line at most every 2 seconds while C-AF runs: `asked` (the camera asked for a subject), `opened` (it was
given one), `set` (the AF point was put there), and the AF point's kind, 10 for ours.

- `asked` stays 0: this AF mode does not ask, which would contradict the code reading.
- `opened` counts and `set` does not: the start of C-AF chose no part.
- Both count and focus stays left: the AF point is taken from somewhere else as well.
