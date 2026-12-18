/* CADKEYT: a test module for the picture mode key event (core API 24, omkit/patches/0004), for OM-Emu only. Not a
 * feature: the shelf (roadmap phases 6, 7) is the event's real user.
 *
 * It takes OK on the picture mode screen (the screen stays open, the mode is not chosen) and lets every other key
 * through. With core API 25 it also writes three Color Profile 1 values during that OK (prof_write, patch 0005):
 * Yellow saturation 928 = 3, Contrast 908 = -1, Highlights 976 = 2, which the emulator case reads back. Its NOTIFY handlers count what they see; the counts are logged at the next OK (in the GUI task) and the
 * last outcome is kept for a debugger. On a card only for omkit/emu's key case: on a camera, OK would no longer choose
 * a picture mode. */
#include "caddrv.h"

static const omk_api *api;
static const caddrv_ui *cad;               /* CADDRV's service (caddrv.h) */
static omk_mod *self;
static volatile u32 seen[16], leaves, last_leave, taken;
static volatile int wrote = 99;              /* prof_write's answer at the last OK; 99 - not called */
static const u16 cells[3] = {928, 908, 976};
static const s16 values[3] = {3, -1, 2};

static void before(omk_ev *ev, void *data, void *ctx)
{
    const omk_ev_pm_key *d = data;

    (void)ev;
    (void)ctx;
    seen[d->key & 15]++;
}

static void replace(omk_ev *ev, void *data, void *ctx)
{
    omk_ev_pm_key *d = data;

    (void)ctx;
    if (d->key == OMK_KEY_OK) {             /* taken: the firmware never sees it, the screen stays */
        taken++;
        d->leave = 0;
        wrote = cad->prof_write(self, cells, values, 3);
        api->log(self, OMK_LOG_INFO, "OK taken (%u), values %d; seen: info %u, dials %u/%u, arrows %u", taken, wrote, seen[OMK_KEY_INFO],
                 seen[OMK_KEY_DIAL_FRONT], seen[OMK_KEY_DIAL_REAR],
                 seen[OMK_KEY_LEFT] + seen[OMK_KEY_RIGHT] + seen[OMK_KEY_UP] + seen[OMK_KEY_DOWN]);
        return;
    }
    api->next(ev);
}

static void after(omk_ev *ev, void *data, void *ctx)
{
    const omk_ev_pm_key *d = data;

    (void)ev;
    (void)ctx;
    if (d->leave) {
        leaves++;
        last_leave = d->leave;
    }
}

int module_init(const omk_api *a, omk_mod *m)
{
    int rc[3];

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
    rc[0] = api->on_named(self, CADDRV_EV_PM_KEY, OMK_PH_NOTIFY_BEFORE, 0, before, 0);
    rc[1] = api->on_named(self, CADDRV_EV_PM_KEY, OMK_PH_REPLACE, 0, replace, 0);
    rc[2] = api->on_named(self, CADDRV_EV_PM_KEY, OMK_PH_NOTIFY_AFTER, 0, after, 0);
    if (rc[0] || rc[1] || rc[2]) {
        api->log(self, OMK_LOG_ERROR, "picture mode key event refused: %d %d %d", rc[0], rc[1], rc[2]);
        return 2;
    }
    api->log(self, OMK_LOG_INFO, "picture mode keys: OK taken, the rest passed on");
    return 0;
}
