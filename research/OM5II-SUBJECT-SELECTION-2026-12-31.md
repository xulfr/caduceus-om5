# Subject Selection and S-AF on a bird (31 December 2026)

OM-5 Mark II 1.1 (E148). **Read** - from the code; **emulator** - OM-Emu. Nothing here is camera-tested. Decisions D310 to D314.

## The button (read, emulator)

- The OM-3's manual: the function Subject Selection locks the white-framed subject, or the one nearest the AF target; a dial with the button
  held, or the arrow keys, change it; a second press or OK unlocks; the lock ends when the subject is lost.
- The OM-5's firmware still has it: role 3450 with its name and help text, in none of the buttons' lists. CADFIND puts it after 1712 (Subject
  Detection) in each list (`controls.c`). Its picture number has no picture; ours is 14145.
- The role's row is `0x60f68184`; the camera's own press goes to Face Selection's check `0x60f6fc6c` -> `0x60d054bc` and call `0x60bb70a8` ->
  `0x608f5b7a`. Both ask us first; a button on Face Selection itself stays the camera's.
- App state while such a button is down: `0x5922`; idle `0x5100`, menus `0x57xx`, Play `0x3000`.
- "Lock" is drawn into the plane the AF frames are drawn in (`0x60412932` gives it), in the display's task.
- Emulator (`omkit/emu/find_select.mjs`, 10 checks): lock, dial, unlock, the menu's end of it, Face Selection untouched. The stand-in birds,
  not a detector; the word on a surface made for the test.

## S-AF (read)

- The focus task's command in hand is the u16 at `0xa2750e78`: `0x5100` half press begins, `0x1100` S-AF begins, `0x1200` C-AF begins, `0x1101` S-AF
  ends (names: table at `0x6168f32c`). `0x606d2cf3` takes the starts, puts the clock in `0x62151f3c` (`0x606d2e28`), then chooses an area.
- `0x60720aae` with mode 1 ("C:Oneshot"): magnifier or clip, touched face, magnifier, face, else the photographer's target (`0x607210a1`). The gate
  for a detected subject, `0x6071ff46`, is asked in the C-AF modes only.
- The target: ten bytes at `0xa2750f1c`: number 0..120 (u16), kind (0 single, 2 all, 3, 6, 7 groups), small size (1), width and height in cells
  (u16 each), +8, +9. Written by `0x606da0d5` alone, from `0x607583a2` (the settings). Two callers: `0x606d88d2`, a new record (half press, a target
  moved), and `0x606d9e57`, the refresh the chooser asks for first.
- `0x606db655` is the firmware's own way to put a single target there: number, kind 0, normal size, 1 x 1.
- `0x606d91b4` makes the AF point in force (`0xa2751110`, kind 0) from it: the green frame, and what CADFIND reads as the photographer's
  target. So CADBIRD says when that is a bird's cell (`lent`), and CADFIND keeps the place it had.
- Emulator (`omkit/emu/run_bird.py`): with a box at 480,240 the firmware's own functions give target 63, a single one, and the AF point 460,240, the
  middle of that cell; in C-AF, with `follow = off` and at the next half press the photographer's target is there. OM-Emu runs no autofocus.

## For a camera to answer

- Does the lens focus on the bird in S-AF, and is the green frame on it?
- A touch on another place while a bird is white: the S-AF goes to the bird, as the C-AF does. If that is unwanted, the start's packet has a
  field for what started it (`af_triger_info`, +62 of `0x60757c4f`'s record); its values are not known.
