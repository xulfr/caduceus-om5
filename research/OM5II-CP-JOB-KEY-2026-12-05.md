# OM-5 Mark II 1.1 (E148): the still job key of Color and Monochrome Profiles (2026-12-05)

**Static only** (Ghidra project from the private cache, snapshot `g0001`, runtime addresses). **Not camera-tested.**
The question came from the optics layer: OMKit's grain/optics hooks take a still job only by its key at `h+11308`
(`graindrv.c`, `tex_job`), and the key of a Color Profile still was not known.

## Result

A still's job key is the capture setting **`mode_color_tone`** (capture snapshot `+0x703f`, settings key `0x9481`).
**Color Profile 1–3 stills get key 11; Monochrome Profile 1–3 stills get key 12.** Natural is 2, as OMKit uses.
The profile number is not in the key.

## Evidence

1. **The key is built from the request record.** The job creator `0x60389587` copies 8 words of the record and writes
   `h+11308 = P+8 << 24 | P+9 << 16 | u16 P+10` (`0x603896bf..0x603896dd`). The record builder `0x6041e8dc` calls
   `0x604237fc`. That function calls `0x6037f16a`, which sets `P+8 = P+9 = 0` and the u16 to `mode_color_tone` when it
   is below 100 and none of the special drive cases applies. At 100 and above (Art Filters) it sets `P+8 = 1`. That is
   where the `0x0101xxxx` Art keys come from.
2. **The field's name.** `0x61653884` dumps the capture snapshot under the heading "TPC RAW PARAM->exifparam", with
   `+0x703f` named `mode_color_tone`, `+0x7320` `mode_art_effect_type`, and `+0x7040`/`+0x7041` `mode_mono_filter`/
   `mode_mono_color`. The camera fills `+0x703f` from settings key `0x9481` (`0x614d06ee` at `0x614d087a`).
3. **11 is the Color Profile.** The record builder `0x6042b6f2` copies, for `mode_color_tone == 11` only, twelve
   halfwords from `+0x7044` into the request (`0x6042c37f..0x6042c3a7`). These are the 12 hue sectors of Color
   Profile Control. For `== 12` it reads `mode_mono_color` instead (`0x6042c3b1..0x6042c3bd`). `0x614d2eb2` reads
   settings key `0xf6b1` for 11 and `0xf731` for 12 into `+0x705d`.
4. **12 is every Monochrome Profile.** In the planner `0x6038d263`, key 12 has a dedicated list (table `0x60564fa0`,
   entry 1, `0x6038db19`; OMKit's mask route uses it). No key 13 or 14 has a list, so all three Monochrome Profiles must
   share key 12. In the same way, Color Profiles fall through to the plain colour planner, like Natural.
5. **Corroboration.** The per-mode settings table `0x604718f8` covers tones 1–10 only, so 11 and 12 are the two profile
   modes added later. `0x60426a35` treats 11 and 12 alike. The OM-3 project (E147) records COLOR = 11 and MONO = 12 for
   the same field.

## What it means for bloom and halation on Color Profiles

OMKit's optics step rides the grain driver's "mask route". W (`0x6038a531`) swaps the job's key to 12 for the time of
the planner, so the still gets the monochrome list (mask development 0x900, development 0x901). The step goes before
the pass to the outputs, and the key is put back afterwards. The colour builder and the ISP colour service
(`ispdrv.c`: every development job) then see the job's own key again. For a Color Profile the same mechanism would run
with `t->key = 11`. `install()` accepts any key below 12. `drv_isp_grain_mask` takes the key as a parameter.

It is not built, because the route is tied to the film look:

- The grain hooks install only when the look owner loads grain tiles (`core/grain.c`, `ngrn`). Caduceus cards have no
  film look.
- `tex_job` needs `drv_look_active()`, and the strengths come from the look owner (`look_optics_now`).
- The layer's white point is computed from the look preset's tables.
- The stills switch the allocator to its large mode while the look's grain or optics is on.
- Upstream reached a working layer only after a long bisection of camera resets (`opticsdrv.c` header, core
  1.33–1.39).

A Color Profile route therefore needs a core change: hooks installed without tiles, a profile scope (Color Profile n
selected and its owner's strengths not 0), a per-profile strength API for CADCOLOR, and a white of 255. It also needs
the camera bisection repeated for key 11. Two questions only the camera can answer:

- Does a Color Profile still developed through the monochrome list keep its own colour? The OM-3 found that a key
  changed to 12 for the whole job dropped colour settings. Here the key is changed only during planning.
- Does the mask development stage change Color Profile tone, as ispdrv handles for key 2?
