# OM-5 Mark II 1.1 (E148): Halation and glow on Color Profiles, what limits them to the film look (research, 2026-12-06)

Question (roadmap: "Halation and glow on Colour Profiles: today they render only on the film look's stills; Colour
Profiles (job key 11) need a core change"): what restricts OMKit's optics layer to the look, and what would a core
change for key 11 involve? Nothing here is built or tested. Evidence labels: **code** (OMKit tree at `f0e2c0b`, API 35,
read-only), **OMKit docs** (`docs/platform/om5m2`, with OMKit's own basis: firmware code, emulator, or measured on the
camera by the OMKit project), **static** (this session: Ghidra, the E148 1.1 project, read-only, no re-analysis),
**inference**.

## Answer in short

**Needs a core change; no firmware unknown blocks it.** OMKit's Bloom (the glow) and Halation already run on E148
stills: a CPU step in the job's list plus the firmware's Soft Focus chain as transport. Every gate that keeps them on
the look is in OMKit's own code: one job key (2, Natural) configured by core, "the look is active" in the platform
driver, and strengths that only the look's owner can give. The driver itself already accepts any key below 12. The
change is a second "subject" for the grain / optics route: key-11 stills while a Color Profile with effects is active,
with per-profile strengths from a profile module.

Since 2026-12-06 CADCOLOR's default home is the stock Color Creator (`[CADCOLOR] home = cc`,
[note](OM5II-COLOR-CREATOR-AS-HOME-2026-12-06.md)). Color Creator's raw mode is also 11
(`MODE_COLORTONE_COLOR_CREATOR_2`, OMKit `pictprof.c`), so its stills are expected to carry job key 11 as well
(inference: not traced). The key-11 subject below would then serve Color Creator and the Colour Profiles alike; the
choice of "active" is `pm_mode()` (API 35), which reports both.

## 1. How the look's stills get the layer (code, OMKit docs)

1. **W** (`graindrv.c`, site `0x6038a531` in the planner selector `0x6038a4f0`): for a still of the look, the job key
   at `h+11308` is set to 12 for the time of the ART planner, so the planner builds the Monochrome Profile's list
   (mask development `0x900`, development `0x901`); the key is put back afterwards. Passes keep the job's key (B+8 comes
   from P), "so colour and tone are the look's" (OMKit docs: camera).
2. `drv_grain_wl_after` appends the optics steps (`drv_optics_list`, `opticsdrv.c`) after the `0x901` development:
   our CPU step (reduce `0x1000` into the small frame `0x1060`, the worker draws Bloom and Halation into it), then the
   firmware's enlarge `0x603932cb` and its pass to the outputs `0x603934ba` (route PAIR), whose blend case 11 the hook
   at `0x6036fc74` makes additive (`drv_optics_blend`).
3. The ISP driver puts OMKit's mask table on the `0x900` pass of the configured key (`ispdrv.c` `grain_mask`).

## 2. What restricts it to the look (code)

| # | Gate | Where |
|---|---|---|
| 1 | One key and type: `c.key = MASK_KEY` (2, "the look's stills: Natural's job key"), `c.type = 0x1000` | `src/core/grain.c` (install, `MASK_KEY 2`) |
| 2 | W takes a job only if `h+11308 == t->key`, `(gain or optics)` and `drv_look_active()` | `graindrv.c` `tex_job()` |
| 3 | Strengths: `look_optics_now()` returns them only for `owner && optics_known && drv_look_active()`; `look_optics` (API 20) is owner-only, per look entry | `src/core/look.c`, `src/core/optics.c` `opt_now()` |
| 4 | The optics route needs a tile chosen (`gl.want >= 0`) and the allocator's large layout (mode 1), switched only while `gl.look` | `grain.c` `gl_publish()` |
| 5 | The grain mask's key is one value (`s->mask_key`) | `ispdrv.c` `drv_isp_grain_mask(key, w)` |
| 6 | The look and a profile exclude each other: `drv_look_set(on)` turns an active profile off; the look's shot is Natural (key 2), a profile's shot is raw 11 / 12 | `pictprof.c` |
| 7 | `isp_mono()` / `isp_white()` read the ISP block in force: for a Color Profile that is CADCOLOR's (usually no gamma + tone part, so white 0 and the worker falls back to the layer's shelf) | `src/core/isp.c`, `opticsdrv.c` header |

Not a gate: `drv_grain_install` refuses only keys from 12 up ("the planner selector and the cleanup gate take them
another way: cmp 12 at W and H3"). Key 11 passes the same W and H3 sites as key 2 (code).

## 3. Why the firmware's Soft Focus flag alone does not do it (OMKit docs, static)

- The planner selector does not read the effect flags; the ordinary planner (key 11, kind 0/2) never builds ART
  chains. "A flag such as Soft Focus on Natural works only if the job reaches the ART builder" (OMKit docs: firmware
  code). The OM-3 project's glow (flag `0x80` from the Art Effect converter on colour captures) therefore does not
  carry over by the converter alone; on E148 the job must reach the ART planner, which is what W arranges.
- The job creator `0x60389902` (static, this session) gives flag `0x80000` (and `0x800000`) to key 12 only, then calls
  the planner selector `0x6038a4f0` and the setup gate `0x6038a584`.

## 4. A core change for key 11 (design, inference)

1. **Two subjects in the grain driver.** `tex_t` keeps per subject {key, type, gain, optics, chroma}: key 2 while the
   look is active, key 11 while a Color Profile with effects is active (the profile service's shared state already
   knows the active profile: `pm_mode`, API 35). `tex_job` picks the subject by the job's key. Rows already keep the
   gain a job was created with.
2. **The mask key.** `grain_mask` compares the job's key with the subject's. For key 11 the table is indexed by Y
   before the camera's tone; without a `P_TONE` part the driver uses the identity, which follows Natural's ROM tone
   (exactly 4 x i up to node 194, OMKit docs) at default Contrast and H / M / S, and drifts from it otherwise.
3. **Strengths from a profile module.** A new API, for example `prof_optics(m, prof, strengths, count)` (and
   `prof_grain`, see the colour grain note), callable by the profile owner (CREATPRF) or a module it names, kept per
   profile; `opt_now()` takes the look's or the active profile's.
4. **Allocator.** Large layout (mode 1) while the active profile has optics or grain, as for the look; the profile
   service already refuses a monochrome shot without mode 1 (`skip_alloc`).
5. **UI.** The Color Profile column is the firmware's; the look's optics rows (`OMK_EDIT_OPTICS`) belong to the look's
   column. A first step can take the strengths from `OMKIT.INI` (`cpN_bloom`, `cpN_halation` in CADCOLOR), rows later
   (a visit, as the tone curve note describes).
6. **Black and white.** Halation colour follows `isp_mono()`; CADCOLOR's blocks are colour, so key 11 keeps colour.

Cost, as for the look (OMKit docs): job time 0.72..0.90 s with grain; the Soft Focus chain's buffers up to about 80 MB;
stills only, never live view or video.

## What it would take

1. One OMKit patch (core + platform): the second subject (items 1..4), host tests for the subject choice.
2. CADCOLOR: per-profile Bloom / Halation (INI first), the new API's call on profile change.
3. OM-Emu: W and `drv_grain_wl_after` on a synthetic key-11 still (the list built: `0x900`, `0x901`, our step, the
   chain), as OMKit's emulator checks of key 2 (OM-Emu has no image pipeline: pictures are camera-only).
4. Camera: a Color Profile still with Halation on a point light, RAW+JPEG and a burst, then the colour of the
   profile's 12 saturations compared with the same profile without the route (the mask route changed the look's tone
   by about -0.5 of 8-bit Y in shadows and highlights, OMKit docs: camera).

## Not established

- Any key-11 job on the mask route: never run on emulator or camera. That the `0x901` development of a key-11 job
  builds the profile's colours (the 12 saturations go to D+5538 for raw mode 11, static) is inferred from the key-2
  look, where the camera shows the look's colours.
- Whether the ART planner, building key 12's list for a key-11 job, reads any monochrome-only field (filter, toning)
  that changes the list; for key 2 it does not (OMKit docs: camera).
- The Color Profile's white for the worker's scale when CADCOLOR's block has no tone: the shelf fallback was tested
  only on looks.
