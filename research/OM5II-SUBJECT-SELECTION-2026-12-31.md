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

## Marks, the sign and the arrow pad (1 January 2027; D370 to D372)

- **The AF frames' surface is never cleared** (read, emulator). The display's task keeps the list it drew on each of its two surfaces in turn
  (`0x621b659a`) and draws it again in colour 0 at `0x60cc1e28` (`call 0x60cca672`, a1 0), then the new one at `0x60cc24b0`. Anything drawn beside the
  frames has to go at the first of the two. One byte a pixel, rows of 448; colours 0 clear, 1 black, 3 grey, 4 white, 6 green.
- **The sign's place** (read, emulator). `0x60ebac3b` makes the state of the Face & Eye sign in byte +7 of the shooting screen's block (`0x61ad13d0`), five
  times a second, in the GUI task: setting 241 read at `0x60ebac6d`, then a table, 1 to 2, 2 to 5, 3 to 4, 4 to 3; 0 no sign. The sign's record is at
  `0x610e8dec`: first state and count `0x502`, its pictures from `0x610e83c0` to `0x610e8410`, 16 bytes each, the last word the picture's number (11109, 11106,
  11107, 11108, 11110). State 6, picture 11110 "Off", has no value. Drawn when the state changes. Pictures 45 x 36.
- **Every key's event** passes `0x60d3c1d5` once, d0 the event, before it becomes a message to the screens; `0x60d3c16d` is that function's end without a
  message. Up `0x0100000a`, Down `0x0100000e`, Left `0x01000012`, Right `0x01000016`, OK `0x0100001a`; + 1 the release.
- Emulator (`find_select.mjs`, `find_frames.mjs`, `find_controls.mjs`, all pass): frames and colours, marks and word drawn and gone again, each arrow, OK with
  and without a lock. The sign on the first screen after the start, for birds and animals, gone with Off. The display's own task does not run there:
  its two calls are made by the script. Not seen: the viewfinder's screen, which is thought to use the same list.
- Free picture numbers used: 14146 to 14149.

## For a camera to answer

- Does the lens focus on the bird in S-AF, and is the green frame on it?
- A touch on another place while a bird is white: the S-AF goes to the bird, as the C-AF does. If that is unwanted, the start's packet has a
  field for what started it (`af_triger_info`, +62 of `0x60757c4f`'s record); its values are not known.
