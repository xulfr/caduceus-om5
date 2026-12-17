/* The shelf's frame for CADCOLOR (core API 28): Codex's panel drawn into a CANI display list. Plain C, also built on the
 * host (tests/test_studioflow.c) */
#ifndef SHELFUI_H
#define SHELFUI_H

#include "omk_types.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/shelf.h"

#define SHELF_FRAME_MAX (64 + 98304)        /* OMK_DRAW_BYTES (API 30) after the header */
#define SHELF_NAME 12

/* A rounded box in rgba (alpha the low byte); stroke 0 filled, else the outline's width in quarter pixels */
void shelf_box_rgba(void *ctx, int x, int y, int w, int h, int r, unsigned rgba, unsigned stroke);
#endif
