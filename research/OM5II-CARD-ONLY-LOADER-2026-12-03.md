# A card-only loader for Caduceus on the OM-5 Mark II: feasibility and design (2026-12-03)

**Phase 1, research only. No build change.** This note uses three kinds of evidence:

- static reading of this repository at `5251736` (v0.3.0-dev14), its Ghidra cache, OMKit's code and docs
  (necrostaz/omkit `cc55893`), and Atlas records for OMKit, fenykl and the OM-3 Caduceus;
- one new OM-Emu trace of **stock** E148 1.1 start-up (OM-Emu `bdb3347`, [`tools/dev/boottrace.mjs`](../tools/dev/boottrace.mjs),
  results in [the trace JSON](OM5II-CARD-ONLY-LOADER-2026-12-03-boottrace.json));
- nothing new on a camera. "Camera" below means a camera result that another project or the owner reported. This
  build has none.

The question is whether Caduceus can work as OMKit does: one small, stable flashed loader that reads code from the card
and installs every other change at run time. Future features would then need only card files, and without the card the
camera would behave as stock.

## Answer in short

- **Feasible, with one boundary.** Every code hook and every UI table edit in v0.3.0-dev14 can be installed at run time.
  Each one already behaves exactly as stock until the state block P exists, which is to say until arming. Arming
  already happens 1–2 s after the live view, the same moment a card loader runs.
- **The boundary is the settings schema.** Caduceus stores Color / Monochrome Profiles natively: raw 111 = 11/12 plus
  903/989. Stock E148 cannot parse those values without the extended 111 tables. The stock firmware reads those tables,
  and the 1710 and 2228 ranges, **during start-up**: the trace shows them read by 2.9 s of emulated bring-up, and the
  2228 descriptor already at 375 ms. That is before any task could read the card. That data (about 6.8 KB, in
  space Caduceus already freed in section 2's data) has to stay flashed. The other way out is to change how Caduceus
  stores profiles to OMKit's model: store Natural and keep the profile elsewhere.
- **Recommendation:** a small stable **base** that is flashed once. It holds the loader, the settings-schema data and
  the resource aliases. Everything else, about 10.5 KB of code bodies, 28 hook sites and 43 UI words and tables, comes
  from `OM5MOD/CADUCEUS.BIN` and is installed at run time. Without the card the camera is stock **plus** selectable
  CP1–3 / MONO1–3 with their native controls, as in v0.1. It is not literally stock. That is a decision for the
  owner (§6).

## 1. How the other projects hook the firmware and load code

| Project (body) | Hook and timing | What is loaded, where | How changes are made | Basis |
|---|---|---|---|---|
| **OMKit** (OM-5 II 1.1) | One 5-byte `jmp` at `FastEndCb` `0x601b1362`, about 1.2 s after the lever and after the live view. It only creates task `OMK_LOAD` (priority 66, 2 KiB stack) | The task waits up to 30 s for all sections (`0xa26e2698` = `0x3ff`), runs once per boot (flag `0x615ee7c0` in section 9), skips if OK is held, then tries `fopen` 10 times over 10 s. It reads `OMKIT\CORE.BIN` (≤ 3 MiB) into `0xa345a000` through the uncached view, checks magic, length, word sum and ABI, then `calls 0x6345a010` (cached). `core` checks a firmware fingerprint, then loads modules into the DRAM gap past resource record 0 | **At run time.** Hooks are 5-byte `jmp`s that do not cross a 16-byte line. Displaced instructions must be position-independent. Bytes are checked before writing, written through the uncached alias one byte at a time, first byte last, under the firmware lock. CPUs 1 and 2 are not stopped. The I-cache is not invalidated. The D-cache is invalidated for re-read data (`0x608442e6`). Table words are written the same way | Code; camera, one developer body: core started on every logged power-on 1.4–1.7 s after the lever; "hooks work on CPU 0, 1 and 2 with the protection on"; the arena pattern-tested 76 times. Wi-Fi / USB start paths not verified |
| **fenykl** (E-M10 II 1.4) | A flashed loader runs `FENYKL.BIN` at power-switch and battery boots; OK held runs nothing | C plugins against an SDK | Hooks at run time. Its native menu tab is made by data writes into the menu tables at run time. It records that a code patch refreshes only the patching core's I-cache, so a patch spanning two lines can run as half a jump on another core | Atlas records (`capability.em10-ii-fenykl-loader`, `reference.hazard.stale-icache-other-cores`); maintainer's camera |
| **Caduceus OM-3** (E147) | Flashed hooks, mostly in a raised section 6 (GX1–GX4 probes) | `GUIDES.BIN`, `FILMROLL.BIN` (≤ 16 KB each) into `malloc` blocks at the first half-press, run cached | **No run-time code writes.** Flashed hooks call the blocks when they are loaded | [Options note](OM5II-CARD-CODE-OPTIONS-2026-11-27.md); its maintainer's camera |
| **Caduceus OM-5 II today** | `bg_site` = OMKit's `FastEndCb` site (`boot.s`) | `CADUCEUS.BIN` (26,276 B at dev14, ≤ 64 KiB) into `0xa3700000`, CRC and 29 build-word checks, run cached at `0x63700100` | No run-time code writes. 151 flashed ranges; flashed stubs reach the block through `cb_find` | The owner reports dev1–dev13 booting with `bg_site` (dev9 / dev10 "boot and work", 2026-12-02); not formally camera-tested |

nsud-dev's notes ([summary](OM5II-NSUD-NOTES-ROOM-GOTCHAS-2026-11-28.md)) add the same rules. Write code through the
uncached view. Keep state out of program memory. Guard every hook against a section that is not loaded yet. Do not act
on a card file during start-up.

## 2. Does E148's program run from RAM, and what does run-time patching need?

**Yes, all of it runs from DRAM** (code, OMKit `fw1100/system.md` §1.1; this project's section audit). The boot stage
places the pre-main area. Startup copies the initial area (`0x60030000..0x600e8800`) from flash. The section loader
(`0x60046418`) then loads sections 1, 8, 2, 3, 4, 5, 6, 7, 9 and 10 into `0x600eb000..0x6169d000`, decompressing the
LZ4 sections 6 and 7. Everything executes from the cached view `0x6…`. The same bytes are reachable uncached at
`0xa…`. One exception: `0x616a3000..0x616a4800` is copied to SRAM `0x47000800` (the sleep loop). A RAM patch there
would not reach the copy. **No Caduceus site is in it.**

What a run-time patch needs, on this body:

| Concern | Rule | Basis |
|---|---|---|
| Write protection (DbgSup `0x99700000`) | `0x60000200..0x60cbe7ff` (main image to the end of section 6) raises an NMI and a restart on a write through the cached view. Write **only through the uncached alias** (`+0x40000000`). Sections 7–10 are outside the range, but use the same rule. Of our 150 main-image ranges, 90 are in sections 1–6 and 60 in sections 7–10 | Code; camera (OMKit) |
| D-cache, CPU 0 | After an uncached write, CPU 0 may still hold the old line of a word it read before. Invalidate it with `0x608442e6` (invalidate without write-back; safe because the firmware never writes these lines, so they are never dirty) | Code; camera (OMKit) |
| D-cache, CPUs 1 / 2 | No coherency and no cross-CPU invalidate used by anyone. Data that CPU 1 or 2 reads must be uncached (our GPU shared block already is) or must be data the other CPU has not read yet. **Our data edits are UI and settings tables read on CPU 0** (inference from their readers; OM-Emu has no second CPU) | Code; OMKit |
| I-cache | The firmware has no run-time I-cache invalidate (OMKit). A 5-byte `jmp` inside one 16-byte line is seen whole, old or new. **7 of our 28 hook sites cross a line** (`read_hook`, `write_hook`, `display_hook`, `pm_s5`, `row_match_hook`, `sharp_style_hook`, `sharp_label_hook`). That is harmless when flashed, but at run time a stale first line plus a fresh second line is a torn jump (fenykl's hazard). These need re-siting, or a proven I-cache invalidate on CPU 0 (the AM33 cache control register; not checked here) | Static, this note |
| A task inside a site | A GUI task preempted between the displaced instructions would resume into the new bytes. Install with dispatching disabled, and only when no CPU-0 task's saved PC lies in any site range (TCB pools `0x62028f40 + 120·i`, OMKit `system.md` §3). CPU 1 / 2 sites (`c3d_hook` on CPU 1, `C3D_MAIN`) keep OMKit's rule: one 16-byte line, position-independent displaced bytes. OMKit installs this very site at run time | Code; OMKit camera |
| Already-run code | Never place new code at an address that ran earlier in this power-on (OMKit). The card body is new memory; hook sites are replaced, never extended | OMKit camera |
| The GPU renderer (CPU 1) | Unchanged: `c3d_hook`'s unarmed path reads one uncached word. Installing it at run time is OMKit's exact method | OMKit camera |

**This project's own history is a caution, not a contradiction.** The 8 November boot loop began at the first stores
*into the loaded image*. Those stores were repeated state writes through the **cached** view
([fault note](OM5II-IMAGE-STORE-FAULT-2026-11-11.md)). The design below writes the image once per power-on, only at
listed addresses, only after checking every address's stock bytes, and only through the uncached view. That is OMKit's
camera-measured method, but no build of ours has done it on a camera.

## 3. What has to exist before the card can be read

### 3.1 The earliest a loader can read the card

- `FastEndCb` runs about 1.2 s after the lever, after the live view (OMKit, camera). The file system is in section 4,
  and the medium must report MOUNT OK (`0x61e43b88/90/98` = `0xf000`). Our `bg_task` already waits for both, and that
  is when dev14 arms. Hooking earlier gains nothing: the card is not mounted before the GUI is up.
- So any change that has to be in effect **before about 1.5 s**, or before the medium is mounted, cannot come from the
  card.

### 3.2 What stock start-up touches (OM-Emu trace, new)

`tools/dev/boottrace.mjs` boots **stock** E148 1.1 in OM-Emu with factory settings. It records, for every byte that
v0.3.0-dev14 edits, whether stock code executes it or reads it in three phases:

- bring-up: reset to the shooting screen, 2.94 s emulated;
- a 1.5 s settle;
- a short UI session: Picture Mode, keys, MENU, a half-press.

OM-Emu does not run E148's section loader or `FastEndCb`, has no second CPU, and boots from factory settings. These are
lower bounds on what start-up touches.

| Touched during bring-up | First seen (emulated) | What it is |
|---|---|---|
| `pm_s5` `0x602e11fc` (executed 11,704×) | 375 ms | Custom-mode list copy, working copy → rows (settings load) |
| `wb_hook` `0x602d19b6` (84×) | 375 ms | The stock settings commit |
| `cp_item_desc` `0x60515694` (read) | 375 ms | Setting 2228's descriptor (CP button item; allowed list) |
| `read_hook` / `write_hook` `0x6091c66d` / `6bd` | 2.90 s | The UI settings read / write path |
| `color_profile_03` (group table, 111 entry), `_38` (111's records / values), `_50` (111's descriptor) (read) | 2.90 s | The 111 group read: raw (111, 361 [, 903, 989]) matched against the allowed records |
| `nd_1710_allowed_list` / `_count` (read) | 2.90 s | Setting 1710's (Live ND) descriptor |

Everything else (the other 22 hook sites, all pointer words, the item / column / action tables, the refresh cases,
`pm_timeout`, the side-panel tables, the availability table) was first reached in the UI session. Some, such as
`c3d_hook` and the image path, were not reached at all in OM-Emu. `0x602df14f` (the availability reset to i-Enhance)
and the mode-change handler `0x602d34ee` were not called.

### 3.3 Why the hooks are movable anyway

Every flashed hook tests `st_ptr` (or `cb_find`) first. Until P exists it replays the stock instructions and changes
nothing. That holds for `pm_s1/2/4/5` ("not armed: the stock copy only"), `wb_load`, `refresh_guard`, `cp_any_nd`,
`def_hook`, `container_info`, `gv_mode` / `gv_tone`, `label_get`, the GPU items and the rest. The refresh-case table
only tags `d2` and then takes the stock default. So "pre-arm" in this codebase means *reachable before arming, so it
must be resident*. It does not mean *behaves differently before arming*. Installing these hooks at arming time
therefore keeps dev14's behaviour, provided the install itself is safe (§2).

### 3.4 Classification of v0.3.0-dev14's 150 main-image ranges (+ the resource component)

| Class | Ranges | Bytes | Members |
|---|---:|---:|---|
| **(b) loader**, needed before the card | 1 (+ new body) | 5 (+ ~600) | `bg_site`; the loader replaces `boot.s`'s task |
| **(b) settings schema**, consulted by stock during start-up or making a persisted value valid; keep flashed | 63 | 6,786 | `color_profile_01..55`: 111's records and values, group membership 111 / 504 / 505 → 903 / 989, the rules masks, availability, carousel and labels (one coupled generator, `color_profiles.py`); `cp_item_values` / `cp_item_desc` (2228 allows ND32 / ND64); `nd_1710_allowed_list` / `_count` with `nd_step_selector` (1710 allows 5 / 6; the selector must handle every value the list allows); `sharp_d1..3` with `sharp_values` (904..906 −5..+2) |
| **(c) data stock reads only at start-up** | resource component `0x101` | — | `profile_icon_aliases` (39 aliases) and the dev10 column icons: record 0 is expanded into DRAM at start-up. Patching the expanded record at run time is possible in principle (`0xa3091000…`, outside DbgSup) but not researched; keep flashed |
| **(a) movable: code bodies** | 15 | 10,495 | `ext2`, `ext2b`, `ext2c`, `ext2d`, `ext3`, `ext5`, `ext6`, `ext7`, `ext8`, `ext9`, `ext10`, `wb_extension`, `wb_body`, `wb_profile`, `st_tint`. These become card code |
| **(a) movable: hook sites** | 28 | 172 | `label_hook`, `reset_hook`, `read_hook`*, `write_hook`*, `display_hook`*, `builder_hook`, `parent_hook`, `cp_any_hook`, `pages_hook`, `refresh_hook`, `creset_hook`, `pm_s1`, `pm_s2`, `pm_s4`, `pm_s5`*, `wb_hook`, `arm_hook`, `hook_str`, `st_hook`, `gs_hook`, `tv_call1`, `tv_call2`, `row_match_hook`*, `mix_hook`, `sharp_style_hook`*, `sharp_label_hook`*, `sharp_knob_hook`, `c3d_hook` (CPU 1). (* crosses a 16-byte line: re-site first) |
| **(a) movable: UI words and tables** | 43 | 536 | the paint / tone / filter / container / cursor / value / def pointers; the column, view and action pointers; the item words 111 / 5029 / 5374 / 5375; `tone_info_ptr1..3`; `extvec`; `refresh_cases`; `cp_rows_ptr` / `_count`; `pm_timeout_0..8`; `profile_side_*` (5); `shooting_nd32/64_bitmap`; `cp_button_items` / `_page`; `cp_nd_descriptors` (the copies the arm already links into the RAM hash). The two lists can move into the card body |

**Why the schema class cannot wait for the card.** This is static inference plus the trace.

- **The 111 tables.** The stock group read searches 41 records and returns the **last** one (mode 63, an ART filter)
  on a miss (OMKit `picture-modes.md` §2.2; `color_profiles.py`). A camera that saved raw 111 = 11, 903 = n would
  start with stock tables in place for at least 1.5 s.
  - During that window, and for the whole power-on if the card is missing, the UI reads an ART filter while the lower
    layers see a Color Profile.
  - The settings store is written back whole at power-off, menu close and sleep (OMKit §7.1). So anything that
    normalises 111 in that window persists.
  - In this project, `0x602df14f` reset 111 to i-Enhance with the stock availability table (OM-Emu,
    [base patch note](OM5II-BASE-PATCH.md#picture-mode-availability)).
- **The 1710 / 2228 lists.** A saved ND32 / ND64 choice is checked against its descriptor. Stock start-up reads 2228's
  descriptor at 375 ms.
- **Sharpness −3..−5 stored in 904..906.** Under stock descriptors it is a value outside the UI's list. Alpha10's
  restart came from an out-of-range image lookup (hypothesis, the
  [alpha10 report](OM5II-ALPHA10-CAMERA-2026-11-17.md)). Keeping the range flashed avoids the question.

## 4. Proposed design

### 4.1 Split: base (flashed once) and card

| Base (flashed, changes only when the settings schema changes) | Card (`OM5MOD/CADUCEUS.BIN`, changes freely) |
|---|---|
| `bg_site` + the loader and patch engine (§4.2) | All code (today's 10.5 KB of `ext*` bodies + today's 26 KB block) |
| The schema data (§3.4 (b), 6.8 KB, already in freed table space) and `sharp_values` | A patch table: 28 hook sites, 43 UI words / tables (708 bytes written into the image) |
| Resource component `0x101` (aliases, column icons) | Looks (`LOOKS.BIN`, unchanged) |

Result:

- **Flash room** goes from almost none to about 9.9 KB of code room free: the `ext*` filler returns.
- **Future features** that use existing settings, hooks and UI need only a new card file.
- A feature that needs a **new boot-validated setting, picture mode or resource** still needs a base reflash. That is
  the deliberate, rare exception.

### 4.2 The loader (flashed)

- **Location.** Section 2's tail `0x605af4b0..0x605af800` (848 bytes; today `ext2` / `wb_extension` / `ext2d`), or the
  freed old 111 record table `ext2b` (`0x604ef120..0x604ef520`).
- **Size.** Estimated 550–700 bytes:
  - trampoline about 45;
  - `acre_Task` about 40;
  - the task, about 160: sections, OK held, medium, `fopen` / `fread` / `fclose`;
  - header checks and a bitwise CRC-32, about 130;
  - the patch engine, about 180;
  - strings.
- **Site.** Unchanged: `FastEndCb` `0x601b1362`, the same 5 bytes as dev1–dev14. The owner has started those builds
  with it, and OMKit's camera with the same site.
- **Steps:**
  1. Wait for `loaded_bits` `0xa26e2694` = `0x3ff` (completed initialisation, not OMKit's submission word).
  2. If OK is held: end, stock.
  3. Wait up to 10 s for MOUNT OK, retrying `fopen`.
  4. Read the file into the uncached buffer. Check magic, loader ABI, base id, length and CRC-32.
  5. **Check every patch-table entry's current bytes against its recorded stock bytes. On any mismatch: write
     nothing**, record the reason in an uncached diagnostic word, and end. This is the firmware fingerprint: it covers
     every byte Caduceus will touch.
  6. `calls` the card's `init` (cached view, CPU 0). It allocates P as `arm_alloc` / `arm_gate` do today, waiting for
     the HLS event manager. It returns 0 to go on.
  7. With dispatching disabled, and once no CPU-0 task's saved PC is inside a site:
     - write the data entries, then invalidate their lines (`0x608442e6`);
     - write the hook entries, first byte last;
     - all through the uncached alias.
  8. `calls` the card's `start`: `fl_entry` / LOOKS, `gpu_init`, and the rest of today's `bg_task` after arming. End.
- **Why the engine sits in the loader and not on the card.** "Check every byte before writing any" is then reviewed
  once and frozen. A card bug cannot apply half a table. The card code still runs with full rights, so this is a
  robustness boundary, not a security one.

### 4.3 The card file, format 2

| Offset | Field |
|---|---|
| 0 | magic `CADB` |
| 4 | loader ABI = 2 (1 is today's block) |
| 8 | base id: the first 4 bytes of the SHA-256 of the base's flashed edits, assembled into the loader. A card file is accepted only by the base it was built for |
| 12 | header length, body length, CRC-32 of header (bytes after this field) + body |
| 24 | body load address (cached view) and size; entry offsets `init`, `start` |
| 40 | release string (for example `v0.4.0-dev1`, 16 bytes) and a 32-bit card build id |
| … | patch table: `{u32 address, u16 length, u8 kind (0 data, 1 hook), u8 flags (CPU-1 site, line-checked), stock[length], new[length]}`, 4-aligned |
| … | body: code, constants, then `.bss`, in whole 64-byte lines |

- **Buffer.** Move it from `0xa3700000` (64 KiB, with the GPU shared blocks at `0xa3710040…` right after) to
  `0xa3600000`, at most 512 KiB, running at `0x63600000…`. That stays inside OMKit's camera-tested
  `0xa3470000..0xa3780000`. The GPU blocks keep their addresses.
- **Linking.** The hook and table sections keep their firmware addresses in a card linker script, as in `layout.ld`
  today. `tools/mkcardblock.py` takes their bytes for the table instead of the flash image, and reads the stock bytes
  from the stock image. The sources (`hsl.s`, `films.s`, `boot.s`, `gpu.s`, `wb.s`) move with few edits: the bodies
  leave the `ext*` addresses for the body section.

### 4.4 Versioning, fingerprint, failure

- **Three version levels:**
  - base id (changes only with a reflash);
  - loader ABI (format);
  - release string and card build id (each card file).
- **What `mkrelease.py` does with them:**
  - writes the base package only when the base changes;
  - records both SHA-256s;
  - refuses a card file for an unknown base.

| Situation | Result |
|---|---|
| No card, no file, OK held at power-on | No patch: stock + base (profiles selectable; their own settings are no longer applied, §6) |
| Bad magic / ABI / length / CRC, another base id | File refused, nothing written |
| Any patch site's bytes not the recorded stock bytes (another firmware, another loader) | Nothing written |
| Card code faults at `init` / `start` or later | NMI, restart; a fault on every start is a loop. Hold OK or remove the card. Optional: an "installing" word in the DRAM gap, set before step 7 and cleared after `start`, makes the next start skip the card after a crash during install. That needs a camera check that the gap survives an NMI restart (OMKit keeps a RAM log there across resets) |
| A PC (USB) firmware update with the card in | The loader and its hooks run while flash is written (fenykl's hazard). Tell users to remove the card. The card updater (OK held) is unaffected |

### 4.5 Tooling and tests

- **`patch.py`, `mkrelease.py`.**
  - Base packages carry the base and its hash; card-only releases carry `CADUCEUS.BIN` plus `LOOKS.BIN`.
  - The installer's preimage, section-bound, compression and integrity checks stay as they are, for the base.
  - The card file gets its own checks: the stock bytes, the base id and the body bounds.
- **Static rules** (`tools/dev/static_rules.py`, `run_emulator`'s image-store watch).
  - "No store into the loaded image" gains exactly one exception: the loader's engine, at install time, to table
    addresses, through `0xa…` only. Every other store into the image still fails.
  - New check: every runtime hook site lies in one 16-byte line and displaces only position-independent instructions.
  - New check: no site lies in a range stock writes or in the SRAM copy.
- **OM-Emu.**
  - `boot_pre.mjs` already starts the task (OM-Emu does not run `FastEndCb`).
  - A new `run_loader.py` with these cases:
    - no card: every site still stock;
    - good card: after install, every patched range equals the card table's new bytes, and every hook's target
      resolves to the same symbol as in dev14's strict build;
    - card for another base: refused;
    - bad CRC: refused;
    - one site's stock bytes altered: nothing written;
    - OK held: stock;
    - card mounted late: loaded;
    - a watchpoint shows no cached-view store into the image.
  - All existing runners then run on the base plus card. They already put `CADUCEUS.BIN` on the card. They are the
    "dev14 behaviour identical" check.
  - OM-Emu cannot show caches, DbgSup, CPU 1 / 2 or the real loader timing. Those are camera stages.
- **Camera stages (owner):**
  1. base with a card file that has an empty table;
  2. data entries only;
  3. UI hooks;
  4. image-path hooks and `c3d_hook`.

  Each stage checks no card, OK held, sleep / wake and Wi-Fi / USB start.

## 5. Phase 2 outline (only after approval)

On a new branch:

1. Re-site the 7 line-crossing hooks while still flashed. Check them with the existing runners, so the move is
   separate from the delivery change.
2. Card format 2 and the loader engine. Use `run_loader.py` with a data-only table.
3. Move the hooks and UI words to the table, and the bodies to the card. All runners must pass; the strict build of
   the base must be unchanged.
4. A release candidate pair (base package plus card file). Camera stages as in §4.5.

## 6. Decisions for the owner

1. **"Without the card the camera behaves as stock."**
   - **Base option (recommended, keeps dev14 identical):** without the card, stock plus selectable CP1–3 / MONO1–3,
     ND32 / 64 and the Sharpness range. Today, without the card, the flashed code still arms at the first half-press
     and applies a profile's own settings. In this design it would not: photos keep the effective values last applied,
     and profile edits made without the card do not reach them.
   - **OMKit model:** to be literally stock, profiles must be stored as Natural, with the profile number kept outside
     the stock schema, as OMKit's CREATPRF does. That changes how custom modes, menu saves and existing users' settings
     behave, so dev14 behaviour cannot stay identical. It is a larger port.
2. **OK held at power-on** would mean stock until power-off, as in OMKit and fenykl. Today it only skips the
   background arm, and the half-press still arms.
3. **Run-time image writes.** Is the owner willing to reintroduce writes into the loaded image (once, uncached,
   checked) given the 8 November history? OMKit's camera evidence covers the method on E148 1.1, not our build.
4. **OMKit coexistence** stays impossible: the same site, section 2 tail and arena. Changing that is out of scope.

### Owner's decisions (2026-12-03)

1. **Base option approved.** Without the card the camera need not be strictly stock (a flashed base is not stock
   anyway). Keep the settings-schema data, the resources and the loader flashed; dev14 behaviour stays identical with
   the card.
2. **No OK-held bypass.** A flashed camera always loads the card when the card file is present and valid. The loader
   drops the `key_up` check. Recovery from a card file that faults is to remove the card or delete
   `OM5MOD/CADUCEUS.BIN`, and the optional "installing" crash marker (§4.4) becomes the automatic fallback. The OK-held
   card **updater** path is OM's own and must stay unaffected: check that the loader cannot run when the updater
   starts, or make it do nothing then.
3. **Run-time image writes approved:** once per power-on, through the uncached alias, after every site's stock bytes
   are checked.

## 8. Phase 2 implementation (2026-12-03, branch `claude/busy-ritchie-jfiflk`; emulator only)

Camera diagnosis of this implementation (its 14 ms lock, and the fix): [OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md](OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md).

Development candidate `releases/v0.4.0-dev1`: package `e25c57cc…afb1`, card file `1cfb31ce…5281`, base id
`0xc2b2e682`, plus staged card files for the camera stages of §4.5. **Not camera-tested; not a release.**

**What is flashed (the base).**

- FastEndCb's hook at `bg_site` `0x601b1362`.
- The loader, 725 bytes at `0x605af4b0` in section 2's tail, with 123 bytes left.
- The patch engine, 570 bytes at `0x604ef064` in the old 111 record table.
- The settings-schema `data_edits`, `base.s` (Sharpness −5..+2: `sharp_values`, `sharp_d1..3`) and resource
  component 0x101.
- `firmware/om5ii/base.ld` links `loader.s`, `base.s` and the generated `base_id.s`.
- The base id is `tools/base_id.py`: SHA-256 over the data edits, the resource aliases and `base.s`. It excludes the
  loader's own code.

**What is on the card.**

- `firmware/om5ii/card.ld` links `hsl.s`, `films.s`, `boot.s`, `gpu.s`, `wb.s` and `cardblock/*.s` as one image.
- Sections at main-image addresses become table entries. `tools/mkcardblock.py` makes them, alongside
  `patch.json`'s `card_data_edits`: the Picture Mode timeouts, the side panel, ND32 / 64 bitmaps and the CP button
  items.
- That is 70 entries: 42 data entries and 28 hooks, each hook inside one 16-byte line.
- The body is at the fixed address `0x63601000`.
- Every entry maps to the same symbol as in the step-1 flashed build.
- `boot.s`'s `card_init` and `card_start` replace the old background task. `card_init` clears `gpu_sh_u`, waits up
  to 10 s for HLS, allocates P and sets `ST_PEND`. `card_start` links the extra setting descriptors, reads `LOOKS.BIN`, publishes the card block (`cb_load`) and
  runs `gpu_init`. The settings-writing refresh stays at the first half-press.

**Loader behaviour** (`loader.s`, diag word `0xa377ff08`):

- It waits for the sections.
- It skips the card once after a start that crashed, using the install marker `0xa377ff00`.
- It waits up to 10 s for a medium (3).
- It does nothing while `DCOLYMP/E1489999.BIN` is present (4).
- It reads at most 512 KiB.
- It checks the whole file: another base (7), CRC-32 (9), entries, and every site's stock bytes (10).
- It calls `init`, which may refuse (11).
- It waits until no CPU-0 task's saved stack points into a site (12 = busy). Saved stacks it cannot read are
  skipped.
- Under the firmware lock it writes the data entries, then the hooks (byte 0 last), through the uncached alias.
- It drops the data lines from the D-cache.
- It calls `start` (14 = done).

**Tooling.**

- `patch.py` has `check_card`: it repeats the loader's checks against the release's base. A card-only release
  needs its base release.
- `mkrelease.py` uses schema `caduceus-om5-release/2`, with base and card-only releases.
- `static_rules.py` covers both units:
  - the hook-line rule;
  - no table entry in a range stock writes (`0x61110d0c..18`, `0x61111114..20`) or in the SRAM copy.
- `run_emulator`'s image-store watch accepts only the engine's install-time uncached stores to table addresses
  (`install_stores`).
- `tools/dev/sess.mjs` starts the loader in OM-Emu, which does not run FastEndCb. It stubs the D-cache drop
  `0x608442e6`, on which OM-Emu faults. Every `--ready` session settles a fixed 3 s.
- `mkcardblock.py --stage 1..3` makes the camera-stage files:
  - 1: an empty table and a stub body. The real body without its data entries traps in OM-Emu at `0x602e182d`.
  - 2: data only.
  - 3: plus the 22 UI hooks.
  - Stage 4, the full file, adds the image-path hooks `arm_hook`, `st_hook`, `gs_hook`, `builder_hook`,
    `mix_hook` and `c3d_hook`.

**Behaviour differences from dev14.**

- With the card file, none are intended or seen in OM-Emu.
- Without the card, the file, or an acceptable file, the camera is stock plus the base. Half-press arms nothing:
  dev14's flashed code armed at half-press even without the card.
- Removing OK-held at start-up as a bypass is the owner's decision.

**Known residuals.**

- The engine writes bytes, so a 2-byte immediate such as `pm_timeout_5` (8000 → 30000 ms, `0x60e3c8de`) read
  in the middle of its write would be torn: 30016 or 7984 ms. That is benign, one odd Picture Mode timeout.
- CPU 1 / 2 are not stopped while the hooks are written. Each hook is one jump in one line with byte 0 last, and no
  site is a branch target. The I-caches of CPU 1 / 2 are camera-only, as are `c3d_hook`'s timing and DbgSup.
- If the HLS event manager is not ready within 10 s, `card_init` arms nothing. The half-press then arms, as in
  dev14 (stage 4 only: `arm_hook` is an image-path site).

## 7. Not established

- Which stock code runs on a start-up with a **saved** Color Profile, a custom mode on the dial, or ND32 saved. The trace
  used factory settings. A Phase 2 trace should seed the settings store as the
  [base patch note](OM5II-BASE-PATCH.md)'s power-cycle approximation did.
- Whether CPU 0 has a usable I-cache invalidate (the AM33 cache control register) or the 7 sites must move.
- Which CPU runs `builder_hook`, `st_hook`, `gs_hook` and `mix_hook`. Their `jmp`s do not cross a line, so OMKit's
  rule covers them either way.
- That the DRAM gap survives an NMI restart (the optional crash marker).
- Every camera-only point above: timing, caches, DbgSup, CPUs 1 / 2, Wi-Fi / USB starts, PC updates.
