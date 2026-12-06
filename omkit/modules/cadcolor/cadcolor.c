/* CADCOLOR: Caduceus's colour engine for the Color Profiles, as an OMKit module. Not a release: host tests and OM-Emu only,
 * never on a camera (research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md).
 *
 * The profiles themselves stay CREATPRF's (OMKit, upstream): it owns the profile service, shows Color Profile 1..3 and
 * makes the camera build the profile's colours from its 12 saturations, contrast, sharpness and tone. CADCOLOR owns the
 * ISP colour service and, while a Color Profile with any of its settings is active, publishes one block with:
 * - Hue and Lightness of each of the 12 colours: the sector shifts part (core API 22, omkit/patches/0002), the hue shift and
 *   luma addition of each record the camera built, as the legacy builder_hook wrote them;
 * - Color Mix (hue and strength of red, green, blue): the matrix part, as the legacy mix_hook's matrix;
 * - Shadow / Midtone / Highlight tints, Tone Balance, Blacks and Whites: the gamma part, the camera's own gamma (API 23,
 *   omkit/patches/0003) with the legacy deltas by output level added, as the legacy st_tint did per job. Until the camera
 *   has built a picture or live view frame its gamma is not known: the block goes without this part, and again with it
 *   once it is (the emulator never builds one).
 * Otherwise the camera's own tables. The ISP service has one owner: CADCOLOR and FILMLOOK exclude each other.
 * It follows the active profile with prof_get on core's step (only the profile owner is called on a change), so a
 * change reaches the tables within about 250 ms; the gamma part changes at most once a second (OMKit's slow class).
 *
 * Settings, [CADCOLOR] in OMKIT.INI, for n = 1..3 (missing lists are 0; a bad list is ignored, all 0, with a warning):
 *   cpN_hue, cpN_light   12 steps -7..7, comma separated, in the camera's colour order
 *   cpN_mix              6 steps -7..7: hue and strength of red, green, blue
 *   cpN_tints            6 values: colour 0..11 (Yellow at the top, clockwise) and strength 0..10 of the shadow,
 *                        midtone and highlight tints (strength 0 - none)
 *   cpN_balance          -5..5: the tints' hand-over point
 *   cpN_blacks, cpN_whites  -7..7 steps
 *   scope                both (default), live, stills
 *
 * Looks (roadmap phase 3; the legacy line's INFO step, films.s fl_delete, until the shelf replaces it): with a valid
 * LOOKS.BIN (OM5F version 1, docs/FORMATS.md) in OMKIT\CADCOLOR, INFO on the picture mode strip of Color Profile n steps
 * that profile to the next look (an empty profile n starts on look n). During that press the look's 12 saturations,
 * Contrast, Sharpness and tone H / M / L are written into the profile (core API 25, prof_write: the camera keeps them,
 * as an edited profile); its Hue and Lightness replace cpN_hue / cpN_light in CADCOLOR's tables. Which look each
 * profile holds is kept in the module's store; a look whose name no longer matches the file is dropped at start.
 * Not applied from a look: Shading (no Color Profile setting).
 *
 * The shelf (roadmap phase 7; core API 27 visits, 28 drawing; shelf = on, the default): INFO on Color Profile n opens
 * Codex's compact shelf over the strip (firmware/om5ii/cardblock/c/shelf: shelf.c, draw.c's panel, display.c's records,
 * through shelf_state.c, shelf_panel.c, shelf_list.c and shelfui.c) instead of stepping. The arrows and both dials move
 * along the looks, OK writes the look under the cursor into the profile as a step would, and also the look's WB shift
 * into the shift cells of the white balance in use, then closes the shelf; a refused write keeps the shelf open with
 * "Could not apply". MENU closes it; core closes it when the screen does (a half-press, its timeout, sleep). The
 * release and hold of a taken OK or MENU are taken too. shelf = off: INFO steps as before. fullscreen = on (the default,
 * core API 30): the shelf and the editor cover the whole screen (fullscreen.h); off: the 256 x 256 surface at the right.
 *
 * The editor (roadmap phase 7b; editui.c over Codex's editor.c): INFO on the open shelf edits the profile's settings
 * above as they apply now (pages Hue, Lightness, Colour mix, Shadow / Highlight tint, Tint balance, Blacks / whites; keys
 * in editui.h). OK keeps them as the profile's own (the module's store), ahead of the INI's and the look's Hue /
 * Lightness, and returns to the shelf; MENU returns without them. Applying a look to the profile drops its own settings.
 * Its Sharpness page (-5..2) writes the profile's Sharpness during that OK; below the camera's -2 it stores -2 and gives
 * the stills the lower value through core API 29 (prof_sharp), while the stored Sharpness stays -2. */
#include "omk_api.h"
#include "omk_ispb.h"
#include "colmap.h"
#include "looks.h"
#include "shelfui.h"
#include "editui.h"
#include "fullscreen.h"
#include "studioui.h"
#include "studioarchive.h"
#include "recipemix.h"

#define PROFILES 3
#define STEP_MS 250
#define NO_GAMMA 0xffffffffu                /* the gamma id of a block without the gamma part */

typedef struct {
    signed char hue[COL_COLOURS], light[COL_COLOURS], mix[COL_MIX], tints[COL_TINTS];
    signed char balance, blacks, whites;
} prof_t;

static const omk_api *api;
static omk_mod *self;
static prof_t prof[PROFILES];
static u8 *block;
static u16 *camera;                         /* the camera's gamma, 3 x 256 */
static s16 (*deltas)[256];                  /* 3 x 256 */
static u32 shown = OMK_PROF_NONE;           /* the profile whose tables are in force: the camera's own at start */
static u32 shown_gamma = NO_GAMMA;          /* and the camera gamma its gamma part was built on */
static int dirty;                           /* the tables of a profile changed: publish again */

/* Looks: the file's, and per profile the look it holds (stored as {index + 1, name}; 0 - none) */
typedef struct {
    u8 index;                               /* look + 1; 0 - none */
    char name[LOOK_NAME];
} held_t;
static look_t *looks;
static int nlooks;
static held_t held[PROFILES];
static volatile u8 stepped[PROFILES];       /* the look the last INFO wrote, + 1 (GUI task only), ahead of `held` */
static omk_store *store;
/* The shelf (core API 27 visits, 28 drawing; roadmap phase 7): INFO on a Color Profile opens it over the strip */
static int shelf_on;
static int full_on;                         /* the shelf and editor on the whole screen (core API 30; INI fullscreen) */
static struct shelf view;                   /* Codex's visit state (shelf.h); open while our visit is */
static u32 visit;                           /* core's generation of the open visit, 0 none */
static u32 tail;                            /* OK or MENU taken last: its release (and OK's hold) are taken too */
/* Core API 33: the control panel's Picture Mode cell opens Studio directly ([CADCOLOR] scp = on, the default with
 * STUDIO.BIN; scp = off keeps the camera's own screen there) */
static int scp_on;
static int from_scp;                        /* the open visit came from the control panel: OK applies and goes to shooting */
static int no_dest;                         /* opened over a mode that is no Colour Profile: nothing to apply to yet */
static u8 *frame;                           /* SHELF_FRAME_MAX: the display list core copies */
/* The GUI owns the current archive; the core task writes a frozen pending copy. */
static int studio_on, imported, archive_writable;
static struct studio_archive library, pending_library;
static volatile unsigned studio_apply_job; /* index + 1 in low byte; slot in high byte */
static signed char copy_values[STUDIO_COPIES][EV_COUNT];
static volatile int archive_job; /* 0 idle, 1 queued, 2 verified, -1 failed */
static u32 job_visit;
/* What the queued archive write does. Delete moves later copies down one index: favourites (bits of `stars`) and each
 * profile's applied index follow them when the write is verified. An applied copy keeps its settings (own[k]) */
enum { OP_STAR, OP_COPY, OP_RENAME, OP_DELETE, OP_REPLACE };
static int archive_op, op_index;
static char gone_name[PROFILES][LOOK_NAME+1]; /* the applied copy was deleted: its name, for the library (GUI task) */
/* Monochrome Profiles (mono.h, core API 32): their own library, archive and visit; nothing goes to the ISP service */
static int mono_visit, mono_writable;
static struct mono_archive mono_lib, mono_pending;
static struct mono_ui mono;
static u8 mono_applied[PROFILES];              /* list index + 1 the profile's cells match (or the last apply), 0 none */
static int mono_own[PROFILES];                 /* its cells were read and match no recipe */
static char mono_gone[PROFILES][LOOK_NAME+1];
static char mono_names[MONO_MAX][SHELF_NAME+1];
static volatile int mono_job;                  /* as archive_job */
static u32 mono_job_visit;
static char draft_name[LOOK_NAME+1];
static struct studio_style style;
static struct lib_list lib;                 /* the library list (liblist.h), rebuilt before each use */
static int lib_scroll, mono_item, mono_scroll;
static char shelf_names[LOOK_MAX+STUDIO_COPIES][SHELF_NAME + 1];
static prof_t ini[PROFILES];                /* the settings OMKIT.INI gives */
/* The editor (phase 7b): INFO on the open shelf edits the profile's own settings; OK keeps them (key 4 + k in the store,
 * ahead of the look's Hue / Lightness and the INI's), until a look is applied to that profile */
typedef struct {
    u8 on;
    signed char v[EV_COUNT];
} own_t;
static own_t own[PROFILES];
static struct edit ed;                      /* open while the editor is shown in our visit */
static signed char pending[PROFILES][EV_COUNT];    /* a kept draft, GUI task to core task */

static void read_range(u32 p, const char *what, signed char *out, u32 n, int min, int max)
{
    char key[16] = "cpN_";
    const char *text;
    u32 i;

    key[2] = (char)('1' + p);
    for (i = 0; what[i] && i < 10; i++)
        key[4 + i] = what[i];
    key[4 + i] = 0;
    text = api->cfg_str(self, key, "");
    if (col_parse_range(text, out, n, min, max))
        api->log(self, OMK_LOG_WARN, "%s = %s: not %u values %d..%d, all 0", key, text, n, min, max);
}

static int hsl_set(const prof_t *p)
{
    return col_any(p->hue, COL_COLOURS) || col_any(p->light, COL_COLOURS);
}

static int tone_set(const prof_t *p)
{
    return col_tone_deltas(p->tints, p->blacks, p->whites, p->balance, deltas);
}

static int any_set(const prof_t *p)
{
    return hsl_set(p) || col_any(p->mix, COL_MIX) || tone_set(p);
}

/* The profile whose settings apply, or OMK_PROF_NONE */
static u32 target(u32 active)
{
    u32 n;

    if (active == OMK_PROF_NONE || OMK_PROF_IS_MONO(active))
        return OMK_PROF_NONE;
    n = OMK_PROF_NUM(active);
    if (n < 1 || n > PROFILES || !any_set(&prof[n - 1]))
        return OMK_PROF_NONE;
    return active;
}

/* The camera gamma's id for the gamma part (and the tables in `camera`), or NO_GAMMA: no tone, or not known yet */
static u32 camera_gamma(const prof_t *p)
{
    u32 id;

    if (!tone_set(p))
        return NO_GAMMA;
    if (api->isp_camera_gamma(self, OMK_ISP_STILLS, camera, &id) &&
        api->isp_camera_gamma(self, OMK_ISP_LIVE, camera, &id))
        return NO_GAMMA;
    return id == NO_GAMMA ? 0 : id;
}

/* Publish for `wanted` unless it is in force; a refusal as too soon (-2) is tried again at the next step */
static void publish(u32 wanted)
{
    const prof_t *p = 0;
    u32 gamma = NO_GAMMA, i;
    int rc;

    if (wanted != OMK_PROF_NONE) {
        p = &prof[OMK_PROF_NUM(wanted) - 1];
        gamma = camera_gamma(p);            /* also fills `deltas` and `camera` */
    }
    if (wanted == shown && gamma == shown_gamma && !dirty)
        return;
    if (!p) {
        rc = api->isp_override(self, 0, 0);
    } else {
        for (i = 0; i < OMK_ISPB_SIZE; i++)
            block[i] = 0;
        if (hsl_set(p))
            col_put_hsl(block, p->hue, p->light);
        if (col_any(p->mix, COL_MIX))
            col_put_mix(block, p->mix);
        if (gamma != NO_GAMMA) {
            tone_set(p);
            col_put_gamma(block, camera, (const s16 (*)[256])deltas);
        }
        rc = block[OMK_ISPB_PRESENT] ? api->isp_override(self, block, OMK_ISPB_SIZE) : api->isp_override(self, 0, 0);
    }
    if (rc == -2) {
        dirty = 1;
        return;
    }
    dirty = 0;
    if (rc)
        api->log(self, OMK_LOG_ERROR, "colour tables refused, code %d", rc);
    else if (!p)
        api->log(self, OMK_LOG_INFO, "the camera's own colour tables");
    else
        api->log(self, OMK_LOG_INFO, "color profile %u: colour tables on%s", OMK_PROF_NUM(wanted),
                 gamma != NO_GAMMA ? ", with tone" : tone_set(p) ? ", tone when the camera's gamma is known" : "");
    shown = wanted;                         /* a refusal is not tried again for the same profile and gamma */
    shown_gamma = gamma;
}

/* A profile's settings as the editor's draft, and back */
static void pack(const prof_t *p, signed char v[EV_COUNT])
{
    u32 i;

    for (i = 0; i < COL_COLOURS; i++) {
        v[EV_HUE + i] = p->hue[i];
        v[EV_LIGHT + i] = p->light[i];
    }
    for (i = 0; i < COL_MIX; i++)
        v[EV_MIX + i] = p->mix[i];
    for (i = 0; i < COL_TINTS; i++)
        v[EV_TINTS + i] = p->tints[i];
    v[EV_BALANCE] = p->balance;
    v[EV_BLACKS] = p->blacks;
    v[EV_WHITES] = p->whites;
}

static void unpack(const signed char v[EV_COUNT], prof_t *p)
{
    u32 i;

    for (i = 0; i < COL_COLOURS; i++) {
        p->hue[i] = v[EV_HUE + i];
        p->light[i] = v[EV_LIGHT + i];
    }
    for (i = 0; i < COL_MIX; i++)
        p->mix[i] = v[EV_MIX + i];
    for (i = 0; i < COL_TINTS; i++)
        p->tints[i] = v[EV_TINTS + i];
    p->balance = v[EV_BALANCE];
    p->blacks = v[EV_BLACKS];
    p->whites = v[EV_WHITES];
}

/* Profile k's settings: its own (the editor's), else the INI's with its look's Hue and Lightness */
static void use_look(u32 k)
{
    u32 i;

    if (own[k].on) {
        unpack(own[k].v, &prof[k]);
        return;
    }
    prof[k] = ini[k];
    if (held[k].index && held[k].index <= (u32)nlooks)
        for (i = 0; i < COL_COLOURS; i++) {
            prof[k].hue[i] = looks[held[k].index - 1].hue[i];
            prof[k].light[i] = looks[held[k].index - 1].light[i];
        }
}

static int same_name(const char *a, const char *b)
{
    u32 i;

    for (i = 0; i < LOOK_NAME; i++)
        if (a[i] != b[i])
            return 0;
        else if (!a[i])
            return 1;
    return 1;
}

/* Core task, after the INFO press: profile k now holds look index (0-based), already in its cells */
static void look_done(void *arg)
{
    u32 k = (u32)(uptr)arg & 0xff, index = (u32)(uptr)arg >> 8, i;

    held[k].index = (u8)(index + 1);
    for (i = 0; i < LOOK_NAME; i++)
        held[k].name[i] = looks[index].name[i];
    if (store && api->store_set(store, (u16)(k + 1), &held[k], sizeof(held[k]), OMK_STORE_PERSIST))
        api->log(self, OMK_LOG_WARN, "color profile %u: look not stored", k + 1);
    if (studio_on && index >= (u32)imported) {
        for (i=0;i<EV_COUNT;i++) own[k].v[i]=copy_values[index-imported][i];
        own[k].on=1;
        api->prof_sharp(self,OMK_PROF_COLOR(k+1),own[k].v[EV_SHARP]<-2?own[k].v[EV_SHARP]:0);
        if(store)api->store_set(store,(u16)(4+k),&own[k],sizeof(own[k]),OMK_STORE_PERSIST);
    } else if (own[k].on) {                        /* a look replaces the profile's own settings */
        own[k].on = 0;
        api->prof_sharp(self, OMK_PROF_COLOR(k + 1), 0);
        if (store)
            api->store_del(store, (u16)(4 + k));
    }
    use_look(k);
    dirty = 1;
    api->log(self, OMK_LOG_INFO, "color profile %u: look %u, %s", k + 1, index + 1, looks[index].name);
    publish(target(api->prof_get()));
}

/* The shelf's panel for the open visit: drawn by core after this key */
static void resolve(int i,struct recipe *r);
/* The colour list from the library as it is; a recipe row follows view.cursor */
static void lib_sync(void)
{
    lib_build(&lib,nlooks,library.stars,0);
    if(style.lib_item>=0 || lib_find(&lib,style.lib_item)<0)style.lib_item=view.cursor;
}
static int shelf_draw(void)
{
    u32 k = (u32)view.slot, n;
    unsigned active=studio_on?stepped[k]:held[k].index;
    const char *applied = active && active <= (u32)nlooks ? shelf_names[active - 1] : "None";
    int rc;

    if (studio_on) {
        style.applied_gone=!active && gone_name[k][0];
        if(style.applied_gone)applied=gone_name[k];
        style.is_copy=view.cursor>=imported;
        style.starred=(library.stars>>view.cursor)&1;
        style.draft_name=draft_name;
        style.no_dest=no_dest;
        lib_sync();
        style.lib=&lib;style.lib_scroll=&lib_scroll;
        style.applied_item=!no_dest&&active?(int)active-1:-1;
        resolve(view.cursor,&style.sel);
        n=studio_frame(frame,SHELF_FRAME_MAX,&view,shelf_names,applied,&style,&ed);
    } else {
        n = shelfui_frame(frame, SHELF_FRAME_MAX, &view, shelf_names, applied);
        n = n && full_on ? full_frame(frame, n, SHELF_FRAME_MAX) : n;
    }
    rc = n ? api->ui_draw(self, visit, frame, n) : -1;
    if (rc && rc != -3)
        api->log(self, OMK_LOG_WARN, "shelf: frame not shown (%u bytes), code %d", n, rc);
    return rc == -3 ? 0 : rc;
}

/* OK on the shelf: look i into Color Profile k during this press - its 17 cells, and the A-B / G-M shift of the white
 * balance in use when the look has one (the shift cells of that WB mode, as CADWB and the legacy wb.s place them).
 * 0 - written; else nothing was */
static int shelf_apply(u32 k, u32 i)
{
    static const u16 wb_order[13] = {0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9};
    u16 cells[LOOK_CELLS + 2], mode_cell = 1578;
    s16 values[LOOK_CELLS + 2], mode = 0;
    u32 n = LOOK_CELLS, m;
    int rc;

    if(studio_on && studio_apply_job)return -1;
    look_cells(&looks[i], k, cells, values);
    if (looks[i].wb_on) {
        rc = api->prof_read(self, &mode_cell, &mode, 1);
        for (m = 0; !rc && m < 13 && wb_order[m] != (u16)mode; m++)
            ;
        if (rc || m == 13) {
            if(studio_on)return -1;
            api->log(self, OMK_LOG_WARN, "shelf: the white balance in use not read (%d, mode %d): the look's shift "
                     "not written", rc, mode);
        } else {
            cells[n] = (u16)(1580 + m);
            values[n++] = looks[i].wb_ab;
            cells[n] = (u16)(1593 + m);
            values[n++] = looks[i].wb_gm;
        }
    }
    rc = api->prof_write(self, cells, values, n);
    if (rc)
        return rc;
    stepped[k] = (u8)(i + 1);
    if(studio_on){gone_name[k][0]=0;studio_apply_job=(k<<8)|(i+1);return 0;}
    if (api->defer(self, look_done, (void *)(uptr)(k | i << 8)))
        api->log(self, OMK_LOG_WARN, "color profile %u: look %u written, its hue and lightness not (queue full)", k + 1,
                 i + 1);
    return 0;
}

/* Core task, after OK in the editor: profile k's own settings are pending[k] */
static void edit_done(void *arg)
{
    u32 k = (u32)(uptr)arg;

    own[k].on = 1;
    for (u32 i = 0; i < EV_COUNT; i++)
        own[k].v[i] = pending[k][i];
    if (store && api->store_set(store, (u16)(4 + k), &own[k], sizeof(own[k]), OMK_STORE_PERSIST))
        api->log(self, OMK_LOG_WARN, "color profile %u: its settings not stored", k + 1);
    use_look(k);
    dirty = 1;
    api->log(self, OMK_LOG_INFO, "color profile %u: own settings", k + 1);
    publish(target(api->prof_get()));
}

/* The editor's page for the open visit */
static void edit_draw(void)
{
    u32 n = edit_frame(frame, SHELF_FRAME_MAX, &ed);
    int rc;

    n = n && full_on ? full_frame(frame, n, SHELF_FRAME_MAX) : n;
    rc = n ? api->ui_draw(self, visit, frame, n) : -1;
    if (rc && rc != -3)
        api->log(self, OMK_LOG_WARN, "editor: frame not shown (%u bytes), code %d", n, rc);
}

/* INFO on the shelf: the editor on Color Profile k's settings as they apply now */
static void edit_begin(u32 k)
{
    u16 cells[4] = {(u16)(978 + 3 * k), (u16)(977 + 3 * k), (u16)(976 + 3 * k), (u16)(904 + k)};
    s16 t[4] = {0, 0, 0, 0};
    signed char v[EV_COUNT], tone[3];
    u32 i;

    pack(&prof[k], v);
    if (api->prof_read(self, cells, t, 4))
        t[0] = t[1] = t[2] = t[3] = 0;      /* the curve is drawn flat, Sharpness shown as 0 */
    v[EV_SHARP] = (signed char)t[3];        /* the stored Sharpness, or ours below it while -2 is stored */
    if (t[3] == -2 && own[k].on && own[k].v[EV_SHARP] < -2)
        v[EV_SHARP] = own[k].v[EV_SHARP];
    for (i = 0; i < 3; i++)
        tone[i] = (signed char)t[i];
    edit_open(&ed, v, tone);
    edit_draw();
}

/* The editor's Sharpness into profile k during its OK: the stored setting (-2 for anything below), and the stills' value
 * below -2 (core API 29) */
static void edit_sharp(u32 k, int v)
{
    u16 cell = (u16)(904 + k);
    s16 stored = (s16)(v < -2 ? -2 : v);
    int rc = api->prof_write(self, &cell, &stored, 1);

    if (rc)
        api->log(self, OMK_LOG_WARN, "color profile %u: Sharpness not written, code %d", k + 1, rc);
    else if (api->prof_sharp(self, OMK_PROF_COLOR(k + 1), v < -2 ? v : 0))
        api->log(self, OMK_LOG_WARN, "color profile %u: stills sharpness %d not available", k + 1, v);
}

/* A key while the editor is shown: 1 - taken (all are but the firmware's own) */
static int edit_keys(omk_ev_pm_key *d)
{
    enum edit_key key;
    u32 k = (u32)view.slot;

    switch (d->key) {
    case OMK_KEY_UP: key = EK_UP; break;
    case OMK_KEY_DOWN: key = EK_DOWN; break;
    case OMK_KEY_LEFT: key = EK_LEFT; break;
    case OMK_KEY_RIGHT: key = EK_RIGHT; break;
    case OMK_KEY_DIAL_FRONT: key = EK_FRONT; break;
    case OMK_KEY_DIAL_REAR: key = EK_REAR; break;
    case OMK_KEY_OK: key = EK_OK; tail = OMK_KEY_OK; break;
    case OMK_KEY_MENU: key = EK_MENU; tail = OMK_KEY_MENU; break;
    case OMK_KEY_INFO: key = EK_INFO; break;
    case OMK_KEY_OK_UP:
    case OMK_KEY_MENU_UP:
    case OMK_KEY_OK_HOLD:
        return 1;
    default:
        return 0;
    }
    switch (edit_key(&ed, key, d->steps)) {
    case ER_REDRAW:
        edit_draw();
        break;
    case ER_SAVE:
        for (u32 i = 0; i < EV_COUNT; i++)
            pending[k][i] = ed.v[i];
        edit_sharp(k, ed.v[EV_SHARP]);
        if (api->defer(self, edit_done, (void *)(uptr)k))
            api->log(self, OMK_LOG_WARN, "color profile %u: its settings not kept (queue full)", k + 1);
        shelf_draw();                       /* back on the shelf */
        break;
    case ER_CANCEL:
        shelf_draw();
        break;
    case ER_NONE:
        break;
    }
    return 1;
}

/* Core ended the visit (the screen closed, a half-press, sleep, power-off) */
static void shelf_over(u32 gen, u32 reason, void *ctx)
{
    (void)ctx;
    (void)reason;
    if (gen == visit) {
        visit = 0;
        view.open = 0;
        ed.open = 0;
        tail = 0;
        mono_visit = 0;
        from_scp = 0;
        no_dest = 0;
    }
}

/* ---- Monochrome Profiles ---- */

static void mono_sync(void)
{
    for (int i = 0; i < MONO_PRESETS + (int)mono_lib.count; i++)
        for (int j = 0; j <= SHELF_NAME; j++)
            mono_names[i][j] = j < LOOK_NAME ? mono_at(&mono_lib, i)->name[j] : 0;
}
/* The mono list; a recipe row follows mono.cursor */
static void mono_lib_sync(void)
{
    lib_build(&lib, mono.count, mono_lib.stars, 1);
    if (mono_item >= 0 || lib_find(&lib, mono_item) < 0)
        mono_item = mono.cursor;
}
static int mono_draw(void)
{
    static char summary[48];
    static struct studio_style ms;
    struct shelf mv = {1, mono.slot, mono.count, -1, mono.cursor, 0};
    u32 k = (u32)mono.slot, n = 0;
    const struct mono_look *l = mono_at(&mono_lib, mono.cursor);
    const char *applied = mono_applied[k] ? mono_names[mono_applied[k] - 1] : mono_gone[k][0] ? mono_gone[k] :
                          mono_own[k] ? "Profile's own settings" : "None";
    char number[8];
    const char *part;

    /* "Red +2 / Sepia / Grain Low" */
    for (int c = MC_FILTER; c <= MC_GRAIN; c++) {
        if (c == MC_LEVEL || !l->v[c])
            continue;
        part = mono_text(c, l->v[c], number);
        if (n)
            for (const char *t = " / "; *t && n < sizeof(summary) - 1; t++)
                summary[n++] = *t;
        if (c == MC_GRAIN)
            for (const char *t = "Grain "; *t && n < sizeof(summary) - 1; t++)
                summary[n++] = *t;
        for (; *part && n < sizeof(summary) - 1; part++)
            summary[n++] = *part;
        if (c == MC_FILTER)
            for (part = mono_text(MC_LEVEL, l->v[MC_LEVEL], number), summary[n++] = ' ';
                 *part && n < sizeof(summary) - 1; part++)
                summary[n++] = *part;
    }
    summary[n] = 0;
    for (u32 i = 0; i < sizeof(ms); i++)
        ((u8 *)&ms)[i] = 0;
    ms.page = mono.page == MP_LIBRARY ? ST_LIBRARY : mono.page == MP_EDITOR ? ST_EDITOR : mono.page == MP_NAME ? ST_NAME :
              mono.page == MP_MANAGE ? ST_MANAGE : ST_CONFIRM;
    ms.mono = 1;
    ms.mono_row = mono.row;
    ms.mono_draft = &mono.draft;
    ms.summary = n ? summary : "No filter, toning or grain";
    ms.message = mono.message;
    ms.draft_name = mono.name;
    ms.letter = mono.letter;
    ms.renaming = mono.renaming;
    ms.choice = mono.choice;
    {                                       /* mono.c's Manage rows, as the colour actions */
        static const int as[] = {SC_STAR, SC_COPY, SC_RENAME, SC_DELETE};
        int rows[4];
        ms.nchoices = mono_manage_rows(&mono, rows);
        for (int i = 0; i < ms.nchoices; i++)
            ms.choices[i] = as[rows[i]];
    }
    ms.editing = -1;
    ms.is_copy = mono.cursor >= MONO_PRESETS;
    ms.starred = (mono_lib.stars >> mono.cursor) & 1;
    ms.applied_gone = !mono_applied[k] && mono_gone[k][0];
    mono_lib_sync();
    ms.lib = &lib;
    ms.lib_item = mono_item;
    ms.lib_scroll = &mono_scroll;
    ms.applied_item = mono_applied[k] ? mono_applied[k] - 1 : -1;
    ms.mono_sel = l;
    n = studio_frame(frame, SHELF_FRAME_MAX, &mv, (const char (*)[SHELF_NAME + 1])mono_names, applied, &ms, 0);
    int rc = n ? api->ui_draw(self, visit, frame, n) : -1;
    if (rc && rc != -3)
        api->log(self, OMK_LOG_WARN, "mono: frame not shown (%u bytes), code %d", n, rc);
    return rc == -3 ? 0 : rc;
}
/* During the INFO or OK press: which recipe Monochrome Profile k now holds, from its own cells */
static void mono_match(u32 k)
{
    u16 cells[MONO_CELLS];
    s16 now[MONO_CELLS], want[MONO_CELLS];

    mono_cells(&mono_presets[0], k, cells, want);
    if (api->prof_read(self, cells, now, MONO_CELLS))
        return;                             /* not readable here: keep this session's record */
    mono_applied[k] = 0;
    mono_own[k] = 1;
    for (int i = 0; i < MONO_PRESETS + (int)mono_lib.count; i++) {
        int same = 1;
        mono_cells(mono_at(&mono_lib, i), k, cells, want);
        for (int j = 0; j < MONO_CELLS; j++)
            same &= now[j] == want[j];
        if (same) {
            mono_applied[k] = (u8)(i + 1);
            mono_own[k] = 0;
            mono_gone[k][0] = 0;
            return;
        }
    }
}
static void mono_persist(void *arg)
{
    (void)arg;
    mono_job = mono_write(api, self, &mono_pending) ? 2 : -1;
}
static void mono_collect(void)
{
    int state = mono_job;
    static struct mono_archive old;

    if (state != 2 && state != -1)
        return;
    if (state == 2) {
        old = mono_lib;
        mono_lib = mono_pending;
        mono_commit(&mono, &old, &mono_lib, mono_applied, mono_gone);
        mono_sync();
    }
    if (state == -1 && visit && visit == mono_job_visit)
        mono.message = "Card write failed";
    mono_job = 0;
}
static void mono_end(void)
{
    api->visit_end(self, visit);
    visit = 0;
    mono_visit = 0;
    from_scp = 0;
}
/* Monochrome Profile k's library in a new visit (INFO on its strip, or the control panel's cell): 1 - open and drawn */
static int mono_visit_open(u32 k)
{
    mono_match(k);
    mono_open(&mono, &mono_lib, (int)k, (int)mono_applied[k] - 1);
    mono_item = mono.cursor;
    mono_scroll = 0;
    visit = api->visit_begin(self, OMK_UI_PICTMODE, shelf_over, 0);
    if (!visit)
        return 0;
    mono_visit = 1;
    if (mono_draw()) {                      /* not shown: the camera's screen stays usable */
        mono_end();
        return 0;
    }
    return 1;
}
/* The keys of a Monochrome Profile's visit, and INFO opening it: 1 - taken */
static int mono_keys(omk_ev_pm_key *d)
{
    if (!visit) {
        if (!mono_visit_open(OMK_PROF_NUM(api->prof_get()) - 1))
            return 0;
        d->leave = 0;
        return 1;
    }
    if (mono_job == 1) {                    /* the card write is under way: only MENU leaves */
        if (d->key == OMK_KEY_OTHER)
            return 0;
        if (d->key == OMK_KEY_MENU) {
            tail = OMK_KEY_MENU;
            mono_end();
        } else {
            mono.message = "Saving to card";
            mono_draw();
        }
        d->leave = 0;
        return 1;
    }
    if (d->key == OMK_KEY_OK || d->key == OMK_KEY_MENU)
        tail = d->key;
    if (mono.page == MP_LIBRARY) {          /* the list (spec 5.1), as library_key */
        int key = d->key, row, it;
        mono_lib_sync();
        row = lib_find(&lib, mono_item);
        if (row < 0)
            row = lib_step(&lib, 0, 1);
        it = lib.row[row];
        if (key == OMK_KEY_UP || key == OMK_KEY_DOWN || key == OMK_KEY_DIAL_FRONT || key == OMK_KEY_DIAL_REAR) {
            int delta = key == OMK_KEY_UP ? -1 : key == OMK_KEY_DOWN ? 1 : d->steps;
            if (delta) {
                row = key == OMK_KEY_DIAL_REAR ? lib_jump(&lib, row, delta) : lib_step(&lib, row, delta);
                mono_item = lib.row[row];
                if (mono_item >= 0)
                    mono.cursor = mono_item;
                mono.message = 0;
                mono_draw();
            }
            d->leave = 0;
            return 1;
        }
        if (key == OMK_KEY_LEFT || ((key == OMK_KEY_INFO || key == OMK_KEY_RIGHT) && it == LR_STOCK)) {
            d->leave = 0;
            return 1;
        }
        if (it == LR_STOCK && key == OMK_KEY_OK) {
            mono_end();
            d->leave = 0;
            return 1;
        }
        if (it == LR_NEW && (key == OMK_KEY_OK || key == OMK_KEY_RIGHT || key == OMK_KEY_INFO)) {
            if (key != OMK_KEY_INFO)
                mono_edit(&mono, &mono_lib, mono_writable, -1);
            mono_draw();
            d->leave = 0;
            return 1;
        }
    }
    switch (mono_key(&mono, &mono_lib, mono_writable, d->key, d->steps)) {
    case MA_PASS:
        return 0;
    case MA_LEAVE:
        mono_end();
        break;
    case MA_APPLY: {
        u16 cells[MONO_CELLS];
        s16 values[MONO_CELLS];
        u32 k = (u32)mono.slot;
        mono_cells(mono_at(&mono_lib, mono.cursor), k, cells, values);
        if (api->prof_write(self, cells, values, MONO_CELLS)) {
            mono.message = "Apply failed - retry OK";
            mono_draw();
            break;
        }
        mono_applied[k] = (u8)(mono.cursor + 1);
        mono_own[k] = 0;
        mono_gone[k][0] = 0;
        api->log(self, OMK_LOG_INFO, "monochrome profile %u: %s", k + 1, mono_names[mono.cursor]);
        if (from_scp) {                     /* opened from the control panel: back to shooting, as the camera's OK */
            mono_end();
            d->leave = OMK_PM_LEAVE_SHOOTING;
            return 1;
        }
        mono_end();
        break;
    }
    case MA_SAVE:
        if (!mono_writable)
            mono.message = "Library read only";
        else if (mono_prepare(&mono, &mono_lib, &mono_pending)) {
            mono_job_visit = visit;
            mono_job = 1;
            if (api->defer(self, mono_persist, 0)) {
                mono_job = 0;
                mono.message = "Busy - try again";
            }
        }
        mono_draw();
        break;
    default:
        mono_draw();
    }
    d->leave = 0;
    return 1;
}

static void sync_copies(void)
{
    for (u32 i=0;i<library.count;i++) {    /* all of them: a rename or delete changes earlier copies */
        for(int j=0;j<EV_COUNT;j++)copy_values[i][j]=library.copies[i].values[j];
        looks[imported+i]=library.copies[i].look;
        for(int j=0;j<=LOOK_NAME;j++)shelf_names[imported+i][j]=looks[imported+i].name[j];
    }
    nlooks=imported+(int)library.count;
}
static void persist_library(void *arg)
{
    (void)arg;
    archive_job=studio_write(api,self,&pending_library)?2:-1;
}
static void collect_job(void)
{
    int state=archive_job;
    if(state!=2 && state!=-1)return;
    if(state==2){
        library=pending_library;
        if(archive_op==OP_DELETE)
            for(u32 k=0;k<PROFILES;k++){
                /* No apply can be pending: delete is refused while one is, and no key applies before this */
                int at=(int)stepped[k]-1;
                if(at==op_index){
                    for(int j=0;j<=LOOK_NAME;j++)gone_name[k][j]=shelf_names[at][j];
                    stepped[k]=0;
                }else if(at>op_index)stepped[k]--;
                at=(int)held[k].index-1;
                if(at==op_index)held[k].index=0;
                else if(at>op_index)held[k].index--;
            }
        if(archive_op==OP_RENAME)
            for(u32 k=0;k<PROFILES;k++)
                if((int)held[k].index-1==op_index)
                    for(int j=0;j<LOOK_NAME;j++)held[k].name[j]=library.copies[op_index-imported].look.name[j];
        sync_copies();
        if(view.open){
            view.count=nlooks;
            view.applied=view.slot>=0&&stepped[view.slot]?(int)stepped[view.slot]-1:-1;
            if(view.cursor>=nlooks)view.cursor=nlooks-1;
        }
        if(visit && visit==job_visit && archive_op!=OP_STAR){
            if(archive_op==OP_COPY)view.cursor=nlooks-1;
            ed.open=0;style.page=ST_LIBRARY;style.renaming=0;style.editing=-1;
        }
    }
    if(visit && visit==job_visit){
        static const char *const done[]={"Favourite updated","Copy saved","Copy renamed","Copy deleted","Copy updated"};
        style.message=state==2?done[archive_op]:"Card write failed";
    }
    archive_job=0;
}
/* draft_name, trimmed, into name: 0 - empty or taken by another look than `self` (-1 none) */
static int take_name(char name[LOOK_NAME+1],int self)
{
    int length=LOOK_NAME;
    while(length && draft_name[length-1]==' ')length--;
    if(!length){style.message="Choose a name";return 0;}
    for(int j=0;j<=LOOK_NAME;j++)name[j]=j<length?draft_name[j]:0;
    for(int j=0;j<nlooks;j++)if(j!=self && same_name(name,shelf_names[j])){
        style.message="Name already in use";return 0;
    }
    return 1;
}
static void queue_library(int op)
{
    int at=view.cursor,c0=at-imported;
    if(!archive_writable){style.message="Library read only";return;}
    if(archive_job){style.message="Saving to card";return;}
    pending_library=library;
    if(op==OP_COPY){
        if(library.count>=STUDIO_COPIES){style.message="Copy library full";return;}
        struct studio_copy *c=&pending_library.copies[pending_library.count];
        c->look=style.draft;
        if(!take_name(c->look.name,-1))return;
        for(int j=0;j<EV_COUNT;j++)c->values[j]=ed.v[j];
        for(int j=0;j<12;j++){c->look.hue[j]=ed.v[EV_HUE+j];c->look.light[j]=ed.v[EV_LIGHT+j];}
        c->look.sharpness=ed.v[EV_SHARP]<-2?-2:ed.v[EV_SHARP];
        pending_library.count++;
    }else if(op==OP_REPLACE){               /* the copy being edited, in place: its name, index and favourite stay */
        c0=style.editing;at=imported+c0;
        if(c0<0 || c0>=(int)library.count){style.message="Not a saved copy";return;}
        struct studio_copy *c=&pending_library.copies[c0];
        char name[LOOK_NAME+1];
        for(int j=0;j<=LOOK_NAME;j++)name[j]=c->look.name[j];
        c->look=style.draft;
        for(int j=0;j<=LOOK_NAME;j++)c->look.name[j]=name[j];
        for(int j=0;j<EV_COUNT;j++)c->values[j]=ed.v[j];
        for(int j=0;j<12;j++){c->look.hue[j]=ed.v[EV_HUE+j];c->look.light[j]=ed.v[EV_LIGHT+j];}
        c->look.sharpness=ed.v[EV_SHARP]<-2?-2:ed.v[EV_SHARP];
    }else if(op==OP_RENAME){
        if(c0<0 || c0>=(int)library.count){style.message="Not a saved copy";return;}
        if(!take_name(pending_library.copies[c0].look.name,at))return;
        if(same_name(pending_library.copies[c0].look.name,shelf_names[at])){
            style.page=ST_LIBRARY;style.renaming=0;style.message="Name unchanged";return;
        }
    }else if(op==OP_DELETE){
        if(c0<0 || c0>=(int)library.count){style.message="Not a saved copy";return;}
        /* Applying a look moves through the core task: delete waits for it, so its index cannot be renumbered */
        if(studio_apply_job){style.message="Applying - try again";return;}
        for(u32 j=(u32)c0;j+1<library.count;j++)pending_library.copies[j]=library.copies[j+1];
        pending_library.count--;
        for(int j=0;j<EV_COUNT;j++)pending_library.copies[pending_library.count].values[j]=0;
        {
            look_t *z=&pending_library.copies[pending_library.count].look;
            for(u32 j=0;j<sizeof(*z);j++)((u8 *)z)[j]=0;
        }
        u32 below=library.stars&((1u<<at)-1u), above=library.stars>>(at+1);
        pending_library.stars=below|(above<<at);
    }else pending_library.stars^=1u<<at;
    archive_op=op;op_index=at;job_visit=visit;archive_job=1;
    if(api->defer(self,persist_library,0)){archive_job=0;style.message="Busy - try again";}
    else style.message="Saving to card";
}
/* Library entry i as a recipe: a saved copy's own values; a built-in look over the destination profile's INI settings with
 * the look's Hue, Lightness and Sharpness (what applying it gives the profile) */
static void resolve(int i,struct recipe *r)
{
    r->look=looks[i];
    if(i>=imported)for(int j=0;j<EV_COUNT;j++)r->v[j]=copy_values[i-imported][j];
    else{
        pack(&ini[view.slot],r->v);
        for(int j=0;j<12;j++){r->v[EV_HUE+j]=looks[i].hue[j];r->v[EV_LIGHT+j]=looks[i].light[j];}
        r->v[EV_SHARP]=looks[i].sharpness;
    }
}
/* draft_name: "<prefix> NN", the first number no look's name uses (after deletes too); prefix up to 5 characters */
static void default_name(const char *prefix)
{
    int p=0;
    for(int j=0;j<LOOK_NAME;j++)draft_name[j]=' ';
    draft_name[LOOK_NAME]=0;
    while(prefix[p] && p<5){draft_name[p]=prefix[p];p++;}
    for(int n=1;n<=STUDIO_COPIES+LOOK_MAX;n++){
        int used=0;
        draft_name[p+1]=(char)('0'+n/10);draft_name[p+2]=(char)('0'+n%10);
        for(int j=0;j<nlooks && !used;j++){
            int same=1;
            for(int q=0;q<p+3;q++)if(shelf_names[j][q]!=draft_name[q])same=0;
            used=same && !shelf_names[j][p+3];
        }
        if(!used)break;
    }
}
/* The editor on recipe r: editing a saved copy in place (0-based), or -1 a new copy named on OK */
static void open_draft(const struct recipe *r,int editing)
{
    signed char tone[]={r->look.shadows,r->look.midtones,r->look.highlights};
    style.draft=r->look;style.tool=EP_HUE;style.editing=editing;
    edit_open(&ed,r->v,tone);style.page=ST_EDITOR;
}
static int copy_room(void)
{
    if(!archive_writable||library.count>=STUDIO_COPIES){style.message="Copy library unavailable";return 0;}
    return 1;
}
static void open_copy(void)
{
    struct recipe r;
    if(!copy_room())return;
    resolve(view.cursor,&r);
    open_draft(&r,-1);
    default_name("Study");
}
/* Neutral settings: every CADCOLOR value and camera cell 0, no WB shift */
static void open_new(void)
{
    struct recipe r;
    if(!copy_room())return;
    for(u32 j=0;j<sizeof(r);j++)((u8 *)&r)[j]=0;
    open_draft(&r,-1);
    default_name("New");
}
/* The destination Colour Profile as it is now: its camera cells (saturations, Contrast, Sharpness, tone) read through the
 * cell reader, and CADCOLOR's settings in force for it (own, else INI and look). Not the WB shift, which is no profile
 * cell. The draft says where it came from in its name */
static void open_capture(void)
{
    u32 k=(u32)view.slot;
    u16 cells[LOOK_CELLS];s16 got[LOOK_CELLS];
    struct recipe r;
    if(!copy_room())return;
    if(no_dest || k>=PROFILES){style.message="No Colour Profile to capture";return;}
    for(u32 j=0;j<sizeof(r);j++)((u8 *)&r)[j]=0;
    look_cells(&r.look,k,cells,got);
    if(api->prof_read(self,cells,got,LOOK_CELLS)){style.message="Camera settings not read";return;}
    for(int j=0;j<12;j++)r.look.sat[j]=(signed char)got[j];
    r.look.contrast=(signed char)got[12];r.look.sharpness=(signed char)got[13];
    r.look.highlights=(signed char)got[14];r.look.midtones=(signed char)got[15];r.look.shadows=(signed char)got[16];
    pack(&prof[k],r.v);
    for(int j=0;j<12;j++){r.look.hue[j]=r.v[EV_HUE+j];r.look.light[j]=r.v[EV_LIGHT+j];}
    r.v[EV_SHARP]=r.look.sharpness;
    if(r.look.sharpness==-2 && own[k].on && own[k].v[EV_SHARP]<-2)r.v[EV_SHARP]=own[k].v[EV_SHARP];
    if(recipe_check(&r)){style.message="Camera settings out of range";return;}
    open_draft(&r,-1);
    for(int j=0;j<LOOK_NAME;j++)draft_name[j]="Capture CP1 "[j];
    draft_name[10]=(char)('1'+k);
}
/* The actions INFO offers on library entry i (studioui.h) */
static void actions_open(void)
{
    int n=0,copy=view.cursor>=imported;
    style.choices[n++]=SC_STAR;
    if(copy)style.choices[n++]=SC_EDIT;
    style.choices[n++]=SC_COPY;
    style.choices[n++]=SC_MIX;
    if(copy){style.choices[n++]=SC_RENAME;style.choices[n++]=SC_DELETE;}
    style.choices[n++]=SC_NEW;
    if(!no_dest)style.choices[n++]=SC_CAPTURE;
    style.nchoices=n;style.choice=0;style.page=ST_MANAGE;style.message=0;
}
static void put_text(char *t,u32 cap,u32 *n,const char *s)
{
    while(*s && *n+1<cap)t[(*n)++]=*s++;
    t[*n]=0;
}
static void put_signed(char *t,u32 cap,u32 *n,int v)
{
    char b[5];u32 m=0;
    b[m++]=v<0?'-':'+';
    if(v<0)v=-v;
    if(v>=10)b[m++]=(char)('0'+v/10%10);
    b[m++]=(char)('0'+v%10);b[m]=0;
    put_text(t,cap,n,b);
}
/* The mix of A and B at the share into r: 0, or -1 (then a message) */
static int mix_result(struct recipe *r)
{
    struct recipe a,b;
    resolve(style.mix_a,&a);resolve(style.mix_b,&b);
    if(recipe_mix(&a,&b,style.mix_share,r)){style.message="These recipes cannot be mixed";return -1;}
    return 0;
}
/* ST_MIX's three lines: what the result holds */
static void mix_update(void)
{
    struct recipe r;
    u32 n,cap=sizeof(style.mix_text[0]);
    for(int i=0;i<3;i++)style.mix_text[i][0]=0;
    if(mix_result(&r))return;
    n=0;put_text(style.mix_text[0],cap,&n,"Contrast ");put_signed(style.mix_text[0],cap,&n,r.look.contrast);
    put_text(style.mix_text[0],cap,&n,"  Sharpness ");put_signed(style.mix_text[0],cap,&n,r.v[EV_SHARP]);
    n=0;put_text(style.mix_text[1],cap,&n,"Tone S ");put_signed(style.mix_text[1],cap,&n,r.look.shadows);
    put_text(style.mix_text[1],cap,&n," M ");put_signed(style.mix_text[1],cap,&n,r.look.midtones);
    put_text(style.mix_text[1],cap,&n," H ");put_signed(style.mix_text[1],cap,&n,r.look.highlights);
    n=0;
    if(r.look.wb_on){
        put_text(style.mix_text[2],cap,&n,"WB A-B ");put_signed(style.mix_text[2],cap,&n,r.look.wb_ab);
        put_text(style.mix_text[2],cap,&n," G-M ");put_signed(style.mix_text[2],cap,&n,r.look.wb_gm);
    }else put_text(style.mix_text[2],cap,&n,"No WB shift");
}
static void mix_open(void)
{
    struct recipe r;
    if(!copy_room())return;
    if(mix_result(&r))return;
    open_draft(&r,-1);
    default_name("Mix");
}
/* ST_DEST's OK: Colour Profile style.dest chosen as the camera's picture mode (core API 34, as the strip's OK) and the
 * highlighted recipe applied to it, both in this press; then back to shooting. 1 - applied (the visit is over, d->leave
 * set); 0 - not (a message says why; when the mode changed but the apply failed, the visit carries on over that profile) */
static int dest_apply(omk_ev_pm_key *d)
{
    u32 k=(u32)style.dest;
    int rc;
    if(k>=PROFILES)return 0;
    rc=api->pm_select(self,OMK_PROF_COLOR(k+1));
    if(rc){style.message=rc==-4?"Not in this shooting mode":"Picture mode not changed";return 0;}
    no_dest=0;view.slot=(int)k;            /* from here the visit is over Colour Profile k */
    rc=shelf_apply(k,(u32)view.cursor);
    if(rc){view.apply_failed=1;style.page=ST_LIBRARY;style.message="Apply failed - retry OK";return 0;}
    shelf_applied(&view);
    api->visit_end(self,visit);
    visit=0;from_scp=0;
    style.page=ST_LIBRARY;
    d->leave=OMK_PM_LEAVE_SHOOTING;
    return 1;
}
static int studio_edit_key(omk_ev_pm_key *d)
{
    static const char letters[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
    int key=d->key;
    if(key==OMK_KEY_OK_UP || key==OMK_KEY_OK_HOLD || key==OMK_KEY_MENU_UP)return 1;
    if(key==OMK_KEY_MENU){tail=OMK_KEY_MENU;style.message=0;
        if(style.page==ST_NAME)style.page=style.renaming?ST_MANAGE:ST_EDITOR;
        else if(style.page==ST_CONFIRM || style.page==ST_MIX_PICK)style.page=ST_MANAGE;
        else if(style.page==ST_MIX)style.page=ST_MIX_PICK;
        else if(style.page==ST_DEST)style.page=ST_LIBRARY;
        else {style.page=ST_LIBRARY;ed.open=0;style.editing=-1;}
        if(style.page!=ST_NAME)style.renaming=0;
    }else if(key==OMK_KEY_OK){tail=OMK_KEY_OK;style.message=0;
        if(style.page==ST_EDITOR){
            if(style.editing>=0)queue_library(OP_REPLACE);
            else {style.page=ST_NAME;style.letter=0;}
        }
        else if(style.page==ST_MIX_PICK){style.page=ST_MIX;style.mix_share=50;mix_update();}
        else if(style.page==ST_DEST){if(dest_apply(d))return 1;}
        else if(style.page==ST_MIX)mix_open();
        else if(style.page==ST_MANAGE){
            int c=style.choice>=0&&style.choice<style.nchoices?style.choices[style.choice]:SC_COPY;
            if(c==SC_EDIT){
                struct recipe r;
                resolve(view.cursor,&r);
                if(view.cursor<imported||!archive_writable)style.message="Library read only";
                else open_draft(&r,view.cursor-imported);
            }
            else if(c==SC_COPY)open_copy();
            else if(c==SC_NEW)open_new();
            else if(c==SC_CAPTURE)open_capture();
            else if(c==SC_MIX){
                if(copy_room()){style.mix_a=style.mix_b=view.cursor;style.page=ST_MIX_PICK;}
            }
            else if(c==SC_DELETE)style.page=ST_CONFIRM;
            else if(c==SC_STAR){style.page=ST_LIBRARY;queue_library(OP_STAR);}
            else {
                const char *name=shelf_names[view.cursor];
                int end=0;
                for(int j=0;j<LOOK_NAME;j++){if(!name[j])end=1;draft_name[j]=end?' ':name[j];}
                draft_name[LOOK_NAME]=0;
                style.renaming=1;style.letter=0;style.page=ST_NAME;
            }
        }
        else if(style.page==ST_CONFIRM)queue_library(OP_DELETE);
        else queue_library(style.renaming?OP_RENAME:OP_COPY);
    }else if(style.page==ST_DEST){
        if(key==OMK_KEY_OTHER)return 0;
        if(key!=OMK_KEY_UP && key!=OMK_KEY_DOWN && key!=OMK_KEY_DIAL_FRONT && key!=OMK_KEY_DIAL_REAR)return 1;
        int delta=key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps%PROFILES;
        style.dest=(style.dest+PROFILES+delta)%PROFILES;style.message=0;
    }else if(style.page==ST_MIX_PICK || style.page==ST_MIX){
        if(key==OMK_KEY_OTHER)return 0;
        if(style.page==ST_MIX_PICK){
            if(key!=OMK_KEY_LEFT && key!=OMK_KEY_RIGHT && key!=OMK_KEY_DIAL_FRONT && key!=OMK_KEY_DIAL_REAR)return 1;
            int delta=key==OMK_KEY_LEFT?-1:key==OMK_KEY_RIGHT?1:d->steps%nlooks;
            style.mix_b=(style.mix_b+nlooks+delta)%nlooks;style.message=0;
        }else{
            int w=style.mix_share;
            if(key==OMK_KEY_LEFT)w-=10;
            else if(key==OMK_KEY_RIGHT)w+=10;
            else if(key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR)w+=d->steps<-100?-100:d->steps>100?100:d->steps;
            else if(key==OMK_KEY_INFO)w=50;
            else return 1;                  /* taken: only OK or MENU leave the page */
            style.mix_share=w<0?0:w>MIX_MAX?MIX_MAX:w;style.message=0;
            mix_update();
        }
    }else if(style.page==ST_MANAGE || style.page==ST_CONFIRM){
        if(key==OMK_KEY_OTHER)return 0;     /* the firmware's, as on the other pages */
        if(style.page==ST_CONFIRM || (key!=OMK_KEY_UP && key!=OMK_KEY_DOWN && key!=OMK_KEY_DIAL_FRONT &&
                                      key!=OMK_KEY_DIAL_REAR))
            return 1;                       /* taken, nothing to do: only OK or MENU leave these pages */
        int rows=style.nchoices>0?style.nchoices:1;
        int delta=key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps%rows;
        style.choice=(style.choice+rows+delta)%rows;style.message=0;
    }else if(style.page==ST_NAME){
        if(key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT)
            style.letter=(style.letter+LOOK_NAME+(key==OMK_KEY_LEFT?-1:1))%LOOK_NAME;
        else if(key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR || key==OMK_KEY_UP || key==OMK_KEY_DOWN){
            int n=sizeof(letters)-1,j=0;
            while(j<n && letters[j]!=draft_name[style.letter])j++;
            int delta=key==OMK_KEY_UP?1:key==OMK_KEY_DOWN?-1:d->steps%n;
            draft_name[style.letter]=letters[(j+n+delta)%n];
        }else return 0;
    }else if(key==OMK_KEY_UP || key==OMK_KEY_DOWN){
        style.tool=(style.tool+ST_TOOLS+(key==OMK_KEY_UP?-1:1))%ST_TOOLS;
        ed.lane=0;
        if(style.tool<EP_COUNT)ed.page=style.tool;
    }else if(style.tool>=EP_COUNT){
        int lanes=style.tool==ST_SAT?12:style.tool==ST_TONE?3:1;
        if(key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT){
            ed.lane=(ed.lane+lanes+(key==OMK_KEY_LEFT?-1:1))%lanes;
        }else if(key==OMK_KEY_INFO || key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR){
            look_t *r=&style.draft;
            signed char *v;
            int limit=7;
            if(style.tool==ST_SAT){v=&r->sat[ed.lane];limit=5;}
            else if(style.tool==ST_TONE)v=ed.lane==0?&r->shadows:ed.lane==1?&r->midtones:&r->highlights;
            else if(style.tool==ST_CONTRAST){v=&r->contrast;limit=2;}
            else {v=key==OMK_KEY_DIAL_REAR?&r->wb_gm:&r->wb_ab;r->wb_on=1;}
            if(key==OMK_KEY_INFO){
                *v=0;
                if(style.tool==ST_WB){r->wb_ab=0;r->wb_gm=0;r->wb_on=0;}
            }else {
                int delta=d->steps>2*limit?2*limit:d->steps < -2*limit?-2*limit:d->steps;
                int val=*v+delta;*v=val>limit?limit:val < -limit?-limit:val;
            }
            ed.tone[0]=r->shadows;ed.tone[1]=r->midtones;ed.tone[2]=r->highlights;
        }else return 0;
    }else{
        enum edit_key ek;
        switch(key){
        case OMK_KEY_UP:ek=EK_UP;break;case OMK_KEY_DOWN:ek=EK_DOWN;break;
        case OMK_KEY_LEFT:ek=EK_LEFT;break;case OMK_KEY_RIGHT:ek=EK_RIGHT;break;
        case OMK_KEY_DIAL_FRONT:ek=EK_FRONT;break;case OMK_KEY_DIAL_REAR:ek=EK_REAR;break;
        case OMK_KEY_INFO:ek=EK_INFO;break;default:return 0;
        }
        edit_key(&ed,ek,d->steps);
    }
    shelf_draw();return 1;
}

/* Right on a recipe: edit it, in place for a saved copy on a writable card, else as a new copy */
static void edit_selected(void)
{
    struct recipe r;
    if(view.cursor>=imported && archive_writable){resolve(view.cursor,&r);open_draft(&r,view.cursor-imported);}
    else open_copy();
}
/* Leave for the camera's own Picture Mode screen (MENU, or OK on Picture modes) */
static void stock_modes(void)
{
    view.open=0;
    api->visit_end(self,visit);
    visit=0;from_scp=0;no_dest=0;
}
/* The library list's keys (spec 5.1): Up and Down wrap, the front dial a row, the rear dial a section, Right edits, OK on
 * New recipe or Picture modes. 1 - handled here (taken, d->leave 0); 0 - the caller's (OK on a recipe, INFO, MENU) */
static int library_key(omk_ev_pm_key *d)
{
    int key=d->key,row,it;
    lib_sync();
    row=lib_find(&lib,style.lib_item);
    if(row<0)row=lib_step(&lib,0,1);
    it=lib.row[row];
    if(key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR){
        int delta=key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps;
        if(!delta){d->leave=0;return 1;}
        row=key==OMK_KEY_DIAL_REAR?lib_jump(&lib,row,delta):lib_step(&lib,row,delta);
        style.lib_item=lib.row[row];
        if(style.lib_item>=0)view.cursor=style.lib_item;
        style.message=0;view.apply_failed=0;
    }else if(key==OMK_KEY_LEFT){
        d->leave=0;return 1;
    }else if(key==OMK_KEY_RIGHT || (key==OMK_KEY_OK && it<0)){
        if(key==OMK_KEY_OK)tail=OMK_KEY_OK;
        style.message=0;
        if(it==LR_STOCK){
            if(key==OMK_KEY_RIGHT){d->leave=0;return 1;}
            stock_modes();d->leave=0;return 1;
        }
        if(it==LR_NEW)open_new();
        else edit_selected();
        if(style.page!=ST_LIBRARY)style.lib_item=view.cursor;
    }else if(key==OMK_KEY_INFO && it<0){
        d->leave=0;return 1;
    }else return 0;
    shelf_draw();
    d->leave=0;
    return 1;
}

/* The shelf's keys (as Codex's tools/shelf/visit.c pm_event): 1 - taken */
/* The colour library in a new visit, for Colour Profile k (none: nodest, k 0 only for the editor's base): 1 - open and
 * drawn. From INFO on a Colour Profile's strip or from the control panel's cell */
static int library_open(u32 k, int nodest)
{
    view.open = 0;
    ed.open = 0;
    style.editing = -1;
    if (!shelf_open(&view, (int)k, studio_on?imported:nlooks, !nodest && held[k].index ? held[k].index - 1 : -1))
        return 0;
    if(studio_on){
        view.count=nlooks;
        view.applied=!nodest && stepped[k]?(int)stepped[k]-1:-1;
        view.cursor=view.applied>=0?view.applied:0;
        style.page=ST_LIBRARY;style.message=nodest?"Browse - no Colour Profile to apply to":0;
        style.lib_item=view.cursor;lib_scroll=0;
    }
    visit = api->visit_begin(self, OMK_UI_PICTMODE, shelf_over, 0);
    if (!visit) {
        view.open = 0;
        return 0;
    }
    no_dest = nodest;
    if (shelf_draw()) {                     /* not shown: the camera's screen stays usable */
        api->visit_end(self, visit);
        shelf_over(visit, 0, 0);
        return 0;
    }
    return 1;
}

static int shelf_keys(omk_ev_pm_key *d)
{
    u32 p, k;
    int delta, rc;

    int completed=studio_on && (archive_job==2 || archive_job==-1) && visit && visit==job_visit;
    int mono_done=studio_on && (mono_job==2 || mono_job==-1) && visit && visit==mono_job_visit;
    if(studio_on){collect_job();mono_collect();}
    if(mono_done && mono_visit && api->visit_now(self)==visit){
        mono_draw();
        if(d->key==OMK_KEY_OK){tail=OMK_KEY_OK;d->leave=0;return 1;}   /* acknowledging Save never applies */
    }
    if(completed && api->visit_now(self)==visit){
        shelf_draw();
        /* A second OK intended to acknowledge Save must never apply the copy. */
        if(d->key==OMK_KEY_OK){tail=OMK_KEY_OK;d->leave=0;return 1;}
    }
    if (tail) {                             /* the release and the hold after a taken OK or MENU */
        if ((tail == OMK_KEY_OK && (d->key == OMK_KEY_OK_UP || d->key == OMK_KEY_OK_HOLD)) ||
            (tail == OMK_KEY_MENU && d->key == OMK_KEY_MENU_UP)) {
            if (d->key != OMK_KEY_OK_HOLD)
                tail = 0;
            d->leave = 0;
            return 1;
        }
        tail = 0;
    }
    if (visit && api->visit_now(self) != visit)
        shelf_over(visit, 0, 0);            /* defensive: core no longer has it */
    if (studio_on && visit && mono_visit)
        return mono_keys(d);
    if (!visit) {
        p = api->prof_get();
        if (studio_on && d->key == OMK_KEY_INFO && d->item == OMK_PM_ITEM_STRIP && p != OMK_PROF_NONE &&
            OMK_PROF_IS_MONO(p) && OMK_PROF_NUM(p) >= 1 && OMK_PROF_NUM(p) <= PROFILES)
            return mono_keys(d);
        if (d->key != OMK_KEY_INFO || d->item != OMK_PM_ITEM_STRIP || p == OMK_PROF_NONE || OMK_PROF_IS_MONO(p) ||
            OMK_PROF_NUM(p) < 1 || OMK_PROF_NUM(p) > PROFILES)
            return 0;
        k = OMK_PROF_NUM(p) - 1;
        if (!library_open(k, 0))
            return 0;
        d->leave = 0;
        return 1;
    }
    if(studio_on && archive_job==1){
        if(d->key==OMK_KEY_OTHER)return 0;
        if(d->key==OMK_KEY_MENU){
            tail=OMK_KEY_MENU;
            view.open=0;
            api->visit_end(self,visit);
            visit=0;
            d->leave=0;
            return 1;
        }
        style.message="Saving to card";shelf_draw();d->leave=0;return 1;
    }
    if(studio_on && style.page!=ST_LIBRARY){
        d->leave=0;
        return studio_edit_key(d);          /* d->leave: OMK_PM_LEAVE_SHOOTING once applied from ST_DEST */
    }
    if (ed.open) {
        if (!edit_keys(d))
            return 0;
        d->leave = 0;
        return 1;
    }
    if(studio_on && library_key(d))return 1;
    switch (d->key) {
    case OMK_KEY_INFO:
        if(studio_on){
            style.message=0;
            actions_open();
            shelf_draw();
        }
        else edit_begin((u32)view.slot);
        break;
    case OMK_KEY_LEFT:
    case OMK_KEY_RIGHT:
    case OMK_KEY_DIAL_FRONT:
    case OMK_KEY_DIAL_REAR:
        if(studio_on)style.message=0;
        delta = d->key == OMK_KEY_LEFT ? -1 : d->key == OMK_KEY_RIGHT ? 1 : d->steps % view.count;
        view.cursor = (view.cursor + view.count + delta) % view.count;
        if (delta)
            view.apply_failed = 0;
        shelf_draw();
        break;
    case OMK_KEY_OK:
        tail = OMK_KEY_OK;
        if (no_dest) {                      /* no Colour Profile under this visit: never CP1 by default - ask */
            if(studio_on){style.page=ST_DEST;style.dest=0;style.message=0;}
            else style.message="MENU: choose a Colour Profile first";
            shelf_draw();
            break;
        }
        rc = shelf_apply((u32)view.slot, (u32)view.cursor);
        if (rc) {
            view.apply_failed = 1;
            if(studio_on)style.message="Apply failed - retry OK";
            shelf_draw();
            break;
        }
        shelf_applied(&view);
        api->visit_end(self, visit);
        visit = 0;
        if (from_scp) {                     /* opened from the control panel: back to shooting, as the camera's OK */
            from_scp = 0;
            no_dest = 0;
            d->leave = OMK_PM_LEAVE_SHOOTING;
            return 1;
        }
        break;
    case OMK_KEY_MENU:                      /* Stock modes: the camera's own screen, open as it is */
        tail = OMK_KEY_MENU;
        view.open = 0;
        api->visit_end(self, visit);
        visit = 0;
        from_scp = 0;
        no_dest = 0;
        break;
    case OMK_KEY_OK_UP:
    case OMK_KEY_MENU_UP:
    case OMK_KEY_OK_HOLD:
        break;
    case OMK_KEY_UP:
    case OMK_KEY_DOWN:                      /* Studio's list takes them (library_key); the compact shelf has no use */
        break;
    default:
        return 0;                           /* the firmware's: the screen may close (core then ends the visit) */
    }
    d->leave = 0;
    return 1;
}

/* INFO on the picture mode strip of a Color Profile: its next look, written during this press */
static void on_key(omk_ev *ev, void *data, void *ctx)
{
    omk_ev_pm_key *d = data;
    u16 cells[LOOK_CELLS];
    s16 values[LOOK_CELLS];
    u32 p = api->prof_get(), k, next;

    (void)ctx;
    if (shelf_on) {
        if (!shelf_keys(d))
            api->next(ev);
        return;
    }
    if (d->key != OMK_KEY_INFO || d->item != OMK_PM_ITEM_STRIP || p == OMK_PROF_NONE || OMK_PROF_IS_MONO(p) ||
        OMK_PROF_NUM(p) < 1 || OMK_PROF_NUM(p) > PROFILES) {
        api->next(ev);
        return;
    }
    k = OMK_PROF_NUM(p) - 1;
    next = stepped[k] ? stepped[k] : held[k].index;
    next = next && next <= (u32)nlooks ? next % (u32)nlooks : k % (u32)nlooks;
    look_cells(&looks[next], k, cells, values);
    if (api->prof_write(self, cells, values, LOOK_CELLS)) {
        api->next(ev);                      /* refused (logged by core): INFO as the camera has it */
        return;
    }
    d->leave = 0;                           /* taken: the screen stays */
    stepped[k] = (u8)(next + 1);
    if (api->defer(self, look_done, (void *)(uptr)(k | next << 8)))
        api->log(self, OMK_LOG_WARN, "color profile %u: look %u written, its hue and lightness not (queue full)", k + 1,
                 next + 1);
}

/* Core API 33: the control panel's Picture Mode cell opened the screen. Studio takes it over whichever mode is in use:
 * a Colour Profile's library, a Monochrome Profile's, or (Natural, the other camera modes, ART) the colour library to
 * browse, with no profile to apply to. Not taken (the camera's screen) when Studio is off, the visit or its first frame
 * fails. The OK that opened the screen has its release and hold to come: taken (tail) */
static void on_entry(omk_ev *ev, void *data, void *ctx)
{
    omk_ev_pm_entry *d = data;
    u32 p = api->prof_get(), n = OMK_PROF_NUM(p);
    int ok;

    (void)ctx;
    if (!scp_on || !studio_on || !shelf_on || visit || d->from != OMK_PM_FROM_SCP) {
        api->next(ev);
        return;
    }
    if (p != OMK_PROF_NONE && n >= 1 && n <= PROFILES)
        ok = OMK_PROF_IS_MONO(p) ? mono_visit_open(n - 1) : library_open(n - 1, 0);
    else
        ok = library_open(0, 1);
    if (!ok) {
        api->log(self, OMK_LOG_WARN, "control panel entry: Studio not opened, the camera's screen");
        api->next(ev);
        return;
    }
    from_scp = 1;
    tail = OMK_KEY_OK;
    api->log(self, OMK_LOG_INFO, "control panel entry: %s library (visit %u)%s", mono_visit ? "mono" : "colour", visit,
             no_dest ? ", no profile to apply to" : "");
}

/* LOOKS.BIN from the module folder, and the looks the profiles held */
static void load_looks(void)
{
    omk_file *f;
    u8 *buf;
    u32 len, k;
    held_t h;

    buf = api->alloc(self, LOOK_FILE_MAX + 1);
    looks = api->alloc(self, (LOOK_MAX+STUDIO_COPIES) * sizeof(look_t));
    if (!buf || !looks)
        return;
    const char *const banks[] = {"STUDIO.BIN", "LOOKS.BIN"};
    u32 bank_id = 0;
    for (unsigned candidate = 0; candidate < 2; candidate++) {
        f = api->file_open(self, banks[candidate], "r");
        if (!f)
            continue;
        len = api->file_read(f, buf, LOOK_FILE_MAX + 1);
        api->file_close(f);
        nlooks = looks_parse(buf, len, looks);
        if (nlooks > 0) {
            studio_on = candidate == 0;
            bank_id = looks_crc32(buf, len);
            break;
        }
        api->log(self, OMK_LOG_WARN, "%s: invalid OM5F file (%u bytes)", banks[candidate], len);
        nlooks = 0;
    }
    api->free(self, buf);
    if (!nlooks)
        return;
    imported=nlooks;
    if(studio_on){
        archive_writable=studio_read(api,self,bank_id,&library);sync_copies();
        mono_writable=mono_read(api,self,&mono_lib);mono_sync();
    }
    store = studio_on ? 0 : api->store_open(self, PROFILES * (8 + 16) + PROFILES * (8 + 40));
    for (k = 0; k < PROFILES && store; k++) {
        if (api->store_get(store, (u16)(k + 1), &h, sizeof(h)) != (int)sizeof(h) || !h.index)
            continue;
        if (h.index <= (u32)nlooks && same_name(h.name, looks[h.index - 1].name))
            held[k] = h;
        else
            api->log(self, OMK_LOG_INFO, "color profile %u: its look is no longer in LOOKS.BIN", k + 1);
    }
    for (k = 0; k < PROFILES && store; k++) {
        own_t o;

        if (api->store_get(store, (u16)(4 + k), &o, sizeof(o)) != (int)sizeof(o) || !o.on)
            continue;
        if (edit_check(o.v))
            api->log(self, OMK_LOG_WARN, "color profile %u: stored settings out of range, not used", k + 1);
        else
            own[k] = o;
    }
    for (k = 0; k < (u32)nlooks; k++)
        for (len = 0; len < SHELF_NAME + 1; len++)
            shelf_names[k][len] = len < LOOK_NAME ? looks[k].name[len] : 0;
    shelf_on = api->cfg_bool(self, "shelf", 1) && (frame = api->alloc(self, SHELF_FRAME_MAX)) != 0;
    full_on = studio_on || api->cfg_bool(self, "fullscreen", 1);
    scp_on = studio_on && shelf_on && api->cfg_bool(self, "scp", 1);
    api->log(self, OMK_LOG_INFO, "LOOKS.BIN: %d looks; INFO on a Color Profile %s", nlooks,
             shelf_on ? "opens the shelf" : "steps them");
}

static void step(void *ctx)
{
    (void)ctx;
    unsigned job=studio_apply_job;
    if(job){
        unsigned k=job>>8,index=(job&255)-1;
        look_done((void *)(uptr)(k|(index<<8)));
        studio_apply_job=0;
        return;  /* look_done already published this step */
    }
    publish(target(api->prof_get()));
}

int module_init(const omk_api *a, omk_mod *m)
{
    const char *scope;
    signed char one[1];
    u32 colors = 0, monos = 0, p, isp_scope = OMK_ISP_LIVE | OMK_ISP_STILLS;
    int rc;

    if (a->version < OMK_API_VERSION || a->size < sizeof(*a))
        return 1;                           /* core without the sector shifts (22), the camera gamma (23), the picture mode
                                               keys (24) or the profile write (25) */
    api = a;
    self = m;
    OMK_MODULE_KIND(api, self);
    if (!api->prof_count(&colors, &monos) || !colors) {
        api->log(self, OMK_LOG_WARN, "this camera has no colour profiles, nothing to do");
        return 2;
    }
    block = api->alloc(self, OMK_ISPB_SIZE);
    camera = api->alloc(self, 3 * 256 * sizeof(u16));
    deltas = api->alloc(self, 3 * 256 * sizeof(s16));
    if (!block || !camera || !deltas)
        return 3;
    for (p = 0; p < PROFILES; p++) {
        read_range(p, "hue", ini[p].hue, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "light", ini[p].light, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "mix", ini[p].mix, COL_MIX, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "tints", ini[p].tints, COL_TINTS, 0, 11);
        read_range(p, "balance", one, 1, -5, 5);
        ini[p].balance = one[0];
        read_range(p, "blacks", one, 1, -COL_STEP_MAX, COL_STEP_MAX);
        ini[p].blacks = one[0];
        read_range(p, "whites", one, 1, -COL_STEP_MAX, COL_STEP_MAX);
        ini[p].whites = one[0];
        for (rc = 1; rc < COL_TINTS; rc += 2)
            if (ini[p].tints[rc] > 10) {
                api->log(self, OMK_LOG_WARN, "cp%u_tints: a strength over 10, that tint off", p + 1);
                ini[p].tints[rc] = 0;
            }
    }
    load_looks();
    for (p = 0; p < PROFILES; p++) {
        use_look(p);
        if (own[p].on && own[p].v[EV_SHARP] < -2)   /* core keeps it only while the stored Sharpness is -2 */
            api->prof_sharp(self, OMK_PROF_COLOR(p + 1), own[p].v[EV_SHARP]);
    }
    if (nlooks && api->on(self, OMK_EV_PM_KEY, OMK_PH_REPLACE, 0, on_key, 0))
        api->log(self, OMK_LOG_WARN, "the picture mode key event is not available: looks are not stepped");
    if (scp_on && api->on(self, OMK_EV_PM_ENTRY, OMK_PH_REPLACE, 0, on_entry, 0)) {
        api->log(self, OMK_LOG_WARN, "the control panel entry is not available: Studio opens with INFO only");
        scp_on = 0;
    }
    scope = api->cfg_str(self, "scope", "both");
    if (scope[0] == 'l')
        isp_scope = OMK_ISP_LIVE;
    else if (scope[0] == 's')
        isp_scope = OMK_ISP_STILLS;
    rc = api->isp_scope(self, isp_scope);   /* takes the ISP service: from module_init only */
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "the ISP colour service is not available, code %d", rc);
        return 4;
    }
    if (api->every(self, STEP_MS, step, 0))
        return 5;
    for (p = 0; p < PROFILES; p++)
        if (any_set(&prof[p]))
            api->log(self, OMK_LOG_INFO, "color profile %u:%s%s%s", p + 1, hsl_set(&prof[p]) ? " hue / lightness" : "",
                     col_any(prof[p].mix, COL_MIX) ? " colour mix" : "", tone_set(&prof[p]) ? " tone" : "");
    step(0);
    return 0;
}
