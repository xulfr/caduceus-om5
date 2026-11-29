/* Caduceus for OM-5 Mark II (E148 1.1): the strip under the colour wheel (OM-3 parity roadmap, phase 2.1; colour
 * cells and the Split toning strip, 2026-11-29). NOT tested on a camera; exercised in OM-Emu only.
 *
 * As the OM-3 v0.41's bars under its wheel, in three fields side by side, the field INFO is on framed in white:
 *  - on the wheel's pages the selected colour's Hue, Saturation and Lightness, "H+2  S+3  L 0";
 *  - on the Split toning pages the Shadow tint's strength, Tone Balance and the Highlight tint's strength,
 *    "S 3  B+2  H10".
 * Under each value a strip of small cells (3 x 6 px, 4 px apart) in the screen's palette colours, as the OM-3's
 * gradient bars: Hue from two colours back to two colours on (+ toward the clockwise neighbour: the direction OM's
 * hue takes is not verified), Saturation grey to the colour, Lightness dark grey to white through the colour; the
 * tint strengths 0..10 grey to the tint's colour, the balance the Shadow colour to the Highlight colour. The value is
 * marked by a white tick above and below its cell. The OSD palette has no smooth ramps (OM-Emu read of all 128
 * entries, 2026-11-29): cells, not gradients. Drawn on the OSD plane with OM's pen and font, as gfx_wheel draws the
 * wheel, between the wheel's lowest dot (y 362 at +7) and the hint (y 426). Not drawn with all colours (Sat. All).
 * About 70 OSD commands. */
.section .text,"ax"
HB_X = 170                      /* the first field's left edge; three fields of HB_W, centred on the wheel (290) */
HB_W = 80
HB_TY = 360                     /* tx_draw's 32 px box: the text */
HB_SY = 398                     /* the cells' middle line (the old slider's) */
HB_FT = 362                     /* the frame: top, height */
HB_FH = 50
HB_C_WHITE = 13
HB_C_GREY = 64                  /* palette #808080 (OM-Emu): a colour with no tint */
HB_SKIP = 0xfe                  /* cell tables: no cell; 0xf0..0xf4 the field's colour 2 back .. 2 on; */
HB_SHADOW = 0xe0                /* the Shadow tint's colour; 0xe1 the Highlight tint's; else a palette index */

/* Frame: (4,8,12,sp) the fields' values; (16,sp) field; (20..27,sp) the text; (28,sp) the framed field; (32,sp) the
 * field's left edge; (36,sp) the cell table; (40..42,sp) each field's colour (wheel order 0..11, 255 none), (43,sp)
 * the Shadow tint's, (44,sp) the Highlight tint's; (48,sp) 0 the wheel, 1 Split toning; (52,sp) the cell.
 * a2 = paint context, a3 = the colour editor (gfx_wheel has checked it: +120 = 13). The caller saved the pen.
 * call hsl_bar,[d2,d3,a2,a3],72 */
.global hsl_bar
hsl_bar:
 call st_axis,[],12
 cmp 3,d0
 bcc hb_split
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
 movbu d0,(40,sp)
 movbu d0,(41,sp)
 movbu d0,(42,sp)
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
 mov hb_tab_wheel,a0
 clr d0
 bra hb_go

/* The Split toning pages: axis 3 Shadows -> field 0, 6 Balance -> 1, 5 Highlights -> 2 */
hb_split:
 mov 0,d1
 cmp 3,d0
 beq hb_sfield
 mov 1,d1
 cmp 6,d0
 beq hb_sfield
 mov 2,d1
hb_sfield:
 mov d1,(28,sp)
 mov 111,d0                      /* Color Profile p = 0..2 (111 = 54..56) */
 call stock_get,[],4
 sub 54,d0
 cmp 3,d0
 bcc hb_out
 mov d0,d2
 add d0,d0
 mov tint_ids,a0                 /* Shadows: tint_ids[p] */
 add d0,a0
 movhu (a0),d0
 call hb_tint,[],4
 movbu d1,(40,sp)
 movbu d1,(43,sp)
 mov d0,(4,sp)
 mov d2,d0
 add d0,d0
 mov tint_ids+12,a0              /* Highlights: tint_ids[6 + p] */
 add d0,a0
 movhu (a0),d0
 call hb_tint,[],4
 movbu d1,(42,sp)
 movbu d1,(44,sp)
 mov d0,(12,sp)
 mov 255,d0
 movbu d0,(41,sp)
 mov d2,d0                       /* Tone Balance 907 + 4p, -5..+5 */
 asl2 d0
 add 907,d0
 call stock_get,[],4
 extb d0
 cmp -5,d0
 bge hb_blo
 mov -5,d0
hb_blo:
 cmp 5,d0
 ble hb_bhi
 mov 5,d0
hb_bhi:
 mov d0,(8,sp)
 mov hb_tab_split,a0
 mov 1,d0

hb_go:
 mov a0,(36,sp)
 mov d0,(48,sp)
 clr d3
hb_loop:
 mov d3,(16,sp)
 /* the text: letter, sign, digit */
 mov (48,sp),d0
 asl2 d0
 add d3,d0
 mov hb_letters,a0
 add d0,a0
 movbu (a0),d0
 movhu d0,(20,sp)
 mov d3,d0
 asl2 d0
 mov sp,a0
 add d0,a0
 mov (4,a0),d2                   /* the value */
 mov ' ',d0                      /* 0, and a tint's strength: a space (OM's font has no plus-minus sign) */
 cmp 0,d2
 beq hb_sign
 blt hb_neg
 mov (48,sp),d1
 cmp 0,d1
 beq hb_plus
 cmp 1,d3                        /* Split toning: only the balance has a sign */
 bne hb_ten
hb_plus:
 mov '+',d0
hb_ten:
 cmp 10,d2                       /* 10: "1" "0" */
 bcs hb_sign
 add -10,d2
 mov '1',d0
 bra hb_sign
hb_neg:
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
 mov d3,(32,sp)
 mov sp,a1
 add 20,a1
 mov HB_TY,d1
 mov HB_W,d2
 call tx_draw,[d2,d3,a2,a3],44
 /* the cells: 15 a field, at x = left + 10 + 4j */
 clr d2
hb_cell:
 mov d2,(52,sp)
 mov (16,sp),d0                  /* the table's byte 15 f + j */
 mov d0,d1
 asl 4,d0
 sub d1,d0
 add d2,d0
 mov (36,sp),a0
 add d0,a0
 movbu (a0),d0
 cmp HB_SKIP,d0
 beq hb_cnext
 mov sp,a1
 call hb_col,[],4
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov (52,sp),d0
 asl2 d0
 mov (32,sp),d1
 add d1,d0
 add 10,d0
 mov HB_SY-2,d1
 mov 3,d2
 mov 6,d3
 call gfx_bar,[d2,d3,a2,a3],28
hb_cnext:
 mov (52,sp),d2
 inc d2
 cmp 15,d2
 bcs hb_cell
 /* the value's ticks: white, above and below its cell (cell = value + the table's bias for the field) */
 mov HB_C_WHITE,d0
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov (36,sp),a0
 mov (16,sp),d0
 add d0,a0
 movbu (45,a0),d1                /* the bias, after the 45 cells */
 asl2 d0
 mov sp,a0
 add d0,a0
 mov (4,a0),d0
 add d1,d0
 asl2 d0
 mov (32,sp),d1
 add d1,d0
 add 10,d0
 mov d0,(52,sp)
 mov HB_SY-7,d1
 mov 3,d2
 mov 3,d3
 call gfx_bar,[d2,d3,a2,a3],28
 mov (52,sp),d0
 mov HB_SY+6,d1
 mov 3,d2
 mov 3,d3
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
 ret [d2,d3,a2,a3],72

/* A cell's palette index: d0 = its table byte, a1 = hsl_bar's frame, (16,a1) the field -> d0.
 * call hb_col,[],4 */
hb_col:
 cmp 0xf0,d0
 bcs hc_tint
 add -0xf2,d0                    /* the field's colour, -2 .. +2 colours round the wheel */
 mov d0,d1
 mov (16,a1),d0
 add a1,d0
 mov d0,a0
 movbu (40,a0),d0
 bra hc_wheel
hc_tint:
 cmp HB_SHADOW,d0
 bcs hc_out                      /* a palette index as it is */
 add -HB_SHADOW,d0
 add a1,d0
 mov d0,a0
 movbu (43,a0),d0                /* 0xe0 the Shadow tint's colour, 0xe1 the Highlight's */
 clr d1
hc_wheel:
 cmp 12,d0
 bcc hc_grey
 add d1,d0
 add 12,d0
hc_mod:
 cmp 12,d0
 bcs hc_k
 add -12,d0
 bra hc_mod
hc_k:
 mov gtab_col,a0
 add d0,a0
 movbu (a0),d0
hc_out:
 ret [],4
hc_grey:
 mov HB_C_GREY,d0
 ret [],4

/* d0 = a tint cell's id -> d0 = its strength 0..10, d1 = its colour 0..11 (255 and strength 0 when it does not
 * apply, as tint_on). call hb_tint,[],4 */
hb_tint:
 call stock_get,[],4
 extbu d0
 mov d0,d1
 and 15,d1
 lsr 4,d0
 cmp 12,d1
 bcc ht_none
 cmp 11,d0
 bcc ht_none
 ret [],4
ht_none:
 clr d0
 mov 255,d1
 ret [],4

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
 .byte 'H','S','L',0, 'S','B','H',0
/* The cells (15 a field, -7..+7 or 0..10 from the third), then each field's bias: its value's cell = value + bias.
 * Palette (OM-Emu): 4 #202020, 12 #555555, 64 #808080, 99 #c6c6c6, 13 white */
hb_tab_wheel:
 .byte 0xf0,0xf0,0xf0,0xf1,0xf1,0xf1,0xf2,0xf2,0xf2,0xf3,0xf3,0xf3,0xf4,0xf4,0xf4      /* H */
 .byte 12,12,64,64,0xf2,64,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2                 /* S */
 .byte 4,4,12,12,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,99,99,13,13                         /* L */
 .byte 7,7,7
hb_tab_split:
 .byte 0xfe,0xfe,12,64,64,0xf2,64,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,0xfe,0xfe              /* Shadows 0..10 */
 .byte 0xfe,0xfe,0xe0,0xe0,0xe0,0xe0,0xe0,64,0xe1,0xe1,0xe1,0xe1,0xe1,0xfe,0xfe        /* Balance -5..+5 */
 .byte 0xfe,0xfe,12,64,64,0xf2,64,0xf2,0xf2,0xf2,0xf2,0xf2,0xf2,0xfe,0xfe              /* Highlights 0..10 */
 .byte 2,7,2
