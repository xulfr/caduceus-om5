# Camera base modes for Colour Profiles (R5-25 route a), 2026-12-12

Owner, round 22: "allow users to change their base profile from Nat to vivid etc as well as blending colour
profiles". The owner chose route (a): use the camera's own tables for Vivid, Muted and Portrait on a Colour Profile.

Static analysis only (Ghidra, OM-5 Mark II firmware 1.1). Nothing here is camera-tested. No table contents are
copied here or shipped on the card. The core asks the firmware's own functions at run time, so the tables stay in the
camera.

## 1. How the camera picks a picture mode's colour

Each development job has a job block B, the same block ispdrv.c already reads (B+1808 log, B+1809 HLG). Its mode
code is `u8 B+8 << 24 | u8 B+9 << 16 | u16 B+10`. The picture modes are 1 Vivid, 2 Natural, 3 Muted, 4 Portrait,
5 Monotone, 8 e-Portrait and 10 Underwater. 2000..2003 are Color Creator's and the Colour Profiles' codes. Art
filters are 0x0101xxxx and 0x0200xxxx. Three choices depend on the mode code:

| Part | Function | Reads | Result |
|---|---|---|---|
| Tone on Y | `0x603e7f72` (`a0` B, `a1` flag out, returns `a0`), called by e148 at `0x603e85e4` | mode, contrast B+1796, gradation B+1797, stage B+12, B+16/28/48 (through `0x603ed1a8`), B+1808..1809, B+1838 | a 256 x u16 ROM tone table |
| Cb/Cr gains | `0x603e6f79` (`a0` B, `a1` Cb out, `d0` Cr out), called at `0x603e73d3` | mode, saturation B+1798, B+1808..1809, B+12 | two u16 gains, 256 = 1x |
| Sector tables | `0x603e7452` (jump table `0x60575fa0`, 52-byte descriptors from `0x605748fc`, sRGB/Adobe by B+1800) | mode | the sector records and their weight tables |

Both the tone and gain functions are pure: they read only B and ROM. Calls are `call ...,[d2,d3,a2,a3],24` and
the functions return with `ret`/`retf` of the same mask and frame. Each mode reaches a short handler through a
(code, address) hash table: `0x605761c8` for the tone and `0x60575ca0` for the gains. The handler sets a class
number (Vivid 0, Natural 1, Muted 2, Portrait and e-Portrait 3, Monotone 4, Underwater 5). The class then indexes
a byte table of offsets.

What that gives, for the colour modes at the same contrast and saturation:

- **Vivid**: Natural's tone family, Natural's sector tables, and a gain one step higher on the 11-step saturation
  ladder (class offset +1).
- **Muted**: contrast one step lower (offset -1) and its own sector tables. The gain is the same as Natural's.
- **Portrait / e-Portrait**: their own tone family (five tables by contrast), Natural's sector tables, and the same
  gain.
- **Underwater**: one tone table, its own sector descriptor and gain offset +2. Not offered.
- **Colour Profiles (2001..2003)**: the gain uses Natural's ladder with no offset. The tone is chosen without the
  contrast step. Color Creator (2000) gets a +1 gain offset.

So Vivid differs from Natural only in saturation, Portrait in tone, and Muted in contrast and hues. Only Muted's
hues need the sector tables.

## 2. The core: API 45 `isp_mode_base` (patch 0055)

- The ISP writer keeps the mode fields of each development job's block: B+0..51 and B+1792..1839, live and stills
  apart. It also keeps the camera's own Cb/Cr (S+124, S+126), but not values equal to the ones the override
  published.
- `isp_mode_base(m, kind, mode, tone, gains, code)` runs on the core task. It rebuilds a zeroed block from those
  fields, clears the stage and B+1838 (passes that take no tone), and sets the mode code. It then calls both firmware
  functions through two new thunks (`drv_fw_mode_tone`, `drv_fw_mode_k`). It returns the mode's tone, the mode's
  gains and the camera's own gains. *code gives the job's own mode code (logged by CADCOLOR).
- Results: 0; -1 bad arguments; -2 no job seen yet; -3..-5 as `isp_override`; -6 the job's mode is not a picture mode
  or profile (only 1..11 and 2000..2003 are called, so no art-filter handler is ever run from here).

## 3. CADCOLOR 0.28

- Recipe fields `RX_BASE`, `RX_BASE2`, `RX_BASE_MIX` (format v2 fields 17..19). The archive is self-describing.
  CUSTOM.DAT/CURRENT.DAT go to version 4 and still read 1..3. Profile Studio gets `base`, `base2`, `baseMix`.
- Base page: **Camera base** (four chips) and **Mix in** (a pair: the mode, then its share; a mode chosen with no
  share gives 30 %).
- Publishing:
  - tone = the camera's own tone (API 37, with its Highlight & Shadow) + the blended (T_base - T_Natural) at the
    job's contrast, then the recipe's curve over that;
  - Cb/Cr = the camera's own gains x the blended k_base / k_Natural.
- Blending two recipes blends their bases. Each recipe gives each mode a share. The blend keeps the two largest
  shares (`mix_base`, the same rule in `mix.mjs`, shared vectors).

## 4. Open

- Muted's own hues (sector tables): lay its sector records over the profile with the sectors part, read at run time
  the same way. Not started.
- Contrast for Colour Profiles: the tone for 2001..2003 is chosen without B+1796. If the camera's Colour Profile
  contrast is applied elsewhere, the delta is taken at contrast 0. The log line (`camera base: the camera's mode N`)
  and a still per base will show this.
- The camera check is in docs/CAMERA-DAY-CHECKLIST.md section H.
