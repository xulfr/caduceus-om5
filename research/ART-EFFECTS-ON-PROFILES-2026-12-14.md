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

## Proposal

1. Prove the route first with one effect that is only a last pass: a debug card where a `[CADCOLOR]`/core INI key
   gives Colour Profile 1's stills Pin Hole or Frame (G sets the flag, `wl_after` the pass). One still answers both
   questions: does a last pass of ours render, and why did the vignette not.
2. If it renders: an Effects tool (stills only, marked so) with one choice: Off, Pin Hole, Frame, White Edge, and the
   vignette and GND back on the same route.
3. Diorama (tilt-shift) and Star Light after that, as their own work: passes, buffers and the band's position.
