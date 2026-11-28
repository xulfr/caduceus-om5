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

## Next

1. Ghidra (tools/ghidra/README.md): the WB screen's panel class and row list (start from the state `0x417` handler or
   from writers of 1580..1605), and the "WB±" row's item and editor factory.
2. Try listing that item in `cp_rows` (as 5374 twice), then whether OK can enter `0x408` from Picture Mode.
3. Rows room: the row record table holds 17 entries; the 16-slot row-widget table's free slots are 4, 6, 8
   ([rows note](OM5II-PICTURE-MODE-ROWS-2026-11-19.md)).
