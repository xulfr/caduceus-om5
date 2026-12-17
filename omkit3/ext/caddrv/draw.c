/* CADDRV: a visit's drawing (0.2.0 API 28, 30) through core's renderer (OMKit patch 0017: the extension API's
 * drv_table "pm_draw", docs/platform/om5m2/taps.md). Core's Color Creator renderer (editor.c, CPU 1) draws the CANI on
 * the strip (256 x 256) or over the whole screen (720 x 480, the camera's C3D kind 7); CADDRV keeps what is the
 * screen's: whose visit may draw, the panel drawn again after a key (cad_pm_repaint_want), the way to shooting after a
 * whole-screen drawing (cad_pm_leaving).
 *
 * NOT YET PORTED: touch to a whole-screen visit (0.2.0 API 44, core 0050): the gestures were taken in core's ISP-side
 * touch hook; cad_touch_route answers 0, so every touch stays the camera's. */
#include "cad.h"

static const cad_pm_draw *pd;

/* ext_init: the platform's table; 0, or 1 - this core has none (no drawing, visits still open) */
int cad_draw_install(void)
{
    if (x->version < 3 || x->size < sizeof(*x))
        return 1;
    pd = x->drv_table("pm_draw");
    if (!pd || pd->version < 1 || pd->size < sizeof(*pd)) {
        pd = 0;
        return 1;
    }
    pd->begin(cad_pm_repaint_want, cad_pm_leaving);
    return 0;
}

/* 0.2.0 core/ui.c ui_draw: the visit's owner only; the driver checks the drawing whole */
int cad_ui_draw(omk_mod *m, u32 gen, const void *cani, u32 size)
{
    int rc;

    if (!m || !cani)
        return -1;
    if (!cad_visit_valid(m, gen))
        return -2;
    if (!pd)
        return -4;
    rc = pd->draw(cani, size);
    if (rc == -4)
        LOG(OMK_LOG_WARN, "a drawing not shown: not on this firmware or no memory");
    return rc;
}

void cad_draw_off(void)
{
    if (pd)
        pd->off();
}

int cad_full_ending(void)
{
    return pd ? pd->full_ending() : 0;
}

void cad_settle_key(void)
{
    if (pd)
        pd->settle_key();
}

int cad_full_up(void)
{
    return pd ? pd->full_up() : 0;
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
