/* The Caduceus modules on OMKit 0.3.0 with CADDRV (omkit3/README.md): CADCOLOR, CADWB and CADPMTO are written against
 * the API of OMKit 0.2.0 with the Caduceus queue (API 51; its headers in omkit3/sdk020). On 0.3.0 the same sources are
 * built with this file and -Dmodule_init=cad_module_init: the real entry below gives the module a table in the 0.2.0
 * layout - core's own functions for API 1..20 (the same in both), the ISP extras from core (API 25 on 0.3.0), and the
 * Caduceus functions (0.2.0 API 21..51) from CADDRV's service "caddrv.ui"; the numbered events of the queue (3 PM key,
 * 4 profile change, 5 PM entry) become CADDRV's named events. What CADDRV or 0.3.0 do not have answers -3, "not on
 * this firmware", which every caller already handles. Nothing of the module's own code changes. */
#undef module_init
#include <stddef.h>
#include "omk_api.h"
#include "caddrv.h"

int cad_module_init(const omk_api *api, omk_mod *self);

/* OMKit 0.3.0's table past API 20 (src/sdk/include/omk_api.h there: API 21, 22 lens and ND; 23 services; 24 named
 * events; 25 the ISP owner's extras) */
typedef struct {
    u8 base[offsetof(omk_api, ui_timeout)];
    void *lens_list, *look_lens, *nd_steps;
    int (*svc_offer)(omk_mod *m, const char *name, u32 version, const void *table, u32 size);
    int (*svc_find)(omk_mod *m, const char *name, u32 min_version, const void **table, u32 *size);
    int (*on_named)(omk_mod *m, const char *name, u32 phase, int priority, omk_handler fn, void *ctx);
    int (*isp_camera_gamma)(omk_mod *m, u32 kind, u16 *gamma, u32 *id);
    int (*isp_camera_tone)(omk_mod *m, u32 kind, u16 *tone, u32 *id);
    int (*isp_mode_base)(omk_mod *m, u32 kind, u32 mode, u16 *tone, u16 *gains, u32 *code);
} api030;

static omk_api t;
static const api030 *real;

/* -3: not on this firmware */
static int no_timeout(omk_mod *m, u32 s, u32 ms) { (void)m; (void)s; (void)ms; return -3; }
static int no_gamma(omk_mod *m, u32 k, u16 *g, u32 *id) { (void)m; (void)k; (void)g; (void)id; return -3; }
static int no_write(omk_mod *m, const u16 *c, const s16 *v, u32 n) { (void)m; (void)c; (void)v; (void)n; return -3; }
static int no_read(omk_mod *m, const u16 *c, s16 *v, u32 n) { (void)m; (void)c; (void)v; (void)n; return -3; }
static u32 no_begin(omk_mod *m, u32 s, omk_visit_fn e, void *c) { (void)m; (void)s; (void)e; (void)c; return 0; }
static int no_end(omk_mod *m, u32 g) { (void)m; (void)g; return -1; }
static u32 no_now(omk_mod *m) { (void)m; return 0; }
static int no_draw(omk_mod *m, u32 g, const void *c, u32 s) { (void)m; (void)g; (void)c; (void)s; return -4; }
static int no_prof_v(omk_mod *m, u32 p, s32 v) { (void)m; (void)p; (void)v; return -3; }
static int no_step(omk_mod *m, u32 s) { (void)m; (void)s; return -3; }
static int no_select(omk_mod *m, u32 p) { (void)m; (void)p; return -3; }
static u32 no_mode(void) { return OMK_PROF_NONE; }
static int no_stock(u32 i, u32 *p) { (void)i; (void)p; return -3; }
static int no_fx(omk_mod *m, u32 p, const omk_prof_fx *f) { (void)m; (void)p; (void)f; return -3; }
static u32 no_custom(void) { return 0; }
static int no_name(omk_mod *m, u32 p, const char *s) { (void)m; (void)p; (void)s; return -3; }
static int no_cc(omk_mod *m, const s16 *v) { (void)m; (void)v; return -3; }
static int no_sub(omk_mod *m, const char *n, const void *a, const void **b) { (void)m; (void)n; (void)a; (void)b; return -3; }
static int no_base(omk_mod *m, u32 k, u32 md, u16 *tn, u16 *g, u32 *c) { (void)m; (void)k; (void)md; (void)tn; (void)g; (void)c; return -3; }
static int no_natural(void) { return 0; }
static u32 no_stock_now(void) { return 0; }

static const char *const named[] = {0, 0, 0, CADDRV_EV_PM_KEY, CADDRV_EV_PROF_CHANGE, CADDRV_EV_PM_ENTRY};

/* The queue's numbered events 3..5 by CADDRV's names; core's own (1, 2) as they are */
static int on(omk_mod *m, u32 event, u32 phase, int priority, omk_handler fn, void *ctx)
{
    const omk_api *a = (const omk_api *)real;

    if (event >= 3 && event <= 5)
        return real->on_named(m, named[event], phase, priority, fn, ctx);
    return a->on(m, event, phase, priority, fn, ctx);
}

int module_init(const omk_api *a, omk_mod *self)
{
    const caddrv_ui *c = 0;
    const void *tab = 0;
    u32 size = 0;
    u32 i;

    real = (const api030 *)a;
    if (a->version < 25 || a->size < sizeof(api030))
        return 90;                          /* not OMKit 0.3.0 with the Caduceus core patches */
    for (i = 0; i < sizeof(real->base); i++)
        ((u8 *)&t)[i] = real->base[i];
    t.version = OMK_API_VERSION;
    t.size = sizeof(t);
    t.on = on;
    if (!real->svc_find(self, CADDRV_SVC, CADDRV_SVC_VERSION, &tab, &size) && size >= sizeof(caddrv_ui))
        c = tab;
    else
        a->log(self, OMK_LOG_WARN, "no CADDRV (OMKIT\\EXT\\CADDRV.OMX, [extensions] caddrv = on): no picture mode keys, "
               "visits or profile writes");
    t.ui_timeout = c ? c->ui_timeout : no_timeout;
    t.isp_camera_gamma = real->isp_camera_gamma ? real->isp_camera_gamma : no_gamma;
    t.prof_write = c ? c->prof_write : no_write;
    t.prof_read = c ? c->prof_read : no_read;
    t.visit_begin = c ? c->visit_begin : no_begin;
    t.visit_end = c ? c->visit_end : no_end;
    t.visit_now = c ? c->visit_now : no_now;
    t.ui_draw = c ? c->ui_draw : no_draw;
    t.prof_sharp = c ? c->prof_sharp : no_prof_v;
    t.nd_ext = no_step;                     /* CADND retired: OMKit's LIVEND has ND32 / ND64 */
    t.pm_select = c ? c->pm_select : no_select;
    t.pm_mode = c ? c->pm_mode : no_mode;
    t.pm_stock = c ? c->pm_stock : no_stock;
    t.isp_camera_tone = real->isp_camera_tone ? real->isp_camera_tone : no_gamma;
    t.prof_effects = no_fx;                 /* glow, halation, grain on profiles: no base on 0.3.0 yet */
    t.pm_custom = c ? c->pm_custom : no_custom;
    t.pm_name = c ? c->pm_name : no_name;
    t.cc_values = no_cc;                    /* Color Creator hosting dropped (omkit3/DECISIONS.md D8) */
    t.sub_load = no_sub;
    t.isp_mode_base = real->isp_mode_base ? real->isp_mode_base : no_base;
    t.pm_natural = c ? c->pm_natural : no_natural;
    t.pm_stock_now = c ? c->pm_stock_now : no_stock_now;
    return cad_module_init(&t, self);
}
