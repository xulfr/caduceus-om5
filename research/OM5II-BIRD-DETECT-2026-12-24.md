# Bird detection on the OM-5 Mark II with our own network: what is realistic, and the first piece (2026-12-24)

Roadmap L-2. Replaces the conclusions of the notes of [28 November](OM5II-BIRD-DETECT-FEASIBILITY-2026-11-28.md) and
[8 December](OM5II-LIVE-GND-SUBJECT-DETECT-2026-12-08.md), which said the detector's design was unpublished.
Status words: **read** - our reading of E148 1.1 in Ghidra; **emulator** - run in OM-Emu; **reported** - someone else's
result, not repeated by us. Nothing here is camera-tested by us.

## Short answer

Realistic, but as four pieces of work, of which the first is now built. The hard parts are the engine program and the
training; the first has a small start, the second none.

| Piece | State |
|---|---|
| 1. A detected box moves C-AF | built: extension CADBIRD with a stand-in box; emulator; waits for a camera test |
| 2. A network program for the image engine | started: the core of a 1 x 1 layer, exact in a PC emulator; never run on a camera |
| 3. A trained bird model | not started; needs a computer with a strong graphics card and pictures with usable licences |
| 4. Live View frames in, boxes on the screen | not started |

## What others have published

nsud-dev/olympus-firmware-notes at `eece56a` (documents CC BY 4.0, tools MIT; all **reported**):

- `docs/features/nn-engine-program.md`, `model-training.md`, `subject-tracking.md`, `subject-detection-older-bodies.md`
  now describe the engine program, the network, its training and the OM-5 II 1.1 autofocus addresses.
- Network: 68.2 M multiply-adds, about 104,000 weights, 16-bit integers, 480 x 480 input. 14.38 ms a pass, 35 to 41
  passes a second beside Live View, the same numbers as on the PC, the AF point following a bird in C-AF.
- That was an **E-M5 III running OM-5 II 1.1 software**, not an OM-5 II.
- Training: Open Images V7, COCO 2017 and CUB-200-2011, 87,874 pictures, 1 h 54 min on an RTX 5070 Ti. Body AP50 0.68;
  false birds in 6.8 % of pictures without one. Pictures without birds are essential.
- **Still not published**: the engine program itself, the weights, the autofocus code.

fenykl's branch `feat-dsp` of atx (`c67bb61`, MIT) has an assembler and an emulator for the same engine instructions,
measured on an E-M10 II. Its engine tests on our PC: 1048 passed, 205 skipped, none failed. The "db firmware": we found no OM-5 II bird detection in it.

## Does filling the dormant subject list move the AF point?

**No, not alone. Three small pieces are missing; the rest is there** (read):

1. The gate `0x606d8f97` always answers 0. C-AF asks it through `0x6071ff46` at its start (`0x60720aae`), its restart
   (`0x60720c82`) and every frame (`0x60723528`).
2. Nothing writes the three target slots (`0xa2751008`, `..1020`, `..1038`; 24 bytes each, in a 640 x 480 frame). The
   readers accept a target at x 62..578, y 60..420.
3. The setters for the chosen part (`0x606d9d45`, `..48`, `..4b`) are empty. Each frame `0x60723547` still calls them.

S-AF never asks. C-AF+TR has its own tracker, and its subject list (`0xa272ad04`) is a separate route.

## CADBIRD, the first piece

[omkit3/ext/cadbird](../omkit3/ext/cadbird): an OMKit extension with two hooks. It answers the gate, fills the body slot
and sets the AF point (`0xa2751110`) as the camera's own tracking setter `0x606d9823` does, with kind 10 instead of 4. A
detector will hand it boxes through the service `cadbird.subject`. A box that is not renewed runs out, and the camera's
own area takes over. Off by default, and then nothing is hooked. C-AF+TR and S-AF stay stock.

Tests:
- Host: `omkit3/ext/cadbird/tests/test_bird.c`. OMKit's `hookcheck.py`: 0 errors; its 2 warnings are the calls the
  trampolines replace on purpose.
- Emulator, `omkit/emu/run_bird.py`, 3 of 3: stock; card with `follow = off` (gate shut); card with the box at the right.
  In the last the gate opens in plain C-AF and stays shut in C-AF+TR, and the camera's own per-frame function writes the
  AF point. All 0x34 bytes equal those of the stock tracking setter for the same target, but the kind.
- OM-Emu runs no autofocus: the test sets the C-AF state and the chosen part by hand. That the start chooses the body, and
  that the lens goes there, only a camera can show.
- `--debug` and `--effects on` cards stop in OM-Emu on a flash read it does not model. They do so without CADBIRD too, so
  the trial card is the plain one, which is the one that was run.

Known limit (read): the part is chosen when C-AF starts or restarts. If the first box arrives later, the gate is open but
no part is chosen, so the point would stay where it was until the next restart. To settle with piece 4.

The camera line has moved on to OMKit 0.4.0 (card 0054, another branch). CADBIRD is built on the 0.3.0 line and has to be
rebuilt and run again there before the two go on one card.

## The engine program: a first check on the PC

[tools/nn/pointwise_check.py](../tools/nn/pointwise_check.py) is our own program for the core of a 1 x 1 layer, the kind that
takes most of the published network's time. It brings 8 channels of 16-bit input from main memory, computes 64 pixels a pass
in nsud's published arithmetic and writes them back. In fenykl's emulator all 6 cases of 256 outputs equal numpy's,
rounding of exact halves included. It does 15.5 multiply-adds a word of the possible 32, without overlapping passes; nsud
reports 25 for the same kind of layer.

Limits: that emulator models the E-M10 II's engine, some of its rules are marked inferred, and the OM-5 II's engine has not
been compared with it. Weights are preset, not loaded. No 3 x 3 layer yet, nor a whole network.

For training: PyTorch 2.16.0 (CPU) can be installed here, and the Open Images and COCO servers answer. This machine has no
graphics card.

## Next, in order

1. The owner's camera test: [BIRD-TRIAL.md](../omkit3/BIRD-TRIAL.md). If the point does not follow, stop here.
2. Write the 3 x 3 layer the same way. Then run
   one layer on the camera through OMKit's engine driver (`omk_dsp.h`, `tools/omkdebug.py dsp`) for time and exactness.
3. Train a model. CUB-200-2011 allows non-commercial research and education only: leave it out of anything we
   publish. Open Images and COCO annotations are CC BY 4.0. Open Images lists its
   pictures as CC BY 2.0; COCO's carry their own Flickr licences. Check both again before anything is published.
4. Feed Live View frames, draw the box, and check heat, battery and frame rate.

Asking nsud for the program or the weights could save most of 2 and 3. That is the owner's to do.
