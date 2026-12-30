# Subject Detection: first camera trial (2026-12-28)

This card does **not** recognise birds yet: no bird detector has been trained. It carries a small stand-in, **LIGHT**, which
finds a bright lamp against darker surroundings. It goes the same way a bird detector will: the Live View picture, the
camera's own image engine, the boxes, the frame on the screen, the buttons. When BIRD exists, its two files are copied into
`OMKIT/CADFIND` and "Birds" is in the same places.

Card files only, nothing to flash. The buttons and the Super Control Panel were tried in the emulator; the emulator cannot run
the detector, so everything else is **untested on any camera**.

## Before you start
- Do the engine card first (`caduceus3-0063-ca29f924-engine.zip`). If it does not end well, this one will not either.
- Keep your present card's `OMKIT` folder: copy it off. Going back is copying it back.
- After a copy over USB: lever off, wait 10 seconds, lever on, twice.
- P mode, Live View on the rear screen, a dim room and one small lamp or torch a few metres away.

## Steps
Stop at a restart, a freeze or a black screen that stays, and send `OMKIT/LOG/CORE.LOG` with the step's number.

1. Switch on and wait 10 seconds. Point the camera at the lamp. Is there a frame round it? Does it follow when you pan slowly,
   and does it go when the lamp leaves the picture?
2. Is Live View as smooth as before? Turn the zoom and the exposure dial.
3. Menu, gear tab, 1. Operations, Button Settings, Button Function: give the Rec button **Subject Detection** (a small person
   in a frame, beside Face & Eye Detection).
4. Press Rec: the frame goes. Press again: it comes back.
5. Hold Rec and turn the rear or front dial: a bar shows Off and the subject. LIGHT has the general sign, the person in a frame,
   and the bar's title is just "Subject Detection"; a bird detector shows a bird and "Birds". Let go: the choice is in force.
6. Press OK for the Super Control Panel. Where Face & Eye Detection was is now Subject Detection. Turn a dial on it, then press
   OK on it. Face & Eye Detection is still in the AF menu.
7. Take three photos with the frame on the lamp, then a burst. Are they saved, and does the frame come back afterwards?
8. Switch off and on. Does the Rec button still have Subject Detection, with the last subject?
9. Take the card out, switch on: the Rec button records a movie again, and the panel has Face & Eye Detection.
10. Send `OMKIT/LOG/CORE.LOG` and `OMKIT/CADFIND/SEEN0.BMP` and `SEEN1.BMP` (what the detector saw).

Known: no sign on the shooting screen says which subject is on, only the frame. With the mode dial at movie
nothing is detected. Please start no movie from P mode with this card: that has not been looked at. The card holds up to four kinds of subject in the camera's lists.

If there is no frame, the pictures and the log say where it stops: `SEEN0.BMP` wrong or missing - the picture's way in;
`failed` counting in the log - the engine; a `best score` above 0 without a frame - the drawing.

To switch parts off, in `OMKIT/OMKIT.INI` under `[CADFIND]`: `detect = off` everything, `controls = off` the button and the
panel, `panel = off` the panel alone, `box = off` the frame.
