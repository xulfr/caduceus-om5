# ART effects (Diorama, Pin Hole, Frame, Star Light, White Edge) on Colour Profiles (2026-12-14)

ROADMAP R5-42. The owner asked whether the ART filters' effects (the Art Effect row, and Diorama's tilt-shift) can be
taken out and given to Studio's profiles on an Effects tool page. Static reading in Ghidra (FW 1.1). Nothing here has
run on a camera.

## How the firmware makes them

- **The converter** `0x6042394c` turns the Art Effect id (`a3+0x7321`, 0..9) into job flags: Soft Focus `0x80`,
  Pin Hole `0x400`, Frame `0x8000`, White Edge `0x2000`, Star Light `0x40`, Diorama `0x100`/`0x200` (mask `0x300`),
  Shade `0x800`/`0x1000`. The Diorama filter sets `0x300` itself.
- **The planner** `0x6038d263` (`e148_effect_worklist`) turns the flags at h+16 into passes, after the development:
  - Star Light `0x40`: three passes (`0x60393a0a`, `0x60393b6b`, `0x60393dcc`) and a fourth (`0x60394185`).
  - Soft Focus `0x80`: the blur and blend pair (already used by the core's glow, `optics.c`).
  - Diorama `0x300`: four or five passes (`0x60391f88`, `0x60392193`, `0x603922fd` for 4:3 classes 0..3,
    `0x6039260f`), a blur and a band blend: a real multi-pass effect with its own buffers.
  - Pin Hole `0x400`, Shade `0x1800`, White Edge `0x2000`, Frame `0x8000`: each is only the last pass to the outputs
    with a callback that multiplies or overlays a mask: `0x60391b47`, `0x60391c43`, `0x60391b6b`, `0x60391bb3`. The
    same shape as the shading pass (`0x60391b8f`) and the band pass the core already uses for the vignette and GND.
- **The setup gate's ART part** `0x6038e4d9` builds each one's resource: Pin Hole `0x603a3ccb` (h+0x3794), Frame
  `0x603a40a5` (h+0x37dc), White Edge the map `0x603a3ea6` (h+0x379c, shared with the shading), Diorama
  `0x603a419f` (h+0x37e0, from the request at h+4: the band's position and direction).

## What the core already has

- Colour Profile stills already take the ART planner's list (W, key 12) and the setup gate's resources (G).
  That is the route of the vignette (`0x80000`) and GND (`0x1800`).
- Pin Hole, Frame and White Edge would follow the same route: G sets the flag, `wl_after` puts that effect's last pass
  in place of the plain one. That is a few lines each in `graindrv.c` and one field in `omk_prof_fx` (API bump).
- Diorama and Star Light need their passes and buffers too. That is more work, and riskier.

## Limits

- **Stills only.** Live View planning does not go through W or G (research/LIVE-VIEW-EFFECTS-2026-12-11.md). The
  ART filters' own Live View effects come from a planner on CPU 2 that a Colour Profile never runs.
- **Unproven route.** Round 28: the owner saw the stills-only effects built on this route (vignette, GND, glow,
  clarity) "not working at all". They were taken out of Studio (R5-32). Until a still shows one of them, a new effect on
  the same route is a guess.
- One effect at a time is simplest: the stock planner chains two last passes through an extra buffer pass.

## Already possible

- Studio's Stock tab edits each ART filter's own Art Effect row (Off, Soft Focus, Pin Hole, Frame, White Edge,
  Star Light, ...; `stockedit.c`), and the Diorama I/II filters are on the Stock tab. Those are the camera's own and
  show in Live View.

## Live View (owner: "it works on those profiles", so it should be possible)

- FILMLOOK does not help: its Bloom, Halation and grain are stills only too (its docs: "live view: never").
- The planner selector `0x6038a4f0` picks the list by the job's kind (h+12): kind 1 (the ART filters) always the
  effect planner `0x6038d263`; kind 0 or 2 the effect planner only for key 12, else the plain planner `0x6039ef2d`.
  A colour profile's Live View job (key 11) therefore gets the plain list, with no flag read. The ART filters' Live
  View effects come from the same effect planner with the flags of their job.
- Our hook W sits in that selector (`0x6038a531`), so Live View jobs do pass it, but it takes only the stills' job type
  on CPU 0 (`tex_job`: TC_TYPE, TC_CPU). Swapping key 12 in and setting a flag for a Live View job on CPU 2 is the
  same move as for stills; what is missing is the Live View buffers the effect passes need (the ART filter sets up a
  pool of its own; R5-19's glow stopped there).
- Per-mode setup `0x60417ab4` (picture mode at `+0x703f`, Art Effect at `+0x7321`) writes an effect list at
  `+0x1618` per ART mode: Art Effect 1 → code `0x8040`, 2 `0x8020`, 3 `0x8030`, 4 `0x8050`, 5 `0x8010`,
  6/7 `0x8080`/`0x8081`, 8 `0x80a1`, 9 `0x80a0`, each with stage `0x1100`; who reads it is not found yet.
- Core 0071 (debug) widens the Live View census so one session over the ART modes lists their passes (type, stage,
  kind, key, effect code, blend case). That list says which passes and buffers a profile's Live View job would need.

## Round 44 log (owner's census, 2026-12-14)

- Job keys in Live View are the mode's: `0x0101006b` = Cross Process I (mode 107), low byte the mode, `0x0102..` II.
- The art effects in Live View are not extra passes. On Cross Process the development pass itself carried an effect
  code at B+1838: 0x200 -> blend case 9, 0x300 -> case 10, 0x500 -> case 13 (Gentle Sepia: the same cases on its
  stage 0x201 pass). Pin Hole I: its development, effect 0x200, case 9.
- The selector `0x603ecda1`: a key above 11 looks in a per-key table first; key 11 (our profiles) goes straight to the
  effect-code table `0x605769a8` (0x200 -> 9, 0x300 -> 10, 0x500 -> 13, 0xa00 band, 0xc00 shading, ...).
- The blend setup `0x603d80e8` (`blend_image_build`): case 9 and 13 mode 0x1002, case 10 0x100003 - input C on. The
  effect's step callback fills it: Pin Hole `0x6039151a` copies 16 words from its mask record (h+0x3794)+4 to B+532
  and writes 0x200 at B+1838; White Edge `0x603915ec` (h+0x379c)+12 -> B+532, 0x500; the band `0x6039192b`
  (h+0x38e4)+4 -> B+532, 0xa00; Frame `0x6039156c` (h+0x37dc)+8 -> B+468 (input B).
- So these effects need, per pass, a mask descriptor and the code. Our hook S (where Live View grain gives case 32)
  can write both for a profile's Live View development if it has a mask. Core 0072 (debug) dumps the stock
  descriptors and the blend image of those passes once each, to learn the mask format; then Studio's own masks
  (vignette, pin hole, GND gradient) can be built in the arena.

## Round 45 log (owner's mask dump, 2026-12-14) and core 0073

- Pin Hole's pass (case 9), B+532: `aa457f40 0 0080080c 00600080 00600080 0 00300040 0 ...` - address in the uncached
  alias, format 0x080c (u16 gains), row 128 samples, 128 x 96, middle 64, 48. White Edge (case 13): the same at
  128 x 128, middle 64, 64. The blend image's mode 0x1002 on both; scale 0x32c = 127 * 4096 / 639 onto the 640 x 480
  output (0x60372fdb: the smaller of the two factors, centred - the mask keeps its aspect).
- Case 10 (0x300 on Pop Art) reads YUV planes at B+468 and B+532 (`02800302` / `02800304`, 640 x 480): not a mask.
- Core 0073 uses the band shading's code: effect 0xa00, case 30 (mode 0x1002 as case 9, 3 -> 2 at +0xb4). Our mask
  160 x 120 (the GND mask's size, 4:3 so it fills the frame), each sample vignette x ND, 1027 full gain, built by the
  core task into one of two buffers (the other may be read) and given to the profile's photo Live View development by
  the S hook with B+1838 = 0xa00 and B+1842 = 0x400 if 0. It takes the place of Live View grain on that pass.
- Next on this route: Pin Hole and White Edge as masks of ours (same case), Frame on input B (B+468).

## Pin Hole and White Edge (core 0074)

- The firmware's builders: Pin Hole `0x603a3ccb` (cache of 4, parameters 2 bytes of level) -> `0x603a50a3`: mask
  format 0x80c, size from a table by level, filled by a callback over a radial curve; White Edge `0x603a3ea6` ->
  `0x603a557a` -> `0x6036f0e2` -> `0x6036eee7(128, 128, buf, curve, kx, ky)`: per quadrant, value = curve(kx dx^2 +
  ky dy^2) + 7, the curve 64 shorts from 1024 to 0. So both masks are radial curves; ours are smoothsteps between two
  radii (gndmask.h `pin_gain`, `edge_weight`), not the firmware's tables.
- Case 13 (`0x603d80e8`): mode 0x1002, select 0x151500, +0x1d3c the colour 0x8080ff (Y 255: white; key 0x101006c Gentle
  Sepia its own) - the mask is the picture's weight. Case 9/30: the mask a gain.
- Stills: the profile's still ends in the plain pass to the outputs (STEP_OUT, stage 0xF005); S gives it our
  descriptor and code as the stock shading callback does on STEP_M_OUT. Not with Bloom or Halation (their own pass).

## Diorama, Star Light, Frame (next)

- Live View census (round 44): Diorama (key 0x0101006a) adds stage 0xF005 kind 3 passes with cases 10 and 2 (case 10
  blends two YUV planes, B+468/B+532: a blurred copy and the picture); Star Light (0x01010077) stages 0x501-0x504 and
  0xF005 with cases 11, 9, 4. Both need passes a colour profile's Live View job does not have (the planner never runs
  for it): stills first, through the ART planner list (W) and the setup gate (G) as the shading route does.
- Frame: input B (B+468) from `0x603a40a5`'s record; a frame image, not a mask - its format next.
- The ART planner `0x6038d263` (stills): each mask effect either hangs its callback on the previous pass to the outputs
  (Pin Hole `0x6039151a`, band `0x6039192b`, White Edge `0x603915ec`, shading `0x60391644`, Frame `0x6039156c`) or adds
  its own (Pin Hole `0x60391b47`, White Edge `0x60391b6b`, shading `0x60391b8f`, Frame `0x60391bb3`). Diorama (flags
  0x300) adds steps `0x60391f88`, `0x60392193`, `0x603922fd` (variant h+0x2c4d 0..3 and h+0x19 = 0), `0x6039260f`, with
  `0x603924b6` pending (the decompiler's index handling is unclear: read the disassembly before building). Star Light
  (0x20000?) `0x60392809`/`0x603928cd`/`0x603929c2`, then `0x60392da8` with `0x60392c10` pending - to be confirmed.
- Next for Diorama on stills: those steps after our development 0x901 (W, wl_after), G setting 0x300 so the setup
  builds its resource (h+0x37e0, `0x603a419f`) for key 12, the band's place and blur from the ART job's parameters.

## Proposal

1. Prove the route first with one effect that is only a last pass: a debug card where a `[CADCOLOR]`/core INI key
   gives Colour Profile 1's stills Pin Hole or Frame (G sets the flag, `wl_after` the pass). One still answers both
   questions: does a last pass of ours render, and why did the vignette not.
2. If it renders: an Effects tool (stills only, marked so) with one choice: Off, Pin Hole, Frame, White Edge, and the
   vignette and GND back on the same route.
3. Diorama (tilt-shift) and Star Light after that, as their own work: passes, buffers and the band's position.

## All the effects through the firmware's planner (core 0075, 2026-12-15)

Owner: "full effect feature parity, all in live view", one effect at a time.

- **The planner's generic list.** `e148_effect_worklist` (0x6038d263) gives a job of key 11 or below the
  flag-driven list: step 0x6038d248, the development 0x6038cbc4, then each flag's passes (table above). The fast
  path (`FUN_6038c955` and `FUN_6038c8cb` both 1) needs a job type with 0x100 or 0x40 in it: Live View (0x30) and the
  profile's stills (0x1000) never take it. A callback-only effect (Frame, Shade, Pin Hole, White Edge) right after
  the development rides on it as the development's callback (the planner's bVar17).
- **The ART filters do the same.** Diorama's own handler (0x6038d863, key 0x101006a via 0x60564fa0) only picks its
  development (0x6038ee8e) and jumps into this flag code (0x6038dd27): the blur is the flags' 0x300 passes. Live View
  Diorama has no entry of its own in 0x605650a0, so it is the same list.
- **The setup** (0x6038e4d9) builds Frame's (0x603a40a5), the Shade mask (0x603a4344, orientation = flags >> 11 & 3),
  Blur's record (0x603a419f: job type, and 0x80 for 0x200 alone - left/right); Soft Focus and Star Light need none.
  Blur's band position is read by its passes from the job's settings copy (h+0x24+0x1894, the camera's Diorama
  setting), so the profile's Blur sits where the camera's Diorama has it.
- **Soft Focus's steps**: variants 0..3 0x603932cb, 0x603934ba (0x6039333d before another effect); 4..8 0x603936a6
  (0x6039352b).
- **Core 0075**: W (any CPU) sets the flag on the profile's Live View jobs and stills, keeps the key, returns 1; G and
  H3 return 12 for those jobs (found by handle, a per-CPU table) so the ART setup and cleanup run. A full table leaves
  jobs to the stock planner; jobs marked and none ended stops the route (logged). Stills with an effect have no film
  grain (the grain needs the monochrome list).
- **Untested**: whether the generic development 0x6038cbc4 gives a key-11 job its profile's colours, and the Live View
  cost per frame. CORE.LOG's "ART effect's list" lines give the planned steps.

## Round 48 on the camera (log 4B1064CB) and core 0076

- **Live View mask never ran.** `drv_grain_live_mask` returned -3 for every Vignette, Pin Hole and White Edge setting. The
  core's arena hands out the uncached alias (0xa...; `drv_mem_region`) and the check accepted only the cached window
  (0x6...), and it did not free the refused buffer. Core 0076 takes either alias and frees a refused buffer.
- **ART flags reach almost no Live View frames.** In about 25 s only 4 Live View jobs were marked. The photo Live View
  job is long-lived: it is made again at a half-press or a mode change, not per frame (the "45 a second" above is
  wrong for the jobs; it holds for the passes). Star Light on such a job made Live View jump up and down. Soft Focus
  and Blur showed nothing. Core 0076: `[grain] live_art` is 0 off, 1 stills only (the default), 2 stills and Live View.
- **The half-press freeze** (app 5101, FCS tasks waiting) came after None, with every marked job ended. It matches
  run F1504CCD (round 33, no effects); it stays open (checklist R 6).
- **Open:** a Live View route for the ART effects, either per frame on the passes (as the mask on case 30) or through
  the Live View job's own re-planning.

## Round 49 on the camera

- The Live View mask (core 0076) works: Vignette, Pin Hole and White Edge show in Live View.
- A Star Light still never finished: "one moment", the card write never ended, keys dead, battery pull. The log stops
  before the shot (card writes wait while the camera writes), so the stills route is unproven and unsafe. CADCOLOR 0.56
  offers the ART effects only with `[CADCOLOR] art_effects = on`.

## Round 50: the mask not in the JPEG (core 0077)

The three mask effects showed in Live View but not in the JPEG; the log's "stills' passes to the outputs 0" said S never
found the still's pass. The plain pass to the outputs 0x60391b23 calls 0x60391f1f with the callback 0x60391516, which
does nothing. Only the shading callback 0x60391d48 writes the request's stage 0xF005 (then its map, 0x60391649), and S
looked for that stage. Core 0077 lists our own step for such a still: the stock step's instructions with a callback that
writes the stage 0xF005 and nothing else, so S gives our mask there.

## Round 51: too strong in the JPEG (core 0078)

The mask reached the JPEG, but White Edge blew the whole photo out and Pin Hole left only the middle. The still's
request is kind 3 (`B[0x10]`), and the blend setup 0x60372fdb reads a kind 3 request's mask from its own block: the
descriptor at B+148, the effect code at B+656, the zoom at B+680. Core 0077 had written kind 0's fields (B+532, B+1838,
B+1842), so the blend took a stale descriptor and code. The stock kind 3 path also calls 0x603914ec, which sets B+0xe
for small-sensor modes. Core 0078 picks the fields by kind, calls 0x603914ec from our callback, and logs the kinds seen.
The vignette's stills now take our mask too, made stronger at the owner's request: -5 is about 3 stops at the corner,
+5 about a stop lighter. Live View uses the same mask.

## Round 53: Shade and Frame in Live View (core 0080)

Shade and Frame are only a mask over the picture, so they now use our own masks on the route that already works for the
vignette, Pin Hole and White Edge (case 30 in Live View; the still's pass to the outputs). gndmask.h `form_gain`:
- Shade top/bottom or left/right: clear over the middle 30 % of the half-height (or half-width), then a smoothstep to
  2.5 stops at the edge.
- Frame: a black border about 4 % of the height, rounded corners, its inner edge uneven by up to a sample (a fixed
  hash), soft over a sample.
They multiply with the vignette and Pin Hole. The planner's flags are no longer used for them.

What is left needs more than a mask:
- **Soft Focus and Blur (tilt-shift)** need a blurred copy of the frame. The blend's case 10 mixes two YUV planes (input
  B at B+468, input C at B+532), and 0x60372fdb scales input C to the output by its own size, the same scaling that
  upsizes our 160 x 120 masks. A small YUV plane (say 80 x 60, a downscale of a recent frame made by the core task)
  given as input C would come out as a blurred copy. Open questions: case 10's weights (a band mask for the tilt-shift,
  a constant for Soft Focus), where a recent Live View frame can be read, and the plane format (B+532's `02800304`).
- **Star Light** adds passes of its own (stages 0x501-0x504) and needs the planner.

## Round 55: Soft Focus and Blur in Live View (core 0081)

- **The cases.** The selector's table for key 11 (0x605769a8, entries code - 0x103 and a handler that returns the case)
  gives: 0x106 -> 0x88 (case 8), 0x200 -> 9, 0x300 -> 10, 0x402 -> 11, 0x403 -> 12, 0x500 -> 13, 0x600 -> 14, 0x701 -> 3,
  0x702 -> 2, 0x800 -> 15, 0x801 -> 16, 0x803 -> 17, 0x900 -> 0x9c, 0x901 -> 29, 0xa00 -> 30, 0xc00 -> 33. Our hook S
  returns the case itself, so the code only matters to the blend setup.
- **Case 11** (the camera's Soft Focus, `blend_image_build` 0x603d80e8): mode 0x200001 (input B from memory), input A
  times 600 plus input B times 424 (of 1024). **Case 10**: mode 0x100003 (inputs B and C, weights by C) - as case 13
  (White Edge, where C is the picture's weight and the rest a colour), the rest here is input B. Round 44's Pop Art dump:
  input B a 640 x 480 YUV 4:2:2 plane (`02800302`: format 2, class 3, row 640), input C a 1-byte plane (`02800304`).
- **Scaling** (0x60372fdb): input C is scaled to the output whenever their sizes differ; input B only for the codes 0xfe00
  and 0x106 (or the job codes 0xb02/0xb03), else taken 1:1 about its middle (+0x18).
- **The blurred copy.** Live View frames are at bus addresses (0xdb...), which the CPU reaches only through a window
  register (a write through a guessed alias reset the camera at core 1.07), so the core cannot shrink a frame itself.
  But the Live View chain makes small pictures of its own. Core 0081 notes the small format-2 outputs S sees (CPU 2,
  64x48 to 480x360, each type/stage/kind/size once, its last descriptor) and gives the smallest one seen 8 times as
  input B, with the code 0x106 so the blend scales it up to the frame: an enlarged small picture is a blurred one.
  Soft Focus: case 11. Blur: case 10 with our band weights on input C (gndmask.h `band_weight`: sharp over the middle
  24 % of the half-height, all blurred from 64 %). The log lists the small outputs found and the one used.
- **Not known until the camera:** whether a small output of the right picture exists (it may be the previous frame, or
  a crop), whether the descriptor's middle and size fields are right for it, and case 10's weight format (ours u16,
  1024 the picture, as White Edge's). **Star Light**: stock shows it in Live View, through its
  own passes (stages 0x501-0x504, then cases 11, 9, 4); the blend alone cannot pick out highlights, so it needs those
  passes on the profile's Live View job (open; round 48's flag route made Live View jump).

## Round 55 on the camera (log fced5f3d) and core 0082

- Shade top/bottom, Shade left/right and Frame show in Live View and on the photos.
- **No small picture to borrow.** The profile's Live View job runs one blend pass a frame on CPU 2 (type 0x30, stage 0,
  kind 0, key 11); the passes with small outputs belong to the ART filters' own jobs (round 44's census). The table
  stayed empty, so Soft Focus and Blur gave the stock case (nothing shown).
- **Their photos hung the card write**, every time, as Star Light's in round 49: the ART planner's stills route
  (flags 0x80, 0x100, 0x200 on key 11) is not safe. The battery was pulled, so the RAM log is gone; the rescue
  (lever off, 45 s for a stuck card write) would keep it. CADCOLOR 0.61 offers the three only with art_effects.
- **Core 0082** lists every output S sees on CPU 2 (its descriptor, "fit" if it could be a source). If the Live View
  pass writes to memory the CPU reads (0x6... / 0xa...), the next source is a copy the core shrinks from the last
  frame (about 160 x 120, every 4th pixel, a frame late) as input B, scaled up as in core 0081. If it writes to a bus
  address (0xd...), the blur needs a pass of its own.

## Round 56 on the camera (log 11f9da18) and core 0083

- The profile's Live View pass (type 0x30, stage 0, kind 0) writes `ab96cb40 0 05b00101 044005aa 043805a0 0 022002d5`:
  1450 x 1088, format 1 class 1, row 1456 bytes (one byte a pixel), scaled size 1440 x 1080, middle 725, 544; the
  buffers rotate (0xab96cb40, 0xabe52f40: 0x4e6400 apart, room for a Y plane and a same-size Cb/Cr plane). The uncached
  DRAM alias: the CPU can read it.
- 0x60372fdb's input B: `+8` low byte the format - 2 (row x 2 bytes), 5 (x 4), 4 (x 1), 7 (Y row x 1, a second plane
  at +4, else address + row x height; +0x2a a flag, 0x50000); any other format sets the error 0x9e4c. The output's class
  (byte 1 of its `+8`) picks input B's descriptor: class 1 B+468, class 3/4 B+84. Under 0x106 / 0xfe00 input B steps
  (its size - 1) x 4096 / (the output's - 1) a pixel, from its middle.
- **Core 0083**: S on CPU 2, once a frame, shrinks the frame before (the source table's descriptor, not the one being
  written) to 120 x 90 - Y the mean of two neighbours, one Cb/Cr byte a pixel from the plane after Y (format 1 taken
  as format 7's layout) - through the uncached alias, and gives it as input B, format 7, code 0x106. Soft Focus: case
  11; Blur: case 10 with our band weights. The log: copies, microseconds each, and the source's middle row of both
  planes (Y should vary, Cb/Cr sit near 0x80).
- The stills of Soft Focus and Blur no longer go to the planner (it hung both rounds): plain for now. A stills route:
  the same copy (the last Live View frame) as input B on the still's pass to the outputs, as the masks do.

## Round 57 on the camera (logs 3f4a9198, 0456b223) and core 0084

- Soft Focus in Live View came out mostly magenta (owner's photo). The source's middle row read
  `16460581 60625919 06259181 89606259` (a repeating packed pattern, not 8-bit Y) and the plane after it all `ffffffff`:
  format 1 is a packed or compressed form, not Y then Cb/Cr. A second output, 1033 x 776 format 1, appeared after a
  mode change. Each copy took about 9.95 ms of CPU 2 per frame - too much in any case.
- Core 0084: Soft Focus and Blur get no Live View route and the planner is never asked (Star Light's photo hung again);
  CADCOLOR 0.63 offers none of the three. Left: the masks (Vignette, Pin Hole, White Edge, Shade, Frame).
- What would work: the ART filters' own passes (Soft Focus's two, Blur's four or five, Star Light's 0x501-0x504) on
  the profile's Live View job per frame and on its stills without the hang - the planner route, debugged with a log
  of the hang (the power-off clears the RAM log: the hang needs the rescue's reset, not the power switch).
