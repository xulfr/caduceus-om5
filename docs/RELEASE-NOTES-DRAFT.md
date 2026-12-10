# DRAFT: release notes for the first OMKit-based alpha (not published)

**Draft only. Nothing here is released.** A release needs the owner's explicit approval, a camera report for the exact
card package (model, firmware, package SHA-256, procedure, result) and the open stability items below closed. The
name, version and package hashes are left for that step.

Evidence labels: **camera** (owner's report on an OM-5 Mark II, E148 firmware 1.1), **emu** (OM-Emu), **host** (host
tests), **static** (firmware analysis). An emulator result is never a camera result. State as of ROADMAP.md,
2026-12-10.

## What it is

Caduceus for the OM-5 Mark II (E148, firmware **1.1** only) as modules on [OMKit](https://github.com/necrostaz/omkit):
OMKit's small loader patch is flashed once with OMKit's own update file; everything else (OMKit's core with Caduceus's
patch queue, and the modules) is on the SD card under `OMKIT/`. The camera stores only stock values: Studio's
recipes go to the stock Color Creator (the default home) and are applied from memory over it. Take the card out, delete `OMKIT/CORE.BIN`
or hold OK at power-on and the camera behaves as stock.

Not for the original OM-5 (E144) or other firmware versions. This replaces the legacy flashed builds (v0.1, v0.2
alphas, v0.3.0-devN) and the never-released card-only loader (v0.4.0-devN).

## Features and their test state

| Feature | Module / patch | State |
|---|---|---|
| Colour Profile 1–3, Monochrome Profile 1–3 | CREATPRF (OMKit; Caduceus 1.7–1.8: pictures after ready, packed) | camera, 2026-12-05 |
| Picture Mode screen open 30 s | CADPMTO, patch 0001 | camera, 2026-12-05 |
| White balance per profile | CADWB, patch 0006 | camera, 2026-12-05 |
| Studio, full screen from SCP → Picture Mode | CADCOLOR, patches 0010–0018, 0024 | camera (opens, keys, MENU back); redesign steps 6–8 camera; no crashes on the round-2 card (2026-12-07) |
| Studio home: Recipes (yours, then built-in) and Camera (the camera's own modes); the recipe in use focused and marked | CADCOLOR | host, emu |
| Recipe workspace: Base (mix two recipes), Colour (12 hues: hue, saturation, lightness), Split tone, White balance (mode, Kelvin, A-B / G-M), Tone curve (camera tone and freeform points), Channel mix, Detail (sharpness, vignette, clarity, grain, glow, halation); Live View (see-through) on every tool, its bar drawn as each tool's picture with colour sliders; Paste from another recipe | CADCOLOR, patches 0022, 0023, 0025 | host, emu; camera pending |
| Color Creator as Caduceus's working mode: recipes apply to it from any mode; CP1–3 stay the camera's | patches 0019, 0031 | host, emu (selection); camera pending |
| The recipe's name on the control panel and the Picture Mode caption | patch 0030 | emu; camera pending |
| Straight back to shooting after choosing (the screen's controls hidden while it closes) | patch 0029 | emu; camera pending |
| Recipe archive (100 per kind, favourites, blends kept as blends), each profile's recipe kept over power-off | CADCOLOR | host, emu; camera pending |
| Monochrome recipes (filter, toning, grain, tone, mix) | CADCOLOR | host, emu; steps 6–8 camera |
| C1–C4 custom-mode recall of recipes | patch 0027 | host; camera pending |
| Glow, halation, clarity on stills (`[optics] layer = on`) | patches 0023, 0025 | host; camera pending |
| Sharpness −5..+2 (below −2 stills only) | patch 0009 | built; camera pending |
| Live ND16 shoots as ND32 / ND64, with its mark on the shooting screen | CADND, patches 0011, 0021 | built; camera pending |
| Graduated ND on Colour Profile and Color Creator stills (Detail) | patch 0034 | host; camera pending |
| Faster start: boot timing in the log; CREATPRF's profile pictures set after ready; CADCOLOR 0.8 without the old compact shelf (about 11 KB less to load) and Studio's mono library read after ready; the glow and halation layer set up only when first needed; CREATPRF's pictures packed (module file 72 → 27 KB); CADCOLOR opens fewer files at start. `[CADCOLOR] studio = off` leaves Studio out | patches 0035-0040; CREATPRF 1.8; CADCOLOR 0.8, 0.11 | host; camera pending |
| WB mode and Kelvin changes previewed in Live View before Save; mono filter and toning preview (on by default since 0.13) | CADCOLOR 0.9, 0.10, 0.13 | host; camera pending |
| Effects, colour tables and settings reach Color Creator (it is raw 9, not 11) | core 0042 | host; camera pending |
| Library: rear dial Recipes / Ingredients, front dial pages, no banner; even colour wheel; looks on Daylight; Color Creator settings live before Save | CADCOLOR 0.13 | host; camera pending |

## Known problems (must be closed or accepted before an alpha)

- Fixed, camera re-test pending: photo restarts on the round-1 card (half-installed grain hooks, patch 0028); the
  screen timeout over Studio (0016); a Colour Profile change just after Studio (0017).
- Open (camera): a restart on SCP → Picture Mode straight after power-on (run `90C4AC9F`); restarts a few seconds after
  `ready` in the redesign-9/10 logs (not seen on the round-2 card).
- Colour accuracy of the hue, saturation and tone steps on JPEGs not judged on the camera; whether Color Creator's
  renderer takes the 12 saturations (patch 0031) is for the camera.
- `[CADCOLOR] settle_ms = 1500` is still on the trial cards: a bug-hunt hold, to be removed or kept once the photo
  restarts are closed.
- Start-up: card code starts after `FastEndCb` (about 1.2 s); OMKit was ready about 1.55 s later in round 10. Patch
  0035 logs ready and the first half-press and still against it: the next camera day measures it.
- Effects (glow, halation, clarity, grain) reached no still on the round-6 card (R4-1): the per-still log line is in,
  the cause is not known yet.

## Coming from a legacy build

- The legacy build is flashed. Before installing, set Natural in the current mode and in C1–C4, then flash OM's own
  firmware 1.1 ([Safety](SAFETY.md#going-back-to-oms-firmware)), then OMKit's update file.
- Looks: `python3 tools/migrate_legacy_card.py OLD_CARD NEW_CARD` copies `OM5MOD/LOOKS.BIN` and, with Studio, adds
  your own looks as saved recipes. Values the legacy build kept in the camera (the look each profile held, Hue /
  Lightness, WB per profile, tints, curves, ND choice) cannot be read from the card: note them first
  ([Return to stock](RETURN-TO-STOCK.md)). Host-tested only.
- Delete `OM5MOD/` afterwards; OMKit does not read it.

## Going back

`python3 tools/return_to_stock.py CARD` lists what to delete and what to copy off first, and checks that the card holds
no firmware and that the values Caduceus keeps are stock values ([Return to stock](RETURN-TO-STOCK.md)). Removing
OMKit's loader itself means flashing OM's own firmware 1.1. No return from an OMKit card to stock has been recorded on
a camera yet.

## Before publishing (checklist for the owner)

1. A camera report for the exact card package: the fixes above re-tested, the open crashes closed or accepted.
2. `python3 scripts/check.py full` and `check.py omkit` on the release commit; `omkit/build.py --check` reproduces
   `omkit/expected.json`.
3. `tools/return_to_stock.py` on the release ZIP passes (no firmware image).
4. The install guide for the OMKit line ([INSTALL-OMKIT.md](INSTALL-OMKIT.md)): fill in the package name and link
   once released.
5. OMKit's licence and attribution in the package; the name and version chosen by the owner.
