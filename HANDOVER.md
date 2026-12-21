# OM-5 firmware development handover

## Current task and copy-paste prompt for Claude

```text
Continue xulfr/caduceus-om5 on main (or the branch the session names; merge it
from there). Pull first. Read AGENTS.md, then ROADMAP.md (the one roadmap) and
docs/BOOT-PRIORITY-PLAN.md. State at 2026-12-11: round 15 on the camera (no
crashes; R5-13's tool screen right; touch log read, research note). Since then
host only: CADCOLOR 0.19 (R5-14: one rule for the keys in a tool - rear dial
the tool, Up/Down the panel's parts incl. the view switch, the colour row and
each bar of a pair, Left/Right along rows else the rail, front dial the part);
core 0047/0048 (round 16/16b: touch over Studio hung the picture mode
screen under it - no crash, core ran on; 0048 holds touch back over a
whole-screen drawing by default, [core] touch = hold | pass).
Open, in order:
1. Round 18 camera check (docs/CAMERA-DAY-CHECKLIST.md): B the half-press
   crash (core 0049), A the keys, then the round 14 items (1-5) unconfirmed.
2. R5-7/R5-12 touch: from B's log, the GUI route for OMK_EV_TOUCH (a drawing
   shows only after a GUI-task repaint); studio_touch is ready.
3. R5-2 Studio crashes soon after power-on: test A/B on the debug card.
4. R4-12 restarts in the camera's own Art list: module-off test.
R4-14 OMKit 0.3.0: owner says stay on 0.2.0.
Card-only, no loader changes, no force-push, no PR. Build only when the owner
asks; run only the quick flow test plus renders. Report tests, hashes and what
needs the owner's camera.
```

**2026-12-17 (OMKit 0.3.0 line, branch `claude/project-thread-c31l1v`; host and OM-Emu only).** Owner asked for the
0.3.0 migration built ahead of Necro's review: `omkit3/` (README for layout and status, DECISIONS.md D1-D77 for
every choice, UPSTREAM-ORDER.md for the PRs, CAMERA-TRIAL.md for the first camera test). 34 anonymous core patches on OMKit cb0eab7 (0018 nsud-dev's
review; 0019 hookcheck; 0020/0021 `core.stills_fx`: grain, glow, halation, masks on profiles incl. mono; 0022
`core.stills_ready`: the first JPEG waits per profile for what it uses, D49-D51; 0023 no firmware range cache call in
Studio's drawing, the photo walk restarts' suspect, D52; 0024 safe key INFO, not the half-press, and stills held from
core's start for the last run's holders, D53-D54, after Tom's 17:30 log; 0025 Necro's review part 1 and the last profile
from core's start, D55-D58; 0026 mono first shot's rebuild, Necro part 2, D59-D60; 0027 clarity, shape, Soft Focus,
Blur, Star Light, D61-D66; 0028 fixes from Tom's 0027 log: gradation back to 1, Live View at the rebuild,
first pictures under a screen, D67-D72, plus mono Effects tab and a held lend chosen at visit end; 0029 profile and stills hold before any log write,
CADDRV hooks before the effects setup and a late carousel entry, D73-D74; 0030 gradation 0 so Contrast acts, curve draws it, D75-D76; 0031 registry review folded back, D77; GND not made), CADDRV extension, native 0.3.0 modules. Card-only.
Glow/halation only on the -debug-effects card. `omkit/` unchanged but its OM-Emu runners read the line's renderer mode.

**2026-12-16 (round 65 read, log c4ad3027; host only).** (1) First start after copying ran the old core: 7CAAC425
(0091's line) was "power-on 1" and left no CORE.STA, so it started before the copy; the loader (stub.s) reads CORE.BIN
fresh each power-on. Owner: unplugged, powered down, waited a few seconds, powered on - so which run ran when is still
open. Core 0094: build stamp `caduceus-<patch>-<hash>` (omkit/build.py) and a "core image" line - the loader's header
(length, sum) at start, and against the card's CORE.BIN when running again or at a wake. A reboot on mismatch (0095)
waits for that line. (2) CADCOLOR 0.64: a half-press leave commits held[] and the control panel name at once
(held_commit); tables, stores and files still wait for the card (round 33d). The tables waited too: shot 12 at 67.99 s,
"colour tables on" at 71.06 s - open. (3) Trace gate 0x61e44134 = setOsWrapLogLevel (0x608a285f), set only by the
console (`sdk dbgsys`, 0x6089c15a); records at 0 only, which also prints per call unless *(*0x61e4182c+0x18) > 3.
Core 0094 first built 2026-12-16 22:58: `drv_core_header` moved out of the debug-only block of drv.c (the release core
did not link) and the core ceiling raised 4 KB to 0x634b1000 (the debug core was 336 bytes over). omkit/expected.json
hashes written; host, module tests and `--check` pass. Not run on a camera.

**2026-12-16 (round 64 read; round 65, owner: "guards are not fixes - find root causes").** Log 7b2b641a. Carousel
after a profile change: our 0091 settle wait, ended by the OK's release (900d). Core 0092 reverts 0091; 0093: releases no
longer end the 0087 wait. Round 63 freeze re-read: not a lock - GUI_TASK idle at its event wait (0x60d56699, flag
*0x61e4b694), CAM_APP idle at its mailbox (0x60d4103e), the app in 5101 while keys went up and down: a message never
came. Core 0093 logs the firmware's kernel trace (ctx 0x6218c198, 1023 x 20-byte records at 0x621871ac) in each debug
task dump, and at start whether it is live. "First start after copying": no run of it in the logs (run 1 made a fresh
core store; app ffffffff in each log's last run is the USB copy start) - it stops before the core's store at ~1.9 s.

**2026-12-15 (round 63 read; round 64, owner).** Log 8d492abf. (1) Reset (owner: rear dial on the control panel's
Picture Mode, then OK): Studio's drawing from the control panel 88 ms after the drawing before it ended - the kind
tables back and swapped again at once (rounds 25/28). (2) Freeze at a half-press in Studio 2.2 s after a Partial Color
II preview went back to Colour Profile 1: "C3D id 0 while published", no leave line, GUI_TASK on flag 013f; the lever-off
rescue restarted it at 110 s. Core 0091: an entry waits until the tables have been back 0.5 s; a half-press within 2.5 s
of a mode change in a visit is held (logged). Shutter hold research: key_up (0x60130fb8) is not the shooting path (S1/S2
read once, a status packet 0x6143ffca); the S1 API 0x60323a64 has 26 callers in shooting states. Next: trace a shutter
press from UI_IN to the shooting app in OM-Emu for one dispatch point.

**2026-12-15 (round 62 read; round 63, owner).** Log 40e98e22, 8 power-ons. (1) Early Picture Mode: "waiting" logged,
then the camera's carousel and back to shooting - the pm_key hook went in only at activation, so the wait's timer
reached the camera's action. Core 0090 hooks the screen's keys from core's start. (2) Two resets, not hangs (core task at
place 1, idle; the watcher cannot see these): D15A63C1 about 1.9 s after Studio gave back the camera's tables (7.95 s);
9D5D9E9A 0.1 s after a mono-to-colour switch in Studio ("mode 11 lent", colour tables on, grain mask rebuilt, 6.7 s).
Both 3-6 s after ready, so not load order. Cause unknown: the NMI record is all ones. (3) Grain index: 521 -> 74 ms.
Owner prefers a longer start over shooting or Studio before ready: research a shutter/input hold (no loader changes).

**2026-12-15 (round 62, owner).** Owner: priority is that a picture taken with a profile or an effect has it, then
Studio. Log a166b7b1: a still at 2.26 s, 2.4 s before ready (4.66 s); CREATPRF was setting its 40 menu pictures (256-710
ms), the profile restored only after them (2.79 s), CADCOLOR's hooks at 4.1 s. Now: CREATPRF 1.9 (core 0089) restores
the profile and the mono filters before the pictures; the card loads CREATPRF, CADCOLOR, CADWB, then CADPMTO (screen
timeout only); core 0088 keeps the grain headers in STORE\GRAIN.IDX (one read instead of 11 opens, 160-450 ms). Not
covered: a still in the first ~2 s still misses the look - holding the shutter until the hooks are in is research.

## Camera baseline

- **v0.2.0-alpha1** (E148 1.1, `c3bc45c`): partly broken (owner, 13 December); the 20 November report that it worked is withdrawn.
  [Release notes](releases/v0.2.0-alpha1/README.md).
- **v0.3.0-dev9 / dev10 / dev11**: boot and work on the camera (owner, 2 December), with every GPU drawing present.
- **v0.3.0-dev12–dev14**: not camera-tested ([dev14](releases/v0.3.0-dev14/README.md), package `bebe5651…c7a8`).

## Frozen card-only loader work

The separate v0.4.0-dev3 loader candidate is documented in [its README](releases/v0.4.0-dev3/README.md) and the [lock diagnosis](research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md). Its physical diagnostics remain pending. Current Studio work uses the already installed OMKit loader.

Portable shelf C (Codex): `firmware/om5ii/cardblock/c/shelf/`, preview in `tools/shelf/` ([guide](tools/shelf/README.md)).

## Direction: Caduceus on OMKit (owner, 2026-12-05)

- [Conversion roadmap](docs/OMKIT-CONVERSION-ROADMAP.md): OMKit's loader and core, Caduceus features as modules,
  the shelf as the interface. The card-only loader below is **frozen** (camera-driven fixes only).
- Owner decisions (2026-12-05): settings model **A** (camera stores Natural; virtual profiles); OMKit contacted, no
  reply yet; dev3 not flashed. Keep porting; the owner will camera-test a later build. Watch start-up time.
- Spike evidence (OM-Emu and host tests only): [report](research/OM5II-OMKIT-SPIKE-2026-12-05.md),
  [omkit/](omkit/README.md).
- **Camera (OMKit), owner 2026-12-05:** [test 1](research/OM5II-OMKIT-CAMERA-1-2026-12-05.md): card `cards/camera.ini`
  (69b1d81) works: CREATPRF, CADPMTO, looks, WB per profile. Open: legacy resource component still flashed (reflash
  official 1.1, then OMKit's file).
- **Built:** [omkit/](omkit/README.md) lists every patch (0001-0031) and module with its evidence; designs
  [G1](research/OM5II-OMKIT-PROFILE-WRITE-2026-12-05.md), [phase 6](research/OM5II-OMKIT-PHASE6-DESIGN-2026-12-05.md),
  [phase 8](research/OM5II-OMKIT-VIRTUAL-SETTINGS-2026-12-05.md); the full-screen history in
  [the diagnosis](research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md). Card ZIP: `pack-card.py`.
- Shelf UI: Codex's branch is merged here; Claude carries it on. Hand Codex nothing (owner, 2026-12-05).

## How things fit now

- **The base build:**
  - `python3 tools/oly_patch.py firmware/om5ii --stock STOCK --out BUILD --decoded`;
  - `firmware/om5ii/patch.json` holds one assembly group, `base`, linked by `base.ld`.
  - After changing `data_edits`, `resource_aliases` or `base.s`, run `python3 tools/base_id.py --write`. The
    static rules check it.
- **The card file:**
  - `python3 tools/mkcardblock.py --build BUILD [--release NAME]` writes `BUILD/card/OM5MOD/CADUCEUS.BIN`,
    `BUILD/card.json` and `BUILD/assembly/card/patch.elf`, which the emulator tests read for symbols.
  - New code goes to `firmware/om5ii/*.s` or `cardblock/*.s`.
  - A section at a main-image address becomes a table entry. A hook may be at most one jump or call inside one
    16-byte line, and must not overlap the base or a range stock writes.
- **Releases:**
  - `python3 tools/mkrelease.py NAME BUILD STOCK` makes a base release.
  - When a release with the same base id and package exists, it makes a card-only release instead (or use
    `--card-only`).
  - `patch.py --release NAME` checks the card file the way the loader does.
- **Emulator:**
  - `tools/dev/sess.mjs` auto-starts the loader for `…/decoded/0100.bin` (turn it off with `--no-loader`).
  - It puts the build's card file on the emulated card unless the `--card` folder has its own, or `OM5_NO_CARD=1`
    is set. It also adds `GPU.TXT` 0 unless the folder has a switch.
  - The loader's diag word is `0xa377ff08`: 14 done, 13 installed, 2 crash marker, 3 no medium, 4 update file,
    5 no file, 6 too large, 7 another base, 9 CRC, 10 table, stock bytes or over 512 hooks, 11 init refused,
    12 busy. The last lock's counter readings and attempts left are at `0xa377ff20..2b`.
- **`check.py full`:**
  - Needs `OM5_STOCK` (for example `generated/stock/OLY_E_148_1100_0000_0000.BIN`) and `OM_EMU_DIR`.
  - It runs the unit tests, the strict build, `run_emulator` and the audit.
  - The dedicated runners (`tests/run_*.py --emu … --build …`) are separate. List: [docs/TESTING.md](docs/TESTING.md).

## Rules that bind this work

- The owner does all flashing.
- Never claim anything is camera-tested without the owner's evidence.
- No releases without explicit approval.
- Never force-push.
- Do not distribute stock or full patched firmware.
- Do not weaken the installer's safety checks.
- Keep this file to about 150 lines.

## Development

- Tools:
  - GNU `mn10300-elf` binutils 2.42;
  - OM-Emu `xulfr/om-emu`, branch `fix/e148-ipi-stride` (`bdb3347`, node 24);
  - the official E148 1.1 file (SHA-256 starts `9de5d77e`; `tools/fetch_stock.py E148`).
- Ghidra: `python3 tools/ghidra/cache.py ensure` ([workflow](tools/ghidra/README.md)). For cross-body questions,
  use the Atlas workbench (AGENTS.md).
- [AGENTS.md](AGENTS.md), [docs/INDEX.md](docs/INDEX.md), [docs/TESTING.md](docs/TESTING.md).
