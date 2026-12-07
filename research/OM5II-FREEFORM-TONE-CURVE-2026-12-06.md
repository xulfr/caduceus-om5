# OM-5 Mark II 1.1 (E148): a freeform tone curve on OMKit (research, 2026-12-06)

Question (roadmap: "A freeform tone curve: needs a writable tone table in the image path (not confirmed)"): can a
module give a Color Profile an arbitrary tone curve today, what does CADCOLOR do now, and what would an editor need?
Nothing here is built or tested. Evidence labels: **code** (OMKit tree at `f0e2c0b`, API 35, read-only; Caduceus
`omkit/modules/cadcolor`), **OMKit docs** (OMKit's `docs/platform/om5m2`, with the basis OMKit gives: firmware code,
or measured on the camera by the OMKit project; not this project's camera tests), **inference**.

## Answer in short

**Feasible now, module-only.** The writable tone table exists: the ISP service (API 13, `isp_override`) takes an ISPB
block whose part `OMK_ISPB_P_TONE` replaces the camera's tone on Y in every eligible development job. CADCOLOR owns
that service for the Color Profiles and publishes one block per active profile, so a per-profile curve is one more
part in the block it already builds. No core change is needed for a curve that **replaces** the camera's tone. A
curve **over** the camera's tone (keeping the profile's Contrast and Highlight / Midtone / Shadow) needs the camera's
built tone, which no API returns today: a small core addition, the twin of API 23.

Since 2026-12-06 CADCOLOR's default home is the stock Color Creator (`home = cc`): its tables then follow
`pm_mode()` and apply while Color Creator is the picture mode. The tone part works the same there: Color Creator's
jobs are development jobs of a picture mode, eligible as above (code `< 100`).

## 1. The tone table (code, OMKit docs)

| Fact | Where | Basis |
|---|---|---|
| ISPB `+2` bit 2 `OMK_ISPB_P_TONE`; table `u16[256]` at `OMK_ISPB_TONE` = 1568, values 0..1023 | `src/sdk/include/omk_ispb.h`, `docs/formats/isp.md` section 5 | code |
| Node i sits at Y = i/256 (the top 8 bits of 10-bit Y); above node 255 the last segment continues. There is no 1024-entry form | `color-pipeline.md` 3.4 | OMKit docs: measured on the camera (i/256 against i/255: under 0.3 L* against 4.8) |
| Acts only on Y; chroma and hue unchanged | `color-pipeline.md` 3.4 | OMKit docs: measured on the camera |
| `drv_isp_set` copies the 256 values into a ring of 4 tables (`TONE_RING`); the writer hook `0x6037c519` puts the pointer at S+2608 and clears S+4 bit `0x100` (tone off) | `src/platform/om5m2/fw1100/ispdrv.c` | code |
| A tone change is the **fast** class: at most every 40 ms (`FAST_MIN_US`), no reload, "at once in live view"; gamma and sector weights are the slow class (1 s) | `ispdrv.c`, `omk_api.h` API 13 | code |
| Which jobs: development jobs of a picture mode (`code < 100`: Natural 2, Color Profile 11, Monochrome Profile 12), not log, not HLG, in the scope (`isp_scope`: live view and / or stills) | `ispdrv.c` `eligible()` | code |
| What the override loses: while a block replaces the tone, the picture mode's contrast, gradation, Highlight & Shadow and the ISO remap of the tone have no effect (the firmware builds the tone from mode, contrast and gradation, remaps it by ISO and applies the H&S spline to a copy in S) | `color-pipeline.md` 3.4, 3.6 | OMKit docs: firmware code, emulator |

"Per job" is not available and not needed: the block applies to every eligible job until the owner publishes
another; CADCOLOR republishes when the active profile changes (`target()` / `publish()` on a 250 ms step).

## 2. What CADCOLOR does today (code)

- `publish()` builds one block for the active Color Profile from three parts: sector shifts (API 22, Hue and
  Lightness), the matrix (Color Mix), and **the gamma part** (`OMK_ISPB_P_GAMMA`) for the tints, Tone Balance, Blacks
  and Whites. It never sets `P_TONE`.
- The gamma part is `col_put_gamma()` (`colmap.c`): the camera's own gamma (API 23, `isp_camera_gamma`, 3 x 256,
  0..4095) plus `col_tone_deltas()`, deltas by output level. Until the camera has built a frame the camera gamma is
  unknown and the part is left out (the emulator never builds one). Slow class: one change a second.
- The profile's own Contrast and Highlights / Midtones / Shadows stay the camera's: looks write them into the
  profile cells (976 + 3k) with `prof_write` (API 25); the camera's tone builder then makes the tone.

So today's Blacks / Whites are a curve on R, G and B **before** the camera's tone, not a tone curve on Y.

## 3. Three ways to a freeform curve

| Way | Domain | Change rate | Keeps the profile's Contrast, H / M / S | Needs |
|---|---|---|---|---|
| A. `P_TONE` replaces the tone | Y after gamma | 40 ms, live view at once | no: the module must fold them into its curve, or hide them | nothing new (module) |
| B. `P_TONE` = curve composed over the camera's tone | Y | 40 ms | yes | core: the camera's tone of the last job (below) |
| C. curve on the gamma part, as Blacks / Whites | R, G, B before the tone | 1 s | yes, but the user's curve is then bent again by the camera's tone; per-channel curves also move saturation | nothing new (module) |

A is the honest "freeform" curve: what is drawn is what Y gets. B is the same with the camera's tone as the
starting curve. C is what exists and suits small corrections, not a drawn curve.

**The core addition for B** (inference from the code): `drv_isp_writer` already copies the camera's gamma pointers
of every development job into `camg[]` before applying the override (API 23), and the debug census records S+2608
of still jobs. An `isp_camera_tone(m, kind, u16 *tone, u32 *id)` would copy S+2608 the same way, skipping the ring's
and the grain mask's own tables (`is_mask`) and returning the linear tone when S+4 bit `0x100` is set. About 40 lines
in `ispdrv.c` / `isp.c` and an API slot; one more patch in `omkit/patches/`.

## 4. The editor

- **UI.** The Color Profile column is the firmware's five items (OMKit `pictprof.c` `drv_color_column`); its tone
  item (5375) is the camera's three-point H / M / S editor. OMKit's own drawn tone editor (`OMK_EDIT_TONE`, API 16
  `look_edits`) serves only the film look's owner. A freeform editor for a Color Profile would be a **visit** (API
  27..30): begun from CADCOLOR's `OMK_EV_PM_KEY` handler (for example INFO on the tone item), drawn with `ui_draw`
  (a CANI drawing, 256 x 256 or the whole screen), keys and dials from the same handler, ended by core on MENU,
  half-press or timeout.
- **Model.** N control points (5..9) per profile on a 0..255 grid, a monotone cubic through them, sampled to the
  256 nodes and scaled to 0..1023; store them in CADCOLOR's module store (as its looks) and in `OMKIT.INI`
  (`cpN_curve`) for tests.
- **Publishing.** Every edit: rebuild the block with `P_TONE` (fast class); the next live view frame shows it when
  the scope includes live view.

## What it would take

1. CADCOLOR: `cpN_curve` points, `col_put_tone()` (points to 256 nodes), `P_TONE` in `publish()`, host tests for the
   sampling (monotone, ends, clamping) and for the block (`omk_ispb_white` stays meaningful only with gamma + tone).
2. A decision for way A: fold Contrast and H / M / S into the curve, or hide them while a curve is set.
3. Optional core patch for way B (`isp_camera_tone`), as patch 0003 did for the gamma.
4. The editor visit (drawing, keys), then OM-Emu checks of the visit and the block (accepted, published at 40 ms).
5. Camera: a stepped curve on a grey ramp, as OMKit's i/256 test, on a Color Profile still and in live view.

## Not established

- That the key-11 tone the camera builds (the one a curve replaces) is built from the profile's H / M / S through the
  same builder as Natural's: the OMKit docs describe the builder generally; key 11 was not traced here.
- Any camera result of `P_TONE` on a Color Profile: OMKit's measurements are on film looks over Natural (key 2).
- Live view with a steep curve: OMKit keeps its looks stills-only by default because "a stepped test curve there
  broke the autofocus" (`ispdrv.c` comment). CADCOLOR's default scope is both.
- The tone at high ISO: the camera remaps its tone by ISO (a RAM table at ISO 6400); a replaced tone is not remapped.
