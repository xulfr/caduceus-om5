/* The shelf's frame for CADCOLOR (core API 28): Codex's panel drawn into a CANI display list. Plain C, also built on the
 * host (tests/test_shelfui.c) */
#ifndef SHELFUI_H
#define SHELFUI_H

#include "omk_types.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/shelf.h"

#define SHELF_FRAME_MAX (64 + 98304)        /* OMK_DRAW_BYTES (API 30) after the header */
#define SHELF_NAME 12

/* The panel of visit s with the looks' names (count s->count, SHELF_NAME bytes each, NUL-padded), the applied look's
 * name ("" none): its CANI bytes in buf, their number; 0 - the frame did not fit */
u32 shelfui_frame(u8 *buf, u32 cap, const struct shelf *s, const char (*names)[SHELF_NAME + 1], const char *applied);

/* A rounded box in rgba (alpha the low byte); stroke 0 filled, else the outline's width in quarter pixels */
void shelf_box_rgba(void *ctx, int x, int y, int w, int h, int r, unsigned rgba, unsigned stroke);
#endif
