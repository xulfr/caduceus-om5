#include "mono.h"
#include "effects.h"
#include "recfile.h"
#include "recipemix.h"

/* Monochrome Profile p's settings (pmkey.h, API 32): the camera's own refresh copies these for picture mode 57 + p */
static const u16 mono_base[MONO_CELLS] = {1007, 1012, 1003, 999, 994, 990, 1017, 1021, 1022, 1023};
static const signed char mono_lo[MC_COUNT] = {0, 0, 0, 0, -2, -2, -5, -7, -7, -7, 0, 0, 0, 0, -5, 0, -RX_BORDER_MAX, 0};
static const signed char mono_hi[MC_COUNT] = {8, 3, 4, 3, 2, 2, 5, 7, 7, 7, 5, 5, 5, 5, 5, RX_ART_EFFECTS, RX_BORDER_MAX, RX_ISO_MAX};
static const signed char mono_neutral[MC_COUNT] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; /* stock: level 2 (hsl.s:
                                                                                                    1011 = 2) */
/* The filter values in the order the camera's own mono_dial steps them (its descriptor list from None: research/
 * OM5II-MONO-FILTER-CP-2026-11-17.md) */
static const signed char mono_filter_order[9] = {0, 1, 2, 3, 6, 7, 8, 4, 5};
static const char *const mono_filters[9] = {"None", "Yellow", "Orange", "Red", "Green", "Yellow-Green", "Magenta", "Blue",
                                       "Cyan"};
/* Toning as Monotone's Picture Tone row lists it (the shared row 0x83); not yet seen on the camera */
static const char *const mono_tonings[5] = {"None", "Sepia", "Blue", "Purple", "Green"};
static const char *const mono_grains[4] = {"Off", "Low", "Standard", "High"};
static const char *const mono_labels[MC_COUNT] = {"Colour filter", "Filter level", "Toning", "Film grain", "Contrast",
                                             "Sharpness", "Shading", "Highlights", "Midtones", "Shadows", "Halation",
                                             "Glow", "Pin Hole", "White Edge", "Clarity", "Effect", "Border", "ISO"};

const struct mono_look mono_presets[MONO_PRESETS] = {
    {"Neutral", {0, 2, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Red Filter", {3, 2, 0, 0, 1, 0, 0, 0, 0, 0}},
    {"Yellow Sky", {1, 1, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Sepia Print", {0, 2, 1, 0, -1, 0, -1, 0, 0, 1}},
    {"Grain Std", {0, 2, 0, 2, 1, 0, 0, 0, 0, 0}},
    {"Hard Mono", {2, 3, 0, 1, 2, 1, -2, 2, 0, -2}},
};

int mono_valid(const struct mono_look *l)
{
    if (!l->name[0] || l->name[LOOK_NAME])
        return 0;
    for (int i = 0; i < LOOK_NAME && l->name[i]; i++)
        if (l->name[i] < 32 || l->name[i] > 126 || l->name[i] == '@')
            return 0;
    for (int i = 0; i < MC_COUNT; i++)
        if (l->v[i] < mono_lo[i] || l->v[i] > mono_hi[i])
            return 0;
    return 1;
}

int mono_has_fx(const struct mono_look *l)
{
    for (int i = MONO_CELLS; i < MC_COUNT; i++)
        if (l->v[i])
            return 1;
    return 0;
}

void mono_cells(const struct mono_look *l, u32 p, u16 cells[MONO_CELLS], s16 values[MONO_CELLS])
{
    for (int i = 0; i < MONO_CELLS; i++) {
        cells[i] = (u16)(mono_base[i] + (i >= MC_HIGH ? 3 * p : p));
        values[i] = l->v[i];
    }
}

const char *mono_label(int control)
{
    return control >= 0 && control < MC_COUNT ? mono_labels[control] : "";
}

const char *mono_text(int control, int value, char buf[8])
{
    if (control == MC_FILTER && value >= 0 && value <= 8)
        return mono_filters[value];
    if (control == MC_TONING && value >= 0 && value <= 4)
        return mono_tonings[value];
    if (control == MC_ISO)
        return rx_iso_name(value);
    if (control == MC_GRAIN && value >= 0 && value <= 3)
        return mono_grains[value];
    if (control == MC_BORDER)
        return ws_border_text(value, buf);
    /* "+2", "-1"; 0 as "0" except the filter level, which the camera shows as "+n" */
    int a = value < 0 ? -value : value, n = 0;
    if (value < 0)
        buf[n++] = '-';
    else if (value > 0 || control == MC_LEVEL)
        buf[n++] = '+';
    buf[n++] = (char)('0' + a % 10);
    buf[n] = 0;
    return buf;
}

void mono_range(int control, int *lo, int *hi)
{
    int c = control >= 0 && control < MC_COUNT;
    *lo = c ? mono_lo[control] : 0;
    *hi = c ? mono_hi[control] : 0;
}

int mono_filter_place(int value)
{
    int at = 0;
    while (at < 9 && mono_filter_order[at] != value)
        at++;
    return at % 9;
}

int mono_step(int control, int value, int delta)
{
    if (control == MC_FILTER) {
        int at = 0;
        while (at < 9 && mono_filter_order[at] != value)
            at++;
        at = ((at % 9) + delta % 9 + 9) % 9;
        return mono_filter_order[at];
    }
    if(delta>mono_hi[control]-value)return mono_hi[control];
    if(delta<mono_lo[control]-value)return mono_lo[control];
    return value + delta;
}

/* ---- The archive: two alternating generations, as studioarchive.c (recfile.h) ---- */

static const char *const mono_paths[] = {"MONO2A.DAT", "MONO2B.DAT"};

static void mono_clear(struct mono_archive *a)
{
    for (u32 i = 0; i < sizeof(*a); i++)
        ((u8 *)a)[i] = 0;
    a->home = -1;
}

/* The n bytes of slot's file as rec_load left them in rec_buf: 1 valid (decoded into out when out is given), 0, -1 */
static int mono_decode(int slot, int n, struct mono_archive *out, u32 *gen, u32 *crc)
{
    struct rec_head h;
    struct mono_look l;
    const u8 *p;
    u32 at = REC_HEAD, length, flags;

    if (n <= 0)
        return n;
    if (!rec_head_read(rec_buf, (u32)n, slot, &h) || h.kind != REC_MONO ||
        (h.version != REC_VERSION_MIN && h.version != REC_VERSION_FX && h.version != REC_VERSION_ISO) ||
        h.count > MONO_COPIES || h.bank ||
        (h.builtin_favs >> MONO_PRESETS))
        return -1;
    if (out) {
        mono_clear(out);
        out->generation = h.generation;
        out->count = h.count;
        out->home = h.home;
        for (u32 i = 0; i < MONO_PRESETS; i++)
            out->fav[i] = (u8)((h.builtin_favs >> i) & 1);
    }
    for (u32 i = 0; i < h.count; i++) {
        if (!rec_next(rec_buf, &h, &at, &p, &length, &flags) || length < MONO_PAYLOAD_V2 || (flags & ~REC_FAV))
            return -1;
        for (u32 j = 0; j < sizeof(l); j++)  /* a record from before the effects: they are 0 */
            ((u8 *)&l)[j] = j < length ? p[j] : 0;
        if (!mono_valid(&l))
            return -1;
        if (out) {
            out->copies[i] = l;
            out->fav[MONO_PRESETS + i] = (u8)(flags & REC_FAV);
        }
    }
    if (at != h.length - 4)
        return -1;
    *gen = h.generation;
    *crc = looks_crc32(rec_buf, h.length - 4);
    if (out)
        out->crc = *crc;
    return 1;
}

/* The newest valid slot: 1 + slot; 0 nothing on the card; -1 files there, none valid */
static int mono_newest(const omk_api *api, omk_mod *m, u32 *gen, u32 *crc)
{
    u32 g[2] = {0, 0}, c[2] = {0, 0};
    int r[2];

    for (int s = 0; s < 2; s++)
        r[s] = mono_decode(s, rec_load(api, m, mono_paths[s], rec_buf, REC_BUF), 0, &g[s], &c[s]);
    int best = r[1] == 1 && (r[0] != 1 || g[1] > g[0]) ? 1 : r[0] == 1 ? 0 : -1;
    if (best < 0)
        return r[0] || r[1] ? -1 : 0;
    *gen = g[best];
    *crc = c[best];
    return 1 + best;
}

int mono_read(const omk_api *api, omk_mod *m, struct mono_archive *out)
{
    /* Two opens, as studio_read (D190): slot A decoded into out as it is read; B checked, and decoded from the same read
       when it is the newer */
    u32 g[2] = {0, 0}, c[2] = {0, 0};
    int n = rec_load(api, m, mono_paths[0], rec_buf, REC_BUF), r[2];

    r[0] = mono_decode(0, n, out, &g[0], &c[0]);
    n = rec_load(api, m, mono_paths[1], rec_buf, REC_BUF);
    r[1] = mono_decode(1, n, 0, &g[1], &c[1]);
    if (r[1] == 1 && (r[0] != 1 || g[1] > g[0]))
        r[0] = mono_decode(1, n, out, &g[1], &c[1]);
    if (r[0] == 1)
        return 1;
    mono_clear(out);
    if (r[0] || r[1]) {
        if (api->log)
            api->log(m, OMK_LOG_WARN, "studio: MONO2A/B.DAT unreadable: kept as they are, mono library read only");
        return 0;
    }
    return 1;
}

int mono_write(const omk_api *api, omk_mod *m, struct mono_archive *next)
{
    u32 gen = 0, crc = 0;

    if (api->card_busy() != 0 || next->generation == 0xffffffffu || next->count > MONO_COPIES)
        return 0;
    int at = mono_newest(api, m, &gen, &crc);
    if (at < 0)
        return 0;
    if (!at)
        gen = crc = 0;
    if (gen != next->generation || crc != next->crc)
        return 0;                           /* the card is not the one this library was read from */
    /* the effects (D47): a library with any is version 3, so an older module reads it and leaves it alone rather than
       drop them at its next save; one without keeps version 2 and the 23-byte records */
    u32 fx = 0, iso = 0, more = 0;
    for (u32 i = 0; i < next->count; i++) {
        fx |= (u32)mono_has_fx(&next->copies[i]);
        iso |= next->copies[i].v[MC_ISO] != 0;
        more |= next->copies[i].v[MC_ISO] || next->copies[i].v[MC_BORDER];
    }
    struct rec_head h = {next->generation + 1, 0, next->count, 0, 0, next->home, REC_MONO,
                         iso ? REC_VERSION_ISO : fx ? REC_VERSION_FX : REC_VERSION_MIN};
    for (u32 i = 0; i < MONO_PRESETS; i++)
        h.builtin_favs |= (u32)(next->fav[i] & 1) << i;
    u32 end = rec_open(rec_buf, &h);
    for (u32 i = 0; i < next->count; i++)
        if (!rec_put(rec_buf, REC_BUF, &end, &next->copies[i], more ? sizeof(next->copies[i]) : fx ? MONO_PAYLOAD_V3 : MONO_PAYLOAD_V2,
                     next->fav[MONO_PRESETS + i] ? REC_FAV : 0, REC_MONO))
            return 0;
    u32 size = rec_close(rec_buf, end, &crc);
    if (!rec_store(api, m, mono_paths[h.generation & 1], rec_buf, size))
        return 0;
    next->generation = h.generation;
    next->crc = crc;
    return 1;
}

/* ---- The visit ---- */

const struct mono_look *mono_at(const struct mono_archive *a, int i)
{
    return i < MONO_PRESETS ? &mono_presets[i] : &a->copies[i - MONO_PRESETS];
}

static int mono_same(const char *a, const char *b)
{
    for (int i = 0; i < LOOK_NAME; i++)
        if (a[i] != b[i])
            return 0;
        else if (!a[i])
            return 1;
    return 1;
}

void mono_open(struct mono_ui *ui, const struct mono_archive *a, int slot, int applied)
{
    ui->page = MP_LIBRARY;
    ui->count = MONO_PRESETS + (int)a->count;
    ui->cursor = applied >= 0 && applied < ui->count ? applied : 0;
    ui->slot = slot;
    ui->choice = ui->letter = ui->renaming = 0;
    ui->message = 0;
}

void mono_mix(const struct mono_look *a, const struct mono_look *b, int w, struct mono_look *out)
{
    const struct mono_look *larger = w > MIX_MAX / 2 ? b : a;
    struct mono_look r = *a;

    for (int c = 0; c < MC_COUNT; c++)
        r.v[c] = c == MC_FILTER || c == MC_LEVEL || c == MC_TONING || c == MC_ART || c == MC_BORDER || c == MC_ISO ? larger->v[c] :
                 (signed char)mix_value(a->v[c], b->v[c], w, mono_lo[c], mono_hi[c]);
    *out = r;
}

/* D70 (owner 2026-12-18: "the effects tab UI is different between mono and colour"): Detail as a Colour Profile's -
 * Sharpness, Grain, then the stills-only Halation, Glow and Clarity - and an Effects tab as its: one effect at a time */
const char *const mono_tools[MT_COUNT]={"Base","Filter","Toning","Tone curve","Detail","Effects","ISO"};
static const int controls[MT_COUNT][5]={
    {MC_BASE,MC_MIXB,MC_SHARE}, {MC_FILTER,MC_LEVEL}, {MC_TONING}, {MC_SHADOW,MC_MID,MC_HIGH,MC_CONTRAST},
    {MC_SHARP,MC_GRAIN,MC_HALATION,MC_GLOW,MC_CLARITY}, {MC_FX_PICK,MC_FX_STRENGTH}, {MC_ISO}
};
int mono_effects_on;
int mono_rows(int tool)
{
    static const int count[MT_COUNT]={3,2,1,4,5,2,1};
    return tool==MT_DETAIL && !mono_effects_on?2:count[tool];   /* round 28: halation, glow and clarity left out */
}
int mono_control_at(int tool,int row)
{
    if(tool<0||tool>=MT_COUNT||row<0||row>=mono_rows(tool))return controls[tool<0||tool>=MT_COUNT?0:tool][0];
    return controls[tool][row];
}
int mono_effect(const struct mono_look *l)
{
    int e=ws_art_we(l->v[MC_ART]);
    if(e!=WE_NONE && e<ws_effect_count())return e;
    return l->v[MC_WEDGE]>0?WE_WEDGE:l->v[MC_PINHOLE]>0?WE_PINHOLE:l->v[MC_SHADING]?WE_VIGNETTE:WE_NONE;
}
void mono_effect_set(struct mono_look *l,int e)
{
    e=e<0?0:e>=ws_effect_count()?ws_effect_count()-1:e;
    l->v[MC_SHADING]=(signed char)(e!=WE_VIGNETTE?0:l->v[MC_SHADING]?l->v[MC_SHADING]:-2);
    l->v[MC_PINHOLE]=(signed char)(e!=WE_PINHOLE?0:l->v[MC_PINHOLE]>0?l->v[MC_PINHOLE]:3);
    l->v[MC_WEDGE]=(signed char)(e!=WE_WEDGE?0:l->v[MC_WEDGE]>0?l->v[MC_WEDGE]:3);
    l->v[MC_ART]=(signed char)ws_we_art(e);
}
int mono_strength_control(const struct mono_look *l)
{
    int e=mono_effect(l);
    return e==WE_VIGNETTE?MC_SHADING:e==WE_PINHOLE?MC_PINHOLE:e==WE_WEDGE?MC_WEDGE:-1;
}
int mono_enabled(const struct mono_look *look,int control)
{
    if(control==MC_FX_STRENGTH)return mono_strength_control(look)>=0;
    return control<MC_EFFECT_OFF && (control!=MC_LEVEL || look->v[MC_FILTER]);
}
/* The draft from Base's rows: Start from, mixed with B at its share when one is chosen */
static void mono_base_draft(struct mono_ui *ui, const struct mono_archive *a)
{
    ui->draft=*mono_at(a,ui->base);
    if(ui->mixb>=0 && ui->share>0)mono_mix(mono_at(a,ui->base),mono_at(a,ui->mixb),ui->share,&ui->draft);
    ui->dirty=1;
}

/* The first "Mono NN" no recipe uses (three digits past 99): a recipe of its own, standing in for none */
void mono_new_name(struct mono_ui *ui, const struct mono_archive *a)
{
    ui->origin = 0;
    for (int n = 1; n <= MONO_MAX; n++) {
        char name[LOOK_NAME + 1] = "Mono 00     ";
        int used = 0, end = n > 99 ? 8 : 7;
        for (int q = 0, v = n; q < end - 5; q++, v /= 10)
            name[end - 1 - q] = (char)('0' + v % 10);
        name[end] = 0;
        for (int j = 0; j < MONO_PRESETS + (int)a->count && !used; j++)
            used = mono_same(name, mono_at(a, j)->name);
        if (!used) {
            for (int j = 0; j < LOOK_NAME; j++)
                ui->name[j] = j < end ? name[j] : ' ';
            ui->name[LOOK_NAME] = 0;
            return;
        }
    }
}
int mono_origin(const struct mono_archive *a, int i)
{
    if (i < MONO_PRESETS || i >= MONO_PRESETS + (int)a->count)
        return 0;
    for (int p = 0; p < MONO_PRESETS; p++)
        if (mono_same(mono_at(a, i)->name, mono_presets[p].name))
            return p + 1;
    return 0;
}
int mono_stand_in(const struct mono_archive *a, int p)
{
    for (int i = MONO_PRESETS; i < MONO_PRESETS + (int)a->count; i++)
        if (mono_origin(a, i) == p + 1)
            return i;
    return -1;
}
void mono_edit_from(struct mono_ui *ui, const struct mono_archive *a, int i)
{
    if (i >= 0)
        ui->draft = *mono_at(a, i);
    else
        for (int c = 0; c < MC_COUNT; c++)
            ui->draft.v[c] = mono_neutral[c];
    ui->source=i;ui->dirty=i<0;
    ui->base=i<0?0:i;
    ui->mixb=-1;ui->share=50;
    ui->editing=-1;
    ui->tool=MT_BASE;
    ui->focus=0;ui->rail=0;
    for(int t=0;t<MT_COUNT;t++)ui->row[t]=0;
    ui->page = MP_EDITOR;
    /* R5-16: an edit of a preset no copy stands in for yet is saved under the preset's name, in its place */
    ui->origin = 0;
    if (i >= 0 && i < MONO_PRESETS && mono_stand_in(a, i) < 0) {
        int end = 0;
        for (int j = 0; j < LOOK_NAME; j++) {
            if (!mono_presets[i].name[j])
                end = 1;
            ui->name[j] = end ? ' ' : mono_presets[i].name[j];
        }
        ui->name[LOOK_NAME] = 0;
        ui->origin = i + 1;
        return;
    }
    mono_new_name(ui, a);
}

int mono_edit(struct mono_ui *ui, const struct mono_archive *a, int writable, int i)
{
    ui->message = 0;
    if (!writable || a->count >= MONO_COPIES) {
        ui->message = writable ? "Not saved: too many recipes" : "Library read only";
        return 0;
    }
    mono_edit_from(ui, a, i);
    return 1;
}

int mono_manage_rows(const struct mono_ui *ui, const struct mono_archive *a, int rows[MM_COUNT])
{
    int n = 0, copy = ui->cursor >= MONO_PRESETS;
    rows[n++] = MM_EDIT;
    rows[n++] = MM_COPY;
    if (copy)
        rows[n++] = MM_RENAME;
    rows[n++] = MM_STAR;
    if (copy)
        rows[n++] = mono_origin(a, ui->cursor) ? MM_RESTORE : MM_DELETE;
    return n;                               /* Profile slots: under Settings (R4-6) */
}

void mono_reset_tool(struct mono_ui *ui)
{
    if (ui->tool == MT_FX) {                /* D70: the effect back to None */
        if (mono_effect(&ui->draft) != WE_NONE)
            ui->dirty = 1;
        mono_effect_set(&ui->draft, WE_NONE);
        return;
    }
    for (int r = 0; r < mono_rows(ui->tool); r++) {
        int c = mono_control_at(ui->tool, r);
        if (c < MC_COUNT && mono_enabled(&ui->draft, c) && ui->draft.v[c] != mono_neutral[c]) {
            ui->draft.v[c] = mono_neutral[c];
            ui->dirty = 1;
        }
    }
}

static int mono_dial(u32 key)
{
    return key == OMK_KEY_DIAL_FRONT || key == OMK_KEY_DIAL_REAR;
}

enum mono_action mono_key(struct mono_ui *ui, const struct mono_archive *a, int writable, u32 key, s32 steps)
{
    static const char letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
    int delta = key == OMK_KEY_LEFT ? -1 : key == OMK_KEY_RIGHT ? 1 : mono_dial(key) ? (int)steps : 0;

    static int ok_tap;                      /* OK on a control: Done at its release, unless held (R4-9, as colour) */
    if (key == OMK_KEY_OTHER)
        return MA_PASS;
    if (key == OMK_KEY_OK_UP && ok_tap && ui->page == MP_EDITOR && ui->focus) {
        ok_tap = 0;
        if (ui->rail)                       /* on the rail: back into the tool's controls (R5-13) */
            ui->rail = 0;
        else
            ui->focus = 0;
        return MA_DRAW;
    }
    if (key != OMK_KEY_OK_UP)
        ok_tap = key == OMK_KEY_OK && ui->page == MP_EDITOR && ui->focus;
    if (key == OMK_KEY_OK_HOLD && ui->page == MP_EDITOR && ui->focus) {    /* hold OK on a control: reset */
        int control = mono_control_at(ui->tool, ui->row[ui->tool]);
        if (control == MC_FX_PICK || control == MC_FX_STRENGTH) {   /* D70: the effect back to None */
            if (mono_effect(&ui->draft) != WE_NONE) ui->dirty = 1;
            mono_effect_set(&ui->draft, WE_NONE);
        } else if (control < MC_COUNT && mono_enabled(&ui->draft, control)) {
            if (ui->draft.v[control] != mono_neutral[control]) ui->dirty = 1;
            ui->draft.v[control] = mono_neutral[control];
        }
        return MA_DRAW;
    }
    if (key == OMK_KEY_OK_UP || key == OMK_KEY_MENU_UP || key == OMK_KEY_OK_HOLD)
        return MA_DRAW;
    switch (ui->page) {
    case MP_LIBRARY:
        if (key == OMK_KEY_MENU)
            return MA_LEAVE;
        if (key == OMK_KEY_OK)
            return MA_APPLY;
        ui->message = 0;
        if (mono_dial(key)) {
            ui->cursor = ((ui->cursor + delta) % ui->count + ui->count) % ui->count;
        } else if (key == OMK_KEY_RIGHT) {
            if(writable && ui->cursor>=MONO_PRESETS){
                mono_edit_from(ui,a,ui->cursor);
                ui->editing=ui->cursor;
            }else mono_edit(ui, a, writable, ui->cursor);
        } else if (key == OMK_KEY_INFO) {
            ui->page = MP_MANAGE;
            ui->choice = 0;
        }
        return MA_DRAW;
    case MP_EDITOR: {
        int tool=ui->tool, *row=&ui->row[tool], count=mono_rows(tool);
        int control=mono_control_at(tool,*row);
        ui->message=0;
        /* Round 14 (owner: the D-pad moves, the dials change): in a tool the controls lie in a row along the bottom -
           Left/Right the control (stopping at the ends), the dials its value, MENU back; Left never leaves a tool. On
           the tool list (a column) Up/Down the tool; Left and MENU leave as before */
        /* R5-13 (idea 11, as colour): Left from the first control onto the rail of tools; there Up/Down the tool,
           Right, OK or a dial back into its controls (a dial changes the one adjusted), MENU the tools list */
        /* R5-14 (owner round 15, as colour): Up/Down the control, top to bottom, stopping at the ends; Left/Right
           along the chips (filter, toning), the front dial the value, the rear dial the tool; Left where there is no
           row, or at the chips' start, onto the rail */
        /* R5-15 (owner 2026-12-11, as colour): the D-pad moves only - Up/Down the control, stopping at the ends;
           Left onto the rail (Right nothing); the rear dial moves quickly - the controls, as Up/Down, and on the
           rail the tool; the front dial alone changes a value (the chips' too). INFO: nothing in a tool (no views) */
        if(ui->focus && ui->rail && key!=OMK_KEY_MENU){
            if(key==OMK_KEY_UP || key==OMK_KEY_DOWN){ui->tool=(tool+MT_COUNT+(key==OMK_KEY_UP?-1:1))%MT_COUNT;return MA_DRAW;}
            if(key==OMK_KEY_DIAL_REAR){ui->tool=((tool+(int)steps)%MT_COUNT+MT_COUNT)%MT_COUNT;return MA_DRAW;}
            if(key==OMK_KEY_RIGHT){ui->rail=0;return MA_DRAW;}
            if(key!=OMK_KEY_DIAL_FRONT)return MA_DRAW;
            ui->rail=0;
        }
        if(tool==MT_FX && mono_strength_control(&ui->draft)<0)count=1;   /* D70: no strength - the effect row alone */
        if(ui->focus && tool==MT_FX && (key==OMK_KEY_DIAL_REAR || key==OMK_KEY_DIAL_FRONT) && steps){
            /* D70 (as colour's round 51): on Effects the rear dial the effect, the front its strength where it has one */
            struct mono_look was=ui->draft;
            if(key==OMK_KEY_DIAL_REAR || mono_strength_control(&ui->draft)<0)
                mono_effect_set(&ui->draft,mono_effect(&ui->draft)+(int)steps);
            else{
                int c=mono_strength_control(&ui->draft),next=mono_step(c,ui->draft.v[c],steps);
                if(c!=MC_SHADING && next<1)next=1;
                if(c==MC_SHADING && !next)next=steps>0?1:-1;
                ui->draft.v[c]=(signed char)next;
            }
            for(int c=0;c<MC_COUNT;c++)if(was.v[c]!=ui->draft.v[c])ui->dirty=1;
            if(mono_strength_control(&ui->draft)<0)*row=0;
            ui->live=1;
            return MA_DRAW;
        }
        if(ui->focus && tool==MT_TONE && (key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_REAR)){
            /* D76 (owner 2026-12-18: "the d pad up and down ... should be reserved for moving to the contrast section
               below - check the colour profile buttons"): as colour's Tone curve (R5-39) - the curve one stop, its point
               the rear dial's; Up/Down between the curve and Contrast */
            int pt=ui->tone_pt<0||ui->tone_pt>2?0:ui->tone_pt;
            if(*row<3)pt=*row;
            if(key==OMK_KEY_DIAL_REAR && *row<3){int p=*row+(int)steps;*row=p<0?0:p>2?2:p;}
            else if(key==OMK_KEY_DOWN || (key==OMK_KEY_DIAL_REAR && steps>0))*row=3;
            else *row=pt;
            if(*row<3)pt=*row;
            ui->tone_pt=pt;
            return MA_DRAW;
        }
        if(ui->focus && (key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_REAR)){
            int to=*row+(key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:(int)steps);
            *row=to<0?0:to>=count?count-1:to;
            return MA_DRAW;
        }
        if(ui->focus && (key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT || key==OMK_KEY_INFO)){
            if(key==OMK_KEY_LEFT && ui->live)ui->focus=0;   /* round 20: the rail is out of the tool */
            return MA_DRAW;
        }
        if(key==OMK_KEY_LEFT && ui->live)return MA_DRAW;   /* round 20: on the rail Left does nothing; MENU leaves */
        if(key==OMK_KEY_MENU || key==OMK_KEY_LEFT){
            if(ui->focus){ui->focus=0;ui->rail=0;}
            else if(ui->dirty)return MA_LEAVE_DRAFT;
            else ui->page=MP_LIBRARY;
        }else if(key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_REAR){   /* R5-14: the rear dial the tool */
            ui->tool=(tool+MT_COUNT+(key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:(int)(steps%MT_COUNT)))%MT_COUNT;
        }else if(key==OMK_KEY_RIGHT){
            ui->focus=1;ui->live=1;
        }else if(key==OMK_KEY_OK && !ui->focus){
            return MA_COMMIT;
        }else if(key==OMK_KEY_INFO && !ui->focus){
            return MA_MORE;
        }else if(mono_dial(key) && steps){
            if(!ui->focus){ui->focus=1;ui->live=1;*row=0;control=mono_control_at(tool,0);}
            if(control==MC_BASE){
                ui->base=(ui->base+ui->count+steps%ui->count)%ui->count;
                mono_base_draft(ui,a);
            }else if(control==MC_MIXB){       /* None, then the list */
                ui->mixb=(ui->mixb+1+ui->count+1+steps%(ui->count+1))%(ui->count+1)-1;
                mono_base_draft(ui,a);
            }else if(control==MC_SHARE){
                int s=ui->share+10*steps;
                ui->share=s<0?0:s>MIX_MAX?MIX_MAX:s;
                if(ui->mixb>=0)mono_base_draft(ui,a);
            }else if(control==MC_FX_PICK){      /* D70: the effect, one at a time, held at either end */
                int e=mono_effect(&ui->draft);
                struct mono_look was=ui->draft;
                mono_effect_set(&ui->draft,e+(int)steps);
                for(int c=0;c<MC_COUNT;c++)if(was.v[c]!=ui->draft.v[c])ui->dirty=1;
            }else if(control==MC_FX_STRENGTH){
                int c=mono_strength_control(&ui->draft);
                if(c>=0){
                    int next=mono_step(c,ui->draft.v[c],steps);
                    if(c!=MC_SHADING && next<1)next=1;   /* the effect stays chosen: None is chosen above */
                    if(c==MC_SHADING && !next)next=steps>0?1:-1;
                    if(next!=ui->draft.v[c])ui->dirty=1;
                    ui->draft.v[c]=(signed char)next;
                }
            }else if(mono_enabled(&ui->draft,control)){
                int next=mono_step(control,ui->draft.v[control],steps);
                if(next!=ui->draft.v[control])ui->dirty=1;
                ui->draft.v[control]=(signed char)next;
            }
        }
        if(ui->focus)ui->live=1;            /* a tool is over Live View only (no panel) */
        return MA_DRAW;
    }
    case MP_NAME:
        if (key == OMK_KEY_MENU) {
            ui->page = ui->renaming ? MP_MANAGE : MP_EDITOR;
            ui->renaming = 0;
            ui->message = 0;
        } else if (key == OMK_KEY_OK) {
            ui->op = ui->renaming ? MO_RENAME : MO_COPY;
            ui->op_index = ui->cursor;
            return MA_SAVE;
        } else if (key == OMK_KEY_LEFT || key == OMK_KEY_RIGHT) {
            ui->letter = (ui->letter + LOOK_NAME + delta) % LOOK_NAME;
        } else if (mono_dial(key) || key == OMK_KEY_UP || key == OMK_KEY_DOWN) {
            int n = sizeof(letters) - 1, j = 0;
            while (j < n && letters[j] != ui->name[ui->letter])
                j++;
            int d = key == OMK_KEY_UP ? 1 : key == OMK_KEY_DOWN ? -1 : (int)(steps % n);
            ui->name[ui->letter] = letters[((j + d) % n + n) % n];
        }
        return MA_DRAW;
    case MP_MANAGE:
        if (key == OMK_KEY_MENU || key == OMK_KEY_LEFT) {
            ui->page = MP_LIBRARY;
            ui->message = 0;
        } else if (key == OMK_KEY_OK) {
            int rows[MM_COUNT], n = mono_manage_rows(ui, a, rows), c = rows[ui->choice >= 0 && ui->choice < n ? ui->choice : 0];
            ui->message = 0;
            if (c == MM_EDIT) {             /* as Right on the library: a copy in place, a preset (its stand-in) new */
                ui->page = MP_LIBRARY;
                return mono_key(ui, a, writable, OMK_KEY_RIGHT, 0);
            }
            if (c == MM_RESTORE) {          /* the copy goes; the preset is back in its place */
                ui->page = MP_LIBRARY;
                ui->op = MO_DELETE;
                ui->op_index = ui->cursor;
                return MA_SAVE;
            }
            if (c == MM_SLOTS) {
                ui->page = MP_LIBRARY;
                return MA_SLOTS;
            }
            if (c == MM_STAR) {
                ui->page = MP_LIBRARY;
                ui->op = MO_STAR;
                ui->op_index = ui->cursor;
                return MA_SAVE;
            } else if (c == MM_COPY) {
                if(mono_edit(ui,a,writable,ui->cursor)){
                    if(ui->origin){         /* Duplicate: a variant of its own, never a stand-in */
                        mono_new_name(ui,a);
                    }
                    ui->op=MO_COPY;ui->op_index=ui->cursor;ui->page=MP_MANAGE;
                    return MA_SAVE;
                }
            } else if (c == MM_DELETE) {
                ui->choice = 0;
                ui->page = MP_CONFIRM;
            } else {
                const char *name = mono_at(a, ui->cursor)->name;
                int end = 0;
                for (int j = 0; j < LOOK_NAME; j++) {
                    if (!name[j])
                        end = 1;
                    ui->name[j] = end ? ' ' : name[j];
                }
                ui->name[LOOK_NAME] = 0;
                ui->renaming = 1;
                ui->letter = 0;
                ui->page = MP_NAME;
            }
        } else if (key == OMK_KEY_UP || key == OMK_KEY_DOWN || mono_dial(key)) {
            int rows[MM_COUNT], n = mono_manage_rows(ui, a, rows);
            int d = key == OMK_KEY_UP ? -1 : key == OMK_KEY_DOWN ? 1 : (int)(steps % n);
            ui->choice = ((ui->choice + d) % n + n) % n;
            ui->message = 0;
        }
        return MA_DRAW;
    default:                                /* MP_CONFIRM */
        if (key == OMK_KEY_MENU || key == OMK_KEY_LEFT || (key == OMK_KEY_OK && !ui->choice)) {
            ui->page = MP_LIBRARY;
            ui->message = 0;
        } else if (key == OMK_KEY_OK) {
            ui->op = MO_DELETE;
            ui->op_index = ui->cursor;
            return MA_SAVE;
        } else if (key == OMK_KEY_UP || key == OMK_KEY_DOWN || (mono_dial(key) && steps % 2)) {
            ui->choice = !ui->choice;
        }
        return MA_DRAW;
    }
}

static int mono_take_name(struct mono_ui *ui, const struct mono_archive *a, char out[LOOK_NAME + 1], int self)
{
    int length = LOOK_NAME;

    while (length && ui->name[length - 1] == ' ')
        length--;
    if (!length) {
        ui->message = "Choose a name";
        return 0;
    }
    for (int j = 0; j <= LOOK_NAME; j++)
        out[j] = j < length ? ui->name[j] : 0;
    for (int j = 0; j < MONO_PRESETS + (int)a->count; j++)
        if (j != self && j != ui->origin - 1 && mono_same(out, mono_at(a, j)->name)) {
            ui->message = "Name already in use";
            return 0;
        }
    return 1;
}

int mono_prepare(struct mono_ui *ui, const struct mono_archive *a, struct mono_archive *next)
{
    int at = ui->op_index, c = at - MONO_PRESETS;

    *next = *a;
    if (ui->op == MO_STAR) {
        if (at >= 0 && at < MONO_MAX)
            next->fav[at] ^= 1;
    } else if (ui->op == MO_COPY) {
        if (a->count >= MONO_COPIES) {
            ui->message = "Not saved: too many recipes";
            return 0;
        }
        struct mono_look *l = &next->copies[next->count];
        *l = ui->draft;
        if (!mono_take_name(ui, a, l->name, -1) || !mono_valid(l))
            return 0;
        next->count++;
    } else {
        if (c < 0 || c >= (int)a->count) {
            ui->message = "Not a saved copy";
            return 0;
        }
        if (ui->op == MO_REPLACE) {
            for(int i=0;i<MC_COUNT;i++)next->copies[c].v[i]=ui->draft.v[i];
            if(!mono_valid(&next->copies[c])){
                ui->message="Settings out of range";
                return 0;
            }
        } else if (ui->op == MO_RENAME) {
            ui->origin = mono_origin(a, at);   /* a stand-in may keep its preset's name */
            if (!mono_take_name(ui, a, next->copies[c].name, at))
                return 0;
            if (mono_same(next->copies[c].name, a->copies[c].name)) {
                ui->page = MP_LIBRARY;
                ui->renaming = 0;
                ui->message = "Name unchanged";
                return 0;
            }
        } else {
            for (u32 j = (u32)c; j + 1 < a->count; j++)
                next->copies[j] = a->copies[j + 1];
            next->count--;
            for (u32 j = 0; j < sizeof(next->copies[0]); j++)
                ((u8 *)&next->copies[next->count])[j] = 0;
            for (int j = at; j + 1 < MONO_MAX; j++)
                next->fav[j] = a->fav[j + 1];
            next->fav[MONO_MAX - 1] = 0;
        }
    }
    ui->message = "Saving to card";
    return 1;
}

void mono_commit(struct mono_ui *ui, const struct mono_archive *old, const struct mono_archive *next, u8 applied[3],
                 char gone[3][LOOK_NAME + 1])
{
    static const char *const done[] = {"Favourite updated", "Copy saved", "Renamed", "Deleted", "Changes saved",
                                        "Home saved"};
    int at = ui->op_index;

    if (ui->op == MO_DELETE)
        for (int k = 0; k < 3; k++) {
            int i = (int)applied[k] - 1;
            if (i == at) {                  /* its settings stay in the profile: say so by name */
                for (int j = 0; j <= LOOK_NAME; j++)
                    gone[k][j] = mono_at(old, at)->name[j];
                applied[k] = 0;
            } else if (i > at)
                applied[k]--;
        }
    ui->count = MONO_PRESETS + (int)next->count;
    if (ui->op == MO_COPY)
        ui->cursor = ui->count - 1;
    if (ui->cursor >= ui->count)
        ui->cursor = ui->count - 1;
    if (ui->op != MO_STAR && ui->op != MO_HOME) {
        ui->page = MP_LIBRARY;
        ui->renaming = 0;
    }
    ui->message = done[ui->op];
    if (ui->op == MO_DELETE && mono_origin(old, at)) {   /* R5-16: Restore built-in version - the cursor on it */
        ui->cursor = mono_origin(old, at) - 1;
        ui->message = "Built-in version restored";
    }
}
