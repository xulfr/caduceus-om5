# Roadmap

Alpha12 is the current build and runs on the owner's OM-5 Mark II ([camera findings](releases/v0.1.0-alpha12/README.md)).
Alpha8 through alpha11 also booted there. Their reports are listed in [docs/INDEX.md](docs/INDEX.md).
The owner performs any physical test; development sessions prepare and check files only.

## Direction from 2026-12-05: Caduceus on OMKit

The owner chose OMKit's loader and core as Caduceus's foundation on the OM-5 Mark II. Caduceus features become OMKit
modules and the colour-profile shelf becomes the interface. The card-only loader is frozen. Phases, decisions and
rules: [OMKit conversion roadmap](docs/OMKIT-CONVERSION-ROADMAP.md). The shelf branch's boundary:
[note for Codex](docs/CODEX-SHELF-ON-OMKIT.md).

## First priority: OM-5 Mark II (E148, firmware 1.1)

- Implemented: restored Color Profile 1–3 and Monochrome Profile 1–3, twelve-colour HSL,
  tone curve, per-profile white balance, ND32/ND64 menu entries, and looks from one `LOOKS.BIN`.
- Implemented: LookLab, Python card writer, strict source builder, hash-checked release patcher,
  safety gate, tour and guides. These do not establish hardware compatibility.
- Implemented: automated Python/JavaScript writer parity, release reproduction and emulator look regressions.
- Implemented in v0.1.0-alpha2 (emulator only): the title and values repaint on each look step; the
  trash button steps looks only on the Picture Mode row; the super control panel shows the look name
  while its Picture Mode cell is highlighted; the mounted-card, missing-file case is a regression test.
- Implemented in v0.1.0-alpha4 (emulator only): the look name remains visible after returning from the lower
  rows. Look names cannot inject camera display commands. Installer reruns preserve custom look banks.
- Fixed in v0.1.0-alpha5 (emulator only): the title restore no longer writes a 32-bit word into the camera's
  16-bit row descriptor fields; a look without a WB shift sets the shift to 0 instead of keeping the previous
  look's shift.
- Alpha10 added Color Profile Shading, the Monochrome Film Grain
  and Color Filter sidebar icons, and ND32/64 selection in the CP carousel.
- Alpha11’s stock filter painter and CP carousel artwork resolved both alpha10 defects. [Camera report](research/OM5II-ALPHA11-CAMERA-2026-11-16.md).
- Alpha12 is the current experimental build. The owner reports that the filter graphic works.
  Per-profile white balance still needs a documented camera check. [Alpha12 camera findings](releases/v0.1.0-alpha12/README.md).
- Planned after the first alpha: **colour grain for Color Profiles** (Off / Low / Medium / High, as the
  Monochrome Profiles' Film Grain). The camera already applies grain through effective setting 998 for Monochrome
  Profiles; a Color Profile needs its own grain row, per-profile storage and a refresh entry (998 = 0 today).
  Then the other effects (Glow, Halation). A first version (setting 998 only) showed no grain on the camera and
  was removed; the stock grain pass is monochrome-only, so colour grain needs image-pipeline work, on the
  experiment branch `claude/cp-grain-experiment` ([note](research/OM5II-CP-GRAIN-2026-11-18.md)).
- Open: ND64 / ND32 digit artwork on the shooting screen.
- Physical validation remains open: restart with a saved profile, settings persistence,
  custom-mode recall, JPEG colour output, real ND32/64 capture and recovery. Use the
  [camera test checklist](docs/FIRST_FLASH.md) and record the exact package hash.

## Next: OM-3 Caduceus parity (owner, 2026-11-28)

Picture Mode controls first, starting with the colour wheel's graphics; Film Rolls out of scope. After parity: one look
format and the shared Control Panel with the other Caduceus projects ([#4](https://github.com/xulfr/caduceus-om5/issues/4)).
[Parity roadmap](docs/OM3-PARITY-ROADMAP.md).

## Research: bird detection autofocus (2026-11-28, no build)

Feasibility only. Plausible on the OM-5 Mark II, but a large research project:
- **Plausible:** it has the same chip and memory as the E-M5 III, where the E-M5 III notes run their own bird network
  on the image engine beside live view. Their C-AF follows a bird in their camera tests, with tracking unfinished.
  The OM-5 II also keeps OM's dormant subject-AF code (no network).
- **Not public:** their engine program and models are not published.
- **db firmware:** its release notes (to v0.4.6b) list no bird detection for the OM-5 II.
- **What it needs:** an image-engine program, a shippable model, AF integration and camera-only testing.
- **Next:** a static trace of E148's dormant subject-AF path, and optionally asking those authors.

[Feasibility note](research/OM5II-BIRD-DETECT-FEASIBILITY-2026-11-28.md).

## Second stage: original OM-5 (E144, firmware 1.2)

The [E148-program transplant builder](patches/ports/om-5-i-from-ii/README.md) is included and rebuilt
using this project's donor patch. Fitting and checksum validation do not show that
the E148 program can drive E144 hardware. This is not the Mark II patch applied to E144 stock.
Since 2026-11-14 it is offered as a **pre-alpha for testers** ([docs/OM5_PREALPHA.md](docs/OM5_PREALPHA.md)): built
by the tester with the developer builder, with a step 0 that checks the card update with
OM's own firmware first. Since 2026-11-16 the builder uses the alpha12 donor with its stream-length rule; pre-alpha 2 still needs a first reference build. On 2026-11-17 pre-alpha 1 failed to start on a tester's camera, and the card restore worked ([report](research/OM5I-PREALPHA1-CAMERA-2026-11-17.md)). No working version exists. It stays out of the one-step patcher. No recommendation to install it until camera
reports exist.
Emulator and static work reached so far (2026-11-14): look regressions and a menu tour pass in OM-Emu's
Mark II model; OM-Emu's OM-5 model cannot run Mark II code; open questions are the controller (010e) protocol,
renumbered identifiers, one SRAM layout shift and the relocated resource addresses. See
`research/OM5I-TRANSPLANT-EMULATOR-AND-STATIC-2026-11-14.md`.

## v0.2.0 priorities (owner, 2026-11-18)

Tone and colour controls come before effects. Order: **Blacks / Whites**, then **split toning**, then
**Clarity**. All three go on the v0.2.0 development branch and are camera-tested together before an alpha.
They change the photo-processing stage, which OM-Emu does not run. Each needs its E148 hook located by static
analysis, and only a camera test shows the result. Film Grain for Color Profiles is an experiment branch.
The Art effects (Glow, Frame, Star Light) and loading code from the card are not planned for 0.2.0.
[Plan](docs/V0.2.0-PLAN.md).

## Deferred

Dedicated FILM carousel entries, more than three active slots, film metadata in EXIF, extra grain,
Glow, Art effects on Color Profiles, Halation and code loaded from the card. Looks, HSL, tone and ND64 take priority. Do not remove
native features to gain room without measuring the need and documenting the exact tradeoff.

## Community handover

Keep builds reproducible, upstream attribution intact and the emulator's limits visible. Contributions
should include commands, hashes and evidence. Report camera observations separately from emulator
observations. The `UNTESTED` patcher gate and site warnings remain until documented validation supports
a deliberate change.
