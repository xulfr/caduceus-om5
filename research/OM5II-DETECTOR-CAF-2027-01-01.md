# The detector beside C-AF: what waits for what (1 January 2027)

The owner, on card `0085-b183a23e`: "Subject detection + CAF seems to slow down the camera a bit - it struggles to keep up a little."
From that run's CORE.LOG, the code and the firmware (E148 1.1). **The change below is not camera-tested.**

## What a pass costs (the log, about 130 reports of 10 s)

| | |
|---|---|
| The picture for the network (`FRONT.DSP`) | 1.4 to 1.8 ms on the image engine |
| The network (`BIRD.DSP`) | 18.5 to 18.8 ms on the image engine, **one job**; now and then 19.4 to 20.1 |
| Boxes, following, frames, on CPU 0 | 4 to 8 ms mostly, far more when the camera is busy: the time includes what runs in between |
| Passes | 12 to 22 a second while it runs without a break |

The CPU part takes nothing from the autofocus: our task has priority 66, the lowest there is (the log's task dump); the focus tasks (`FCS_MOVIE`,
`FCS_IP`) have 25, `TAKE_MOV` 24.

## Who else uses the engine (read in the firmware)

The engine has two slots, each with a first-in, first-out line; a job that runs is not interrupted (nsud-dev's public notes, image-engine.md). All posts go through
`0x6032cd5c` (a1: the slot). Found by a search of the whole image for calls:

| Job | Wrapper, caller | Slot | What |
|---|---|---|---|
| 0 | `0x6032c8ae`, `0x6073288f` | 1 | the autofocus's own picture work |
| 1 | `0x6032c8bb`, `0x602b445f`, `0x605a1a5a` | 0 | `TAKE_MOV`, for some pictures |
| 10 | `0x6032cb70`, `0x605a107d` | **0** | `TAKE_MOV`, Live View pictures |
| 12 | `0x6032cbc6`, `0x605a48dc` | 0 | Live ND's preview |
| 18 | `0x6032ccf8`, `0x606fc48a` | 0 | S-AF |
| 13 | ours, by core's service | **0** | |

`TAKE_MOV` handles each Live View picture at `0x605a0c59`: it posts job 10 (`0x605a1062`) unless a byte of the picture's record (+80) says no, **waits without a limit for its
end** (`0x605a0fba`, semaphore `0x60041758`), and only then hands the picture on (`0x605a0d5f`). By nsud-dev's notes this task is the one that evaluates Live View, the tracker of
the autofocus among its users. Job 10's own limit is 4 ms, so it is a short job.

**So each pass could hold up the camera's work on a Live View picture by up to 18.6 ms**, more than one picture at 60 a second. S-AF's job 18 stood behind us in the
same way. C-AF's own job 0 did not: it is on the other slot.

Inferred, not measured: that this is what the owner felt. That the two lines are separate also means that slot 1 is the wrong place for us: there job 0 would wait.

## The change (D360)

The network is in eight pieces of whole layers, each a run of the same program with its own list. Between two of them the camera's job that waits has its turn.

| | Before | Now |
|---|---|---|
| Longest single hold, estimate | 16.4 ms | 2.4 ms |
| The same as the camera measures (18.6 / 16.4) | 18.6 ms | about 2.7 ms |
| Whole network, estimate | 16.4 ms | 16.8 ms |

- `BIRD.DSP` is the same program (its head's estimate apart); `BIRD.BIN` has a longer list (7 KB more) and `SEG1` in its head, version 2. CADFIND before 0.12 refuses such a file;
  0.12 takes both.
- A pass ends between two pieces when a photo begins or the memory is asked for, so the camera gets the engine back sooner there too.
- It does not make a pass shorter: each run more costs about 0.06 ms and what our task waits for the CPU.

New line in the log, every 10 s: `the network in 8 runs; our longest on the engine N us, the longest wait for the camera's own N us`. The first number should be under 3,000; the second says
how long the camera's own jobs kept the engine from us, which shows whether and how much they use it.

## A shorter network: proposals, nothing started

- A smaller picture (416 x 320 for 512 x 384) would take about a third off. It needs training again, and the tiny far birds that the owner praised are what it would lose.
- Fewer channels in the fine layers (`s1`, `d2`, `d4`, `join`, `d12`: 7.4 of 16.4 ms) needs training again too, with an unknown loss.
- Advice: measure the camera with the pieces first. If the longest wait and the feel of C-AF are right, the length of a pass matters far less.

## Checked

`compile.py` with and without pieces: the unsplit output is byte for byte the card's `BIRD.BIN` and `BIRD.DSP`. In fenykl's emulator, each piece with an engine that knows nothing of the one before:
the bird network in eight pieces at 512 x 64 and a small one with a piece a layer, exact. CADFIND's host tests, `find_frames.mjs`, `find_controls.mjs panel` (the new file loads). The full picture in eight
pieces gives `2f1789cf`, the same answer as in one run, and the cut at `d5` is right too.
OM-Emu has no image engine and no autofocus: only a camera shows whether C-AF keeps up.
