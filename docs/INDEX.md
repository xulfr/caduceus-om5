# Documentation index

## Current project state

- [Current handover](../HANDOVER.md)
- [Shared agent rules](../AGENTS.md)
- [Project roadmap: what is still ahead](../ROADMAP.md)
- [Roadmap until January 2027 (history)](archive/ROADMAP-2026-12.md)
- [OMKit conversion roadmap (superseded by the project roadmap; its omkit/ rules still apply)](OMKIT-CONVERSION-ROADMAP.md)
- [Note for Codex: the colour-profile shelf and the move to OMKit](CODEX-SHELF-ON-OMKIT.md)
- [Caduceus on OMKit: the pinned OMKit build, patch queue, modules and checks (phase 1)](../omkit/README.md)
- [Changelog](../CHANGELOG.md)
- [v0.2.0 plan: space, features, tooling](V0.2.0-PLAN.md)
- [Roadmap: OM-3 Caduceus parity (superseded)](OM3-PARITY-ROADMAP.md)
- [GPU probe g1: the colour wheel on the camera's graphics engine (2026-11-29, emulator only)](../research/OM5II-GPU-PROBE-G1-2026-11-29.md)
- [GPU parity drawings dev6..dev9 (RGB, Mix, Split toning, WB) and colour-cell strips; the OSD palette (2026-11-29, emulator only)](../research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md)
- [dev12: OM's WB grid pictures, the WB return, "*" on every column paint, the carousel's whole-profile reset, flash room (2026-12-02, emulator only)](../research/OM5II-DEV12-PROFILE-UI-2026-12-02.md)
- [Keeping the GPU background on the slider rows (the dev10 flash), status line, `GPU.TXT` in releases; EVF switch open (2026-12-02, emulator only)](../research/OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md)
- [Alpha12 release notes and camera findings](../releases/v0.1.0-alpha12/README.md)
- [Card-only loader (OMKit style): feasibility, design, owner decisions and the Phase 2 implementation (2026-12-03; v0.4.0-dev1, emulator only)](../research/OM5II-CARD-ONLY-LOADER-2026-12-03.md)
- [Card-only loader camera diagnosis: the 14 ms lock, the evidence and the fix design (2026-12-03)](../research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md)
- [Caduceus colour engine on OMKit's ISP service: hook-by-hook mapping, patch 0002 (sector shifts), CADCOLOR (2026-12-05)](../research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md)
- [The colour-profile shelf on OMKit: needs, OMKit facilities, gaps G1–G4, two options (2026-12-05, draft)](../research/OM5II-OMKIT-SHELF-SERVICES-2026-12-05.md)
- [Gap G1: writing a Color Profile's values on OMKit (looks, per-profile WB; design, 2026-12-05)](../research/OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md)
- [Phase 6 design: the shelf's services on OMKit](../research/OM5II-OMKIT-PHASE6-DESIGN-2026-12-05.md)
- [First OMKit camera test](../research/OM5II-OMKIT-CAMERA-1-2026-12-05.md)
- [Phase 8: ND32 / 64 and Sharpness −5..+2 as virtual settings on OMKit (research, 2026-12-05)](../research/OM5II-OMKIT-VIRTUAL-SETTINGS-2026-12-05.md)
- [ND32 / ND64 marks on the shooting screen: how the Live ND mark is drawn, core patch 0021 (2026-12-06; emulator only)](../research/OM5II-ND-MARKS-2026-12-06.md)
- [The camera's RAW Data Edit and a recipe in it: shooting parameters, screen, memory layout (2026-12-27; not camera-tested)](../research/OM5II-RAW-EDIT-PROFILES-2026-12-27.md)
- [Crop modes and a border: the shape byte, the free rows, frame lines, focus, where a border can be painted (2026-12-30; not camera-tested)](../research/OM5II-CROPS-AND-BORDER-2026-12-30.md)
- [A recipe on a photo's own RAW in Studio: the playback task's messages, its memory beside shooting's, the image heap's layout (2026-12-28; not camera-tested)](../research/OM5II-RAW-PREVIEW-IN-STUDIO-2026-12-27.md)
- [Focus stacking with lenses off the camera's list: the rule, the breathing table behind it, the change (2026-12-30; not camera-tested)](../research/OM5II-FOCUS-STACKING-LENSES-2026-12-30.md)
- [Old OMKit files after a USB Storage copy: log evidence, the power-off path, how Storage takes the card, the fix (2026-12-22; not camera-tested)](../research/OM5II-USB-COPY-OLD-FILES-2026-12-22.md)
- [Spike: Caduceus on OMKit — architecture comparison, migration matrix, Picture Mode 30 s as an OMKit module, recommendation (2026-12-05; OM-Emu and host tests only)](../research/OM5II-OMKIT-SPIKE-2026-12-05.md)

## Release preparation

- [Release notes for the next alpha (draft)](RELEASE-NOTES-NEXT.md)
- [Your recipes: the user guide to the recipe file, on the camera and in LookLab](RECIPES.md)
- [Install Caduceus on OMKit: OMKit's loader once, then the card (for the first OMKit-based alpha)](INSTALL-OMKIT.md)
- [Next camera day: what to check, how to pack the release and debug cards](CAMERA-DAY-CHECKLIST.md)
- [Return to stock, and moving a legacy card to OMKit: `tools/return_to_stock.py`, `tools/migrate_legacy_card.py`](RETURN-TO-STOCK.md)
- [Release notes, v0.3.0-alpha1](../releases/v0.3.0-alpha1/README.md)
- [Retired tooling of the card-only loader line](../tools/archive/card-only-loader/README.md)

## Cross-body research

- [OM Firmware Atlas research workbench](https://github.com/xulfr/om-firmware-atlas/blob/main/workbench/README.md):
  Ghidra analyses, function exports and research indexes for every Atlas body, cross-body function matching,
  and research and patch lookups by address. Private analyses restore from the same private cache.

## Historical evidence

- [Preserved original handover](archive/HANDOVER.md)
- [Branch handover with WIP UI candidates 2 and 3 (16 November 2026)](archive/HANDOVER-ui-candidates-2026-11-16.md)
- [Handover before the card-only loader (dev14 and earlier, 3 December 2026)](archive/HANDOVER-2026-12-03.md)
- [Handover for rounds 62-65 and the base build (21 December 2026)](archive/HANDOVER-2026-12-21.md)
- [Preserved Claude instructions](archive/CLAUDE.md)
- [OM-5 II alpha8 camera report](../research/OM5II-ALPHA8-CAMERA-2026-11-15.md)
- [OM-5 II alpha9 camera report](../research/OM5II-ALPHA9-CAMERA-2026-11-16.md)
- [Alpha10 camera report](../research/OM5II-ALPHA10-CAMERA-2026-11-17.md)
- [Alpha11 camera report](../research/OM5II-ALPHA11-CAMERA-2026-11-16.md)
- [Original OM-5 pre-alpha 1 camera report (failed to start)](../research/OM5I-PREALPHA1-CAMERA-2026-11-17.md)
- [Monochrome colour filter page and CP "any item" test (alpha10)](../research/OM5II-MONO-FILTER-CP-2026-11-17.md)
- [Film Grain for Color Profiles: first version, why it showed no grain, pipeline leads (removed; experiment branch)](../research/OM5II-CP-GRAIN-2026-11-18.md)
- [Effects map: Art Effect settings and converter; Glow/Frame/Split toning/Halation plan](../research/OM5II-EFFECTS-MAP-2026-11-18.md)
- [Black / White in the tone curve (v0.2.0-dev)](../research/OM5II-BLACKS-WHITES-2026-11-18.md)
- [The tone page: OM's editor, labels, INFO and the Black/White state (v0.2.0-dev)](../research/OM5II-TONE-PAGE-2026-11-19.md)
- [Split tone: three tints on the colour wheel (v0.2.0-dev)](../research/OM5II-SPLIT-TONE-2026-11-19.md)
- [Looks as a Color Profile's defaults: Hold OK reset and the "changed" mark (v0.2.0-dev)](../research/OM5II-LOOK-DEFAULTS-2026-11-27.md)
- [Tone page top line (Bl Sh Mid Hi Wh) and the H / S / L bar; OM's picture draw and grey map](../research/OM5II-TONE-TOP-LINE-2026-11-29.md)
- ["*" changed marks in the Picture Mode column; why they are missing on OM-painted rows](../research/OM5II-CHANGED-MARKS-2026-11-29.md)
- [Can the GPU (c3d) draw our wheel and curve? E148 c3d kinds, GPU tooling (recommendation superseded)](../research/OM5II-C3D-GPU-WHEEL-2026-11-27.md)
- [Phase 4 scoping: Sharpness, WB row, RGB curves, Color Mix; flash room (2026-11-28)](../research/OM5II-PHASE4-SCOPING-2026-11-28.md)
- [Split toning on its own row, steps 3a–3c (2026-11-28)](../research/OM5II-SPLIT-TONE-ROW-2026-11-28.md)
- [RGB curves: where 15 values per profile can live (settings stores, lists; 2026-11-28)](../research/OM5II-RGB-CURVES-STORAGE-2026-11-28.md)
- [Sharpness −5..+2 and Color Mix: static traces (2026-11-28)](../research/OM5II-SHARPNESS-COLORMIX-TRACE-2026-11-28.md)
- [Borrowing Color Creator's GPU drawing as OMKit does: hooks, CPU 1, surface, testing, probe plan (2026-11-28)](../research/OM5II-OMKIT-GPU-EDITORS-2026-11-28.md)
- [Color Creator as Caduceus's mode: the Colour Profiles are Color Creator run with Natural stored; what the move needs (2026-12-06)](../research/OM5II-COLOR-CREATOR-AS-HOME-2026-12-06.md)
- [A freeform tone curve on OMKit: the ISPB tone part is writable per profile today; composing over the camera's tone needs a small core API (2026-12-06, static)](../research/OM5II-FREEFORM-TONE-CURVE-2026-12-06.md)
- [Halation and glow on Color Profiles: the gates that keep OMKit's optics layer on the film look, a key-11 subject (2026-12-06, static)](../research/OM5II-CP-OPTICS-2026-12-06.md)
- [Colour grain on Color Profiles with the mask development: tile luma grain plus chroma noise on key 11 (2026-12-06, static)](../research/OM5II-CP-COLOUR-GRAIN-2026-12-06.md)
- [Bug-hunt prep: log loss (patch 0026), the `-2` refusal (by design), early SCP restart, photo crash after a mode change (`settle_ms` test) (2026-12-07, static)](../research/OM5II-BUG-HUNT-PREP-2026-12-07.md)
- [C1–C4 custom-mode recall: the firmware recall path (setting 41 = active slot) and content-addressed effects (2026-12-07, static)](../research/OM5II-CUSTOM-MODE-RECALL-2026-12-07.md)
- [Studio home: what is being chosen, recipes vs built-ins vs camera modes (2026-12-07, design spike)](../research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md)
- [Clarity and Shading on Color Profiles: Soft Focus weights are constants (no getter); where key 11 drops shading (2026-12-06, static)](../research/OM5II-CLARITY-SHADING-2026-12-06.md)
- [Arming in the background after start-up: no half-press needed (v0.2.0-dev)](../research/OM5II-BACKGROUND-ARM-2026-11-27.md)
- [Code from the card: OM5MOD/CADUCEUS.BIN, the page graphics (v0.2.0-dev)](../research/OM5II-CARD-BLOCK-2026-11-27.md)
- [Subject Selection, the button that locks one bird, and S-AF on a bird: the firmware's dormant function, the S-AF's target (2026-12-31)](../research/OM5II-SUBJECT-SELECTION-2026-12-31.md)
- [The detector beside C-AF: which of the camera's jobs wait for ours on the image engine, the network in pieces (2027-01-01)](../research/OM5II-DETECTOR-CAF-2027-01-01.md)
- [Bird detection: how the camera draws its frames, how the C-AF takes a subject, accuracy without another training (2026-12-31)](../research/OM5II-BIRD-FRAMES-FOCUS-2026-12-31.md)
- [The bird detector's freezes and restarts on the camera, four camera runs of the engine programs and the register behind them, B0 (2026-12-31)](../research/OM5II-BIRD-FREEZE-2026-12-31.md)
- [Subject Detection from Live View to the frame, and the firmware's own dormant controls for it (2026-12-28)](../research/OM5II-SUBJECT-DETECTION-2026-12-28.md)
- [The bird network on the image engine: layers, size, time, training, what is unproven (2026-12-28)](../research/OM5II-BIRD-ENGINE-2026-12-28.md)
- [Bird detection AF with our own network: what is public, what moves the AF point, CADBIRD, the plan (2026-12-24)](../research/OM5II-BIRD-DETECT-2026-12-24.md)
- [Bird detection AF on the OM-5 Mark II: feasibility (research, no build)](../research/OM5II-BIRD-DETECT-FEASIBILITY-2026-11-28.md)
- [More room: card code (OM-3 style), section growth (OM-3 GX probes), OMKit; what a full OM-3 port needs](../research/OM5II-CARD-CODE-OPTIONS-2026-11-27.md)
- [Room and gotchas from nsud-dev's notes: section-1 end `0x600463c7`, 4 KB gap, state on the heap, RAM `0x617..0x619c`](../research/OM5II-NSUD-NOTES-ROOM-GOTCHAS-2026-11-28.md)

The archive contains historical findings, not necessarily
the current state of the repository.

## Proposals

- [Shared Caduceus Control Panel for the OM-5 (issue #4)](../research/SHARED-CONTROL-PANEL-2026-11-18.md)

## Tooling

- [Ghidra static analysis and the persistent analysis cache](../tools/ghidra/README.md)

## Testing and safety

- [Existing test documentation](../tests/README.md)
- [Tiered test commands](TESTING.md)

## Firmware research

See research/ for reverse-engineering notes, physical-camera
observations and experimental findings.

Before moving research into more focused documentation,
preserve exact addresses, preimages, hashes and negative
results.

Do not treat undocumented assumptions as verified facts.
