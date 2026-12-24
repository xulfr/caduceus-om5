/* LOOKS.BIN (OM5F version 1, docs/FORMATS.md) for CADCOLOR: the checks the legacy camera code made (films.s fl_check), and a
 * look as the Color Profile values the camera's own editor writes. Plain C, also built on the host (tests/test_looks.c) */
#ifndef LOOKS_H
#define LOOKS_H

#include "omk_types.h"

#define LOOK_MAX 32                         /* the card's looks at most: an E-P7 file's (lookbank.h) */
#define LOOK_OM5_MAX 10                     /* an OM5F file's */
#define LOOK_FILE_MAX (32 + 80 * LOOK_OM5_MAX)  /* 832 bytes */
#define LOOK_NAME 12
#define LOOK_CELLS 17                       /* 12 saturations, Contrast, Sharpness, Highlights, Midtones, Shadows */

typedef struct {
    signed char hue[12], light[12], sat[12];    /* clockwise from Yellow, as the camera's wheel */
    signed char wb_on, wb_ab, wb_gm;            /* the WB shift (not applied yet: per-profile WB is roadmap phase 5) */
    signed char contrast, sharpness, shading, shadows, midtones, highlights;
    char name[LOOK_NAME + 1];
} look_t;

u32 looks_crc32(const u8 *p, u32 n);        /* zlib's CRC-32 */

/* The file's looks into out (LOOK_OM5_MAX of them): their number 1..10; -1 - the file is not a valid OM5F version 1 (length,
 * magic, version, count, CRC, any byte read out of its range, a bad name): then none, as the camera ignored such a file */
int looks_parse(const u8 *buf, u32 len, look_t *out);
/* R5-3: each look's WB mode and Kelvin step, record bytes 39 and 40 (not checked by the camera's reader: any value
 * reads). wb[i][0]: 0 not set, else the mode + 1 (recipemix.h enum rx_wb); wb[i][1]: Kelvin mode's step. Call after a
 * looks_parse that gave n looks */
void looks_wb(const u8 *buf, int n, signed char wb[][2]);

/* The look's values for Color Profile k = 0..2 (the cells of docs/FORMATS.md "Where a look lives"), LOOK_CELLS pairs.
 * Shading has no stock setting on a Color Profile and the WB shift is not a profile cell: neither is among them */
void look_cells(const look_t *l, u32 k, u16 cells[LOOK_CELLS], s16 values[LOOK_CELLS]);

#endif
