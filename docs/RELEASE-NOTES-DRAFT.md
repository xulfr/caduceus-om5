# DRAFT: release notes for the first OMKit-based alpha (not published)

**Draft only. Nothing here is released.** A release needs the owner's explicit approval, a camera report for the exact
card package (model, firmware, package SHA-256, procedure, result) and the open stability items below closed. The
name, version and package hashes are left for that step.

Evidence labels: **camera** (owner's report on an OM-5 Mark II, E148 firmware 1.1), **emu** (OM-Emu), **host** (host
tests), **static** (firmware analysis). An emulator result is never a camera result. State as of ROADMAP.md,
2026-12-06.

## What it is

Caduceus for the OM-5 Mark II (E148, firmware **1.1** only) as modules on [OMKit](https://github.com/necrostaz/omkit):
OMKit's small loader patch is flashed once with OMKit's own update file; everything else (OMKit's core with Caduceus's
patch queue, and the modules) is on the SD card under `OMKIT/`. The camera stores only stock values: a Caduceus
profile is applied from memory and the stored picture mode stays Natural. Take the card out, delete `OMKIT/CORE.BIN`
or hold OK at power-on and the camera behaves as stock.

Not for the original OM-5 (E144) or other firmware versions. This replaces the legacy flashed builds (v0.1, v0.2
alphas, v0.3.0-devN) and the never-released card-only loader (v0.4.0-devN).

## Features and their test state

| Feature | Module / patch | State |
|---|---|---|
| Colour Profile 1–3, Monochrome Profile 1–3 | CREATPRF (OMKit, unchanged) | camera, 2026-12-05 |
| Picture Mode screen open 30 s | CADPMTO, patch 0001 | camera, 2026-12-05 |
| Looks from `LOOKS.BIN` | CADCOLOR | camera, 2026-12-05 |
| Twelve-colour Hue and Lightness | CADCOLOR, patches 0002, 0003 | camera: tables on, no fault; colour accuracy on JPEGs **not judged** |
| White balance per profile | CADWB, patch 0006 | camera, 2026-12-05. WB mode names not mapped (camera numbers) |
| Studio, full screen from SCP → Picture Mode (opens, keys, MENU back) | CADCOLOR 0.7, patches 0010–0015 | camera, 2026-12-06 |
| Studio library actions (edit in place / as copy, mix, new, capture, rename, delete), Apply to, the midtone tint, monochrome recipes | CADCOLOR | host, emu; **not judged on the camera** |
| Studio redesign (library list, workspace, one-OK Save and apply, sheets, mono workspace, tabs Yours / Looks / Camera) | CADCOLOR | steps 6–8 camera (owner); later steps host, emu |
| Recipe archive (`STUDY2A/B.DAT`, `MONO2A/B.DAT`, 100 per kind, favourites, blends kept as blends) | CADCOLOR | host, emu; camera pending |
| See-through while adjusting, with the colour tables previewed | CADCOLOR | host; camera pending |
| Split toning (tints), Black and White points | CADCOLOR | built; camera pending |
| Sharpness −5..+2 (below −2 stills only) | patch 0009 | built; camera pending |
| Live ND16 shoots as ND32 / ND64 (the camera still shows ND16) | CADND, patch 0011 | built; camera pending |
| Studio's drawing hides the camera's dial hints | patch 0018 | host, emu; camera pending |
| Color Creator as Caduceus's working mode | patch 0019 (core API) | host only; the rest of the move not built |

## Known problems (must be closed or accepted before an alpha)

- Fixed, camera re-test pending: the 30 s screen timeout over Studio led to a restart (patch 0016); a Colour Profile
  change just after leaving Studio restarted the camera (patch 0017).
- Open (camera): a photo just after Studio changed the picture mode crashed (runs `E0CB4C6A`, `0A9356F4`); restarts a
  few seconds after `ready` with no input, and after a control-panel entry (redesign-9/10 logs); a restart on SCP →
  Picture Mode straight after power-on (run `90C4AC9F`).
- Open: `isp: override refused: -2` when stepping CP3 → CP2 → CP1 quickly (CP2's look not put back).
- Not yet available: ND32 / 64 marks on the shooting screen, Shading on Colour Profiles, custom-mode (C1–C4) recall of
  Caduceus profiles, Clarity, colour grain.
- Start-up: card code starts after `FastEndCb` (about 1.2 s); start-up time to a JPEG with the profile applied has not
  been measured.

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

1. A camera report for the exact card package: patches 0016 and 0017 re-tested, the open crashes closed or accepted.
2. `python3 scripts/check.py full` and `check.py omkit` on the release commit; `omkit/build.py --check` reproduces
   `omkit/expected.json`.
3. `tools/return_to_stock.py` on the release ZIP passes (no firmware image).
4. The install guide for the OMKit line ([INSTALL-OMKIT.md](INSTALL-OMKIT.md)): fill in the package name and link
   once released.
5. OMKit's licence and attribution in the package; the name and version chosen by the owner.
