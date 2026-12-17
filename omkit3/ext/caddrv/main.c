/* CADDRV: Caduceus's platform extension (caddrv.h). The Caduceus-only firmware work that the 0.2.0 queue kept in core -
 * the picture mode screen's keys and entry, visits, profile writes and picks, the mode names, the screen timeout -
 * as a card file on OMKit 0.3.0: every firmware change through core's hook broker (claims and taps), the modules'
 * side as the service "caddrv.ui" and three named events. Without the card file the camera runs as stock OMKit.
 * Settings ([CADDRV] in OMKIT.INI): none yet. */
#include "cad.h"

const omk_api *api;
omk_mod *self;
const omk_ext_api *x;
u32 cad_ready;
u32 ev_pm_key, ev_pm_entry, ev_prof_change;

static const caddrv_ui table = {
    CADDRV_SVC_VERSION, sizeof(caddrv_ui),
    cad_ui_timeout,
    cad_prof_write, cad_prof_read,
    cad_visit_begin, cad_visit_end, cad_visit_now,
    cad_ui_draw,
    cad_prof_sharp,
    cad_pm_select, cad_pm_mode, cad_pm_stock, cad_pm_custom, cad_pm_name, cad_pm_natural, cad_pm_stock_now,
    cad_prof_effects,
};

int cad_jump(u32 site, const u8 *stock, void (*target)(void))
{
    int c = x->hook_begin(self), rc;

    if (c < 0)
        return 9;
    rc = x->hook_jump(c, site, stock, 5, (void *)target);
    if (!rc)
        rc = x->hook_commit(c);
    return rc;
}

/* The hooks are in from the start (core 0087, 0090 on 0.2.0): an entry or a key before the modules' handlers runs as
 * the camera's own. The events only say that handlers exist */
static int install_none(u32 id)
{
    (void)id;
    return 0;
}


/* A half-press leaves any screen, whether the screen's key handler saw it or not (0.2.0 drv_hook_s1) */
static void on_s1(omk_ev *ev, void *data, void *ctx)
{
    (void)ev;
    (void)data;
    (void)ctx;
    cad_visit_revoke(OMK_VISIT_END_LEAVE);
}

static void on_power(u32 event, void *ctx)
{
    (void)ctx;
    if (event == OMK_POWER_OFF)
        cad_visit_revoke(OMK_VISIT_END_OFF);
    else if (event == OMK_POWER_SLEEP)
        cad_visit_revoke(OMK_VISIT_END_SLEEP);
}

/* The core loop: the first call says the modules are loaded (their handlers are in); then the mode names' upkeep */
static void tick(void *ctx)
{
    (void)ctx;
    if (!cad_ready) {
        cad_ready = 1;
        LOG(OMK_LOG_INFO, "the modules are ready");
    }
    cad_prof_service();
}

int ext_init(const omk_api *a, omk_mod *m, const omk_ext_api *t)
{
    int rc;

    api = a;
    self = m;
    x = t;
    if (api->version < 25 || api->size < sizeof(*api) || x->version < 2 ||
        x->size < __builtin_offsetof(omk_ext_api, drv_table))
        return 1;                           /* OMKit without the registry, named events or the ISP extras */
    if (x->ev_declare(self, CADDRV_EV_PM_KEY, OMK_PH_NOTIFY_BEFORE | OMK_PH_REPLACE | OMK_PH_NOTIFY_AFTER,
                      sizeof(omk_ev_pm_key), install_none, &ev_pm_key) ||
        x->ev_declare(self, CADDRV_EV_PM_ENTRY, OMK_PH_NOTIFY_BEFORE | OMK_PH_REPLACE | OMK_PH_NOTIFY_AFTER,
                      sizeof(omk_ev_pm_entry), install_none, &ev_pm_entry) ||
        x->ev_declare(self, CADDRV_EV_PROF_CHANGE, OMK_PH_NOTIFY_BEFORE | OMK_PH_NOTIFY_AFTER,
                      sizeof(omk_ev_prof_change), install_none, &ev_prof_change))
        return 2;
    rc = cad_pmkey_install();               /* the screen's keys: the base of visits, profile writes and picks */
    if (rc) {
        LOG(OMK_LOG_ERROR, "the picture mode screen's keys not hooked (%d): nothing to offer", rc);
        return 3;
    }
    if (cad_taps_install())                 /* the profile change, the UI's mode, stills sharpness */
        LOG(OMK_LOG_WARN, "core has no om5m2 taps: no profile change event, no stills sharpness below -2");
    if (cad_draw_install())                 /* the visits' drawing (Studio's screens) */
        LOG(OMK_LOG_WARN, "core has no picture mode drawing (pm_draw): visits open, nothing of theirs is drawn");
    rc = cad_entry_install();               /* optional: without it Studio opens from the screen's own keys only */
    if (rc)
        LOG(OMK_LOG_WARN, "no entry from the control panel (%d)", rc);
    if (api->on(self, OMK_EV_S1_API, OMK_PH_NOTIFY_BEFORE, 0, on_s1, 0))
        LOG(OMK_LOG_WARN, "no half-press event: a visit ends with the screen only");
    api->on_power(self, on_power, 0);
    if (api->every(self, 500, tick, 0))
        return 4;
    if (api->svc_offer(self, CADDRV_SVC, CADDRV_SVC_VERSION, &table, sizeof(table)))
        return 5;
    LOG(OMK_LOG_INFO, "picture mode keys, visits, profile writes and picks%s", rc ? "" : ", control panel entry");
    return 0;
}
