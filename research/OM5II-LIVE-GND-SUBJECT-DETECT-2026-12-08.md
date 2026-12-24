# Live GND and subject detection on the OM-5 Mark II: feasibility (2026-12-08)

> The subject detection part is superseded by [the note of 24 December](OM5II-BIRD-DETECT-2026-12-24.md).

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

### OM-5 II 1.1, static (this session, Ghidra cache)

The Shade Effect path is on the OM-5 II, beside the shading pass that core 0023 already drives for a Color Creator
still's vignette:

- **Setup gate, ART part** `FUN_6038e4d9` (the same function core 0023's vignette goes through):
  - For P+0x10 bits 0x1800 (the band shading's 2-bit field, bits 11–12), it builds a record:
    - the ART id from P+0x14;
    - the variant byte (P+0x16, or 3 for kinds 0x19 / 0x1a);
    - the orientation, `(flags >> 11) & 3`.
  - It calls `e148_band_mask_get` (`0x603a4344`) and keeps the mask at **h+0x38e4 (14564)**. That is the offset the
    notes give for the E-M5 III's result pointer.
  - A null mask fails the setup with 0x9ecf, as the other effects do.
- **The mask cache** `e148_band_mask_get`:
  - 4 slots of 0x5c (92) bytes at 0xa26ee8ac, reference counted, with a busy-wait while a slot is loading;
  - on a miss, `e148_band_mask_load` (`0x603a6286`). This is the notes' E-M5 III `0x6038cf08` / `0x6038ee4a` pair.
- **Output step**: `e148_effect_output_select` (`0x60391a67`) picks the pass callback by flag:
  - 0x1800 → `0x6039192b` (band shading);
  - 0x80000 → `0x60391644` (the shading pass core 0023 adds for the vignette).

So the route to a graduated look on a Color Creator still is the vignette's route with different bits:
1. Set 0x800 or 0x1000 in the job's flags at the setup gate, where core 0023 sets 0x80000.
2. Either let the stock masks load (top and bottom, five softness variants), or answer `e148_band_mask_get` with a
   92-byte record whose picture is our own 160 × 120 gain mask.

Still open: the record's layout (where the picture pointer sits in the 92 bytes, and its 0x80c format), and what the
band callback reads besides the mask.

`e148_band_mask_load` (`0x603a6286`, decompiled) answers most of the first part:

- The mask is not a pointer the record carries in: it is a firmware resource. Record bytes 2 and 3 pick it through
  `FUN_603a4eaa` (byte 2, below 11, indexes a 16-bit table at `0x60565678`; byte 3 equal to 1 selects the second
  set of 11), giving a resource number in class `0x8001`. Out of range returns `0x9ed2`.
- Record +4 gets a fixed 64-byte header: format `0x80c`, 160 x 160, 120, 160 x 120, offset 0,0, then 80 x 60. So the
  working mask is 160 x 120 (a 80 x 60 half-size plane beside it), 16 bits a sample: +0x4c holds `w*h*2` from the
  ushorts at +0xe and +0x12, +0x50 the buffer kind `0x110f`.
- `FUN_60386958` allocates; +0x44 must come back non-zero; the resource body (`FUN_603a4800(0x8001,n,...)+0x40`) is
  copied in by `FUN_603876d3`. Errors `0x9ec3` (allocation) and `0x9ed1` (copy).

So a graduated mask needs no new loader: either a resource number whose body is a ramp (a data change, owner-side),
or a core patch that fills the 160 x 120 buffer after `e148_band_mask_load` returns 0. The second keeps the stock
firmware untouched and suits the card-only rule. Still open: what the band callback reads besides the mask.

### Core patch 0034 (API 42, host only)

Read from the firmware image (objdump of the stock 1.1 image, base `0x60021020`):

- The band callback `0x6039192b` copies the mask record's 64-byte descriptor to B+532 (stage 0) or B+148 (stage 3)
  and sets B+1838 / B+656 to `0x0a00`. It reads no level: the gain is all in the mask.
- The planner gives flags 0x1800 the step `0x60391c43`: the same pass to the outputs (`0x60391f1f`) as the shading's
  `0x60391b8f`, with `0x6039192b` as its callback. One callback per pass, so the band and the shading cannot both run.
- The setup's cache key is (job type at h+20, variant, orientation): the variant is h+22 (the picture's aspect, P+18),
  or 3 for kinds 0x19/0x1a. The table at `0x60565678` holds resources for variants 1–4, 9 and 10 in both orientations.
- The cache frees a mask at its last reference (`0x603a46d2`), so a mask lives only while a job holds it.

The patch: `omk_prof_fx`'s three reserved bytes become `gnd` (strength 1–3 stops, bit 7 below the line),
`gnd_line` (0–100 % from the top) and `gnd_shape` (soft/medium/hard band, tilt −90..90° in 5° steps). The profile's
still gets the band step in place of the plain one (only when its variant has a stock mask, else the setup would fail
the job), G sets flag 0x1000 and records a per-CPU request, and a new hook after the cache's loader call (`0x603a4408`)
writes our gradient over the freshly loaded stock mask, after checking the record's key, descriptor and buffer.
`gndmask.h` is integer-only and host-tested (`tests/host/test_gndmask.c`). The debug log's per-still lines count the
masks filled and refused. CADCOLOR sends it from the recipe fields RX_GND..RX_GND_TILT (Studio › Detail › Graduated
ND and ND edge; the tilt in 10° steps). Not run on the camera; untested
assumptions: the mask's row order (top first) and that the band pass on a key-11 still behaves as on an ART still.

### Next steps (static, no build)

- Done: the setup gate, the mask cache and the output callback (above), and the band callback (objdump, above).
- Done: the 92-byte record's mask part (`e148_band_mask_load`, above). Left: the band callback at `0x6039192b`. It
  is referenced only as data (twice in `e148_effect_worklist` at `0x6038e026`/`0x6038e02e`, once in
  `e148_effect_output_select`, and as a parameter at `0x60391c34`/`0x60391c46`). The annotate tool could not create a
  function at `0x6039192a`, so the code there is not disassembled in the cache. That needs a disassembly pass in
  Ghidra first; it is not needed for the core patch, which fills the buffer after the load.
- The descriptor copy into the command record (E-M5 III `0x6037b35b`): its OM-5 II twin.
- Whether gains above 1027 are taken, so that a mask can also lift (the stock masks only darken).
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
