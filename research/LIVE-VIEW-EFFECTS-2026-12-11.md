# Effects in Live View: grain, glow, vignette (2026-12-11)

ROADMAP R5-19. The owner asked for colour grain, the Soft Focus glow and the vignette in Live View. This note records
what was built, what was not, and why. These conclusions come from Ghidra (snapshot g0004, FW 1.1). Nothing here has
run on a camera.

## Live View jobs

- Photo Live View develops as job type `0x0030`. The Monochrome Profile has its own type, `0x0130`. Jobs are created
  on CPU 2, the movie task, about 45 a second. The output format is class 1 (`0x0101`).
- The blend case selector is `0x603ecda1`, and the blend setup `0x603d80e8` runs per pass. OMKit's driver already
  hooks both: S (`drv_grain_sel`) on the selector and A (`drv_grain_set`) after the setup. Both run on any CPU, so they
  also see Live View passes.
- The planner hooks run only for stills, on CPU 0. That covers W (the job key swapped during planning, which is how
  stills get the ART planner's passes) and the setup gate G (effect resources such as maps and textures, built only
  for ART and key 12). Live View jobs never pass through either.

## Grain: built (core 0052, CADCOLOR 0.26)

- The Monochrome Profile's Live View grain is blend case 32. Its handler (`0x603d85ef`) sets up the noise generator
  on input B. It keeps the colour of input A (`+92/+96 = 0x04000400`) and adds the generator in Y. It reads nothing of
  the job except the request's grain level (B+0x724). That makes it safe to give to a colour Live View pass.
- S gives case 32 to the stage 0 Live View developments of the picture mode's job key, and only where the stock
  selector gives no case. A then writes our gains over the case's: 50/75/100 in Y for Low, Medium and High, scaled by
  `[grain] live`. When the recipe has colour grain, A also writes the chroma gain and select byte 0 = `0x24`, so Cb and
  Cr come from the generator (as case 36 does).
- Limits:
  - The grain is per pixel. It has neither the tile's grain size nor the grain type, which stay on stills.
  - The strength is the generator's, not the tile's.
- Open question: whether Live View passes use the stills' job key (9 for Color Creator, 11 for Colour Profiles). The
  debug log line "grain: live view developments of job key N" answers it. If the key differs, nothing shows, and the
  next step is to match by the mode instead of the key.

## Soft Focus glow: not built

- The camera's Soft Focus is the ART filter's two-pass blend (cases 11 and 12, the 600:424 blend over a blurred
  copy). In Live View it only runs for jobs the ART planner plans: kind 1, or key 12. Its blur passes and their
  buffers come from that planner's list.
- A colour Live View job has neither. Showing the glow would need three things:
  1. The ART planner chosen for CPU 2's Live View jobs, which means a new planner hook. W runs on CPU 0 only.
  2. The blurred copy's buffers. In Live View the ART filter allocates them from its own pool, which a Colour Profile
     never sets up.
  3. The key put back before the cases are chosen, without the ART colour passes coming along.
- Each step changes the job list of a pipeline that runs 45 times a second. A wrong list there freezes Live View, not
  just one still. With no emulator and no firmware image in this container, none of it can be checked before the
  camera, so nothing was built.
- Next step:
  1. A debug-only hook that logs the Live View job list (pass count, types, cases) for Soft Focus as against a Colour
     Profile on the camera.
  2. From that list, a proposal for which passes to add.

## Vignette: not built

- The stills' vignette is the shading pass that ends the ART planner's list (callback `0x60391d48`). It reads a map
  that the setup gate builds at h+14236 (`0x603a3ea6`) for key 12. Live View has neither the pass nor the map.
- Blend case 6 (mode `0x100002`, select `0x151500`, B gains −1024 weighted by a map on input C) looks like the Pin
  Hole and Shade map vignette of the ART Live View. Using it would need:
  - a hand-built input C descriptor at B+532 for a map buffer of our own;
  - that buffer's format and size, known only from the ART filter's own setup.
- Both are guesses until the ART filter's Live View setup has been traced further, so nothing was built.
- Next step: trace the case 6 handler's use of B+532 and the ART Live View map allocation, then decide. The other
  route is the ISP's lens shading compensation (R4-8), which is a table and not a pass. It is worth a look first,
  because it would cost nothing per frame.

## Census (core 0053, debug only)

- Blend case 6 turns on input C with mode bit `0x10000` (`+8 = 0x10eee`). The map itself is the pass's input C, which
  the ART planner's pass list wires up. The blend setup never sets it, so the blend case alone cannot make a vignette.
- To see those lists instead of guessing, the debug core's S counts every pass of a job type below `0x1000` by type,
  stage, kind, key, effect and stock case, and logs each new one once. The release build is unchanged.
- Checklist F.7 asks for a few seconds each of a Colour Profile, Soft Focus, Pin Hole and a shaded Monochrome Profile.
  From that log:
  - the glow needs the Soft Focus passes (stages and cases 11/12) added to a colour job;
  - the vignette needs the pass that carries case 6, or the Monochrome Profile's shading, and what feeds its input C.

## ISP lens shading (looked at, not a route)

- OMKit's colour pipeline notes (§6, §7) find no programmable radial table in the ISP blocks analysed.
- The one radial term the camera has is its own Shading Compensation menu setting. It corrects the lens's own fall-off
  and is lens-dependent, so it is not a vignette that can be set. Turning it off is not a recipe effect, so it is not
  used.
- The vignette in Live View stays with the blend's input C map (block 0x0e00, case 6), waiting for the census.
