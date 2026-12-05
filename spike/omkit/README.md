# Spike: Caduceus features as OMKit modules (2026-12-05)

Technical spike, not a release. **OM-Emu and host tests only; nothing here has run on a camera.** Nothing in this
folder is used by the Caduceus build, its installer or its releases. Findings, comparison and recommendation:
[research/OM5II-OMKIT-SPIKE-2026-12-05.md](../../research/OM5II-OMKIT-SPIKE-2026-12-05.md).

## What is here

| Path | What |
|---|---|
| `OMKIT_PIN` | the OMKit commit everything is built against (`necrostaz/omkit` `cc55893`, release 0.2.0 + docs) |
| `patches/0001-*.patch` | the one change to OMKit, written as an upstream contribution: a core **screen timeout service** (API 21). The driver declares the nine places of E148 1.1 that arm the Picture Mode screen's 8 s timer, checks all of them before writing any, writes only the immediates through the uncached alias under the firmware lock, and core gives the camera's own time back if the owning module fails to start. Host tests: `driver: uitime`, `core: ui` |
| `modules/cadpmto/` | **CADPMTO**, Caduceus's "Picture Mode stays open 30 s" (`firmware/om5ii/pm_timeout.py`, card entries `pm_timeout_0..8`) as an OMKit module. It writes no firmware memory; it asks core |
| `build.sh` | clones OMKit at the pin, applies the patch, builds `CORE.BIN` (release kind) and `CADPMTO.OMM`, makes two card folders (`card-on`, `card-off`) |
| `apply_loader.py` | applies OMKit's own `patch.json` (its loader) to the stock main component **for OM-Emu**, checking OMKit's recorded hashes. It writes no update file |
| `emu/run_pmto.py`, `emu/pm_timer.mjs` | the OM-Emu cases, run through `tools/dev/sess.mjs` |

## Reproduce

```sh
bash OMKit/toolchain/build-toolchain.sh          # OMKit's MN10300 GCC 13.3 / binutils 2.45 (about 7 min on 4 CPUs)
python3 tools/fetch_stock.py E148                # in generated/stock/
python3 spike/omkit/apply_loader.py OMKIT_CHECKOUT generated/stock/OLY_E_148_1100_0000_0000.BIN generated/spike/img
sh spike/omkit/build.sh generated/spike/build
python3 spike/omkit/emu/run_pmto.py --emu OM_EMU --img generated/spike/img --build generated/spike/build \
    --out generated/spike/emu/NEW
```

OM-Emu `xulfr/om-emu` `fix/e148-ipi-stride` (`bdb3347`), node 24.

## Results (2026-12-05)

Builds: `CORE.BIN` `052f8611…40f1` (130,176 bytes, OMKit core 1.46 + the patch, `BUILD_ID=spike`),
`CADPMTO.OMM` `aee73576…baba` (940 bytes). OMKit's loader image reproduces OMKit's recorded main payload
`7fd53be3…4f95` exactly.

| Case | Picture Mode after 10 / 20 / 32 s idle | Timer armed with | Nine places at the end | Core's log |
|---|---|---|---|---|
| `stock` (no loader) | closed / closed / closed | 8000 ms | all 8000 | — |
| `omkit-module-off` (OMKit loader + core, `CADPMTO = off`) | closed / closed / closed | 8000 ms | all 8000 | `modules: 0 running` |
| `omkit-cadpmto` | **open / open** / closed | **30000 ms** | all 30000 | `ui: CADPMTO: screen 1 stays open 30000 ms` |
| `omkit-cadpmto-tampered` (one place pre-set to 12345 ms) | closed / closed / closed | 8000 ms | 8 × 8000, 1 × 12345 (nothing written) | `timeout not set, code -2` … `module_init returned 2, unloaded` |

Also checked on the real stock image (host program over the expanded main): the driver's place check accepts all nine
places, and its write changes exactly the 18 bytes Caduceus's own `pm_timeout_0..8` entries change.

OMKit host tests with the patch: release 35/35 and debug 63/63 groups ok (the module loader and firmware symbol
checks included).

### What OM-Emu does not show

OM-Emu does not run `FastEndCb` (the hook body is called the way its trampoline would), has no caches, no second or
third CPU and no DbgSup. OMKit's optics layer was switched off (`[optics] layer = off`) because OM-Emu does not model
its worker task. `PRE` sets the section word OMKit's loader waits for, and puts back the eight stock bytes at
`0x608442e6` that `sess.mjs --loader` stubs (OMKit's core checks them). Not a camera result.
