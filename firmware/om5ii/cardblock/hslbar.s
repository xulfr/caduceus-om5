/* Caduceus for OM-5 Mark II (E148 1.1): the H / S / L bar under the colour wheel (OM-3 parity roadmap, phase 2.1).
 * NOT tested on a camera; exercised in OM-Emu only.
 *
 * As the OM-3 v0.41's bar under its wheel: the selected colour's Hue, Saturation and Lightness at once, "H+2  S+3
 * L 0", each with a small slider (-7..+7: a grey line, a centre tick, a white mark at the value), the field INFO is on
 * framed in white. Drawn on the OSD plane with OM's pen and font, as gfx_wheel draws the wheel, between the wheel's
 * lowest dot (y 362 at +7) and the "H/S/L [INFO]" hint (y 426). Not drawn with all colours (Sat. All) or on the
 * Split toning row (axis 3 and up). About 20 OSD commands. */
.section .text,"ax"
HB_X = 170                      /* the first field's left edge; three fields of HB_W, centred on the wheel (290) */
HB_W = 80
HB_TY = 360                     /* tx_draw's 32 px box: the text */
HB_SY = 398                     /* the slider's line */
HB_FT = 362                     /* the frame: top, height */
HB_FH = 50
HB_C_WHITE = 13
HB_C_GREY = 12

/* a2 = paint context, a3 = the colour editor (gfx_wheel has checked it: +120 = 13). The caller saved the pen.
 * Frame: (4,8,12,sp) H, S, L; (16,sp) field; (20..27,sp) the field's text; (28,sp) the framed field.
 * call hsl_bar,[d2,d3,a2,a3],48 */
.global hsl_bar
hsl_bar:
 call st_axis,[],12
 cmp 3,d0
 bcc hb_out
 mov 1,d1                        /* axis 0 Saturation -> field 1, 1 Hue -> 0, 2 Lightness -> 2 */
 cmp 0,d0
 beq hb_field
 mov 0,d1
 cmp 1,d0
 beq hb_field
 mov 2,d1
hb_field:
 mov d1,(28,sp)
 movhu (122,a3),d0               /* the cursor: 1..12, 0 = all colours */
 add -1,d0
 cmp 12,d0
 bcc hb_out
 asl2 d0
 mov a3,a0
 add d0,a0
 mov (128,a0),a0
 cmp 0,a0
 beq hb_out
 movhu (80,a0),d2                /* the colour's cell, 928 + 12p + k */
 mov d2,d0
 sub 928,d0
 cmp 48,d0
 bcc hb_out
 mov d2,d0                       /* Saturation: OM's own cell (ui_read on axis 0) */
 call stock_get,[],4
 call hb_clamp,[],4
 mov d0,(8,sp)
 mov d2,d0                       /* Hue / Lightness: the packed cell's nibbles (ui_read on axes 1 / 2) */
 mov 1,d1
 call active_read,[d2],8
 call hb_decode,[],4
 mov d0,(12,sp)
 asl 28,d0
 asr 28,d0
 call hb_clamp,[],4
 mov d0,(4,sp)
 mov (12,sp),d0
 asl 24,d0
 asr 28,d0
 call hb_clamp,[],4
 mov d0,(12,sp)
 clr d3
hb_loop:
 mov d3,(16,sp)
 /* the text: letter, sign, digit */
 mov hb_letters,a0
 add d3,a0
 movbu (a0),d0
 movhu d0,(20,sp)
 mov d3,d0
 asl2 d0
 mov sp,a0
 add d0,a0
 mov (4,a0),d2                   /* the value */
 mov '+',d0
 cmp 0,d2
 bgt hb_sign
 mov ' ',d0                      /* 0: a space (OM's font has no plus-minus sign; OM's "±0" are images) */
 beq hb_sign
 mov '-',d0
 not d2
 inc d2
hb_sign:
 movhu d0,(22,sp)
 mov d2,d0
 add '0',d0
 movhu d0,(24,sp)
 clr d0
 movhu d0,(26,sp)
 mov HB_C_WHITE,d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov (16,sp),d0
 mov HB_W,d1
 mul d1,d0
 add HB_X,d0
 mov d0,d3                       /* the field's left edge */
 mov sp,a1
 add 20,a1
 mov HB_TY,d1
 mov HB_W,d2
 call tx_draw,[d2,d3,a2,a3],44
 /* the slider: a grey line of 15 steps (4 px), a tick at 0, a white mark at the value */
 mov HB_C_GREY,d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov d3,d0
 add 11,d0
 mov HB_SY,d1
 mov 58,d2
 mov d3,(32,sp)
 mov 2,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (32,sp),d3
 mov d3,d0
 add 39,d0
 mov HB_SY-3,d1
 mov 2,d2
 mov d3,(32,sp)
 mov 8,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov HB_C_WHITE,d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov (16,sp),d0
 asl2 d0
 mov sp,a0
 add d0,a0
 mov (4,a0),d0
 asl2 d0
 mov (32,sp),d3
 add d3,d0
 add 38,d0
 mov HB_SY-5,d1
 mov 4,d2
 mov 12,d3
 call gfx_bar,[d2,d3,a2,a3],28
 /* the frame round the field INFO is on */
 mov (16,sp),d0
 mov (28,sp),d1
 cmp d0,d1
 bne hb_next
 mov (32,sp),d0
 add 2,d0
 mov HB_FT,d1
 mov HB_W-4,d2
 mov 2,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (32,sp),d0
 add 2,d0
 mov HB_FT+HB_FH-2,d1
 mov HB_W-4,d2
 mov 2,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (32,sp),d0
 add 2,d0
 mov HB_FT,d1
 mov 2,d2
 mov HB_FH,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (32,sp),d0
 add HB_W-4,d0
 mov HB_FT,d1
 mov 2,d2
 mov HB_FH,d3
 call gfx_bar,[d2,d3,a2,a3],28
hb_next:
 mov (16,sp),d3
 inc d3
 cmp 3,d3
 bcs hb_loop
hb_out:
 ret [d2,d3,a2,a3],48

/* d0 -> d0 clamped to -7..7. call hb_clamp,[],4 */
hb_clamp:
 cmp -7,d0
 bge hc_lo
 mov -7,d0
hc_lo:
 cmp 7,d0
 ble hc_hi
 mov 7,d0
hc_hi:
 ret [],4

/* hsl.s decode, copied so the flash stays as it is: d0 packed cell -> its H / L byte, or 0 when the cell is not
 * one of ours. call hb_decode,[],4 */
hb_decode:
 mov d0,d1
 lsr 16,d1
 cmp 0x4831,d1
 bne hd_zero
 mov d0,d1
 lsr 8,d1
 xor d0,d1
 and 255,d1
 cmp 255,d1
 bne hd_zero
 and 255,d0
 ret [],4
hd_zero:
 clr d0
 ret [],4

hb_letters:
 .byte 'H','S','L',0
