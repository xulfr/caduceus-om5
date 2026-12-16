# Test plan (round 66, CADCOLOR 0.64; core 0094) - not packed yet

Debug card. Send `OMKIT/LOG/CORE.LOG` after. Build first with the toolchain (`omkit/build.py OUT --test --write-expected`).

## 1. Which core runs after a copy
- Copy the card over USB as usual, then note each step and its time: cable out, lever off, how long you wait, lever on.
- The log's first lines now say `core 1.46 debug (caduceus-0094-…)` and `core image (start): N bytes, sum …`. A
  `core image (running again)` warning means the old core kept running after the copy.

## 2. Half-press out of Studio
- Choose a look, half-press to leave, open the control panel at once: is the new profile name there?

Report: number + OK / not OK + one line.
