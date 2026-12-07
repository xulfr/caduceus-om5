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
| 0004 | **picture mode key event** `OMK_EV_PM_KEY` (API 24): a hook at the Picture Mode screen's action `0x60ed5c18` (GUI task); NOTIFY_BEFORE / REPLACE / NOTIFY_AFTER; OK (press, release, hold), MENU (press, release), INFO, the four arrows, both dials with steps. A REPLACE handler can take a key from the firmware; NOTIFY_AFTER sees the screen closing. Key numbers traced on stock in OM-Emu | `driver: pmkey` |
| 0005 | **Color Profile value write** `prof_write` (API 25): only during an OK press the module takes through 0004, in that call; up to 32 of the Color Profile settings (Sharpness, Contrast, 36 saturations, tone H/M/L) with the stock descriptors' ranges, all checked first; written through the firmware's setter `0x60855cdc`, the one the legacy look writer used | `driver: pmkey`, `core: all` |
| 0006 | **Profile change event and white balance** (API 26): `OMK_EV_PROF_CHANGE` (from, to) after a picture mode write changed the profile (GUI task, after the firmware's setter and the rebuild; from the UI write wrapper, no new hook site); during it (and the OK / INFO press of 0005) `prof_write` also takes the WB mode 1578, the custom Kelvin 1632 and the shifts 1580..1605 (stock descriptor values), and `prof_read` reads the same settings through the firmware's getter `0x602d000d` | `driver: pmkey`, `core: all`, `module: events` |
| 0007 | **Visits** (API 27): `visit_begin` from a module's own picture mode key handler opens a visit (the module's time on the screen with keys taken; one at a time, a nonzero generation); core ends it when the screen closes (the key handler's `leave`, a half-press), on sleep and at power-off, and calls the module's end callback once with the reason; `visit_end` / `visit_now`. The base for the shelf's drawing (G3) and its keys | `core: visit` (host) |
| 0008 | **Module drawing on the strip** (API 28): `ui_draw` during a module's visit publishes a CANI drawing (up to 320 records, 64 KiB; checked by core, copied into one of two arena buffers). The strip's item handler (111, put in place of its dispatcher stub as OMKit puts the editor items) gives the panel the Color Creator background while a drawing is published, so the GUI orders the drawing there and the renderer draws the module's records (`EDP_MODULE`); the screen's panel update runs after the key handler (the legacy `fl_repaint`), and a key the visit takes restarts the screen's timer as its own keys do (the legacy `ui_activity`). Same mechanism as the legacy film roll on the strip (dev13). Needs the profiles service (CREATPRF) | `core: draw` (host); `omkit-caddrawt-draw` (emulator) |
| 0009 | **Stills sharpness below the camera's range** (API 29, phase 8): `prof_sharp(m, prof, value)` gives a colour profile's stills -5..-3 while its stored Sharpness is the stand-in -2 (a Sharpness changed on the camera takes over again). The profile block carries it; the shooting hook writes it into S+28694, which `0x6041eaae` copies into D+5522 before recording (B+1795, the detail gain: -5 is off; static). Live view keeps -2 | `core: all` (host); `omkit-cadcolor-edit` (the stored -2; OM-Emu takes no stills) |
| 0010 | **A module's drawing on the whole screen** (API 30): `ui_draw` also takes a 720 x 480 drawing (limits 512 records, 96 KiB). While one is up, the Color Creator kind's C3D geometry rows (`0x60f584d4 + 240`, HDMI `0x60f58d44 + 144`) are kind 7's (720 x 480 at 0, 0; 640 x 480 on some EVF / HDMI modes), read at the strip drawing's next start, and the renderer (CPU 1) drops its cache lines of them every frame; the picture mode window's page controller (+416) and panel (+456) are hidden with `set_visible`, shown again at the first panel update without one. Renderer centring by the drawing's size | `core: draw` (host); `omkit-cadcolor-edit` (OM-Emu: both widgets' visible bit clear during the visit, set after MENU; the C3D layer is not composited there). Geometry and EVF / HDMI: camera only |
| 0011 | **Live ND32 / ND64 in place of ND16** (API 31, phase 8): `nd_ext(m, step)`, step 5 or 6. The shooting parameters' property reader word `0x626ffa0c` (`0x6023dabe`) is swapped by the core task, once the firmware has registered it, for a wrapper turning property 7745's step 4 into the step (the exposure selector `0x6023c7c1` and the frame count `0x6023ca4c` both read it there); the step selector `0x6023c850` gets a jmp (`drv_code_jump`) to a version taking steps 1..6 (nd64.py's bounded addition). The camera shows ND16 | `core: all` (host); OM-Emu: the selector's jmp in place (the word stays 0 there, Live ND does not run); shots: camera only |
| 0013 | **Full screen as the camera's C3D kind 7** (fix to 0010; camera 2026-12-06 showed garbage): the geometry-row swap is gone. While a 720 x 480 drawing is published, mode 1's word of the display module's five mode-to-kind tables (`0x6051cccc`..`0x6051cd7c`: plane, start, frame, frame data, end) points at its kind-7 case, so the strip's drawing is a native kind-7 one (720 x 480 surface, kind 7's plane, renderer `0x60ccfaa7` with a second hook, end); the words go back once that drawing has ended. `ui_draw` gives -4 for a full drawing when the tables or the hook differ. Widgets hidden again if shown; log lines at the start and the end ([diagnosis](../research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md)) | `core: draw` (host). OM-Emu not run for it (node 24 unavailable); renderer, plane and EVF / HDMI: camera only |
| 0014 | **Picture Mode entry from the super control panel, full screen without the camera's controls** (API 33). `OMK_EV_PM_ENTRY` (from, item, taken): the panel's Picture Mode cell (item 111, `0x60ecf516`) arms it, the screen's constructor end (`0x60ed5df9`) sends it once the screen is built (GUI task, 2 s window); a REPLACE handler may open a visit there, the screen staying for its keys. While a full drawing is published, each panel update leaves block 0x115 (`panel+16`, 252 bytes: the column's and the strip's descriptors) blank but the background byte, so the screen shows none of its own controls; its next update without the drawing fills it again (the widget hiding of 0013 is gone). `OMK_PM_LEAVE_SHOOTING` as a key's `leave`: the screen stays for that key (the drawing goes down, the screen draws itself), then its own timer, set to 0.3 s, closes it to shooting; a module's other `leave` states now also clear the next screen's argument block (`0x6235f404`) as the screen's action does. The kind tables come back only after 400 ms without the kind-7 drawing; restarts are logged | `core: all` (host: entry dispatch taken / passed on). OM-Emu `run_scp.py`: Natural, Color Profile 1 (apply, to shooting, reopen), EVF, `scp = off`. The C3D frames, the plane and the EVF / HDMI output: camera only |
| 0015 | **Picture mode chosen from a visit** (API 34): `pm_select(m, prof)` - Color / Monochrome Profile n or Natural, only for the module whose visit is open, during its OK press (not INFO, not a profile change), not where the camera mode keeps its own picture mode. Written through the UI settings object's own write method (object `0x6218e9f8`, pointer `0x61e44380`, method table `0x60bb6ad0` +0 checked to be the profile service's), picture mode 111 and then the control panel's recent mode 2149, as the strip's OK writes them: the profile service, `OMK_EV_PROF_CHANGE` and the firmware's rebuild run as for the strip | `core: all` (host: refusals, owner, window). OM-Emu `run_scp.py` `studio-scp-dest`: Natural → Colour Profile 2 chosen and the look written, the camera's screen then on C2 |
| 0016 | **The screen's timeout with a module's drawing up leaves as OK does** (no API change). The inactivity timer reaches the screen's action as event `0x972b` (OM-Emu, traced). With a visit open the drawing goes down first, the screen draws itself again, and its timer closes it `PM_LEAVE_MS` later. Camera, 2026-12-06: the 30 s timeout over Studio went back to shooting, then no response and a restart |
| 0017 | **No Picture Mode key while a full drawing comes down** (no API change). After a full drawing goes down, the five C3D kind tables stay swapped until the kind-7 drawing has ended (about 0.3 s on the camera). The key hook drops every key meanwhile, for 1.5 s at most (logged once: `pm: keys dropped while a full screen comes down`), and arms the screen's timeout again. OM-Emu runs no C3D, so the tables come back at once there and the drop is not exercised (`studio-scp-quick` is a no-crash check). Camera, 2026-12-06: moving Colour Profile 2 -> 1 just after MENU from Studio restarted the camera. Also: the end line's `ms after the end` |
| 0018 | **The screen's dial hints left out during a full drawing** (no API change). Camera, redesign card: the Picture Mode screen's "Color" / "Vivid" hints showed at the upper right over every Studio page. They are child 6 of the panel, shown from byte 1 of block 0x115, which 0014 must keep (with bytes 1 and 2 both 0 the panel's layout `0x60dad4eb` drops the background the drawing is on, `chgBackGround` at `0x60dad4c5`). A jmp at `0x60dad513` (context before and after checked) hides child 6 only while a full drawing is up and byte 0 (the column) is 0, the block 0014 blanked; otherwise the camera's own flags and value. Optional: if the code differs, a warning and the hints as before | OM-Emu `run_scp.py` (no crash, Studio cases pass; OM-Emu does not composite the screen while Studio is up, so the hints themselves are camera only) |
| 0019 | **Color Creator chosen from a visit** (API 35): `pm_select(m, OMK_PROF_CC)`, `pm_mode()` reports the picture mode in force | `core: all` (host); OM-Emu `run_scp.py` |
| 0020 | **The camera's own picture modes** (API 36): `pm_stock`, `OMK_PROF_STOCK(n)` for Studio's Camera tab | `core: all` (host); OM-Emu |
| 0021 | **Live ND32 / ND64 mark** on the shooting screen (no API change): the Live ND16 mark picture built from the camera's own at run time | OM-Emu; camera pending |
| 0022 | **The camera's own tone for the ISP owner** (API 37): `isp_camera_tone` (stills and live), the base for CADCOLOR's freeform curve | `core: all` (host) |
| 0023 | **Effects on Colour Profiles and Color Creator** (API 38, unreleased): `prof_effects(m, prof, omk_prof_fx)` - glow and halation (strength, radius and threshold steps), grain (strength, tile, chroma), clarity (optics PAIR route) and shading (the firmware's shading pass, hook at the setup gate `0x6038a5ad`) on key-11 stills while that mode is in force | host (`module`, `driver: optlayer`); not run in OM-Emu or on the camera |
| 0024 | **No screen timeout over a full-screen visit** (no API change, FW-8): the timer starts again; a small drawing still leaves as 0016 | OM-Emu `studio-scp-timeout` |
| 0025 | **Effects without grain tiles** (no API change): the grain route's hooks go in with no `GRAIN` files; clarity, shading and optics run on key-11 stills with a bare texture row | host (`module`); not run in OM-Emu or on the camera |
| 0026 | **Log: warnings and errors to the card at once** (no API change): a WARN/ERROR line is written at the next 250 ms service; a steady stream every 1 s (was 3 s) | host build; camera pending |
| 0027 | **The custom mode in force** (API 39): `pm_custom()` 1..4 while the dial's C1..C4 recall is in force (setting 41), 0 none; the menu's recall is not seen | host (`core`); not run in OM-Emu or on the camera |
| 0028 | **Fix for 0023: the shading hook re-sited; a failed grain install takes its hooks out** (no API change): G at the setup gate's mode test `0x6038a5a1` (the old site crossed a 16-byte line: every start logged `step 92` on the camera, with half the grain hooks left in); a later failing step now removes the hooks already in | host build; camera pending |
| 0029 | **Fix: the screen's own controls stay hidden on the way to shooting** (no API change): after a module's full drawing goes down with `OMK_PM_LEAVE_SHOOTING`, the screen's panel updates leave out its strip, column and title until its timeout closes it (at most 1 s); the camera showed Color Creator and the strip for that moment | host build; OM-Emu (`studio-scp-dest`, read 60 ms after the OK); camera pending |

## Modules

| Module | Caduceus feature | Uses |
|---|---|---|
| `CADPMTO` | Picture Mode stays open 30 s after the last input (legacy: `firmware/om5ii/pm_timeout.py`). `[CADPMTO] timeout = 0..32` s | `ui_timeout` (patch 0001) |
| `CADCOLOR` | the colour engine over CREATPRF's Color Profiles: Hue and Lightness of the 12 colours (legacy `hsl.s` `builder_hook`), Color Mix (legacy `mix.s`), shadow / midtone / highlight tints, Tone Balance, Blacks and Whites (legacy `st_tint`, over the camera's gamma). `[CADCOLOR] cpN_hue`, `cpN_light` (12), `cpN_mix` (6), `cpN_tints` (colour, strength × 3), `cpN_balance`, `cpN_blacks`, `cpN_whites`, `scope`. Owns the ISP service (excludes FILMLOOK). **Looks** (phase 3): `OMKIT\CADCOLOR\LOOKS.BIN` (OM5F v1, the LookLab / `card/mklooks.py` file); INFO on a Color Profile on the mode strip steps it to the next look: its saturations, Contrast, Sharpness and tone H/M/L are written into the profile during the press, its Hue / Lightness replace `cpN_hue` / `cpN_light`; kept per profile in the module's store. Not applied: Shading, the WB shift. Since 0.2 (API 27 / 28) INFO on a Color Profile opens **the shelf** (Codex's compact shelf, phase 7) over the strip: arrows and dials browse, OK applies the look (and its WB shift), MENU goes back; `[CADCOLOR] shelf = off` steps as before. Since 0.3 INFO on the open shelf opens **the editor** (phase 7b, Codex's `editor.c`): pages Hue, Lightness, Colour mix, shadow / highlight tint, tint balance, blacks / whites, Sharpness -5..+2 (since 0.3; below -2 stills only, API 29) (UP / DOWN page, LEFT / RIGHT colour, dials value, INFO reset); OK keeps them as the profile's own (store), ahead of the INI and the look; applying a look drops them. Since 0.4 (API 30) the shelf and the editor cover **the whole screen** (`fullscreen.c`: the 256 x 256 frame scaled 15/8 onto an opaque 720 x 480 one; the screen's widgets hidden by core); `[CADCOLOR] fullscreen = off` keeps the 256 x 256 surface. Since 0.7 (API 33) the super control panel's Picture Mode cell opens **Studio directly** (with STUDIO.BIN, `fullscreen` and `shelf` on): on a Color Profile its library, on a Monochrome Profile its recipes, on any other mode (Natural ...) the colour library with no profile to apply to (OK says so); OK applies and goes back to shooting; MENU is **Stock modes** (the camera's own screen and strip). `[CADCOLOR] scp = off` keeps the camera's screen there. Also 0.7: INFO on any library entry opens **Actions** (Edit a saved copy in place, Edit as new copy, Mix with... - B's share 0..100 %, `recipemix.c`, the browser's `mix.mjs` on the same vectors -, New neutral recipe, Capture Colour Profile n, Rename, Delete); on a mode without a Colour Profile OK asks which one and chooses it (API 34, `pm_select`); a midtone tint page. **Color Creator home** (API 35, owner 2026-12-06): with STUDIO.BIN and `[CADCOLOR] home = cc` (the default) every colour recipe goes to the stock Color Creator whatever mode is up: OK chooses it (`pm_select(OMK_PROF_CC)`) unless it is up, the tables apply while `pm_mode()` says Color Creator, no Colour Profile cell is written (only the look's WB shift; the recipe's saturations, Contrast, Sharpness and tone wait for Color Creator's own cells), CP1-3 render as the camera's own; the recipe lives in slot 2's data; mono keeps its Monochrome Profile home. `home = cp`: the earlier Colour Profile home | ISP service; sector shifts (0002); camera gamma (0003); matrix and gamma parts; key event (0004); `prof_write` (0005); store; files |
| `CADND` | Live ND32 / ND64 (phase 8): `[CADND] nd16 = 64` (16, 32, 64) - what the camera's Live ND16 shoots as; the shooting screen's Live ND mark reads ND32 / ND64 (0021), the menus still say ND16. Not camera-tested | `nd_ext` (0011, 0021) |
| `CADKEYT` (test only, `cards/keys.ini`) | none: checks patches 0004 and 0005 in OM-Emu. Takes OK on the Picture Mode screen (the screen stays open) and writes Color Profile 1's Yellow saturation 3, Contrast −1, Highlights 2 during it. Never on a camera card | key event (0004); `prof_write` (0005) |
| `CADDRAWT` (test only, `cards/draw.ini`) | none: checks patches 0007 and 0008 in OM-Emu. INFO on the strip opens a visit and draws a dark panel with a marker; the arrows and dials move the marker (taken), OK and MENU end the visit (taken). Never on a camera card | visits (0007); `ui_draw` (0008) |
| `CADWB` | white balance per profile (phase 5; legacy `wb.s`): Color Profiles 1..3 and Monochrome Profiles 1..3 each keep a WB (mode, Kelvin, the mode's A-B / G-M shift), the stock modes and the film look share one more. On a profile change the WB in use is kept as the old profile's and the new one's is written in the same write; a profile with none keeps the WB in use. Records in the module's store; `[CADWB] cp1..cp3, mono1..mono3, other = mode,kelvin,ab,gm` while the store has none, `mono = off` to share. WB mode names are not mapped yet (the camera's numbers) | profile change event and WB in `prof_read` / `prof_write` (0006); store |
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

## Results (2026-12-05, OM-Emu and host only)

Hashes: see `expected.json` (reproduced by `build.py --check`). OMKit host tests with the queue: release 37 ok, debug
65 ok; module tests `cadcolor: colmap`, `cadcolor: looks`, `cadwb: wbrec` ok. OMKit's loader image reproduces OMKit's recorded main
payload `7fd53be3…`.

| Case | Keys | Picture Mode states | Timer | Cells read back at the end |
|---|---|---|---|---|
| `stock` (no loader) | open, idle 10 / 20 / 32 s | closed / closed / closed | 8000 ms | — |
| `omkit-module-off` | same | closed / closed / closed | 8000 ms | — |
| `omkit-cadpmto` | same | **open / open** / closed | **30000 ms** | — |
| `omkit-cadpmto-tampered` (one place pre-set to 12345 ms) | same | closed / closed / closed | 8000 ms (nothing written) | — |
| `stock-keys` | open, OK, MENU | open / closed / menu (`0xb02`) | 8000 ms | 928, 908, 976 = 0, 0, 0 |
| `omkit-cadkeyt-keys` (CADKEYT takes OK, writes 3 cells) | same | open / **open** / menu | 8000 ms | **3, −1, 2** |
| `omkit-cadcolor-looks` (CREATPRF + CADCOLOR with LOOKS.BIN, `shelf = off`) | open, then right + INFO × 12 | open | 8000 ms | CP1: **1, −1, −4** (look 1); CP2: **3, 2, 2** (look 2); CP3: 0, 0, 0 (look 3 has none there) |
| `omkit-cadcolor-shelf` (CREATPRF + CADCOLOR, shelf on) | open, right × 8 onto CP1, INFO, right, OK, MENU | open / open / open / menu | 8000 ms | CP1: **3, 2, 2** (look 2, chosen on the shelf); CP2, CP3: the camera's own (1, 3 and 4, 4) |
| `omkit-cadcolor-edit` (the shelf card) | open, right × 8 onto CP1, INFO, INFO (editor), main dial 1 step, UP (Sharpness), rear dial 5 steps (-5), OK, MENU | open × 7 | 8000 ms | our drawing (a new buffer) after every step but MENU; CP1 the camera's own but Sharpness 904 = -2 (the stand-in) |
| `stock-wb` | open, right × 9, left × 2 | open | 8000 ms | WB 1578, 1632, 1592, 1605, 1580, 1593 (getter) = 0, 5400, 0, 0, 0, 0 |
| `omkit-cadwb-wb` (CREATPRF + CADWB, `cp1 = 9,5400,-3,2`) | same: onto CP1, CP2, back to CP1, back to a stock mode | open | 8000 ms | 0, 5400, **−3, 2**, 0, 0: CP1's WB was written (mode 9's shifts), the stock modes' put back (Auto) |
| `omkit-caddrawt-draw` (CREATPRF + CADDRAWT) | open, INFO, right × 2, MENU, right | open × 5 (the visit's keys restart the timer) | 8000 ms | — ; the renderer's block after each step: the module's mode (9) with its buffer, the two buffers in turn, the strip's handler run again at every step; after MENU no buffer, the mode ended, the strip moves as stock |

The key numbers of patch 0004 were traced on stock at the screen's action (`0x60ed5c18`); Ghidra finds no branch into
its five displaced bytes, only the state table's pointer at `0x61234410`. OM-Emu's core task does no module work after
"ready" (its log ends there), so a module's deferred work (CADCOLOR's hue and lightness of a look, its store) is not
seen in the emulator; the cell writes are, since they happen in the GUI task during the press.

The driver's place check also accepts all nine places of the real stock image, and its write changes exactly the 18
bytes the legacy `pm_timeout_0..8` entries change (static).

### What OM-Emu does not show

OM-Emu does not run `FastEndCb` (the hook body is called the way its trampoline would), has no caches, no second or
third CPU and no DbgSup: the Color Creator renderer (CPU 1) does not run, so a module's drawing (0008) is checked up to
the published buffer and the GUI's redraw, not as pixels. OMKit's optics layer is off in the cards (`[optics] layer = off`) because OM-Emu does not
model its worker task. `pm_timer.mjs` (PRE) sets the section word OMKit's loader waits for, and puts back the eight
stock bytes at `0x608442e6` that `sess.mjs --loader` stubs (OMKit's core checks them). Not a camera result.
