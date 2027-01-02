/* CADDRV: the picture mode screen's keys (event caddrv.pm_key), its entry from the super control panel
 * (caddrv.pm_entry), its timer and the trash button during a visit, and the profile change's dispatch
 * (caddrv.prof_change). drv.c of the Caduceus 0.2.0 queue (core 0004, 0014, 0050, 0069, 0070, 0087, 0090, 0093), here:
 * the hooks are claims through core's broker, the events are named. GUI task, CPU 0, unless said otherwise */
#include "cad.h"
#include "pmkey.h"
#include "uitime.h"

/* draw.c: the module's full drawing and the touch it routes */
int cad_full_ending(void);
void cad_settle_key(void);
int cad_full_up(void);
int cad_touch_route(void);
u32 cad_pm_timeout_ms(void);                /* visit.c */

#define TOUCH_POLL_MS 40                    /* a whole-screen visit's turn for the touch (touch_deliver) */

/* 1 while a press of OK (or its hold) or INFO is in the modules' handlers */
static volatile u32 pmk_ok_press;
static u32 pmk_dropped;                     /* keys dropped while a full drawing came down */
static u32 pmk_kept;                        /* the screen's timeouts kept off a full drawing (logged once a visit) */
static volatile u32 pmk_key_now;            /* the key of the press in progress */
static volatile u32 pmk_active;             /* 1 while any picture mode screen key is in the modules' handlers */
static volatile u32 pmk_repaint;            /* a module's drawing changed: the panel is drawn again after the handlers */
static volatile u32 pc_busy, pc_pending, pc_from, pc_to;    /* the profile change: in the handlers; waiting */

int cad_pm_key_active(void)
{
    return x->cpu() == 0 && pmk_active;
}

int cad_pc_busy(void)
{
    return pc_busy;
}

/* prof_write and prof_read: an OK / OK held / INFO press, a profile change, any key while a module's visit is up */
int cad_prof_window(void)
{
    return x->cpu() == 0 && (pmk_ok_press || pc_busy || (pmk_active && cad_visit_any()));
}

/* pm_select: the user's OK, or any key while a module's visit is up; not during a profile change */
int cad_select_window(void)
{
    return x->cpu() == 0 && !pc_busy && ((pmk_ok_press && pmk_key_now == OMK_KEY_OK) || (pmk_active && cad_visit_any()));
}

void cad_pm_repaint_want(void)
{
    if (x->cpu() == 0 && pmk_active)
        pmk_repaint = 1;
}

/* ------------------------------------------------------------------------------------------------------------------
 * The profile change: "om5m2.ui_write" notes it (the first of a write), "om5m2.ui_after_write" dispatches it once the
 * firmware's setter returned and the picture mode was rebuilt; the modules' writes go through the setter, whose own UI
 * writes come back and are not dispatched again (pc_busy) */
void cad_prof_changed(u32 from, u32 to)
{
    if (x->cpu() != 0 || pc_busy)
        return;
    if (!pc_pending)
        pc_from = from;
    pc_to = to;
    pc_pending = 1;
}

static void pc_orig(void *data, void *ctx)
{
    (void)data;
    (void)ctx;                              /* nothing to replace */
}

void cad_prof_change_run(void)
{
    omk_ev_prof_change d;

    if (x->cpu() != 0 || !pc_pending || pc_busy)
        return;
    pc_pending = 0;
    if (pc_from == pc_to)
        return;
    d.from = pc_from;
    d.to = pc_to;
    pc_busy = 1;
    x->ev_raise(self, ev_prof_change, &d, pc_orig, 0);
    pc_busy = 0;
}

/* ------------------------------------------------------------------------------------------------------------------
 * The screen's panel update, as the screen runs it after an action that changed something (FUN_60ec8d94: the
 * direct-setting screen object, +4 its panel, the panel's method 0): the items are drawn again, the strip with them */
void cad_pm_repaint(void)
{
    u32 o = *(volatile u32 *)SCR_OBJ, p, vt, fn;

    if (!ram_ptr(o))
        return;
    p = *(volatile u32 *)(o + 4);
    if (!ram_ptr(p))
        return;
    vt = *(volatile u32 *)p;
    if (!ram_ptr(vt))
        return;
    fn = *(volatile u32 *)vt;
    if (fn < CODE_LO || fn >= CODE_HI)
        return;
    cad_call_a0(fn, p);
}

#define PM_NEXT_ARGS 0x6235f404             /* 0x60f150e8's block: the arguments of the state a screen goes to */
#define PM_NEXT_ARGS_N 14                   /* halfwords */
#define PM_NEXT_SET 0x60f150e8              /* its setter: mov PM_NEXT_ARGS,a1 first, checked once */
static const u8 pm_next_head[6] = {0xfc, 0xdd, 0x04, 0xf4, 0x35, 0x62};

static void pm_next_clear(void)
{
    static int code_ok = -1;
    u32 i;

    if (code_ok < 0) {
        code_ok = 1;
        for (i = 0; i < sizeof(pm_next_head); i++)
            if (((const volatile u8 *)(PM_NEXT_SET + UNCACHED))[i] != pm_next_head[i])
                code_ok = 0;
    }
    if (code_ok)
        for (i = 0; i < PM_NEXT_ARGS_N; i++)
            ((volatile u16 *)PM_NEXT_ARGS)[i] = 0;
}

/* ------------------------------------------------------------------------------------------------------------------
 * The screen's timer restarted with `ms` on its container (*SCR_OBJ), when the container's +92 is 1, as the container
 * does itself after a consumed command; the timer's code checked once (its first bytes). 1 done */
static const u8 ut_timer_head[8] = {0x87, 0x82, 0xdd, 0xef, 0x8a, 0xe6, 0xff, 0x00};
static int poll_armed;                      /* 1 - the timer last armed is the touch's turn (TOUCH_POLL_MS) */

static int pm_timer_set(u32 ms)
{
    static int code_ok = -1;
    u32 c = *(volatile u32 *)SCR_OBJ, i;

    if (code_ok < 0) {
        code_ok = 1;
        for (i = 0; i < sizeof(ut_timer_head); i++)
            if (((const volatile u8 *)(UT_TIMER + UNCACHED))[i] != ut_timer_head[i])
                code_ok = 0;                /* another firmware: the screen keeps its own timer */
    }
    if (!code_ok || !ram_ptr(c))
        return 0;
    c = *(volatile u32 *)c;
    if (!ram_ptr(c) || *(volatile u32 *)(c + 92) != 1)
        return 0;
    cad_ui_timer(ms, c);
    poll_armed = ms == TOUCH_POLL_MS;
    return 1;
}

/* visit_wake: one key of the module's own, later. It rides on the screen's timer, which takes its short turns meanwhile
 * as it does for the touch. A visit over or another one: its generation no longer holds, nothing comes */
static omk_mod *wake_mod;
static u32 wake_gen, wake_from, wake_ms;    /* wake_gen 0: none asked for */

int cad_visit_wake(omk_mod *m, u32 gen, u32 ms)
{
    if (!cad_pm_key_active() || !cad_visit_valid(m, gen))
        return -1;
    wake_mod = m;
    wake_from = cad_ms();
    wake_ms = ms;
    wake_gen = ms ? gen : 0;
    return 0;
}

static int wake_waits(void)
{
    if (wake_gen && !cad_visit_valid(wake_mod, wake_gen))
        wake_gen = 0;
    return wake_gen != 0;
}

/* The Play button's release during a visit (D460). The camera sends none while it shoots (OM-Emu: the press alone, 0x9010; in Play
 * both come). So while a press a visit had is not let go, the screen's timer takes its short turns and the button's state is asked
 * for in each: the firmware's own key state, the one core's safe mode asks for INFO */
static int play_down;

static u32 visit_timer_ms(void)
{
    return cad_full_up() && cad_visit_any() && (cad_touch_route() || wake_waits() || play_down) ? TOUCH_POLL_MS : cad_pm_timeout_ms();
}

static void pm_activity(void)
{
    pm_timer_set(visit_timer_ms());
}

/* ------------------------------------------------------------------------------------------------------------------
 * The trash button during a visit (0.2.0 core 0069): state 0x418's action table gives Delete its own action
 * 0x60ed6476 (word 0x61234464), which calls the action's body past its entry - never the entry, where the key hook is.
 * During a module's visit the word points at the entry instead, so the press comes as 0x9016; the firmware's own word
 * again when the visit ends. A RAM word of the state table (section 7 data: a sleep's unpacking puts the stock word
 * back), reserved in CADDRV's claim at its stock value and switched in the GUI task through the broker */
#define PM_DELETE_WORD 0x61234464
#define PM_DELETE_STOCK 0x60ed6476

int cad_trash_reserve(void)
{
    return x->hook_word(cad_claim, PM_DELETE_WORD, PM_DELETE_STOCK, PM_DELETE_STOCK);
}

void cad_pm_trash_route(int on)
{
    static int told;

    if (x->cpu() != 0)
        return;
    if (on) {
        if (!x->word_set(cad_claim, PM_DELETE_WORD, PM_DELETE_STOCK, PMK_ACTION) && !told++)
            LOG(OMK_LOG_INFO, "pm: the trash button to the module's visit");
    } else
        x->word_set(cad_claim, PM_DELETE_WORD, PMK_ACTION, PM_DELETE_STOCK);
}

/* ------------------------------------------------------------------------------------------------------------------
 * The entry from the super control panel (0.2.0 API 33). The panel's Picture Mode cell calls 0x60f14fee (the screen's
 * origin) and then jumps to the screen's dispatcher (cad_tramp_scp_pm arms the entry first); the screen's constructor
 * ends with its show call (cad_tramp_pm_built): after it, with the screen built and stored and the origin still the one
 * armed, the modules see the entry once, with a visit's key window (no profile write), and the screen is drawn again
 * if one drew. An armed entry not followed by the screen within ENTRY_MS is dropped; any picture mode key drops it */
#define SCP_PM_SITE 0x60ecf516              /* call 0x60f14fee,[],0 (7 bytes), then jmp 0x60ecf71f */
#define PM_BUILT_SITE 0x60ed5df9            /* call 0x608f0a26,[],4 (7 bytes), method 1064 (1), ret [d2,a2,a3],32 */
#define PM_ORIGIN 0x61e591a4                /* u16, 0x60f14fee / 0x60f14ff7 */
#define ENTRY_MS 2000
#define PM_LEAVE_MS 100                     /* OMK_PM_LEAVE_SHOOTING: the screen's timeout after its repaint */
#define PM_STATE_SHOOTING 0x108             /* the state the screen's own OK on the strip goes to (OM-Emu, stock) */
#define PM_LEAVE_HIDE_MS 1000
#define ENTRY_POLL_MS 100
#define ENTRY_WAIT_MS 6000

static volatile u32 entry_armed, entry_origin, entry_ms, entry_count;
static volatile u32 pm_leave_ms;            /* OMK_PM_LEAVE_SHOOTING from a full drawing: when (cad_stamp), 0 none */
static volatile u32 entry_wait;             /* cad_stamp of an early entry; 0 none (0.2.0 core 0087) */
#define PM_ORIGIN_SCP 1                     /* PM_ORIGIN after the control panel's Picture Mode cell (OM-Emu, stock 1.1) */
static volatile u32 built_seen, late_done;  /* a screen built since the hooks are in; the late screen's check done */

/* 2026-12-18 (a camera log, runs EE897905 and D9F9C964): the control panel's Picture Mode opened before CADDRV's
 * hooks were in - the screen built, its entry never seen - stays the camera's screen, Studio never opens. In the GUI
 * task (CPU 0), at the first event CADDRV sees there (the screen's key or timer, a UI read while it draws): a screen
 * up that came from the control panel and was not built since the hooks are in is such an entry, late - it waits for
 * the modules as an early entry does (entry_wait), then the modules have it. Once a run. 1 - it is one */
static int late_entry(void)
{
    if (late_done || built_seen || entry_wait || x->cpu() != 0 || !ram_ptr(*(volatile u32 *)SCR_OBJ))
        return 0;
    late_done = 1;
    if (*(volatile u16 *)PM_ORIGIN != PM_ORIGIN_SCP || cad_visit_any())
        return 0;
    entry_wait = cad_stamp();
    LOG(OMK_LOG_INFO, "pm: the screen opened from the control panel before CADDRV's hooks were in: its entry, late");
    return 1;
}

/* prof.c's UI read handler (GUI task): a late entry starts its wait on the screen's timer */
void cad_pm_late(void)
{
    if (late_entry() && !pm_timer_set(ENTRY_POLL_MS))
        entry_wait = 0;                     /* no timer of this firmware's: the screen's next key or timeout has it */
}

/* draw.c: 1 - the screen is on its way to shooting after a module's full drawing went down (its own controls stay out
 * of its panel updates meanwhile) */
int cad_pm_leaving(void)
{
    u32 t = pm_leave_ms;

    return t && cad_ms() - t < PM_LEAVE_HIDE_MS;
}

/* The bytes around both sites as on firmware 1.1: {address, n, bytes} */
static const struct {
    u32 addr;
    u8 n, bytes[13];
} entry_ctx[] = {
    {0x60ecf50e, 8, {0x9f, 0x04, 0x80, 0x18, 0xf8, 0x93, 0x0c, 0x8c}},      /* mov 4,a3; mov 24,d0; movhu d0,(12,sp); mov d3,d0 */
    {0x60ecf51b, 5, {0x00, 0x00, 0xcc, 0x02, 0x02}},                         /* the call's end; jmp 0x60ecf71f */
    {0x60ecf71f, 3, {0xf8, 0xbe, 0x0c}},                                     /* movhu (12,sp),d2 */
    {0x60f14fee, 9, {0xfc, 0x83, 0xa4, 0x91, 0xe5, 0x61, 0xde, 0x00, 0x00}},/* movhu d0,(PM_ORIGIN); retf */
    {0x60ed5df3, 6, {0xfc, 0x80, 0xf4, 0x88, 0xe5, 0x61}},                   /* mov a0,(SCR_OBJ) */
    {0x60ed5dfe, 13, {0x00, 0x04, 0xf0, 0x04, 0x80, 0x01, 0xfa, 0x25, 0x28, 0x04, 0xf0, 0xf1, 0xdf}},
    {0x60ed5e0b, 2, {0xb0, 0x20}},                                           /* ret [d2,a2,a3],32 */
};

int cad_entry_install(void)
{
    static const u8 scp[5] = {0xdd, 0xd8, 0x5a, 0x04, 0x00};    /* call 0x60f14fee */
    static const u8 built[5] = {0xdd, 0x2d, 0xac, 0xa1, 0xff};  /* call 0x608f0a26 */
    u8 b[13];
    u32 i, k;
    int rc;

    for (i = 0; i < sizeof(entry_ctx) / sizeof(entry_ctx[0]); i++) {
        if (x->code_read(entry_ctx[i].addr, b, entry_ctx[i].n))
            return 4;
        for (k = 0; k < entry_ctx[i].n; k++)
            if (b[k] != entry_ctx[i].bytes[k]) {
                LOG(OMK_LOG_WARN, "pm: no entry from the control panel: firmware code at %x differs",
                    entry_ctx[i].addr + k);
                return 4;
            }
    }
    rc = cad_jump(PM_BUILT_SITE, built, cad_tramp_pm_built);    /* both into CADDRV's claim */
    if (!rc)
        rc = cad_jump(SCP_PM_SITE, scp, cad_tramp_scp_pm);
    return rc;
}

/* cad_tramp_scp_pm, before the origin is stored: the panel's Picture Mode cell opens the screen. Returns the origin */
u32 cad_pm_entry_arm(u32 origin)
{
    if (x->cpu() == 0) {
        entry_origin = origin & 0xffff;
        entry_ms = cad_ms();
        entry_armed = 1;
    }
    return origin;
}

static void entry_orig(void *data, void *ctx)
{
    (void)ctx;
    ((omk_ev_pm_entry *)data)->taken = 0;   /* nobody took it: the screen as the camera has it */
}

/* The control panel's entry to the modules */
static void entry_give(u32 late)
{
    omk_ev_pm_entry d;
    u32 taken;

    d.from = OMK_PM_FROM_SCP;
    d.item = cad_setting_read(PMK_ITEM_NOW) & 0xffff;
    d.taken = 1;
    pmk_active = 1;
    pmk_repaint = 0;
    x->ev_raise(self, ev_pm_entry, &d, entry_orig, 0);
    taken = d.taken;
    pmk_active = 0;
    entry_count++;
    LOG(OMK_LOG_INFO, "pm: entry %u from the control panel (item %u, %u ms): %s", entry_count, d.item, late,
        taken ? (cad_visit_any() ? "a module's visit" : "taken") : "the camera's screen");
    if (pmk_repaint)
        cad_pm_repaint();
    pmk_repaint = 0;
    if (taken && cad_visit_any()) {         /* touch from the visit's start */
        cad_touch_flush();
        if (cad_full_up() && cad_touch_route())
            pm_timer_set(TOUCH_POLL_MS);
    }
}

/* cad_tramp_pm_built: the constructor has built, stored and shown the screen */
void cad_pm_built(void)
{
    u32 late, origin;

    if (x->cpu() != 0)
        return;
    built_seen = 1;                         /* screens from now on: their entry is seen here (late_entry: none before) */
    entry_wait = 0;                         /* a screen built anew: no older wait goes on */
    if (!entry_armed)
        return;
    entry_armed = 0;
    late = cad_ms() - entry_ms;
    origin = *(volatile u16 *)PM_ORIGIN;
    if (late > ENTRY_MS || origin != entry_origin || !ram_ptr(*(volatile u32 *)SCR_OBJ)) {
        LOG(OMK_LOG_INFO, "pm: control panel entry dropped (%u ms, origin %u / %u)", late, origin, entry_origin);
        return;
    }
    if (!cad_ready) {                       /* the modules not ready: the screen waits for them (0.2.0 core 0087) */
        if (pm_timer_set(ENTRY_POLL_MS)) {
            entry_wait = cad_stamp();
            LOG(OMK_LOG_INFO, "pm: control panel entry before the modules are ready (%u ms): waiting for them", late);
        } else
            LOG(OMK_LOG_INFO, "pm: control panel entry before the modules are ready (%u ms); no timer: the camera's "
                "screen stays", late);
        return;
    }
    entry_give(late);
}

/* ------------------------------------------------------------------------------------------------------------------
 * The screen's keys */
int cad_pmkey_install(void)
{
    static const u8 stock[5] = {0xcf, 0xf0, 0xf8, 0xfe, 0xc8};  /* movm [d2,d3,a2,a3],(sp); add -56,sp */

    return cad_jump(PMK_ACTION, stock, cad_tramp_pmkey);
}

static void pmkey_orig(void *data, void *ctx)
{
    cad_regs *r = ctx;
    omk_ev_pm_key *d = data;

    r->result = cad_orig_pmkey(r);
    d->leave = r->result;
}

static void touch_orig(void *data, void *ctx)
{
    (void)data;
    (void)ctx;                              /* nobody took it: dropped, the firmware never sees a touch here */
}

/* From the screen's timer during a whole-screen visit: the queued gestures to the modules */
static void touch_deliver(void)
{
    omk_ev_pm_key d;
    u32 g, tx, ty, n = 0;

    while (n < 16 && cad_touch_next(&g, &tx, &ty)) {
        n++;
        d.key = OMK_KEY_TOUCH;
        d.code = g;
        d.steps = (s32)g;
        d.leave = 0;
        d.item = cad_setting_read(PMK_ITEM_NOW) & 0xffff;
        d.x = tx;
        d.y = ty;
        pmk_key_now = OMK_KEY_TOUCH;
        pmk_active = 1;
        x->ev_raise(self, ev_pm_key, &d, touch_orig, 0);
        pmk_active = 0;
        pmk_key_now = 0;
        if (!cad_visit_any())               /* the module ended its visit */
            break;
    }
    if (n && pmk_repaint && cad_visit_any())
        cad_pm_repaint();
    pmk_repaint = 0;
}

/* From the screen's timer too: the wake asked for, once its time is over */
static void wake_deliver(void)
{
    omk_ev_pm_key d;

    if (!wake_waits() || cad_ms() - wake_from < wake_ms)
        return;
    wake_gen = 0;
    d.key = OMK_KEY_WAKE;
    d.code = 0;
    d.steps = 0;
    d.leave = 0;
    d.item = cad_setting_read(PMK_ITEM_NOW) & 0xffff;
    d.x = d.y = 0;
    pmk_key_now = OMK_KEY_WAKE;
    pmk_active = 1;
    x->ev_raise(self, ev_pm_key, &d, touch_orig, 0);
    pmk_active = 0;
    pmk_key_now = 0;
    if (pmk_repaint && cad_visit_any())
        cad_pm_repaint();
    pmk_repaint = 0;
    cad_rawph_gui();
}

static void play_deliver(void)
{
    omk_ev_pm_key d;

    if (!play_down || !cad_key_up(PMK_PLAY_CODE))
        return;
    play_down = 0;
    d.key = OMK_KEY_PLAY_UP;
    d.code = PMK_PLAY_UP;
    d.steps = 0;
    d.leave = 0;
    d.item = cad_setting_read(PMK_ITEM_NOW) & 0xffff;
    d.x = d.y = 0;
    pmk_key_now = OMK_KEY_PLAY_UP;
    pmk_active = 1;
    x->ev_raise(self, ev_pm_key, &d, touch_orig, 0);
    pmk_active = 0;
    pmk_key_now = 0;
    if (pmk_repaint && cad_visit_any())
        cad_pm_repaint();
    pmk_repaint = 0;
}

/* From the trampoline: the screen's action with the modules' handlers around it. A key taken by a REPLACE handler
 * never reaches the firmware; the screen then does what the handler left in `leave` */
void cad_hook_pmkey(cad_regs *r)
{
    omk_ev_pm_key d;
    int taken, soon;

    if (x->cpu() != 0) {
        r->result = cad_orig_pmkey(r);
        return;
    }
    entry_armed = 0;                        /* the screen is past its entry */
    d.code = r->d0 & 0xffff;
    if (late_entry() && d.code != PMK_TIMEOUT && (d.code & 1) && !pm_timer_set(ENTRY_POLL_MS))
        entry_wait = 0;                     /* a late entry (a timeout: below at once; a release: on the timer; a press:
                                               the user's choice, as for an early entry) */
    if (entry_wait && cad_ms() - entry_wait > ENTRY_WAIT_MS + 1000)
        entry_wait = 0;                     /* stale (the screen went another way): forgotten */
    if (entry_wait) {                       /* an early entry waits for the modules */
        u32 waited = cad_ms() - entry_wait;

        if (d.code != PMK_TIMEOUT && (d.code & 1)) {
            /* a release - the OK that opened the screen lets go on it - is no choice of the user's: the wait goes on */
        } else if (d.code != PMK_TIMEOUT) {
            entry_wait = 0;
            LOG(OMK_LOG_INFO, "pm: the wait for the modules ended by a key (%x) after %u ms: the camera's screen",
                d.code, waited);
        } else if (cad_ready) {
            entry_wait = 0;
            LOG(OMK_LOG_INFO, "pm: the modules ready after %u ms on the screen: the entry given", waited);
            entry_give(waited);
            r->result = 0;
            return;
        } else if (waited < ENTRY_WAIT_MS && pm_timer_set(ENTRY_POLL_MS)) {
            r->result = 0;
            return;
        } else {
            entry_wait = 0;
            LOG(OMK_LOG_INFO, "pm: the modules not ready after %u ms: back to shooting", waited);
            if (pm_timer_set(PM_LEAVE_MS)) {
                r->result = 0;
                return;
            }
        }
    }
    if (d.code == PMK_TIMEOUT && cad_full_ending())
        cad_settle_key();                   /* the tables back at the screen's own key, then its timeout closes it */
    if (d.code == PMK_TIMEOUT && poll_armed && !(cad_visit_any() && cad_full_up())) {
        /* The touch's turn, armed while a full-screen visit was up, comes due after the visit ended with the screen
           staying (MENU to the camera's own screen, a module's own end): it is no timeout of the screen's. The screen
           gets its own time again, as after a consumed command */
        poll_armed = 0;
        if (pm_timer_set(cad_pm_timeout_ms())) {
            r->result = 0;
            return;
        }
    }
    if (cad_full_ending()) {                /* a full drawing is coming down: no key reaches the screen or a module */
        if (d.code == PMK_TIMEOUT && !pm_timer_set(PM_LEAVE_MS)) {
            r->result = cad_orig_pmkey(r);  /* no timer of this firmware's: the timeout as the camera has it */
            if (r->result)
                cad_visit_revoke(OMK_VISIT_END_LEAVE);
            return;
        }
        if (!pmk_dropped++)
            LOG(OMK_LOG_INFO, "pm: keys dropped while a full screen comes down (first %x)", d.code);
        r->result = 0;
        return;
    }
    pmk_dropped = 0;
    if (d.code == PMK_TIMEOUT && cad_visit_any() && cad_full_up()) {
        /* A full-screen visit has no timeout: the screen's timer starts again and the visit stays until its module
           ends it, a half-press or sleep. The timer is the touch's turn too (TOUCH_POLL_MS) */
        if (cad_touch_route())
            touch_deliver();
        if (cad_visit_any() && cad_full_up())
            wake_deliver();
        if (cad_visit_any() && cad_full_up())
            play_deliver();
        if (cad_visit_any() && cad_full_up())
            cad_iso_gui();
        if (cad_visit_any() && cad_full_up() ? pm_timer_set(visit_timer_ms()) : 0) {
            if (!pmk_kept++)
                LOG(OMK_LOG_INFO, "pm: timeout kept off a full-screen visit%s",
                    cad_touch_route() ? "; touch to it every 40 ms" : "");
            r->result = 0;
            return;
        }
    }
    if (!cad_visit_any())
        pmk_kept = play_down = 0;
    if (d.code == PMK_TIMEOUT && cad_visit_any()) {
        /* The screen's timeout with a module's drawing up: the drawing goes down first and the screen draws itself
           again, then its timer, due in PM_LEAVE_MS, closes it */
        cad_visit_revoke(OMK_VISIT_END_LEAVE);
        cad_pm_repaint();
        if (pm_timer_set(PM_LEAVE_MS)) {
            r->result = 0;
            return;
        }
    }
    d.key = pmk_key(d.code);
    d.steps = d.key == OMK_KEY_DIAL_FRONT || d.key == OMK_KEY_DIAL_REAR ? (s32)r->a1 : 0;
    d.leave = 0;
    d.x = d.y = 0;
    d.item = cad_setting_read(PMK_ITEM_NOW) & 0xffff;
    pmk_ok_press = d.key == OMK_KEY_OK || d.key == OMK_KEY_OK_HOLD || d.key == OMK_KEY_INFO;
    pmk_key_now = d.key;
    pmk_active = 1;
    taken = !x->ev_raise(self, ev_pm_key, &d, pmkey_orig, r);
    if (d.key == OMK_KEY_PLAY)
        play_down = taken && cad_visit_any();
    soon = taken && d.leave == OMK_PM_LEAVE_SHOOTING;
    if (taken)
        r->result = soon ? 0 : d.leave;
    pmk_active = 0;
    pmk_ok_press = 0;
    pmk_key_now = 0;
    if (soon) {                             /* the screen stays for this key: a full drawing goes down and the screen
                                               draws itself again; then its own timeout, due in PM_LEAVE_MS, takes it
                                               to shooting as the camera does */
        pm_leave_ms = cad_full_up() || cad_full_ending() ? cad_stamp() : 0;
        if (cad_visit_any())
            cad_visit_revoke(OMK_VISIT_END_LEAVE);
        cad_pm_repaint();
        if (!pm_timer_set(PM_LEAVE_MS)) {
            pm_leave_ms = 0;
            r->result = PM_STATE_SHOOTING;  /* no timer of this firmware's: the state, as the action's end gives it */
            pm_next_clear();
        }
    } else if (taken && r->result)
        pm_next_clear();                    /* as the action's own end for every state it goes to (0x60ed5ce4) */
    if (r->result) {                        /* the screen closes: a visit over it ends */
        cad_visit_revoke(OMK_VISIT_END_LEAVE);
        pm_leave_ms = 0;
    } else {
        if (taken && !soon && cad_visit_any())  /* a key of the visit is the user's activity: the screen stays its time */
            pm_activity();
        if (pmk_repaint && !soon)
            cad_pm_repaint();
    }
    pmk_repaint = 0;
}
