/* CADCOLOR's arithmetic, without the API: settings text to steps, steps to the parts of an ISPB block. Plain C, also built
 * on the host (tests/test_colmap.c, run by omkit/build.py --test). */
#ifndef COLMAP_H
#define COLMAP_H

#include "omk_types.h"

#define COL_COLOURS 12                      /* the Color Profile's colour sectors, in the camera's editor order */
#define COL_MIX 6                           /* Color Mix: hue and strength of red, green, blue */
#define COL_STEP_MAX 7                      /* every step -7..7; the legacy editors wrote -5..5 (HSL) and -7..7 (mix) */

/* "a,b,c,..." -> n steps. Missing values are 0; more than n values, a value out of -7..7 or not a number makes the whole
 * text bad. 0 - good, -1 - bad (out is then all 0) */
int col_parse(const char *text, signed char *out, u32 n);

/* 1 when any of the n steps is not 0 */
int col_any(const signed char *v, u32 n);

/* Into an ISPB (OMK_ISPB_SIZE bytes, zeroed by the caller; the first call also writes the layout): */
/* the sector shifts part (OMK_ISPB_P_SHIFTS): each record's hue shift and luma addition from the legacy tables
 * (firmware/om5ii/hsl.s hue_lut, light_lut), record r taking colour 2 * (r % 6) + r / 6 as the camera's builder lays them */
void col_put_hsl(u8 *block, const signed char hue[COL_COLOURS], const signed char light[COL_COLOURS]);
/* the matrix part (OMK_ISPB_P_MATRIX): the legacy Color Mix (firmware/om5ii/cardblock/mix.s, tests/colour_mix.py), its
 * Q8 matrix halved to OMKit's Q7; every row sums to 128 */
void col_put_mix(u8 *block, const signed char mix[COL_MIX]);
/* the matrix part with a white balance shift on top, for Studio's Live View preview only (R4-8): the mix (or none) with
 * each output row scaled, A-B and G-M in the camera's steps (-7..7) as the difference from the WB in force. A step is
 * taken as about 2.3 % (3 / 128) of the channel's gain: an approximation of the camera's own shift, a camera check.
 * 0 - nothing to put (no mix, no shift) */
int col_put_mix_wb(u8 *block, const signed char mix[COL_MIX], int ab, int gm);
/* R4-8: as col_put_mix_wb, with the gains of R and B (128 = 1, 64..256) of a WB temperature change over the shift */
int col_put_mix_wb_k(u8 *block, const signed char mix[COL_MIX], int ab, int gm, int kr, int kb);
/* R4-8: the gains of R and B (128 = 1, 64..256) that turn a picture white balanced for `from` K into one balanced for
 * `to` K (a black body's light). 0, or -1 a temperature out of 1000..20000 */
int col_wb_kelvin_gains(int from, int to, int *kr, int *kb);
/* R4-9 (experiment): the matrix part as a black and white picture through a colour filter: every output row the same
 * weights of R, G, B (the luma's times the filter's transmission at level 0..3, summing to 128). filter as mono.c's
 * MC_FILTER value. 1 */
int col_put_mono(u8 *block, int filter, int level);

/* Tone over the camera's gamma (legacy hsl.s tint_refresh / tn_tables and wb.s st_tint; tests/st_assert.mjs is the
 * reference): per channel a delta by output level, c' = clamp(c + d[c >> 4], 0, 4095).
 * tints: shadows, midtones, highlights, each a colour 0..11 (Yellow at the top, clockwise) and a strength 0..10 (0 - none);
 * blacks, whites: steps (20 curve units each; + whites brightens); balance -5..5 moves the tints' hand-over point.
 * col_tone_deltas: 0 - every delta 0 (nothing to do), 1 - some */
#define COL_TINTS 6                         /* colour, strength of shadows, midtones, highlights */
int col_parse_range(const char *text, signed char *out, u32 n, int min, int max);
/* grade: recipemix.h RX_GRADE's fields (each zone's fine hue and luminance, the overlap, the global zone), 0 none */
#define COL_GRADE_LUM 20                    /* a luminance step at its zone's middle, of 4095 */
int col_tone_deltas(const signed char tints[COL_TINTS], const signed char *grade, int blacks, int whites, int balance,
                    s16 d[3][256]);
/* R G B curves (owner 2026-12-14): each channel's five points (black, shadows, midtones, highlights, white; -10..10,
   COL_RGB_STEP a step at the point) added to d by output level, smooth between the points 64 levels apart. 1 when any
   is set */
#define COL_RGB_STEP 24
int col_rgb_deltas(const signed char pts[15], s16 d[3][256]);
void col_put_gamma(u8 *block, const u16 *camera, const s16 d[3][256]);
/* the tone part (OMK_ISPB_P_TONE): 256 nodes on Y, 0..1023; it replaces the camera's tone */
void col_put_tone(u8 *block, const u16 tone[256]);     /* camera: 3 x 256, R, G, B */
/* R5-25: the Cb/Cr gains part (Q8, 256 1x), the camera base's saturation */
void col_put_gains(u8 *block, u16 cb, u16 cr);

/* The field values themselves, for the log and the tests */
s16 col_hue_field(int step);
s16 col_light_field(int step);
u32 col_record_colour(u32 r);
void col_mix_matrix(const signed char mix[COL_MIX], s16 f[9]);     /* Q7, f[3 * row + column] */

#endif
