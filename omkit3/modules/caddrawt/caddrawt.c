/* CADDRAWT: a test module for visits and module drawing on the picture mode strip (core API 27, 28; omkit/patches/0007,
 * 0008), for OM-Emu only. Not a feature: the shelf (roadmap phase 7) is the services' real user.
 *
 * INFO on the strip opens a visit and draws a frame on the strip's surface: a dark panel and a marker. While the visit is
 * open it takes the arrows and the dials (the marker moves, the frame is drawn again), and OK and MENU end it (taken:
 * the screen stays, the strip shows itself again); every other key goes on to the firmware. Core's end of the visit
 * (the screen left, a half-press, sleep, power-off) is logged. On a card only for omkit/emu's drawing case. */
#include "caddrv.h"

static const omk_api *api;
static const caddrv_ui *cad;               /* CADDRV's service (caddrv.h) */
static omk_mod *self;
static u32 gen, pos, frames, refused, ended, end_reason;
#define REC 36                             /* a rectangle record: 16 + 4 segments + 4 points */
static u8 cani[64 + 2 * REC];

static void put16(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
}

static void put32(u8 *p, u32 v)
{
    put16(p, v & 0xffff);
    put16(p + 2, v >> 16);
}

/* A filled rectangle, x0..x1, y0..y1 in pixels of the 256 x 256 surface (y up), as one CANI record of REC bytes */
static void rect(u8 *r, u32 x0, u32 y0, u32 x1, u32 y1, u32 rgba)
{
    static const u8 seg[4] = {2, 4, 4, 4};  /* MOVE_TO, LINE_TO x 3: closed by the fill */

    r[0] = 1;
    put32(r + 4, rgba);
    put16(r + 12, 4);
    put16(r + 14, 4);
    r[16] = seg[0];
    r[17] = seg[1];
    r[18] = seg[2];
    r[19] = seg[3];
    put16(r + 20, 4 * x0);
    put16(r + 22, 4 * y0);
    put16(r + 24, 4 * x1);
    put16(r + 26, 4 * y0);
    put16(r + 28, 4 * x1);
    put16(r + 30, 4 * y1);
    put16(r + 32, 4 * x0);
    put16(r + 34, 4 * y1);
}

static int draw(void)
{
    u32 i, n;
    int rc;

    for (i = 0; i < sizeof(cani); i++)
        cani[i] = 0;
    put16(cani, 1);
    put16(cani + 2, 1);
    put16(cani + 4, 256);
    put16(cani + 6, 256);
    put16(cani + 8, 2);
    put32(cani + 12, 2 * REC);
    rect(cani + 64, 8, 120, 248, 200, 0x202020ffu);
    n = 16 + 24 * (pos % 9);
    rect(cani + 64 + REC, n, 136, n + 24, 184, 0xe0a030ffu);
    rc = cad->ui_draw(self, gen, cani, sizeof(cani));
    if (rc)
        refused++;
    else
        frames++;
    return rc;
}

static void visit_over(u32 g, u32 reason, void *ctx)
{
    (void)ctx;
    ended++;
    end_reason = reason;
    if (g == gen)
        gen = 0;
    api->log(self, OMK_LOG_INFO, "visit %u ended by core: reason %u", g, reason);
}

static void replace(omk_ev *ev, void *data, void *ctx)
{
    omk_ev_pm_key *d = data;
    int rc;

    (void)ctx;
    if (!gen) {
        if (d->key == OMK_KEY_INFO && d->item == OMK_PM_ITEM_STRIP) {
            gen = cad->visit_begin(self, OMK_UI_PICTMODE, visit_over, 0);
            if (gen) {
                d->leave = 0;
                pos = 0;
                rc = draw();
                api->log(self, OMK_LOG_INFO, "visit %u open, frame %d", gen, rc);
                return;
            }
        }
        api->next(ev);
        return;
    }
    switch (d->key) {
    case OMK_KEY_LEFT:
    case OMK_KEY_RIGHT:
    case OMK_KEY_DIAL_FRONT:
    case OMK_KEY_DIAL_REAR:
        pos += d->key == OMK_KEY_LEFT || d->steps < 0 ? 8 : 1;
        rc = draw();
        api->log(self, OMK_LOG_INFO, "visit %u: marker %u, frame %d", gen, pos % 9, rc);
        d->leave = 0;
        return;
    case OMK_KEY_OK:
    case OMK_KEY_MENU:
        api->log(self, OMK_LOG_INFO, "visit %u closed by the module (%s): end %d; frames %u, refused %u", gen,
                 d->key == OMK_KEY_OK ? "OK" : "MENU", cad->visit_end(self, gen), frames, refused);
        gen = 0;
        d->leave = 0;
        return;
    case OMK_KEY_OK_UP:
    case OMK_KEY_MENU_UP:
    case OMK_KEY_UP:
    case OMK_KEY_DOWN:
    case OMK_KEY_INFO:
        d->leave = 0;                       /* taken while the visit is open */
        return;
    default:
        api->next(ev);
    }
}

int module_init(const omk_api *a, omk_mod *m)
{
    int rc;

    if (a->version < OMK_API_VERSION || a->size < sizeof(*a))
        return 1;                           /* OMKit without the registry and named events */
    api = a;
    self = m;
    OMK_MODULE_KIND(api, self);
    cad = caddrv_find(api, self);
    if (!cad) {
        api->log(self, OMK_LOG_ERROR, "no CADDRV (OMKIT\\EXT\\CADDRV.OMX, [extensions] CADDRV = on): nothing to do");
        return 9;
    }
    rc = api->on_named(self, CADDRV_EV_PM_KEY, OMK_PH_REPLACE, 0, replace, 0);
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "picture mode key event refused: %d", rc);
        return 2;
    }
    api->log(self, OMK_LOG_INFO, "INFO on the strip opens a drawing visit");
    return 0;
}
