/* CADDRV: Caduceus's platform extension (caddrv.h). The Caduceus-only firmware work that the 0.2.0 queue kept in core -
 * the picture mode screen's keys and entry, visits, profile writes and picks, the mode names, the screen timeout -
 * as a card file on OMKit 0.3.0: every firmware change through core's hook broker - one claim of the sites its file
 * declares (res/claims.txt), committed as ext_init's last step - and core's own platform events and services
 * (omk_om5m2.h, omk_draw.h) where core holds the site; the modules' side as the service "caddrv.ui" and four named
 * events. Without the card file the camera runs as stock OMKit.
 * Settings ([CADDRV] in OMKIT.INI): touch = hold | pass, touch_log = on (draw.c); focus_stack = on | off (stack.c). */
#include "cad.h"
#include "omk_om5m2.h"
#include "pmkey.h"

const omk_api *api;
omk_mod *self;
const omk_ext_api *x;
u32 cad_ready;
u32 ev_pm_key, ev_pm_entry, ev_prof_change, ev_raw_edit;

static const caddrv_ui table = {
    CADDRV_SVC_VERSION, sizeof(caddrv_ui),
    cad_ui_timeout,
    cad_prof_write, cad_prof_read,
    cad_visit_begin, cad_visit_end, cad_visit_now,
    cad_ui_draw,
    cad_prof_sharp,
    cad_pm_select, cad_pm_mode, cad_pm_stock, cad_pm_custom, cad_pm_name, cad_pm_natural, cad_pm_stock_now,
    cad_prof_effects,
    cad_visit_wake,
    cad_pm_listed,
    cad_raw_look, cad_raw_ready, cad_raw_note,
    cad_rawph_open, cad_rawph_look, cad_rawph_state, cad_rawph_close,
    cad_crop_set, cad_crop_state,
    cad_iso_get, cad_iso_set,
};

int cad_claim = -1;

int cad_jump(u32 site, const u8 *stock, void (*target)(void))
{
    return x->hook_jump(cad_claim, site, stock, 5, (void *)target) ? 9 : 0;
}

/* The hooks are in from the start (core 0087, 0090 on 0.2.0): an entry or a key before the modules' handlers runs as
 * the camera's own. The events only say that handlers exist */
static int install_none(u32 id)
{
    (void)id;
    return 0;
}


/* A half-press leaves any screen, whether the screen's key handler saw it or not (0.2.0 drv_hook_s1). The call alone does
 * not say that it is one (pmk_s1_leaves): Studio, opened 3 s after power-on, was taken down 1.9 s later over a screen that
 * stayed (camera, 2026-12-22, run D14FF071; D100). A press let go before the call comes, with the screen still closing, looks the
 * same: s1_open, and the visit ends once the screen is gone (s1_service) */
static volatile u32 s1_open;                /* such a call came during this visit */

static int screen_up(void)
{
    return ram_ptr(*(volatile u32 *)SCR_OBJ);   /* the screen's constructor sets it, its destructor clears it */
}

static void on_s1(omk_ev *ev, void *data, void *ctx)
{
    u32 app = 0, keys = 0;
    int rc;

    (void)ev;
    (void)data;
    (void)ctx;
    if (!cad_visit_any())
        return;
    rc = x->ui_state(&app, &keys);
    if (pmk_s1_leaves(screen_up(), rc, keys)) {
        s1_open = 0;
        cad_visit_revoke(OMK_VISIT_END_LEAVE);
    } else if (!s1_open) {
        s1_open = 1;
        LOG(OMK_LOG_INFO, "the camera's half-press call with the shutter not pressed (keys %x, state %x): the visit stays",
            keys, app);
    }
}

/* Core task, every core pass from 50 ms */
static void s1_service(void)
{
    if (!s1_open)
        return;
    if (!cad_visit_any()) {
        s1_open = 0;
    } else if (!screen_up()) {
        s1_open = 0;
        cad_visit_revoke(OMK_VISIT_END_LEAVE);
    }
}

static void on_power(u32 event, void *ctx)
{
    (void)ctx;
    if (event == OMK_POWER_OFF || event == OMK_POWER_SLEEP) {
        cad_raw_close();
        cad_rawph_close(self);
    }
    if (event == OMK_POWER_OFF)
        cad_visit_revoke(OMK_VISIT_END_OFF);
    else if (event == OMK_POWER_SLEEP)
        cad_visit_revoke(OMK_VISIT_END_SLEEP);
}

/* The core loop: the first call says the modules are loaded (their handlers are in); then the mode names' upkeep
 * every TICK_MS, and core.stills_ready's word at every call (every core pass from 50 ms: a still that waits is released
 * as soon as the effects are ready - core's loop takes a quicker pace then) */
#define TICK_MS 500
static void tick(void *ctx)
{
    static u32 last;
    u32 now = api->ms();

    (void)ctx;
    if (!cad_ready || now - last >= TICK_MS) {
        last = now;
        if (!cad_ready) {
            cad_ready = 1;
            LOG(OMK_LOG_INFO, "the modules are ready");
        }
        cad_prof_service();
        cad_touch_service();
        cad_fx_service();
    }
    cad_fx_ready_service();
    cad_raw_service();
    cad_rawph_service();
    s1_service();
}

int ext_init(const omk_api *a, omk_mod *m, const omk_ext_api *t)
{
    int rc, entry;

    api = a;
    self = m;
    x = t;
    if (api->version < 25 || api->size < sizeof(*api) || x->version < OM5M2_EXT_LEVEL || x->size < sizeof(*x))
        return 1;                           /* OMKit without the registry, named events, declared claims, the platform's
                                               level 1 (om5m2.settings) */
    if (cad_prof_settings_find())
        return 7;                           /* core's settings service: the profile writes go through it */
    cad_claim = x->hook_begin(self);
    if (cad_claim < 0)
        return 6;
    if (x->ev_declare(self, CADDRV_EV_PM_KEY, OMK_PH_NOTIFY_BEFORE | OMK_PH_REPLACE | OMK_PH_NOTIFY_AFTER,
                      sizeof(omk_ev_pm_key), install_none, &ev_pm_key) ||
        x->ev_declare(self, CADDRV_EV_PM_ENTRY, OMK_PH_NOTIFY_BEFORE | OMK_PH_REPLACE | OMK_PH_NOTIFY_AFTER,
                      sizeof(omk_ev_pm_entry), install_none, &ev_pm_entry) ||
        x->ev_declare(self, CADDRV_EV_PROF_CHANGE, OMK_PH_NOTIFY_BEFORE | OMK_PH_NOTIFY_AFTER,
                      sizeof(omk_ev_prof_change), install_none, &ev_prof_change) ||
        x->ev_declare(self, CADDRV_EV_RAW_EDIT, OMK_PH_REPLACE, sizeof(omk_ev_raw_edit), install_none, &ev_raw_edit))
        return 2;
    rc = cad_pmkey_install();               /* the screen's keys: the base of visits, profile writes and picks */
    if (rc) {
        LOG(OMK_LOG_ERROR, "the picture mode screen's keys not hooked (%d): nothing to offer", rc);
        return 3;
    }
    if (cad_events_install())               /* the profile change, the UI's mode, stills sharpness */
        LOG(OMK_LOG_WARN, "core has no om5m2 events or still service: no profile change event, no stills sharpness "
            "below -2");
    if (cad_draw_install())                 /* the visits' drawing (Studio's screens) */
        LOG(OMK_LOG_WARN, "core has no drawing service (core.draw): visits open, nothing of theirs is drawn");
    if (cad_ut_reserve() || cad_trash_reserve() || cad_names_reserve() || cad_touch_reserve())
        return 3;                           /* words switched later: the timeout, the trash button, the mode names, touch */
    if (cad_raw_reserve())                  /* optional: without it the camera's RAW editing is its own */
        LOG(OMK_LOG_WARN, "no profiles in the RAW editing of Play: the firmware's code there is not as expected");
    if (cad_stack_reserve())                /* optional: without it focus stacking keeps the camera's list of lenses */
        LOG(OMK_LOG_WARN, "focus stacking: the camera's own list of lenses, no site for the change");
    entry = cad_entry_install();            /* optional: without it Studio opens from the screen's own keys only */
    if (entry)
        LOG(OMK_LOG_WARN, "no entry from the control panel (%d)", entry);
    if (api->on(self, OMK_EV_S1_API, OMK_PH_NOTIFY_BEFORE, 0, on_s1, 0))
        LOG(OMK_LOG_WARN, "no half-press event: a visit ends with the screen only");
    api->on_power(self, on_power, 0);
    if (api->every(self, 50, tick, 0))
        return 4;
    if (api->svc_offer(self, CADDRV_SVC, CADDRV_SVC_VERSION, &table, sizeof(table)))
        return 5;
    rc = x->hook_commit(cad_claim);         /* the last step: nothing fails after it (docs/extensions.md) */
    if (rc) {
        LOG(OMK_LOG_ERROR, "the claim not committed (%d): nothing of CADDRV's is in", rc);
        return 7;
    }
    LOG(OMK_LOG_INFO, "picture mode keys, visits, profile writes and picks%s", entry ? "" : ", control panel entry");
    /* After the claim (2026-12-18: the effects' setup - the image engine's programs and the lens - took 1-1.6 s of
       ext_init, and the control panel's entry went in only after it): the hooks are in first. A failure here leaves the
       effects out, nothing else */
    if (cad_fx_install())                   /* grain, glow and halation on the profiles' stills (core.stills_fx) */
        LOG(OMK_LOG_WARN, "core has no still effects service (core.stills_fx): profiles' effects kept, not made");
    if (cad_crop_install())                 /* the photo shapes of ours (core.crop) */
        LOG(OMK_LOG_WARN, "core has no photo crops (core.crop): none to choose");
    return 0;
}
