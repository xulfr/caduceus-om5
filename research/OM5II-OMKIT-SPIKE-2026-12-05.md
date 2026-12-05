# Caduceus on OMKit: technical spike (2026-12-05)

Branch `ccr-d6bfafc5-ozb9od`. **No build change to Caduceus, no flashing, nothing camera-tested.** The proof of concept
lives in [spike/omkit/](../spike/omkit/README.md) and is not used by the Caduceus build or installer.

The question: can OMKit's loader, core, driver and SDK be the foundation for Caduceus on the OM-5 Mark II (E148 1.1),
with Caduceus features as OMKit modules, instead of Caduceus keeping its own card-only loader?

## Evidence used, and how it is labelled

| Label | Meaning | Where it came from |
|---|---|---|
| **code** | read in source | OMKit `necrostaz/omkit` `cc55893` (release 0.2.0 + docs); Caduceus `447ae54` (v0.4.0-dev3) |
| **static** | E148 1.1 firmware read without running it | the official file (SHA-256 `9de5d77e…d637`), checked with a host program over the expanded main image |
| **emu** | OM-Emu `xulfr/om-emu` `fix/e148-ipi-stride` `bdb3347` | runs made for this spike; no caches, no CPU 1 / 2, no DbgSup, no real `FastEndCb` |
| **camera (OMKit)** | the OMKit developers' report about their own camera | OMKit docs; one developers' camera, counts of starts not published, not reproduced here |
| **camera (Caduceus)** | the owner's report | this repository's handover and diagnosis notes |
| **inference** | reasoning from the above, not checked | marked where it is used |

Nothing in this note is camera-tested. Nothing here was flashed.

## Answer in short

1. **The loader is not the obstacle; the settings model is.** OMKit's loader and Caduceus's card-only loader are the
   same design at the same site (`FastEndCb` `0x601b1362`, priority-66 task, the same DRAM gap, the same uncached
   one-byte-at-a-time hook writes). They cannot both be installed: same site, same section 2 tail, overlapping memory.
   The real difference is what each flashes besides the loader. OMKit flashes nothing else, because its rule is
   "the camera's stored settings stay stock" and its profiles are virtual (the camera stores Natural). Caduceus
   flashes 6.8 KB of settings-schema data, because it stores Color / Monochrome Profiles natively (raw 111 = 11 / 12,
   903 / 989, Sharpness −5..+2, Live ND 5 / 6), and stock start-up reads those tables between 0.375 s and 2.9 s, before
   any card loader can run (emu trace, [card-only loader note §3.2](OM5II-CARD-ONLY-LOADER-2026-12-03.md)).
2. **OMKit modules cannot carry Caduceus's patch logic as it is.** OMKit modules never install hooks or touch firmware
   memory; a new firmware integration is a new event or service in OMKit's core and driver (C, firmware addresses only
   in the driver). Caduceus's 28 hooks and 42 run-time data entries, written as MN10300 assembly against a fixed
   address and its own state block, would be rewritten as OMKit driver services, not copied.
3. **They already overlap heavily.** OMKit's CREATPRF owns the same six hidden profiles. Caduceus's `c3d_hook` is
   OMKit's `C3D_SITE` (`0x60ccf4f7`, the same address). `hook_str` (`0x60d52ed5`) is 6 bytes from an OMKit site
   (`0x60d52edb`), the Sharpness row hooks (`0x60e4b030`, `0x60e4b0a1`) are 19 bytes from OMKit's (`0x60e4b043`,
   `0x60e4b0b4`), and Caduceus's ISP-builder hooks (`0x603e6974`..`0x603e8ff3`) share a function area with OMKit's
   ISP hook (`0x603e8fba`) (static: addresses from both sources). Caduceus also already carries copied OMKit code
   (NOTICE: `gpu_wheel.c` from OMKit's `editor.c`, the OpenVG thunks). Two projects maintain the same firmware
   integration for the same body.
4. **The proof of concept works in OM-Emu.** Caduceus's "Picture Mode stays open 30 s" runs as an OMKit module
   (CADPMTO) through a new core service written as an upstream contribution. OMKit's own loader patch, its core and the
   module start from the emulated card; Picture Mode stays open at 14 s and 24 s and closes by 36 s; the nine places are
   written all-or-nothing, and a tampered place makes the module refuse and unload (emu, 4 of 4 cases; host tests).
5. **Recommendation: converge on OMKit, adopting its settings model (target A below), in stages, with upstream
   contributions rather than a fork.** No concrete Caduceus requirement was found that OMKit cannot accommodate with
   new events or services. The things OMKit does not do today (native custom-mode storage, ND32 / 64, Sharpness −5..+2,
   working without the card) are either product choices for the owner or virtualisable services, not reasons for a
   separate loader. This changes user-visible behaviour, so it needs the owner's decision (§9).

**OMKit is not assumed safer.** Its loader evidence is one developers' camera since 2026-10-30, reported by the
maintainers; Wi-Fi / USB starts are unverified; a crashing module gives a reset loop until OK is held or the card is
removed; CPUs 1 and 2 are not stopped during hook writes and the instruction cache is not invalidated. What it does
have is a mechanism that matches what Caduceus's own camera diagnosis found to be the safe regime (§2.2).

## 1. The two architectures

| | OMKit (`cc55893`) | Caduceus card-only loader (v0.4.0-dev3) | Basis |
|---|---|---|---|
| Flashed | 4 ranges: the 5-byte hook, a 42-byte trampoline, a 312-byte loader body, one flag word. Nothing else | The same hook site; a 725-byte loader in section 2's tail; a 570-byte patch engine; **63 settings-schema ranges (6,786 bytes)**; `base.s` (Sharpness); **resource component 0x101** (39 icon aliases, column icons) | code |
| Loader task | `OMK_LOAD`, priority 66, 2 KiB stack; waits for `0xa26e2698` = `0x3ff` (≤ 30 s); once per power-on (flag in section 9); OK held → stock; 10 × `fopen` 1 s apart | priority 66; waits for `0xa26e2694`; crash marker skips the card once; no OK bypass (owner); nothing while `DCOLYMP/E1489999.BIN` is on the card; 10 s medium wait | code |
| Card file | `OMKIT\CORE.BIN` ≤ 3 MiB at `0xa345a000` (cached `0x6345a010`): `{magic, length, word sum, ABI}` | `OM5MOD\CADUCEUS.BIN` ≤ 512 KiB at `0xa3600000`: magic, ABI, base id, CRC-32, patch table, body | code |
| Who writes firmware memory | only the driver, one checked site or table word at a time, through the uncached alias | the flashed engine, the whole card table under one lock, after checking every entry | code |
| Hook install | per hook: `f_lock(0)`, compare 5 bytes, write bytes 1..4, then byte 0, `f_unlock` (microseconds); a site never crosses a 16-byte line | `ld_sites` (cached map) before the lock; under `f_lock(0)`: scan every CPU-0 task's saved stack for a return address inside any site, recheck every stock byte, write all data entries then hooks byte 0 last; dev1 held the lock ~14 ms | code; camera (Caduceus) |
| Data-cache handling | arena uncached; module images whole 64-byte lines; table words written uncached then CPU 0's cache evicted by reading (`evict_cache`) or `0x608442e6` | table read cached after an `f_dcache_inv` (`0x608442e6`); data entries' lines dropped after writing | code |
| Instruction cache | not invalidated; a hook never crosses a line | the same | code |
| Modules | `.OMM` files, relocated into the arena, C against one API table (append-only, version 20 at the pin, checked by each module) | none: one body linked at a fixed address `0x63601000` | code |
| Firmware knowledge | only in `src/platform/om5m2/fw1100/` (driver) and the loader | throughout `hsl.s`, `films.s`, `wb.s`, `gpu.s`, `boot.s`, `cardblock/` | code |
| Persistent settings | card stores `OMKIT\STORE\NAME.STA/.STB`: two fixed-length copies rewritten in place, CRC-32, sequence; camera settings stay stock | the camera's own settings (flash store M), including non-stock values the flashed schema makes valid; looks read from `OM5MOD\LOOKS.BIN` | code |
| Logs, diagnostics | `OMKIT\LOG\CORE.LOG` (ring, written only when the card is idle), unclean-end detection, debug build crash records and task dumps | diag word `0xa377ff08`, lock timings `0xa377ff20..2b`, probe files | code |
| Failure recovery | OK held, card out, `NAME = off`, file renamed; no auto-disable of a crashing module | crash marker skips the card once; card out; no OK bypass | code |
| Without the card | stock | stock **plus** selectable CP1–3 / MONO1–3, ND32 / 64, Sharpness range (the flashed schema) | code |
| Return to stock | official firmware from the card; nothing non-stock persists in settings by design | official firmware; settings may hold raw 111 = 11 / 12, 903 / 989, ND 5 / 6, Sharpness −3..−5, which stock reads as an ART filter or out of range (§3.4 of the loader note; alpha10's restart is a hypothesis of this kind) | code; static; inference |
| Physical evidence | loader on one developers' camera since 2026-10-30, every full power-on; hooks on CPU 0 / 1 / 2 with DbgSup on; light / deep sleep; updater from the patched firmware | dev1: base without card and `stage1` clean; every non-empty table restarted, looped or froze on some starts (14 ms lock); dev3 (the fix) not camera-tested | camera (OMKit), camera (Caduceus) |

### 1.1 Memory: the two cannot coexist

| Range | OMKit | Caduceus |
|---|---|---|
| `0xa345a000..0xa375a000` | `CORE.BIN` buffer (≤ 3 MiB); core image from `0x6345a010` | — |
| `0xa3470000..0xa375ff00` | arena (module images, buffers), above core's image | — |
| `0xa3600000..0xa3680000` | inside the arena | card file buffer, body at `0x63601000` |
| `0xa3700000..0xa3702810` | inside the arena | `ld_busy` site map and list |
| `0xa3710040…` | inside the arena | GPU shared blocks |
| `0xa375ff00..0xa377ff80` | debug service memory (debug build) | `0xa377ff00..2b` install marker, diag, lock timings |
| `0x605af4b0..0x605af800` | trampoline + loader body | loader |

(code.) Either one owns the gap. Coexistence is not a goal; convergence is.

## 2. Mechanisms compared

### 2.1 Hook installation and concurrency

Both write a 5-byte `jmp` through the uncached alias, byte 0 last, inside one 16-byte line, after comparing the stock
bytes, under `f_lock(0)` (interrupts and dispatch off on CPU 0; `0x6006e645`). The difference is what happens under the
lock and for how long.

- OMKit holds the lock for one site: 5 reads and 5 writes (code). Many hooks are installed this way on its camera
  (power, sleep, profile, editor, ISP, grain, optics, PTP; 22 `drv_code_jump` call sites, two of them looping over site tables) (code; camera (OMKit)).
- Caduceus dev1 held it for the whole table and scanned every CPU-0 task's saved stack under it: ~14 ms with one
  entry, and the camera restarted or froze on some starts; a 13.9 ms lock with no store failed too (camera
  (Caduceus), [diagnosis](OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md)). dev3 shortens it (cached site map), not yet
  measured on a camera.
- **Is the stack scan needed?** (inference, not checked on a camera.) Both loader tasks run at priority 66, below
  every firmware service task. Under strict priority scheduling on CPU 0, a task of higher priority that was
  preempted mid-site is *ready*, so the priority-66 task cannot run until it has left the site. Such a task can be
  *waiting* inside a site only if a return address lies inside the displaced bytes, which OMKit's rule ("only
  instructions without relative addresses") and Caduceus's static rule ("no site is a branch target") exclude. What
  the scan still covers is CPU-0 tasks at priority 66 or below, and round-robin at equal priority. OMKit runs without
  the scan on camera. This is worth confirming on the firmware's scheduler before either project relies on it.
- CPUs 1 / 2: neither stops them; both rely on the one-line rule. Equal risk (code).

### 2.2 What the spike's service does differently from both

The PoC's driver function (`drv_ui_timeout`) checks all nine places, then writes 18 bytes, all under one `f_lock(0)`
(code; host test; emu). It is the OMKit per-site pattern widened to one small, all-or-nothing set: microseconds,
not milliseconds (inference from the instruction count; not timed on a camera).

### 2.3 Section readiness

OMKit's loader waits for `0xa26e2698`; Caduceus (and the Atlas hazard `reference.hazard.ready-not-requested`) uses
`0xa26e2694`, the completed-initialisation word. In OMKit this is fail-closed: core's firmware fingerprint covers
function bytes in later sections and every hook compares its bytes, so an early start would refuse rather than patch
(code; inference). Worth raising upstream (§7).

### 2.4 Persistent settings

This is the deciding difference.

- OMKit: the camera never stores a value the stock firmware does not know. A profile is a *virtual picture mode*: the
  UI shows modes 54..59, the store keeps Natural, and the profile is substituted in RAM into the shooting parameters
  and live view (`TAKE_SITE` `0x602c8ad6`, `ALLOC_SITE` `0x60426675`). CREATPRF remembers the chosen profile in its
  own card store; profiles are not kept in custom modes (code; OMKit `picture-modes.md` §8).
- Caduceus: profiles are native settings (raw 111, 903 / 989, cells 904..1032), go into C1–C4, survive without the
  card, and Caduceus repurposes unused cells (Colour Profile 4's colour cells hold Blacks and the split-tone tints,
  `wb.s`). This needs the flashed schema before the card can be read (code; emu trace).

### 2.5 Failure recovery and return to stock

| Situation | OMKit | Caduceus card-only |
|---|---|---|
| Card code crashes at every start | reset loop until OK held / card out (camera (OMKit)) | crash marker skips the card once, automatically (code; marker survival across an NMI restart not established) |
| Updater on the card | the updater needs OK held; OK held skips core (camera (OMKit)) | loader does nothing while `DCOLYMP/E1489999.BIN` exists (code) |
| Bad card file | header and word sum; core checks firmware bytes; each hook checks its bytes | CRC-32, base id, every stock byte before any write |
| Return to stock | official file; settings already stock; choose a stock picture mode first | official file; non-stock settings may persist (inference) |

Each has something the other lacks. Caduceus's automatic skip after a crash and its whole-table pre-check are
candidate upstream contributions (§7).

## 3. Feature-by-feature migration matrix

Classes: **D** direct (an OMKit module on today's API, or CREATPRF already does it), **S** needs a new OMKit event or
service in core + driver (upstream contribution), **V** needs a virtual-settings design to drop the flashed schema,
**X** incompatible with OMKit's principles as stated.

| Caduceus feature | Caduceus mechanism | OMKit today | Class | Notes |
|---|---|---|---|---|
| CP1–3 / MONO1–3 selectable in Picture Mode | flashed 111 schema (63 ranges) + `pm_s1/2/4/5`, `label_hook`, `parent_hook`, `pages_hook`, `cp_any_hook` | **CREATPRF** shows and applies them (virtual modes 54..59) | D (with model change) | CREATPRF is the single owner of the profile service. Caduceus would extend CREATPRF or own the service with its own module, not both |
| Profile names on the strip / SCP | label tables, `hook_str` | CREATPRF pictures and labels; `look_name` for the look slot | D / S | |
| Saturation per 12 colours, tone curve, sharpness, contrast, shading | native profile cells and stock editors | CREATPRF: Color/Vivid, tone curve, sharpness, contrast (−2..+2), mono filter/toning/grain; OMKit draws the editors | D | Shading: CREATPRF removes it for colour profiles ("the camera does not apply it") — check against Caduceus's behaviour |
| **Hue and Lightness** per 12 colours | image-path hooks `st_hook`, `gs_hook`, `builder_hook`, `mix_hook` (ISP builder `0x603e6974..0x603e8ff3`) | ISP colour table service (`isp_override`: matrix, gamma, tone, Cb/Cr gains, 12 sector records and profiles `s16[12][7][16]`) | S (or D via ISPB) | Hypothesis: the ISPB's 12 sectors can express Hue / Lightness, so a module could compute the block and need no new hook. Not checked; `isp_override` has one owner, and FILMLOOK also uses it |
| Tone curve Black / White | cells 965..967, refresh case | ISPB tone / gamma | S / D via ISPB | as above |
| Split toning (three tints) | cells 964, 968..975, `st_tint` | ISPB sectors / gamma | S / D via ISPB | as above |
| Looks from `LOOKS.BIN`, trash button steps, look name as title | `films.s`, `hook_str`, card read at half-press | FILMLOOK service (`look_enable/list/set/name/art/edits`), presets as `.ISP` files | S | Caduceus looks are profile-parameter sets, FILMLOOK presets are ISPB blocks. Either convert LookLab output to profile values applied through CREATPRF-like service, or to `.ISP`. Product decision |
| Look as a profile's defaults, Hold-OK reset, "*" changed marks | `reset_hook`, `creset_hook`, `row_match_hook` | CREATPRF long-OK resets; edited-icon variant | S | |
| White balance per profile | `wb_hook` on the stock settings commit `0x602d19b6`, `wb.s` | no settings-commit event; `drv_setting_read` is read-only | S | needs a "setting committed" event and a setting-write service — both generally useful |
| Live view follows changes without half-press | `refresh_hook`, `arm_hook` | the profile service refreshes live view itself | D (inside the service) | |
| GPU colour wheel and curve (CPU 1 `c3d`) | `c3d_hook` at `0x60ccf4f7`, `gpu.s`, `cardblock/gpu_wheel.s` (from OMKit's `editor.c`) | OMKit's editor path hooks **the same site** | S | contribute the wheel / H-S-L bar drawings to OMKit's editor code instead of keeping a copy |
| Monochrome colour filter graphic | page pointers, resource aliases | CREATPRF Color/Level editor, `prof_mono_matrix` | D | |
| Profile icons, column icons | flashed resource component 0x101 (39 aliases) | **run-time** picture table words (`IMG_TABLE`, record 0 of 0x101 in DRAM), camera-tested by OMKit | D | removes one flashed component; the loader note's "not researched" is answered by OMKit's code |
| Picture Mode open 30 s | `pm_timeout_0..8` (card data entries) | — | **S — done in this spike** | CADPMTO + the screen timeout service; emu |
| Super control panel CP button items | `cp_button_items`, `cp_nd_descriptors`, `cp_button_page` | CREATPRF: the SCP cell shows the profile; its dial does not step profiles | S | |
| Side panel rows | `profile_side_*` data | — | S | |
| Live ND32 / ND64 | flashed 1710 / 2228 lists, `nd_step_selector`, bitmaps | — | **V** | stock reads 2228's descriptor at 375 ms; storing ND 5 / 6 needs the schema. Virtual: store ND16, keep ND32 / 64 in a card store and substitute in RAM. Feasibility not studied |
| Sharpness −5..+2 | flashed `sharp_values`, `sharp_d1..3`, three row hooks | CREATPRF −2..+2 | **V** | same pattern as ND |
| Profile in C1–C4, survives without the card | native storage | profiles not kept in custom modes; no card → stock | **V** / product choice | a custom-mode recall event (Caduceus's `pm_s*` sites) could let a module keep a profile per C slot in its store |
| OM Workspace profile load | native | CREATPRF imports, skips custom-mode lines | D | |
| No OK-held bypass | owner decision 2026-12-03 | OK held → stock | product choice | OMKit's bypass is the documented recovery path; keep it |
| Crash marker (auto skip once) | loader | unclean end detected and logged, no skip | S (upstream) | |
| Original OM-5 (E144) pre-alpha | whole-image transplant | out of OMKit's scope | X | separate track either way; not affected by this decision |

Counting Caduceus's 70 card-table entries and 28 hooks: the 42 data entries are short, checkable edits; the spike shows
one group of them (9 entries) as a driver-declared service in about 130 lines of C (driver and core) and a
40-line module. The 28 hooks are the expensive part: they become driver events or services, and 8 of them (`c3d_hook`,
`hook_str`, two Sharpness row hooks, four ISP-builder hooks) sit at or within a few bytes or one function of sites
OMKit's driver already hooks.

## 4. Can Caduceus's assembly and patch logic be reused?

- **As OMKit modules: no, not without substantial rewriting.** Modules are C, relocated, see only `omk_api.h`, and may
  not install hooks or touch firmware memory (code: `docs/modules.md`, `module.ld`, the module Makefile compiles `*.c`).
  Caduceus's bodies use fixed addresses (`0x63601000`), firmware addresses inline, a heap state block P and hand-built
  trampolines.
- **As OMKit driver code: partly.** The analysis is reusable in full (sites, registers, cells, tables, the OM-Emu
  runners' expectations). Displaced-instruction trampolines and register conventions can move into `thunks.s`. The
  logic in `hsl.s` (97 KB) would be rewritten in C against OMKit's service model.
- **A generic "patch table" service in OMKit** (a module carrying Caduceus's existing table, installed by core) would
  reuse almost everything, but it contradicts OMKit's stated principles ("modules never touch firmware memory", "one
  layer knows the camera") and is unlikely to be accepted upstream. Kept downstream it is a fork plus a third patch
  engine. Not recommended.

## 5. Proof of concept

[spike/omkit/README.md](../spike/omkit/README.md) has the files, commands and full table.

- **Feature:** Picture Mode stays open 30 s instead of 8 s (Caduceus `pm_timeout.py`). Chosen because it is a real
  firmware integration that Caduceus ships today, it is the class of 42 of Caduceus's 70 card entries (checked code-byte
  edits in the loaded image), it is observable in OM-Emu, and it needs nothing from the settings schema. It does not
  exercise the hook class; §3 covers that by analysis.
- **Upstream-style OMKit change** (`spike/omkit/patches/0001-*.patch`, against `cc55893`): API 21 `ui_timeout(m, screen,
  ms)`, `OMK_UI_PICTMODE`; core `ui.c` (one owner per screen, the camera's own time back when the owner fails
  `module_init`); driver `uitime.h` + `drv_ui_timeout` (all nine places checked as `mov 500,d0; mov imm16,d1; call
  0x60f10fd2` before any is written, then the immediates written uncached under `f_lock`). Host tests `driver: uitime`
  and `core: ui`.
- **Module** `CADPMTO.OMM` (940 bytes): reads `[CADPMTO] timeout` (default 30 s), calls the service, unloads itself if
  the places are not as expected.
- **Results:**
  - host: OMKit's host suite with the patch, release 35/35 and debug 63/63 groups (module loader and firmware symbol
    checks included);
  - static: on the real stock image the place check accepts all nine places, and the write changes exactly the 18 bytes
    Caduceus's own entries change;
  - emu: OMKit's loader image reproduces OMKit's recorded payload hash; 4 of 4 cases pass (stock 8 s; OMKit with the
    module off 8 s; CADPMTO 30 s, open at 14 s and 24 s after opening, closed by 36 s, all nine places 30000; one place
    tampered → nothing written, module unloaded, `code -2` in `CORE.LOG`).
- **Not shown:** anything about caches, CPU 1 / 2, DbgSup, real `FastEndCb` timing, or the camera. OMKit's optics layer
  was off in these runs because OM-Emu does not model its worker task.

## 6. Risks and limitations

| Risk | Note |
|---|---|
| Behaviour change for users | Target A drops native profile storage: profiles stop following C1–C4 and need the card. Existing Caduceus users must choose a stock picture mode, Sharpness and ND before reflashing (as OMKit's own return-to-stock guidance says), or stock tables will misread their saved values |
| Single-owner services | CREATPRF owns profiles; FILMLOOK owns the look and `isp_override`. Caduceus and OMKit's bundled modules would exclude each other unless the work merges into the same modules |
| Upstream acceptance | Unknown. OMKit is one maintainer group's young project; services Caduceus needs (settings-commit event, setting write, virtual settings, custom-mode recall) are broad. Nobody has contacted them for this spike |
| Hook-install residuals | Same in both: CPU 1 / 2 not stopped, no I-cache invalidation, one developers' camera for OMKit's method. The PoC's places are code: a line already in the I-cache keeps 8 s until evicted (both values valid) |
| ISPB route for HSL | a hypothesis; if the sector records cannot express Hue / Lightness as Caduceus does, the image-path hooks must move into OMKit's ISP driver |
| Evidence | OMKit's camera evidence is the maintainers' summary; this spike's results are emulator and host only |
| Camera work in flight | v0.4.0-dev3 is a reflash awaiting the owner. Its lock-time measurement is still useful evidence for both projects |

## 7. Upstream contributions (candidates; nothing has been sent)

1. The screen timeout service from this spike (`spike/omkit/patches/0001`), with its host tests.
2. A "setting committed" event and a guarded setting-write service (WB per profile; also generally useful).
3. Automatic skip of modules after an unclean end at the same boot stage (Caduceus's crash marker idea), keeping OK
   as the manual bypass.
4. Whole-set preflight for a service's places (check all before writing any), as the PoC does.
5. Gate the loader on `0xa26e2694` (completed initialisation) rather than `0xa26e2698`, with Caduceus's and the
   Atlas's static evidence, or document why `0x2698` suffices.
6. The Hue / Lightness / split-toning work, either as ISPB generation or as CREATPRF editor rows, and the GPU wheel and
   H-S-L bar drawings into OMKit's `editor.c`.
7. Caduceus's OM-Emu runners and stand-ins that OMKit's own tests lack (Picture Mode, column, GPU wheel), adapted.

## 8. Licensing, attribution, dependencies, maintenance

- Both are Apache-2.0 for code. OMKit's docs and data are CC BY 4.0. Caduceus already credits OMKit in `NOTICE` and
  carries adapted OMKit code; building on OMKit upstream would remove those copies.
- Modules built with the OMKit SDK may be licensed as their authors choose (OMKit `NOTICE`).
- Dependency: pin an OMKit release (as `spike/omkit/OMKIT_PIN` does), build with OMKit's toolchain (GCC 13.3, binutils
  2.45; Caduceus pins binutils 2.42 for its own assembly). Releases would ship OMKit's `CORE.BIN` plus Caduceus
  modules, or ask users to install OMKit first.
- Maintenance moves from the loader, engine, base id, card format and their safety checks to module code and upstream
  review. Caduceus's installer checks (preimage, section bounds, compression, integrity) would be replaced by OMKit's
  firmware tool for the loader patch, which checks the official file, payload before / after and result hashes.

## 9. Recommended target and incremental plan

**Target A (recommended):** OMKit's loader patch, unchanged (OMKit's own update file; Caduceus stops flashing its base);
OMKit core from upstream, with contributed services; Caduceus features as OMKit modules on the card; LookLab and the
looks stay in this repository. Camera settings stay stock.

**Target B (fallback, only if the owner keeps native storage as a requirement):** OMKit's loader and core plus a
Caduceus-specific flashed schema in the same update file. It keeps C1–C4 storage, but it is a variant of OMKit's
patch, conflicts with CREATPRF, and keeps the return-to-stock hazard. Choose it only if native storage is a firm
requirement after §6.

Plan (each step separately reviewable; camera steps are the owner's):

| Step | Work | Evidence needed | Rough size |
|---|---|---|---|
| 0 | Owner decides A or B and the product changes in §6. Open a discussion with OMKit (owner's call; not done here) | — | — |
| 1 | Freeze new loader features. Optionally still flash dev3 for its lock measurement | camera (owner) | — |
| 2 | Upstream the screen timeout service; CADPMTO as the first Caduceus module | emu; then camera on OMKit 0.2.0 + module | small |
| 3 | Owner moves one camera to OMKit 0.2.0 (stock picture mode, Sharpness, ND first) and runs CREATPRF + CADPMTO | camera | small |
| 4 | Looks: LookLab output to CREATPRF values or `.ISP`; a Caduceus looks module | emu, camera | medium |
| 5 | Hue / Lightness / split toning / Black-White: test the ISPB route on OM-Emu first; otherwise ISP-builder events in OMKit's driver | static, emu, camera | large |
| 6 | WB per profile: setting-commit event and setting write | emu, camera | medium |
| 7 | GPU editors into OMKit's `editor.c` | emu (stand-in), camera | medium–large |
| 8 | ND32 / 64, Sharpness −5..+2: virtual-settings research; drop if not feasible | static, emu | uncertain |
| 9 | Retire `loader.s`, card format 2, base id tooling; keep their research notes | — | small |

Rough sizes: small = one or two sessions; medium = several sessions and one camera round; large = multiple camera
rounds. All are estimates from the code sizes involved, not measured.

## 10. Not established

- Whether the firmware's scheduler makes the saved-stack scan unnecessary (§2.1).
- Whether ISPB sector records can express Caduceus's Hue / Lightness / tints.
- Whether OMKit's maintainers want these services.
- Anything about the camera for this spike's code.
