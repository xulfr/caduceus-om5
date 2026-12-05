/* Caduceus for OM-5 Mark II (E148 1.1): the WB Compensation row in Picture Mode (OM-3 parity, roadmap phase 4 step 3).
 * NOT tested on a camera; exercised in OM-Emu only.
 *
 * The row is OM's tone editor (item 5375) a fourth time, last in the Color Profile list (hsl.s cp_rows, WB_ROW), with
 * OM's own "WB+-" icon (hsl.s col_icon); its tone page stays hidden (wb_page). OK or a dial on it goes to OM's WB grid
 * editor, state 0x408 (SS_MENU_LV/ID_ST_MENU_FUNC_DIRECT_WB_REV), which edits the shift of the current WB mode
 * (its enter action 0x60ed2a9e maps 1578 through 0x6123536c to the shift's item), so each Color Profile keeps its own
 * A-B / G-M through wb.s. MENU there comes back to Picture Mode (OM's action returns 0x0417, the WB screen it is
 * normally opened from). research/OM5II-WB-COMP-ROW-2026-11-28.md. */
WB_ROW = 9                      /* hsl.s */
S_PM = 0x18                     /* the state machine's state byte (machine +1): 0x418 Picture Mode */
S_REV = 0x08                    /* 0x408 the WB grid editor */
TO_REV = 0x0408                 /* an action's result: flag 4 << 8 | state */
FROM_REV = 0x0417               /* OM's grid editor going back to the WB screen */
TO_PM = 0x0418
ST_WBPM = 18                    /* P+18 (heap; free between CB_STATE 17 and CB_TAB 20): 1 while the grid editor runs
                                 * from Picture Mode. Not in the block: state stays out of loaded program memory */
ST_WBRET = 19                   /* P+19 (dev12): 1 from MENU in that grid editor until Picture Mode has laid its
                                 * column out again: hsl.s row_match then focuses the WB row, not the remembered one */
EV_HOLD = 0xf802                /* OK held (OM's Reset OK Hold) */
EV_MAIN = 0x9032                /* the main dial: the caller's a1 -1 a step up, 1 a step down (OM-Emu trace, dev14) */

.section .text,"ax"

/* d0 = 1 when Picture Mode shows a Color Profile (1..3) and its focused row is the WB row, else 0. Preserves d2, d3,
 * a2, a3 (as rgb_ui.s rgb_row: the panel's row list object at +4440, method +4 = the focused list index).
 * call wb_on_row,[],4 */
.global wb_on_row
wb_on_row:
 mov 111,d0
 call stock_get,[],4
 add -54,d0
 cmp 3,d0
 bcc wr_no
 mov (scr_obj),a0
 cmp 0,a0
 beq wr_no
 mov (4,a0),a0
 cmp 0,a0
 beq wr_no
 mov (4440,a0),a0
 cmp 0,a0
 beq wr_no
 mov (a0),a1
 mov (4,a1),a1
 calls (a1)
 exthu d0
 cmp WB_ROW,d0
 bne wr_no
 mov 1,d0
 ret [],4
wr_no:
 clr d0
 ret [],4

/* hsl.s pages_hook, armed (entry +68), by jmp in its frame (d2 = the screen's data struct, a3 = the controller): the
 * pages as before (pages_go), the WB row's included (2026-11-29; before, its page was hidden with pages_off). */
.global wb_page
wb_page:
 call st_ptr,[],8                /* the column is laid out: row_match has used the WB return (dev12) */
 cmp 0,a0
 beq wp_gpu
 clr d0
 movbu d0,(ST_WBRET,a0)
wp_gpu:
 call gpu_pages,[d2,d3,a2,a3],24 /* GPU probe: Color Creator's own page (labels) hidden (gpu.s) */
 jmp pages_go                    /* the WB row too: OM's tone view, its labels hidden (wbprev.s wb_labels), the
                                 * shift's preview in place of the curve (wb_preview) */

/* hsl.s act_pm / act_rev (entry +64), by jmp in their frame [d2,d3,a2,a3],28: d0 = d2 the event, d1 = d3, a0 the
 * state machine, a2 OM's action, a3 the caller's a1. Returns the action's result in d0. */
.global wb_act
wb_act:
 mov a0,(4,sp)
 call st_ptr,[],8                /* P (the flag lives on the heap, not in the loaded block) */
 cmp 0,a0
 beq wa_stock
 mov a0,(8,sp)
 mov (4,sp),a0
 movbu (1,a0),d0
 cmp S_PM,d0
 bne wa_stock
 mov (8,sp),d0
 mov d2,d1
 add -16,sp
 mov a3,(12,sp)
 call _cam_event,[],0
 add 16,sp
 cmp 0,d0
 beq wa_normal
 cmp 1,d0
 beq wa_none
 cmp 2,d0
 beq wa_shelf_draw
 add -16,d0
 call fl_select,[d2,d3,a2,a3],44
 bra wa_shelf_activity
wa_shelf_draw:
 call fl_repaint,[],4
wa_shelf_activity:
 call ui_film_activity,[d2,d3,a2,a3],24
 bra wa_none
wa_normal:
 mov (8,sp),a0
 clr d0                          /* Picture Mode runs: no grid editor of ours is open */
 movbu d0,(ST_WBPM,a0)
 cmp EV_HOLD,d2                  /* dev12: OK held on the Picture Mode row of a Color Profile resets the whole */
 bne wa_row                      /* profile (pmext.s cp_reset, OM's own cells included) */
 call pm_rows,[],4
 cmp 10,d0
 bne wa_row
 cmp 0,d1
 bne wa_hrow
 call rgb_prof,[],4
 cmp 3,d0
 bcc wa_row
 call cp_reset,[d2,d3,a2,a3],40
 mov TO_PM,d0                    /* Picture Mode again: OM lays the column and pages out with the new values */
 ret [d2,d3,a2,a3],28
wa_hrow:                         /* dev14: OK held on Shading, Sharpness or Contrast (OM has no reset there): OM's */
 mov d1,d0                       /* own dial turned to the look's value, or 0 (pmext.s row_delta), so the slider */
 call row_delta,[d2,d3,a2,a3],24 /* and its text follow; then the hold goes on to OM, as before */
 cmp 0,d0
 beq wa_stock
 mov (4,sp),a0
 mov a2,a1
 call wa_dial,[d2,d3,a2,a3],28
 bra wa_stock
wa_row:
 call wb_on_row,[],4
 cmp 0,d0
 beq wa_stock
 mov wb_open,a1                  /* the events that open the grid editor */
wa_open:
 movhu (a1),d0
 cmp 0,d0
 beq wa_eats
 cmp d2,d0
 beq wa_rev
 add 2,a1
 bra wa_open
wa_eats:
 mov wb_eat,a1                   /* the tone editor's own keys: nothing to edit on this row */
wa_eat:
 movhu (a1),d0
 cmp 0,d0
 beq wa_stock
 cmp d2,d0
 beq wa_none
 add 2,a1
 bra wa_eat
wa_none:
 clr d0
 ret [d2,d3,a2,a3],28
wa_rev:
 mov (8,sp),a0
 mov 1,d0
 movbu d0,(ST_WBPM,a0)
 mov TO_REV,d0
 ret [d2,d3,a2,a3],28
wa_stock:
 mov (4,sp),a0
 mov d2,d0
 mov d3,d1
 mov a3,a1
 calls (a2)
 exthu d0
 call st_ptr,[],8                /* again: OM's action may have used the slots; preserves d0 */
 cmp 0,a0
 beq wa_out
 cmp 0,d0
 beq wa_out
 mov d0,(4,sp)
 mov a0,d0
 add -12,sp
 call _cam_leave,[],0
 add 12,sp
 mov (4,sp),d0
 call st_ptr,[],8
 movbu (ST_WBPM,a0),d1           /* the grid editor opened from Picture Mode goes back there */
 cmp 0,d1
 beq wa_out
 cmp 0,d0
 beq wa_out
 clr d1
 movbu d1,(ST_WBPM,a0)
 cmp FROM_REV,d0
 bne wa_out
 mov 1,d1                        /* back on the WB row (hsl.s row_match, dev12) */
 movbu d1,(ST_WBRET,a0)
 mov TO_PM,d0
wa_out:
 ret [d2,d3,a2,a3],28

.balign 2
/* d0 = steps (+ up), a0 = the state machine, a1 = OM's Picture Mode action: the main dial turned that many steps
 * through OM's action. call wa_dial,[d2,d3,a2,a3],28 */
wa_dial:
 mov a0,(4,sp)
 mov a1,a2
 mov d0,d2
wd_loop:
 cmp 0,d2
 beq wd_out
 blt wd_down
 add -1,d2
 mov -1,a1
 bra wd_turn
wd_down:
 inc d2
 mov 1,a1
wd_turn:
 mov (4,sp),a0
 mov EV_MAIN,d0
 clr d1
 calls (a2)
 bra wd_loop
wd_out:
 ret [d2,d3,a2,a3],28

.balign 2
wb_open:                        /* as OM's WB screen (0x60ed5a15): OK pressed, the main and sub dials */
 .hword 0x900c, 0x9032, 0x9031, 0
wb_eat:                         /* the tone editor's own: INFO, Delete; OK held / released (once OK pressed opened the grid they do not come here) */
 .hword 0x9014, 0x9015, 0x9016, 0xf802, 0x900d, 0
