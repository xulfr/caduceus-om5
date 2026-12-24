/* CADDRV internals: the extension's state shared by its files (main.c, visit.c, pmkey.c, prof.c) */
#ifndef CAD_H
#define CAD_H

#include "omk_ext.h"
#include "caddrv.h"

#define UNCACHED 0x40000000u                /* cached address + this = the same memory, past the data cache */
#define CODE_LO 0x60021020u                 /* the main program's code */
#define CODE_HI 0x617e0fe0u
#define SCR_OBJ 0x61e588f4                  /* the picture mode screen object (its +4: the panel) */

extern const omk_api *api;
extern omk_mod *self;
extern const omk_ext_api *x;
extern u32 cad_ready;                       /* the modules are loaded and their handlers in (the first periodic call) */
extern u32 ev_pm_key, ev_pm_entry, ev_prof_change;   /* the named events' ids */

#define LOG(level, ...) api->log(self, level, __VA_ARGS__)

/* The registers of a hooked firmware function, as thunks.s's trampolines lay them out */
typedef struct {
    u32 d0, d1, a0, a1, arg4, result;
} cad_regs;

/* thunks.s */
u32 cad_setting_read(u32 id);
u32 cad_setting_get(u32 id);
u32 cad_ui_call_write(u32 id, u32 value);
u32 cad_ui_call_selectable(u32 id, u32 value);
void cad_call_a0(u32 fn, u32 obj);
void cad_ui_timer(u32 ms, u32 container);
void cad_tramp_pmkey(void);
u32 cad_orig_pmkey(cad_regs *r);
void cad_tramp_scp_pm(void);
void cad_tramp_pm_built(void);

static inline u32 cad_ms(void)
{
    return api->ms();
}

/* Now, for a stamp where 0 means none. Never later than now, as "| 1" is in every other millisecond: checked in that
 * same millisecond, such a stamp looks 49 days old */
static inline u32 cad_stamp(void)
{
    u32 t = api->ms();

    return t ? t : 0xffffffffu;
}

static inline int ram_ptr(u32 p)
{
    return p >= 0x60000000u && p < 0x64000000u && !(p & 3);
}

/* CADDRV's one claim (main.c): every site and word it changes, declared in res/claims.txt, made in ext_init and
 * committed as its last step; words switch later with x->word_set(cad_claim, ...). cad_jump: a jump into it, 0 or 9 */
extern int cad_claim;
int cad_jump(u32 site, const u8 *stock, void (*target)(void));

/* visit.c */
int cad_visit_any(void);
int cad_visit_valid(omk_mod *m, u32 gen);
void cad_visit_revoke(u32 reason);
u32 cad_visit_begin(omk_mod *m, u32 screen, omk_visit_fn end, void *ctx);
int cad_visit_end(omk_mod *m, u32 gen);
u32 cad_visit_now(omk_mod *m);
int cad_visit_wake(omk_mod *m, u32 gen, u32 ms);
int cad_ui_timeout(omk_mod *m, u32 screen, u32 ms);
int cad_ut_reserve(void);
int cad_ui_draw(omk_mod *m, u32 gen, const void *cani, u32 size);

/* draw.c: core's drawing service on the picture mode screen ("core.draw", omk_draw.h) */
int cad_draw_install(void);
int cad_touch_reserve(void);
void cad_touch_service(void);
void cad_draw_off(void);
int cad_full_up(void);
int cad_full_ending(void);
void cad_settle_key(void);

/* pmkey.c */
int cad_pmkey_install(void);
int cad_entry_install(void);
int cad_pm_key_active(void);
int cad_prof_window(void);
int cad_select_window(void);
int cad_pc_busy(void);
void cad_pm_repaint_want(void);
void cad_pm_late(void);                    /* GUI task: a screen opened before the hooks gets its entry */
int cad_pm_leaving(void);
void cad_pm_trash_route(int on);
int cad_trash_reserve(void);
void cad_prof_change_run(void);
void cad_prof_changed(u32 from, u32 to);

/* fx.c */
int cad_prof_effects(omk_mod *m, u32 prof, const omk_prof_fx *fx);
int cad_fx_install(void);                   /* fx.c: core.stills_fx taken (ext_init) */
void cad_fx_service(void);                  /* fx.c: the profile in force as its subject (core task) */
void cad_fx_ready_service(void);            /* fx.c: core.stills_ready - the profile in force's key while its effects
                                               are on their way (core task, every 50 ms) */
const omk_prof_fx *cad_fx_of(u32 prof);

/* prof.c */
int cad_prof_write(omk_mod *m, const u16 *cells, const s16 *values, u32 n);
int cad_prof_read(omk_mod *m, const u16 *cells, s16 *values, u32 n);
int cad_prof_settings_find(void);          /* core's om5m2.settings, from ext_init: 0 found */
int cad_prof_sharp(omk_mod *m, u32 prof, s32 value);
int cad_pm_select(omk_mod *m, u32 prof);
u32 cad_pm_mode(void);
int cad_pm_stock(u32 i, u32 *prof);
int cad_pm_listed(u32 prof);
u32 cad_pm_custom(void);
int cad_pm_name(omk_mod *m, u32 prof, const char *text);
int cad_pm_natural(void);
u32 cad_pm_stock_now(void);
int cad_events_install(void);
int cad_names_reserve(void);
void cad_prof_service(void);

#endif
