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
extern u32 ev_pm_key, ev_pm_entry, ev_prof_change, ev_raw_edit;   /* the named events' ids */

#define LOG(level, ...) api->log(self, level, __VA_ARGS__)

/* The registers of a hooked firmware function, as thunks.s's trampolines lay them out */
typedef struct {
    u32 d0, d1, a0, a1, arg4, result;
} cad_regs;

/* thunks.s */
u32 cad_stack_rule(void);
u32 cad_setting_read(u32 id);
u32 cad_setting_get(u32 id);
u32 cad_ui_call_write(u32 id, u32 value);
u32 cad_ui_call_read(u32 id);
u32 cad_ui_call_selectable(u32 id, u32 value);
void cad_call_a0(u32 fn, u32 obj);
u32 cad_key_up(u32 code);                   /* the firmware's key state: 0 held */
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
int cad_visit_any(void);                    /* a visit over the picture mode screen */
int cad_visit_raw(void);                    /* ... over the RAW edit in Play */
int cad_visit_valid(omk_mod *m, u32 gen);
void cad_visit_revoke(u32 reason);
u32 cad_visit_begin(omk_mod *m, u32 screen, omk_visit_fn end, void *ctx);
int cad_visit_end(omk_mod *m, u32 gen);
u32 cad_visit_now(omk_mod *m);
int cad_visit_wake(omk_mod *m, u32 gen, u32 ms);
int cad_ui_timeout(omk_mod *m, u32 screen, u32 ms);
int cad_ut_reserve(void);
int cad_ui_draw(omk_mod *m, u32 gen, const void *cani, u32 size);
int cad_visit_screen(omk_mod *m, u32 gen);  /* OMK_UI_*, 0 not m's visit gen */

/* stack.c: focus stacking with lenses off the camera's list */
int cad_stack_reserve(void);
void cad_stack_gui(void);

/* draw.c: core's drawing service on the picture mode screen ("core.draw", omk_draw.h) */
int cad_draw_install(void);
int cad_touch_reserve(void);
void cad_touch_service(void);
int cad_touch_next(u32 *gesture, u32 *tx, u32 *ty);
void cad_touch_flush(void);
#define RAW_TOUCH_EVENT 0x9013              /* the record button's release: raw.c TOUCH_WORD */
void cad_draw_off(u32 screen);              /* OMK_UI_* */
int cad_draw_go(void);                      /* GUI task: 1 - the RAW edit's screen may ask for its background now */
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
int cad_fx_on_its_way(void);                /* fx.c: 1 - what the subject's effects need is not there yet (core task) */
void cad_fx_ready_service(void);            /* fx.c: core.stills_ready - the profile in force's key while its effects
                                               are on their way (core task, every 50 ms) */
const omk_prof_fx *cad_fx_of(u32 prof);

/* raw.c: the RAW edit in Play */
u32 cad_call_regs(u32 fn, cad_regs *r);
u32 cad_raw_edit(void);                     /* the firmware's RAW edit object; ... its GUI's common object */
u32 cad_raw_common(void);
void cad_alloc_mode(u32 mode);              /* the image allocator's layout: 1 the large one; ... the settings' own */
void cad_alloc_own(void);
u32 cad_raw_head_get(u32 id, void *to, u32 size);           /* the GUI's shared data `id`: copied out ... */
u32 cad_raw_head_put(u32 id, u32 size, const void *from);    /* ... and set, the screens' parts told of it */
int cad_raw_free(void);                     /* 1 - the RAW edit takes a request now */
void cad_sleep(u32 ms);
void cad_tramp_raw_key(void);
void cad_tramp_raw_press(void);
void cad_tramp_raw_rec(void);
void cad_tramp_raw_touch(void);
void cad_tramp_raw_play(void);
void cad_tramp_raw_play_up(void);
int cad_raw_tap(u32 tx);                    /* draw.c's touch task: 1 - a tap there is offered to the modules */
void cad_gui_post(u32 event, u32 data);     /* thunks.s: any task */
void cad_tramp_raw_end(void);
void cad_tramp_raw_start(void);
void cad_tramp_raw_told(void);
void cad_tramp_raw_shot(void);
int cad_raw_reserve(void);                  /* ext_init: its hooks into the claim; 0, or not this firmware's */
u32 cad_raw_look(omk_mod *m, const caddrv_raw *r, const char *title);
void cad_raw_ready(omk_mod *m, u32 gen);
void cad_raw_note(omk_mod *m, const char *text);
void cad_raw_close(void);
int cad_raw_window(void);                   /* GUI task: a visit may begin over the RAW edit */
int cad_raw_dress(void);                    /* ... its screen shows the visit's drawing in place of its own */
void cad_raw_undress(void);
void cad_raw_service(void);                 /* core task, every 50 ms */
void cad_raw_gui(void);                      /* GUI task, now and then: what an edit that is over left to do */
const omk_prof_fx *cad_raw_fx(u32 *prof);   /* the look given to the RAW edit under way: its profile and effects, or 0 */

int cad_raw_studio(int on);                 /* a photo's RAW under Studio (rawphoto.c) uses the look: 0, or an edit in Play has it */
u32 cad_raw_studio_look(const caddrv_raw *r);               /* its look: the number, 0 refused */
int cad_raw_is_ready(u32 gen);              /* the tables and effects of look gen are in force */
int cad_raw_made(u32 gen);                  /* the last filling of S took look gen */

/* rawphoto.c: a photo's RAW developed under Studio, in the shooting mode */
int cad_rawph_open(omk_mod *m, const char *folder, const char *name);
u32 cad_rawph_look(omk_mod *m, const caddrv_raw *r);
int cad_rawph_state(omk_mod *m, caddrv_raw_photo *s);
void cad_rawph_close(omk_mod *m);
void cad_rawph_gui(void);                   /* GUI task, at a visit's wake */
void cad_rawph_service(void);               /* core task, every core pass */
int cad_mbx_make(const char *name);         /* thunks.s: the firmware's mailboxes ... */
int cad_mbx_send(int id, const void *what); /* {address, bytes}; 0 sent */
int cad_mbx_get(int id, const void *where); /* 0 received, -2 none there */
u32 cad_play_take(u32 kind);                /* ... its playback memory: a handle, 0 none */
void cad_play_give(u32 handle);
void cad_play_stop(u32 load);
u32 cad_play_yc(u32 handle);
u32 cad_play_size(u32 handle);
u32 cad_play_full(u32 handle);
u32 cad_buf_address(u32 id);
u32 cad_dcf_index(const char *path);        /* ... the card's list */
u32 cad_dcf_node(u32 index);
u32 cad_dcf_check(u32 node);

/* prof.c */
s32 cad_prof_sharp_now(u32 n);              /* Colour Profile n's stills Sharpness below -2, 0 none */
int cad_prof_write(omk_mod *m, const u16 *cells, const s16 *values, u32 n);
int cad_prof_read(omk_mod *m, const u16 *cells, s16 *values, u32 n);
int cad_prof_settings_find(void);          /* core's om5m2.settings, from ext_init: 0 found */
int cad_prof_sharp(omk_mod *m, u32 prof, s32 value);
int cad_pm_select(omk_mod *m, u32 prof);
u32 cad_pm_mode(void);
int cad_still_iso_now(void);                /* prof.c */
int cad_ui_write_value(u32 id, u32 value);
int cad_iso_listed(int v);                  /* iso.c */
int cad_iso_get(void);
int cad_iso_set(omk_mod *m, u32 custom, int value);
void cad_iso_gui(void);
void cad_pm_read(void);                     /* GUI task: the UI reads the picture mode, and core does what waits for that */
int cad_ui_object_ok(void);                 /* the UI settings object is there, with core's wrappers in front of it */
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
