/* CADDRV: a visit's drawing (0.2.0 API 28, 30) and the touch it takes (API 44).
 *
 * NOT YET PORTED (phase 2, omkit3/DECISIONS.md D16): the 0.2.0 queue drew a module's CANI in core's Color Creator
 * renderer (editor.c drv_edp_draw on CPU 1, the strip's item handler) and swapped the C3D kind tables for a whole-screen
 * drawing (kind 7, its own renderer and dial-hint hooks). Until that is here ui_draw answers -4 ("not on this firmware"),
 * no full drawing is ever up and no touch is routed: visits and keys work, a module's drawing does not show. */
#include "cad.h"

int cad_ui_draw(omk_mod *m, u32 gen, const void *cani, u32 size)
{
    (void)size;
    if (!m || !cani)
        return -1;
    if (!cad_visit_valid(m, gen))
        return -2;
    return -4;
}

void cad_draw_off(void)
{
}

int cad_full_ending(void)
{
    return 0;
}

void cad_settle_key(void)
{
}

int cad_full_up(void)
{
    return 0;
}

int cad_touch_route(void)
{
    return 0;
}

int cad_touch_next(u32 *gesture, u32 *tx, u32 *ty)
{
    (void)gesture;
    (void)tx;
    (void)ty;
    return 0;
}

void cad_touch_flush(void)
{
}
