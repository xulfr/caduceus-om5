# Caduceus on OMKit

Caduceus features as OMKit modules, on OMKit's own loader and core
([conversion roadmap](../docs/OMKIT-CONVERSION-ROADMAP.md), phase 1). **OM-Emu and host tests only; nothing here has run
on a camera.** Nothing in this folder is used by the legacy Caduceus build, its installer or its releases. The
evidence and the decision behind it: [the OMKit spike](../research/OM5II-OMKIT-SPIKE-2026-12-05.md).

## Layout

| Path | What |
|---|---|
| `OMKIT_PIN` | the upstream commit everything is built on (`necrostaz/omkit` `cc55893`, release 0.2.0 + docs) |
| `patches/NNNN-*.patch` | the `git am` queue on top of the pin. Each patch is written as an upstream contribution (OMKit's style, its host tests) and leaves the queue once upstream has it. None has been submitted yet |
| `modules/<name>/` | one folder per Caduceus module (`*.c`, `*.h`, `VERSION`). Only OMKit's public SDK headers; no firmware addresses (`tests/test_omkit_layout.py` checks both) |
| `cards/<name>.ini` | `OMKIT.INI` for an OM-Emu card folder `card-<name>`; each names every module |
| `expected.json` | the pin, the queue and the SHA-256 of `CORE.BIN` and every module, for `build.py --check` |
| `build.py` | checks out the pin, applies the queue, builds core (release, `BUILD_ID=caduceus`) and every module, makes the card folders |
| `apply_loader.py` | applies OMKit's own loader `patch.json` to the stock main component **for OM-Emu**, checking OMKit's recorded hashes. It writes nothing a camera can install |
| `emu/` | the OM-Emu cases, run through `tools/dev/sess.mjs` |

## Patches

| # | What | Host tests |
|---|---|---|
| 0001 | core **screen timeout service** (API 21). On E148 1.1 the driver declares the nine places that arm the Picture Mode screen's 8 s timer, checks all of them before writing any, writes only the immediates through the uncached alias under the firmware lock; core gives the camera's own time back if the owning module fails to start | `driver: uitime`, `core: ui` |
| 0002 | ISP **sector shifts** part (API 22): an `ISPB` with present bit 5 replaces only the hue shift and luma addition of each sector record, over the records the camera's colour builder made (for example a colour profile's 12 saturations) | `driver: ispshift` |
| 0003 | ISP **camera gamma** (API 23): `isp_camera_gamma` gives the ISP owner the camera's own gamma R, G, B of the last live view or still job, with an id that changes when the camera uses other tables; the base for curves over the camera's | `core: all` |

## Modules

| Module | Caduceus feature | Uses |
|---|---|---|
| `CADPMTO` | Picture Mode stays open 30 s after the last input (legacy: `firmware/om5ii/pm_timeout.py`). `[CADPMTO] timeout = 0..32` s | `ui_timeout` (patch 0001) |
| `CADCOLOR` | the colour engine over CREATPRF's Color Profiles: Hue and Lightness of the 12 colours (legacy `hsl.s` `builder_hook`), Color Mix (legacy `mix.s`), shadow / midtone / highlight tints, Tone Balance, Blacks and Whites (legacy `st_tint`, over the camera's gamma). `[CADCOLOR] cpN_hue`, `cpN_light` (12), `cpN_mix` (6), `cpN_tints` (colour, strength × 3), `cpN_balance`, `cpN_blacks`, `cpN_whites`, `scope`. Owns the ISP service (excludes FILMLOOK) | ISP service; sector shifts (0002); camera gamma (0003); matrix and gamma parts |
| `CREATPRF` (upstream, unchanged, `UPSTREAM_MODULES`) | Color Profile 1..3 and Monochrome Profile 1..3 as picture modes, their saturations, tone, sharpness, contrast, filters | profile service |

## Build and check

Needs OMKit's MN10300 toolchain (GCC 13.3 / binutils 2.45: `toolchain/build-toolchain.sh` in an OMKit checkout,
about 7 minutes on 4 CPUs, installed at `~/opt/mn10300`), git and network access to OMKit (or `OMKIT_SRC=<local
clone>`). The emulator cases also need the official E148 1.1 file and OM-Emu `xulfr/om-emu` `fix/e148-ipi-stride`
(`bdb3347`, node 24).

```sh
OM5_STOCK=generated/stock/OLY_E_148_1100_0000_0000.BIN OM_EMU_DIR=OM_EMU python3 scripts/check.py omkit
```

That runs, in `generated/workflow-omkit/`: OMKit's host tests (both build kinds) with the queue applied, the build
checked against `expected.json`, OMKit's loader on the stock image, and the OM-Emu cases. `check.py full` runs the
same after the legacy checks. By hand:

```sh
python3 omkit/build.py OUT [--test] [--check] [--write-expected]
python3 omkit/apply_loader.py OUT/OMKit generated/stock/OLY_E_148_1100_0000_0000.BIN OUT/img
python3 omkit/emu/run_pmto.py --emu OM_EMU --img OUT/img --build OUT --out OUT/emu
```

After changing a patch or a module, run `build.py --write-expected` and commit the new `expected.json` with it.

## Results (2026-12-05)

`CORE.BIN` `5eb57933…8663` (130,176 bytes), `CADPMTO.OMM` `aee73576…baba` (940 bytes), reproduced from two fresh
checkouts of upstream. OMKit's loader image reproduces OMKit's recorded main payload `7fd53be3…`. OMKit host tests
with the queue: release 35 ok, debug 63 ok.

| Case | Picture Mode after 10 / 20 / 32 s idle | Timer armed with | Nine places at the end | Core's log |
|---|---|---|---|---|
| `stock` (no loader) | closed / closed / closed | 8000 ms | all 8000 | — |
| `omkit-module-off` (`CADPMTO = off`) | closed / closed / closed | 8000 ms | all 8000 | `modules: 0 running` |
| `omkit-cadpmto` | **open / open** / closed | **30000 ms** | all 30000 | `ui: CADPMTO: screen 1 stays open 30000 ms` |
| `omkit-cadpmto-tampered` (one place pre-set to 12345 ms) | closed / closed / closed | 8000 ms | 8 × 8000, 1 × 12345 (nothing written) | `timeout not set, code -2` … `module_init returned 2, unloaded` |

The driver's place check also accepts all nine places of the real stock image, and its write changes exactly the 18
bytes the legacy `pm_timeout_0..8` entries change (static).

### What OM-Emu does not show

OM-Emu does not run `FastEndCb` (the hook body is called the way its trampoline would), has no caches, no second or
third CPU and no DbgSup. OMKit's optics layer is off in the cards (`[optics] layer = off`) because OM-Emu does not
model its worker task. `pm_timer.mjs` (PRE) sets the section word OMKit's loader waits for, and puts back the eight
stock bytes at `0x608442e6` that `sess.mjs --loader` stubs (OMKit's core checks them). Not a camera result.
