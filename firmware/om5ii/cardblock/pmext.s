/* Caduceus for OM-5 Mark II (E148 1.1), v0.3.0-dev12: three entries behind short flashed stubs, and the whole
 * profile's reset from the Picture Mode row. NOT tested on a camera; exercised in OM-Emu only.
 *
 * axis_text_b   the colour page's title ("Saturation" .. "Balance") and its "H/S/L" hint, moved from hsl.s
 *               paint_axis (section 7) unchanged to make room there.
 * col_paint_b   after OM's paint of the left column (hsl.s col_paint, the column's paint method): the "*" marks
 *               (stars.s cp_stars) on every repaint, the rows OM paints included.
 * def_more_b    after films.s def_hook (the default OM's checks and resets use): dev14, the current WB mode's shift
 *               defaults to the look's (OM's WB grid editor resets to it); on the Picture Mode row of a
 *               Color Profile, the Tone Highlights cell (976 + 3p) reads as changed when any row OM's own list does
 *               not cover is changed, so OM shows its "Reset OK Hold" there; cp_reset (from wbrow.s wb_act, Hold OK
 *               on that row) puts every row back first. */
.section .text,"ax"
ST_NOAL = 9                     /* P+9 (dev14, stars.s): no RGB / Mix alias while set */
ST_TM = 1178                    /* hsl.s: the tone page's Black / White state */
GUI_CALLER = 0x61e4b270         /* the GUI caller's word: its bytes 0, 1 are the state (OM-Emu ports.mjs E148) */
TONE_HI = 976                   /* + 3p: Highlights (Mid 977, Shadows 978) */

/* calls: d0 = x of the title's box, d3 = the axis (0 Saturation, 1 Hue, 2 Lightness, 3..6 Split toning), a2 = the
 * paint context. As hsl.s paint_axis drew them up to dev11. */
.global axis_text_b
axis_text_b:
 movm [d2,d3,a2,a3],(sp)
 add -8,sp
 mov text_saturation,a1
 mov d3,d2
at_skip:
 cmp 0,d2
 beq at_name
at_skip_ch:
 movhu (a1),d1
 add 2,a1
 cmp 0,d1
 bne at_skip_ch
 add -1,d2
 bra at_skip
at_name:
 mov 16,d1
 mov 199,d2
 call tx_draw,[d2,d3,a2,a3],44
 cmp 3,d3                        /* Split toning: IMG_SPLIT_HINT is the whole hint */
 bcc at_out
 mov text_hsl,a1                 /* the hint: "H/S/L" [INFO] */
 mov 290,d0
 mov 426,d1
 mov 68,d2
 call tx_draw,[d2,d3,a2,a3],44
at_out:
 ret [d2,d3,a2,a3],24

/* calls: a0 = OM's paint record of the column (+8 the paint context, screen coordinates). Picture Mode on a Color Profile only (cp_stars checks the profile and
 * finds the panel's row list); OM's column is the only user of this method with ten rows and setting 111 at 54..56
 * that this was seen with (OM-Emu), so the row count is checked too. */
.global col_paint_b
col_paint_b:
 movm [d2,d3,a2,a3],(sp)
 add -8,sp
 cmp 0,a0                        /* a0 = OM's paint record (as hsl.s paint_axis's a1): +4 its kind, +8 the context */
 beq cpb_out
 mov (8,a0),a2
 cmp 0,a2
 beq cpb_out
 call pm_rows,[],4
 cmp 10,d0
 bne cpb_out
 call cp_stars,[d2,d3,a2,a3],48
cpb_out:
 ret [d2,d3,a2,a3],24

/* d0 = the row count of the Picture Mode panel's list (0 without a panel or off Picture Mode), d1 = its focused index.
 * call pm_rows,[],4 */
.global pm_rows
pm_rows:
 clr d0
 clr d1
 mov (GUI_CALLER),a0             /* the GUI state (OM-Emu's lab.state(), E148): 0x0418 Picture Mode only, so the */
 cmp 0,a0                        /* panel pointer is never read on another screen */
 beq pr_out
 movbu (a0),d1
 cmp 4,d1
 bne pr_no
 movbu (1,a0),d1
 cmp 0x18,d1
 bne pr_no
 clr d1
 mov (scr_obj),a0
 cmp 0,a0
 beq pr_out
 mov (4,a0),a0
 cmp 0,a0
 beq pr_out
 mov (4440,a0),a0
 cmp 0,a0
 beq pr_out
 movm [d2,a2],(sp)               /* the list's methods: +8 the count, +4 the focused index */
 add -8,sp
 mov a0,a2
 mov (a0),a1
 mov (4,a1),a1
 calls (a1)
 exthu d0
 mov d0,d2
 mov a2,a0
 mov (a0),a1
 mov (8,a1),a1
 calls (a1)
 exthu d0
 mov d2,d1
 add 8,sp
 movm (sp),[d2,a2]
pr_out:
 ret [],4
pr_no:
 clr d1
 ret [],4

/* calls: d0 = setting id, a0 = where def_hook wrote its default (0: none). See the head of this file.
 * Frame: (4,sp) id, (8,sp) out, (12,sp) P, (16,sp) the saved ST_TM. */
.global def_more_b
def_more_b:
 movm [d2,d3,a2,a3],(sp)
 add -20,sp
 mov d0,(4,sp)
 mov a0,(8,sp)
 cmp 0,a0
 beq dm_out
 call rgb_prof,[],4
 cmp 3,d0
 bcc dm_out
 mov d0,d3                       /* p */
 /* dev14: the current WB mode's A-B / G-M (1580 + k, 1593 + k) default to the look's shift (stars.s wb_look, 0 / 0
  * without a look or a shift), so OM's grid editor's Hold OK puts the look's shift back and its "Reset OK Hold"
  * shows only when the shift differs from the look's, as on the other rows (films.s def_hook). */
 mov (4,sp),d2
 add -1580,d2
 cmp 26,d2
 bcc dm_tone
 call wb_k,[d3],8
 cmp 13,d0
 bcc dm_out
 cmp d0,d2
 beq dm_wb
 add 13,d0
 cmp d0,d2
 bne dm_out
dm_wb:
 mov d3,d0
 call wb_look,[d2,d3,a2],24
 cmp 13,d2
 bcs dm_wb_put
 mov d1,d0                       /* G-M */
dm_wb_put:
 mov (8,sp),a0
 mov d0,(a0)
 bra dm_out
dm_tone:
 mov d3,d0
 mov d0,d1
 add d0,d0
 add d1,d0
 add TONE_HI,d0
 mov (4,sp),d1
 cmp d0,d1
 bne dm_out
 call pm_rows,[],4
 cmp 10,d0
 bne dm_out
 cmp 0,d1                        /* the Picture Mode row */
 bne dm_out
 call st_ptr,[],8
 cmp 0,a0
 beq dm_out
 mov a0,(12,sp)
 movbu (ST_TM,a0),d0
 mov d0,(16,sp)
 clr d0
 movbu d0,(ST_TM,a0)
 mov 1,d0                        /* dev14: no RGB / Mix alias of the tone ids while the defaults are read */
 movbu d0,(ST_NOAL,a0)
 mov 1,d2
dm_row:
 mov d2,d0
 mov d3,d1
 call row_changed,[d2,d3,a2,a3],28
 cmp 0,d0
 bne dm_yes
 inc d2
 cmp 10,d2
 bcs dm_row
 bra dm_put
dm_yes:
 mov (4,sp),d0
 call stock_get,[],4
 xor 1,d0
 mov (8,sp),a0
 mov d0,(a0)
dm_put:
 mov (12,sp),a0
 mov (16,sp),d0
 movbu d0,(ST_TM,a0)
 clr d0
 movbu d0,(ST_NOAL,a0)
dm_out:
 clr d0
 ret [d2,d3,a2,a3],36

/* The whole Color Profile p back to its look (films.s fl_preset), or to 0 without one: the wheel's 12 colours
 * (saturation, hue, lightness), Split toning (the three tints, Tone Balance), the tone curve (Hi / Mid / Sh, Black,
 * White), the RGB curves, Color Mix, Shading, Sharpness, Contrast, and the current WB mode's shift (the look's,
 * stars.s wb_look). Then the profile's mix matrix. d0 = p (0..2). Frame: (4,sp) p, (8,sp) P, (12,sp) the saved
 * ST_TM, (16,sp) loop. call cp_reset,[d2,d3,a2,a3],40 */
.global cp_reset
cp_reset:
 mov d0,(4,sp)
 call st_ptr,[],8
 cmp 0,a0
 beq cr_out
 mov a0,(8,sp)
 movbu (ST_TM,a0),d0
 mov d0,(12,sp)
 clr d0
 movbu d0,(ST_TM,a0)
 mov 1,d0                        /* dev14: no RGB / Mix alias of the tone ids while the defaults are read */
 movbu d0,(ST_NOAL,a0)
 /* the wheel: 928 + 12p + k */
 mov (4,sp),d2
 mov 12,d0
 mul d0,d2
 add 928,d2
 mov 12,d3
cr_wheel:
 mov d3,(16,sp)
 mov d2,d0
 clr d1
 call cr_look,[d2,d3],16
 mov d0,d1
 mov d2,d0
 call cr_put,[d2,d3,a2,a3],20
 mov d2,d0
 mov 1,d1
 call cr_look,[d2,d3],16
 mov d0,d3                       /* hue */
 mov d2,d0
 mov 2,d1
 call cr_look,[d2,d3],16
 and 15,d0                       /* the packed cell, as hsl.s ui_write: lightness << 4 | hue, its complement, tag */
 asl 4,d0
 and 15,d3
 or d3,d0
 mov d0,d1
 xor 255,d1
 asl 8,d1
 or d1,d0
 or 0x48310000,d0
 mov d0,a0
 mov d2,d0
 mov 1,d1
 call active_write,[d2],8
 inc d2
 mov (16,sp),d3
 add -1,d3
 bne cr_wheel
 /* the rows with one value each, their look's or 0: Hi / Mid / Sh, Shading, Sharpness, Contrast */
 mov cr_looks,a3
cr_one:
 movhu (a3),d2
 cmp 0,d2
 beq cr_zeros
 movbu (2,a3),d0
 mov (4,sp),d1
 mul d1,d0
 add d0,d2
 mov d2,d0
 clr d1
 call cr_look,[d2,d3],16
 mov d0,d1
 mov d2,d0
 call cr_put,[d2,d3,a2,a3],20
 add 4,a3
 bra cr_one
 /* the rows no look holds: 0 (tints off, Balance, Black / White, RGB flat, no mix) */
cr_zeros:
 mov (4,sp),d0
 add d0,d0
 mov d0,(16,sp)                  /* 2p: the halfword tables' index */
 mov tint_ids,a3
 add d0,a3
 movhu (a3),d0                   /* tint_ids: zone z of profile p at 3z + p */
 call cr_zero,[d2,d3,a2,a3],20
 movhu (6,a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 movhu (12,a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 mov bw_ids,a3
 mov (16,sp),d0
 add d0,a3
 movhu (a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 movhu (6,a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 mov mix_ids,a3
 mov (16,sp),d0
 add d0,a3
 movhu (a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 mov (4,sp),d0                   /* Balance 907 + 4p */
 asl2 d0
 add 907,d0
 call cr_zero,[d2,d3,a2,a3],20
 mov (4,sp),d0                   /* RGB: rgb_ids[3p + c] */
 mov d0,d1
 add d0,d0
 add d1,d0
 add d0,d0
 mov rgb_ids,a3
 add d0,a3
 movhu (a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 movhu (2,a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 movhu (4,a3),d0
 call cr_zero,[d2,d3,a2,a3],20
 /* WB: the current mode's shift to the look's (0 / 0 without one) */
 mov 1578,d0
 call stock_get,[],4
 clr d3
 mov wp_modes,a0
cr_wbm:
 movbu (a0),d1
 cmp d1,d0
 beq cr_wbk
 inc a0
 inc d3
 cmp 13,d3
 bcs cr_wbm
 bra cr_wb_done
cr_wbk:
 mov (4,sp),d0
 call wb_look,[d2,d3,a2],24
 mov d1,(16,sp)                  /* G-M */
 mov d0,d1                       /* A-B */
 mov d3,d0
 add 1580,d0
 call cr_put,[d2,d3,a2,a3],20
 mov (16,sp),d1
 mov d3,d0
 add 1593,d0
 call cr_put,[d2,d3,a2,a3],20
cr_wb_done:
 mov (8,sp),a3
 mov (12,sp),d0
 movbu d0,(ST_TM,a3)
 clr d0
 movbu d0,(ST_NOAL,a3)
 mov (4,sp),d3                   /* the profile's mix matrix (as rgb_ui.s after a mix write) */
 call mix_refresh_b,[d2,d3,a2,a3],48
cr_out:
 ret [d2,d3,a2,a3],40

/* dev14: d0 = the focused Picture Mode row (6 Shading, 7 Sharpness, 8 Contrast: cr_looks 3..5) -> d0 = the steps from
 * the current Color Profile's value to its look's (or to 0 without a look); 0 on any other row or mode. Reads only:
 * wbrow.s wb_act turns OM's dial that far on OK held (OM's own firmware has no reset on these slider rows).
 * call row_delta,[d2,d3,a2,a3],24 */
.global row_delta
row_delta:
 add -6,d0
 cmp 3,d0
 bcc rd_no
 mov d0,d2
 call rgb_prof,[],4
 cmp 3,d0
 bcc rd_no
 mov d0,d3                       /* p */
 mov cr_looks,a0
 add 12,a0
 asl2 d2
 add d2,a0
 movhu (a0),d2
 movbu (2,a0),d0
 mul d3,d0
 add d0,d2                       /* the row's id for profile p */
 mov d2,d0
 clr d1
 call cr_look,[d2,d3],16
 mov d0,d3
 mov d2,d0
 call stock_get,[],4
 extb d0
 sub d0,d3
 mov d3,d0
 ret [d2,d3,a2,a3],24
rd_no:
 clr d0
 ret [d2,d3,a2,a3],24

/* d0 = id, d1 = axis -> d0 = the look's value (fl_preset), or 0. call cr_look,[d2,d3],16 */
cr_look:
 call fl_preset,[d2,d3,a2,a3],20
 cmp 0,d1
 bne cl_have
 clr d0
cl_have:
 extb d0
 ret [d2,d3],16
/* d0 = id: write 0. d0 = id, d1 = value: write it (OM's UI writer, as hsl.s arm_fix). call cr_put,[d2,d3,a2,a3],20 */
cr_zero:
 clr d1
cr_put:
 mov 1,a0
 call stock_ui_write,[d2,d3,a2,a3],20
 ret [d2,d3,a2,a3],20

.balign 2
cr_looks:                        /* first id, step per profile */
 .hword 976
 .byte 3,0
 .hword 977
 .byte 3,0
 .hword 978
 .byte 3,0
 .hword 912
 .byte 1,0
 .hword 904
 .byte 1,0
 .hword 908
 .byte 1,0
 .hword 0
text_hsl:
 .short 'H','/','S','/','L',0
text_saturation:
 .short 'S','a','t','u','r','a','t','i','o','n',0
 .short 'H','u','e',0
 .short 'L','i','g','h','t','n','e','s','s',0
 .short 'S','h','a','d','o','w',' ','T','i','n','t',0
 .short 'M','i','d','t','o','n','e',' ','T','i','n','t',0
 .short 'H','i','g','h','l','i','g','h','t',' ','T','i','n','t',0
 .short 'B','a','l','a','n','c','e',0
