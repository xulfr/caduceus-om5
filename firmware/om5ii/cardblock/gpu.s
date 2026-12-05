/* Caduceus for OM-5 Mark II (E148 1.1): GPU probe g1, the card block's half (the flashed half: firmware/om5ii/gpu.s).
 * NOT tested on a camera; exercised in OM-Emu, which does not run the camera's second CPU
 * (research/OM5II-GPU-PROBE-G1-2026-11-29.md).
 *
 * The OpenVG thunks below follow OMKit's src/platform/om5m2/fw1100/thunks.s and fw.ld (necrostaz/omkit at cc55893,
 * Copyright 2026 The OMKit Authors, Apache License 2.0): the firmware entries past their movm / add, called with the
 * registers and frames of the firmware's own call sites. Rewritten for this block by xulfr and contributors.
 *
 * The shared block, gpu_sh_u (layout.ld), uncached view only. Words (cardblock/c/gpu_wheel.c uses the same):
 *   0 magic "GPU1": written last by gpu_init, unless GPU.TXT says 0 (dev14: on without a file), every fingerprint good; boot.s clears it
 *   1 mode: 0 off, 1 probe g1 (the wheel and calibration marks over today's CPU wheel), 2 the GPU wheel only
 *   2 the renderer's entry (gw_draw), 3 sequence (odd while written), 4..6 the 12 values + 7, 7 cursor | axis << 16,
 *   8 frames drawn, 9 frames failed, 10 renderer calls, 11 the GUI state it saw, 12 the switch's mode (1 or 2),
 *   13 gpu_item / gpu_tone calls, 14 those that ordered the drawing,
 *   16..28 the tone curve: its height 0..192 at 49 columns (gfx_curve, the CPU curve's own), a byte each.
 * Modes: 1 / 2 the wheel (with the calibration marks / alone), 3 / 4 the tone / RGB curve, 5 / 6 Color Mix,
 * 7 / 8 Split toning, 9 / 10 WB Compensation, 11 / 12 blank (gpu_keep: the slider rows). */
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
WHEEL_ROW = 1                   /* hsl.s: the colour wheel's list index */
SPLIT_ROW = 2                   /* hsl.s: the Split toning row (item 5374 too) */
MIX_TAG = 0xc5                  /* mix.s */
MIX_ROW = 5                     /* hsl.s: the Color Mix row */
RGB_ROW = 4                     /* hsl.s: the RGB curves row */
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
 * at a time: most entries are odd); then the switch file (OM5MOD\GPU.TXT, or the older OM5MOD\GPU.ON): since dev14
 * none means on (2, the GPU drawings alone); its first byte '0' off (no magic: the CPU drawings, for debugging), '1'
 * the diagnostic mode, anything else 2. Only then is the shared block cleared and its magic written, last. */
.global gpu_init
gpu_init:                        /* frame: (4,sp) the step, (8,sp) the file, (12,sp) the byte read */
 movm [d2,d3,a2,a3],(sp)
 add -16,sp
 mov GI_RAN,d0                   /* diagnostics: how far this got (gpu_status shows it on the wheel page) */
 call gi_diag,[],4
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
 bne gi_badprint
 inc a0
 inc a2
 add -1,d2
 bne gi_byte
 add -1,d3
 bne gi_entry
 mov GI_DEFAULT,d0                /* dev14: no switch file = on, the GPU drawings alone (2) */
 mov d0,(4,sp)
 clr d0
 mov d0,(12,sp)
 mov gi_path,a0
 mov gi_mode,a1
 call fopen,[],4
 cmp 0,a0
 bne gi_open
 mov gi_path_on,a0               /* the first name, kept for cards made for dev1 */
 mov gi_mode,a1
 call fopen,[],4
 cmp 0,a0
 beq gi_none
 mov GI_OK + 1,d0
 bra gi_opened
gi_open:
 mov GI_OK,d0                    /* the step to report: 30 GPU.TXT, 31 GPU.ON */
gi_opened:
 mov d0,(4,sp)
 mov a0,(8,sp)
 mov a0,a1
 mov sp,a0
 add 12,a0
 mov 1,d0
 mov 1,d1
 call fread,[d2,d3,a2,a3],24
 mov (8,sp),a0
 call fclose,[d2,a2,a3],16
 movbu (12,sp),d0                /* '0': off (debugging); '1': the diagnostic mode; anything else, or empty: 2 */
 cmp 0x30,d0
 beq gi_off
 mov 2,d2
 cmp 0x31,d0
 bne gi_clear
 mov 1,d2
 bra gi_clear
gi_none:                         /* neither file: on (2), reported as 22 (fopen keeps no register: set d2 here) */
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
 movbu (12,sp),d0                /* done: the step (30 / 31) | the byte read << 8 */
 asl 8,d0
 mov (4,sp),d1
 or d1,d0
 call gi_diag,[],4
 bra gi_out
gi_badprint:                     /* a fingerprint differs: GI_PRINT + its index (1 = the first entry) */
 mov GI_N + 1,d0
 sub d3,d0
 add GI_PRINT,d0
 call gi_diag,[],4
 bra gi_out
gi_off:                          /* GPU.TXT '0': no magic, the CPU drawings only (as before dev14 without a file) */
 mov GI_OFF,d0
 call gi_diag,[],4
gi_out:
 ret [d2,d3,a2,a3],32

/* The diagnostic record (gpu_diag_u, uncached): its tag, then d0 = the step. call gi_diag,[],4 */
GI_TAG = 0x41494447              /* "GDIA" */
GI_RAN = 1
GI_PRINT = 0x10
GI_OFF = 0x20                    /* GPU.TXT '0' (until dev13: no switch file) */
GI_DEFAULT = 0x22                /* no switch file: on, mode 2 (dev14) */
GI_OK = 0x30
gi_diag:
 mov gpu_diag_u,a0
 mov d0,(4,a0)
 mov GI_TAG,d0
 mov d0,(a0)
 ret [],4

/* ---- Diagnostics: a status line at the top of the wheel page (gfx.s gfx_wheel, a2 = the paint context, the
 * pen saved), with GPU.TXT 1 or a failed fingerprint only, so a photo shows where the GPU path stops: "i.. M.. m.. o.. r.. d.. f..":
 *   i gpu_init's step (-- never ran this power-on; 01 started; 1n fingerprint n differed; 20 off by GPU.TXT '0' (until dev13: no file); 22 on without a file (dev14);
 *     30 on from GPU.TXT, 31 from GPU.ON); M magic present (1) or not (0); m the mode now;
 *   o drawing orders the GUI task gave; r Color Creator renderer calls on CPU 1; d frames drawn; f frames failed.
 * Two hex digits each (the low byte). gs_field keeps a0, a2 and d1. Frame: (8..65,sp) the text.
 * call gpu_status,[d2,d3,a2,a3],88 */
.global gpu_status
gpu_status:                      /* shown only with GPU.TXT 1 (the diagnostic mode) or a fingerprint that differed
                                  * (v0.3.0-dev11: the owner asked for a clean page in normal use) */
 mov gpu_diag_u,a0
 mov (a0),d1
 cmp GI_TAG,d1
 bne gs_skip
 movbu (4,a0),d0                 /* gpu_init's step (the record's low byte) */
 add -GI_PRINT,d0
 cmp 16,d0
 bcs gs_show
 mov gpu_sh_u,a0
 mov (SH_MAGIC,a0),d0
 cmp GPU_MAGIC,d0
 bne gs_skip
 mov (SH_WANT,a0),d0
 cmp 1,d0
 beq gs_show
gs_skip:
 ret [d2,d3,a2,a3],88
.global gs_show
gs_show:
 mov sp,a3                       /* the text at (8,sp); gs_field writes each field's space first, at (6,sp) for */
 add 6,a3                        /* the first: (0..3,sp) holds the return address of every call made here */
 mov 0x69,d0                     /* i: the step, or "--" */
 mov gpu_diag_u,a0
 mov (a0),d1
 cmp GI_TAG,d1
 beq gs_step
 call gs_field_none,[],4
 bra gs_magic
gs_step:
 mov (4,a0),d1
 call gs_field,[],4
gs_magic:                        /* a0 = the shared block; a2 (the paint context) is kept throughout */
 mov gpu_sh_u,a0
 mov (SH_MAGIC,a0),d1
 clr d2
 cmp GPU_MAGIC,d1
 bne gs_m
 mov 1,d2
gs_m:
 mov d2,d1
 mov 0x4d,d0
 call gs_field,[],4
 mov (SH_MODE,a0),d1
 mov 0x6d,d0
 call gs_field,[],4
 mov (SH_ORDERS,a0),d1
 mov 0x6f,d0
 call gs_field,[],4
 mov (40,a0),d1                  /* SH word 10: renderer calls */
 mov 0x72,d0
 call gs_field,[],4
 mov (32,a0),d1                  /* word 8: frames drawn */
 mov 0x64,d0
 call gs_field,[],4
 mov (36,a0),d1                  /* word 9: frames failed */
 mov 0x66,d0
 call gs_field,[],4
 clr d0
 movhu d0,(a3)
 mov sp,a1
 add 8,a1
 mov 92,d0
 mov 56,d1
 mov 436,d2
 call tx_draw,[d2,d3,a2,a3],44
 ret [d2,d3,a2,a3],88

/* a3 = the text's end: " " d0 (the letter), then d1's low byte as two hex digits; a3 moved on. call gs_field,[],4 */
gs_field:
 mov 0x20,d2
 movhu d2,(a3)
 movhu d0,(2,a3)
 mov d1,d0
 lsr 4,d0
 call gs_hex,[],4
 movhu d0,(4,a3)
 mov d1,d0
 call gs_hex,[],4
 movhu d0,(6,a3)
 add 8,a3
 ret [],4
gs_field_none:                   /* " i--" */
 mov 0x20,d1
 movhu d1,(a3)
 movhu d0,(2,a3)
 mov 0x2d,d1
 movhu d1,(4,a3)
 movhu d1,(6,a3)
 add 8,a3
 ret [],4
gs_hex:                          /* d0's low nibble -> its hex digit */
 and 15,d0
 cmp 10,d0
 bcs gh_digit
 add 0x61-10,d0
 ret [],4
gh_digit:
 add 0x30,d0
 ret [],4

/* ---- CPU 0, the GUI task: keep the Color Creator background on the slider rows (v0.3.0-dev11).
 * Camera, v0.3.0-dev10: the screen flashed when the focus left a GPU row for a slider row (Color Mix down to Shading,
 * WB up to Contrast), not the other way. OM-Emu (2026-12-02): those are the moves where the GUI ends the background
 * (0x10309 at 0x608de7c7); entering a GPU row starts it (no flash). The item dispatcher (0x60e49c00..) clears the
 * panel's background block (+4278, 14 bytes) before the row's item handler and publishes it afterwards (0x60e49ea6,
 * data 278; +17 in data 277 at +16); the GUI ends the drawing when the published block is clear. A write after that
 * (pages_hook) only gives an end and a new start. So the slider rows' handler (0x60e4a94a, items 5376 / 7 / 8, the
 * Shading, Sharpness and Contrast rows) sets the block here, from its knob code (rgb_ui.s sharp_knob_b, hsl.s
 * sharp_knob; it runs on all three rows), with the blank mode (the switch's 1 / 2 + 10: the renderer only clears the
 * surface). The mode row's handler (0x60e4a60d) has no hook: the background still ends and starts there.
 * Only with the probe on, a Color Profile (1..3) and the focused row a slider row (GP_ROWS clear).
 * call gpu_keep,[d2,d3,a2,a3],24 */
GP_ROWS = 0x23f                 /* hsl.s cp_rows: the rows not kept here (mode row, wheel, Split toning, tone, RGB, Mix,
                                 * WB) */
GP_BLANK = 10
.global gpu_keep
gpu_keep:
 mov gpu_sh_u,a0
 mov (SH_MAGIC,a0),d0
 cmp GPU_MAGIC,d0
 bne gk_out
 mov 111,d0                      /* a Color Profile (1..3)? */
 call stock_get,[],4
 add -54,d0
 cmp 3,d0
 bcc gk_out
 mov (scr_obj),a0                /* the panel and its focused list index (as wbrow.s wb_on_row) */
 cmp 0,a0
 beq gk_out
 mov (4,a0),a2
 cmp 0,a2
 beq gk_out
 mov (4440,a2),a0
 cmp 0,a0
 beq gk_out
 mov (a0),a1
 mov (4,a1),a1
 calls (a1)
 exthu d0
 cmp 16,d0
 bcc gk_out
 mov GP_ROWS,d1
 lsr d0,d1
 btst 1,d1
 bne gk_out
 mov gpu_sh_u,a0
 mov (SH_SEQ,a0),d0              /* publish the blank mode: odd while written */
 inc d0
 mov d0,(SH_SEQ,a0)
 mov (SH_WANT,a0),d0
 add GP_BLANK,d0
 mov d0,(SH_MODE,a0)
 mov (SH_SEQ,a0),d0
 inc d0
 mov d0,(SH_SEQ,a0)
 mov a2,a1                       /* the panel's background, as gu_order */
 add 4278,a1
 clr d0
 movbu d0,(8,a1)
 movbu d0,(9,a1)
 mov 0xfff8,d0
 movhu d0,(10,a1)
 mov 1,d0
 movbu d0,(12,a1)
 movbu d0,(17,a2)
gk_out:
 ret [d2,d3,a2,a3],24

/* ---- CPU 0, the GUI task: from gpu.s gv_mode after OM's handler of item 111, the Picture Mode row (entered by
 * calls, a0 = the panel; dev13). With the probe on, a Color Profile (1..3) on the strip and a LOOKS.BIN bank loaded:
 * publish the slot's look for the film roll (modes 13 / 14, the switch's 1 / 2 + 12): SH_VALS the 12 name bytes as
 * the slot stores them (films.s fl_cells; the renderer shows only printable ASCII), SH_CUR the look's index (255:
 * the slot holds none) | the bank's count << 8 | p << 16; then the panel's Color Creator background as gpu_item
 * writes it, so the GUI keeps the drawing on (and no longer ends it, the flash, coming up from the wheel). Otherwise
 * mode 0 and the background as OM's handler leaves it (the dispatcher clears it): the GUI ends the drawing as
 * before. Reads only; writes the shared block and the panel's background bytes. Same frame as gpu_item. */
GM_FL_STATE = 64                /* films.s: P + 64 the bank's state (1 loaded), + 65 its count */
GM_FL_N = 65
GM_TAG = 0x464c                 /* films.s FL_TAG */
GM_ROLL = 12
.global gpu_mode
gpu_mode:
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
 call st_ptr,[],8
 cmp 0,a0
 beq gm_off
 mov a0,a3                       /* a3 = P */
 movbu (GM_FL_STATE,a3),d0
 cmp 1,d0
 bne gm_off
 mov 111,d0                      /* Color Profile p = 0..2 (111 = 54..56) */
 call stock_get,[],4
 sub 54,d0
 cmp 3,d0
 bcc gm_off
 mov d0,d3                       /* d3 = p */
 add d0,d0
 mov gm_cells,a0
 add d0,a0
 movhu (a0),d2                   /* d2 = the slot's tag cell; its name in the next three */
 mov d2,d0
 mov 1,d1
 call active_read,[d2],8
 mov d0,d1
 lsr 16,d1
 cmp GM_TAG,d1
 bne gm_none
 lsr 8,d0
 and 255,d0
 movbu (GM_FL_N,a3),d1
 cmp d1,d0
 bcs gm_have
 mov 255,d0                      /* retain the slot name if its old index left the bank */
 bra gm_have
gm_none:
 mov 255,d0
 mov d0,(12,sp)                  /* the index: none; no name */
 clr d0
 mov d0,(4,sp)
 mov d0,(8,sp)
 bra gm_pub
gm_have:
 mov d0,(12,sp)
 mov d2,d0                       /* the three name words */
 inc d0
 mov 1,d1
 call active_read,[d2],8
 mov d0,(4,sp)
 mov d2,d0
 add 2,d0
 mov 1,d1
 call active_read,[d2],8
 mov d0,(8,sp)
 mov d2,d0
 add 3,d0
 mov 1,d1
 call active_read,[d2],8
 mov d0,d2                       /* the third word in d2 */
 bra gm_pub2
gm_pub:
 clr d2
gm_pub2:
 movbu (GM_FL_N,a3),d0           /* SH_CUR: index | count << 8 | p << 16 */
 asl 8,d0
 mov (12,sp),d1
 or d1,d0
 asl 16,d3
 or d0,d3
 mov (SH_SEQ,a2),d0              /* publish: odd while written */
 inc d0
 mov d0,(SH_SEQ,a2)
 mov (4,sp),d0
 mov d0,(SH_VALS,a2)
 mov (8,sp),d0
 mov d0,(SH_VALS + 4,a2)
 mov d2,(SH_VALS + 8,a2)
 mov d3,(SH_CUR,a2)
 mov (SH_WANT,a2),d0
 add GM_ROLL,d0
 mov d0,(SH_MODE,a2)
 mov a3,d0
 mov a2,d1
 add -12,sp
 call _cam_publish,[],0
 add 12,sp
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 bra gu_order
gm_off:
 clr d0                          /* mode 0; the background bytes as the dispatcher and OM's handler leave them */
 mov d0,(SH_MODE,a2)
 bra gu_out
.balign 2
gm_cells:                        /* films.s fl_cells: a slot's tag cell, then its three name cells */
 .hword 916, 924, 972

/* ---- CPU 0, the GUI task: pages_hook, armed, after OM's layout (wbrow.s wb_page), a3 = the direct screen's
 * controller. With the Color Creator background on, OM also shows the direct screen's child 6, Color Creator's own
 * page: its "Color" / "Vivid" dial labels over our top line (camera, v0.3.0-dev3; OM-Emu: child 6 visible only
 * then). While our GPU mode is on (1..18), hide it with OM's own calls (child_get, set_visible); OM shows it again
 * for the stock Color Creator item, where gv_cc sets mode 0. call gpu_pages,[d2,d3,a2,a3],24 */
.global gpu_pages
gpu_pages:
 mov gpu_sh_u,a0
 mov (SH_MAGIC,a0),d0
 cmp GPU_MAGIC,d0
 bne gp_out
 mov (SH_MODE,a0),d0
 add -1,d0
 cmp 18,d0
 bcc gp_out
 mov a3,a0
 mov 6,d0
 call child_get,[],0
 cmp 0,a0
 beq gp_out
 clr d0
 call set_visible,[d2,d3,a2],16
gp_out:
 ret [d2,d3,a2,a3],24

/* ---- CPU 0, the GUI task: from gpu.s gv_item after OM's handler of item 5374 (entered by calls, a0 = the panel).
 * With the probe on and the colour editor on a wheel axis (Saturation, Hue, Lightness): publish the 12 values on the
 * active axis (as gfx_wheel reads them: ui_read, -7..+7), the selected colour and the axis, then give the panel the
 * Color Creator "background" as OMKit's _drv_item_vivid does (panel + 4278: +8 = 0, +9 = 0, +10 = 0xfff8, +12 = 1;
 * panel + 17 = 1), so the GUI orders the Color Creator drawing: START now, an order per redraw, END on leaving. Its
 * Reset hint (+8) is 0: our page shows its own. On the Split toning row (dev7) gu_split publishes the tints instead,
 * modes 7 / 8. Otherwise mode 0 and those panel bytes 0, as OM's handler leaves them. Without the probe nothing at all is written.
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
 mov (16,sp),a0                  /* the wheel row focused (3) or changed while focused (4)? The Split toning row is */
 movbu (PANEL_ROWS+WHEEL_ROW,a0),d0  /* this item too, and OM's handler runs before our pages switch the axis, in */
 add -3,d0                       /* either direction (camera, v0.3.0-dev3: no drawing coming up from Split toning; */
 cmp 2,d0                        /* OM-Emu: the axis still 3 there). So the panel's row bytes decide */
 bcc gu_split
 mov (scr_obj),a0                /* the colour editor, as gfx_wheel finds it */
 cmp 0,a0
 beq gu_cells
 mov (a0),a0
 cmp 0,a0
 beq gu_cells
 mov (76,a0),a3
 cmp 0,a3
 beq gu_cells
 movhu (120,a3),d0
 cmp 13,d0
 bne gu_cells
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
 mov d0,d3
 call st_axis,[],12
 cmp 3,d0                        /* still Split toning's axis: the wheel opens on Saturation, OM's own cell */
 bcc gu_stock
 mov d3,d0
 call ui_read,[d2,d3,a2,a3],24
 bra gu_clamp
gu_stock:
 mov d3,d0
 call stock_get,[],4
gu_clamp:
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
 cmp 3,d0
 bcs gu_axis
 clr d0
gu_axis:
 asl 16,d0
 or d0,d3
gu_pub:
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
/* Picture Mode reopened on the wheel row: OM's handler runs before the colour editor exists (camera, v0.3.0-dev4:
 * no drawing until a dial step; OM-Emu: +76 still 0 then). The row opens on Saturation, so the profile's own cells
 * 928 + 12p + k (OM's saturation) give the wheel; no colour is shown selected (254) until the editor's next call. */
gu_cells:
 mov 111,d0                      /* Color Profile p = 0..2 (111 = 54..56) */
 call stock_get,[],4
 sub 54,d0
 cmp 3,d0
 bcc gu_off
 mov d0,d3                       /* d3 = 928 + 12p */
 add d0,d0
 add d3,d0
 asl2 d0
 add 928,d0
 mov d0,d3
 clr d2
gu_cell:
 mov d3,d0
 add d2,d0
 call stock_get,[],4
 cmp -7,d0
 bge gu_clo
 mov -7,d0
gu_clo:
 cmp 7,d0
 ble gu_chi
 mov 7,d0
gu_chi:
 add 7,d0
 mov sp,a0
 add d2,a0
 movbu d0,(4,a0)
 inc d2
 cmp 12,d2
 bcs gu_cell
 mov 254,d3                      /* no selected colour, Saturation */
 bra gu_pub

/* The Split toning row (dev7): SH_VALS = the Shadow tint cell | the Highlight one << 8 | Tone Balance + 5 << 16 (cells
 * as tint_on reads them: colour 0..11 in the low nibble, strength 0..10 in the high one); SH_CUR = the cursor colour
 * 0..11 (2201 + p, as paint_strength) | the axis << 16: 3 Shadows, 5 Highlights, 6 Balance (OM's handler runs before
 * our pages switch the axis: a wheel axis there reads as Shadows, where the row opens); modes 7 / 8 */
gu_split:
 mov (16,sp),a0
 movbu (PANEL_ROWS+SPLIT_ROW,a0),d0
 add -3,d0
 cmp 2,d0
 bcc gu_off
 mov 111,d0
 call stock_get,[],4
 sub 54,d0
 cmp 3,d0
 bcc gu_off
 mov d0,d2                       /* p */
 add d0,d0
 mov tint_ids,a0
 add d0,a0
 movhu (a0),d0                   /* Shadows: tint_ids[p] */
 call stock_get,[],4
 extbu d0
 mov d0,(4,sp)
 mov d2,d0
 add d0,d0
 mov tint_ids+12,a0              /* Highlights: tint_ids[6 + p] */
 add d0,a0
 movhu (a0),d0
 call stock_get,[],4
 extbu d0
 asl 8,d0
 mov (4,sp),d1
 or d0,d1
 mov d1,(4,sp)
 mov d2,d0                       /* Tone Balance 907 + 4p, -5..+5 */
 asl2 d0
 add 907,d0
 call stock_get,[],4
 extb d0
 add 5,d0
 cmp 11,d0
 bcs gs_bal
 mov 5,d0
gs_bal:
 asl 16,d0
 mov (4,sp),d1
 or d0,d1
 mov d1,(4,sp)
 mov 2201,d0                     /* the cursor: 928 + 12p + k */
 add d2,d0
 call stock_get,[],4
 add -928,d0
 mov 12,d1
 mul d2,d1
 sub d1,d0
 cmp 12,d0
 bcs gs_k
 clr d0
gs_k:
 mov d0,d3
 call st_axis,[],12
 cmp 3,d0
 bcc gs_axis
 mov 3,d0
gs_axis:
 asl 16,d0
 or d0,d3
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 mov (4,sp),d0
 mov d0,(SH_VALS,a2)
 mov d3,(SH_CUR,a2)
 mov (SH_WANT,a2),d0
 add 6,d0
 mov d0,(SH_MODE,a2)
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 bra gu_order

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
 clr d3                          /* 0 the tone row, 1 the RGB curves row */
 movbu (PANEL_ROWS+TONE_ROW,a0),d0  /* the tone row focused (3) or changed while focused (4) */
 add -3,d0
 cmp 2,d0
 bcs gt_row
 mov 1,d3                        /* else the RGB curves or Color Mix row, or neither: rgb_gpts asks OM's focused row
                                  * (Color Mix is on the column's second page, where the panel's row bytes are
                                  * the visible slots', not the list's) */
 call wb_on_row,[],4             /* the WB Compensation row (also item 5375; dev9): the shift's grid */
 cmp 0,d0
 bne gt_wb
gt_row:
 add -44,sp                      /* the values, as gfx_tone holds them, at (4..47,sp) */
 mov sp,a0
 add 4,a0
 call tone_vals,[d2,d3,a2,a3],24
 cmp 0,d0
 beq gt_off
 cmp 0,d3
 beq gt_pub
 mov sp,a0                       /* RGB: the channel's five points (rgb_ui.s rgb_gpts; it writes a0 + 8.. only, */
 add -4,a0                       /* here (4..47,sp)) */
 call rgb_gpts,[d2,d3,a2,a3],40
 mov d1,d3
 inc d3                          /* SH_CUR: 1..3 the channel R, G, B; 0 the tone curve */
 cmp 2,d0
 beq gt_mix
 cmp 1,d0
 bne gt_off
gt_pub:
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
 mov d3,(SH_CUR,a2)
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
/* The WB Compensation row (dev9): SH_VALS = A-B + 7 | G-M + 7 << 8 of the current WB mode's shift (wbprev.s
 * wb_shift, as the CPU preview). dev9..dev11 published modes 9 / 10 (the renderer's grid); dev12 the blank mode,
 * the background kept on, so the page shows OM's own grid pictures where OM's editor has them. */
gt_wb:
 call wb_shift,[d2,d3],16
 add 7,d0
 add 7,d1
 asl 8,d1
 or d1,d0
 mov d0,d2
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 mov d2,(SH_VALS,a2)
 clr d0
 mov d0,(SH_CUR,a2)
 mov (SH_WANT,a2),d0
 add 16,d0                       /* WB title only; native grid and target stay with wbprev.s */
 mov d0,(SH_MODE,a2)
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 bra gu_order
/* The Color Mix row (rgb_gpts 2): its profile's cell as mix.s reads it (MIX_TAG << 24 | six 4-bit values: h R, s R,
 * h G, s G, h B, s B), untagged = none; modes 5 / 6 */
gt_mix:
 mov 111,d0
 call stock_get,[],4
 sub 54,d0
 cmp 3,d0
 bcc gt_off
 add d0,d0
 mov mix_ids,a0
 movhu (d0,a0),d0
 call wc_get,[],4
 mov d0,d1
 lsr 24,d1
 cmp MIX_TAG,d1
 beq gt_mtag
 clr d0
gt_mtag:
 and 0xffffff,d0
 mov d0,d2
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 mov d2,(SH_VALS,a2)
 mov d3,(SH_CUR,a2)
 mov (SH_WANT,a2),d0
 add 4,d0
 mov d0,(SH_MODE,a2)
 mov (SH_SEQ,a2),d0
 inc d0
 mov d0,(SH_SEQ,a2)
 add 44,sp
 bra gu_order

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

gi_path:                         /* 8.3 with a three-letter extension, as CADUCEUS.BIN and LOOKS.BIN: the camera
                                  * did not open GPU.ON written by a computer (v0.3.0-dev2 on the camera, i20) */
 .asciz "C:\\OM5MOD\\GPU.TXT"
gi_path_on:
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
