/* CADWB: white balance per picture profile (Caduceus roadmap phase 5; the legacy line's wb.s on OMKit). Core API 26
 * (omkit/patches/0006): the profile change event and white balance in prof_read / prof_write.
 *
 * Each Color Profile 1..3 and Monochrome Profile 1..3 keeps its own white balance (WB mode, the custom WB's Kelvin, the
 * mode's A-B and G-M shifts); every stock picture mode and the film look share one more ("other"). When a write of the
 * picture mode changes the profile, in that write (GUI task, after the firmware's setter returned): the white balance
 * in use is kept as the old profile's, and the new profile's is written, if it has one. A profile with none keeps the
 * white balance in use (it becomes its own at the next change), as wb.s did. The records persist in the module's store.
 * The values are the camera's own settings: without OMKit the camera keeps the white balance last written.
 *
 * INI ([CADWB]): cp1..cp3, mono1..mono3, other = "mode,kelvin,ab,gm" - the record while the store has none (e.g.
 * cp1 = 0,5400,-2,1). mode is the camera's number for the WB mode (1578: 0 Auto, 18, 3, 1, 6, 17, 7, 8, 13..16, 9; the
 * names are not mapped yet), kelvin one of the camera's steps (2000..14000), the shifts -7..7. mono = off: the
 * Monochrome Profiles share "other". */
#include "caddrv.h"
#include "wbrec.h"

#define SLOTS 7                             /* CP1..3, MONO1..3, other */
#define OTHER 6

static const omk_api *api;
static const caddrv_ui *cad;               /* CADDRV's service (caddrv.h) */
static omk_mod *self;
static omk_store *store;
static wb_rec rec[SLOTS];
static int mono_own = 1;
static volatile u32 changes, writes, last_rc;
static volatile u32 dirty;                  /* slots to store (bits), set in the GUI task, stored by the core task */
static const char *const names[SLOTS] = {"cp1", "cp2", "cp3", "mono1", "mono2", "mono3", "other"};

static u32 slot(u32 prof)
{
    u32 n = OMK_PROF_NUM(prof);

    if (prof == OMK_PROF_NONE || n < 1 || n > 3)
        return OTHER;
    if (OMK_PROF_IS_MONO(prof))
        return mono_own ? 3 + n - 1 : OTHER;
    return n - 1;
}

/* The white balance in use into r: 0; else prof_read's answer */
static int read_now(wb_rec *r)
{
    static const u16 c2[2] = {WB_MODE, WB_KELVIN};
    u16 c[2];
    s16 v[2];
    int rc, k;

    if ((rc = cad->prof_read(self, c2, v, 2)) != 0)
        return rc;
    k = wb_place((u32)(u16)v[0]);
    if (k < 0)
        return -10;
    r->mode = (u8)v[0];
    r->kelvin = (u16)v[1];
    c[0] = (u16)(WB_AB + k);
    c[1] = (u16)(WB_GM + k);
    if ((rc = cad->prof_read(self, c, v, 2)) != 0)
        return rc;
    r->ab = (signed char)v[0];
    r->gm = (signed char)v[1];
    r->valid = 1;
    return 0;
}

static void save(void *arg)
{
    u32 bits, i;

    (void)arg;
    bits = dirty;
    dirty &= ~bits;
    for (i = 0; i < SLOTS && store; i++)
        if (bits & (1u << i) && api->store_set(store, (u16)(i + 1), &rec[i], sizeof(rec[i]), OMK_STORE_PERSIST))
            api->log(self, OMK_LOG_WARN, "%s: white balance not stored", names[i]);
}

/* GUI task, in the picture mode write: keep the old profile's white balance, put the new one's */
static void on_change(omk_ev *ev, void *data, void *ctx)
{
    const omk_ev_prof_change *d = data;
    u32 from = slot(d->from), to = slot(d->to), n;
    u16 cells[4];
    s16 values[4];
    wb_rec now;
    int rc, wrc;

    (void)ev;
    (void)ctx;
    changes++;
    if (from == to)
        return;
    rc = read_now(&now);
    if (!rc) {
        rec[from] = now;
        dirty |= 1u << from;
    }
    n = wb_cells(&rec[to], cells, values);
    wrc = n ? cad->prof_write(self, cells, values, n) : 0;
    last_rc = (u32)wrc;
    if (n && !wrc)
        writes++;
    api->log(self, OMK_LOG_INFO, "%s -> %s: WB in use kept (%d), %s (%d)", names[from], names[to], rc,
             n ? "its own written" : "none of its own yet", wrc);
    if (dirty)
        api->defer(self, save, 0);
}

int module_init(const omk_api *a, omk_mod *m)
{
    u32 i;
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
    mono_own = api->cfg_bool(self, "mono", 1);
    store = api->store_open(self, SLOTS * (8 + sizeof(wb_rec)));
    for (i = 0; i < SLOTS; i++) {
        const char *t = api->cfg_str(self, names[i], "");
        wb_rec r;

        if (store && api->store_get(store, (u16)(i + 1), &r, sizeof(r)) == (int)sizeof(r) && r.valid &&
            wb_place(r.mode) >= 0) {
            rec[i] = r;
            continue;
        }
        if (*t && wb_parse(t, &rec[i]))
            api->log(self, OMK_LOG_WARN, "%s = %s: not mode,kelvin,ab,gm; none", names[i], t);
    }
    rc = api->on_named(self, CADDRV_EV_PROF_CHANGE, OMK_PH_NOTIFY_AFTER, 0, on_change, 0);
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "profile change event refused: %d", rc);
        return 2;
    }
    api->log(self, OMK_LOG_INFO, "white balance per profile%s", mono_own ? "" : " (monochrome profiles share other)");
    return 0;
}
