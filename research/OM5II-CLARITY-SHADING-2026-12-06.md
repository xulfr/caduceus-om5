# OM-5 Mark II 1.1 (E148): Clarity (the Soft Focus weight) and Shading on Color Profiles (research, 2026-12-06)

Question (roadmap: "Clarity: blocked, the Soft Focus weight getter is not identified"; "Shading on Colour Profiles:
the stock setting has no descriptor (`pmkey.h`)"): what research exists, and how far can static analysis take both?
Nothing here is built or tested. Evidence labels: **static** (this session: Ghidra, the E148 1.1 project, read-only,
no re-analysis, decompiler output), **code** (OMKit tree at `f0e2c0b`, API 35, read-only; Caduceus legacy source),
**OMKit docs** (`docs/platform/om5m2`, with OMKit's own basis), **camera (legacy)**, **inference**.

Earlier notes: [effects map](OM5II-EFFECTS-MAP-2026-11-18.md) (the converter, the OM-3 getter contract),
[Ghidra findings](OM5II-GHIDRA-FINDINGS-2026-11-18.md) Q2 (the `0x80` readers, 201 hits for 600, getter unresolved).

## Answer in short

- **Clarity: no longer blocked on a getter, because E148 has none.** The Soft Focus blend weights are immediates
  (600 and 424 of 1024) written by the blend register-image builder for blend cases 11 and 12. OMKit's optics layer
  already rewrites exactly these gains for its own jobs. Clarity therefore **needs a core change** in the optics layer
  (a clarity mode of its blend, and the key-11 subject of the [optics note](OM5II-CP-OPTICS-2026-12-06.md)), not a
  firmware discovery.
- **Shading on Color Profiles: needs a core change, in two parts.** (1) A descriptor for 912..914, as the legacy line
  supplied (its slider worked on the camera). (2) The render path: the firmware drops a key-11 still's shading in
  three places, found here.

## 1. Clarity

### 1.1. The Soft Focus weights are constants (static)

`FUN_603d80e8` builds the blend block's register image for a pass (OMKit names `0x603d80ec` the blend image's builder
and `0x603ecda1` its case selector; the builder calls the selector, then switches on the case). The image's blend
block starts at `+0x1cc4` (7364) of the register image (`ctx+8`). Cases 11 and 12 write:

| Field (blend block offset) | Case 11 (PAIR: A the picture, B the enlarged small frame) | Case 12 (403: A the small frame enlarged in the pass, B the picture) |
|---|---|---|
| `+4` mode | `0x00200001` | `0x00200001` |
| `+88` select A | `0x002a0000` | `0x002a0000` |
| `+92` / `+96` gains A (Y and Cb / Cr) | `0x02580258` / 600 | `0x01a801a8` / 424 |
| `+132` select B | `0x002a0000` | `0x002a0000` |
| `+136` / `+140` gains B | `0x01a801a8` / 424 | `0x02580258` / 600 |

600 + 424 = 1024: the sharp picture weighs 600 / 1024 and the blur 424 / 1024, matching OMKit's still-pipeline
("fixed 600 : 424 of 1024"). There is no function returning the weight: the OM-3 getter contract
(`0x605048c1`, weight 600 into a context) has no E148 counterpart to hook. This explains the 2026-11-18 negative
result (the immediate 600 is in the image builder, not a getter).

### 1.2. What OMKit already changes (code)

`drv_optics_blend` (`opticsdrv.c`, called from the hook `A` at `0x6036fc74` after the image is built) overwrites the
same four gain words for the optics layer's jobs: the picture 1024, the layer `LAYER_GAIN`, so the blend is additive.
The transport (reduce `0x400` into `0x1060`, enlarge `0x401`, blend `0x402`) runs on the camera for the look's stills
(OMKit docs). The Soft Focus small frame gives a blur of about sigma 70 px on a 5184-wide still (`optlayer.h`).

### 1.3. Clarity on that transport (inference, hypothesis)

Clarity (local contrast) is `out = picture + a x (picture - blur)` with a large blur. Two ways:

1. **Gains only, no CPU work:** case 11 with gains A = 1024 + a and B = -a. Needs negative gains; their field
   width and signedness are not established (OMKit assumes at least 12 bits signed for gains up to 2047; the input B
   offset is signed: OMKit writes the negative tile mean there, camera).
2. **Inverted layer, positive gains:** the worker writes `K - blur` into the small frame, gains A = 1024 + a and
   B = a, and the input B offset removes `a x K`. Uses only what OMKit does already (worker writes the layer, offsets,
   gains up to 2047).

Both have no tone weighting (the `0x402` blend has no input C), so a strong setting brightens highlights and darkens
shadows near edges; OMKit's 403 route or the mask plane would be the place to add one. Stills only, as all optics.

## 2. Shading on Color Profiles

### 2.1. What exists

- **Descriptor.** 912..914 have no stock descriptor among the 1589 at `0x6050dad4` (static, legacy `cp_nd.py`;
  OMKit `pmkey.h`, `picture-modes.md` 4.2). The legacy line linked copies of 1017's descriptor (`0x60512868`, 11 values
  -5..5, list `0x6050cee0`) into OM's RAM hash; the slider then stepped and persisted (camera (legacy), alpha10
  changelog). No camera report says whether the pictures showed shading.
- **OMKit.** `prof_write` refuses 912..914 (`pmkey.h`); the Color Profile column is shown without Shading (decision
  R9, `pictprof.c`: "the firmware does not carry the shading of a colour profile further"). The shooting hook still
  writes the profile's 912 + k into S+28768 for a colour shot (`pictprof.c`, `S_SHADING`).

### 2.2. Where the firmware drops it (static, this session)

1. **S to D copy** `FUN_6041eaae` (the function holding OMKit's `0x6041eeea`): the 12 saturations S+0x7044.. go to
   D+0x15a2.. only when the raw mode is 11; filter level, grain and shading S+0x705e..0x7060 (28766..28768) go to
   D+0x15ae..0x15b0 (5550..5552) only when it is 12. A key-11 still's D has no shading.
2. **Job creator** `FUN_60389902`: key 12 gets flags `|= 0x80000` (not for type `0x4x`) and `0x800000`; then the
   planner selector `0x6038a4f0` and the setup gate `0x6038a584`.
3. **Setup, ART part** `FUN_6038e4d9`: for flags `0x2000` (White Edge) or `0x80000` it gets a map from
   `FUN_603a3ea6` (a cache of 4 records of 100 bytes at `0xa26edb1c`, reference counted) and keeps it at `h+0x379c`
   (14236). The setup gate runs only for kind 1 (ART) or key 12 (OMKit docs, `0x6038a584`; not re-read here).
4. **Output step**: the ART planner adds the pass to the outputs with the shading callback (`0x60391b8f`, callback
   `0x60391d48`) only for flag `0x80000` (OMKit docs, `0x6038e0a2`). Ghidra has no function at `0x60391d48`; it is
   referenced as a parameter from `0x60391b80` and `0x60391b92`.

The map builder's parameters (P+8, P+10, the type, P+20, P+21, a class byte) carry no shading level, so the level is
applied after the map is made, presumably from D+5552 in the callback's pass (inference; not traced).

### 2.3. A key-11 route (design, inference)

This joins the key-11 mask route of the [optics note](OM5II-CP-OPTICS-2026-12-06.md): the job already gets key 12's
list there. On top of it: D+5552 = the profile's shading after the S to D copy (a hook after `FUN_6041eaae`'s raw-12
branch, or writing D from the shooting hook's data); flag `0x80000` for the job; the setup gate run with key 12 (keep
the key swapped through `0x6038a584` as W does through the planner, and through the cleanup gate so the map is
released); then the planner adds the shading output step itself, in place of OMKit's plain `STEP_OUT`.

## What it would take

1. Clarity: an optics-layer mode (way 2 first), a per-profile strength (INI, then UI), the key-11 subject; camera
   checks of the gains on a test chart (edge overshoot against the strength).
2. Shading: a descriptor for 912..914 in RAM (core, as the legacy edit; or a raw write with core's own range check)
   and 912..914 in `prof_write`; the key-11 shading route above; static work first on `0x60391d48` (seed a function,
   decompile, find the D+5552 read) and `0x6038a584`'s exact condition; then OM-Emu on a synthetic key-11 still
   (list, flags, map) and a camera check (corners of a flat field at -5 and +5).

## Not established

- The signedness and width of the blend gains (way 1 of Clarity).
- Where the shading level is read (D+5552 assumed) and that the map does not depend on key-12 state.
- What flag `0x800000` does for key 12, and whether `0x80000` changes anything else for a key-11 job (the texture
  parameters byte at `0x6038c0c1` reads the type, not the flags).
- Whether legacy alpha10 pictures of a Color Profile showed shading: the D copy above says they should not.
