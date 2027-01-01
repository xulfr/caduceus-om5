# Bird detection: frames, choice of the bird, focus (31 December 2026)

OM-5 Mark II 1.1 (E148). **Read** - from the code; **emulator** - OM-Emu or the engine emulator; **computer** - the exact network in Python.
Nothing here is camera-tested but what the owner's log of card `20008dbd` shows. Decisions D300 to D303.

## What the owner saw, and why

- No frame on a dove in the middle, one on a dove in the corner. The network gave 0.36 and 0.18 (computer, from the owner's photo), both under
  the start of 0.40, and the first frame of all was kept whatever its place.
- A frame round nearly the whole picture before it settled on an eagle: a present frame went on with anything that overlapped it by a fifth,
  so a big wrong box kept itself although a better small one lay in it (log, 470 x 380 and 494 x 452 for ten seconds).
- SEEN0 and SEEN1: colours and brightness are right. They show a monitor with stripes; softening the picture raised the scores (0.32 to 0.41,
  0.36 to 0.43), so stripes and sharp edges cost some of it.

## How the camera draws its AF frames (read)

- Task DISP_FRAME on CPU 0. `0x60046a1f` copies a list (count `0xa2643912`, 8 bytes a frame from `0xa264354a`: centre, size; room for 121).
- `0x60cc2088` makes 12-byte records of it, in the same order, all with kind 6 and colour 6 (+8, +9). `0x60cc24b0` calls `0x60cca672` (d0 surface,
  d1 number, a0 records, a1 1), which takes the colour of the first record for all.
- Colours (`0xa2778310`, set by `0x60ccaf59`): 0 and 1 black, 2 grey 102, 3 grey 170, 4 and 5 white, 6 green, 7 orange. The firmware's own unused
  face path uses 3 for further faces and 4 for the main one.
- Emulator (`omkit/emu/find_frames.mjs`): our list goes to the drawing as 4, 4, 3; another list stays 6. OM-Emu does not run DISP_FRAME on this
  body, so the call's place was run by itself.

- The camera's own AF points (1 January, read; the emulator ran both functions): object at `*0xa27515e4`: +4 used in this AF run, +5 on the screen, +6 their
  number, +8 eight bytes each. `0x606ddbc2` gives them to the display (call at `0x606ddbda`), `0x606dd638` takes them away (`0x606dd655`). The focus task
  calls them, and in S-AF a timer of 100 ms too. With none in focus the number is 0. Both calls are ours now (D335). A single S-AF target's green frame is the GUI's, on
  another layer: whether it comes with the points is not known.

## The C-AF and a subject (read)

- `0x60720aae` (start) and `0x60720c82` (restart) ask the gate `0x6071ff46` before the tracker's own question, in C-AF+TR as well. A subject found
  there is measured as in plain C-AF.
- Every frame `0x607234c8` and `0x607235c9` ask again and call `0x60723547`, which reads the part chosen at the start (`+0x2b0`); 255, none, ended it.
  Its branch at `0x6072355c` now goes to the body's case. Without a subject the gate is shut and the code is not reached.
- `0x6072394a`: a place is taken at x 62 to 578, y 60 to 420.
- `0x606d91b4` writes the photographer's own point with kind 0 into the AF point (`0xa2751110`, +0x10 x, +0x14 y): read while the C-AF is at
  rest. In the owner's log it is 320,240 then. That it follows a moved target is read, not seen.
- The gate is asked about 50 times a second at rest as well; whether the C-AF runs is `0x6215e55c` (1 to 4).
- Not known: whether the lens follows a subject that comes after the C-AF began on another area. The point moves; the measured area was chosen
  at the start.

## Accuracy (computer; about 3,700 Open Images pictures not used in training)

| At 13 % false frames | validation | test |
|---|---|---|
| card `20008dbd` | 0.68 | 0.65 |
| cells averaged, eye as evidence | 0.75 | 0.72 |
| and the closer look | 0.76 | 0.73 |
| birds under 60 of 640 pixels, without and with it | 0.45, 0.65 | 0.43, 0.57 |

Single pictures, the closer look made with ideal scaling; with FRONT.DSP's own sampling the gain for small birds was about two thirds of that (0.38 to
0.50 on the pictures measured). FRONT.DSP with the closer look's list is exact in the engine emulator (`front_check.py --only 5 --rows 384`).
