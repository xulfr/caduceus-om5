/* CADDRV: visits (a module's modal view over the picture mode screen) and the screen's timeout - core/ui.c of the
 * Caduceus 0.2.0 queue, here. The timeout's immediates are claimed through core's broker */
#include "cad.h"
#include "uitime.h"

#define UI_MS_MIN 1000
#define UI_MS_MAX 32767                     /* the firmware arms the timer with a signed 16-bit immediate */

/* ------------------------------------------------------------------------------------------------------------------
 * The screen's timeout (0.2.0 API 21): one owner per screen; the aligned words holding the nine immediates of the
 * screen's timer, reserved in CADDRV's claim at their stock values (cad_ut_reserve, ext_init) and switched through the
 * broker (word_set: past the cache, the line written back and dropped) */
#define UT_WORDS 18
static omk_mod *ut_owner;
static s32 ut_ms = UT_STOCK_MS;             /* the time the sites arm now */
static u32 ut_addr[UT_WORDS], ut_stock[UT_WORDS], ut_now[UT_WORDS], ut_n;

int cad_ut_reserve(void)
{
    u32 i, k, a, j;

    for (i = 0; i < UT_PM_SITES; i++)
        for (k = 1; k <= 2; k++) {          /* the immediate's two bytes, each in its own aligned word */
            a = (ut_pm_sites[i] + k) & ~3u;
            for (j = 0; j < ut_n && ut_addr[j] != a; j++)
                ;
            if (j < ut_n)
                continue;
            if (ut_n == UT_WORDS || x->code_read(a, (u8 *)&ut_stock[ut_n], 4) ||
                x->hook_word(cad_claim, a, ut_stock[ut_n], ut_stock[ut_n]))
                return -2;
            ut_addr[ut_n] = a;
            ut_now[ut_n] = ut_stock[ut_n];
            ut_n++;
        }
    return 0;
}

/* Every word from its stock with the time's two bytes; the words already written stay if one is refused (-2: the
 * caller's check said every site holds the stock time or the last one, so that is another owner's write meanwhile) */
static int ut_set(u32 ms)
{
    u32 j, v;

    for (j = 0; j < ut_n; j++) {
        v = ut_word(ut_addr[j], ut_stock[j], ut_pm_sites, UT_PM_SITES, ms);
        if (v == ut_now[j])
            continue;
        if (x->word_set(cad_claim, ut_addr[j], ut_now[j], v))
            return -2;
        ut_now[j] = v;
    }
    ut_ms = (s32)ms;
    return 0;
}

int cad_ui_timeout(omk_mod *m, u32 screen, u32 ms)
{
    int rc;

    if (!m || screen != OMK_UI_PICTMODE || (ms && (ms < UI_MS_MIN || ms > UI_MS_MAX)))
        return -1;
    if (ut_owner && ut_owner != m) {
        LOG(OMK_LOG_WARN, "ui: screen %u belongs to another module", screen);
        return -1;
    }
    if (ut_check(UNCACHED, ut_pm_sites, UT_PM_SITES, ut_ms))
        rc = -2;                            /* another firmware, or someone else's patch: nothing written */
    else
        rc = ut_set(ms ? ms : UT_STOCK_MS);
    if (rc) {
        LOG(OMK_LOG_WARN, "ui: screen %u timeout not set, code %d", screen, rc);
        return rc;
    }
    ut_owner = ms ? m : 0;
    if (ms)
        LOG(OMK_LOG_INFO, "ui: screen %u stays open %u ms after its last input", screen, ms);
    else
        LOG(OMK_LOG_INFO, "ui: screen %u back to the camera's own time", screen);
    return 0;
}

u32 cad_pm_timeout_ms(void)
{
    return (u32)ut_ms;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Visits (0.2.0 API 27): one module's modal view over a screen at a time. Begun in the module's picture mode key
 * handler (GUI task, CPU 0); ended by the module, or by CADDRV from the key hook (the screen closed), a half-press,
 * sleep and power-off. The state is taken and changed under the lock; the end callback runs after it, once */
static omk_mod *v_owner;
static u32 v_gen, v_last, v_screen;
static omk_visit_fn v_end;
static void *v_ctx;

u32 cad_visit_begin(omk_mod *m, u32 screen, omk_visit_fn end, void *ctx)
{
    u32 st, gen = 0;

    if (!m || !end || x->cpu() || !(screen == OMK_UI_PICTMODE ? cad_pm_key_active() : screen == OMK_UI_RAWEDIT && cad_raw_window()))
        return 0;
    st = x->lock();
    if (!v_owner) {
        if (!++v_last)
            v_last = 1;
        gen = v_gen = v_last;
        v_owner = m;
        v_end = end;
        v_ctx = ctx;
        v_screen = screen;
    }
    x->unlock(st);
    if (!gen)
        LOG(OMK_LOG_WARN, "ui: a visit is already open");
    else if (screen == OMK_UI_PICTMODE)
        cad_pm_trash_route(1);              /* the trash button reaches the module's keys */
    else
        cad_touch_flush();
    return gen;
}

/* The visit is over: its screen shows its own again (the strip at the screen's next redraw) */
static void over(void)
{
    if (v_screen == OMK_UI_PICTMODE)
        cad_pm_trash_route(0);
    cad_draw_off(v_screen);
}

static int take(omk_mod *m, u32 gen)
{
    u32 st = x->lock();
    int ok = v_owner && (!m || v_owner == m) && (!gen || v_gen == gen);

    if (ok) {
        v_owner = 0;
        v_gen = 0;
    }
    x->unlock(st);
    if (ok)
        over();
    return ok;
}

int cad_visit_end(omk_mod *m, u32 gen)
{
    return m && gen && take(m, gen) ? 0 : -1;
}

u32 cad_visit_now(omk_mod *m)
{
    u32 st = x->lock(), gen = m && v_owner == m ? v_gen : 0;

    x->unlock(st);
    return gen;
}

int cad_visit_any(void)
{
    return v_owner != 0 && v_screen == OMK_UI_PICTMODE;
}

int cad_visit_raw(void)
{
    return v_owner != 0 && v_screen == OMK_UI_RAWEDIT;
}

int cad_visit_screen(omk_mod *m, u32 gen)
{
    return cad_visit_valid(m, gen) ? (int)v_screen : 0;
}

int cad_visit_valid(omk_mod *m, u32 gen)
{
    return gen && cad_visit_now(m) == gen;
}

void cad_visit_revoke(u32 reason)
{
    u32 st, gen;
    omk_visit_fn end;
    void *ctx;

    st = x->lock();
    gen = v_gen;
    end = v_end;
    ctx = v_ctx;
    if (v_owner) {
        v_owner = 0;
        v_gen = 0;
    } else {
        gen = 0;
    }
    x->unlock(st);
    if (gen)
        over();
    if (gen && end)
        end(gen, reason, ctx);
}
