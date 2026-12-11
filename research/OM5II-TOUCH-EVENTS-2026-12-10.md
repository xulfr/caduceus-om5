# Touch gestures on the OM-5 Mark II 1.1 (R5-7), static reading 2026-12-10

Static Ghidra reading of E148 1.1 only. Nothing here has run on the camera. Names are ours and are in the annotation
journal (`tools/ghidra/annotations/E148-1100.json`). Found with the new `query.py find_str` (text in memory and the
references to it).

## What the firmware has

- A touch task (`TSK_TOUCH`, resident prefix 0x600477f1) and a gesture engine in section 1, next to the E-M5 III's
  touch panel code (the atlas has its `touchpanel_main` at 0x60197536 on 1.7).
- **`tp_gesture_register` 0x601ac566** (callback, context): called once at start (from 0x6032c4d2, the GUI's set-up,
  through 0x6032b809 and 0x60917665). Refused when the engine is on already or the callback is 0. It sets
  `tp_gesture_on` 0x620c894c to 1, the callback **`tp_gesture_cb` 0x620c8984** and its context `tp_gesture_ctx`
  0x620c896c.
- **`tp_gesture_dispatch` 0x601ac742**: while `tp_gesture_on`, steps the gesture state machine (`tp_gesture_step`
  0x601aca5b, a table at 0x6020e634) and, for each gesture recognised, logs it (`tp_gesture_log` 0x601ad5c9, only
  with a debug level) then calls `(*tp_gesture_cb)(…, &tp_gesture_rec)` at 0x601ac7b2.
- **`tp_gesture_post` 0x601accb3**: a second way in. It builds a record on the stack and calls the same callback
  (slides and flicks with their extra words).
- The record **`tp_gesture_rec` 0x620c895c**: word 0 the gesture, word 1 a pointer to two u16 (x, y), words 2 and 3
  a slide's or flick's extra (as `tp_gesture_post` fills them). Gesture codes (`tp_gesture_log`'s names): 1 lift-off,
  0x10 press, 0x20 click (tap), 0x40 double click, 0x80 long press, 0x100 slide, 0x1000 flick; 0xf0000000 none.
- Higher up, the GUI's callbacks name them again as `CBC_TOUCH_EVENT` with gestures 0xe1..0xe6 and 300
  (`cbc_touch_event_log` 0x608a4066 prints `TOUCH_INFO.first_x`, `first_y`, `count`), and `EV_TOUCH_PANEL_ON` /
  `_OFF` exist as event names.

## A core hook, proposed (not built)

No code patch is needed: the callback is a data word.

1. After `ready`, once `tp_gesture_on` is 1, the core reads `tp_gesture_cb` and keeps it. It then writes the address
   of a trampoline in its place. Do it once, and check the word still holds what was read before writing (the
   register function refuses a second call, so nothing else should rewrite it).
2. The trampoline runs on the touch task. It copies the gesture, x and y into the shared block (uncached, as the other
   any-CPU hooks do), sets a flag for the core task, then calls the kept callback, **except while a module's full
   screen is up and that module asked for touch**. Then the gesture is the module's only, so a tap does not also reach
   the camera's screen underneath (the Picture Mode strip, or the shooting screen's touch AF and shutter).
3. A new event, `OMK_EV_TOUCH {gesture, x, y}`, is posted from the core task to the visit's module. CADCOLOR would
   take taps and slides on its chips: a slide along a HSL chip as the dial, a tap on a tool's control to select it.

## Built: the logging hook (core 0046, 2026-12-10, host only)

`[debug] touch = log` (off by default). The core task swaps `tp_gesture_cb` for `drv_tramp_touch` once `tp_gesture_on`
is 1, and again if the firmware registers anew. The trampoline (thunks.s) calls `drv_touch_seen(record)`, which copies
the gesture, x | y << 16, the two extra words and its CPU into an 8-entry ring through the uncached alias. It then calls
the kept callback with d0, d1 and a0 as they came. The core task logs each entry: `touch: gesture <code> at x, y (extra
…) on cpu N`. Nothing is changed or held back.

Statically, the code right after the dispatch (0x601ac7c8..) checks a gesture's points against 0x2d0 (720) and 0x1e0
(480), so the coordinates are most likely the 720 x 480 screen's.

Ghidra, 2026-12-11: `tp_gesture_post` (0x601accb3) posts only when the callback word is set and `tp_gesture_on` is 1.
It builds the record on its own stack. Word 1 points to a stack u16 pair: x from its 2nd argument, y from its 3rd.
For a slide (0x100) and a flick (0x1000) it keeps the 4th and 5th arguments as the extra words. For every other gesture
it zeroes them. What the extras mean (distance, speed or the start point) is not read yet; the camera log will show it.
Its callers, which would give the units, are the next static step.

## Round 15 on the camera (2026-12-11, core 0046, debug card)

- Every gesture reached the hook, on CPU 0 (the TOUCHPANEL task: the engine's code is next to the task's), with x, y in
  screen pixels: corners logged 0..719, 0..479. Flipped out, the same: the camera turns the points itself.
- A press is 0x10 at touch-down; a tap 0x20 at the release, at the press's point; a double tap 0x40; a slide 0x100
  every ~16 ms with its point, its first extra the ms since the last report (the first: since the press), its second
  0; a slide ends with lift-off 0x1. No long press 0x80 was logged for a 1.4 s hold.
- With Studio open, a tap on its left part closed Studio (the picture mode screen under the drawing took it: the
  camera's own handling of the touch); taps on the right did nothing. So touch must be held back over Studio.
- A drawing is shown only when the GUI task repaints the screen (drv_ui_draw publishes, the repaint follows a key's
  handlers). So acting on touch from the touch task or the core task would not show until the next key: the route
  has to be the GUI task. Core 0047: `[debug] touch = take` holds every gesture of a touch back while a whole-screen
  drawing is up (from its press; a touch begun before is the camera's to its end), and the picture mode screen's
  other key codes during a visit are logged, to see what of a touch reaches it.

## To learn on the camera first

- **The coordinates' space**: panel units or the 720 x 480 screen, and the rotation on the vari-angle screen. Plan: a
  debug-only line with the gesture, x and y for each callback, with no change to the gesture itself.
- **The task and CPU** the callback runs on, and whether it may call `defer`.
- Whether the camera's own handler must still see a lift-off after a swallowed press, so it does not keep a press
  pending (pass lift-off through always).
- Whether touch is off in Studio's screen by the camera's own rule (the Picture Mode screen may take no touch at all).
  `EV_TOUCH_PANEL_ON/OFF` suggest the GUI switches the panel per screen.

Next step: the logging-only hook in a debug core (one card) answers the first two. Then the event and CADCOLOR's chips.
