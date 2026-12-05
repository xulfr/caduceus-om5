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
static u8 *frame;                           /* SHELF_FRAME_MAX: the display list core copies */
static char shelf_names[LOOK_MAX][SHELF_NAME + 1];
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
    dirty = 0;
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
    if (rc == -2)
        return;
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
    if (own[k].on) {                        /* a look replaces the profile's own settings */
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
static void shelf_draw(void)
{
    u32 k = (u32)view.slot, n;
    const char *applied = held[k].index && held[k].index <= (u32)nlooks ? shelf_names[held[k].index - 1] : "None";
    int rc;

    n = shelfui_frame(frame, SHELF_FRAME_MAX, &view, shelf_names, applied);
    n = n && full_on ? full_frame(frame, n, SHELF_FRAME_MAX) : n;
    rc = n ? api->ui_draw(self, visit, frame, n) : -1;
    if (rc && rc != -3)
        api->log(self, OMK_LOG_WARN, "shelf: frame not shown (%u bytes), code %d", n, rc);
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

    look_cells(&looks[i], k, cells, values);
    if (looks[i].wb_on) {
        rc = api->prof_read(self, &mode_cell, &mode, 1);
        for (m = 0; !rc && m < 13 && wb_order[m] != (u16)mode; m++)
            ;
        if (rc || m == 13) {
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
    }
}

/* The shelf's keys (as Codex's tools/shelf/visit.c pm_event): 1 - taken */
static int shelf_keys(omk_ev_pm_key *d)
{
    u32 p, k;
    int delta, rc;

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
    if (!visit) {
        p = api->prof_get();
        if (d->key != OMK_KEY_INFO || d->item != OMK_PM_ITEM_STRIP || p == OMK_PROF_NONE || OMK_PROF_IS_MONO(p) ||
            OMK_PROF_NUM(p) < 1 || OMK_PROF_NUM(p) > PROFILES)
            return 0;
        k = OMK_PROF_NUM(p) - 1;
        view.open = 0;
        ed.open = 0;
        if (!shelf_open(&view, (int)k, nlooks, held[k].index ? held[k].index - 1 : -1))
            return 0;
        visit = api->visit_begin(self, OMK_UI_PICTMODE, shelf_over, 0);
        if (!visit) {
            view.open = 0;
            return 0;
        }
        shelf_draw();
        d->leave = 0;
        return 1;
    }
    if (ed.open) {
        if (!edit_keys(d))
            return 0;
        d->leave = 0;
        return 1;
    }
    switch (d->key) {
    case OMK_KEY_INFO:
        edit_begin((u32)view.slot);
        break;
    case OMK_KEY_LEFT:
    case OMK_KEY_RIGHT:
    case OMK_KEY_DIAL_FRONT:
    case OMK_KEY_DIAL_REAR:
        delta = d->key == OMK_KEY_LEFT ? -1 : d->key == OMK_KEY_RIGHT ? 1 : d->steps % view.count;
        view.cursor = (view.cursor + view.count + delta) % view.count;
        if (delta)
            view.apply_failed = 0;
        shelf_draw();
        break;
    case OMK_KEY_OK:
        tail = OMK_KEY_OK;
        rc = shelf_apply((u32)view.slot, (u32)view.cursor);
        if (rc) {
            view.apply_failed = 1;
            shelf_draw();
            break;
        }
        shelf_applied(&view);
        api->visit_end(self, visit);
        visit = 0;
        break;
    case OMK_KEY_MENU:
        tail = OMK_KEY_MENU;
        view.open = 0;
        api->visit_end(self, visit);
        visit = 0;
        break;
    case OMK_KEY_OK_UP:
    case OMK_KEY_MENU_UP:
    case OMK_KEY_OK_HOLD:
    case OMK_KEY_UP:
    case OMK_KEY_DOWN:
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

/* LOOKS.BIN from the module folder, and the looks the profiles held */
static void load_looks(void)
{
    omk_file *f;
    u8 *buf;
    u32 len, k;
    held_t h;

    buf = api->alloc(self, LOOK_FILE_MAX + 1);
    looks = api->alloc(self, LOOK_MAX * sizeof(look_t));
    if (!buf || !looks)
        return;
    f = api->file_open(self, "LOOKS.BIN", "r");
    if (!f) {
        api->free(self, buf);
        return;
    }
    len = api->file_read(f, buf, LOOK_FILE_MAX + 1);
    api->file_close(f);
    nlooks = looks_parse(buf, len, looks);
    api->free(self, buf);
    if (nlooks < 0) {
        api->log(self, OMK_LOG_WARN, "LOOKS.BIN: not a valid OM5F version 1 file (%u bytes), no looks", len);
        nlooks = 0;
        return;
    }
    store = api->store_open(self, PROFILES * (8 + 16) + PROFILES * (8 + 40));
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
    full_on = api->cfg_bool(self, "fullscreen", 1);
    api->log(self, OMK_LOG_INFO, "LOOKS.BIN: %d looks; INFO on a Color Profile %s", nlooks,
             shelf_on ? "opens the shelf" : "steps them");
}

static void step(void *ctx)
{
    (void)ctx;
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
