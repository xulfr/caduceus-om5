/* CADDRV: a visit's drawing (0.2.0 API 28, 30) through core's drawing service "core.draw" (omk_draw.h). Core's Color
 * Creator renderer (editor.c, CPU 1) draws the CANI on the picture mode screen's strip (256 x 256) or over the whole
 * screen (720 x 480, the camera's C3D kind 7); CADDRV is the screen's owner there and keeps what is Studio's: whose
 * visit may draw, the panel drawn again after a key (cad_pm_repaint_want), the way to shooting after a whole-screen
 * drawing (cad_pm_leaving).
 *
 * Touch to a whole-screen visit (0.2.0 core 0046-0050, API 44): the gesture engine 0x601ac742 calls one registered
 * callback, the word TP_CB (a0 = the record: +0 the gesture, +4 a pointer to u16 x, y on the 720 x 480 screen, +8 / +12
 * a slide's or flick's extra). CADDRV's region of the broker holds the word: the core task (cad_touch_service) switches
 * it to cad_tramp_touch (thunks.s) once the engine registered, again if it registers anew. cad_touch_seen (the touch
 * task, CPU 0) copies each gesture into the ring and holds a touch back from the camera from its press (0x10) to the
 * next press while a whole-screen drawing is up - every gesture of it, its lift-off too (rounds 15 and 16 on the
 * camera: such a touch reached the picture mode screen under Studio's drawing, which closed, and once stopped taking
 * keys). pmkey.c hands the held gestures to the modules as OMK_KEY_TOUCH from the screen's timer (GUI task),
 * raw.c over the RAW edit's Yes / No from an event.
 * [CADDRV] touch = hold (the default) | pass - every touch the camera's; touch_log = on - each gesture logged. The
 * ring, the flags and cad_touch_orig are read and written only through the uncached alias */
#include "cad.h"
#include "omk_draw.h"

#define RAW_TRIES 5
static const omk_draw *dr;

/* ext_init: the service; 0, or 1 - this core offers none (no drawing, visits still open) */
int cad_draw_install(void)
{
    const void *t;
    u32 size;

    if (api->svc_find(self, OMK_DRAW_SVC, OMK_DRAW_VERSION, &t, &size) || size < sizeof(omk_draw))
        return 1;
    dr = t;
    if (dr->begin(self, OMK_SCREEN_PICTMODE, cad_pm_repaint_want, cad_pm_leaving)) {
        dr = 0;
        return 1;
    }
    dr->begin(self, OMK_SCREEN_RAWEDIT, 0, 0);
    return 0;
}

/* 0.2.0 core/ui.c ui_draw: the visit's owner only; the service checks the drawing whole */
int cad_ui_draw(omk_mod *m, u32 gen, const void *cani, u32 size)
{
    int rc, screen, tries = 0;

    if (!m || !cani)
        return -1;
    screen = cad_visit_screen(m, gen);
    if (!screen)
        return -2;
    if (!dr)
        return -4;
    if (screen == OMK_UI_RAWEDIT) {
        /* No timer of this screen's brings a refused drawing again: the renderer's few milliseconds with the other buffer
         * are waited for, here in the GUI task */
        while ((rc = dr->draw(self, OMK_SCREEN_RAWEDIT, cani, size)) == -3 && ++tries <= RAW_TRIES)
            cad_sleep(10);
        return rc ? rc : cad_raw_dress() ? -4 : 0;
    }
    rc = dr->draw(self, OMK_SCREEN_PICTMODE, cani, size);
    if (rc == -4)
        LOG(OMK_LOG_WARN, "a drawing not shown: not on this firmware or no memory");
    return rc;
}

void cad_draw_off(u32 screen)
{
    if (dr)
        dr->off(self, screen == OMK_UI_RAWEDIT ? OMK_SCREEN_RAWEDIT : OMK_SCREEN_PICTMODE);
    if (screen == OMK_UI_RAWEDIT)
        cad_raw_undress();
}

int cad_draw_go(void)
{
    return dr && dr->go(self, OMK_SCREEN_RAWEDIT);
}

int cad_full_ending(void)
{
    return dr ? (dr->state(OMK_SCREEN_PICTMODE) & OMK_DRAW_FULL_ENDING) != 0 : 0;
}

void cad_settle_key(void)
{
    if (dr)
        dr->settle(self, OMK_SCREEN_PICTMODE);
}

int cad_full_up(void)
{
    return dr ? (dr->state(OMK_SCREEN_PICTMODE) & OMK_DRAW_FULL_UP) != 0 : 0;
}

#define TP_ON 0x620c894cu                   /* u8, 1 - the engine registered (tp_gesture_register 0x601ac566) */
#define TP_CB 0x620c8984u
#define TOUCH_RING 8
#define TOUCH_LOG 1
#define TOUCH_HOLD 2
void cad_tramp_touch(void);                 /* thunks.s */
extern u32 cad_touch_orig;
u32 cad_touch_seen(const u32 *rec);
static u32 touch_ring[TOUCH_RING][5];       /* gesture, x | y << 16, extra, extra, the CPU | held << 8 */
static u32 touch_seq;                       /* written by the touch task only */
static u32 touch_own;                       /* 1 - the touch under way (from its press) is held back */
static u32 touch_held;                      /* touches held back (their presses) */
static int touch_on = -1;                   /* TOUCH_LOG | TOUCH_HOLD; 0 - no hook */
static u32 touch_taken;                     /* the GUI task's place in the ring */

static u32 touch_down;                      /* where the touch under way went down, x | y << 16 */

#define UNC(v) (*(volatile __typeof__(v) *)((u32)&(v) + UNCACHED))

int cad_touch_reserve(void)
{
    return x->hook_region(cad_claim, TP_CB, 4);
}

/* A finger that stirs at all gets a slide and a lift from the camera in place of a tap: let go within STIR of where it
 * went down it is a tap too */
#define STIR 60
static int tapped_at(u32 gesture, u32 at)
{
    s32 dx = (s32)(at & 0xffff) - (s32)(UNC(touch_down) & 0xffff), dy = (s32)(at >> 16) - (s32)(UNC(touch_down) >> 16);

    return gesture == OMK_TOUCH_TAP || (gesture == OMK_TOUCH_LIFT && dx < STIR && dx > -STIR && dy < STIR && dy > -STIR);
}

/* The touch task (CPU 0): 1 - not passed on to the camera */
u32 cad_touch_seen(const u32 *rec)
{
    u32 n = UNC(touch_seq);
    volatile u32 *r = (volatile u32 *)((u32)touch_ring[n % TOUCH_RING] + UNCACHED);
    const u16 *xy = (const u16 *)rec[1];

    if (rec[0] == 0x10) {
        UNC(touch_own) = (UNC(touch_on) & TOUCH_HOLD) && (cad_full_up() || cad_visit_raw());
        if (UNC(touch_own))
            UNC(touch_held)++;
        UNC(touch_down) = xy ? (u32)xy[0] | (u32)xy[1] << 16 : 0xffffffffu;
    }
    r[0] = rec[0];
    r[1] = xy ? (u32)xy[0] | (u32)xy[1] << 16 : 0xffffffffu;
    r[2] = rec[2];
    r[3] = rec[3];
    r[4] = x->cpu() | UNC(touch_own) << 8;
    UNC(touch_seq) = n + 1;
    /* the RAW edit's screen has no timer: an event of the GUI's has cad_hook_raw_touch look here */
    if (UNC(touch_own) ? cad_visit_raw() : xy && (UNC(touch_on) & TOUCH_HOLD) && tapped_at(rec[0], r[1]) &&
        cad_raw_tap(UNC(touch_down) & 0xffff))
        cad_gui_post(RAW_TOUCH_EVENT, 0);
    return UNC(touch_own);
}

/* Core task (main.c's tick): the callback word switched in once the engine registered; the log */
void cad_touch_service(void)
{
    static u32 seen, held;
    u32 n, now;

    if (touch_on < 0) {
        const char *t = api->cfg_str(self, "touch", "hold");
        int on = t[0] == 'p' ? 0 : TOUCH_HOLD;

        if (api->cfg_bool(self, "touch_log", 0))
            on |= TOUCH_LOG;
        UNC(touch_on) = on;
        touch_on = on;
    }
    if (!touch_on)
        return;
    now = *(volatile u32 *)(TP_CB + UNCACHED);
    if (*(volatile u8 *)(TP_ON + UNCACHED) == 1 && now && now != (u32)cad_tramp_touch) {
        UNC(cad_touch_orig) = now;          /* before the switch: a gesture in between still finds its callback */
        if (x->word_set(cad_claim, TP_CB, now, (u32)cad_tramp_touch))
            LOG(OMK_LOG_WARN, "touch: the callback word not switched (%x)", now);
        else
            LOG(OMK_LOG_INFO, "touch: %s%s (the callback %x kept)",
                touch_on & TOUCH_HOLD ? "held back from the camera over a whole-screen drawing" :
                "the camera's ([CADDRV] touch = pass)", touch_on & TOUCH_LOG ? "; gestures logged" : "", now);
    }
    n = UNC(touch_held);
    if (n != held && !(touch_on & TOUCH_LOG)) {
        LOG(OMK_LOG_INFO, "touch: %u held back over a whole-screen drawing (%u so far)", n - held, n);
        held = n;
    }
    n = UNC(touch_seq);
    if (!(touch_on & TOUCH_LOG)) {
        seen = n;
        return;
    }
    if (n - seen > TOUCH_RING)
        seen = n - TOUCH_RING;
    for (; seen != n; seen++) {
        volatile u32 *r = (volatile u32 *)((u32)touch_ring[seen % TOUCH_RING] + UNCACHED);

        LOG(OMK_LOG_INFO, "touch: gesture %x at %u, %u on cpu %u%s", r[0], r[1] & 0xffff, r[1] >> 16, r[4] & 0xff,
            r[4] >> 8 ? ", held back" : "");
    }
}

/* pmkey.c (GUI task): 1 - touches go to a module's whole-screen visit */
int cad_touch_route(void)
{
    return touch_on > 0 && (touch_on & TOUCH_HOLD) != 0;
}

/* pmkey.c (GUI task, CPU 0): the next gesture held back since the last call, 1; 0 none. Fallen behind by more than the
 * ring: the oldest are lost (a slide's points; a press or a tap is never more than a few gestures old) */
int cad_touch_next(u32 *gesture, u32 *tx, u32 *ty)
{
    u32 n = UNC(touch_seq);

    if (n - touch_taken > TOUCH_RING)
        touch_taken = n - TOUCH_RING;
    while (touch_taken != n) {
        volatile u32 *r = (volatile u32 *)((u32)touch_ring[touch_taken++ % TOUCH_RING] + UNCACHED);

        if (!(r[4] >> 8) || r[1] == 0xffffffffu)   /* the camera's (not held back), or no point */
            continue;
        *gesture = r[0];
        *tx = r[1] & 0xffff;
        *ty = r[1] >> 16;
        return 1;
    }
    return 0;
}

/* pmkey.c: a visit's start - nothing queued before it is the visit's */
void cad_touch_flush(void)
{
    touch_taken = UNC(touch_seq);
}
