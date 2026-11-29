/* Caduceus for OM-5 Mark II (E148 1.1): all five tone values in the tone page's top line (OM-3 parity roadmap,
 * phase 2.3). NOT tested on a camera; exercised in OM-Emu only.
 *
 * As the OM-3 v0.41's Highlight & Shadow page: Bl  Sh  Mid  Hi  Wh in one line, the page INFO is on lit and the
 * others grey. OM's tone view has three label groups (dial icon, title, sign, digit): A labels 1..4 (Sh), B 5..8
 * (Mid), C 9..12 (Hi). tl_move puts A and C into the five slots: Sh / Hi on the Hi/Sh and Mid pages, Bl / Wh on the
 * Black / White page (where tone_labels already shows Bl / Wh in them, and the dial icons go with them). tl_extra
 * draws the two values that are not in OM's groups with OM's own pictures (title, sign, digit) and OM's grey palette
 * map, as OM draws its own groups off their page. On the tone row and the RGB curves row of Color Profile 1..3; the
 * Mix row and other modes keep OM's places.
 *
 * Slots, by the left edge of the title's 38 px box (OM's Mid title box, label 6, at 519 on screen stays):
 *   Bl 399 (Mid - 120), Sh 459 (- 60), Mid 519, Hi 589 (+ 70), Wh 649 (+ 130); OM's own: Sh - 88, Hi + 98.
 * Within a group the sign's box is at + 33 (13 wide) and the digit's at + 43 (16 wide), all 30 high at y 85. */
.section .text,"ax"
TL_MID = 519
TL_Y = 85
TL_H = 30
ST_TM = 1178                    /* hsl.s: 1 = the tone page's Black / White state */
IMG_BL = 0x3e80                 /* hsl.s: our "Bl" / "Wh" titles; OM's "Sh" / "Hi" */
IMG_WH = 0x3e81
IMG_SH = 0x1078
IMG_HI = 0x1077
IMG_PM0 = 0x46b                 /* OM's value pictures: sign 0 / + / -, digit 0, digit n = 0x460 + n */
IMG_PLUS = 0x46c
IMG_MINUS = 0x460
IMG_D0 = 0x2a1c
IMG_D = 0x460

/* d0 = 1 when the five-value line applies (a Color Profile's tone or RGB curves row), else 0.
 * call tl_on,[],4 */
tl_on:
 call rgb_prof,[],4
 cmp 3,d0
 bcc tlo_no
 call rgb_row,[],4
 cmp 2,d0
 bcc tlo_no
 mov 1,d0
 ret [],4
tlo_no:
 clr d0
 ret [],4

/* a2 = the tone view: move groups A and C into their slots (from rgb_lbl_b, before tone_labels invalidates the
 * view). Only the x of each label changes, by one delta per group, so it can run at every update.
 * call tl_move,[d2,d3,a2,a3],24 */
.global tl_move
tl_move:
 mov (816,a2),a0                 /* label 6, Mid's title: the reference */
 cmp 0,a0
 beq tm_out
 movhu (8,a0),d2
 exth d2
 mov -88,d0                      /* OM's places */
 mov 98,d1
 mov d0,(4,sp)
 mov d1,(8,sp)
 call tl_on,[],4
 cmp 0,d0
 beq tm_move
 mov -60,d0                      /* Sh / Hi */
 mov 70,d1
 call st_ptr,[],8
 cmp 0,a0
 beq tm_set
 movbu (ST_TM,a0),d3
 cmp 0,d3
 beq tm_set
 mov -120,d0                     /* Bl / Wh */
 mov 130,d1
tm_set:
 mov d0,(4,sp)
 mov d1,(8,sp)
tm_move:
 mov (4,sp),d0
 add d2,d0
 mov 796,d1                      /* group A: labels 1..4, title label 2 */
 call tl_group,[d2,d3],12
 mov (8,sp),d0
 add d2,d0
 mov 828,d1                      /* group C: labels 9..12, title label 10 */
 call tl_group,[d2,d3],12
tm_out:
 ret [d2,d3,a2,a3],24

/* a2 = the view, d0 = the group's new title x, d1 = the offset of its first label (the dial icon; the title follows):
 * every label of the four moves by (d0 - the title's x). call tl_group,[d2,d3],12 */
tl_group:
 mov a2,a0
 add d1,a0
 mov (4,a0),a1                   /* the title */
 cmp 0,a1
 beq tg_out
 movhu (8,a1),d2
 exth d2
 sub d2,d0                       /* the delta */
 beq tg_out
 clr d3
tg_loop:
 mov (a0),a1
 cmp 0,a1
 beq tg_next
 movhu (8,a1),d2
 add d0,d2
 movhu d2,(8,a1)
tg_next:
 add 4,a0
 inc d3
 cmp 4,d3
 bcs tg_loop
tg_out:
 ret [d2,d3],12

/* a2 = the tone view's paint context (gfx_tone's end, before the hint text): the two values of the page INFO is
 * not on in OM's groups, grey: Bl / Wh on the Hi/Sh and Mid pages, Sh / Hi on the Black / White page. Each is read
 * through ui_read with the Black / White state turned the other way for the read (tone_alias / rgb_alias give
 * Blacks / Whites or Sh / Hi, or the RGB curve's points), so it is the value that page would show.
 * Frame: (4,sp) P, (8,sp) the profile, (12,sp) the old palette map, (16,sp) the state.
 * call tl_extra,[d2,d3,a2,a3],36 */
.global tl_extra
tl_extra:
 call tl_on,[],4
 cmp 0,d0
 beq te_out
 call st_ptr,[],8
 cmp 0,a0
 beq te_out
 mov a0,(4,sp)
 call rgb_prof,[],4
 mov d0,(8,sp)
 mov (4,sp),a0
 movbu (ST_TM,a0),d0
 mov d0,(16,sp)
 mov (680,a2),d0                 /* OM's grey, as for its own groups off their page */
 mov d0,(12,sp)
 mov grey_map,d0
 mov d0,(680,a2)
 /* the left one: Bl (Hi/Sh, Mid pages) or Sh (Black / White) */
 mov (8,sp),d2
 mov d2,d0
 add d2,d2
 add d0,d2
 add 978,d2                      /* Sh 978 + 3p */
 mov d2,d0
 call te_read,[d2,d3],20
 mov d0,d1
 mov TL_MID-120,d0
 mov IMG_BL,d2
 mov (16,sp),d3
 cmp 0,d3
 beq te_left
 mov TL_MID-60,d0
 mov IMG_SH,d2
te_left:
 call tl_value,[d2,d3,a2,a3],36
 /* the right one: Wh or Hi */
 mov (8,sp),d2
 mov d2,d0
 add d2,d2
 add d0,d2
 add 976,d2                      /* Hi 976 + 3p */
 mov d2,d0
 call te_read,[d2,d3],20
 mov d0,d1
 mov TL_MID+130,d0
 mov IMG_WH,d2
 mov (16,sp),d3
 cmp 0,d3
 beq te_right
 mov TL_MID+70,d0
 mov IMG_HI,d2
te_right:
 call tl_value,[d2,d3,a2,a3],36
 mov (12,sp),d0
 mov d0,(680,a2)
te_out:
 ret [d2,d3,a2,a3],36

/* d0 = the cell, (P in the caller's (4,sp)): ui_read with ST_TM turned over, then put back.
 * call te_read,[d2,d3],20 */
te_read:
 mov d0,d2
 call st_ptr,[],8
 cmp 0,a0
 beq tr_zero
 movbu (ST_TM,a0),d3
 mov 1,d0
 cmp 0,d3
 beq tr_flip
 clr d0
tr_flip:
 movbu d0,(ST_TM,a0)
 mov d2,d0
 call ui_read,[d2,d3,a2,a3],24
 mov d0,d2
 call st_ptr,[],8
 movbu d3,(ST_TM,a0)
 mov d2,d0
 extb d0
 cmp -7,d0
 bge tr_lo
 mov -7,d0
tr_lo:
 cmp 7,d0
 ble tr_hi
 mov 7,d0
tr_hi:
 ret [d2,d3],20
tr_zero:
 clr d0
 ret [d2,d3],20

/* a2 = the context, d0 = the slot (the title box's left edge), d1 = the value (-7..7), d2 = the title's picture:
 * title, sign and digit, each centred in its box as OM's labels place them.
 * Frame: (4,sp) slot, (8,sp) value. call tl_value,[d2,d3,a2,a3],36 */
tl_value:
 mov d0,(4,sp)
 mov d1,(8,sp)
 mov d2,d0
 mov (4,sp),d1
 mov 38,d2
 call tl_img,[d2,d3,a2,a3],36
 mov (8,sp),d1
 mov IMG_PM0,d0
 cmp 0,d1
 beq tv_sign
 mov IMG_PLUS,d0
 bgt tv_sign
 mov IMG_MINUS,d0
tv_sign:
 mov (4,sp),d1
 add 33,d1
 mov 13,d2
 call tl_img,[d2,d3,a2,a3],36
 mov (8,sp),d0
 cmp 0,d0
 bge tv_abs
 not d0
 inc d0
tv_abs:
 add IMG_D,d0
 cmp IMG_D,d0
 bne tv_digit
 mov IMG_D0,d0
tv_digit:
 mov (4,sp),d1
 add 43,d1
 mov 16,d2
 call tl_img,[d2,d3,a2,a3],36
 ret [d2,d3,a2,a3],36

/* a2 = the context, d0 = picture, d1 = box x, d2 = box width: the picture centred in the box (y TL_Y, TL_H high).
 * Frame: (12..20,sp) the picture, box x, box width. call tl_img,[d2,d3,a2,a3],36 */
tl_img:
 mov d0,(12,sp)
 mov d1,(16,sp)
 mov d2,(20,sp)
 call img_look,[],0
 cmp 0,a0
 beq ti_out
 mov (a0),a1                     /* the descriptor */
 cmp 0,a1
 beq ti_out
 mov a0,a3                       /* img_draw takes the entry */
 movhu (2,a1),d2                 /* width */
 movhu (4,a1),d3                 /* height */
 mov d2,(4,sp)
 mov d3,(8,sp)
 mov (20,sp),d1
 sub d2,d1
 asr 1,d1
 mov (16,sp),d0
 add d0,d1                       /* x */
 mov TL_H,d0
 sub d3,d0
 asr 1,d0
 add TL_Y,d0
 mov d0,a1                       /* y */
 mov (12,sp),d0
 mov a2,a0
 call img_draw,[d2,d3,a2,a3],32
ti_out:
 ret [d2,d3,a2,a3],36
