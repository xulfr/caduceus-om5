# WB Compensation row: first look (2026-11-28, OM-Emu only)

**Observation in OM-Emu (`bdb3347`, strict build `42f50dc`); nothing camera-tested.** Roadmap phase 4 step 3.

## What OM has

- SCP → WB cell → OK opens `0x417 SS_MENU_LV/ID_ST_DIRECT_WB`: the same layout as Picture Mode (mode strip at the
  bottom, a row column on the left). Its rows: the WB mode, Keep Warm Color (on Auto), and **"WB±"**.
- Focusing "WB±" draws OM's A-B / G-M grid in the panel (B / A, G / M boxes, the shift point). A dial turn or a cross
  key then opens `0x408 SS_MENU_LV/ID_ST_MENU_FUNC_DIRECT_WB_REV`, the full grid editor ("Reset OK Hold", MENU back,
  OK). Down moved the point toward G there.
- Settings behind it (already per profile in `wb.s`): 1578 WB mode, 1632 Kelvin, 1580..1605 the shift per WB mode.

## Picture Mode's row lists (static, stock)

The column builder picks a list by picture-mode class (`0x60e37643..`: table `0x6119cee0`, `{key, handler}` x 32;
`(16,sp)+92` gets the count). Lists (u32 item ids):

| List | Count | Items |
|---|---|---|
| `0x6119a010` | 9 | 111, 7, 8, 59, 105, 306, 111, 7, 8 (the list is read only up to the count) |
| `0x6119a028` | 5 | 111, 7, 8, 59, 105 |
| `0x6119a03c` | 9 | 111, 7, 8, 130, 131, 105, 111, 211, 7 |
| `0x6119a0b4` | 4 | 111, 867, 130, 131 |
| `0x6119a0c4` | 3 | 111, 662, 867 |
| `0x6119a0d0` | 8 | 111, 5373, 5375, 5376, 7, 8, 5377, 131 (Monochrome) |
| `0x604ef0d0` (ours, `cp_rows`) | 9 | Color Profile rows |

None of them holds a WB item: the "WB±" row's item id belongs to the WB screen's own list, not yet found (SCP item
lists at `0x61199dbc..` hold 1578 for the SCP cell, with 111, 3265, 269, 10, 696 …). `(scr_obj)->+4` is the Picture
Mode panel only; on the WB screen it reads 0.

## Step 1: the row and the grid from Picture Mode (2026-11-28, OM-Emu only)

**Observation in OM-Emu (`bdb3347`), strict build; nothing camera-tested.** Static work with objdump and Ghidra
(full analysis rebuilt in this container).

### How OM's WB screen is built (observation)

- **No "WB±" item exists.** State `0x417`'s panel (vtable `0x611b84d0`, 4744 bytes, made at `0x60e4b4f5`) is not a
  Picture Mode column: its rows come from a list-model object at panel+4724 (kind per row: 0 WB mode, 1 Keep Warm
  Color, 3 the shift, …; column builder `0x60e4b834`). So there is no item id to list in `cp_rows`; the row record table
  (`0x611b50f8`, 17 entries) has none for WB either.
- **States are a table-driven machine.** `0x60d53793` runs the current state's action by `calls` at `0x60d5381a`
  (d0 the event, a0 the machine `0x6234f838`, byte +1 = the state) and goes to the state the action returns
  (`flag << 8 | state`, 0 = stay), then the leave / enter actions. Action slots (Ghidra: one reference each):
  `0x61234410` → `0x60ed5c18` (Picture Mode `0x418`), `0x6123440c` → `0x60ed59d7` (WB screen `0x417`),
  `0x61234370` → `0x60ed2557` (grid editor `0x408`); enter actions `0x61235168` (PM), `0x61235164` (`0x417`),
  `0x61235128` → `0x60ed2a9e` (`0x408`).
- **`0x417` opens the grid** when its screen object consumes 0x900c (OK pressed), 0x9032 / 0x9031 (main / sub dial)
  or 0xf83c (`0x60ed5a15`), returning `0x0408`. **`0x408`'s enter action is self-contained**: it reads 1578 (the WB
  mode) and maps it through `0x6123536c` (13 × `{mode, item, item'}`: Auto → 1580 / 1606, …) to the item its type-18
  screen object edits, so it does not depend on the WB screen having been open. **`0x408`'s MENU returns `0x0417`**
  (constants at `0x60ed297f` / `0x60ed29e9`), OK `0x0104` (→ shooting screen `0x108`).
- The grid writes the shift live on each step: A-B at `1580 + mode`, G-M at `1593 + mode` (read through
  `0x602d000d`; B1 → 1580 = −1). `sess.mjs --cells` (raw part-1 reader) read 0 for these; use the getter.
- Key events seen by Picture Mode's action: OK 0x900c / 0x900d (held: 0xf802 between), INFO 0x9014 / 0x9015,
  Delete 0x9016, left 0x9008 / 0x9009, right 0x900a / 0x900b (they step the picture mode), up 0x9004 / 0x9005,
  down 0x9006 / 0x9007, dials 0x9032 (main) / 0x9031 (sub).
- OM's "WB±" row icon is image **`0x3109`** (`tools/dev/imgwatch.mjs` on the WB screen, then tried in the column);
  `0x2e19` is "Set", `0x2ad5` an empty frame.

### What was built

- `cp_rows` gains a tenth row, **5375 a fourth time at index 9** (`WB_ROW`), last, so no other row moves; `col_icon`
  gives it `0x3109`. `row_match` already skips 5375 past index 3, so Picture Mode does not reopen on it.
- `act_pm` / `act_rev` (`.ext6`) take the two action slots and hand over to the card block's `wb_act` (+64), entered
  by `jmp` in their frame `[d2,d3,a2,a3],28` with a2 = OM's action, a3 = the caller's a1. Without the block (not armed,
  OK held at switch-on) OM's action runs. A card-block body behind a section-6 stub is pre-arm safe.
- `wb_act` (`cardblock/wbrow.s`): in Picture Mode, on the WB row of Color Profile 1..3 (focused list index through the
  panel's row list, +4440 method +4), 0x900c / 0x9032 / 0x9031 return `0x0408` (as `0x417`); 0x9014, 0x9015, 0x9016,
  0xf802, 0x900d are swallowed (they would reach the tone editor the row is made of). In `0x408` opened that way, OM's
  `0x0417` becomes `0x0418`; any other move clears the flag (a byte in the block).
- `wb_page` (+68, from `pages_hook`): on the WB row OM's tone page stays hidden; the panel is empty.
- Room: `pages_armed` / `pages_off` became loops (same calls, same order); `.ext6` 7 bytes left, `.ext5` 8, `.ext2c` 0.
- Per profile: `wb.s` saves and recalls 1578 / 1632 / the shift at each Color Profile change; a profile without a
  record inherits the current WB (documented `wb.s` rule). With Color Profile 2 visited first, CP1's shift set from
  the row reads 0 / 0 on CP2 and −1 / 2 back on CP1.

### Negative result

Moving all of Picture Mode's armed page code (`pages_armed` … `centre1`) into the block (22e996b, reverted in 456fe16)
broke `run_wheel_keys` (9 cases): those sessions have no `CADUCEUS.BIN`, and armed without the block the stub left the
pages hidden and `pg_rows` unrun. Behaviour without the block must not depend on the block.

- OK held on the row: the press opens the grid and the hold does not reach it, so the shift is kept. OM's own grid
  (Super Control Panel route) resets on a hold ("Reset OK Hold"), and does so here once open.

### Tests

`tests/run_wb_row.py` 11/11 at `0efbf9c`: the icon, OK / dial open the grid, MENU back, the grid's OK, per profile (both
ways), INFO / Delete inert, OK held, OM's own route still back to `0x417`, no block → no grid. Baseline runners at
`9f2e101`/`eeb0646`: sharpness, rgb_row, colour_mix, page_graphics, wheel_keys, bw_tint, profile_rows, look_defaults,
tone_icons, profile_icons, mono_filter, boot_arm, run_emulator --stock all pass.

### Known

- After MENU, Picture Mode opens on the row OM remembers (the mode row when the profile was picked there), not on the
  WB row.
- No grid preview on the row itself (OM's WB screen draws the grid when its row is focused); the panel is blank.
  (Superseded 2026-11-29: a preview below.)
- The flag lives in the block's RAM: a leave from `0x408` that bypasses its action (none seen) would leave it set until
  Picture Mode runs again.

## 2026-11-29: the row's page shows the shift (emulator only)

- `wb_page` now shows OM's tone view on the WB row too (`pages_go`); `wb_labels` (`cardblock/wbprev.s`, from
  `rgb_lbl_b` on the row) hides its 16 labels with OM's `set_visible`; OM's own label update sets them again on the
  other rows (OM-Emu: Mix "Str / Hue" and the tone row's five values come back on the way up).
- `gfx_tone` on the row draws `wb_preview` in place of the curve: a 192 × 192 box with OM's axes (G up, M down, B
  left, A right; edges in the wheel's green, magenta, blue and amber), a grey centre cross with a tick per step
  (12 px), a white 11 × 11 mark at the shift and the shift as OM's WB screen writes it ("B1 G2"; "0" for an axis
  without a shift) in the top line. OM's grid editor showed "B1.G2" for A-B −1, G-M +2 with its mark one step left
  and two up, which the preview matches.
- The shift is the current WB mode's: 1580 + k / 1593 + k, k the mode's (1578) place in `wb_modes`.
- `tests/run_wb_row.py` `preview` checks the mark's place after an edit.

## Next

1. A "*" on the row when its shift is not the look's (the look's WB is in record bytes 36..38, not in `fl_preset`).
2. Camera check: the row, OK into the grid, MENU back, per-profile shift in pictures.
