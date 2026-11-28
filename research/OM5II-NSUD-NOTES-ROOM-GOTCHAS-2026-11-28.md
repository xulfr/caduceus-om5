# Room for code and gotchas from another project's notes (2026-11-28)

**Review of another developer's published notes and message, checked against E148 1.1 stock and OM-Emu. Nothing here
is camera-tested on an OM-5 Mark II.** Sources:

- nsud-dev, *olympus-firmware-notes* (pages last reviewed 2026-11-27):
  [make room for code](https://nsud-dev.github.io/olympus-firmware-notes/firmware/patching-techniques.html#2-make-room-for-code),
  [load feature code from the card](https://nsud-dev.github.io/olympus-firmware-notes/firmware/patching-techniques.html#21-load-feature-code-from-the-card),
  [spare space (memory map)](https://nsud-dev.github.io/olympus-firmware-notes/hardware/memory-map.html#spare-space-for-our-code),
  [gotchas](https://nsud-dev.github.io/olympus-firmware-notes/reference/gotchas.html). Their camera results are mostly
  on the **E-M5 III 1.7** (also OM-3 1.1 by a third party); the OM-5 II appears there as firmware-read only.
- A message from that developer to the owner (2026-11-28): in their OM-5 II software on the E-M5 III they raised the
  end of section 1 from `0x60241000` to `0x60243000` (8 KB more; "the section 1 work is at `0x600463c7`"), and they load
  card code into RAM `0x61700000..0x619c0000`, which the stock program does not touch.

## The rules (as the notes state them)

1. **Leave a gap after a raised section end.** "A section end raised right up to memory another core uses reset the
   camera at every power-on." Keep at least a cache line, better **a 4 KB page**, free after the new end.
2. **Keep patch state out of program memory.** "Storing a byte into code memory restarted the camera on two other
   bodies. Keep state on the heap."
3. **Write code through the uncached view** (cached writes reset the camera; also for data words kept in a code
   section). Raising an end makes slack load with its section; unloaded gaps are not guaranteed clean (leftover data
   on the OM-3, not 0xff). Prove a new region first with a small routine, and record each region in a memory map.
4. Also listed: never jump into a section not yet loaded (guard every hook); don't act on a card file at start-up; keep
   data aligned (misaligned words fault on the camera but not in simulators); check every address against stock;
   the emulator is not a boot test.

## What this means for Caduceus on E148 (checked here)

- **Rule 2, fixed in `52aded2`.** The WB row's "came from Picture Mode" flag was a byte inside `CADUCEUS.BIN`, i.e. in
  loaded program memory, written through the cached view. It now lives on the heap at **P+18** (`ST_WBPM`, free between
  `CB_STATE` 17 and `CB_TAB` 20). A scan of `firmware/om5ii/*.s` and `cardblock/*.s` found no other store by address
  into a code region (the only absolute stores are `st_handle` / `st_handle_u`, kernel RAM). `run_emulator` already
  rejects stores into the loaded main image beyond stock's. `run_wb_row` 11/11 and `run_page_graphics` 16/16 after the
  change (OM-Emu).
- **Rule 1.** Caduceus raises no section end today: every `.ext*` range lies inside a stock loaded section (`.ext5`
  ends exactly at section 5's end `0x60846000`; section 6 starts at `0x60847000`). The rule applies the day we raise one.
- **Rule 3.** We write no code at run time. The card block is read into `0xa3700000` (uncached view) and run from the
  cached alias, as the notes advise and as the OM-3 learnt ("lk7").

## Section 1's end on E148 (static, stock)

- The developer's addresses are E148 1.1's: the native end selector `0x600463af` (`tools/om5ii_boot_audit.py`) jumps
  through `0x60047868`; case 1 is `mov 0x60241000,d0` at **`0x600463c5`**, its immediate at **`0x600463c7`**.
  Section 1 is `0x600eb000..0x60241000`, uncompressed, source `0x4084a000`; section 2 starts at `0x6029f800`, so the
  gap after section 1 is about 378 KB ([room options](OM5II-CARD-CODE-OPTIONS-2026-11-27.md)).
- `0x60241000..0x60243000` is **all 0xFF** in E148's expanded main image (8,192 bytes). Raising the end to
  `0x60243000` would leave about 370 KB before section 2: rule 1's 4 KB gap is easily kept.
- **Not established:** that the slack is unused RAM at run time on an OM-5 II (unloaded gaps need not be clean, and no
  OM-5 II probe exists), and whether a raised section-1 end boots on E148 (the developer's result is on their body; it
  touches the boot path, where this project's black-screen failures came from). The OM-3 proved its section-6 raise
  with GX-style probes; an E148 raise would need the same, one camera round each. Section 1 is always-ready, so code
  there is reachable before arming without a guard, which would help the pre-arm stubs (`.ext6` 7 bytes, `.ext5` 8
  bytes left).

## RAM `0x61700000..0x619c0000` on E148

- **Static:** 6,768 4-aligned words in E148's expanded image fall in this window (either alias), most in
  `0x6172xxxx` / `0x6174xxxx` (part may be coincidental instruction bytes). That is far more than "no code references";
  the E-M5 III's free window need not be free on the OM-5 II.
- **OM-Emu (`bdb3347`, `52aded2` card block):** a `--gap=61700000-619c0000` watch saw **no access** through start-up,
  Picture Mode, the WB row and grid, a shot (S2) and playback. The watch works (a control run on `0x61e58000` logged
  hundreds of accesses). Bounded emulation: no ISP, video, Wi-Fi, second CPU.
- Caduceus keeps `0xa3700000` (inside OMKit's arena past resource record 0, pattern-tested 76 times on an OM-5 II
  camera by OMKit). The E-M5 III window is a candidate only after a camera RAM check on an OM-5 II.

## Next (owner's call)

- If more always-ready room is wanted: an E148 section-1 end probe (`0x600463c7`: `0x60241000` → `0x60243000`, a pattern
  written and read back from the new 8 KB, logged to the card), as the OM-3 GX1 probe was. Camera only.
