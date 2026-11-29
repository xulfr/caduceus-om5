# Next session (written 2026-11-29, end of the GPU probe session)

Branch `claude/cool-cray-xzbn1p` (caduceus-om5). Read AGENTS.md, HANDOVER.md, then
research/OM5II-V030DEV1-CAMERA-2026-11-29.md (camera results dev1..dev5) and research/OM5II-GPU-PROBE-G1-2026-11-29.md.

State:
- Camera (owner): v0.3.0-dev5 works. Firmware package 14bc6041…cbef unchanged since dev1; every dev2..dev6 step is a
  card-file swap (OM5MOD/CADUCEUS.BIN; switch OM5MOD/GPU.TXT = 1 marks+CPU drawing / 2 GPU alone). The GPU wheel and
  tone curve draw on the camera (surface at x 420..676, y 112..368).
- dev6 (WIP, committed b11843b, NOT packaged, NOT camera-tested): RGB curves row (channel curve in its colour) and
  Color Mix row (OM-3 circle, three spokes) on the GPU. Regression runners were started on generated/strict4 and not
  read: re-run run_gpu_wheel, run_rgb_row, run_colour_mix, run_page_graphics, run_wb_row (rgb_gvals was split into
  rgb_gpts + name drawing). Add run_gpu_wheel checks for the RGB and Mix rows (sessions: OPEN + 'down'x4 'main+2';
  OPEN + 'down'x5 'main+3 sub+2'; expect modes 3 / 5, SH_CUR channel+1, Mix SH_VALS 0x3e).
- Then package: tools/mkrelease.py v0.3.0-dev6 generated/strict4 STOCK; README as dev5's; zip OM5MOD/CADUCEUS.BIN +
  GPU.TXT and SEND THE ZIP TO THE OWNER (they want downloads every build, plus exact copy/test/photo steps).

Next work (docs/OM3-PARITY-ROADMAP.md "Next, from the owner's OM-3 photos"):
1. Split toning on the GPU (item 5374 on the Split row; gpu_item now switches off there): OM-3 look = 12-gon with hue
   gradient fading to white at the centre, tint point in the middle, "Color" above, "Tint" below.
2. Colour cells in the H/S/L and Split toning strips (OSD palette blocks; cardblock/hslbar.s).
3. Graphic column icons (firmware change, reflash; tools/oly_ui_bitmap.py).
4. Owner decisions: GPU on by default (firmware change); remove the diagnostic status line (gpu_status in gfx_wheel).

Tooling notes: GCC 13.3 mn10300 (C only) built from GNU tarball into ~/mn10300-gcc (tools/mkgpuwheel.py, committed
gpu_wheel.s); binutils 2.42 ~/mn10300; OM-Emu xulfr/om-emu fix/e148-ipi-stride with node 24 (/opt/node24);
tools/dev/om-emu-img-quiet.patch + OMEMU_IMG_QUIET=1 to see OSD frames while the GPU surface is on. Camera-found rules:
the camera did not open a 2-letter-extension file (GPU.ON); OM's item handlers run before our pages switch axis /
before the colour editor exists; Color Creator's own page is the direct screen's child 6.
