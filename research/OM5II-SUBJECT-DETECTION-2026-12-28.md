# Subject Detection: from Live View to a frame, and the camera's own controls for it (2026-12-28)

Roadmap L-2, what was left of the [plan](OM5II-BIRD-DETECT-2026-12-24.md) after the [network](OM5II-BIRD-ENGINE-2026-12-28.md).
Code: `omkit3/ext/cadfind` (CADFIND), core patch 0072, `tools/nn/front.py`, `tools/nn/light.py`. Decisions D210 to D217.

**Not proven on a camera: any of this.** No detector is trained: there is no bird detection yet, only what it will run in.

## The chain

1. **Picture** (`view.h`, `front.py`): the display controller says which Live View picture is on the screen, where and how scaled
   (Y Cb Y Cr). `FRONT.DSP`, a small program on the image engine, makes 512 x 384 R G B 0 of the shown part. Nothing is hooked.
2. **Network**: `core.engine` runs `NAME.DSP` on `NAME.BIN` (D177).
3. **Boxes** (`find.h`): the three maps to boxes, the best kept, one subject followed: a start at a score of one half, then lower
   scores keep it; a new subject only when the old one is lost.
4. **Frame**: the subject as a frame in the firmware's own layer of autofocus frames (`fw_frames`), taken away with the subject.
5. **Autofocus**: the box goes to CADBIRD if that is on the card. Whether C-AF follows it is the question of the bird card.

A task of its own takes each new picture, at most 30 a second, on the shooting screen with the dial at a mode for photos (D211).

## The firmware's dormant setting (read in Ghidra, then seen in OM-Emu)

Setting **1712 "Subject Detection"** is whole in 1.1 of the OM-5 Mark II: values 0 Off, 1 Motorsports, 2 Airplanes, 3 Trains, 4 Birds, 5 Dogs & Cats,
6 On, their names, a button role with title and help ("Press to switch Subject Detection On/Off. Turn the dial while pressing the
button to change the setting."), the bar for button and dial, a Super Control Panel cell. Two things are missing: the lists of button
functions leave the role out, and its pictures are empty. CADFIND adds both; the icons are ours.

Turning the setting on alone does nothing: the camera has no detector. So the setting stays Off in the camera's memory. `om5m2.ui_value`
(patch 0072) gives the camera's screens CADFIND's value in its place, and the same for the button that has the function. Taken off,
the card leaves nothing behind.

## LIGHT, a stand-in

The bird network's program with weights set by hand: brightness in a cell less the brightness around it. It finds a lamp with a box of
fixed size. Its files are made and checked as a trained detector's would be, so a camera test of LIGHT is a test of all but the training.

## Checked

| What | How |
|---|---|
| The picture's program | `front_check.py`, 5 of 5 cases exact in fenykl's emulator (an E-M10 Mark II's engine) |
| LIGHT | the exact model: five lamps found where they are (0.98 or more), a plain wall 0.01; the two files run whole in fenykl's emulator on one picture: all 32,256 values exact |
| Boxes, following, icons, codes, the core service | host tests in `build.py --test` |
| Button Settings, press, hold with the dial, Super Control Panel, restart | `omkit/emu/find_controls.mjs` with the packed trial card: the subjects asked for are right at each step, 1712 stays 0, Rec stays Movie |
| The rest of the camera with patch 0072 | the emulator cases of `pick.py` |

Not checked by anything: a pass on the camera, its time beside Live View, the frame's place on the screen, a burst or a movie meanwhile, heat and battery.

## Another subject later

Train it with `tools/nn/train` on other pictures, copy `ANIMAL.BIN` and `ANIMAL.DSP` (or `CAR`, `MOTOR`, `PLANE`, `TRAIN`: `model.h`) into `OMKIT/CADFIND`. It then is in the
button's bar and in the panel with its own name and icon. A name that is not known gets the general sign. Up to four kinds.
