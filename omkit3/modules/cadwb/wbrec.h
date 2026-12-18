/* CADWB's white balance records: plain C, wbrec.c, shared by the module and its host test (tests/test_wbrec.c) */
#ifndef WBREC_H
#define WBREC_H

#include "omk_types.h"

#define WB_MODE 1578                        /* the WB mode */
#define WB_KELVIN 1632                      /* the custom WB's Kelvin */
#define WB_AB 1580                          /* + k: the A-B shift of the mode at place k of wb_order */
#define WB_GM 1593                          /* + k: its G-M shift */
#define WB_MODES 13

/* The shifts' order: the firmware's mode-to-shift table (Auto -> 1580, 18 -> 1581, ...; core's pmkey.h), the legacy
 * wb.s wb_modes. The values are the stock descriptor's for 1578 (static, OM-5 Mark II 1.1) */
extern const u8 wb_order[WB_MODES];

typedef struct {
    u8 valid;                               /* 1 - holds a white balance */
    u8 mode;                                /* 1578 */
    u16 kelvin;                             /* 1632 */
    signed char ab, gm;                     /* the mode's shifts */
    u8 pad[2];
} wb_rec;

int wb_place(u32 mode);                     /* the place of a WB mode in wb_order, -1 none */
u32 wb_kelvin_step(u32 k);                  /* the camera's Kelvin step nearest k */
int wb_parse(const char *t, wb_rec *r);     /* "mode,kelvin,ab,gm" into r: 0; -1 not usable */
u32 wb_cells(const wb_rec *r, u16 *cells, s16 *values);   /* 4 pairs that put r back; 0 - r is not usable */

#endif
