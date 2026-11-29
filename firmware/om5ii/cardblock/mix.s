/* Caduceus for OM-5 Mark II (E148 1.1): Color Mix per Color Profile (roadmap phase 4), in the card block.
 * NOT tested on a camera; exercised in OM-Emu only.
 *
 * The model is the OM-3 project's colour mix (androidfanman/caduceus-om3, research/colourmix/model.py on
 * try/v0.41-beta4, Apache-2.0, Copyright 2026 androidfanman): six values, hue h and strength s for red, green and
 * blue (j = 0, 1, 2), -7..+7. Hue moves colour j toward the next (R -> G -> B -> R), strength makes it stronger.
 * Column j of M (s16, 256 = 1.0): M[next][j] = 8 (h - s), M[prev][j] = 8 (-h - s), each diagonal 256 minus its
 * row's other two, so every row sums to 256 and greys stay grey. The colour builder then has S+80 = rows-to-128
 * (M x S+80 >> 8), with E148's own multiply and row normalisation (hsl.s mix_hook), as the OM-3 does on E147.
 *
 * Storage: one cell per Color Profile, 1015 / 1050 / 1054 (fourth slots of four-wide families, no stock
 * descriptor, in OM's save / custom-mode copy / reset lists; research/OM5II-RGB-CURVES-STORAGE-2026-11-28.md),
 * read from the working cell: MIX_TAG << 24 | value v_k in bits 4k..4k+3 (two's complement), k = h R, s R, h G,
 * s G, h B, s B. Untagged = no mix. tests/colour_mix.py holds the same arithmetic. */
MIX_TAG = 0xc5
ST_MIX = 1544                   /* hsl.s: s16 flag, then M (9 s16) */
ST_P = 1541                     /* hsl.s: the refresh's profile, 3.. none */

.section .text,"ax"
.balign 2
.global mix_ids
.global mix_ids
mix_ids:
 .hword 1015, 1050, 1054

/* hsl.s tint_refresh's start (its frame; d3 = the refresh's profile p, 3.. none; a3 = P): build M into P and set
 * the flag when profile p has a mix, else clear the flag. Frame: (4..27,sp) the six values. The flag goes to 0
 * first and to 1 after M, for the colour builder on another task. call mix_refresh,[d2,d3,a2,a3],48 */
.global mix_refresh_b
mix_refresh_b:
 movbu d3,(ST_P,a3)              /* this refresh's profile, for hsl.s sharp_go (tn_pre sets it the same) */
 clr d0
 movhu d0,(ST_MIX,a3)
 cmp 3,d3
 bcc mr_out
 mov d3,d0
 add d0,d0
 mov mix_ids,a0
 movhu (d0,a0),d0
 call wc_get,[],4
 mov d0,d1
 lsr 24,d1
 cmp MIX_TAG,d1
 bne mr_out
 and 0xffffff,d0
 beq mr_out
 mov d0,d2
 mov sp,a0
 add 4,a0
 mov 6,d3
mr_unpack:
 mov d2,d0
 and 15,d0
 cmp 8,d0
 bcs mr_pos
 add -16,d0
 cmp -7,d0
 bge mr_pos
 mov -7,d0
mr_pos:
 mov d0,(a0)
 add 4,a0
 lsr 4,d2
 add -1,d3
 bne mr_unpack
 mov a3,a2
 add ST_MIX+2,a2                 /* M, 9 s16: element (r, c) at 6r + 2c */
 /* colour j: M[next][j] = 8 (h - s), M[prev][j] = -8 (h + s) */
 mov (4,sp),d0                  /* red: next (1, 0) +6, prev (2, 0) +12 */
 mov (8,sp),d1
 sub d1,d0
 asl 3,d0
 movhu d0,(6,a2)
 mov (4,sp),d0
 add d1,d0
 not d0
 inc d0
 asl 3,d0
 movhu d0,(12,a2)
 mov (12,sp),d0                  /* green: next (2, 1) +14, prev (0, 1) +2 */
 mov (16,sp),d1
 sub d1,d0
 asl 3,d0
 movhu d0,(14,a2)
 mov (12,sp),d0
 add d1,d0
 not d0
 inc d0
 asl 3,d0
 movhu d0,(2,a2)
 mov (20,sp),d0                  /* blue: next (0, 2) +4, prev (1, 2) +10 */
 mov (24,sp),d1
 sub d1,d0
 asl 3,d0
 movhu d0,(4,a2)
 mov (20,sp),d0
 add d1,d0
 not d0
 inc d0
 asl 3,d0
 movhu d0,(10,a2)
 mov 2,d0                        /* diagonals: 256 minus the row's other two */
 mov 4,d1
 clr d2
 call mix_diag,[],4
 mov 6,d0
 mov 10,d1
 mov 8,d2
 call mix_diag,[],4
 mov 12,d0
 mov 14,d1
 mov 16,d2
 call mix_diag,[],4
 mov 1,d0
 movhu d0,(ST_MIX,a3)
mr_out:
 ret [d2,d3,a2,a3],48

/* a2 = M; d0, d1 = the row's other two cells, d2 = its diagonal: 256 - both. call mix_diag,[],4 */
mix_diag:
 mov a2,a0
 add d0,a0
 movhu (a0),d0
 exth d0
 mov a2,a0
 add d1,a0
 movhu (a0),d1
 exth d1
 add d1,d0
 mov 256,d1
 sub d0,d1
 mov a2,a0
 add d2,a0
 movhu d1,(a0)
 ret [],4

/* hsl.s mix_hook, in the colour builder once every section is loaded (a0 = the job context; S = its +12): when P's
 * flag is set, S+80 = rows-to-128(M x S+80 >> 8). Frame: (4..21,sp) the product. call mix_apply,[d2,d3,a2,a3],40 */
.global mix_apply_b
mix_apply_b:
 mov a0,a2
 call st_ptr,[],8
 cmp 0,a0
 beq ma_out
 mov a0,a3
 movhu (ST_MIX,a3),d0
 cmp 1,d0
 bne ma_out
 mov (12,a2),a2                  /* S */
 cmp 0,a2
 beq ma_out
 add 80,a2                       /* S+80 */
 mov a3,a1
 add ST_MIX+2,a1                 /* M (left) */
 mov a2,d0                       /* S+80 (right) */
 mov sp,a0
 add 4,a0                        /* the product */
 call mat_mul,[d2,d3,a2,a3],116
 mov sp,a1
 add 4,a1
 mov a2,a0
 call mat_rows,[d2,a2,a3],12
ma_out:
 ret [d2,d3,a2,a3],40
