# OM-5 firmware development handover

## Current task and copy-paste prompt for Claude

```text
Continue xulfr/caduceus-om5 on main (or the branch the session names; merge it
from there). Pull first. Read AGENTS.md, then ROADMAP.md (the one roadmap) and
docs/BOOT-PRIORITY-PLAN.md. State at 2026-12-11: round 15 on the camera (no
crashes; R5-13's tool screen right; touch log read, research note). Since then
host only: CADCOLOR 0.19 (R5-14: one rule for the keys in a tool - rear dial
the tool, Up/Down the panel's parts incl. the view switch, the colour row and
each bar of a pair, Left/Right along rows else the rail, front dial the part);
core 0047/0048 (round 16/16b: touch over Studio hung the picture mode
screen under it - no crash, core ran on; 0048 holds touch back over a
whole-screen drawing by default, [core] touch = hold | pass).
Open, in order:
1. Round 18 camera check (docs/CAMERA-DAY-CHECKLIST.md): B the half-press
   crash (core 0049), A the keys, then the round 14 items (1-5) unconfirmed.
2. R5-7/R5-12 touch: from B's log, the GUI route for OMK_EV_TOUCH (a drawing
   shows only after a GUI-task repaint); studio_touch is ready.
3. R5-2 Studio crashes soon after power-on: test A/B on the debug card.
4. R4-12 restarts in the camera's own Art list: module-off test.
R4-14 OMKit 0.3.0: owner says stay on 0.2.0.
Card-only, no loader changes, no force-push, no PR. Build only when the owner
asks; run only the quick flow test plus renders. Report tests, hashes and what
needs the owner's camera.
```

**2026-12-15 (round 48 read; round 49 cards).** Log 4B1064CB: no effect showed. (1) Vignette, Pin Hole, White Edge:
"live view mask not taken (-3)" each time - the arena hands out the uncached alias (0xa...), `drv_grain_live_mask` took
only 0x6... and leaked each buffer; core 0076 takes either (and frees on refusal). The Live View mask has never run on
camera before. (2) ART effects: only 4 Live View jobs marked in 25 s - the Live View job is long-lived (made again at a
half-press), so most frames never see the flag; Star Light on that job made Live View jump ("yo-yo"). Core 0076:
`[grain] live_art` 0 off, 1 stills only (default), 2 stills and Live View (the round 48 route). CADCOLOR 0.55: the ART
notes say "stills only". (3) The freeze (app 5101 after a half-press with no effect, all marked jobs ended) matches
F1504CCD (round 33, no effects): open, checklist R 6. Live View ART effects need another route (open).

**2026-12-15 (round 48: all the ART effects, one at a time, owner).** Core 0075 (API 51, `omk_prof_fx.art`
OMK_ART_*): W marks the profile's photo Live View jobs (type 0x30, CPU 2) and stills (no grain on them) with the effect's
job flag (0x80 Soft Focus, 0x40 Star Light, 0x100/0x200 Blur, 0x800/0x1000 Shade, 0x8000 Frame), keeps key 11 and
returns 1: the ART planner's flag list (development 0x6038cbc4 + the effect's passes); G and H3 return 12 for them
(ART setup and cleanup). `lx_h` per-CPU table; full table: stock planner; stall (marked, none ended): route stopped;
`[grain] live_art = 0` off. CADCOLOR 0.54: RX_ART (RX_COUNT 48, CUSTOM.DAT v8, STUDIO_ADJ 106); Effects = one "Effect"
(WP_EFFECT, virtual: tiles) + Strength for Vignette/Pin Hole/White Edge. Blur's band: the camera's Diorama position.

**2026-12-14 (round 47: Pin Hole, White Edge, owner).** Owner: not after the ND; the ART effects instead. Core 0074 (API
50, `omk_prof_fx.pinhole/.white_edge`, read from API 50 modules only - `omk_mod.api`): Pin Hole multiplies into the Live
View gain mask (case 30, gndmask.h `pin_gain`); White Edge is a weight mask on case 13 (code 0x500; the blend's colour
0x8080ff, white; firmware's own: radial curves 0x6036eee7). With either, the profile's stills take the mask in S on the
plain pass to the outputs (stage 0xF005, `tex_live_t.smask`; stock shading/band passes not used). CADCOLOR 0.53: RX_PINHOLE,
RX_WHITE_EDGE (RX_COUNT 47, CUSTOM.DAT v7, STUDIO_ADJ 105); Effects = Vignette, Pin Hole, White Edge; ND off the page.
Fixed: Colour grade's paste span and g_ctl's RGB branch ran past WP_GRADE.

**2026-12-14 (rounds 45-46: Live View mask, Effects tool, owner).** Round 45's dump (core 0072): Pin Hole's
mask 128x96 and White Edge's 128x128, u16 format 0x080c, address uncached; 0x60372fdb scales it to the output keeping
its aspect. Core 0073 (R5-42): `drv_grain_live_mask` - our 160x120 gain mask (gndmask.h `lv_mask_fill`: vignette x
graduated ND, host test `test_gndmask`) on the profile's photo Live View pass as effect 0xa00 / case 30 (the band
shading's), descriptor to B+532 in the S hook, in place of LV grain on those passes; `[grain] live_mask = 0` off.
CADCOLOR 0.52: an eighth tool Effects (`WT_FX`: Vignette, Graduated ND, ND edge) live, out of Detail; rail step 52.

**2026-12-14 (rounds 43-44: ART census, HSL, rail order, owner).** Core 0071 (debug): the Live View census 64 kinds
a CPU, full logged (graindrv.c `PC_MAX`), for the ART effects' Live View passes (R5-42, test plan 4; note
research/ART-EFFECTS-ON-PROFILES-2026-12-14.md: the planner selector 0x6038a4f0 sends key 11 to the plain planner).
CADCOLOR 0.51: the tool "Colour" is "HSL"; Colour grade's icon three wheels; the rail Base, White balance, Tone curve,
HSL, Channel mix, Colour grade, Detail (enum `ws_tool` reordered, its tables by designator; tests `rail_to`).

**2026-12-14 (round 42: Colour grade, owner).** CADCOLOR 0.50 (R5-41): Split tone is Colour grade (RapidRaw's).
recipemix.h `RX_GRADE` (10, RX_COUNT 45), workspace.h `WP_GRADE`.. (`STUDIO_ADJ` 103), `ws_zone` (0..2 zones, 3
global) picks WT_SPLIT's controls (Hue, Saturation, Luminance; Blending, Balance); a zone's Hue steps 10 degrees
through its tint colour and `RX_GR_FINE` (`ws_step`, `ws_grade_pos`/`ws_grade_deg`); custom.c version 6; colmap.c
`col_tone_deltas(tints, grade, ...)` (`cos64`, blending, global zone). studioui.c `grade_row`, `v_split`,
`v_split_wheel` (touch idx 110+zone); cadcolor.c `grade_zone`/`zone_row`, `style.ws_band` gone. Checklist V12.

## Camera baseline

- **v0.2.0-alpha1** (E148 1.1, `c3bc45c`): the owner reports it works (20 November).
  [Release notes](releases/v0.2.0-alpha1/README.md).
- **v0.3.0-dev9 / dev10 / dev11**: boot and work on the camera (owner, 2 December), with every GPU drawing present.
- **v0.3.0-dev12–dev14**: not camera-tested ([dev14](releases/v0.3.0-dev14/README.md), package `bebe5651…c7a8`).

## Frozen card-only loader work

The separate v0.4.0-dev3 loader candidate is documented in [its README](releases/v0.4.0-dev3/README.md) and the [lock diagnosis](research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md). Its physical diagnostics remain pending. Current Studio work uses the already installed OMKit loader.

Portable shelf C (Codex): `firmware/om5ii/cardblock/c/shelf/`, preview in `tools/shelf/` ([guide](tools/shelf/README.md)).

## Direction: Caduceus on OMKit (owner, 2026-12-05)

- [Conversion roadmap](docs/OMKIT-CONVERSION-ROADMAP.md): OMKit's loader and core, Caduceus features as modules,
  the shelf as the interface. The card-only loader below is **frozen** (camera-driven fixes only).
- Owner decisions (2026-12-05): settings model **A** (camera stores Natural; virtual profiles); OMKit contacted, no
  reply yet; dev3 not flashed. Keep porting; the owner will camera-test a later build. Watch start-up time.
- Spike evidence (OM-Emu and host tests only): [report](research/OM5II-OMKIT-SPIKE-2026-12-05.md),
  [omkit/](omkit/README.md).
- **Camera (OMKit), owner 2026-12-05:** [test 1](research/OM5II-OMKIT-CAMERA-1-2026-12-05.md): card `cards/camera.ini`
  (69b1d81) works: CREATPRF, CADPMTO, looks, WB per profile. Open: legacy resource component still flashed (reflash
  official 1.1, then OMKit's file).
- **Built:** [omkit/](omkit/README.md) lists every patch (0001-0027) and module with its evidence; designs
  [G1](research/OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md), [phase 6](research/OM5II-OMKIT-PHASE6-DESIGN-2026-12-05.md),
  [phase 8](research/OM5II-OMKIT-VIRTUAL-SETTINGS-2026-12-05.md); the full-screen history in
  [the diagnosis](research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md). Card ZIP: `pack-card.py`.
- Shelf UI: Codex's branch is merged here; Claude carries it on. Hand Codex nothing (owner, 2026-12-05).

## How things fit now

- **The base build:**
  - `python3 tools/oly_patch.py firmware/om5ii --stock STOCK --out BUILD --decoded`;
  - `firmware/om5ii/patch.json` holds one assembly group, `base`, linked by `base.ld`.
  - After changing `data_edits`, `resource_aliases` or `base.s`, run `python3 tools/base_id.py --write`. The
    static rules check it.
- **The card file:**
  - `python3 tools/mkcardblock.py --build BUILD [--release NAME]` writes `BUILD/card/OM5MOD/CADUCEUS.BIN`,
    `BUILD/card.json` and `BUILD/assembly/card/patch.elf`, which the emulator tests read for symbols.
  - New code goes to `firmware/om5ii/*.s` or `cardblock/*.s`.
  - A section at a main-image address becomes a table entry. A hook may be at most one jump or call inside one
    16-byte line, and must not overlap the base or a range stock writes.
- **Releases:**
  - `python3 tools/mkrelease.py NAME BUILD STOCK` makes a base release.
  - When a release with the same base id and package exists, it makes a card-only release instead (or use
    `--card-only`).
  - `patch.py --release NAME` checks the card file the way the loader does.
- **Emulator:**
  - `tools/dev/sess.mjs` auto-starts the loader for `…/decoded/0100.bin` (turn it off with `--no-loader`).
  - It puts the build's card file on the emulated card unless the `--card` folder has its own, or `OM5_NO_CARD=1`
    is set. It also adds `GPU.TXT` 0 unless the folder has a switch.
  - The loader's diag word is `0xa377ff08`: 14 done, 13 installed, 2 crash marker, 3 no medium, 4 update file,
    5 no file, 6 too large, 7 another base, 9 CRC, 10 table, stock bytes or over 512 hooks, 11 init refused,
    12 busy. The last lock's counter readings and attempts left are at `0xa377ff20..2b`.
- **`check.py full`:**
  - Needs `OM5_STOCK` (for example `generated/stock/OLY_E_148_1100_0000_0000.BIN`) and `OM_EMU_DIR`.
  - It runs the unit tests, the strict build, `run_emulator` and the audit.
  - The dedicated runners (`tests/run_*.py --emu … --build …`) are separate. List: [docs/TESTING.md](docs/TESTING.md).

## Rules that bind this work

- The owner does all flashing.
- Never claim anything is camera-tested without the owner's evidence.
- No releases without explicit approval.
- Never force-push.
- Do not distribute stock or full patched firmware.
- Do not weaken the installer's safety checks.
- Keep this file to about 150 lines.

## Development

- Tools:
  - GNU `mn10300-elf` binutils 2.42;
  - OM-Emu `xulfr/om-emu`, branch `fix/e148-ipi-stride` (`bdb3347`, node 24);
  - the official E148 1.1 file (SHA-256 starts `9de5d77e`; `tools/fetch_stock.py E148`).
- Ghidra: `python3 tools/ghidra/cache.py ensure` ([workflow](tools/ghidra/README.md)). For cross-body questions,
  use the Atlas workbench (AGENTS.md).
- [AGENTS.md](AGENTS.md), [docs/INDEX.md](docs/INDEX.md), [docs/TESTING.md](docs/TESTING.md).
