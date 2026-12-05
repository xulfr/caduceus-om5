# Caduceus's colour engine on OMKit's ISP service (roadmap phase 4, 2026-12-05)

Question from the spike (§3, §10): can OMKit's ISP colour block (`ISPB`, API 13) carry Caduceus's Hue / Lightness, Black /
White, split toning and colour mix, or does each need a new image-path event in OMKit's driver? Settings model A
(owner, 2026-12-05): the camera stores Natural; CREATPRF (or a Caduceus module) substitutes the Colour Profile and its
12 saturations into the shooting parameters, so the camera's own Colour Profile builder runs.

Evidence labels as in the spike: **code** (source read), **static** (firmware read), **camera (OMKit)** (OMKit's
measurements, reported in its `docs/platform/om5m2/color-pipeline.md`), **inference**. Nothing here is camera-tested.

## Answer in short

Every legacy colour hook writes a field that OMKit's ISP writer hook already owns, in the same structure S, at the
same point or later. No new image-path hook is needed. One gap: OMKit's block can replace the sector records only
whole (windows, weights, everything), while Caduceus changes two fields of the camera's own records. That gap is
patch 0002 (below). Gamma-based features (Black / White, split toning) need the camera's own gamma as a base, which
modules cannot read today; that is a small read service (patch 0003, planned).

## 1. What the legacy hooks write

| Legacy hook (`firmware/om5ii`) | Site | Writes | OMKit part that writes the same field |
|---|---|---|---|
| `builder_hook` → `apply_values` (`hsl.s`) | after the colour builder `0x603e7eb0` | S+688+24r+18 (hue shift) and +22 (luma addition) of all 12 records, from the profile's packed H/L cells | `P_SECTORS` writes S+688..975 whole |
| `mix_hook` → `mix_apply` (`hsl.s`, card `mix.s`) | after the matrix build `0x603e8ff3` | S+80 = rows-to-128(M × S+80 >> 8) | `P_MATRIX`: S+80 = F × S+80, rows to 128 (identical arithmetic, Q7) |
| `st_hook` → `st_tint` (`hsl.s`, `wb.s`) | R/G/B curve setter `0x603e6974` | per-channel deltas on the camera's gamma (split toning) | `P_GAMMA`: the three gamma pointers |
| `gs_hook` (`hsl.s`) | gamma stage cache `0x603e6a3b` | forces a gamma rebuild when Black / White or the tints change | the slow class's generation and reload bits |
| `refresh_hook` cases 54..56 | picture-mode refresh | copies the profile's saturations, contrast, sharpness, tone H/M/L to the effective settings | CREATPRF's substitution (`TAKE_SITE`, `ALLOC_SITE`): code |

All four image hooks run in the same job, on the same CPU, before the colour register writer; OMKit's writer hook runs
at the writer's entry, after all of them (code: `ispdrv.c` `drv_isp_writer`; OMKit `color-pipeline.md` §2, §5.1). The
legacy `builder_hook` base is S: `(12,a2)` is the job context's S, and `+706 = 688 + 18` (code).

The record order is the builder's: S record r holds the user's colour `2·(r mod 6) + r/6` (legacy
`sector_of_record`, code, from the builder `0x603e7ca6`; static). Sectors 0..5 and 6..11 are OMKit's two banks
(camera (OMKit)), so neighbouring colours sit in different banks, as the stock Colour Profile intends.

## 2. Feature by feature

| Feature | Route on OMKit | New OMKit work | Basis |
|---|---|---|---|
| Saturation per colour | the camera's Colour Profile builder, from the substituted saturations (CREATPRF) | none | code |
| **Hue and Lightness per colour** | replace the hue shift and luma addition of the camera's records, as `apply_values` does; keep windows, weights, chroma additions and the mask the camera built | **patch 0002**: an ISPB part "sector shifts" (present bit 5) | code; units camera (OMKit): hue 32768 = 360°, luma 128 ≈ +0.12 Y |
| Colour mix (9 × s16, Q8) | `P_MATRIX`, F = M halved to Q7, rows to 128 | none | code |
| Black / White | the gamma (legacy: through the gamma stage) or the tone | needs the camera's gamma / tone as a base: **patch 0003** (planned) | code |
| Split toning (three tints) | `P_GAMMA`: the camera's gamma + the tint deltas, per channel | patch 0003 | code |
| Tone curve H / M / L | the camera's tone, from the substituted settings (CREATPRF) | none | code |
| Looks (`LOOKS.BIN`) | profile values (CREATPRF-style) plus the parts above | phase 3 | inference |

Precision and range against legacy: Caduceus's hue table spans ±7000 (±77°) and its lightness table ±300 (≈ ±0.29 Y).
OMKit measured hue shifts up to 100° and luma additions ±0.125 Y on the camera; ±300 is beyond the measured range but
within the s16 field (inference: the legacy values ran on the camera from alpha12 on, through the same fields).

## 3. Patch 0002: sector shifts

- **Block:** present bit 5 (`OMK_ISPB_P_SHIFTS`, 32). With it, the hue shift (+18) and luma addition (+22) of each of
  the 12 records in the block replace the camera's, in every eligible job; the camera's windows, chroma additions,
  weights and enable mask stay. With `P_SECTORS` also set, `P_SECTORS` wins (the records are the block's anyway).
- **Class:** fast (an edit every 40 ms at most) once published; the first block, or a change of the set of parts, is
  slow, as for every part.
- **Back to stock:** unchanged: a block without the part, or no block, makes the builder hook force a rebuild, so the
  camera's own shifts come back.
- **API:** 22 (`OMK_API_VERSION`), so a module can refuse an older core that would ignore the bit.
- Host-tested arithmetic in a platform header (as the screen timeout's `uitime.h`).

## 4. Module: CADCOLOR (first written as CADHSL)

- Takes the ISP service (scope live view and stills); CREATPRF keeps the profile service, from upstream, unchanged.
- Follows the active profile with `prof_get` on a short timer (only the profile owner gets change calls).
- Per Colour Profile, 12 hue and 12 lightness steps (-7..7) from its settings (`[CADCOLOR]` in `OMKIT.INI` for now;
  the shelf's editors later, roadmap phase 7); the legacy tables map steps to fields.
- Colour Profile active with any non-zero step: publishes a shifts-only block. Otherwise: the camera's own tables.
- The ISP service has one owner: CADCOLOR and FILMLOOK exclude each other (spike §6). Every colour part (Hue /
  Lightness, Color Mix, later Black / White and split toning) therefore lives in this one module.
- Color Mix (`cpN_mix`, 6 steps): the legacy Q8 matrix (every entry a multiple of 8) halved is exactly OMKit's Q7
  look matrix, rows summing to 128 (host test against `tests/colour_mix.py`).

## 5. What OM-Emu can and cannot show

OM-Emu does not run the colour chain (OMKit `color-pipeline.md` §5.6: "no hook calls" in the emulator), so the
emulator shows only that the module loads, takes the service and publishes. The arithmetic is host-tested. Colour on a
picture is camera-only.
