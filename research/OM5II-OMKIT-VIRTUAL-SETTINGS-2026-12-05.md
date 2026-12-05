# Roadmap phase 8: ND32 / 64 and Sharpness −5..+2 without a flashed schema (research, 2026-12-05)

Question: under settings model A nothing outside a stock setting's range may be stored (the camera without OMKit
must read every stored value as stock). The legacy line put ND32 / 64 and Sharpness −5..+2 into the flashed schema.
Can they come back as virtual settings on OMKit? Nothing here is built or tested. Evidence labels: **code** (OMKit
source at the pin, Caduceus source), **static** (firmware read; the legacy edit scripts assert the stock bytes),
**emu (legacy)**, **camera (legacy)** (the owner's reports on legacy releases), **inference**.

## Answer in short

Yes in principle, both with one mechanism that OMKit already uses for its virtual picture modes: the stored value
stays in the stock range, the UI is shown the virtual value, and the consumer gets the virtual value in RAM. Each
feature needs three pieces: a RAM edit of a setting descriptor (so the UI offers the extra values), a fix in OMKit's
UI read / write wrappers (store the nearest stock value, remember the real one), and a substitution where the
consumer reads it. One static question per feature decides the substitution point (sections 2.3, 3.3).

## 1. The pattern, from OMKit's profiles (code)

| Piece | Profiles today (`pictprof.c`) | Generalised |
|---|---|---|
| Extra choices in the UI | the picture mode lists in RAM (`LISTS`, section 7 data) get six entries; the availability handler of 111 lets 54..59 through | the setting's descriptor in RAM points at a longer allowed list (the legacy edits, as data) |
| Store | `drv_ui_write_fix`: a choice of 54..59 stores Natural; the profile is kept in RAM | an extended value stores the stock value next to it; the extended one is kept in RAM and in a module store |
| Show | `drv_ui_read_fix`: 111 reads 54..59 while Natural is really stored | the setting reads the extended value while the stored one is still the stand-in |
| Use | the shooting hook writes the profile fields into S | the consumer's read is substituted (below) |
| Lost | a stored value changed without OMKit (reset, custom mode, remote) drops the profile | the same: a stored value other than the stand-in drops the virtual value |

The descriptor addresses lie in `0x60000200..0x60cbe7ff`, where OMKit already writes its method and availability
tables through the uncached alias (code: `GUARD_LO`, `UI_VT`, `AVAIL_SLOT`), so the RAM edits use the existing path.

## 2. Live ND32 / ND64 (setting 1710)

1. **UI.** The legacy edit points descriptor `0x6051485c` at an existing byte run 01..06 (`0x6050c3d3`) and sets
   its count to 6 (static: `firmware/om5ii/nd64.py` asserts the stock descriptor `(1710, 0x80, 0x6050d499, 0, 4, 1)`).
   The Color Profile button's ND items (setting 2228, `cp_nd.py`) are the same kind of edit.
2. **Store.** ND32 and ND64 store ND16 (4).
3. **Use.** The step selector `0x6023c850..0x6023c874` handles steps 1..4 and sends 5..255 to its error path (static,
   `nd64.py`); the frame count (`1 << step` at `0x6023ca83`) and the Tv / frame tables already cover 5 and 6 (static:
   byte-identical to E147's). So the consumer substitution is a hook at the selector's entry: step 4 with a virtual
   ND32 / 64 active becomes 5 / 6, through the legacy replacement selector (a bounded addition, checked by `nd64.py`
   against E147's values on 768 cases). The open static question: whether every reader of 1710 that matters (the
   exposure preview, the frame count shown, EXIF) goes through the selector, or reads the stored 4 directly and
   would show ND16.
4. **Evidence of the shots themselves:** camera (legacy): the owner's v0.1.0-alpha8 report says Live ND32 / 64 work
   ([archived handover](../docs/archive/HANDOVER.md), with the report's own limits). That was the flashed schema and
   the same selector replacement; Live ND does not run in OM-Emu.

### 2.5 Finding (2026-12-05, static): one substitution point is not enough

The selector `0x6023c850` turns the step (byte `(53,sp)`) into stops for the exposure; the frame count uses the step on
its own (`1 << step` at `0x6023ca83`). The legacy line stored 5 / 6, so both saw it. With the stand-in ND16 stored and
only the selector substituted, the camera would expose for 5 / 6 stops while averaging 16 frames: wrong pictures. A
virtual ND32 / 64 therefore needs the step substituted where both read it (the source of `(53,sp)` and of the frame
count's step, ideally one read of setting 1710), plus a way to choose it (an INI switch "ND16 means ND64" is the
smallest; native menu entries need the descriptor edit and UI read / write fixes of section 1). Not built: several
hours of static work, and the result is camera-only (Live ND does not run in OM-Emu).

### 2.6 Built (2026-12-05): patch 0011, API 31, `CADND`

Both readers fill their block with `0x6023b5f5`, which calls the property reader in the word `0x626ffa0c`
(`0x6023dabe`, registered by `0x6023cafd`; still 0 in OM-Emu). Property 7745 gives block +28 (Live ND on, 1) and +29
(the step): `0x6023c7c1` reads them at `(52,sp)` / `(53,sp)` (the selector), `0x6023ca4c` the same (the frame count).
So one substitution serves both: the core task swaps the word for `drv_prop_tramp` (the firmware's reader, then step
4 -> 5 / 6 while a module asked) once the firmware has registered it. The selector gets a run-time `drv_code_jump` to
`drv_nd_sel` (steps 1..6 by nd64.py's bounded addition, back to the stock store `0x6023c875`; other steps to its error
path), the same values for 1..4. No flashed change; the camera's screens show ND16. Choice: `[CADND] nd16 = 16 | 32 |
64`. OM-Emu: the selector's jmp in place. Open, camera-only: the shots; whether EXIF or the screens' shutter display
read the step elsewhere (they would say ND16).

## 3. Sharpness −5..+2 on Color Profiles (cells 904..906)

1. **UI.** The legacy flashed list `sharp_values` (−5..+2, 8 hwords) replaced the stock list `0x6050ccf4` (−2..+2)
   in the descriptors of 904..906 (code: `firmware/om5ii/base.s`). In RAM: the list in OMKit's arena, the three
   descriptors pointed at it. The slider's style and label lookups (`0x60e4b02c`, `0x60e4b09d`) choose a 5-step
   table by item and needed the legacy `sharp_sty` / `sharp_lbl` hooks for 8 steps (code: `hsl.s`).
2. **Store.** −3..−5 store −2.
3. **Use.** Two candidate points, one to settle statically first:
   - OMKit's shooting hook already writes `S_SHARP` (S+28694, u16) from the profile's cell (code). If S+28694 is what
     the stills detail block gets, the substitution is one line in the profile block (`b.sharp`).
   - The legacy plan wraps the capture read of key `0x8119` (`0x6034138d`), which gives the profile's own value as
     effective setting 7 (emu (legacy), `base.s` header).

   Which of the two feeds `B+1795` and the detail gain (`FUN_603e39a6`: index = sharpness + 5 clamped to 0..10, −5
   gives gain 0, off; static, [trace](OM5II-SHARPNESS-COLORMIX-TRACE-2026-11-28.md)) is not established: Ghidra has
   no function at `0x6034138d`, and the key reader's source (`d1 = d3`) is not traced.
4. **Live view** keeps the stand-in (−2), as the OM-3's Sharp did (inference: acceptable; the effect is on stills).

### 3.5 Settled and built (2026-12-05)

**Static (Ghidra, cache g0001):** `0x6041eaae` (OMKit: "copy S -> D before recording") writes D+5522 = (s8) S+28694 and
D+5523 = S+28700 (contrast) for every recording job it builds; D+5522 is the field the capture read at `0x6034138d`
also fills (key `0x8119`) and that `0x6038accb` turns into B+1795. OMKit's shooting hook already writes S+28694 and
S+28700 for its virtual profiles, and their contrast reaches pictures (camera, OMKit; our camera test 1's looks), so the
S path is the one a still uses after the key read. The other readers of S+28694 are the maker note (`0x602c9f02`) and
a debug dump (`0x61653303`, "exifparam ... mode_shp"). OM-Emu cannot confirm the order: it stands in for the still
pipeline (no development job), so this stays static plus OMKit's camera evidence.

**Built:** patch 0009 (API 29, `prof_sharp`): a colour profile's stills sharpness -5..-3 while its stored Sharpness is
the stand-in -2; the profile block's `sharp_still` goes into S+28694; live view keeps -2. CADCOLOR 0.3's editor has a
Sharpness page -5..+2 (writes the stored value during OK, -2 for anything below). The UI is the shelf's editor, not the
native slider, so the descriptor and slider edits of 3.1 are not needed. **Camera:** a still at -5 should show no
detail enhancement (index 0, gain 0); -3 / -4 weaker than -2.

## 4. What it would take in OMKit

A core service, "virtual values" (API n): a module declares, for one setting id, the extra values, the stand-in and
a substitution kind (the profile block's sharpness, or the ND selector). Core owns the RAM descriptor edit and the
UI read / write fixes; the module owns persistence (its store) and the decision whether the feature is on. Each
substitution kind is one driver hook, so the service is a patch of moderate size, plus its host tests. Not started:
the two static questions (2.3, 3.3) come first, and neither feature is on the owner's near list.

## 5. Not covered

C1–C4 recall of profiles (the custom-mode recall event of the spike, §5) and the original OM-5 track.
