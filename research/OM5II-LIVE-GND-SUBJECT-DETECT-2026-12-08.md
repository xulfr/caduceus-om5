# Live GND and subject detection on the OM-5 Mark II: feasibility (2026-12-08)

**Research only. Nothing built, nothing run.** Roadmap items L-1 and L-2 (owner, 2026-12-07: "add Live GND and the
subject detection from nsud's new research ... it'll go at the end of the roadmap"). Both items come after Studio.

Sources:
- nsud-dev/olympus-firmware-notes at `51b0751`: `docs/features/live-gnd.md` and `docs/features/subject-detection.md`,
  both last reviewed 2026-12-06 (CC BY 4.0).
- Indexed in the [atlas](https://github.com/xulfr/om-firmware-atlas) (round 31).

Nothing below was checked against our own OM-5 II 1.1 analysis yet. Addresses are the notes' own, and the notes name
the body for each (mostly OM-1 II 1.3 or E-M5 III 1.7, **not** the OM-5 II).

## L-1: Live GND

### What the notes find

- **How the OM-1 II and OM-3 do it.** GND k stops (GND2 to GND32) shoots 2^k frames, each k stops shorter. It merges
  them, which keeps the sky's highlights, then lifts the foreground with a gain that fades in across a line.
  - The line's position (±60) and angle are runtime properties, not menu settings.
  - The line maths is in `func_calc_comp_prm` (OM-1 II `0x60899662`): the line's coefficients from sin and cos of the
    angle, widths of 5, 10 and 20 % of the sensor, and a GainMin table from 1/2 to 1/32.
  - The clip is white-balance-aware.
  - The gain curve itself is in the TruePic X engine's microcode and is not visible.
- **What the stock OM-5 II 1.1 has.** The UI only:
  - settings 2166–2175, properties 43329 / 43345 / 43361 and their interlocks;
  - the shooting API's GND methods (offsets +1088..+1124) are empty stubs;
  - no imaging code reads the properties.
  - The notes' footnote for this row points at the OM-1 II firmware, so where the OM-5 II claim was read is unclear.
- **Their proposed port** for bodies without it (not built):
  - Reuse the Live ND capture (N frames, job 11's average) with the shutter shortened by k stops.
  - Run a gain pass of our own on the merged Bayer data: g = N × G(s), a smoothstep in stops.
  - Port only the CPU-side logic from the OM-1 II. GND32 (32 frames) does not fit.
- **A gain stage that already exists: Shade Effect.** The ART effect "Shade Effect: Top and Bottom / Left and Right"
  multiplies the still by a stored gain mask.
  - The mask is 160 × 120 u16 gains: 1027 is full, the lowest 0.
  - It comes from resources 0x1e–0x27, 38,912 bytes each, which are byte-identical on the E-M5 III 1.7 and OM-5 II 1.1.
  - It rides on the base develop pass, so a GND mask would cost no extra pass.
  - Unknown: whether it applies before or after the tone curve and clip, and whether gains above 1.0 work.
  - Their data-only test replaces mask 0x23 with a tilted ramp (and a small box at 2×), then shoots Shade Effect.

### What it means here

1. **A GND look without the multi-frame merge is the reachable first step.**
   - A tilted, soft-edged mask through the Shade Effect stage gives a graduated filter by darkening one side.
   - A real ND only darkens, as this mask does. What it cannot do is hold highlights that already clipped: that is what
     the 2^k-frame merge buys.
   - Caduceus already reaches the firmware's shading pass on Color Creator's stills (core 0023: the profile's still
     takes key 12's list and ends with the stock shading pass). A mask is a neighbouring input of the same develop
     pipeline: whether a Colour Profile or Color Creator still can take the band-shading input, and not only an ART
     filter's, is the first static question.
2. **The full Live GND (frames merged, then the gain) builds on CADND.**
   - CADND already makes Live ND16 shoot as ND32 / ND64 (patch 0011), so the frame count and the shutter are ours to set.
   - The gain pass needs either the mask stage above (if it can take values above 1.0), or our own pass on the merged
     frame.
   - Our own pass is CPU time on a 20 MP frame. The notes leave the speed open, and so does this note.
3. **The camera's own UI for it is in the firmware but dead.** Wiring settings 2166–2175 to a working capture would give
   the stock menu for free. The interlocks are not described.

### Next steps (static, no build)

- Find in our OM-5 II 1.1 analysis (the Ghidra cache) the equivalents of the E-M5 III Shade Effect addresses:
  - the create-param test (`btst 0x1800`, E-M5 III `0x603781fa`);
  - the mask cache (`0x6038cf08`) and its loader (`0x6038ee4a`);
  - the descriptor copy into the command record (`0x6037b35b`).
- Check whether a Color Creator or Colour Profile still can set the band-shading bits and take a mask from RAM, not
  from the resource block. If so, a module can supply its own 160 × 120 mask without touching the firmware's resources.
- Then the data-only test on the camera (the owner): a ramp mask, one Shade Effect picture, top and bottom.

## L-2: Subject detection

### What the notes find

- **The OM-5 II has the "master half" only:**
  - the picture sender (a stub), the subject list and the AF-point setters;
  - no network and no weights;
  - the menu shows subject names because the text is shared across the range.
  - No OM-5 II addresses are given.
- **Their own engine program and model.** Measured on an E-M5 III running test firmware based on the OM-5 II software;
  no OM-5 II was measured.
  - The engine program is one job for the whole network: a sequencer streams each layer into local memory.
  - It is int16 with exact 32-bit sums, and matches the PC model bit for bit.
  - Its size: 7,925 of 8,192 instruction words.
  - Timing at 480 × 480: 14.4 ms a pass (12.8 ms with a cheaper contract), 35–41 passes a second beside Live View.
  - The model, OWN-1, has about 70 million multiply-adds. It is trained on Open Images, COCO and CUB-200 (the last for
    research only).
  - Birds v2 against the E-M1X network: body 0.68 against 0.71, head 0.60 against 0.51, eye 0.26 against 0.15. False
    birds on bird-free pictures: 6.8 % against 42.5 %.
- **AF.** The AF point moves to the detected body in C-AF, with an OM-1 style frame. Re-finding a lost subject and
  tracking hand-over are in progress. No AF function names or addresses are given.
- **Not published.** The engine program, the models and the AF integration are described, not released. The E-M1X job
  was a yardstick only.

### What it means here

- **The parked [bird detection feasibility](OM5II-BIRD-DETECT-FEASIBILITY-2026-11-28.md) still holds, with one change:**
  the OM-5 II's own master-side code (sender, subject list, AF-point setters) is a documented target now. A detector's
  output has a stock place to go.
- **The detector is the whole job.** Without nsud's engine program and model, Caduceus would need:
  - its own image-engine program, built on atx's decode of the instruction set;
  - a model trained on licence-clean data (CUB-200 is research-only);
  - the AF hand-over.
  That is months of work, not a Studio-sized item.
- **The realistic route is to ask.** If nsud publish the engine program and model, or agree to share them, the OM-5 II
  port is mostly:
  - the master-side wiring;
  - the AF hand-over;
  - the CPU and memory budget beside Caduceus's own tasks (the optics worker and Studio's Live View tables).
- **It does not fit the card-only constraint unchanged.** An engine job of this size and the AF hooks are core work
  (new driver hooks), loaded from the card like the others. That is allowed, but it is a new core subsystem.

### Next steps

- Locate the OM-5 II's master-side detection code in our analysis: the picture sender stub, the subject list and the
  AF-point setters.
- Ask nsud whether the engine program and model will be published, and under what licence.
- Keep L-2 parked behind Studio and L-1 until one of those moves.

## Not established

- Anything about the OM-5 II's Live GND settings beyond their ids; the source of the "empty stubs" claim.
- Whether Shade Effect's mask can brighten, and where it sits relative to the tone curve.
- Whether a non-ART still can take the band-shading input.
- Any OM-5 II timing for an engine network; the image engine's free time beside Live View on this body.
