# Roadmap: Caduceus on OMKit (full conversion)

> **Superseded (owner, 2026-12-06).** The one roadmap is [ROADMAP.md](../ROADMAP.md). Its rules for `omkit/` still apply. Kept for its links.

Adopted by the owner on 2026-12-05, after the [OMKit spike](../research/OM5II-OMKIT-SPIKE-2026-12-05.md). This
replaces the card-only loader as the direction for the OM-5 Mark II (E148 1.1). The goal: **Caduceus features as
OMKit modules on OMKit's loader and core, with the colour-profile shelf as Caduceus's user interface.**

Nothing in this plan is camera-tested yet. Every step keeps the evidence labels from the spike (code, static, emu,
host, camera) and the owner does all flashing.

## Decisions

| Decision | State |
|---|---|
| Converge on OMKit rather than keep a separate Caduceus loader | **Taken** (owner, 2026-12-05) |
| The shelf UI (`ui/colour-profile-shelf`, Codex) continues on its branch and moves to OMKit later | **Taken** (owner, 2026-12-05). Rules: [note for Codex](CODEX-SHELF-ON-OMKIT.md) |
| Card-only loader (v0.4.0-devN): frozen, no new features | **Taken** with this roadmap |
| Settings model | **Taken: A** (owner, 2026-12-05). OMKit's model: the camera stores Natural, Caduceus profiles are virtual picture modes applied from memory, no flashed settings schema. C1–C4 recall, ND32 / 64 and Sharpness −5..+2 come back only as virtual features (phase 8 and a custom-mode recall service) |
| How to depend on OMKit | **Pinned upstream plus our patch queue in this repository.** The owner has contacted OMKit's maintainers (2026-12-05, no reply yet) |
| Flashing dev3 | **Not now** (owner, 2026-12-05); probably never if OMKit works |
| Start-up time (power on to a JPEG with the profile applied) | **Owner concern.** Card code starts after `FastEndCb` (about 1.2 s on the camera, OMKit's notes); measure with a debug card in the first camera build, optimise later |

## Rules for the conversion

1. **No third loader.** OMKit's loader patch is used unchanged. Caduceus does not ship its own loader, base or card
   format for OMKit builds.
2. **OMKit is a pinned dependency, not a copy.** `omkit/OMKIT_PIN` names the upstream commit; `omkit/patches/` is a
   `git am` queue on top of it. Never edit a vendored copy. Every patch is written as an upstream contribution
   (OMKit's style, host tests, one service per patch) and dropped from the queue once upstream has it.
3. **Firmware addresses live only in OMKit's driver** (in our patches), never in a Caduceus module. A Caduceus module
   uses only OMKit's API and events.
4. **One owner per service** and all-or-nothing writes with stock-byte checks, as in OMKit's core and the spike's
   screen timeout.
5. **Return to stock** must stay true at every step: removing the card (or turning a module off) gives stock
   behaviour.
6. **The legacy line** (v0.2 / v0.3 alphas and the dev3 card-only loader) gets fixes only when a camera result asks
   for one. No new features there.
7. Evidence is labelled; emulator results are never called camera results.

## Workstreams

- **W1 – OMKit foundation and feature modules** (Claude sessions): phases 1–6 and 8.
- **W2 – Shelf UI** (Codex, `ui/colour-profile-shelf`): portable controller, layouts, editors and preview now; moves to
  OMKit in phase 7. Until then it follows [the note for Codex](CODEX-SHELF-ON-OMKIT.md).
- **W3 – Legacy line** (frozen): camera-driven fixes only.

W1 and W2 meet at phase 6 (the UI services) and phase 7 (the shelf as an OMKit module). The settings decision feeds
both.

## Phases

| Phase | Work | Depends on | Exit evidence | Size |
|---|---|---|---|---|
| 0 | Owner decisions (done 2026-12-05: A; OMKit contacted) | — | written decision in this file | — |
| 1 | **Foundation** (done on emu and host, 2026-12-05: [omkit/](../omkit/README.md)). `omkit/` in main: pin, patch queue, module folder, one build script, OM-Emu runner, host tests, all reached from `check.py` | — | `check.py` runs the OMKit build, host tests and emu cases; reproducible hashes | small |
| 2 | **First module on the camera** (done 2026-12-05, owner: [camera test 1](../research/OM5II-OMKIT-CAMERA-1-2026-12-05.md); CREATPRF, CADPMTO, CADCOLOR, CADWB all work; CREATPRF's pictures refused because the legacy resource component was still flashed). OMKit's update file + CADPMTO (Picture Mode 30 s); stock profiles, CREATPRF if wanted | 1 | owner camera result | small |
| 3 | **Looks** (built on emu and host, 2026-12-05: CADCOLOR reads `LOOKS.BIN`, INFO on a Color Profile steps it, values written by patch 0005; WB shift and Shading not applied; camera: works, owner 2026-12-05). LookLab output as OMKit profile values or `.ISP` data; a Caduceus looks module | 0, 1 | emu; then camera | medium |
| 4 | **Colour engine** (built on emu and host, 2026-12-05: patches 0002, 0003 and `CADCOLOR`, [note](../research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md); camera: tables on, no fault, 2026-12-05; colour accuracy not yet judged). Hue / Lightness / split toning / Black-White: test whether OMKit's ISPB sector records express them (emu first); otherwise ISP-builder events in OMKit's driver | 0, 1 | static, emu, camera | large |
| 5 | **White balance per profile** (built on emu and host, 2026-12-05: patch 0006, profile change event and WB in `prof_read` / `prof_write`; module CADWB, legacy `wb.s` behaviour; [G1](../research/OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md) 3.5; camera: works, owner 2026-12-05) | 0, 1 | emu; then camera | medium |
| 6 | **UI services for the shelf** (built on emu and host, 2026-12-05: patches 0004 key event, 0007 visits, 0008 a module's drawing on the strip). From Codex's needs list: Picture Mode input event, display ownership, drawing surface, profile-bank access, apply | 1, Codex's list | host, emu | medium |
| 7 | **Shelf on OMKit** (built on emu and host, 2026-12-05: CADCOLOR 0.2 the shelf, 0.3 its editor for Caduceus's own settings, phase 7b; native Color Creator rows not planned while the in-shelf editor serves; camera pending). The shelf's portable C as an OMKit module; `camera.inc` replaced by an adapter on OMKit's API; GPU editors on OMKit's `editor.c` | 6 | emu, then camera | medium–large |
| 8 | **Virtual settings** ([note](../research/OM5II-OMKIT-VIRTUAL-SETTINGS-2026-12-05.md)). Built: Sharpness −5..+2 for stills (patch 0009, CADCOLOR's editor), Live ND32 / 64 in place of ND16 (patch 0011, `CADND`). Both camera-only for the pictures | 0 | static, emu | built, not camera-tested |
| 9 | **Retirement and release.** Migration for profiles users stored under the legacy line; return-to-stock check; retire `loader.s`, card format 2 and base-id tooling (keep research notes); first OMKit-based alpha (owner approval) | 2–7 | camera; owner approval | small–medium |

Sizes are estimates from code size: small = one or two sessions; medium = several sessions and a camera round;
large = several camera rounds.

## Merging

- W1 merges to main phase by phase. Each phase is a reviewable PR with its tests.
- W2 can merge to main at any checkpoint that follows the Codex note's rules (no new hooks, flashed data or
  state-block layout on the legacy loader). Phase 7 is where its camera adapter is rewritten.
- `HANDOVER.md` carries the current phase of each workstream.
