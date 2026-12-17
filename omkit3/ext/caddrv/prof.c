/* CADDRV: profile writes and reads in a key's window, the picture mode chosen from a visit, the mode in force, the
 * stock list, the custom mode, the mode names, stills sharpness below -2. core/prof.c and the driver's parts of the
 * Caduceus 0.2.0 queue (API 25, 26, 29, 32, 34..36, 39, 40, 47..49), here; the profile change and the sharpness through
 * core's taps ("ui.write", "ui.after_write", "ui.read", "take") */
#include "cad.h"
#include "pmkey.h"

void cad_fw_mode_changed(void);             /* thunks.s */

#define ID_COLORTONE 111
#define ID_RECENT_SCP 2149
#define ID_CUSTOM 41                        /* the dial's custom recall: 1..4 for C1..C4, 0 when it leaves them */
#define ID_CAMERA 26
#define ID_SCENE_NAV 109
#define CC_RAW 9                            /* the stored 111 of the stock Color Creator (raw settings read) */
#define NATURAL_RAW 2
#define MODE_CC 21                          /* Color Creator, the UI's picture mode */
#define UI_VT 0x60bb6ad0                    /* the UI settings object's method table (core's wrapper in its +0) */
#define UI_WRITE_STOCK 0x608efc53           /* +0 without core's profile service */
#define UI_SELECTABLE 0x608eee71            /* +36: d0 id, d1 value; 1 - it may be chosen now */
#define UI_OBJ_PTR 0x61e44380
#define LIST_111 0x61199464                 /* the stock list of 111 (section 7 data) */
#define LIST_N 41
#define ENTRY 20
#define FIRST_ART 10
#define FIRST_ART_MODE 29

/* ------------------------------------------------------------------------------------------------------------------
 * Writes and reads */
int cad_prof_write(omk_mod *m, const u16 *cells, const s16 *values, u32 n)
{
    u32 i;

    if (!m || !cells || !values || !n || n > PMK_WRITE_MAX)
        return -1;
    if (!cad_prof_window()) {
        LOG(OMK_LOG_WARN, "profiles: values written only during an OK or INFO press on the picture mode screen, a "
            "visit's key or a profile change");
        return -2;
    }
    if (pmk_cells_ok(cells, values, n)) {
        LOG(OMK_LOG_WARN, "profiles: values refused (a setting or value outside the list)");
        return -1;
    }
    for (i = 0; i < n; i++)
        cad_setting_write(cells[i], values[i]);
    if (pmk_cells_stock(cells, n))
        cad_fw_mode_changed();              /* a stock mode's own setting: the firmware rebuilds the mode (it does so
                                               itself only on a write of 111) */
    LOG(OMK_LOG_INFO, "profiles: wrote %u values, from setting %u", n, cells[0]);
    return 0;
}

int cad_prof_read(omk_mod *m, const u16 *cells, s16 *values, u32 n)
{
    u32 i;

    if (!m || !cells || !values || !n || n > PMK_WRITE_MAX)
        return -1;
    if (!cad_prof_window())
        return -2;
    for (i = 0; i < n; i++)
        if (!pmk_cell_known(cells[i]))
            return -1;
    for (i = 0; i < n; i++)
        values[i] = (s16)cad_setting_get(cells[i]);
    return 0;
}

/* ------------------------------------------------------------------------------------------------------------------
 * The picture mode: the UI settings object's own write, as the strip's OK writes it (core's write wrapper in front of
 * it: the profile becomes active, Natural is stored, the profile change is noted) */
static int still_variant_now(void)
{
    static const u8 cams[] = {3, 4, 5, 6, 34, 59, 76, 77, 89, 90, 99, 100};
    u32 cam = cad_setting_read(ID_CAMERA), i;

    if (cad_setting_read(ID_SCENE_NAV))
        return 0;
    for (i = 0; i < sizeof(cams); i++)
        if (cam == cams[i])
            return 1;
    return 0;
}

static int ui_object_ok(void)
{
    u32 o = *(volatile u32 *)UI_OBJ_PTR;

    return ram_ptr(o) && *(volatile u32 *)o == UI_VT && *(volatile u32 *)UI_VT != UI_WRITE_STOCK;
}

static int ui_select(u32 mode)
{
    if (x->cpu() != 0 || !ui_object_ok())
        return -3;
    if (!still_variant_now())
        return -4;
    cad_ui_call_write(ID_COLORTONE, mode);
    cad_ui_call_write(ID_RECENT_SCP, mode);
    return 0;
}

static int stock_list_ok(void)
{
    const u8 *list = (const u8 *)LIST_111;

    return *(const u32 *)list == 7 && *(const u32 *)(list + FIRST_ART * ENTRY) == FIRST_ART_MODE &&
           *(const u32 *)(list + 40 * ENTRY) == 63;
}

/* Whether stock mode `mode` may be chosen now: 1 yes, 0 the firmware's rules refuse it; -1 not in the stock list, -2
 * not on CPU 0, -3 the list or the object is not as we know it, -4 the camera's mode keeps its own picture mode. ask:
 * the object's own check as well (GUI task: during a picture mode screen key), else only the shooting mode */
static int ui_offered(u32 mode, int ask)
{
    u32 i, f;

    if (!stock_list_ok())
        return -3;
    for (i = 0; i < LIST_N && *(const u32 *)(LIST_111 + i * ENTRY) != mode; i++)
        ;
    if (i == LIST_N)
        return -1;
    if (x->cpu() != 0)
        return -2;
    if (!still_variant_now())
        return -4;
    if (!ask)
        return 1;
    if (!ui_object_ok())
        return -3;
    f = *(volatile u32 *)(UI_VT + 36);
    if (f < CODE_LO && f != UI_SELECTABLE)
        return -3;
    return cad_ui_call_selectable(ID_COLORTONE, mode) != 0;
}

static int valid(u32 p)
{
    u32 colors = 0, monos = 0, n = OMK_PROF_NUM(p);

    if (!api->prof_count(&colors, &monos) || (p & ~0x1fu) || !n)
        return 0;
    return OMK_PROF_IS_MONO(p) ? n <= monos : n <= colors;
}

int cad_pm_select(omk_mod *m, u32 prof)
{
    u32 mode;
    int rc;

    if (!m || (prof != OMK_PROF_NONE && prof != OMK_PROF_CC && !OMK_PROF_IS_STOCK(prof) && !valid(prof)) ||
        !cad_visit_now(m))
        return -1;
    if (!cad_select_window())
        return -2;
    if (prof == OMK_PROF_NONE)
        mode = 1;                           /* Natural, as the UI numbers it */
    else if (prof == OMK_PROF_CC)
        mode = MODE_CC;                     /* stored as itself, no profile */
    else if (OMK_PROF_IS_STOCK(prof)) {
        mode = OMK_PROF_STOCK_MODE(prof);
        rc = ui_offered(mode, 1);
        if (rc <= 0)
            return rc ? rc : -5;
    } else
        mode = (OMK_PROF_IS_MONO(prof) ? 56 : 53) + OMK_PROF_NUM(prof);
    rc = ui_select(mode);
    if (!rc)
        LOG(OMK_LOG_INFO, "profiles: the picture mode chosen: %x (UI mode %u)", prof, mode);
    else
        LOG(OMK_LOG_WARN, "profiles: picture mode not chosen (%d)", rc);
    return rc;
}

int cad_pm_stock(u32 i, u32 *prof)
{
    int rc;

    if (!prof)
        return -1;
    if (!stock_list_ok())
        return -3;
    if (i >= LIST_N)
        return -1;
    *prof = OMK_PROF_STOCK(*(const u32 *)(LIST_111 + i * ENTRY));
    rc = ui_offered(OMK_PROF_STOCK_MODE(*prof), cad_pm_key_active());
    return rc == -4 ? 0 : rc;
}

u32 cad_pm_mode(void)
{
    u32 p = api->prof_get();

    if (p != OMK_PROF_NONE)
        return p;
    return cad_setting_read(ID_COLORTONE) == CC_RAW ? OMK_PROF_CC : OMK_PROF_NONE;
}

int cad_pm_natural(void)
{
    return api->prof_get() == OMK_PROF_NONE && cad_setting_read(ID_COLORTONE) == NATURAL_RAW;
}

u32 cad_pm_custom(void)
{
    u32 c = cad_setting_read(ID_CUSTOM) & 0xff;

    return c <= 4 ? c : 0;                  /* 1..4 the dial's C1..C4; anything else: none */
}

/* The stored picture mode as the UI numbers it: its last read of 111 (the tap "ui.read") while the raw value is the
 * one stored then; else, on CPU 0, the firmware's group read of 111; ~0u not known */
static volatile u32 ui_mode_seen, ui_raw_seen;

static u32 ui_mode(void)
{
    u32 raw = cad_setting_read(ID_COLORTONE), m;

    if (ui_raw_seen && ui_raw_seen - 1 == raw)
        return ui_mode_seen;
    if (x->cpu() != 0 || raw == 11 || raw == 12)
        return ~0u;
    m = cad_setting_get(ID_COLORTONE);
    return m <= 63 ? m : ~0u;
}

u32 cad_pm_stock_now(void)
{
    u32 m;

    if (api->prof_get() != OMK_PROF_NONE)
        return 0;
    m = ui_mode();
    if (m > 0xff || (m >= 54 && m <= 59))
        return 0;                           /* not known, or a profile's number (54..59) */
    return OMK_PROF_STOCK(m);
}

/* ------------------------------------------------------------------------------------------------------------------
 * Stills sharpness below -2 (0.2.0 API 29): while colour profile n's stored Sharpness is -2, its stills take the
 * module's value. The core task keeps the table (setting reads are CPU 0's); the tap "take" (any CPU) reads it past
 * the cache */
#define S_MODE 28735                        /* the shooting parameters as core's take filter writes them (pictprof.c): u8,
                                               11 a colour profile */
#define S_SHARP 28694                       /* u16, little-endian */
static s16 sharp_want[4];                   /* by profile 1..3: the module's value, 0 none */
static s32 sharp_now[16] __attribute__((aligned(64)));   /* the line the tap reads: [n] the value for stills, 0 none */

int cad_prof_sharp(omk_mod *m, u32 prof, s32 value)
{
    if (!m || prof == OMK_PROF_NONE || OMK_PROF_IS_MONO(prof) || OMK_PROF_IS_STOCK(prof) || !valid(prof) ||
        OMK_PROF_NUM(prof) > 3 || (value && (value < OMK_SHARP_MIN || value > -3)))
        return -1;
    sharp_want[OMK_PROF_NUM(prof)] = (s16)value;
    LOG(OMK_LOG_INFO, "profiles: color profile %u stills sharpness %d%s", OMK_PROF_NUM(prof), (int)value,
        value ? " while its Sharpness is -2" : " (the camera's)");
    return 0;
}

/* ------------------------------------------------------------------------------------------------------------------
 * The mode names (0.2.0 API 40): Color Creator's and Colour Profiles 1..3's strings in the loaded language's table */
#define MODE_NAMES 0x611b8d1c
#define MODE_NAMES_N 64
#define STR_RECORD 0xa407f540
#define STR_COUNT 4909
#define STR_SPAN 0x80000
#define NAME_TEXT 24
static const struct {
    u16 mode, text;
} pm_names[4] = {{MODE_CC, 1270}, {54, 2749}, {55, 2750}, {56, 2751}};
static u16 *pm_text[4];
static u16 *pm_buf[4][2];                   /* two a mode: a new name goes into the one the table does not point to */
static u32 pm_orig[4];
static u8 pm_on[4], pm_list_ok;
static omk_mod *name_owner;

static int pm_names_ok(void)
{
    const volatile u32 *l = (const volatile u32 *)MODE_NAMES;
    u32 k, i, found = 0;

    if (pm_list_ok)
        return 1;
    for (k = 0; k < 4; k++)
        for (i = 0; i < MODE_NAMES_N; i++)
            if (l[2 * i] == pm_names[k].mode) {
                found += l[2 * i + 1] == pm_names[k].text;
                break;
            }
    pm_list_ok = found == 4;
    return pm_list_ok;
}

/* 1 put, 0 in place (or nothing to put), -1 the table is not the one we know or the word is someone else's */
static int pm_name_put(u32 k)
{
    volatile u32 *rec = (volatile u32 *)STR_RECORD, *e;
    u32 list = rec[0], end = rec[1];

    if (end - list != 4 * STR_COUNT || list < STR_RECORD || end > STR_RECORD + STR_SPAN)
        return -1;
    e = (volatile u32 *)(list + 4 * pm_names[k].text);
    if (!pm_on[k]) {
        if (pm_text[k] && *e == (u32)pm_text[k] && pm_orig[k] >= STR_RECORD && pm_orig[k] < STR_RECORD + STR_SPAN) {
            *e = pm_orig[k];
            return 1;
        }
        return 0;
    }
    if (*e == (u32)pm_text[k])
        return 0;
    if (*e == (u32)pm_buf[k][0] || *e == (u32)pm_buf[k][1]) {
        *e = (u32)pm_text[k];
        return 1;
    }
    if (*e < STR_RECORD || *e >= STR_RECORD + STR_SPAN)
        return -1;
    pm_orig[k] = *e;
    *e = (u32)pm_text[k];
    return 1;
}

int cad_pm_name(omk_mod *m, u32 prof, const char *t)
{
    int k = prof == OMK_PROF_CC ? 0 : prof >= OMK_PROF_COLOR(1) && prof <= OMK_PROF_COLOR(3) ? (int)prof : -1;
    u32 n, b;
    u16 *w;

    if (!m || k < 0 || (name_owner && name_owner != m) || x->cpu() != 0)
        return -1;
    name_owner = m;
    if (!pm_names_ok())
        return -3;
    if (!t || !t[0]) {
        pm_on[k] = 0;
        return pm_name_put(k) < 0 ? -3 : 0;
    }
    b = pm_text[k] == pm_buf[k][0] ? 1 : 0; /* the buffer not in force */
    if (!pm_buf[k][b]) {
        pm_buf[k][b] = api->alloc(self, 2 * NAME_TEXT);
        if (!pm_buf[k][b])
            return -2;
    }
    w = pm_buf[k][b];
    for (n = 0; t[n] && n < NAME_TEXT - 1; n++)
        w[n] = t[n] >= 32 && t[n] < 127 && t[n] != '@' ? (u8)t[n] : '?';
    w[n] = 0;
    pm_text[k] = w;
    __asm__ volatile("" ::: "memory");      /* the name written before the table's word points to it */
    pm_on[k] = 1;
    return pm_name_put(k) < 0 ? -3 : 0;
}

/* ------------------------------------------------------------------------------------------------------------------
 * The taps and the core task's upkeep */
static int tap_ui_write(u32 tap, void *data)
{
    const u32 *d = data;                    /* drv_tap_ui_write: id, value, stored, from, to */

    (void)tap;
    if (d[3] != d[4])
        cad_prof_changed(d[3], d[4]);
    return 0;
}

static int tap_after_write(u32 tap, void *data)
{
    (void)tap;
    (void)data;
    cad_prof_change_run();
    return 0;
}

static int tap_ui_read(u32 tap, void *data)
{
    const u32 *d = data;                    /* id, the UI's value */

    (void)tap;
    if (x->cpu() == 0 && d[1]) {
        ui_mode_seen = d[1];
        ui_raw_seen = cad_setting_read(ID_COLORTONE) + 1;
    }
    return 0;
}

static int tap_take(u32 tap, void *data)
{
    u8 *s = *(u8 **)data;                   /* drv_tap_take: the parameters, the profile */
    u32 p = ((u32 *)data)[1];
    s32 v;

    (void)tap;
    if (OMK_PROF_IS_MONO(p) || OMK_PROF_NUM(p) > 3 || s[S_MODE] != 11)
        return 0;
    v = *(volatile s32 *)((u32)&sharp_now[OMK_PROF_NUM(p)] + UNCACHED);
    if (v) {
        s[S_SHARP] = (u8)(v & 0xff);
        s[S_SHARP + 1] = (u8)((v >> 8) & 0xff);
    }
    return 0;
}

static int find_tap(const char *name)
{
    u32 i, k;
    const char *t;

    for (i = 0; i < 16; i++) {
        t = x->tap_name(i);
        if (!t)
            continue;
        for (k = 0; t[k] && t[k] == name[k]; k++)
            ;
        if (!t[k] && !name[k])
            return (int)i;
    }
    return -1;
}

int cad_taps_install(void)
{
    static int rc = -1;
    int a = find_tap("ui.write"), b = find_tap("ui.after_write"), c = find_tap("ui.read"), d = find_tap("take");

    if (rc >= 0)
        return rc;
    if (a < 0 || b < 0 || c < 0 || d < 0)
        return rc = 1;                      /* core without the om5m2 taps */
    rc = x->tap_set(self, (u32)a, tap_ui_write) || x->tap_set(self, (u32)b, tap_after_write) ||
         x->tap_set(self, (u32)c, tap_ui_read) || x->tap_set(self, (u32)d, tap_take) ? 2 : 0;
    return rc;
}

void cad_prof_service(void)
{
    static const u16 cells[4] = {0, 904, 905, 906};    /* the colour profiles' Sharpness */
    u32 n;
    s32 v;

    for (n = 1; n <= 3; n++) {
        v = sharp_want[n] && (s16)cad_setting_read(cells[n]) == -2 ? sharp_want[n] : 0;
        *(volatile s32 *)((u32)&sharp_now[n] + UNCACHED) = v;
    }
    for (n = 0; n < 4; n++)
        if (pm_on[n] && pm_name_put(n) > 0)
            LOG(OMK_LOG_INFO, "profiles: the firmware loaded its strings again, mode name %u put back", n);
}
