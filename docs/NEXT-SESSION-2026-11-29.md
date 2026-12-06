# Next session (updated 2026-11-29, late: dev6..dev10 built)

> **Superseded (owner, 2026-12-06).** The one roadmap is [ROADMAP.md](../ROADMAP.md). Kept for its links.

Branch `claude/cool-cray-xzbn1p` (caduceus-om5). Read AGENTS.md, HANDOVER.md, then
[research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md](../research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md) and the camera
report [research/OM5II-V030DEV1-CAMERA-2026-11-29.md](../research/OM5II-V030DEV1-CAMERA-2026-11-29.md).

State (nothing after dev5 is camera-tested; all sent to the owner as zips):
- **dev6..dev9: card file swaps** (package `14bc6041…cbef` unchanged since dev1): dev6 RGB curves + Color Mix on the
  GPU; dev7 Split toning on the GPU; dev8 colour-cell H / S / L strip + Split toning strip; dev9 WB Compensation grid
  on the GPU. dev9's `CADUCEUS.BIN` contains all of them. Switch `OM5MOD/GPU.TXT` = 1 (marks + CPU drawing) / 2 (GPU
  alone).
- **dev10: a reflash** (resources only; the main program image is byte-identical to dev1's, so dev9's card block
  belongs to it): graphic column icons for Split toning, RGB curves and Color Mix (`tools/mkcolicons.py`, replaced in
  place with `oly_resource_recipe.py --replace-art`). See releases/v0.3.0-dev10 for its checksum and checks.

Owner photo questions: GPU surface pictures for each row (GPU.TXT 1 and 2); OM's own "Color" label vs ours on Split
toning; the palette cells' colours; +Hue direction in the H cells; the new icons in the column.

Next:
1. Camera results for dev6..dev10; fix what the photos show.
2. Owner decisions: GPU on by default (firmware change); remove the diagnostic status line (`gpu_status`).
3. Not possible card-only: Monochrome Profiles on the GPU (their rows call neither hooked item; needs a flash hook,
   and the extension sections are full); a graphic icon for the wheel row (no room in `col_icon`'s section).

Tooling: GCC 13.3 mn10300 (C only) from GNU's tarball into ~/mn10300-gcc, binutils 2.42 into ~/mn10300 (both need
`MAKEINFO=true` when texinfo is missing); OM-Emu `xulfr/om-emu` `fix/e148-ipi-stride` (`bdb3347`) with node 24
(/opt/node24). Do **not** set `OMEMU_IMG_QUIET=1` for `run_gpu_wheel`: its "drawing ended" checks read the frames
OM-Emu skips while the GPU background is on (`FMT_UNMODELLED`); use it only to look at OSD frames.
