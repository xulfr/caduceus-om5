/* Caduceus for OM-5 Mark II (E148 1.1): "*" changed marks in Picture Mode's left column (OM-3 parity roadmap,
 * phase 2.4). NOT tested on a camera; exercised in OM-Emu only.
 *
 * As the OM-3's stock "COLOR*": a "*" at the top right of each shown row of a Color Profile whose values differ from
 * the slot's look (films.s fl_preset), or from 0 in a slot without a look, and on the mode row when any row does.
 * OM-5 Mark II firmware draws no such mark (research/OM5II-LOOK-DEFAULTS-2026-11-27.md). Drawn in OM's font by
 * the page paints this block owns (the colour wheel / Split toning pages, gfx_wheel; the tone / RGB / Mix pages,
 * gfx_tone), whose context reaches the column. Rows: 0 mode, 1 wheel, 2 Split toning, 3 tone, 4 RGB, 5 Mix,
 * 6 Shading, 7 Sharpness, 8 Contrast, 9 WB (the current WB mode's shift against the look record's, wb_look). */
.section .text,"ax"
ST_NOAL = 9                     /* P+9 (dev14): 1 while the marks read the defaults: rgb_ui.s rgb_alias_b
                                 * leaves the tone ids alone (fl_preset refuses aliased ids) */
ST_TM = 1178                    /* hsl.s: the tone page's Black / White state (fl_preset refuses aliased ids) */
MIX_TAG = 0xc5
SR_X = 50                       /* the "*" box: x, width; y = 60 + 60 x the shown slot */
SR_W = 40
SR_Y0 = 60
SR_DY = 60

/* a2 = a paint context: the marks of the rows the column shows.
 * Frame: (4,sp) P, (8,sp) the profile, (12,sp) the saved ST_TM, (16,sp) first shown row, (20,sp) rows shown,
 * (24,sp) any row changed, (28,sp) slot. call cp_stars,[d2,d3,a2,a3],48 */
.global cp_stars
cp_stars:
 call rgb_prof,[],4
 cmp 3,d0
 bcc cs_out
 mov d0,(8,sp)
 mov (scr_obj),a0                /* the panel's row list: count +8, focused row +4 (OM's column builder) */
 cmp 0,a0
 beq cs_out
 mov (4,a0),a0
 cmp 0,a0
 beq cs_out
 mov (4440,a0),a3
 cmp 0,a3
 beq cs_out
 mov a3,a0
 mov (a0),a1
 mov (8,a1),a1
 calls (a1)
 exthu d0
 mov d0,d2                       /* count */
 mov a3,a0
 mov (a0),a1
 mov (4,a1),a1
 calls (a1)
 exthu d0                        /* focused */
 clr d1                          /* first shown, as OM's column: pages of 5 */
 cmp 5,d2
 ble cs_page
 cmp 5,d0
 bcs cs_first
 mov 5,d1
 add -5,d2
 bra cs_page
cs_first:
 mov 5,d2
cs_page:
 mov d1,(16,sp)
 mov d2,(20,sp)
 call st_ptr,[],8
 cmp 0,a0
 beq cs_out
 mov a0,(4,sp)
 movbu (ST_TM,a0),d0
 mov d0,(12,sp)
 clr d0
 movbu d0,(ST_TM,a0)
 mov 1,d0                        /* dev14: no RGB / Mix alias of the tone ids while the defaults are read */
 movbu d0,(ST_NOAL,a0)
 /* any row 1..9 changed (for the mode row) */
 clr d0
 mov d0,(24,sp)
 mov 1,d3
cs_any:
 mov d3,d0
 mov (8,sp),d1
 call row_changed,[d2,d3,a2,a3],28
 cmp 0,d0
 beq cs_any_next
 mov 1,d0
 mov d0,(24,sp)
 bra cs_draw
cs_any_next:
 inc d3
 cmp 10,d3
 bcs cs_any
cs_draw:
 clr d3
cs_slot:
 mov (20,sp),d0
 cmp d0,d3
 bcc cs_done
 mov d3,(28,sp)
 mov (16,sp),d0
 add d3,d0                       /* the row */
 cmp 0,d0
 bne cs_row
 mov (24,sp),d0
 bra cs_mark
cs_row:
 mov (8,sp),d1
 call row_changed,[d2,d3,a2,a3],28
cs_mark:
 cmp 0,d0
 beq cs_next
 mov (28,sp),d1
 mov SR_DY,d0
 mul d0,d1
 add SR_Y0,d1
 mov (16,sp),d2                  /* the slider rows (6..9) show icon and value higher in the cell: the "*" over */
 mov (28,sp),d0                  /* the value's end */
 add d0,d2
 mov SR_X,d0
 cmp 6,d2
 bcs cs_xy
 add -10,d1
 add 8,d0
cs_xy:
 mov sr_star,a1
 mov SR_W,d2
 call tx_draw,[d2,d3,a2,a3],44
cs_next:
 mov (28,sp),d3
 inc d3
 bra cs_slot
cs_done:
 mov (4,sp),a0
 mov (12,sp),d0
 movbu d0,(ST_TM,a0)
 clr d0
 movbu d0,(ST_NOAL,a0)
cs_out:
 ret [d2,d3,a2,a3],48

/* d0 = row (list index), d1 = profile p -> d0 = 1 when the row's values are not the look's (or 0).
 * Frame: (4,sp) p, (8,sp) row. call row_changed,[d2,d3,a2,a3],28 */
.global row_changed
row_changed:
 mov d1,(4,sp)
 mov d0,(8,sp)
 cmp 1,d0
 beq rc_wheel
 cmp 2,d0
 beq rc_split
 cmp 3,d0
 beq rc_tone
 cmp 4,d0
 beq rc_rgb
 cmp 5,d0
 beq rc_mix
 mov 912,d2                      /* 6 Shading 912 + p, 7 Sharpness 904 + p, 8 Contrast 908 + p */
 cmp 6,d0
 beq rc_one
 mov 904,d2
 cmp 7,d0
 beq rc_one
 cmp 9,d0
 beq rc_wb
 mov 908,d2
 cmp 8,d0
 bne rc_no
rc_one:
 add d1,d2
 mov d2,d0
 clr d1
 call cell_diff,[d2,d3,a2,a3],24
 ret [d2,d3,a2,a3],28
rc_wheel:                        /* 12 colours x saturation, hue, lightness */
 mov 12,d0
 mul d1,d0
 add 928,d0
 mov d0,d2
 mov 12,d3
rcw_loop:
 mov d2,d0
 clr d1
 call cell_diff,[d2,d3,a2,a3],24
 cmp 0,d0
 bne rc_yes
 mov d2,d0
 mov 1,d1
 call cell_diff,[d2,d3,a2,a3],24
 cmp 0,d0
 bne rc_yes
 mov d2,d0
 mov 2,d1
 call cell_diff,[d2,d3,a2,a3],24
 cmp 0,d0
 bne rc_yes
 inc d2
 add -1,d3
 bne rcw_loop
 bra rc_no
rc_split:                        /* Shadows / Highlights on, Tone Balance 907 + 4p */
 mov d1,d0
 add d0,d0
 mov tint_ids,a0
 add d0,a0
 movhu (a0),d0
 call tint_on,[],4
 cmp 0,d0
 bne rc_yes
 mov (4,sp),d0
 add d0,d0
 mov tint_ids+12,a0
 add d0,a0
 movhu (a0),d0
 call tint_on,[],4
 cmp 0,d0
 bne rc_yes
 mov (4,sp),d0
 asl2 d0
 add 907,d0
 call stock_get,[],4
 extb d0
 cmp 0,d0
 bne rc_yes
 bra rc_no
rc_tone:                         /* Hi / Mid / Sh 976..978 + 3p; Black / White (bw_ids) */
 mov d1,d0
 add d0,d0
 add d1,d0
 add 976,d0
 mov d0,d2
 mov 3,d3
rct_loop:
 mov d2,d0
 clr d1
 call cell_diff,[d2,d3,a2,a3],24
 cmp 0,d0
 bne rc_yes
 inc d2
 add -1,d3
 bne rct_loop
 mov (4,sp),d0
 add d0,d0
 mov bw_ids,a0
 add d0,a0
 movhu (a0),d0
 call stock_get,[],4
 extb d0
 cmp 0,d0
 bne rc_yes
 mov (4,sp),d0
 add d0,d0
 mov bw_ids+6,a0
 add d0,a0
 movhu (a0),d0
 call stock_get,[],4
 extb d0
 cmp 0,d0
 bne rc_yes
 bra rc_no
rc_rgb:
 mov d1,d3
 call rgb_any_b,[d2,d3,a2,a3],24
 cmp 0,d0
 bne rc_yes
 bra rc_no
rc_mix:
 mov d1,d0
 add d0,d0
 mov mix_ids,a0
 add d0,a0
 movhu (a0),d0
 call wc_get,[],4
 mov d0,d1
 lsr 24,d1
 cmp MIX_TAG,d1
 bne rc_no
 and 0xffffff,d0
 bne rc_yes
 bra rc_no                       /* dev12: an unchanged mix fell through into the WB check */
rc_wb:                           /* the current WB mode's A-B / G-M against the look's (wb_look) */
 mov d1,d0
 call wb_look,[d2,d3,a2],24
 mov d0,d2                       /* wb_shift keeps d2 / d3 */
 mov d1,d3
 call wb_shift,[d2,d3],16
 cmp d2,d0
 bne rc_yes
 cmp d3,d1
 bne rc_yes
rc_no:
 clr d0
 ret [d2,d3,a2,a3],28
rc_yes:
 mov 1,d0
 ret [d2,d3,a2,a3],28

/* d0 = profile p -> d0 = A-B, d1 = G-M of the look slot p holds (its record bytes 36..38, as films.s fl_delete
 * writes them: 0 / 0 for a look without a shift), or 0 / 0 without a look. The record is found as films.s
 * fl_preset finds it: the slot's tag cell, the index below the bank's count, the stored name still the record's.
 * Reads only. call wb_look,[d2,d3,a2],24 */
FL_STATE = 64                   /* films.s: P + 64 the bank's state (1 loaded), + 65 its count */
FL_N = 65
FL_REC0 = 152 + 32              /* FL_BANK + FL_HDR: the first record; FL_REC bytes each */
FL_REC = 80
FL_TAG = 0x464c
.global wb_look
wb_look:
 mov d0,(4,sp)
 call st_ptr,[],8
 cmp 0,a0
 beq wk_none
 mov a0,a2
 movbu (FL_STATE,a2),d0
 cmp 1,d0
 bne wk_none
 mov (4,sp),d0
 add d0,d0
 mov wk_cells,a0
 add d0,a0
 movhu (a0),d3                   /* the slot's tag cell; its name in the next three */
 mov d3,d0
 mov 1,d1
 call active_read,[d2],8
 mov d0,d1
 lsr 16,d1
 cmp FL_TAG,d1
 bne wk_none
 lsr 8,d0
 and 255,d0
 movbu (FL_N,a2),d1
 cmp d1,d0
 bcc wk_none
 mov FL_REC,d1
 mul d1,d0
 add FL_REC0,d0
 add d0,a2                       /* a2 = the look's record */
 clr d2
wk_name:
 mov d3,d0
 add d2,d0
 inc d0
 mov 1,d1
 call active_read,[d2],8
 mov d2,d1
 asl2 d1
 add 64,d1
 mov (d1,a2),d1
 cmp d1,d0
 bne wk_none
 inc d2
 cmp 3,d2
 bcs wk_name
 movbu (36,a2),d0
 cmp 0,d0
 beq wk_none
 movbu (37,a2),d0
 extb d0
 movbu (38,a2),d1
 extb d1
 ret [d2,d3,a2],24
wk_none:
 clr d0
 clr d1
 ret [d2,d3,a2],24
.balign 2
wk_cells:                        /* films.s fl_cells */
 .hword 916, 924, 972

/* d0 = a tint cell -> d0 = 1 when it applies: colour (low nibble) 0..11 and strength (high nibble) 1..10, as
 * paint_strength reads it (an unset cell reads 0xff). call tint_on,[],4 */
tint_on:
 call stock_get,[],4
 extbu d0
 mov d0,d1
 and 15,d1
 cmp 12,d1
 bcc to_no
 lsr 4,d0
 cmp 0,d0
 beq to_no
 cmp 11,d0
 bcc to_no
 mov 1,d0
 ret [],4
to_no:
 clr d0
 ret [],4

/* d0 = setting id, d1 = axis for a colour cell (0 saturation, 1 hue, 2 lightness) -> d0 = 1 when its value is not
 * the look's (fl_preset) or, without a look, not 0. Hue / Lightness come from the packed cell (as ui_read).
 * call cell_diff,[d2,d3,a2,a3],24 */
cell_diff:
 mov d0,d2
 mov d1,d3
 call fl_preset,[d2,d3,a2,a3],20
 cmp 0,d1
 bne cd_def
 clr d0
cd_def:
 extb d0
 mov d0,a2                       /* the default */
 cmp 0,d3
 bne cd_hl
 mov d2,d0
 call stock_get,[],4
 extb d0
 bra cd_cmp
cd_hl:
 mov d2,d0
 mov 1,d1
 call active_read,[d2],8
 mov d0,d1
 lsr 16,d1
 cmp 0x4831,d1
 bne cd_zero
 mov d0,d1
 lsr 8,d1
 xor d0,d1
 and 255,d1
 cmp 255,d1
 bne cd_zero
 cmp 1,d3
 bne cd_l
 asl 28,d0
 asr 28,d0
 bra cd_cmp
cd_l:
 asl 24,d0
 asr 28,d0
 bra cd_cmp
cd_zero:
 clr d0
cd_cmp:
 mov a2,d1
 cmp d1,d0
 beq cd_same
 mov 1,d0
 ret [d2,d3,a2,a3],24
cd_same:
 clr d0
 ret [d2,d3,a2,a3],24

.balign 2
sr_star:
 .short '*',0
