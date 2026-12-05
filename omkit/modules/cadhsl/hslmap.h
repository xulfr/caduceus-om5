/* CADHSL's arithmetic, without the API: the settings text to steps, steps to an ISPB sector-shifts block. Plain C, also
 * built on the host (tests/test_omkit_cadhsl.py). */
#ifndef HSLMAP_H
#define HSLMAP_H

#include "omk_types.h"

#define HSL_COLOURS 12                      /* the Color Profile's colour sectors, in the camera's editor order */
#define HSL_STEP_MAX 7                      /* steps -7..7; the legacy editor wrote -5..5 */

/* "a,b,c,..." -> 12 steps. Missing values are 0; a value out of -7..7 or not a number makes the whole text bad.
 * 0 - good, -1 - bad (out is then all 0) */
int hsl_parse(const char *text, signed char out[HSL_COLOURS]);

/* 1 when any step is not 0 */
int hsl_any(const signed char hue[HSL_COLOURS], const signed char light[HSL_COLOURS]);

/* The ISPB (OMK_ISPB_SIZE bytes, zeroed by the caller) for these steps: layout 1, present OMK_ISPB_P_SHIFTS, each
 * record's hue shift and luma addition from the legacy tables (firmware/om5ii/hsl.s hue_lut, light_lut), record r
 * taking colour 2 * (r % 6) + r / 6 as the camera's colour builder lays them out */
void hsl_block(u8 *block, const signed char hue[HSL_COLOURS], const signed char light[HSL_COLOURS]);

/* The field values themselves, for the log and the tests */
s16 hsl_hue_field(int step);
s16 hsl_light_field(int step);
u32 hsl_record_colour(u32 r);

#endif
