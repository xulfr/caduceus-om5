/* Caduceus for OM-5 Mark II (E148 1.1): GPU probe g1, the card block's half (the flashed half: firmware/om5ii/gpu.s).
 * NOT tested on a camera; exercised in OM-Emu, which does not run the camera's second CPU
 * (research/OM5II-GPU-PROBE-G1-2026-11-29.md).
 *
 * The OpenVG thunks below follow OMKit's src/platform/om5m2/fw1100/thunks.s and fw.ld (necrostaz/omkit at cc55893,
 * Copyright 2026 The OMKit Authors, Apache License 2.0): the firmware entries past their movm / add, called with the
 * registers and frames of the firmware's own call sites. Rewritten for this block by xulfr and contributors.
 *
 * The shared block, gpu_sh_u (layout.ld), uncached view only. Words (cardblock/c/gpu_wheel.c uses the same):
 *   0 magic "GPU1": written last by gpu_init, only with OM5MOD\GPU.ON and every fingerprint good; boot.s clears it
 *   1 mode: 0 off, 1 probe g1 (the wheel and calibration marks over today's CPU wheel), 2 the GPU wheel only
 *   2 the renderer's entry (gw_draw), 3 sequence (odd while written), 4..6 the 12 values + 7, 7 cursor | axis << 16,
 *   8 frames drawn, 9 frames failed, 10 renderer calls, 11 the GUI state it saw, 12 the switch's mode (1 or 2),
 *   13 gpu_item / gpu_tone calls, 14 those that ordered the drawing,
 *   16..28 the tone curve: its height 0..192 at 49 columns (gfx_curve, the CPU curve's own), a byte each.
 * Modes: 1 / 2 the wheel (with the calibration marks / alone), 3 / 4 the tone curve (the same). */
.section .text,"ax"
GPU_MAGIC = 0x31555047
SH_MAGIC = 0
SH_MODE = 4
SH_ENTRY = 8
SH_SEQ = 12
SH_VALS = 16
SH_CUR = 28
SH_WANT = 48
SH_ITEMS = 52
SH_ORDERS = 56
SH_CURVE = 64
SH_WORDS = 32
TONE_ROW = 3                    /* hsl.s: the tone row's list index (SPLIT_ROW 2, RGB_ROW 4) */
PANEL_ROWS = 1068               /* hsl.s st_split: the panel's state byte per row, 3 focused, 4 changed */

/* The firmware's OpenVG 1.1 / EGL entries (vg_*, c3d_swap) are layout.ld symbols: an address set with `=` here
 * would assemble into a call's displacement as it is, not relative to the call (found on the OM-Emu bench). */

/* ---- CPU 1: called by gpu_wheel.s (GCC: arguments d0, d1, then the caller's (12,sp), (16,sp); d2..a3 kept).
 * The `add -4,sp` keeps our own return address at (0,sp) from the call's. */
.global _cb_vg_create_path
_cb_vg_create_path:             /* () -> vgCreatePath(0, VG_PATH_DATATYPE_S_16, 0.25f, 0.0f, 352, 640, ALL) */
 add -16,sp
 mov 352,d0
 mov d0,(4,sp)
 mov 640,d0
 mov d0,(8,sp)
 mov 0xfff,d0
 mov d0,(12,sp)
 clr d0
 mov 1,d1
 mov 0x3e800000,a0
 mov 0,a1
 call vg_create_path,[d2,d3,a2,a3],36
 add 16,sp
 rets

.global _cb_vg_clear_path
_cb_vg_clear_path:              /* (path, caps) */
 add -4,sp
 call vg_clear_path,[d2,d3],12
 add 4,sp
 rets

.global _cb_vg_append
_cb_vg_append:                  /* (path, nseg, *seg, *data): d0, d1, a0, a1 */
 mov (12,sp),a0
 mov (16,sp),a1
 add -4,sp
 call vg_append,[d2,d3,a2,a3],28
 add 4,sp
 rets

.global _cb_vg_draw_path
_cb_vg_draw_path:               /* (path, modes) */
 add -4,sp
 call vg_draw_path,[d2,d3,a2,a3],32
 add 4,sp
 rets

.global _cb_vg_destroy_path
_cb_vg_destroy_path:
 add -4,sp
 call vg_destroy_path,[d2],8
 add 4,sp
 rets

.global _cb_vg_create_paint
_cb_vg_create_paint:
 add -4,sp
 call vg_create_paint,[],4
 add 4,sp
 rets

.global _cb_vg_set_color
_cb_vg_set_color:               /* (paint, rgba) */
 add -4,sp
 call vg_set_color,[d2,d3],12
 add 4,sp
 rets

.global _cb_vg_set_paint
_cb_vg_set_paint:               /* (paint, modes) */
 add -4,sp
 call vg_set_paint,[d2,d3],12
 add 4,sp
 rets

.global _cb_vg_destroy_paint
_cb_vg_destroy_paint:
 add -4,sp
 call vg_destroy_paint,[d2],8
 add 4,sp
 rets

.global _cb_vg_seti
_cb_vg_seti:                    /* (type, value) */
 add -4,sp
 call vg_seti,[d2,d3],12
 add 4,sp
 rets

.global _cb_vg_setfv
_cb_vg_setfv:                   /* (type, count, *values): d0, d1, a0 */
 mov (12,sp),a0
 add -4,sp
 call vg_setfv,[d2,d3,a2],16
 add 4,sp
 rets

.global _cb_vg_setf
_cb_vg_setf:                    /* (type, value bits) */
 add -4,sp
 call vg_setf,[d2,d3],12
 add 4,sp
 rets

.global _cb_vg_load_identity
_cb_vg_load_identity:
 add -4,sp
 call vg_load_identity,[],4
 add 4,sp
 rets

.global _cb_vg_clear
_cb_vg_clear:                   /* (x, y, w, h): d0, d1, a0, a1 */
 mov (12,sp),a0
 mov (16,sp),a1
 add -4,sp
 call vg_clear,[d2,d3,a2,a3],28
 add 4,sp
 rets

.global _cb_c3d_swap
_cb_c3d_swap:
 add -4,sp
 call c3d_swap,[],4
 add 4,sp
 rets

/* ---- CPU 0, from gpu.s gv_init (boot.s cb_load, the block just accepted; entered by calls). Once per power-on:
 * every firmware entry the renderer calls must start as in E148 1.1 (OMKit's fingerprints, 8 bytes each, read a byte
 * at a time: most entries are odd); then OM5MOD\GPU.ON switches the probe on, its first byte '2' for the GPU wheel
 * alone. Only then is the shared block cleared and its magic written, last. */
.global gpu_init
gpu_init:
 movm [d2,d3,a2,a3],(sp)
 add -12,sp
 mov gi_prints,a2
 mov GI_N,d3
gi_entry:
 mov (a2),a0
 add 4,a2
 mov 8,d2
gi_byte:
 movbu (a0),d0
 movbu (a2),d1
 cmp d1,d0
 bne gi_out
 inc a0
 inc a2
 add -1,d2
 bne gi_byte
 add -1,d3
 bne gi_entry
 mov gi_path,a0
 mov gi_mode,a1
 call fopen,[],4
 cmp 0,a0
 beq gi_out
 mov a0,(4,sp)
 clr d0
 mov d0,(8,sp)
 mov a0,a1
 mov sp,a0
 add 8,a0
 mov 1,d0
 mov 1,d1
 call fread,[d2,d3,a2,a3],24
 mov (4,sp),a0
 call fclose,[d2,a2,a3],16
 mov 1,d2                        /* the mode: '2' -> 2, anything else (or an empty file) -> 1 */
 movbu (8,sp),d0
 cmp 0x32,d0
 bne gi_clear
 mov 2,d2
gi_clear:
 mov gpu_sh_u,a0
 mov SH_WORDS,d1
 clr d0
gi_zero:
 mov d0,(a0)
 add 4,a0
 add -1,d1
 bne gi_zero
 mov gpu_sh_u,a0
 mov d2,(SH_WANT,a0)
 mov _gw_draw,d0
 mov d0,(SH_ENTRY,a0)
 mov GPU_MAGIC,d0
 mov d0,(SH_MAGIC,a0)
gi_out:
 ret [d2,d3,a2,a3],28

/* ---- CPU 0, the GUI task: from gpu.s gv_item after OM's handler of item 5374 (entered by calls, a0 = the panel).
 * With the probe on and the colour editor on a wheel axis (Saturation, Hue, Lightness): publish the 12 values on the
 * active axis (as gfx_wheel reads them: ui_read, -7..+7), the selected colour and the axis, then give the panel the
 * Color Creator "background" as OMKit's _drv_item_vivid does (panel + 4278: +8 = 0, +9 = 0, +10 = 0xfff8, +12 = 1;
 * panel + 17 = 1), so the GUI orders the Color Creator drawing: START now, an order per redraw, END on leaving. Its
 * Reset hint (+8) is 0: our page shows its own. Otherwise (the Split toning row, another axis) mode 0 and those
 * panel bytes 0, as OM's handler leaves them. Without the probe nothing at all is written.
 * Frame: (4..15,sp) the values; (16,sp) the panel. */
.global gpu_item
gpu_item:
 movm [d2,d3,a2,a3],(sp)
 add -20,sp
 mov a0,(16,sp)
 mov gpu_sh_u,a2
 mov (SH_MAGIC,a2),d0
 cmp GPU_MAGIC,d0
 bne gu_out
 mov (SH_ITEMS,a2),d0
 inc d0
 mov d0,(SH_ITEMS,a2)
 mov (scr_obj),a0                /* the colour editor, as gfx_wheel finds it */
 cmp 0,a0
 beq gu_off
 mov (a0),a0
 cmp 0,a0
 beq gu_off
 mov (76,a0),a3
 cmp 0,a3
 beq gu_off
 movhu (120,a3),d0
 cmp 13,d0
 bne gu_off
 call st_split,[],4              /* the Split toning row is this item too, and OM's handler runs before its axis */
 cmp 0,d0                        /* changes: ask the panel's focused row (hsl.s st_split) */
 bne gu_off
 call st_axis,[],12
 cmp 3,d0                        /* Split toning and up: the CPU drawing */
 bcc gu_off
 clr d2
gu_val:
 mov d2,d0
 asl2 d0
 mov a3,a0
 add d0,a0
 mov (128,a0),a0
 cmp 0,a0
 beq gu_off
 movhu (80,a0),d0
 mov d0,d1
 sub 928,d1
 cmp 48,d1
 bcc gu_off
 call ui_read,[d2,d3,a2,a3],24
 cmp -7,d0
 bge gu_lo
 mov -7,d0
gu_lo:
 cmp 7,d0
 ble gu_hi
 mov 7,d0
gu_hi:
 add 7,d0
 mov sp,a0
 add d2,a0
 movbu d0,(4,a0)
 inc d2
 cmp 12,d2
 bcs gu_val
 movhu (122,a3),d3               /* the selected colour 1..12, 0 = all -> 0..11, 255 */
 add -1,d3
 cmp 12,d3
 bcs gu_cur
 mov 255,d3
gu_cur:
 call st_axis,[],12
 asl 16,d0
 or d0,d3
 mov (SH_SEQ,a2),d0              /* publish: odd while written */
 inc d0
 mov d0,(SH_SEQ,a2)
 mov (4,sp),d0
 mov d0,(SH_VALS,a2)
 mov (8,sp),d0
 mov d0,(SH_VALS + 4,a2)
 mov (12,sp),d0
 mov d0,(SH_VALS + 8,a2)
 mov d3,(SH_CUR,a2)
 mov (SH_WANT,a2),d0
 mov d0,(SH_MODE,a2)
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
gu_order:                        /* (also gpu_tone, in the same frame) */
 mov (SH_ORDERS,a2),d0
 inc d0
 mov d0,(SH_ORDERS,a2)
 mov (16,sp),a0                  /* the panel's background */
 mov a0,a1
 add 4278,a1
 clr d0
 movbu d0,(8,a1)
 movbu d0,(9,a1)
 mov 0xfff8,d0
 movhu d0,(10,a1)
 mov 1,d0
 movbu d0,(12,a1)
 movbu d0,(17,a0)
 bra gu_out
gu_off:                          /* mode 0, and the panel's background as OM leaves it for this item (all 0), so the */
 clr d0                          /* GUI ends the Color Creator drawing it started on the wheel row */
 mov d0,(SH_MODE,a2)
 mov (16,sp),a0
 mov a0,a1
 add 4278,a1
 movbu d0,(8,a1)
 movbu d0,(9,a1)
 movhu d0,(10,a1)
 movbu d0,(12,a1)
 movbu d0,(17,a0)
gu_out:
 ret [d2,d3,a2,a3],36

/* ---- CPU 0, the GUI task: from gpu.s gv_tone after OM's handler of item 5375 (entered by calls, a0 = the panel).
 * The tone editor is item 5375 on four rows (tone, RGB curves, Color Mix, WB); only the tone row gets the GPU curve.
 * There, with the probe on: the curve's 49 heights exactly as the CPU page computes them (gfx.s tone_vals and
 * gfx_curve), published under the sequence, mode 3 / 4 (the switch's 1 / 2 + 2), and the panel's background as
 * gpu_item writes it. Elsewhere mode 0 and the background bytes 0. Same frame as gpu_item; (20..63,sp) the values.
 * call: entered by calls */
.global gpu_tone
gpu_tone:
 movm [d2,d3,a2,a3],(sp)
 add -20,sp
 mov a0,(16,sp)
 mov gpu_sh_u,a2
 mov (SH_MAGIC,a2),d0
 cmp GPU_MAGIC,d0
 bne gu_out
 mov (SH_ITEMS,a2),d0
 inc d0
 mov d0,(SH_ITEMS,a2)
 movbu (PANEL_ROWS+TONE_ROW,a0),d0  /* the tone row focused (3) or changed while focused (4) */
 add -3,d0
 cmp 2,d0
 bcc gu_off
 add -44,sp                      /* the values, as gfx_tone holds them, at (4..47,sp) */
 mov sp,a0
 add 4,a0
 call tone_vals,[d2,d3,a2,a3],24
 cmp 0,d0
 beq gt_off
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 mov sp,a3                       /* gfx_curve: a3 = the values */
 add 4,a3
 clr d2
gt_h:
 mov d2,d0
 call gfx_curve,[d2,d3],16
 mov a2,a0
 add d2,a0
 movbu d0,(SH_CURVE,a0)
 inc d2
 cmp 49,d2
 bcs gt_h
 mov (SH_WANT,a2),d0
 add 2,d0
 mov d0,(SH_MODE,a2)
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 add 44,sp
 bra gu_order
gt_off:
 add 44,sp
 bra gu_off

/* The GPU mode as gfx_wheel / gfx_tone need it (a2 kept): d0 = 2 when the GPU wheel replaces the CPU one, 4 when the
 * GPU curve replaces the CPU one; 0 without the probe. call gpu_alone,[],4 */
.global gpu_alone
gpu_alone:
 mov gpu_sh_u,a0
 mov (SH_MAGIC,a0),d0
 cmp GPU_MAGIC,d0
 bne ga_no
 mov (SH_MODE,a0),d0
 ret [],4
ga_no:
 clr d0
 ret [],4

gi_path:
 .asciz "C:\\OM5MOD\\GPU.ON"
gi_mode:
 .asciz "rb"
/* OMKit's fingerprints (editor.c drv_edp_install): the first 8 bytes of each entry the renderer calls */
.balign 4
gi_prints:
 .long vg_create_path
 .byte 0x93, 0x87, 0x82, 0x96, 0xcd, 0x55, 0xf6, 0x00
 .long vg_clear_path
 .byte 0x87, 0x82, 0xcd, 0x29, 0xf6, 0x00, 0x04, 0xb0
 .long vg_append
 .byte 0x93, 0x87, 0x82, 0x96, 0xcd, 0x89, 0xf5, 0x00
 .long vg_draw_path
 .byte 0x46, 0x0c, 0x83, 0xcd, 0x67, 0xf4, 0x00, 0x04
 .long vg_destroy_path
 .byte 0x82, 0xcd, 0x0e, 0xf6, 0x00, 0x04, 0xb0, 0x00
 .long vg_create_paint
 .byte 0xcd, 0x21, 0xf4, 0x00, 0x04, 0x00, 0xb0, 0x00
 .long vg_set_color
 .byte 0x87, 0x82, 0xcd, 0xa0, 0xf3, 0x00, 0x04, 0xb0
 .long vg_set_paint
 .byte 0x87, 0x82, 0xcd, 0xd7, 0xf3, 0x00, 0x04, 0xb0
 .long vg_destroy_paint
 .byte 0x82, 0xcd, 0x07, 0xf4, 0x00, 0x04, 0xb0, 0x00
 .long vg_seti
 .byte 0x87, 0x82, 0xcd, 0x4b, 0xfe, 0x00, 0x04, 0xb0
 .long vg_setfv
 .byte 0x92, 0x87, 0x82, 0xcd, 0x2e, 0xfe, 0x00, 0x04
 .long vg_load_identity
 .byte 0xcd, 0x2d, 0xff, 0x00, 0x04, 0xb0, 0x00, 0xc8
 .long vg_clear
 .byte 0x93, 0x46, 0x08, 0x83, 0xf1, 0xd6, 0xcd, 0x84
 .long c3d_swap
 .byte 0xfc, 0xa0, 0x44, 0x47, 0x5b, 0x62, 0xfc, 0xa1
 .long vg_setf
 .byte 0x87, 0x82, 0xcd, 0x67, 0xfe, 0x00, 0x04, 0xb0
 .long item_vivid_fw
 .byte 0x43, 0x18, 0x47, 0x14, 0x00, 0x42, 0x24, 0x42
GI_N = 16
