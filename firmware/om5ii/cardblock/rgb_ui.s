/* Caduceus for OM-5 Mark II (E148 1.1): the RGB curves row (roadmap phase 4) and the Split toning pages'
 * strength text, in the card block. NOT tested on a camera; exercised in OM-Emu only.
 *
 * The row is OM's tone editor (item 5375) a second time, under the tone row (hsl.s RGB_ROW), as the OM-3 v0.41's
 * RGB row reuses its H&S editor. While it has the focus, the tone page's three INFO pages edit one channel's five
 * points: Hi/Sh points 3 / 1, Mid point 2, Bl/Wh points 4 / 0 (0 / 25 / 50 / 75 / 100 %); INFO from Bl/Wh goes on
 * to the next channel, R -> G -> B -> R (P+ST_CH). The values are the curve cells of rgb.s. */
RGB_TAG = 0xc5
RGB_ROW = 4
ST_TM = 1178                    /* hsl.s: 1 = the tone page's Black / White state */
ST_CH = 1542                    /* u8: the RGB row's channel, 0 R, 1 G, 2 B */
ST_RL = 1543                    /* u8: 1 while the RGB row had the focus at the last tone-page layout */
ST_P = 1541                     /* hsl.s: the refresh's profile, 3.. none (sharp_knob_b) */
ST_HINT = 1179                  /* hsl.s: the tone hint's text (tone_text): 1 Bl/Wh, 2 Sh/Hi; here 3..5 a colour */
IMG_HINT = 0x3e82               /* hsl.s: the blank hint with OM's INFO key */

ST_NOAL = 9                     /* P+9 (dev14, stars.s): no alias while set */
.section .text,"ax"

/* d0 = which of our tone-editor rows has the focus: 1 the RGB row (list index RGB_ROW), 2 the Mix row (MIX_ROW),
 * 0 none. The Picture Mode panel ((scr_obj)->+4) keeps its row list object at +4440, whose method +4 gives the focused
 * list index (OM's column builder 0x60e4a0dc..0x60e4a0f3 asks it the same way; the per-row state bytes at +1068 are
 * per shown slot, and nine rows page). Monochrome lists have other items there; callers check the profile.
 * call rgb_row,[],4 */
MIX_ROW = 5
.global rgb_row
rgb_row:
 mov (scr_obj),a0
 cmp 0,a0
 beq rr_no
 mov (4,a0),a0
 cmp 0,a0
 beq rr_no
 mov (4440,a0),a0
 cmp 0,a0
 beq rr_no
 mov (a0),a1
 mov (4,a1),a1
 calls (a1)
 exthu d0
 cmp RGB_ROW,d0
 beq rr_rgb
 cmp MIX_ROW,d0
 bne rr_no
 mov 2,d0
 ret [],4
rr_rgb:
 mov 1,d0
 ret [],4
rr_no:
 clr d0
 ret [],4

/* The cells the UI edits: the R / G / B curves of Color Profile 1..3 (rgb.s), then their colour mixes (mix.s);
 * pseudo id cell 15 is the Mix row's Mid page, which edits nothing. */
.balign 2
ui_cells:
 .hword 985, 986, 987, 1030, 1031, 1032, 1002, 1006, 1010, 1015, 1050, 1054

/* d0 = 0..2 Color Profile p, or 3 and above none. call rgb_prof,[],4 */
.global rgb_prof
rgb_prof:
 mov 111,d0
 call stock_get,[],4
 add -54,d0
 ret [],4

/* hsl.s ui_alias's tail, by jmp in its frame ([d2,d3],12; a2 and the caller's a3 are ui_read / ui_write's): d0 =
 * d2 = a setting id -> d0 = the id the UI edits. On the RGB row the tone ids 976 + 3p (Hi), 977 + 3p (Mid), 978 + 3p
 * (Sh) become 0x8000 | (3p + channel) << 4 | point; anything else goes to tone_alias. */
.global rgb_alias_b
rgb_alias_b:
 call st_ptr,[],8
 cmp 0,a0
 beq ral_tone
 mov a0,a3
 movbu (ST_NOAL,a3),d0           /* dev14: the "changed" marks and resets read the tone ids themselves (stars.s) */
 cmp 0,d0
 bne ral_tone
 call rgb_prof,[],4
 cmp 3,d0
 bcc ral_tone
 mov d0,d3
 add d0,d0
 add d0,d3                       /* 3p */
 call rgb_row,[],4               /* last call: a1 keeps the row's kind */
 cmp 0,d0
 beq ral_tone
 mov d0,a1
 mov d2,d0
 sub d3,d0
 add -976,d0                     /* k: 0 Hi, 1 Mid, 2 Sh */
 cmp 3,d0
 bcc ral_tone
 mov a1,d1
 cmp 2,d1
 beq ral_mix
 movbu (ST_TM,a3),d1
 cmp 0,d1
 beq ral_k
 add 3,d0
ral_k:
 mov rgb_pt,a0
 movbu (d0,a0),d0                /* the point */
 movbu (ST_CH,a3),d1
 cmp 3,d1
 bcs ral_ch
 clr d1
ral_ch:
 add d3,d1
 asl 4,d1
 or d1,d0
 or 0x8000,d0
 ret [d2,d3],12
/* the Mix row: Hi -> colour c's hue (value 2c), Sh -> its strength (2c + 1) of cell 9 + p; Mid -> cell 15 */
ral_mix:
 cmp 1,d0
 beq ral_none
 mov d0,d1                       /* 0 Hi, 2 Sh -> 0, 1 */
 lsr 1,d1
 movbu (ST_CH,a3),d0
 cmp 3,d0
 bcs ral_mc
 clr d0
ral_mc:
 add d0,d0
 add d1,d0                       /* the value */
 mov d3,d1                       /* 3p -> 9 + p */
 mov 0x5556,a0
 mov a0,d2
 mul d2,d1
 lsr 16,d1
 add 9,d1
 asl 4,d1
 or d1,d0
 or 0x8000,d0
 ret [d2,d3],12
ral_none:
 mov 0x80ff,d0
 ret [d2,d3],12
ral_tone:
 mov d2,d0
 jmp tone_alias
rgb_pt:                         /* Hi, Mid, Sh; then in the Black / White state */
 .byte 3, 2, 1, 4, 2, 0
.balign 2

/* a0 = 0x8000 | cell << 4 | point -> d0 = the cell's cell id; d1 = 4 * point. Keeps a0. call rgb_cell,[],4 */
rgb_cell:
 mov a0,d0
 mov d0,d1
 and 15,d1
 asl2 d1
 lsr 4,d0
 and 15,d0
 add d0,d0
 mov ui_cells,a1
 movhu (d0,a1),d0
 ret [],4

/* hsl.s rd_get (its frame [],4; ui_read restores d2, d3, a2, a3 after): a0 = pseudo id -> d0 = the point -7..+7, 0
 * without the tag. */
.global rgb_rd_b
rgb_rd_b:
 mov a0,d0
 and 0xf0,d0
 cmp 0xf0,d0
 beq rrd_zero
 call rgb_cell,[],4
 mov d1,d2
 call wc_get,[],4
 mov d0,d1
 lsr 24,d1
 cmp RGB_TAG,d1
 bne rrd_zero
 lsr d2,d0
 and 15,d0
 cmp 8,d0
 bcs rrd_out
 add -16,d0
 cmp -7,d0
 bge rrd_out
 mov -7,d0
 bra rrd_out
rrd_zero:
 clr d0
rrd_out:
 ret [],4

/* hsl.s wr_set (its frame [d2,d3,a2,a3],20): a0 = pseudo id, d3 = the value -> the point in its cell, written with
 * OM's writer (wb.s then refreshes the profile, so the tables follow), d0 its result. */
.global rgb_wr_b
rgb_wr_b:
 mov a0,d0
 and 0xf0,d0
 cmp 0xf0,d0
 beq rwr_none
 call rgb_wr2,[d2,d3,a2,a3],32
 ret [d2,d3,a2,a3],20
rwr_none:
 mov 1,d0
 ret [d2,d3,a2,a3],20
/* rgb_wr_b's work in a frame with room: a0 = pseudo id, d3 = value; (4,sp) the pseudo id, (8,sp) the writer's
 * result. call rgb_wr2,[d2,d3,a2,a3],32 */
rgb_wr2:
 mov a0,(4,sp)                   /* the pseudo id */
 cmp -7,d3
 bge rwr_lo
 mov -7,d3
rwr_lo:
 cmp 7,d3
 ble rwr_hi
 mov 7,d3
rwr_hi:
 call rgb_cell,[],4
 mov d0,a2                       /* the cell id */
 mov d1,d2                       /* the point's shift */
 call wc_get,[],4
 mov d0,d1
 lsr 24,d1
 cmp RGB_TAG,d1
 beq rwr_have
 mov 0xc5000000,d0               /* untagged: a flat curve */
rwr_have:
 mov 15,d1
 asl d2,d1
 not d1
 and d1,d0
 mov d3,d1
 and 15,d1
 asl d2,d1
 or d1,d0
 mov d0,d1
 mov a2,d0
 mov 1,a0
 call stock_ui_write,[d2,d3,a2,a3],20
 mov d0,(8,sp)
 mov (4,sp),d0                   /* a mix cell (9 + p): rebuild that profile's matrix now */
 lsr 4,d0
 and 15,d0
 add -9,d0
 cmp 3,d0
 bcc rwr_out
 mov d0,d3
 call st_ptr,[],8
 cmp 0,a0
 beq rwr_out
 mov a0,a3
 call rgb_prof,[],4
 cmp d3,d0
 bne rwr_out
 call mix_refresh_b,[d2,d3,a2,a3],48
rwr_out:
 mov (8,sp),d0
 ret [d2,d3,a2,a3],32

/* The tone editors' INFO, before tone_info (hsl.s rgb_info_w; entered by calls): on the RGB row, INFO from Bl/Wh
 * steps the channel R -> G -> B -> R; tone_info then takes the page back to Hi/Sh. */
.global rgb_info_b
rgb_info_b:
 movm [d2,d3,a2,a3],(sp)
 add -8,sp                       /* a call writes its return address at (0,sp) */
 clr d3                          /* 0: OM's INFO goes on (tone_info) */
 call rgb_row,[],4
 cmp 0,d0
 beq rin_out
 mov d0,d2
 call st_ptr,[],8
 cmp 0,a0
 beq rin_out
 mov a0,a3
 call rgb_prof,[],4
 cmp 3,d0
 bcc rin_out
 cmp 2,d2
 beq rin_mix
 movbu (ST_TM,a3),d0             /* the RGB row: the next channel when INFO leaves Bl/Wh */
 cmp 0,d0
 beq rin_out
 call rin_step,[],4
 bra rin_out
rin_mix:                         /* the Mix row: INFO steps the colour on Hi/Sh (a2 = the editor, rgb_info_w) */
 movhu (122,a2),d0
 cmp 0,d0
 bne rin_out
 movbu (ST_TM,a3),d0
 cmp 0,d0
 bne rin_out
 call rin_step,[],4
 call tone_refresh,[d2,d3,a2,a3],24
 mov 1,d3
rin_out:
 mov d3,d0
 add 8,sp
 movm (sp),[d2,d3,a2,a3]
 rets
/* a3 = P: ST_CH 0 -> 1 -> 2 -> 0. call rin_step,[],4 */
rin_step:
 movbu (ST_CH,a3),d0
 inc d0
 cmp 3,d0
 bcs rin_set
 clr d0
rin_set:
 movbu d0,(ST_CH,a3)
 ret [],4

/* hsl.s tone_labels' tail (a2 = the tone view, after OM's labels and ours). When the focus moves between the tone
 * and RGB rows the editor stays, holding the other row's values: re-read them (tone_refresh, which reads through
 * ui_read and so through rgb_alias_b); entering the RGB row starts on Red. On the RGB row OM's value labels (sign,
 * digit) show the points (its view copies OM's tone values from its data model). call rgb_lbl,[d2,d3,a2,a3],24 */
.global rgb_lbl_b
rgb_lbl_b:
 call wb_on_row,[],4               /* the WB row: OM's labels hidden (wbprev.s) */
 cmp 0,d0
 beq rlb_go
 call wb_labels,[d2,d3,a2],16
 ret [d2,d3,a2,a3],24
rlb_go:
 call tl_move,[d2,d3,a2,a3],24     /* the five-value top line's places (toneline.s) */
 call st_ptr,[],8
 cmp 0,a0
 beq rlb_out
 mov a0,a3
 call rgb_row,[],4                /* 0 / 1 RGB / 2 Mix */
 mov d0,d3
 movbu (ST_RL,a3),d0
 cmp d0,d3
 beq rlb_vals
 movbu d3,(ST_RL,a3)
 cmp 0,d3
 beq rlb_reread
 clr d0
 movbu d0,(ST_CH,a3)
rlb_reread:
 mov (scr_obj),a0                /* the focused row's editor, as gfx_wheel finds it */
 cmp 0,a0
 beq rlb_vals
 mov (a0),a0
 cmp 0,a0
 beq rlb_vals
 mov (76,a0),a0
 cmp 0,a0
 beq rlb_vals
 mov (128,a0),a1                 /* a tone editor: child 1 edits one of 976..984 */
 cmp 0,a1
 beq rlb_vals
 movhu (80,a1),d0
 add -976,d0
 cmp 9,d0
 bcc rlb_vals
 mov a2,d2
 mov a0,a2
 call tone_refresh,[d2,d3,a2,a3],24
 mov d2,a2
rlb_vals:
 cmp 0,d3
 beq rlb_out
 call rlb_hint,[d2,d3],16
 call rgb_prof,[],4
 cmp 3,d0
 bcc rlb_out
 mov d0,d2
 add d0,d0
 add d0,d2
 add 976,d2                      /* Sh 978 + 3p: labels 3 / 4, Hi 976 + 3p: labels 11 / 12 (via rgb_alias_b) */
 mov d2,d0
 add 2,d0
 mov 804,d1
 call rlb_val,[d2,d3],16
 mov d2,d0
 mov 836,d1
 call rlb_val,[d2,d3],16
 mov d2,d0                       /* Mid 977 + 3p: labels 7 / 8 */
 inc d0
 mov 820,d1
 call rlb_val,[d2,d3],16
rlb_out:
 ret [d2,d3,a2,a3],24
/* The RGB / Mix rows' titles and hint (a2 = the tone view, a3 = P, d3 = 1 RGB / 2 Mix): INFO's colour step is named
 * in the hint, as the OM-3's "Color [INFO]": ST_HINT 3 + the next colour, written into IMG_HINT's blank part by
 * rgb_text. The RGB row steps the channel from Bl/Wh (tone_labels' ST_HINT 2, "Sh/Hi"); the Mix row on its one page
 * (rgb_info_b), so there the hint is IMG_HINT, and the titles Sh / Hi (strength / hue, rgb_alias_b) are blanked for
 * rgb_text's "Str" / "Hue". tone_labels writes all three labels at each update, so leaving the row restores OM's.
 * call rlb_hint,[d2,d3],16 */
rlb_hint:
 call rgb_prof,[],4
 cmp 3,d0
 bcc rlh_out
 movbu (ST_CH,a3),d2
 inc d2
 cmp 3,d2
 bcs rlh_ch
 clr d2
rlh_ch:
 add 3,d2                        /* 3 Red, 4 Green, 5 Blue */
 cmp 2,d3
 beq rlh_mix
 movbu (ST_HINT,a3),d0
 cmp 2,d0
 bne rlh_out
 movbu d2,(ST_HINT,a3)
 bra rlh_out
rlh_mix:
 movbu d2,(ST_HINT,a3)
 mov 800,d0                      /* label 2, "Sh" */
 mov IMG_BLANK,d1
 call rlb_img,[],8
 mov 832,d0                      /* label 10, "Hi" */
 mov IMG_BLANK,d1
 call rlb_img,[],8
 mov 856,d0                      /* label 16, the hint: slot 0 */
 mov IMG_HINT,d1
 call rlb_img,[],8
rlh_out:
 ret [d2,d3],16
/* a2 = the view, d0 = label offset, d1 = image: its slot 0 (label_img does nothing when unchanged). Keeps a2, a3.
 * call rlb_img,[],8 */
rlb_img:
 mov a2,a0
 add d0,a0
 mov (a0),a0
 cmp 0,a0
 beq rli_out
 clr d0
 call label_img,[d2,a2],12
rli_out:
 ret [],8

/* gfx_tone's last step (a2 = the paint context), in place of hsl.s tone_text: a colour name in the hint for ST_HINT
 * 3..5 (rlb_hint), else tone_text's Bl/Wh / Sh/Hi; then on the Mix row "Str" / "Hue" where OM's Sh / Hi titles were.
 * call rgb_text,[d2,d3,a2,a3],48 */
.global rgb_text
rgb_text:
 call pg_name,[d2,d3,a2,a3],24     /* the row's title, top right (v0.3.0-dev12) */
 call wb_on_row,[],4               /* the WB row: only the column's marks (wb_preview drew the page) */
 cmp 0,d0
 beq rt_go
 call cp_stars,[d2,d3,a2,a3],48
 ret [d2,d3,a2,a3],48
rt_go:
 call tl_extra,[d2,d3,a2,a3],36    /* the top line's two other values, grey (toneline.s) */
 call cp_stars,[d2,d3,a2,a3],48    /* the column's "*" marks (stars.s) */
 call st_ptr,[],8
 cmp 0,a0
 beq rt_out
 movbu (ST_HINT,a0),d0
 add -3,d0
 cmp 3,d0
 bcc rt_tone
 mov d0,d1                       /* 12 bytes a name (hint_names) */
 add d0,d0
 add d1,d0
 asl2 d0
 mov hint_names,a1
 add d0,a1
 mov 290,d0                      /* as tone_text: IMG_HINT's blank 62 px start at 296 */
 mov 426,d1
 mov 68,d2
 call tx_draw,[d2,d3,a2,a3],44
 bra rt_titles
rt_tone:
 call tone_text,[d2,d3,a2,a3],48
rt_titles:
 call rgb_row,[],4
 cmp 2,d0
 bne rt_out
 call rgb_prof,[],4
 cmp 3,d0
 bcc rt_out
 mov text_str,a1
 mov 418,d0
 mov 84,d1
 mov 46,d2
 call tx_draw,[d2,d3,a2,a3],44
 mov text_hue,a1
 mov 600,d0
 mov 84,d1
 mov 46,d2
 call tx_draw,[d2,d3,a2,a3],44
rt_out:
 ret [d2,d3,a2,a3],48
/* The row's title at the top right, where the wheel page shows "Saturation" (hsl.s paint_axis: tx_draw, y 16, a box
 * 199 wide, centred about x 602 in OM-Emu; here 300 wide about the same centre: "WB Compensation" is wider): "Tone Curve", "RGB Curves", "Color Mix" or "WB Compensation" on Color
 * Profile 1..3 (owner, 2026-12-02: some rows had no name anywhere). a2 = the paint context.
 * call pg_name,[d2,d3,a2,a3],24 */
NAME_X = 452
NAME_Y = 16
NAME_W = 300
NAME_WB_X = 466
pg_name:
 call rgb_prof,[],4
 cmp 3,d0
 bcc pn_out
 call wb_on_row,[],4
 cmp 0,d0
 beq pn_rgb
 mov name_wb1,a1                 /* OM's text call cuts a line at about 208 px: two parts */
 mov NAME_WB_X,d0
 mov NAME_Y,d1
 mov 40,d2
 call tx_draw,[d2,d3,a2,a3],44
 mov name_wb2,a1
 mov NAME_WB_X+40,d0
 mov NAME_Y,d1
 mov 208,d2
 call tx_draw,[d2,d3,a2,a3],44
 bra pn_out
pn_rgb:
 call rgb_row,[],4
 mov name_tone,a1
 cmp 1,d0
 bcs pn_draw
 mov name_rgb,a1
 beq pn_draw
 mov name_mix,a1
pn_draw:
 mov NAME_X,d0
 mov NAME_Y,d1
 mov NAME_W,d2
 call tx_draw,[d2,d3,a2,a3],44
pn_out:
 ret [d2,d3,a2,a3],24
.balign 2
name_tone:
 .short 'T','o','n','e',' ','C','u','r','v','e',0
name_rgb:
 .short 'R','G','B',' ','C','u','r','v','e','s',0
name_mix:
 .short 'C','o','l','o','r',' ','M','i','x',0
name_wb1:
 .short 'W','B',0
name_wb2:
 .short 'C','o','m','p','e','n','s','a','t','i','o','n',0
.balign 2
text_str:
 .short 'S','t','r',0
text_hue:
 .short 'H','u','e',0
hint_names:                      /* IMG_HINT's blank part is 62 px: "Green" is 70 */
 .short 'R','e','d',0,0,0
 .short 'G','r','n',0,0,0
 .short 'B','l','u','e',0,0

/* a2 = view, d0 = tone id, d1 = the sign label's offset (the digit's follows): the value ui_read gives, with OM's
 * image indices (sign 0 for 0, 1 for +, 2 for -; digit |v|), as hsl.s tl_val. call rlb_val,[d2,d3],16 */
rlb_val:
 mov d1,d3
 call ui_read,[d2,d3,a2,a3],24
 mov d0,d2
 clr d0
 cmp 0,d2
 beq rlv_s
 mov 1,d0
 cmp 0,d2
 bgt rlv_s
 mov 2,d0
rlv_s:
 mov a2,a0
 add d3,a0
 mov (a0),a0
 call label_index,[d2,a2],12
 mov d2,d0
 cmp 0,d0
 bge rlv_d
 not d0
 inc d0
rlv_d:
 mov a2,a0
 add d3,a0
 mov (4,a0),a0
 call label_index,[d2,a2],12
 ret [d2,d3],16

/* gfx_tone (gfx.s), after it read the profile's values into its frame (a0 = that frame: (8) Sh, (12) Mid, (16) Hi,
 * (44) Black, (48) White; a2 = the paint context): on the RGB row the channel's five points instead, and its name
 * at the top left of the box. call rgb_gvals,[d2,d3,a2,a3],40 */
.global rgb_gvals
rgb_gvals:
 call rgb_gpts,[d2,d3,a2,a3],40
 cmp 0,d0
 beq rgb_gv_out
 mov d1,d0                       /* "Red" / "Green" / "Blue" */
 asl 3,d0
 add d1,d0
 add d1,d0
 add d1,d0
 add d1,d0                       /* 12 bytes a name */
 mov rgv_names,a1
 add d0,a1
 mov 200,d0
 mov 108,d1
 mov 80,d2
 call tx_draw,[d2,d3,a2,a3],44
rgb_gv_out:
 ret [d2,d3,a2,a3],40

/* The values part of rgb_gvals, also for gpu.s gpu_tone (2026-11-29): a0 as there (only (8), (12), (16), (44), (48)
 * written) -> d0 = 0 not the RGB / Mix row, 1 RGB, 2 Mix; d1 = the channel 0..2. call rgb_gpts,[d2,d3,a2,a3],40 */
.global rgb_gpts
rgb_gpts:
 mov a0,a3
 call rgb_row,[],4
 cmp 0,d0
 beq rgv_out
 mov d0,(20,sp)                  /* the row's kind */
 call rgb_prof,[],4
 cmp 3,d0
 bcc rgv_out
 mov d0,d2
 add d0,d0
 add d0,d2                       /* 3p */
 call st_ptr,[],8
 cmp 0,a0
 beq rgv_out
 movbu (ST_CH,a0),d0
 cmp 3,d0
 bcs rgv_ch
 clr d0
rgv_ch:
 mov d0,(4,sp)
 add d0,d2
 asl 4,d2
 or 0x8000,d2                    /* pseudo id of point 0 */
 mov (20,sp),d0
 cmp 2,d0
 bne rgv_rgb
 clr d0                          /* the Mix row: a straight line, and the colour's name */
 mov d0,(44,a3)
 mov d0,(8,a3)
 mov d0,(12,a3)
 mov d0,(16,a3)
 mov d0,(48,a3)
 bra rgv_name
rgv_rgb:
 mov d2,(12,sp)                  /* pseudo id */
 clr d0
 mov d0,(16,sp)                  /* point */
rgv_pt:
 mov (12,sp),a0
 call rgb_rd_b,[],4              /* may change d2, d3 */
 mov (16,sp),d1
 mov rgv_slot,a1
 movbu (d1,a1),d1
 mov a3,a0
 add d1,a0
 mov d0,(a0)
 mov (12,sp),d0
 inc d0
 mov d0,(12,sp)
 mov (16,sp),d0
 inc d0
 mov d0,(16,sp)
 cmp 5,d0
 bcs rgv_pt
rgv_name:
 mov (4,sp),d1
 mov (20,sp),d0
 ret [d2,d3,a2,a3],40
rgv_out:
 clr d0
 ret [d2,d3,a2,a3],40
rgv_slot:                       /* points 0..4 -> Black, Sh, Mid, Hi, White */
 .byte 44, 8, 12, 16, 48
.balign 2
rgv_names:
 .short 'R','e','d',0,0,0
 .short 'G','r','e','e','n',0
 .short 'B','l','u','e',0,0

/* ---- The Split toning pages' strength text (moved from hsl.s .ext5, 2026-11-28, for the RGB row's room) ----
 * the strength 0..10 of the colour under the cursor, as text under the title. OM's value label has pictures for
 * -5..+5 only and shows the editor's own position there (strength - 5); it is not pushed out of its range. a2 =
 * tx_draw's context, d3 = axis. call paint_strength,[d2,d3,a2,a3],24 (hsl.s stub) */
.global paint_strength_b
paint_strength_b:
 cmp 3,d3
 bcs ps_out
 cmp 6,d3                        /* Balance: OM's label shows it (-5..+5) */
 beq ps_out
 mov 111,d0
 call stock_get,[],4
 add -54,d0
 cmp 3,d0
 bcc ps_out
 mov d0,d2                       /* p */
 mov 2201,d0                     /* the cursor: 928 + 12p + k, else colour 1 */
 add d2,d0
 call stock_get,[],4
 add -928,d0
 mov 12,d1
 mul d2,d1
 sub d1,d0
 cmp 12,d0
 bcs ps_k
 clr d0
ps_k:
 mov d0,a3                       /* k */
 mov d3,d0                       /* the tint cell: tint_ids[3 (axis - 3) + p] */
 add -3,d0
 mov d0,d1
 add d1,d0
 add d1,d0
 add d2,d0
 add d0,d0
 mov tint_ids,a0
 add d0,a0
 movhu (a0),d0
 call stock_get,[],4
 extbu d0
 mov d0,d1
 and 15,d1
 mov a3,a0
 cmp a0,d1
 bne ps_zero
 lsr 4,d0
 cmp 11,d0
 bcs ps_text
ps_zero:
 clr d0
ps_text:
 mov d0,d1                       /* 6 bytes a string */
 add d1,d0
 add d1,d0
 add d0,d0
 mov strength_text,a1
 add d0,a1
 mov 600,d0
 mov 56,d1
 mov 60,d2
 call tx_draw,[d2,d3,a2,a3],44
ps_out:
 ret [d2,d3,a2,a3],24
.balign 2
strength_text:
 .short '0',0,0, '1',0,0, '2',0,0, '3',0,0, '4',0,0, '5',0,0
 .short '6',0,0, '7',0,0, '8',0,0, '9',0,0, '1','0',0

/* ---- The colour wheel's selected-colour swatch (moved from hsl.s .ext9, 2026-11-28, for Sharpness's room) ----
 * a2 = the colour view, a3 = its paint context (from paint_axis, armed, after gfx_wheel). OM's selected-colour swatch
 * (view label 4, +808) has 8 images for the OM-1 / OM-3 wheel: 7 colours and "All" (slot 7). With E148's 12 colours
 * it repeated every second colour (owner, 2026-11-20). Its colour slots 0..6 get the blank IMG_BLANK and the selected
 * colour's swatch is drawn here, as OM's: frame in palette 7, 22 x 22 at (586, 90), fill 20 x 20 in the wheel's colour
 * (gtab_col). "All" stays OM's. call wheel_swatch,[d2,d3,a2,a3],28 (hsl.s stub) */
IMG_BLANK = 0x3e83
.global wheel_swatch_b
wheel_swatch_b:
 mov (808,a2),a2                 /* not 0: paint_axis checked it */
 clr d3
ws_loop:
 mov a2,a0
 mov d3,d0
 mov IMG_BLANK,d1
 call label_img,[d2,a2],12
 inc d3
 cmp 7,d3
 bcs ws_loop
ws_draw:
 mov (scr_obj),a0                /* the colour editor, as gfx_wheel finds it */
 cmp 0,a0
 beq ws_out
 mov (a0),a0
 cmp 0,a0
 beq ws_out
 mov (76,a0),a0
 cmp 0,a0
 beq ws_out
 movhu (120,a0),d0
 cmp 13,d0
 bne ws_out
 movhu (122,a0),d0               /* 1..12, 0 = all */
 add -1,d0
 cmp 12,d0
 bcc ws_out
 mov gtab_col,a0
 add d0,a0
 movbu (a0),d0
 mov d0,(4,sp)
 mov a3,a2                       /* gfx_bar's context */
 mov 7,d0                        /* frame */
 clr d1
 call ws_box,[d2,d3,a2,a3],28
 mov (4,sp),d0                   /* fill, 1 px in */
 mov 1,d1
 call ws_box,[d2,d3,a2,a3],28
ws_out:
 ret [d2,d3,a2,a3],28
/* a2 = context, d0 = colour, d1 = inset k: block (586 + k, 90 + k), 22 - 2k
 * square. call ws_box,[d2,d3,a2,a3],28 */
ws_box:
 mov d1,d2
 mov a2,a0
 call pen_color,[d2,d3,a2,a3],16
 mov 22,d3
 sub d2,d3
 sub d2,d3
 mov 586,d0
 add d2,d0
 mov 90,d1
 add d2,d1
 mov d3,d2
 call gfx_bar,[d2,d3,a2,a3],28
 ret [d2,d3,a2,a3],28


/* ---- The Sharpness slider's dot on a Color Profile (hsl.s sharp_knob, 2026-11-28, emulator only) ----
 * By jmp in the knob function's frame (0x60e4a9d0..; locals at 4..20, its calls use (0,sp)), in place of its 5-step
 * x: a2 = the value, a3 = the minimum, d2 = the knob's base x, (12,sp) -> the row's item, (8,sp) the widget data.
 * OM's 5-step scale is 125 px a step (-2..+2 fill the bar). Sharpness on a Color Profile goes -5..+2 (hsl.s
 * sharp_values), so it gets 50 px a step: -5..+5 over the same bar, as the 11-step labels (sharp_go), and -5 is the
 * bar's left end (the "-" mark dims there). Back at sharp_knob_back with a0 = (8,sp). */
.global sharp_knob_b
sharp_knob_b:
 call gpu_keep,[d2,d3,a2,a3],24  /* GPU: keep the Color Creator background on this row (gpu.s; v0.3.0-dev11) */
 mov (12,sp),a0
 movhu (a0),d0
 cmp 7,d0                        /* Sharpness */
 bne sk_five
 call st_ptr,[],8                /* P, or 0 */
 cmp 0,a0
 beq sk_five
 movbu (ST_P,a0),d0              /* the profile of the last refresh (mix_refresh_b), 3.. none */
 cmp 3,d0
 bcc sk_five
 mov -5,d0
 mov d0,a3
 mov a2,d0
 .byte 0xf9,0x00,0x32            /* udf00 50,d0: d0 *= 50 */
 bra sk_add
sk_five:
 mov a2,d0
 .byte 0xf9,0x00,0x7d            /* udf00 125,d0: OM's own */
sk_add:
 add d0,d2
 mov (8,sp),a0
 jmp sharp_knob_back
