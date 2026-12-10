# OM-5 Mark II 1.1 (E148): colour grain on Color Profiles with the existing mask development (research, 2026-12-06)

Question (roadmap: "Colour grain on Colour Profiles: the stock grain pass is monochrome only"): what could colour
grain on job key 11 look like, built on the monochrome mask development (stage `0x900`) that OMKit already uses for
the film look? Nothing here is built or tested. Evidence labels: **code** (OMKit tree at `f0e2c0b`, API 35,
read-only), **OMKit docs** (`docs/platform/om5m2/grain.md`, `still-pipeline.md`, with OMKit's own basis: firmware
code, or measured on the camera by the OMKit project), **camera (legacy)** (this project's owner reports),
**inference**. Earlier work: [Film Grain for Color Profiles, first version](OM5II-CP-GRAIN-2026-11-18.md).

## Answer in short

**Needs the same core change as Halation and glow** ([note](OM5II-CP-OPTICS-2026-12-06.md)): a key-11 subject for
OMKit's grain route. The image path itself is solved: OMKit already puts tile grain, weighted by a tone mask, with
optional chroma noise, on the film look's colour stills (key 2) through the monochrome profile's work list, and the
OMKit project measured it on the camera. On key 11 the same route would give **luma grain from a tile plus per-pixel
colour noise**. Clumped colour grain (dye clouds) is not reachable cheaply.

## 1. Why setting 998 gave nothing (camera (legacy), OMKit docs)

- The legacy row wrote effective 998 for Color Profiles; the owner saw no grain at any level (2026-11-19).
- The stock grain lives in key 12's list only: the job creator gives key 12 flag `0x80000`, the ART planner builds the
  mask development `0x900` and the development `0x901`, blend case 31 adds the block's noise generator on Y weighted
  by the mask (gains 110 / 300 / 600 by level). Key 11 takes the ordinary planner: no mask pass, no case 31.
  Case 31 is luma only; stock Grainy Film's case 1 zeroes input A's chroma (black and white) (OMKit docs: firmware
  code; camera).

## 2. What OMKit's look grain already does (code, OMKit docs)

| Part | What | Basis |
|---|---|---|
| Route | W gives the still key 12's list for the planner (`0x900` mask into plane `0x10A0`, `0x901` development with the plane as input C), then the job's own key back; the plain pass to the outputs is appended | camera (OMKit) |
| Mask | the ISP driver puts OMKit's table on the `0x900` pass: `mask[i] = w((tone[i] + 2) / 4)`, `w` the film curve by final 8-bit Y (481, 824, 1023, 830, 573 at Y 0, 64, 128, 192, 255) | camera (OMKit) |
| Luma grain | the texture from OMKit's tile (`.GRN`, 1536 x 1536, cyclic random shift per still) on input B, weighted by C; tile mean removed by the input B offset; gain per strength up to 2047 | camera (OMKit) |
| Colour noise | `[grain] chroma` 0..1024: select bytes `0x2824` (Y from the texture, Cb and Cr from the generator, as stock case 36), gain in `+136` high half and `+140`, a new seed every pass; weighted by the mask too; never on a black-and-white block (`omk_ispb_mono`) | camera (OMKit): at 100 about 4 levels of chroma deviation |
| Colour kept | input A gains `0x04000400` / 1024 | camera (OMKit) |
| Cost | job 0.73..0.9 s; the tile fill 140..320 ms | camera (OMKit) |

## 3. Colour grain on key 11: three forms

| Form | How | Status |
|---|---|---|
| A. Luma grain only | the look's route with key 11; the tile in Y | the route is camera-measured on key 2; key 11 not run |
| B. Luma grain + colour noise | A with `chroma` per profile (the generator in Cb and Cr) | the same; the noise is per pixel, no clumps (OMKit docs) |
| C. Clumped colour grain | input B's Cb and Cr from a texture with grain in them | not established: the texture node `0xF002` turns the 1-byte tile into the 2-byte YC texture; what it writes in Cb and Cr is not known (case 1 never uses them). Writing chroma into the 40 MB texture from the CPU would cost far more than the fill |

B is what "colour grain" can mean on this hardware today. It matches the roadmap's Off / Low / Medium / High: the
strengths take a container's three gains (`grn.md`), and the chroma gain can scale with them.

**The mask on key 11.** The `0x900` pass indexes its table by Y before the tone. With a `P_TONE` part the ISP driver
composes the mask with that tone; without one it uses the identity, which follows Natural's ROM tone (exactly 4 x i up
to node 194, OMKit docs) at default Contrast and H / M / S. With a profile's own tone the grain's peak moves a little
in tone, as on the look (OMKit docs: "the peak sits slightly towards darker JPEG tones"). An exact mask needs the
camera's tone, the same core addition as the freeform tone curve's way B
([note](OM5II-FREEFORM-TONE-CURVE-2026-12-06.md)).

## 4. Grain ownership

Core's grain service belongs to the look: `grain_list` (first call from `module_init` takes it), `look_grain` only for
the look's owner. A profile form needs `prof_grain(m, prof, tile, level, chroma)` or the like (code: `src/core/grain.c`,
`omk_api.h` API 17). The tile containers and the slot are shared: one tile loaded at a time; a look and a profile do not
run together (`drv_look_set` turns a profile off), so one slot suffices (inference).

## What it would take

1. The key-11 subject in the grain driver and the mask key ([optics note](OM5II-CP-OPTICS-2026-12-06.md), section 4).
2. `prof_grain` (core API) and per-profile grain in CADCOLOR (INI first: `cpN_grain` = tile, strength, chroma).
3. Allocator large layout while the active profile has grain.
4. OM-Emu: the list built for a synthetic key-11 still. Camera: a flat grey and a scene per strength, colour noise
   0 and 100; compare colour with the same profile without grain.
5. Form C only after a camera dump of the texture's chroma bytes (a debug core can read the texture through the
   window the optics layer uses).

## Not established

- Any key-11 job on this route (emulator or camera).
- That the `0x901` development of a key-11 job keeps the profile's colours (inferred from key 2).
- The content of the texture's Cb and Cr bytes.
- Whether Monochrome Profiles' own grain (key 12, stock) is affected by a second subject: it should not be, because
  W compares the job's key with the subjects' (2, 11) and key 12 never matches.
