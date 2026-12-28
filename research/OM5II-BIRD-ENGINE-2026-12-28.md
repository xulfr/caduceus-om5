# The bird network on the image engine (2026-12-28)

Roadmap L-2, pieces 2 and 3 of the [plan](OM5II-BIRD-DETECT-2026-12-24.md). Code: `tools/nn/`. Decisions D170 to D179.

**Not proven on an OM-5 Mark II: any of this.** The program is exact in fenykl's emulator, which models the E-M10 Mark II's engine.
Nothing is trained, so there is no accuracy to report, and nothing here has run on a camera.

## What there is

| | |
|---|---|
| Input | 512 x 384 pixels, R G B 0 |
| Network | 20 layers (3 x 3 stem, depthwise and pointwise, enlarging, joining), heads at 8, 16 and 32 pixels a cell |
| Size | 117.1 million multiply-adds, 116,656 weights |
| Program | 2740 words of the engine's 8192 (171 KB) |
| Main memory | 1179 KB for list, weights, picture and maps, besides the program |
| Time a pass | about **16.3 ms, an estimate**: our word and transfer counts at the speeds nsud measured on an E-M5 Mark III |

The method (1 x 1 layers in 16-bit steps, one job, transfers beside the arithmetic) is from nsud-dev's
[public notes](https://github.com/nsud-dev/olympus-firmware-notes) (CC BY 4.0). Assembler and emulator are
[fenykl](https://github.com/atx/fenykl), branch `feat-dsp` at `c67bb61` (MIT). The program, the planner and the network are our own.

## Checks on the PC

- `detector_check.py`, 7 of 7 cases exact: every map of the network at 512 x 64, narrow and wide test networks, sums past 16 bits.
- The full picture, 512 x 384, exact in all three heads (32,256 values), three times: random weights; the camera test's files; and
  the export's own files with weights that had memorised 8 pictures, on a photo.
- Those weights gave the same average precision in floating point and in whole numbers on 32 pictures. This checks the conversion,
  not the detector.
- The emulator calls one of its own rules inferred for our program: arithmetic beside a load into local memory was measured for
  2 KB loads only, and ours have other sizes.

One failure on the way: a check read weights from a second export beside the first one's engine files. `export.py` now removes old
engine files before it writes weights.

## The test on the camera's engine

The card `caduceus3-0063-ca29f924-engine.zip` runs two small networks and the whole one, 20 times each, on the camera's engine, compares
every output value and logs the time. It needs a card copy, one minute and the log; steps are on the card. Built on the photo card's line
(OMKit 0.4.0), effects off.

- OM-Emu has no image engine. There the card starts, reads the files correctly, has the memory beside Studio and stops by itself when
  the engine does not answer. What the engine does with the program is what the card is for.
- OMKit's own effects already run as programs of this engine on the OM-5 Mark II. That supports the instruction encoding, not our program.
- Source: `cadbird-omkit-0.4.0.bundle` in the project's files (`bird-detection/`), branch `claude/project-thread-d6knxg-bird-040`, on top of
  `claude/project-thread-977lcz` at `293362d`. `git fetch FILE claude/project-thread-d6knxg-bird-040` gets it. It holds patch 0063
  (`core.engine`), CADNNT, and CADBIRD on 0.4.0. It is not pushed: that branch name was not cleared for pushing.

## Training

[Steps for a Windows PC](../tools/nn/train/README.md). Tried here on a few dozen pictures only: the download, two epochs with a restart, a
network that memorises 8 pictures, and the export. Not tried: a graphics card, Windows, the full data, how long it takes. nsud reports
1 h 54 min on an RTX 5070 Ti for a smaller network.

## Still open, in order

1. The two camera tests, in either order: does C-AF follow a box ([BIRD-TRIAL.md](../omkit3/BIRD-TRIAL.md)), and is the engine exact and
   fast enough. If C-AF does not follow, the detector can still draw a box but not steer the focus.
2. Training and export on the owner's PC.
3. Not written: Live View frames into the network. The camera's frame is taken to be 640 x 480 and has to become 512 x 384 R G B 0;
   format, cost and address are not known for our camera.
4. Not written: boxes from the heads on the CPU, a task that keeps passes going beside Live View, the box on the screen.
5. Not known: frame rate beside Live View, heat, battery, and whether the camera's own jobs or OMKit's effects are delayed.
