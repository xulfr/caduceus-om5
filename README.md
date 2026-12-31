<h1 align="center">Caduceus for OM-5</h1>

<p align="center"><strong>Looks and a full colour editor for the OM SYSTEM OM-5 Mark II. Experimental.</strong></p>

<p align="center">
  <a href="https://xulfr.github.io/caduceus-om5/"><b>Website</b></a> &nbsp;·&nbsp;
  <a href="docs/INSTALL-OMKIT.md"><b>Install</b></a> &nbsp;·&nbsp;
  <a href="docs/USING-OMKIT.md"><b>Using it</b></a> &nbsp;·&nbsp;
  <a href="https://xulfr.github.io/caduceus-om5/looklab/"><b>LookLab</b></a> &nbsp;·&nbsp;
  <a href="docs/FAQ.md"><b>FAQ</b></a> &nbsp;·&nbsp;
  <a href="docs/SAFETY.md"><b>Safety</b></a> &nbsp;·&nbsp;
  <a href="ROADMAP.md"><b>Roadmap</b></a>
</p>

> [!CAUTION]
> ### v0.3.0-alpha1 is the current experimental build
> Studio, a recipe editor on the camera, with grain, halation, glow and clarity in the photo. Now built on
> [OMKit](https://github.com/necrostaz/omkit) and run from the SD card. [Release notes and known issues](releases/v0.3.0-alpha1/README.md).
> It has run on one camera. **It is unofficial firmware: installing it can leave a camera unable to start.**
> Read [Safety](docs/SAFETY.md) before anything else.

## Status

| Camera | Build | State |
|---|---|---|
| **OM-5 Mark II** (2024), firmware 1.1 | **v0.3.0-alpha1** | Alpha. One camera, the developer's. |
| **Original OM-5** (2022), firmware 1.2 | none working | **No working version.** Do not install this one. |

Older builds (v0.1 and v0.2, flashed into the camera) are superseded: see [releases](releases/) and
[Install, legacy](docs/INSTALL.md).

## What it does

- **Studio**, full screen, from the control panel's Picture Mode cell: recipes for colour and monochrome, the camera's
  own modes and Art filters.
- For each recipe: base, HSL, colour grade, white balance, tone curve, channel mix, sharpness.
- Grain, halation, glow and clarity in the photo.
- White balance per profile, Live ND32 and ND64, Picture Mode open for 30 seconds.

## Install (OM-5 Mark II)

Full steps: **[Install guide](docs/INSTALL-OMKIT.md)**. In short:

1. Check the camera is an **OM-5 Mark II** on firmware **1.1**, and charge the battery.
2. Download the source code of the [v0.3.0-alpha1 release](https://github.com/xulfr/caduceus-om5/releases/tag/v0.3.0-alpha1),
   unzip it and run `python3 patch.py` (Python 3.9 or newer). It gets OM's official firmware, applies OMKit's loader
   patch and writes a folder `card`.
3. Flash the loader once: copy `card/DCOLYMP` to the SD card, camera off, **hold OK**, switch on. Then delete
   `DCOLYMP` from the card. **Keep `card/restore`**: it is OM's own firmware.
4. Copy `card/OMKIT` to the top of the SD card.

## Original OM-5

The original OM-5 runs an older program that has no hidden profiles to bring back. The pre-alpha therefore puts
the whole OM-5 Mark II program, with Caduceus, into the original OM-5's update file. If it works, the camera would
behave like a Mark II running Caduceus. Whether the Mark II program can drive the original OM-5's hardware is
unknown. There is no working version: the one camera report so far, for pre-alpha 1, is a black screen at start-up
([report](research/OM5I-PREALPHA1-CAMERA-2026-11-17.md)). The [tester page](docs/OM5_PREALPHA.md) explains the risks, how to build it, a safe order of first steps
(starting with OM's own firmware), and how to report. It is not in the one-step installer.

## Help wanted

- **Camera owners** willing to test carefully: follow [the first test plan](docs/FIRST_FLASH.md) (Mark II) or the
  [tester page](docs/OM5_PREALPHA.md) (original OM-5), and
  [report what happened](https://github.com/xulfr/caduceus-om5/issues/new?template=camera-test.md), including failures.
- **Developers**: see below. Most useful now: the remaining items in the [roadmap](ROADMAP.md), and for the original
  OM-5, the open questions in [this note](research/OM5I-TRANSPLANT-EMULATOR-AND-STATIC-2026-11-14.md).

## For developers

| Where | What |
|---|---|
| `omkit3/` | The current line: core patches on OMKit, the CADDRV extension and the modules ([README](omkit3/README.md)) |
| `firmware/om5ii/` | The patch for OM-5 Mark II 1.1 (E148): `hsl.s` (colour editor, profiles), `films.s` (looks), `wb.s` (white balance), `boot.s` (the card's init / start), `loader.s` and `base.s` (the flashed base), `base.ld` / `card.ld` (base and card addresses), `color_profiles.py`, `nd64.py`, and `patch.json` with every changed range and its hashes |
| `patch.py`, `releases/` | The user installer (Python only) and each release's byte edits and expected hashes |
| `patches/ports/om-5-i-from-ii/` | The original OM-5 (E144) builder |
| `looklab/` | LookLab (static web app, no build step): opens and saves the camera's recipe file; formats in [FORMATS.md](docs/FORMATS.md) |
| `card/mklooks.py` | writer of the older releases' `LOOKS.BIN` |
| `tools/` | `oly_patch.py` (strict build from source), `oly_patch_record.py` (re-record hashes after a source change), `mkrelease.py`, `mksite.py` (site pages), `fetch_stock.py` (OM's firmware files) |
| `tools/dev/` | Emulator sessions and tracing (`sess.mjs`, `calls.mjs`, `calltree.py`) and cross-build comparison (`xbuild.mjs`, `sram_compare.py`) |
| `tests/` | Unit, release-reproduction and emulator regression tests ([how to run](tests/README.md)) |
| `research/` | Failure analyses and findings. [HANDOVER.md](HANDOVER.md) and [AGENTS.md](AGENTS.md): current state and project rules |

Build the current card from source: `python3 omkit3/build.py OUT --test` (OMKit's MN10300 toolchain).

Build the legacy flashed line from source. Needs Python 3.10+ and GNU binutils for `mn10300-elf`:

```bash
python3 tools/fetch_stock.py E148
```

```bash
python3 tools/oly_patch.py firmware/om5ii --stock OLY_E_148_1100_0000_0000.BIN --out generated/strict --decoded
```

Tests:

```bash
OM5_STOCK=OLY_E_148_1100_0000_0000.BIN python3 -m unittest discover -s tests -v
```

Record physical-camera results with the exact package hash and tested features. The experimental installer
keeps its `UNTESTED` confirmation.
Details in [AGENTS.md](AGENTS.md).

## Words used here

- **Firmware**: the camera's own software. **Flashing**: installing firmware from the memory card.
- **Emulator**: a program that runs the camera's software on a computer. Here, [OM-Emu](https://github.com/xulfr/om-emu).
- **E148 / E144**: OM's internal codes for the OM-5 Mark II and the original OM-5.
- **Boot loop**: the camera keeps restarting and never becomes usable.

## Credits

This project stands on the work of others. Thank you to their authors.

- **[necrostaz/omkit](https://github.com/necrostaz/omkit)** by **Necro** and the OMKit authors: the loader, core, profiles,
  film grain and drawing that the current line is built on.

- **[fishcu/oly_fw_analysis](https://github.com/fishcu/oly_fw_analysis)** by **fishcu**: the Olympus firmware research (on the PEN-F) that showed how
  these cameras' firmware can be read, changed and rebuilt. The OM-5 Mark II work here began in a fork of it.
- **[cakelesscoder/caduceus-ep7](https://github.com/cakelesscoder/caduceus-ep7)** by **cakelesscoder**: Caduceus itself, for the PEN E-P7. The idea of look
  looks loaded from a file on the card, the way the patch waits for the first half-press, how the installer asks
  OM's server for the official firmware, and the description of the update file format.
- **[androidfanman/caduceus-om3](https://github.com/androidfanman/caduceus-om3)** by **androidfanman**: Caduceus for the OM-3. The look record layout that
  `LOOKS.BIN` reuses, the looks in LookLab's library, LookLab's preview, and the layout of this site and its guides.

Exactly what was taken from each is listed in [NOTICE](NOTICE).

## Licence

Apache-2.0, as the Caduceus family. No OM firmware is in this repository. Not affiliated with OM Digital
Solutions.
