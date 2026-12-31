/* A recipe's camera side for CADCOLOR: the Color Profile values the camera's own editor writes. Plain C, also built on the
 * host (tests/test_looks.c) */
#ifndef LOOKS_H
#define LOOKS_H

#include "omk_types.h"

#define LOOK_MAX 64                         /* under Add: the starters, an OM-3's 20 and an E-P7's 32 (lookbank.h) */
#define BANK_STARTERS 10                    /* the first of them (lookbank.h bank_starter) */
#define LOOK_NAME 12
#define LOOK_CELLS 17                       /* 12 saturations, Contrast, Sharpness, Highlights, Midtones, Shadows */

typedef struct {
    signed char hue[12], light[12], sat[12];    /* clockwise from Yellow, as the camera's wheel */
    signed char wb_on, wb_ab, wb_gm;            /* the WB shift */
    signed char contrast, sharpness, shading, shadows, midtones, highlights;
    char name[LOOK_NAME + 1];
} look_t;

u32 looks_crc32(const u8 *p, u32 n);        /* zlib's CRC-32 */

/* The look's values for Color Profile k = 0..2 (the camera's settings), LOOK_CELLS pairs.
 * Shading has no stock setting on a Color Profile and the WB shift is not a profile cell: neither is among them */
void look_cells(const look_t *l, u32 k, u16 cells[LOOK_CELLS], s16 values[LOOK_CELLS]);

#endif
