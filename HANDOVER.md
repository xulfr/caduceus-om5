# OM-5 firmware development handover

## Camera baseline

- **v0.2.0-alpha1, OM-5 Mark II 1.1**: the owner reports the candidate from c3bc45c works perfectly (20 November). See [release notes and package checksum](releases/v0.2.0-alpha1/README.md).

- Alpha11 booted on the owner’s OM-5 Mark II (E148, stock 1.1). The owner confirmed
  the ND32/64 CP carousel icons and that Monochrome Color Filter stays open and
  accepts dial changes. The stock filter page has a blank centre.
  [Alpha11 camera report](research/OM5II-ALPHA11-CAMERA-2026-11-16.md).
- Alpha12 is the current experimental build. The owner reports that the remaining
  Monochrome Color Filter graphic issue is fixed. [Alpha12 camera findings](releases/v0.1.0-alpha12/README.md).
- Alpha10 had empty CP icons and restarted on the filter page.
  The out-of-range `0xffff` image lookup remains the leading hypothesis for that restart.
  [Alpha10 camera report](research/OM5II-ALPHA10-CAMERA-2026-11-17.md) and
  [static analysis](research/OM5II-MONO-FILTER-CP-2026-11-17.md#alpha11-follow-up).

## Alpha12 (merged to `main`)

- Restores the swatches, selection outline and centre colour via the armed filter
  paint hook at `0x610d9bc0`. Reuses the existing pen functions and invalidates
  child 3 in `pg_axis` while the Color Filter page is active.
- Preserves alpha11’s stock word image `0x107e` and native layout. The ring painter
  uses a 44-byte call frame and makes pen calls. The “Level” label remains postponed.
  The native filter header, “Vivid” word, and level stay visible.
- Package SHA-256 `cddd7a1f1320e7680bec9e8430e25c69857c2f4bf764e571d6bfffb775acd3fa`.
  The installer retains `camera_tested: false` and its acknowledgement pending
  a per-step report with the flashed package hash. [Manifest](releases/v0.1.0-alpha12/patch.json),
  [results](tests/alpha12-results.json), and [build audit](tests/alpha12-build-audit.json).

## Original OM-5 builder (`claude/tender-pascal-momfaz`)

- `patches/ports/om-5-i-from-ii/build.py` now uses the alpha12 donor (`firmware/om5ii`). The tester page no longer
  pins the alpha2 revision. The transplant repacks main with the donor's `stock-page` stream-length rule.
- Not yet built from OM's files. Pre-alpha 2 needs a first reference `build.json` before a checksum can be
  published. Any repack span or length fault from the E144 edits will show up there. [Tester page](docs/OM5_PREALPHA.md).

- **Pre-alpha 1 failed on a tester's original OM-5** (17 Nov 2026): black screen, silent. OM's 1.2 was restored
  from the card. The alpha2 donor's startup defect and the transplant itself are both possible causes.
  [Report](research/OM5I-PREALPHA1-CAMERA-2026-11-17.md).

## v0.2.0 development (`claude/sharp-cray-0up4d3`, fixes on `claude/wizardly-feynman-wejd65`)

- Plan: [docs/V0.2.0-PLAN.md](docs/V0.2.0-PLAN.md).
- **Camera, 2026-11-20, dev package `4f7aeb6c…4636`: boots and works** (owner). Black / White work in pictures but,
  like the tints, reach live view only after a half-press; labels still too large, hint text overflowed; "all" on a
  tint axis still selectable but only one colour moves. The same source plus cg1 (`f7f1db5d…2c51`) boot-looped after an unchecked card copy;
  its cause is uncertain. **Owner: colour grain shelved; this branch is the base for the next alpha.**
  [Report](research/OM5II-DEV4F7A-CAMERA-2026-11-20.md), cg1 report on `claude/cp-grain-experiment`.
- **Camera, 2026-11-20, package `0565540a…de73`: works** (labels, live view). The first flash attempt failed (file on
  the card not SHA-checked; suspected copy corruption, unconfirmed); the second, after a SHA-256 check, worked. The cg1
  boot loop was also flashed unchecked, so its cause is not certain. Remaining: Highlight Tint showed nothing; the
  colour wheel's selected-colour swatch changed every second colour; "Bl/Wh" drawn over OM's "Hi/Sh INFO".
  [Report and fixes](research/OM5II-DEV0565-CAMERA-2026-11-20.md) (dev package `9b14e1ce…95c9`, not flashed).
- **Fixes since (emulator only, not flashed):** Bl / Wh title images from OM's glyphs + OM's own ±n images + "Bl/Wh
  INFO" hint ([tone page note](research/OM5II-TONE-PAGE-2026-11-19.md)); live view: `gs_hook` makes each gamma-stage
  cache miss once after Black / White or tint tables change ([note](research/OM5II-LIVEVIEW-GAMMA-CACHE-2026-11-20.md)).
- **Camera, 2026-11-19, package `7d611008…1c7f`:** boots; split tone works; Black / White then UI only; no colour
  grain. [Report](research/OM5II-V020DEV-CAMERA-2026-11-19.md).
- **Fixes on `claude/wizardly-feynman-wejd65`** (dev package `4f7aeb6c…4636`): Black / White into the split-tone
  R/G/B delta tables ([note](research/OM5II-BLACKS-WHITES-2026-11-18.md)); Picture Mode open 30 s after the last
  input (`firmware/om5ii/pm_timeout.py`); Color Profile grain removed (owner; [note](research/OM5II-CP-GRAIN-2026-11-18.md)).
- Tone page and old split tone (superseded by the parity work below): [tone page](research/OM5II-TONE-PAGE-2026-11-19.md),
  [split tone](research/OM5II-SPLIT-TONE-2026-11-19.md).
- At `c3bc45c` the linker leaves 15 bytes in ext2 before the WB gate, 16 in ext7, and 18 in ext8 before the WB helper.
  The build also uses the FF tails of sections 3 and 9. The 15 new descriptors are built in the heap at arming.
- Clarity is blocked on the Soft Focus weight getter. Free space is nearly gone (see [the plan](docs/V0.2.0-PLAN.md)).
- `firmware/om5ii` here is not the alpha12 source; use `main` for E144 work.

## Background arming and the card block (branch `ccr-568c4ae0-gogwt3`, 2026-11-27, emulator only)

- **Owner priority:** fast start-up and no half-press. `boot.s` hooks `FastEndCb` (`0x601b1362`, OMKit's site),
  which only creates a low-priority task. The task waits for `0xa26e2694`, allocates P, reads `LOOKS.BIN` and then
  `OM5MOD/CADUCEUS.BIN`. The settings-writing refresh stays at the first half-press. OK held at switch-on skips it.
  **This replaces alpha7's "nothing before the first half-press" rule**, so it needs a careful camera check of
  start-up (with and without a card, Wi-Fi, USB, sleep).
  [Note](research/OM5II-BACKGROUND-ARM-2026-11-27.md).
- **Card block:** the page graphics (about 1 KB) moved to `CADUCEUS.BIN`, loaded into the unused DRAM gap past
  resource record 0 (`0xa3700000`, OMKit's camera-tested arena) and checked against the build.
  `patch.py` / `mkrelease.py` ship it. [Note](research/OM5II-CARD-BLOCK-2026-11-27.md).

## OM-3 parity (branch `ccr-5dce7df2-ncxvfm`, from `ccr-6992778b-4fybdu`; 2026-11-28/29, emulator only)

Roadmap and status per item: [docs/OM3-PARITY-ROADMAP.md](docs/OM3-PARITY-ROADMAP.md). Nothing here is camera-tested.

- **Phase 1, GPU probe g1 (built 2026-11-29, branch `claude/cool-cray-xzbn1p`, emulator only):** OMKit's Color/Vivid
  wheel and a tone curve (tone row; the CPU curve's own shape) drawn by the camera's graphics engine, only with `OM5MOD/GPU.ON` on the card (`1`: under the CPU wheel, with
  calibration marks; `2`: the GPU drawing alone). Static hooks: item words 5374 / 5375 / 5029 and the C3D entry
  `0x60ccf4f7` (`gpu.s`: section 5 and section 2's tail; room from moving `gfx_bar` / `gtab_col` to the block).
  Renderer: OMKit's C, compiled with GCC 13.3.0 and committed as `cardblock/gpu_wheel.s` (`tools/mkgpuwheel.py --check`). `run_gpu_wheel` 23/23: the GUI
  orders the drawing; an OpenVG stand-in bench checks the picture; Split toning turns it off. CPU 1 and the GPU are
  camera-only. [Note and camera checklist](research/OM5II-GPU-PROBE-G1-2026-11-29.md).
- **Phase 2 (done):** wheel keys as v0.41 (`run_wheel_keys`); **H / S / L bar** under the wheel and the tone page's
  **five values in one top line** (Bl Sh Mid Hi Wh, OM's groups moved, the two off-page values drawn with OM's own
  pictures and grey palette map) ([note](research/OM5II-TONE-TOP-LINE-2026-11-29.md)); **"*" changed marks** in the
  column (WB row too), drawn by our pages only: on the mode / slider rows' OM pages they are missing until the focus
  returns. **Owner, 2026-11-29: leave it so** (no run-time store into the image)
  ([note](research/OM5II-CHANGED-MARKS-2026-11-29.md)).
- **Phase 3 (done):** Split toning row, strength 0–10, Tone Balance, own icon and hint; Midtone cleared.
  [Note](research/OM5II-SPLIT-TONE-ROW-2026-11-28.md).
- **Phase 4 (done):** RGB curves and Color Mix rows (engines in the card block), Sharpness −5..+2, WB Compensation
  row (OK / dial open OM's grid editor; the row's page now previews the shift, "B1 G2").
  [RGB storage](research/OM5II-RGB-CURVES-STORAGE-2026-11-28.md), [Sharpness / Mix trace](research/OM5II-SHARPNESS-COLORMIX-TRACE-2026-11-28.md),
  [WB row](research/OM5II-WB-COMP-ROW-2026-11-28.md).
- **2026-11-29 work is card block only** (`hslbar.s`, `toneline.s`, `stars.s`, `wbprev.s`); the flash image is
  byte-identical to `ccr-6992778b-4fybdu`'s (`layout.ld` symbols and `.global fl_preset` only).
- **Flash room:** section 7 has 142 bytes since dev12 (moved strings), the other pre-arm sections 0..7; sections 3, 9 and 10 are armed-only (`run_emulator unarmed-delete`). New code
  goes to `CADUCEUS.BIN` behind pre-arm-safe stubs. The section-1 end raise would need a camera probe
  ([nsud notes](research/OM5II-NSUD-NOTES-ROOM-GOTCHAS-2026-11-28.md)).
- **Open:** look compatibility (#4): the owner says wait. Camera test of the whole parity set (GPU probe included)
  once the features are finished.
- **Validation of `5792bf6` (emulator only, 2026-11-29):** `check.py full` passed (71 host tests, 3 skips: two need the
  OM-3 checkout, one E144 paths; strict build; emulator suite; build audit); static rules pass; dedicated
  runners pass (GPU 23/23, page graphics 26/26, WB row 12/12, changed marks 5/5, tone icons 27/27, wheel keys, RGB,
  Mix, Sharpness, B&W tint, profile rows / icons, mono filter, look defaults, boot arm) except the pre-existing
  `run_ui_activity` `idle` (fails on `main` too).

## Card-only loader study (branch `claude/peaceful-hopper-qw5fzk`, 2026-12-03, research only)

- Phase 1 done; **owner approved Phase 2 (2026-12-03)**: base option, no OK-held bypass, run-time image writes (note §6). Every dev14 hook and UI table is stock until arming, so it can be
  installed at run time from `CADUCEUS.BIN`. Stock reads the 111 / 1710 / 2228 schema during start-up (new OM-Emu trace), so that
  data (6.8 KB), the resources and the loader stay flashed as a stable base. Without the card: stock plus selectable profiles.
  7 hook sites cross a 16-byte line and need re-siting first. [Note and decisions](research/OM5II-CARD-ONLY-LOADER-2026-12-03.md).

## Look defaults (merged, PR #14; emulator only)

- Hold OK returns a look slot's values to the look, and the Reset OK Hold hint follows the look
  ([note](research/OM5II-LOOK-DEFAULTS-2026-11-27.md)). More room: [options](research/OM5II-CARD-CODE-OPTIONS-2026-11-27.md).

## Current priorities (owner, 2026-11-20)

1. **Intermittent boot loop on `0565540a`**. Power cycling recovers it. The old gamma hook demonstrably entered
   section 8 before checking readiness. The candidate keeps the unarmed gamma path in section 2 and the tone-view
   gate in section 7. The cause of the physical reset remains unconfirmed.
   [Comparison and boot evidence](research/OM5II-DEV0565-CAMERA-2026-11-20.md#startup-comparison-and-wheel-fix-2026-11-20-emulator-only).
2. Colour grain is shelved. The separate split-tone row is abandoned. Keep this work on
   `claude/wizardly-feynman-wejd65`. Main is the alpha12 donor for the original OM-5.

## Next camera checks

- **v0.3.0-dev1 on the camera, 2026-11-29 (owner):** stage 1 (no `GPU.ON`) success, no boot loop; stage 2: no GPU
  drawing until the switch became `OM5MOD/GPU.TXT` (dev2's line: `GPU.ON` not opened). **dev3: the GPU wheel and curve
  draw on the camera** (17/17 frames), at x 420..676, y 112..368; issues (up from Split toning, Color Creator's labels,
  size) fixed in dev4 (card block only, emulator-checked). [Report](research/OM5II-V030DEV1-CAMERA-2026-11-29.md).
- Continue from [docs/NEXT-SESSION-2026-11-29.md](docs/NEXT-SESSION-2026-11-29.md).
- **dev6..dev9 (card file swaps, package `14bc6041…cbef`; not camera-tested):** dev6 RGB curves + Color Mix on the
  GPU, dev7 Split toning on the GPU, dev8 colour-cell H / S / L strip + Split toning strip, dev9 WB Compensation grid on
  the GPU (every Color Profile row with a graphic). dev9's `CADUCEUS.BIN` `d0bdf822…d50c` holds them all;
  `run_gpu_wheel` 55/55, page graphics 26/26, RGB / Mix / WB rows pass.
  [Note](research/OM5II-GPU-PARITY-DEV6-9-2026-11-29.md), releases/v0.3.0-dev6..dev9.
- **Camera, 2026-12-02 (owner): dev9 and dev10 boot and work**, every GPU drawing present. dev10 flashed briefly
  Color Mix → Shading and WB → Contrast (the GUI ending the Color Creator background); `GPU.TXT` 1 overlapped the
  CPU drawings; raising the EVF on the Color Profile pages drops to the shooting screen (stock behaviour unknown).
  [Note](research/OM5II-GPU-BACKGROUND-KEEP-2026-12-02.md).
- **Camera, 2026-12-02 (owner, dev11):** only the flash back to the carousel is left (accepted). Asked for: consistent
  "*" marks (the carousel too), a whole-profile Hold OK reset on the carousel, OM's own WB grid in OM's place, MENU in
  the grid back to the WB row, names for the rows.
- **dev14 (card block only; not camera-tested; from dev13):** owner, 2026-12-03: no `GPU.TXT` means the GPU
  drawings are **on** (`gpu_init` diag 0x22); `GPU.TXT` is debug only (`0` off, `1` diagnostic CPU overlap, other
  values on). Same firmware package as dev13 (`bebe5651…c7a8`); only `OM5MOD/CADUCEUS.BIN` changes (re-cut `c275b79b…4af1`: Hold OK to the look in OM's WB grid and on
  Shading / Sharpness / Contrast; no false tone / profile "*" on the RGB row (P+9 no-alias flag); targeted OM-Emu sessions only, runners deferred by the owner to the next round).
  `run_gpu_wheel` 65/65 (new `default-on`); test cards that read CPU frames now carry `GPU.TXT` 0. To become
  v0.3.0-alpha1 once camera-checked. [releases/v0.3.0-dev14](releases/v0.3.0-dev14/README.md).
- **dev13 (a reflash; not camera-tested; branch `ccr-72c5bab3-viko4n`, from dev12):** owner, 2026-12-03: looks on
  **INFO** instead of the trash button (trash hook removed, stock again), and a **film roll** on the Color Profile
  carousel: a cassette in the look's colour with its number, the film with the look's name, "[INFO] Next look"
  (GPU, modes 13 / 14; item 111's branch word → `gv_mode` in section 7, room from the trash hook). With looks loaded
  the mode row keeps the Color Creator background on (the carousel flash should be gone coming up from the wheel).
  `check.py full` passed 2026-12-03 (75 tests, 3 skips; strict build; emulator; audit); `run_gpu_wheel` 64/64;
  other runners pass except the pre-existing `run_ui_activity` `idle`. To be released as v0.3.0-alpha1 instead of dev12's duplicate on `claude/v0.3.0-alpha1` once camera-checked.
  [Note](research/OM5II-DEV13-FILM-ROLL-2026-12-03.md), [releases/v0.3.0-dev13](releases/v0.3.0-dev13/README.md).
- **dev12 (a reflash; not camera-tested):** room in sections 7 / 2b (the colour page's title strings and `hl_reset`
  moved), then `col_paint` (the column's paint method: "*" on every repaint), `def_hook`'s tail (the carousel's
  Reset hint sees our rows), `row_match` (the WB return). Card block: `cp_reset` on OK held on the carousel, OM's WB
  grid pictures at OM's places (GPU blank on that row), page titles, a Mix / WB "*" fix. Section 7 has 142 bytes
  free. [Note](research/OM5II-DEV12-PROFILE-UI-2026-12-02.md), [releases/v0.3.0-dev12](releases/v0.3.0-dev12/README.md).
  Package `8e02e5d5…ebed`; `check.py full` passed 2026-12-03. After MENU from the grid, the GPU is not re-published
  until the focus moves (mode 0; the CPU grid shows). Open: OM's own carousel reset after ours (not modelled).
- **dev11 (card files only, package as dev10; not camera-tested):** the release writes `GPU.TXT` = `2`; the status
  line only with `1`; `gpu_keep` (from `sharp_knob_b`) keeps the background on the Shading / Sharpness / Contrast
  rows (blank mode 11 / 12). The mode row still ends it (no hook, no flash room). `run_gpu_wheel` 60/60;
  `check.py full` passed (75 tests, 3 skips).
  [releases/v0.3.0-dev11](releases/v0.3.0-dev11/README.md).
- **dev10 (a reflash; resources only; boots, owner 2026-12-02):** graphic column icons for Split toning, RGB curves and
  Color Mix (`tools/mkcolicons.py`, swapped in place at the same packed size: record 0 has 3 bytes of room). Package
  `70f754df…15c6`, card block as dev9. `check.py full` passed (75 tests, 3 skips), page graphics 26/26, profile icons.
  [releases/v0.3.0-dev10](releases/v0.3.0-dev10/README.md). `patch.py` with no `--release` now skips `-dev`
  candidates (default v0.2.0-alpha1 again).
- **Candidate v0.3.0-dev1 (OM-3 parity set + GPU probe):** package
  `14bc6041…cbef`, `CADUCEUS.BIN` `7b3d2588…707a`. Stages (without `GPU.ON`, then `1` with photos, then `2`) and
  checksums: [releases/v0.3.0-dev1](releases/v0.3.0-dev1/README.md). Everything since alpha1 is untested on a camera.

- **E148 1.1 alpha1 `c3bc45c`, owner reports overall success**. Verify the SHA-256 of **the file on the card** before flashing:
  `2b3fd53ce24433edb662036a29e1f4ea3988c61f9a15d681f0998ebe7b4a21e6`.
  The owner confirmed `9b14e1ce…95c9` was never flashed.
- Candidate validation: `check.py full` passed (48 host tests passed, one E144-only skip, strict build,
  19/19 emulator cases and build audit). Tone/tint 14/14, page graphics 11/11, startup fault injection
  and the no-half-press PC trace passed. Firmware behaviour is emulator only.
- Record successful and failed starts, the mode at shutdown, and any power-cycle recovery. Check live view
  after Black / White and tint edits and after clearing them. Record whether a half-press was needed.
- On the wheel, check the INFO label in both groups, all three trash positions in each, and the 12-colour
  swatch. Check Highlight Tint on a bright subject and the Bl/Wh hint on the tone page.
- Prior checks still open include Black / White in JPEGs at both limits and zero, the 30-second Picture Mode
  timeout versus 8 seconds elsewhere, and persistence across Reset, C1–C5 and power-off.

1. Capture per-step filter and CP results with the installed package SHA-256.
   [Checklist](docs/FIRST_FLASH.md#alpha12-camera-checks).
2. Per-profile WB, JPEG colour output and ND exposure still need documented camera checks.

## Development

- Tools: GNU `mn10300-elf` binutils 2.42, OM-Emu `xulfr/om-emu` branch `fix/e148-ipi-stride` (`bdb3347`; runs on
  node 24), the official E148 1.1 file (SHA-256 starts `9de5d77e`, `tools/fetch_stock.py E148`).
- Ghidra: `python3 tools/ghidra/cache.py ensure` restores the analysed E148 project in under a minute
  ([workflow](tools/ghidra/README.md)); cross-body questions go to the Atlas workbench (AGENTS.md).
  [Ghidra findings](research/OM5II-GHIDRA-FINDINGS-2026-11-18.md), [heap](research/OM5II-HEAP-ALLOCATOR-2026-11-18.md);
  the Soft Focus weight getter (Clarity) is still unidentified.
- [AGENTS.md](AGENTS.md), [docs/INDEX.md](docs/INDEX.md), [docs/TESTING.md](docs/TESTING.md). The owner performs all
  camera updates.
