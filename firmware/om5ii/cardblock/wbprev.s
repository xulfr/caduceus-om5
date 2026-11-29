/* Caduceus for OM-5 Mark II (E148 1.1): the WB Compensation row's page, a preview of the shift (OM-3 parity roadmap,
 * phase 4 step 3 follow-up). NOT tested on a camera; exercised in OM-Emu only.
 *
 * The row is OM's tone editor a fourth time (wbrow.s); its page is OM's tone view with OM's labels hidden (wb_labels)
 * and, in place of the tone curve, a picture of OM's WB grid: G up, M down, B left, A right, a white mark at the
 * current WB mode's shift (A-B 1580 + k, G-M 1593 + k, k the mode's place in wb.s wb_modes) and the shift as OM's WB
 * screen writes it ("B1 G2") in the top line. OK or a dial still opens OM's grid editor to change it. */
.section .text,"ax"
WP_X = 194                      /* the box: the tone curve's 192 x 192 */
WP_Y = 104
WP_C = 96                       /* its centre, from the corner */
WP_STEP = 12                    /* px per step, -7..7 */
WP_WHITE = 13
WP_GREY = 12
TV_LABEL1 = 796                 /* the tone view's labels 1..16: view + 792 + 4k */

/* d0 = the shift of the current WB mode: A-B in d0 (B < 0 < A), G-M in d1 (M < 0 < G), each -7..7.
 * call wb_shift,[d2,d3],16 */
.global wb_shift
wb_shift:
 mov 1578,d0
 call stock_get,[],4
 clr d3
 mov wp_modes,a0
ws_find:
 movbu (a0),d1
 cmp d1,d0
 beq ws_found
 inc a0
 inc d3
 cmp 13,d3
 bcs ws_find
 clr d0
 clr d1
 ret [d2,d3],16
ws_found:
 mov d3,d0
 add 1593,d0
 call stock_get,[],4
 call wp_clamp,[],4
 mov d0,d2
 mov d3,d0
 add 1580,d0
 call stock_get,[],4
 call wp_clamp,[],4
 mov d2,d1
 ret [d2,d3],16
wp_clamp:
 extb d0
 cmp -7,d0
 bge wc_lo
 mov -7,d0
wc_lo:
 cmp 7,d0
 ble wc_hi
 mov 7,d0
wc_hi:
 ret [],4

/* a2 = the view: on the WB row OM's labels are hidden (OM's update sets them again on the other rows).
 * call wb_labels,[d2,d3,a2],16 */
.global wb_labels
wb_labels:
 clr d2
wl_loop:
 mov d2,d0
 asl2 d0
 add TV_LABEL1,d0
 mov (d0,a2),a0
 cmp 0,a0
 beq wl_next
 clr d0
 call set_visible,[d2,d3,a2],16
wl_next:
 inc d2
 cmp 16,d2
 bcs wl_loop
 ret [d2,d3,a2],16

/* a2 = the paint context (gfx_tone, pen saved): the grid, its edges, the mark, the letters and the value.
 * Frame: (4,sp) A-B, (8,sp) G-M, (12..23,sp) the value's text. call wb_preview,[d2,d3,a2,a3],40 */
.global wb_preview
wb_preview:
 call wb_shift,[d2,d3],16
 mov d0,(4,sp)
 mov d1,(8,sp)
 call gpu_alone,[],4             /* GPU.TXT 2 (dev9): the camera's graphics engine draws the grid; the value only */
 cmp 10,d0
 beq wp_value
 /* edges: G green (top), M magenta (bottom), B blue (left), A amber (right), as the axes' colours */
 mov 9,d0
 mov WP_X,d1
 mov WP_Y,d2
 mov 192,d3
 call wp_edge_h,[d2,d3,a2,a3],32
 mov 4,d0
 mov WP_X,d1
 mov WP_Y+189,d2
 mov 192,d3
 call wp_edge_h,[d2,d3,a2,a3],32
 mov 6,d0
 mov WP_X,d1
 mov WP_Y,d2
 call wp_edge_v,[d2,d3,a2,a3],28
 mov 1,d0
 mov WP_X+189,d1
 mov WP_Y,d2
 call wp_edge_v,[d2,d3,a2,a3],28
 /* the centre cross and a tick at every step */
 mov WP_GREY,d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov WP_X+3,d0
 mov WP_Y+WP_C,d1
 mov 186,d2
 mov 1,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov WP_X+WP_C,d0
 mov WP_Y+3,d1
 mov 1,d2
 mov 186,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov -7,d3
wp_tick:
 mov WP_STEP,d0
 mul d3,d0
 add WP_X+WP_C-1,d0
 mov WP_Y+WP_C-2,d1
 mov d3,(12,sp)
 mov 3,d2
 mov 5,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (12,sp),d3
 mov WP_STEP,d1
 mul d3,d1
 add WP_Y+WP_C-1,d1
 mov WP_X+WP_C-2,d0
 mov 5,d2
 mov d3,(12,sp)
 mov 3,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (12,sp),d3
 inc d3
 cmp 8,d3
 blt wp_tick
 /* the mark: a white 11 x 11 block with the box's colour in its middle, as OM's target */
 mov WP_WHITE,d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 call wp_mark_xy,[],4
 add -5,d0
 add -5,d1
 mov 11,d2
 mov 11,d3
 call gfx_bar,[d2,d3,a2,a3],28
 /* the letters */
 mov wp_g,a1
 mov WP_X+WP_C-15,d0
 mov WP_Y-36,d1
 mov 30,d2
 call tx_draw,[d2,d3,a2,a3],44
 mov wp_m,a1
 mov WP_X+WP_C-15,d0
 mov WP_Y+194,d1
 mov 30,d2
 call tx_draw,[d2,d3,a2,a3],44
 mov wp_b,a1
 mov WP_X-32,d0
 mov WP_Y+WP_C-16,d1
 mov 30,d2
 call tx_draw,[d2,d3,a2,a3],44
 mov wp_a,a1
 mov WP_X+194,d0
 mov WP_Y+WP_C-16,d1
 mov 30,d2
 call tx_draw,[d2,d3,a2,a3],44
 /* the value, as OM's WB screen: "B1 G2", 0 for an axis without a shift */
wp_value:
 mov sp,a3
 add 12,a3
 mov (4,sp),d0
 mov 'A',d1
 mov 'B',d2
 call wp_axis,[],4
 mov ' ',d0
 movhu d0,(a3)
 add 2,a3
 mov (8,sp),d0
 mov 'G',d1
 mov 'M',d2
 call wp_axis,[],4
 clr d0
 movhu d0,(a3)
 mov sp,a1
 add 12,a1
 mov 430,d0
 mov 84,d1
 mov 200,d2
 call tx_draw,[d2,d3,a2,a3],44
 ret [d2,d3,a2,a3],40

/* (4,sp) / (8,sp) of wb_preview's frame (a caller's (8,sp) / (12,sp) here) -> d0 = x, d1 = y of the mark's centre.
 * call wp_mark_xy,[],4 */
wp_mark_xy:
 mov (12,sp),d0
 mov WP_STEP,d1
 mul d1,d0
 not d0
 inc d0
 add WP_Y+WP_C,d0
 mov d0,a0
 mov (8,sp),d0
 mov WP_STEP,d1
 mul d1,d0
 add WP_X+WP_C,d0
 mov a0,d1
 ret [],4

/* d0 = value, d1 = the letter for > 0, d2 for < 0, a3 = text: "A3", "B1" or "0"; a3 moves past it.
 * call wp_axis,[],4 */
wp_axis:
 cmp 0,d0
 bne wa_sign
 mov '0',d0
 movhu d0,(a3)
 add 2,a3
 ret [],4
wa_sign:
 bgt wa_pos
 mov d2,d1
 not d0
 inc d0
wa_pos:
 movhu d1,(a3)
 add '0',d0
 movhu d0,(2,a3)
 add 4,a3
 ret [],4

/* a2 = context, d0 = the wheel colour (gtab_col index), d1 = x, d2 = y, d3 = length: a 3 px level edge.
 * call wp_edge_h,[d2,d3,a2,a3],32 */
wp_edge_h:
 mov d1,(4,sp)
 mov d2,(8,sp)
 mov d3,(12,sp)
 call wp_col,[],4
 mov (4,sp),d0
 mov (8,sp),d1
 mov (12,sp),d2
 mov 3,d3
 call gfx_bar,[d2,d3,a2,a3],28
 ret [d2,d3,a2,a3],32
/* the same, a 192 px plumb edge at x d1, y d2. call wp_edge_v,[d2,d3,a2,a3],28 */
wp_edge_v:
 mov d1,(4,sp)
 mov d2,(8,sp)
 call wp_col,[],4
 mov (4,sp),d0
 mov (8,sp),d1
 mov 3,d2
 mov 192,d3
 call gfx_bar,[d2,d3,a2,a3],28
 ret [d2,d3,a2,a3],28
/* a2 = context, d0 = wheel colour index: the pen's colour. call wp_col,[],4 */
wp_col:
 mov gtab_col,a0
 add d0,a0
 movbu (a0),d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 ret [],4

wp_modes:                       /* wb.s wb_modes: the WB modes with a shift of their own, in the shifts' order */
 .byte 0,18,3,1,6,17,7,8,13,14,15,16,9
.balign 2
wp_g:
 .short 'G',0
wp_m:
 .short 'M',0
wp_b:
 .short 'B',0
wp_a:
 .short 'A',0
