/* Caduceus for OM-5 Mark II (E148 1.1): the WB Compensation row's page, a preview of the shift (OM-3 parity roadmap,
 * phase 4 step 3 follow-up). NOT tested on a camera; exercised in OM-Emu only.
 *
 * The row is OM's tone editor a fourth time (wbrow.s); its page is OM's tone view with OM's labels hidden (wb_labels)
 * and, in place of the tone curve, OM's own WB grid editor as it draws it (dev12, owner: the page should match the
 * editor OK opens, in the same place): OM's pictures at OM's places, the target at the current WB mode's shift
 * (A-B 1580 + k, G-M 1593 + k, k the mode's place in wb.s wb_modes) and the shift as OM's WB screen writes it
 * ("B1 G2") over the grid. OK or a dial still opens OM's grid editor to change it. */
.section .text,"ax"
WP_STEP = 10                    /* px per step, -7..7, as OM's editor */
WP_MX = 535                     /* the target picture's corner at no shift */
WP_MY = 224
IMG_TARGET = 0x2aa1
LIT_MAP = 0x61137d54            /* a paint context's +680 palette map for lit labels (layout.ld grey_map) */
TV_LABEL1 = 796                 /* the tone view's labels 1..16: view + 792 + 4k */

/* d0 = the current WB mode's index k among the shift cells (1580 + k A-B, 1593 + k G-M), or 13 for none (dev14:
 * pmext.s def_more_b). call wb_k,[d3],8 */
.global wb_k
wb_k:
 mov 1578,d0
 call stock_get,[],4
 clr d3
 mov wp_modes,a0
wq_find:
 movbu (a0),d1
 cmp d1,d0
 beq wq_out
 inc a0
 inc d3
 cmp 13,d3
 bcs wq_find
wq_out:
 mov d3,d0
 ret [d3],8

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

/* a2 = the paint context (gfx_tone, pen saved): OM's own WB grid editor (state 0x408) drawn with its pictures at its
 * places (OM-Emu, 2026-12-02): the 160 px grid 0x2aa0 at (471, 160), the G / M boxes 0x27be (112 x 40) at (493, 111)
 * and (493, 329), the B / A boxes 0x27c8 (40 x 112) at (422, 184) and (640, 184), the letters (26 x 26) in their
 * middles, and the target 0x2aa1 (32 x 32) 10 px a step from (535, 224); the shift ("B1 G2") where OM writes
 * "WB Auto 0 . 0". With the GPU switch on, the renderer only clears its surface on this row (gpu.s gt_wb).
 * Frame: (4,sp) A-B, (8,sp) G-M, (12..23,sp) the value's text, (24,sp) the context's palette map.
 * call wb_preview,[d2,d3,a2,a3],48 */
.global wb_preview
wb_preview:
 call wb_shift,[d2,d3],16
 mov d0,(4,sp)
 mov d1,(8,sp)
 mov (680,a2),d0                 /* OM's lit palette map for the pictures, as its labels */
 mov d0,(24,sp)
 mov LIT_MAP,d0
 mov d0,(680,a2)
 mov wp_pics,a3
wp_pic:
 movhu (a3),d0
 cmp 0,d0
 beq wp_mark
 movhu (2,a3),d1
 movhu (4,a3),d2
 call wp_img,[d2,d3,a2,a3],44
 add 6,a3
 bra wp_pic
wp_mark:
 mov (4,sp),d1                   /* A > 0 right */
 mov WP_STEP,d0
 mul d0,d1
 add WP_MX,d1
 mov (8,sp),d2                   /* G > 0 up */
 mov WP_STEP,d0
 mul d0,d2
 not d2
 inc d2
 add WP_MY,d2
 mov IMG_TARGET,d0
 call wp_img,[d2,d3,a2,a3],44
 mov (24,sp),d0
 mov d0,(680,a2)
 /* the value, as OM's WB screen: "B1 G2", 0 for an axis without a shift */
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
 mov 451,d0
 mov 72,d1
 mov 200,d2
 call tx_draw,[d2,d3,a2,a3],44
 ret [d2,d3,a2,a3],48

/* a2 = context, d0 = picture, d1 = x, d2 = y: the picture whole at (x, y). call wp_img,[d2,d3,a2,a3],44 */
wp_img:
 mov d0,(12,sp)
 mov d1,(16,sp)
 mov d2,(20,sp)
 call img_look,[],0
 cmp 0,a0
 beq wi_out
 mov (a0),a1                     /* the descriptor */
 cmp 0,a1
 beq wi_out
 mov a0,a3                       /* img_draw takes the entry (toneline.s tl_img) */
 movhu (2,a1),d0
 mov d0,(4,sp)
 movhu (4,a1),d0
 mov d0,(8,sp)
 mov (16,sp),d1
 mov (20,sp),a1
 mov (12,sp),d0
 mov a2,a0
 call img_draw,[d2,d3,a2,a3],32
wi_out:
 ret [d2,d3,a2,a3],44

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

.global wp_modes
wp_modes:                       /* wb.s wb_modes: the WB modes with a shift of their own, in the shifts' order */
 .byte 0,18,3,1,6,17,7,8,13,14,15,16,9
.balign 2
wp_pics:                        /* picture, x, y: OM's WB grid editor, in its order */
 .short 0x2aa0,471,160
 .short 0x27c8,422,184
 .short 0x27c8,640,184
 .short 0x27be,493,111
 .short 0x27be,493,329
 .short 0x285c,536,118           /* G */
 .short 0x2860,536,336           /* M */
 .short 0x285d,429,227           /* B */
 .short 0x285f,647,227           /* A */
 .short 0
