# Gap G1: writing a Color Profile's values on OMKit (roadmap phases 3, 5, 6; built in OM-Emu: patches 0005, 0006)

Draft, 2026-12-05. G1 is the "profile value write" gap of
[the shelf services draft](OM5II-OMKIT-SHELF-SERVICES-2026-12-05.md): applying a look (or the shelf's recipe) to a Color
Profile, and per-profile white balance, both need values written into the camera's settings. Built since: the write
on OK / INFO (patch 0005, CADCOLOR's looks) and the per-profile white balance (patch 0006, CADWB), in OM-Emu and host
tests only; nothing here is camera-tested. Evidence labels as in the spike: **code**, **static**, **camera (legacy)** (the owner's reports on legacy
releases), **camera (OMKit)**, **inference**.

## 1. What has to be written

Under settings model A the profile's values are the camera's own cells (OMKit decision R3, `pictprof.c`, code): the
native editor column edits them and CREATPRF copies them into the shooting parameters. A look record
([OM5F](../docs/FORMATS.md)) maps onto the same cells the legacy look writer used:

| Look field | Cells, Color Profile k = 0..2 |
|---|---|
| Saturation, 12 colours | 928 + 12k + i |
| Contrast, Sharpness, Shading | 908 + k, 904 + k, 912 + k |
| Highlights, Midtones, Shadows | 976 + 3k .. 978 + 3k |
| WB shift A/B, G/M | the current WB mode's shift settings (legacy `wb.s`) |
| Hue, Lightness, tints, Black / White, mix | none: CADCOLOR's own values (module memory, ISP service) |

So G1 is about the first four rows. The rest needs no write: CADCOLOR changes its own values and republishes.

## 2. What the evidence says

- **OMKit never writes a setting from its own code** (code, `pictprof.c` header: "nothing is written to settings
  except Natural by the firmware"). Every setting change in OMKit is a firmware UI write whose value OMKit changes on
  the way (`drv_ui_write_fix`) or swallows (`drv_ui_swallow`), in the task that made it. G1 would be the first.
- **Writes at power-on hung the OM-3 Caduceus**, from the HLS_EVENT task and from a worker task, sporadically
  (caduceus-om3 `research/NOTES.md` dr3–dr7, as summarised in
  [the background-arm note](OM5II-BACKGROUND-ARM-2026-11-27.md)). The OM-5 legacy line therefore wrote settings only
  as part of a user action.
- **The legacy look writer** wrote the cells above through the stock UI writer `0x60855cdc` from the UI task, on the
  user's look step (static; [alpha5 audit](OM5II-ALPHA5-AUDIT-2026-11-15.md)). The legacy releases the owner reports
  working (v0.2.0-alpha1, v0.3.0-dev9..11) contain that writer (camera (legacy)); whether each report exercised a look
  apply is not recorded.
- **OMKit already wraps the UI settings object's setter** (`+0`, `0x608efc53`, the one the native editor and the Hold
  OK resets use; [look defaults](OM5II-LOOK-DEFAULTS-2026-11-27.md)) with `_drv_ui_write` in `thunks.s`, and keeps the
  original as `orig_ui_write` (code).

## 3. Proposal: a published bank, applied in the user's own write

Same shape as the ISP service: a module publishes data to core; the driver applies it in the firmware's task.

1. **Service and owner.** A new one-owner service, "profile values" (`pval_scope` from `module_init`, as `isp_scope`).
   The owner need not be the profile owner (CREATPRF keeps the profile service; a Caduceus looks or shelf module takes
   this one).
2. **Data.** `pval_publish(m, block, size)`: up to 16 recipes, each a list of (cell, value) pairs. Core checks every
   cell against a fixed list (the Color Profile cells of section 1; WB later, see 5) and every value against the
   cell's stock range, then copies the block into the shared arena (uncached, as `pictprof.c` keeps its shared state).
   Nothing is written yet.
3. **Apply.** `pval_apply(m, recipe, profile)` only marks a request. The driver performs it **inside the next UI
   write**, in `_drv_ui_write` after the original setter returned: on CPU 0, with a re-entry guard, each pair through
   `orig_ui_write` (the original setter, so OMKit's own fixes do not see the writes), then `drv_ui_after_write` as
   today. This keeps the legacy rule (settings change only within a user action, in the task the firmware's own
   editor uses) and adds no hook site.
4. **When the user acts.** A request made from the core task waits for the user's next action. Where the apply is the
   user's own commit, the request is marked **before** it (the module marks "apply recipe r on OK" when its
   highlight changes) and the commit performs it:
   - the shelf's OK is a key the shelf takes through the picture mode key event (G2, patch 0004, built): the
     firmware never sees it, so there is no UI write to ride on. The driver performs the marked recipe in the key
     event itself, after the REPLACE handler took OK: the same GUI task and CPU 0 as the UI write, during the user's
     press (a second trigger point, same rules);
   - the film look service's commit is a UI write: performed there, as in 3.
   A request with no following user action is not performed (inference: acceptable, and the safe default).
5. **Per-profile white balance** (phase 5; **built 2026-12-05 as patch 0006 and CADWB, OM-Emu and host only**). The
   111 write that changes the profile is noted in `drv_ui_write_fix` (GUI task, CPU 0) and dispatched as
   `OMK_EV_PROF_CHANGE` from `drv_ui_after_write`, after the firmware's setter returned and the picture mode was
   rebuilt: the place legacy `wb.s` wrote its WB recall (after the stock 111 commit, through `0x60855cdc`, a0 1;
   static). During it `prof_write` takes the WB mode 1578, Kelvin 1632 and shifts 1580..1605 with the stock
   descriptors' values (13 modes; 56 Kelvin steps 2000..14000; -7..7), and `prof_read` reads them through the getter
   `0x602d000d` (the raw reader gives 0 for the shifts; the legacy WB note). The shift of WB mode m is at 1580 + k /
   1593 + k, k the place of m in the firmware's table `0x6123536c` (static). CADWB keeps one record per Color and
   Monochrome Profile and one for the rest. OM-Emu: stepping onto Color Profile 1 wrote its INI white balance (mode 9
   shifts -3 / +2 read back), stepping back to a stock mode put Auto / 5400 K back. Camera (OMKit, owner 2026-12-05): the JPEG
   follows ([first camera test](OM5II-OMKIT-CAMERA-1-2026-12-05.md)).
6. **Return to stock.** The written values are ordinary stock values in stock cells: the camera without OMKit reads
   them as a Color Profile the user edited. Nothing outside the cells' ranges can be written (core's checks).

## 4. Alternatives considered

| Route | For | Against |
|---|---|---|
| **A. Bank applied in the user's write (above)** | the native editor shows the applied values; persistence is the camera's own; legacy-like | first OMKit setting write; needs G2 (or the look service's commit) to have a commit to ride on |
| B. Values in memory only: core substitutes a module's values for the cells in the shooting block (`drv_prof_prepare`) | no setting write at all | the native editor shows the cells, not what is shot; the module must store the values itself (OMKit stores) |
| C. Looks through OMKit's film look service and ISP sector records, no profile cells | camera-tested OMKit path, no write | a look then is not a Color Profile: Natural plus CADCOLOR's tables; the camera's Colour Profile builder is not used; conflicts with the shelf's "apply into the slot" |
| D. Write from the core task through `0x60855cdc` | simple | the OM-3 hangs; not in any task the firmware's editor uses |

Recommendation (inference): A, now that G2 exists (patch 0004, emulator only), since without a commit to ride on it cannot
apply anything. B is a fallback if a write inside the UI write proves unsafe on the camera.

## 5. Tests it would need

- Host: block checks (cell list, ranges, size), the request state machine (marked, performed once, cleared on a
  module's stop).
- OM-Emu: the UI write path should run in the emulator (the Picture Mode screen opens there; that its navigation
  writes 111 or 2148 is inference, to check first), so a test module that publishes a recipe and marks it in `module_init` can show the cells changed after a navigation
  write, read back with `drv_setting_read`.
- Camera: the apply on OK, a power cycle keeping the values, the camera without OMKit showing them as an edited
  profile.

## 6. Open questions

1. Codex's needs list (N6): which fields "apply" must change, and whether the look's name must survive a power-off
   (legacy kept it in otherwise unused cells 916–919, 924–927, 972–975; under model A that would be a further write).
2. Whether the stock setter accepts a burst of 20 writes inside one UI write without redrawing per write (static, or
   emulator timing).
3. WB per profile: built (3.5); camera-tested by the owner (JPEG).
4. The WB mode numbers' names (1578: 0 is Auto; the others not mapped), for a readable INI and the shelf.
