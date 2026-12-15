# Boot priority: pictures first, Studio next, the rest later (R4-13)

Owner, 2026-12-07: "I just want people to be able to 1) take a picture quickly
(highest priority) and 2) be able to select the studio quickly from the SCP and
not cause issues. If everything else follows in time it's fine."

Constraints: card-only, no loader changes. Core patches and module changes are
fine. Started 2026-12-10 (below); nothing here is camera-tested.

## Progress (2026-12-10, host only)

| Step | State |
|---|---|
| Step 0: timing log | **built**, core patch 0035, both builds: `boot: ready at N ms; the camera's own start ended at F ms; core from C: log, store, hooks, modules ms [CREATPRF load+init, ...]`, then `boot: first half-press seen at ...` and `boot: first still at ...` against ready |
| CREATPRF's 190 ms gap | **built**, patch 0036 (CREATPRF 1.7): its ~35 icons set after ready, one profile a pass; `[CREATPRF] pictures = boot` restores the old way |
| CREATPRF's "firmware-table search" | **not a search.** `stock_ok` is ten word reads; the 2026-12-06 log has CREATPRF's hooks installed in about 70 ms (2503 → 2574), each `drv_code_jump` a few ms. Nothing to cache |
| Module file loads | **found:** a module's whole file is read and CRC-checked at load (CREATPRF's 72 KB of icons: 87 ms; CADCOLOR 127 ms). Only a smaller file or a later load saves this. Done for CREATPRF (0040) and CADCOLOR (0.8) |
| `CORE.STB` on every boot | **kept:** it is the "did the last run end?" marker written before the modules (crash detection) |
| CADCOLOR's size and boot work | **built**, CADCOLOR 0.8 (owner chose one module, not a split: "moves away from OM Kit"). The unused compact shelf, its editor, `fullscreen.c` and INFO look-stepping removed: CADCOLOR.OMM 127640 → 116272 bytes (about 9 % less to read and CRC at boot). The monochrome library and palette are read after ready from the core loop; a Studio visit before that shows the mono presets alone and says "Library read only" on a mono save. `[CADCOLOR] studio = off` leaves Studio out entirely |
| CADCOLOR's boot file opens | **built**, CADCOLOR 0.11: the recipe archive's newer slot was opened and read twice (once to compare, once to decode); now each slot once. The module folder is listed once at init (`file_list`) and a file not there (CUSTOM.DAT, CURRENT.DAT before a first apply, a slot not yet written) is not opened: a missing-file open cost about 5 ms in round 10's log. Typical saving one to three opens, 5–15 ms; camera to confirm |
| CREATPRF's file size | **built**, patch 0040 (CREATPRF 1.8): its pictures packed (PackBits) by the build and unpacked when set: CREATPRF.OMM 71716 → 27544 bytes, about 44 KB less for the loader to read and CRC at boot (round 10: 87–124 ms for CREATPRF's load, by size) |
| Optics layer off the boot | **built**, core 0037: `[optics] start = later` (default) sets the layer up once 8 s after start from the core loop (card not in use, no recent still), not at boot: about 45 ms and 826 KB off the boot. Nothing lost: its worker task already waits until 10 s (0032). Core 0038: at its **first use** - after 8 s, only once a still would take it (glow, halation or clarity in the picture mode's effects, or the look's Bloom / Halation). Without effects: never set up, no worker task. `start = boot` restores the old way |

| Round 62 (2026-12-15) | **built**: a still at 2.26 s came 2.4 s before ready (log a166b7b1). CREATPRF 1.9 (core 0089): the profile restored before its pictures; the card's order CREATPRF, CADCOLOR, CADWB, CADPMTO; core 0088: the grain headers' index (`STORE\GRAIN.IDX`, 160-450 ms). Open: a shutter hold until the still's hooks are in |

Read from the 2026-12-06 debug log (run `4FDD45D5`, `research/camera-logs/OMKIT-STUDIO-3-DEBUG-CORE.LOG`):
`FastEndCb` at 1678 ms but the core's first line at 2259 ms (580 ms: the loader reading `CORE.BIN`, 150 KB, plus
the core's config, folders and log; the new line splits it); module loads 87 / 13 / 127 / 49 / 20 ms for CREATPRF,
CADPMTO, CADCOLOR, CADWB, CADND, by file size more than by work. So a smaller `CORE.BIN` and a smaller boot-time
CADCOLOR do matter, against this plan's earlier "code size matters little".

## Where the time goes now

Round 10 debug log, run `644B2FA6`. Times are ms from power-on. A debug build
writes every line to the card, so a release boot is somewhat faster.

| ms | Step | Cost |
|---|---|---|
| 1183 | Stock firmware `FastEndCb` (the stock camera is up) | |
| 1708 | OMKit core: log opened | |
| 1708–1773 | Config, log and store (`CORE.STB` rewritten on every boot) | 65 |
| 1807–1850 | Power hooks; optics layer set up (825 KB worker buffer) | 43 |
| 1850–1974 | Loading CREATPRF (a 2.5 KB image) | 124 |
| 1974–2352 | CREATPRF `module_init` | 371 |
| | of which the dial hint hook (2048→2124): its own work is a few byte checks and one 5-byte write; the rest is `log_checkpoint` flushing the log to the card, which a debug build does at each checkpoint and a release build does not | 76 |
| | of which the time after "3 colour and 3 monochrome" (2174→2352), not logged | 178 |
| 2376–2537 | Loading CADCOLOR (115 KB image, 174 KB bss) | 161 |
| 2537–2627 | CADCOLOR `module_init`: 6 missing-file opens of about 5 ms each, LOOKS.BIN, the ISP and grain hooks | 85 |
| 2644–2685 | CADWB `module_init`: store read | 34 |
| 2729 | `ready`; event hooks active (Studio reachable) | |

So OMKit is ready about 1.55 s after the stock camera. Two things are not known
yet:

1. **Can the camera shoot before OMKit is ready?** If it can, the risk is
   pictures taken without the profile. If it can't, the risk is a shutter
   delay.
2. **What blocks during that time?** Which firmware tasks wait on the core
   task's event flag?

**Step 0 answers both.** A debug-only log line gives the time of the first
shutter half-press and the first still job (the profiles shooting hook, at
0x602c8ad6), against `ready`.

## The plan: three tiers

### Tier 1: the picture pipeline (before anything else)

Everything a still needs for the profiles in force at boot:

- the core's hooks;
- CREATPRF's profile tables for the stored picture mode;
- CADCOLOR's colour-path (ISP) hooks and the tables of the current Colour
  Profile and Color Creator slot (`CURRENT.DAT` and `CUSTOM.DAT`);
- the effects step only if the current recipe has effects;
- CADWB's per-profile white balance;
- CADND.

Changes:

1. **Load order:** CREATPRF, CADWB, CADND, then CADCOLOR's core part. Module
   order comes from `OMKIT.INI`'s `[modules]` list, so this is the card's
   order, not a loader change.
2. **CREATPRF:** cache the firmware-table check. Store a hash of the checked
   firmware regions with the pointers found in `STORE\CREATPRF.STB`. On a match,
   skip the search. Rescan if the firmware changes or the hash differs.
   - The UI hooks (the dial hint hook) are not on the picture path: move them
     to tier 2.
   - Log the 178 ms gap after "3 colour and 3 monochrome" to find out what it is.
3. **CADCOLOR split:** `module_init` does only tier 1:
   - read `CURRENT.DAT` and `CUSTOM.DAT`;
   - install the ISP hooks with the current tables;
   - claim the grain service when needed;
   - one `stat` of the card folder instead of six failed opens (STUDY2A/B,
     MONO2A/B, STYLE are opened when Studio first needs them).

   LOOKS.BIN, the recipe library, STYLE.DAT and the Studio state move to
   tiers 2 and 3.
4. **Store:** write `CORE.STB` only when it changes, not on every boot
   (65 ms now).

### Tier 2: Studio selectable from the SCP (soon after tier 1)

- The `pm_entry` and `pm_key` event hooks go in at the end of tier 1, as now,
  so the SCP entry always works.
- **Guard (the "not cause issues" part):** CADCOLOR keeps a `ready` level:
  - 0: tier 1 only;
  - 1: the library index;
  - 2: everything.

  `pm_entry` with ready < 1 draws a Studio frame that says "Loading…" over
  Live View. MENU leaves it; other keys are taken and ignored. It then opens
  the library by itself when the level reaches 1. No key path reads anything
  not yet loaded. Host-test each key at each level.
- The library index: names and kinds from STUDY2A/B, MONO2A/B and LOOKS.BIN's
  headers only, enough to draw the Recipes and Looks pages. A recipe's full
  record is read when it is opened, mixed or applied.

### Tier 3: the rest, when the camera is idle

- Full LOOKS.BIN, recipe records, STYLE.DAT, the CREATPRF UI hooks, and the
  optics worker's buffer if the current recipe has no effects.
- These run from the core's service loop in small steps (one file or about
  10 ms a pass), skipping a pass while a still job is in flight. That keeps
  them away from shooting and avoids a new task (the UI task's stack is
  small).
- Lazily, never at boot:
  - the stock-mode list (done in R4-12: asked only when the Camera or Art page
    is built, once a visit);
  - the Studio frame buffers;
  - the colour wheel and HSL caches.

## Order of work

1. Step 0: the timing log (debug only), then one owner boot. It decides how
   much tier 1 matters.
2. CREATPRF cache and the move of its UI hooks (the largest single gain).
3. CADCOLOR's tier 1 / tier 2 / tier 3 split, with the "Loading…" guard and
   host tests for each ready level.
4. The `OMKIT.INI` module order and the `CORE.STB` write-on-change.
5. A boot-time line in the release log (`ready at N ms, tier 3 done at M ms`),
   so each round can be compared.

## Risks

- A cache that outlives a firmware change. Mitigation: the hash covers the
  checked regions, and the firmware version is in the key.
- Studio opened during tier 3. Mitigation: the ready levels, and every path
  through `library_key` and `workspace_key` checked at each level on the host.
- Deferred work running during a burst. Mitigation: skip passes while a job is
  in flight, and give up a step that overruns rather than block.

## What core and CREATPRF carry that Caduceus may not need (2026-12-07)

From b50's object sizes and the round 11 boot log (run `1837DAEC`). Code size
matters little: CORE.BIN is 149 KB and loads in tens of ms. Boot time and RAM
matter.

| Item | Cost | Needed by Caduceus? | Proposal |
|---|---|---|---|
| Optics layer (Bloom and Halation, `opticsdrv`) | 826 KB worker buffer and about 45 ms at every boot, plus a task at about 10 s; 25 KB code | Only when a recipe uses glow or halation (the log: "Bloom 0, Halation 0") | Set it up on first use, when a recipe with effects becomes current; free it when none is |
| CREATPRF's unlogged gap after "3 colour and 3 monochrome" | 178–214 ms | Unknown | Log it first (tier 1, step 2) |
| CREATPRF's firmware-table search | about 100 ms | Yes, once | Cache by firmware hash (tier 1) |
| Profile import from OM Workspace (`import.c`, four jumps in the USB code) | Small; hooks live in the USB path | Optional | An `OMKIT.INI` switch, off on the Caduceus card unless wanted |
| Hands-free bench test (`handsfree.c`, USB-mode hook) | Small | No (bench testing only) | A build or INI switch, off on release cards |
| Taskdump (29 KB buffer), debug service | 29 KB | Debug cards only | Already debug-leaning; make sure release builds leave them out |
| Log buffer (32 KB bss) | 32 KB | Yes, smaller on release cards | Size it by build |
| Native profile editor graphics (`editor.c`, 17 KB) | Hooks on the Color Creator renderer | Only if the camera's own profile editor is still used next to Studio | Keep for now; review once Studio covers editing |

The recommendation is switches, not a fork. CREATPRF and much of core are
shared with upstream, so a separately trimmed copy would drift. Gate each
feature behind an `OMKIT.INI` key or a lazy first use, with Caduceus's card
defaults turning off what it does not use. The full-screen and Color Creator
renderer hooks stay: Studio draws through them.
