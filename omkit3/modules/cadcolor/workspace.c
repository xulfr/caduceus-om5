/* Studio's workspace: workspace.h */
#include "workspace.h"
#include "effects.h"
#include "colmap.h"
#include "filmfit.h"

#define R_LOOK(f) ((short)__builtin_offsetof(struct recipe, look.f))
#define R_V(i) ((short)(__builtin_offsetof(struct recipe, v) + (i)))
#define R_X(i) ((short)(__builtin_offsetof(struct recipe, x) + (i)))

static short ws_at(int p)
{
    if (p < WP_HUE)
        return (short)(R_LOOK(sat) + p);
    if (p < WP_LIGHT)
        return (short)R_V(EV_HUE + p - WP_HUE);
    if (p < WP_MIX)
        return (short)R_V(EV_LIGHT + p - WP_LIGHT);
    if (p < WP_TINT)
        return (short)R_V(EV_MIX + p - WP_MIX);
    if (p < WP_BALANCE)
        return (short)R_V(EV_TINTS + p - WP_TINT);
    if (p == WP_BORDER)
        return R_X(RX_BORDER);
    if (p == WP_CSAT)
        return R_X(RX_SAT);
    if (p == WP_PARTS)
        return R_X(RX_PARTS);
    if (p == WP_ISO)                        /* the film's fields stand between it and the rest */
        return R_X(RX_ISO);
    if (p >= WP_RGB)
        return R_X(RX_RGB + p - WP_RGB);
    switch (p) {
    case WP_BALANCE: return R_V(EV_BALANCE);
    case WP_BLACKS: return R_V(EV_BLACKS);
    case WP_WHITES: return R_V(EV_WHITES);
    case WP_SHADOWS: return R_LOOK(shadows);
    case WP_MIDTONES: return R_LOOK(midtones);
    case WP_HIGHLIGHTS: return R_LOOK(highlights);
    case WP_CONTRAST: return R_LOOK(contrast);
    case WP_AB: return R_LOOK(wb_ab);
    case WP_GM: return R_LOOK(wb_gm);
    case WP_SHARP: return R_V(EV_SHARP);
    case WP_WBMODE: return R_X(RX_WB);
    case WP_KELVIN: return R_X(RX_KELVIN);
    case WP_GRAIN: return R_X(RX_GRAIN);
    case WP_GRAIN_COLOUR: return R_X(RX_GRAIN_COLOUR);
    case WP_CLARITY: return R_X(RX_CLARITY);
    case WP_SHADING: return R_X(RX_SHADING);
    case WP_GND: return R_X(RX_GND);
    case WP_GND_LINE: return R_X(RX_GND_LINE);
    case WP_GND_EDGE: return R_X(RX_GND_EDGE);
    case WP_GND_TILT: return R_X(RX_GND_TILT);
    case WP_GRAIN_TYPE: return R_X(RX_GRAIN_TYPE);
    case WP_BASE: return R_X(RX_BASE);
    case WP_BASE2: return R_X(RX_BASE2);
    case WP_BASE_MIX: return R_X(RX_BASE_MIX);
    case WP_ART: return R_X(RX_ART);
    default: return R_X(RX_HALATION + p - WP_HALATION);  /* halation, glow */
    }
}

static int is_tint_colour(int p)
{
    return p >= WP_TINT && p < WP_BALANCE && !((p - WP_TINT) & 1);
}

int ws_grade_pos(const struct recipe *v, int zone)
{
    if (zone >= 3)
        return v->x[RX_GR_HUE] % 36;
    return ((3 * (v->v[EV_TINTS + 2 * zone] % 12) + v->x[RX_GR_FINE + zone]) % 36 + 36) % 36;
}

int ws_grade_deg(int pos)
{
    return ((60 - 10 * pos) % 360 + 360) % 360;
}

/* An effect's strength (0..5) */
static int is_strength(int p)
{
    return (p >= WP_HALATION && p < WP_WBMODE && !((p - WP_HALATION) % 3)) || p == WP_PINHOLE || p == WP_WEDGE;
}

/* A choice, not an amount: its adjustment is the one chosen + 1 (0: the base's), so a change of base keeps it */
static int is_choice(int p)
{
    return p == WP_WBMODE || p == WP_GRAIN_TYPE || p == WP_BASE || p == WP_BASE2 || p == WP_ART ||
           p == WP_ISO || p == WP_PARTS;
}

const char *const ws_effect_names[WE_COUNT] = {"None", "Vignette", "Pin Hole", "White Edge", "Shade top/bottom",
                                               "Shade left/right", "Frame", "Soft Focus", "Blur top/bottom",
                                               "Blur left/right", "Star Light"};

/* RX_ART's values (OMK_ART_*: Soft Focus, Star Light, Blur top/bottom, left/right, Shade top/bottom, left/right, Frame) */
static const signed char art_we[RX_ART_EFFECTS + 1] = {WE_NONE, WE_SOFT, WE_STAR, WE_BLUR_TB, WE_BLUR_LR, WE_SHADE_TB,
                                                       WE_SHADE_LR, WE_FRAME};

int ws_art_we(int rx)
{
    return rx > 0 && rx <= RX_ART_EFFECTS ? art_we[rx] : WE_NONE;
}

int ws_we_art(int e)
{
    for (int i = 1; i <= RX_ART_EFFECTS; i++)
        if (art_we[i] == e)
            return i;
    return 0;
}

int ws_effect(const struct recipe *v)
{
    int e = ws_art_we(v->x[RX_ART]);

    if (e != WE_NONE && (ws_art_on || e < WE_GATED))       /* round 55: Soft Focus, Blur, Star Light only with art_effects */
        return e;
    return v->x[RX_WHITE_EDGE] > 0 ? WE_WEDGE : v->x[RX_PINHOLE] > 0 ? WE_PINHOLE : v->x[RX_SHADING] ? WE_VIGNETTE :
           WE_NONE;
}

const char *ws_effect_note(int e)
{
    if (e <= WE_NONE || e >= WE_COUNT)
        return "One effect at a time";
    if (e < WE_PLANNER)
        return "Live View and stills, with grain";
    return "Stills only, with grain (made from the RAW)";   /* 0.3.0 (omkit3 D65): Soft Focus, Blur, Star Light in the
                                                               phase `raw` */
}

int ws_lo(int p)
{
    if (p == WP_CSAT)
        return RX_SAT_MIN;
    if (p == WP_PARTS)
        return 0;
    if (p == WP_BORDER)
        return -RX_BORDER_MAX;
    if (p == WP_PINHOLE || p == WP_WEDGE || p == WP_ART || p == WP_EFFECT || p == WP_ISO)
        return 0;
    if (p >= WP_GRADE)
        return p < WP_GLUM ? -1 : p == WP_GBLEND ? -RX_GR_BLEND_MAX : p == WP_GHUE || p == WP_GSAT ? 0 : -RX_GR_LUM_MAX;
    if (p >= WP_RGB)
        return -RX_RGB_MAX;
    if (p == WP_GRAIN_TYPE || p >= WP_BASE)
        return 0;
    if (p >= WP_GND && p <= WP_GND_TILT)
        return p == WP_GND ? -RX_GND_MAX : p == WP_GND_LINE ? -RX_GND_LINE_MAX : p == WP_GND_EDGE ? 0 : -RX_GND_TILT_MAX;
    if (p == WP_GRAIN || p == WP_GRAIN_COLOUR)
        return 0;
    if (p == WP_CLARITY || p == WP_SHADING)
        return -RX_CLARITY_MAX;
    if (p >= WP_HALATION)
        return p == WP_KELVIN ? RX_KELVIN_LO : p == WP_WBMODE || is_strength(p) ? 0 : -RX_SHAPE;
    if (p < WP_HUE)
        return -5;
    if (p >= WP_TINT && p < WP_BALANCE)
        return 0;
    return p == WP_BALANCE || p == WP_SHARP ? -5 : p == WP_CONTRAST ? -2 : -7;
}

int ws_hi(int p)
{
    if (p == WP_CSAT)
        return RX_SAT_MAX;
    if (p == WP_PARTS)
        return FILM_P_ALL;
    if (p == WP_BORDER)
        return RX_BORDER_MAX;
    if (p == WP_PINHOLE || p == WP_WEDGE)
        return RX_ART_MAX;
    if (p == WP_ISO)
        return RX_ISO_MAX;
    if (p == WP_ART)
        return RX_ART_EFFECTS;
    if (p == WP_EFFECT)
        return ws_effect_count() - 1;
    if (p >= WP_GRADE)
        return p < WP_GLUM ? 1 : p == WP_GBLEND ? RX_GR_BLEND_MAX : p == WP_GHUE ? 35 : p == WP_GSAT ? 10 : RX_GR_LUM_MAX;
    if (p >= WP_RGB)
        return RX_RGB_MAX;
    if (p == WP_GRAIN_TYPE)
        return RX_GRAIN_TYPES - 1;
    if (p >= WP_BASE)
        return p == WP_BASE_MIX ? RX_BASE_MIX_MAX : RXB_COUNT - 1;
    if (p >= WP_GND && p <= WP_GND_TILT)
        return p == WP_GND ? RX_GND_MAX : p == WP_GND_LINE ? RX_GND_LINE_MAX : p == WP_GND_EDGE ? RX_GND_EDGE_MAX :
               RX_GND_TILT_MAX;
    if (p == WP_GRAIN || p == WP_GRAIN_COLOUR)
        return RX_GRAIN_MAX;
    if (p == WP_CLARITY || p == WP_SHADING)
        return RX_CLARITY_MAX;
    if (p >= WP_HALATION)
        return p == WP_KELVIN ? RX_KELVIN_HI : p == WP_WBMODE ? RXW_COUNT - 1 : is_strength(p) ? RX_FX_MAX : RX_SHAPE;
    if (p < WP_HUE)
        return 5;
    if (p >= WP_TINT && p < WP_BALANCE)
        return (p - WP_TINT) & 1 ? 10 : 11;
    return p == WP_BALANCE ? 5 : p == WP_SHARP ? 2 : p == WP_CONTRAST ? 2 : 7;
}

int ws_get(const struct recipe *r, int p)
{
    if (p == WP_EFFECT)
        return ws_effect(r);
    if (p == WP_SHADING)                    /* round 51 (owner): + darker corners on the panel; the data keeps - darker */
        return -((const signed char *)r)[ws_at(p)];
    return ((const signed char *)r)[ws_at(p)];
}

static void ws_put(struct recipe *r, int p, int v)
{
    ((signed char *)r)[ws_at(p)] = (signed char)(p == WP_SHADING ? -v : v);
}

static int ws_held(int p, int v)
{
    if (is_tint_colour(p))
        return (v % 12 + 12) % 12;
    if (p == WP_GHUE)
        return (v % 36 + 36) % 36;
    return v < ws_lo(p) ? ws_lo(p) : v > ws_hi(p) ? ws_hi(p) : v;
}

/* The base and blend, before the adjustments */
static void ws_start(const struct ws_draft *d, struct recipe *out)
{
    if (d->blend == WS_OFF || recipe_mix(&d->base, &d->b, d->share, out))
        *out = d->base;
}

void ws_value(const struct ws_draft *d, struct recipe *out)
{
    ws_start(d, out);
    for (int p = 0; p < WP_COUNT; p++)
        if (!is_choice(p))
            ws_put(out, p, ws_held(p, ws_get(out, p) + d->adj[p]));
        else if (d->adj[p])                 /* a mode chosen */
            ws_put(out, p, ws_held(p, d->adj[p] - 1));
    for (int i = 0; i < 12; i++) {
        out->look.hue[i] = out->v[EV_HUE + i];
        out->look.light[i] = out->v[EV_LIGHT + i];
    }
    out->look.sharpness = (signed char)(out->v[EV_SHARP] < -2 ? -2 : out->v[EV_SHARP]);
    if (d->curve_own) {
        out->curve = d->curve;
        if (rc_check(&out->curve) || rc_identity(&out->curve))
            for (u32 j = 0; j < sizeof(out->curve); j++)
                ((u8 *)&out->curve)[j] = 0;
    }
    if (d->adj[WP_AB] || d->adj[WP_GM] || out->look.wb_ab || out->look.wb_gm)
        out->look.wb_on = 1;
}

/* The Effects page's choice e: the others' values 0, its own kept when it has one (else a middle strength) */
static void ws_effect_set(struct ws_draft *d, int e)
{
    struct recipe v;

    e = e < 0 ? 0 : e >= ws_effect_count() ? ws_effect_count() - 1 : e;
    ws_value(d, &v);
    ws_set(d, WP_SHADING, e != WE_VIGNETTE ? 0 : v.x[RX_SHADING] ? ws_get(&v, WP_SHADING) : 2);
    ws_set(d, WP_PINHOLE, e != WE_PINHOLE ? 0 : v.x[RX_PINHOLE] > 0 ? v.x[RX_PINHOLE] : 3);
    ws_set(d, WP_WEDGE, e != WE_WEDGE ? 0 : v.x[RX_WHITE_EDGE] > 0 ? v.x[RX_WHITE_EDGE] : 3);
    ws_set(d, WP_ART, ws_we_art(e));
}

void ws_set(struct ws_draft *d, int p, int v)
{
    struct recipe s;
    int a;

    if (p == WP_EFFECT) {
        ws_effect_set(d, v);
        return;
    }
    if (p < 0 || p >= WP_COUNT)
        return;
    ws_start(d, &s);
    v = ws_held(p, v);
    a = is_choice(p) ? v + 1 : v - ws_get(&s, p);
    if (is_tint_colour(p))                  /* the shorter way round */
        a = ((a % 12) + 12) % 12 > 6 ? ((a % 12) + 12) % 12 - 12 : ((a % 12) + 12) % 12;
    if (p == WP_GHUE)
        a = ((a % 36) + 36) % 36 > 18 ? ((a % 36) + 36) % 36 - 36 : ((a % 36) + 36) % 36;
    d->adj[p] = (signed char)a;
    d->dirty = 1;
}

void ws_step(struct ws_draft *d, int p, int steps)
{
    struct recipe v;

    if (p == WP_EFFECT && steps) {          /* along the effects, held at either end */
        ws_value(d, &v);
        ws_effect_set(d, ws_effect(&v) + steps);
        return;
    }
    if (p < 0 || p >= WP_COUNT || !steps)
        return;
    if (steps > 24)
        steps = 24;
    if (steps < -24)
        steps = -24;
    ws_value(d, &v);
    if (is_tint_colour(p)) {                /* the grade: a zone's hue in 10 degree steps - its colour and between */
        /* a step on: 10 degrees more, round the wheel clockwise (the tints' order runs the other way) */
        int z = (p - WP_TINT) / 2, pos = ((ws_grade_pos(&v, z) - steps) % 36 + 36) % 36, col = (pos + 1) / 3;
        ws_set(d, p, col % 12);
        ws_set(d, WP_GFINE + z, pos - 3 * col);
        return;
    }
    if ((p == WP_SHADING || p == WP_PINHOLE || p == WP_WEDGE) && ws_get(&v, p)) {
        /* round 50 (owner: the vignette's strength from -2 to 0 turned the effect to None): a strength never reaches 0
           - the vignette steps over it to the other side, Pin Hole and White Edge hold at 1 (None is the Effect row's) */
        int was = ws_get(&v, p), a = was + steps;

        if (p == WP_SHADING && (a == 0 || (a > 0) != (was > 0)))
            a = a == 0 ? (steps > 0 ? 1 : -1) : a + (steps > 0 ? 1 : -1);
        if (p != WP_SHADING && a < 1)
            a = 1;
        ws_set(d, p, a);
        return;
    }
    ws_set(d, p, ws_get(&v, p) + (p == WP_GHUE ? -steps : steps));   /* the global hue: as a zone's */
}

static int memcmp_u8(const u8 *a, const u8 *b, int n)
{
    for (int i = 0; i < n; i++)
        if (a[i] != b[i])
            return 1;
    return 0;
}

/* The draft's values become r's: only what differs is an adjustment */
static void ws_become(struct ws_draft *d, const struct recipe *r)
{
    struct recipe now;

    ws_value(d, &now);
    for (int p = 0; p < WP_COUNT; p++)
        if (ws_get(&now, p) != ws_get(r, p))
            ws_set(d, p, ws_get(r, p));
    if (now.curve.n != r->curve.n || memcmp_u8(now.curve.pt, r->curve.pt, 2 * r->curve.n)) {
        d->curve = r->curve;
        d->curve_own = 1;
        d->dirty = 1;
    }
}

void ws_shown(const struct ws_draft *d, struct recipe *out)
{
    struct recipe v;

    ws_value(d, &v);
    ff_shown(&v, out);
}

int ws_part(int p)
{
    return p == WP_CSAT ? FILM_P_SAT : p < WP_MIX ? FILM_P_SHIFTS : p < WP_TINT ? FILM_P_COLOUR :
           p == WP_BLACKS || p == WP_WHITES || (p >= WP_RGB && p < WP_GRADE) ? FILM_P_TONE : 0;
}

int ws_part_open(struct ws_draft *d, int parts)
{
    struct recipe v;

    ws_value(d, &v);
    parts = ff_open(&v, parts);
    if (parts)
        ws_become(d, &v);
    return parts;
}

void ws_edit(struct ws_draft *d, int p, int steps)
{
    if (ws_part(p) && steps)
        ws_part_open(d, ws_part(p));
    ws_step(d, p, steps);
}

void ws_part_close(struct ws_draft *d, int parts)
{
    struct recipe s, v;

    ws_start(d, &s);
    ws_value(d, &v);
    parts &= FILM_P_ALL;
    for (int p = 0; p < WP_COUNT; p++)
        if (ws_part(p) & parts)
            ws_set(d, p, ws_get(&s, p));
    ws_set(d, WP_PARTS, (v.x[RX_PARTS] & ~parts) | (s.x[RX_PARTS] & parts));
    if (parts & FILM_P_TONE)
        d->curve_own = 0;
}

int ws_part_take(struct ws_draft *d, const struct recipe *from, int part)
{
    struct recipe v;
    u32 was, id;

    ws_value(d, &v);
    was = film_id_get(v.x + RX_FILM);
    if (!ff_take(&v, from, part))
        return 0;
    id = film_id_get(v.x + RX_FILM);
    if (id != was) {                        /* the film is no adjustment: it is where the draft starts from */
        struct recipe s;

        ws_start(d, &s);
        d->base = s;                        /* what the blend gave, as one recipe */
        d->blend = WS_OFF;
        film_id_put(d->base.x + RX_FILM, id);
    }
    ws_become(d, &v);
    return 1;
}

void ws_reset(struct ws_draft *d, int p)
{
    if (p == WP_EFFECT) {                   /* the effect the recipe opened with */
        ws_reset(d, WP_SHADING);
        ws_reset(d, WP_PINHOLE);
        ws_reset(d, WP_WEDGE);
        ws_reset(d, WP_ART);
        return;
    }
    if (p < 0 || p >= WP_COUNT)
        return;
    if (ws_part(p)) {                       /* of a film's part opened since: what the film does there, not the camera's 0 */
        struct recipe s, v;

        ws_value(d, &v);
        ws_start(d, &s);
        if (film_id_get(s.x + RX_FILM) == film_id_get(v.x + RX_FILM) && (v.x[RX_PARTS] & ~s.x[RX_PARTS] & ws_part(p)) &&
            ff_open(&s, ws_part(p))) {
            ws_set(d, p, ws_get(&s, p));
            return;
        }
    }
    if (is_tint_colour(p))                  /* a zone's hue: between its colour's too */
        ws_reset(d, WP_GFINE + (p - WP_TINT) / 2);
    if (!d->adj[p])
        return;
    d->adj[p] = 0;
    d->dirty = 1;
}

/* Each tool's settings: one or two runs of parameters */
static const signed char span[WT_COUNT][6] = {
    [WT_BASE] = {WP_BASE, WP_BASE_MIX, 0, -1, 0, -1}, [WT_COLOUR] = {WP_SAT, WP_LIGHT + 11, 0, -1, 0, -1},
    [WT_SPLIT] = {WP_TINT, WP_BALANCE, WP_GRADE, WP_GRADE + RX_GRADE_N - 1, 0, -1}, [WT_WB] = {WP_AB, WP_GM, WP_WBMODE, WP_KELVIN, 0, -1},
    [WT_TONE] = {WP_BLACKS, WP_CONTRAST, WP_RGB, WP_GRADE - 1, 0, -1}, [WT_MIX] = {WP_MIX, WP_MIX + 5, WP_CSAT, WP_CSAT, 0, -1},
    [WT_DETAIL] = {WP_SHARP, WP_GLOW + 2, WP_GRAIN, WP_CLARITY, WP_GRAIN_TYPE, WP_GRAIN_TYPE},
    [WT_FX] = {WP_SHADING, WP_SHADING, WP_PINHOLE, WP_BORDER, 0, -1},
    [WT_ISO] = {WP_ISO, WP_ISO, 0, -1, 0, -1}};

int ws_same(int t, const struct recipe *a, const struct recipe *b)
{
    for (int r = 0; r < 6; r += 2)
        for (int p = span[t][r]; p <= span[t][r + 1]; p++)
            if (ws_get(a, p) != ws_get(b, p))
                return 0;
    return t != WT_TONE || (a->curve.n == b->curve.n && !memcmp_u8(a->curve.pt, b->curve.pt, 2 * a->curve.n));
}

int ws_paste(struct ws_draft *d, int t, const struct recipe *src)
{
    struct recipe now;
    int n = 0;

    if (t < 0 || t >= WT_COUNT)
        return 0;
    ws_value(d, &now);
    for (int r = 0; r < 6; r += 2)
        for (int p = span[t][r]; p <= span[t][r + 1]; p++)
            if (ws_get(&now, p) != ws_get(src, p)) {
                ws_set(d, p, ws_get(src, p));
                n++;
            }
    if (t == WT_TONE && (now.curve.n != src->curve.n || memcmp_u8(now.curve.pt, src->curve.pt, 2 * src->curve.n))) {
        d->curve = src->curve;              /* the curve too: one setting */
        d->curve_own = 1;
        d->dirty = 1;
        n++;
    }
    return n;
}

const char *const ws_tool_names[WT_COUNT] = {[WT_BASE] = "Base", [WT_WB] = "White balance", [WT_TONE] = "Tone curve",
                                             [WT_COLOUR] = "HSL", [WT_MIX] = "Channel mix", [WT_SPLIT] = "Colour grade",
                                             [WT_DETAIL] = "Detail", [WT_FX] = "Effects", [WT_ISO] = "ISO"};
/* R5-13 (idea 11, owner 2026-12-11): each tool's views, INFO the next; the first is the tool's sliders (Tone: its
 * curve). Channel mix has one view (the mock-up's); Detail's 1:1 crop is not possible over Live View (the picture is the
 * camera's, not ours to scale) */
const char *const ws_view_names[WT_COUNT][WS_VIEWS] = {[WT_BASE] = {"", "", ""}, [WT_COLOUR] = {"One", "All", "Wheel"},
    [WT_SPLIT] = {"Sliders", "Wheel", ""}, [WT_WB] = {"Sliders", "Grid", ""}, [WT_TONE] = {"Curve", "Sliders", ""},
    [WT_MIX] = {"", "", ""}, [WT_DETAIL] = {"", "", ""}, [WT_FX] = {"", "", ""}, [WT_ISO] = {"", "", ""}};
int ws_views(int t)
{
    int n = 0;
    while (t >= 0 && t < WT_COUNT && n < WS_VIEWS && ws_view_names[t][n][0])
        n++;
    return n ? n : 1;
}
const char *const ws_sectors[12] = {"Yellow", "Orange", "Red-orange", "Red", "Magenta", "Purple", "Blue",
                                    "Blue-cyan", "Cyan", "Teal", "Green", "Yellow-green"};

static void ws_def(struct ws_ctl *c, const char *label, int kind, int front, int rear, const char *note)
{
    c->label = label;
    c->kind = (signed char)kind;
    c->front = (signed char)front;
    c->rear = (signed char)rear;
    c->note = note;
}

int ws_base_on, ws_effects_on;
/* Round 49 (owner: a Star Light still never finished writing, battery pull): the planner's ART effects (Soft Focus,
 * Star Light, Blur) only with [CADCOLOR] art_effects = on; round 53: Shade and Frame (the core's masks) always */
int ws_art_on;

int ws_effect_count(void)
{
    return ws_art_on ? WE_COUNT : WE_GATED;
}
int ws_channel, ws_zone;

int ws_controls(int t, int sector, struct ws_ctl out[WS_CTLS])
{
    static const char *const bands[3] = {"Shadows", "Midtones", "Highlights"};
    static const char *const channels[3] = {"Red", "Green", "Blue"};
    int n = 0;

    sector = (sector % 12 + 12) % 12;
    switch (t) {
    case WT_BASE:
        ws_def(&out[n++], "Start from", CK_START, -1, -1, 0);
        ws_def(&out[n++], "Blend with", CK_BLEND, -1, -1, 0);
        ws_def(&out[n++], "Amount", CK_AMOUNT, -1, -1, "Choose a recipe to blend with first");
        /* R5-25 (owner round 22): the camera's picture mode under the recipe, and a second one mixed in */
        if (!ws_base_on)
            break;
        ws_def(&out[n++], "Camera base", CK_NUM, WP_BASE, -1, "The camera's own tone and saturation under the recipe");
        ws_def(&out[n++], "Mix in", CK_PAIR, WP_BASE2, WP_BASE_MIX, "A second camera base, and how much of it");
        break;
    case WT_COLOUR:
        ws_def(&out[n++], "Hue", CK_NUM, WP_HUE + sector, -1, 0);
        ws_def(&out[n++], "Saturation", CK_NUM, WP_SAT + sector, -1, 0);
        ws_def(&out[n++], "Lightness", CK_NUM, WP_LIGHT + sector, -1, 0);
        break;
    case WT_SPLIT:
        /* the Colour grade (owner 2026-12-14, RapidRaw's): the zone's Hue, Saturation, Luminance; the three zones
           then Blending and Balance */
        (void)bands;
        if (ws_zone >= 3) {
            ws_def(&out[n++], "Hue", CK_NUM, WP_GHUE, -1, 0);
            ws_def(&out[n++], "Saturation", CK_NUM, WP_GSAT, -1, 0);
            ws_def(&out[n++], "Luminance", CK_NUM, WP_GGLUM, -1, 0);
            break;
        }
        {
            int z = ws_zone < 0 ? 0 : ws_zone;
            ws_def(&out[n++], "Hue", CK_NUM, WP_TINT + 2 * z, -1, 0);
            ws_def(&out[n++], "Saturation", CK_NUM, WP_TINT + 2 * z + 1, -1, 0);
            ws_def(&out[n++], "Luminance", CK_NUM, WP_GLUM + z, -1, 0);
        }
        ws_def(&out[n++], "Blending", CK_NUM, WP_GBLEND, -1, 0);
        ws_def(&out[n++], "Balance", CK_NUM, WP_BALANCE, -1, 0);
        break;
    case WT_WB:                             /* the mode, Kelvin's temperature, then the shift as fine tune */
        ws_def(&out[n++], "Mode", CK_NUM, WP_WBMODE, -1, 0);
        ws_def(&out[n++], "Kelvin", CK_KELVIN, WP_KELVIN, -1, "Choose Kelvin as the mode first");
        ws_def(&out[n++], "Fine tune", CK_PAIR, WP_AB, WP_GM, 0);
        break;
    case WT_TONE:
        if (ws_channel > 0 && ws_channel < WS_CHANNELS) {   /* R, G or B: its own five points, no Contrast */
            static const char *const pts[5] = {"Black point", "Shadows", "Midtones", "Highlights", "White point"};
            for (int k = 0; k < 5; k++)
                ws_def(&out[n++], pts[k], CK_NUM, WP_RGB + 5 * (ws_channel - 1) + k, -1, 0);
            break;
        }
        ws_def(&out[n++], "Black point", CK_NUM, WP_BLACKS, -1, 0);
        ws_def(&out[n++], "Shadows", CK_NUM, WP_SHADOWS, -1, 0);
        ws_def(&out[n++], "Midtones", CK_NUM, WP_MIDTONES, -1, 0);
        ws_def(&out[n++], "Highlights", CK_NUM, WP_HIGHLIGHTS, -1, 0);
        ws_def(&out[n++], "White point", CK_NUM, WP_WHITES, -1, 0);
        ws_def(&out[n++], "Contrast", CK_NUM, WP_CONTRAST, -1, 0);
        /* R5-39 (owner, 2026-12-14: "I couldn't understand what the 'points' were for"): no Points row - a film's own
           curve stays under the sliders */
        break;
    case WT_MIX:
        for (int c = 0; c < 3; c++)
            ws_def(&out[n++], channels[c], CK_PAIR, WP_MIX + 2 * c, WP_MIX + 2 * c + 1, 0);
        break;
    case WT_DETAIL:
        ws_def(&out[n++], "Sharpness", CK_NUM, WP_SHARP, -1, 0);
        for(int i=0;i<FX_COUNT;i++){
            static const char *const shape[FX_COUNT]={"Halation shape","Glow shape"};   /* radius, threshold */
            const struct effect_capability *effect=&studio_effects[i];
            int p=effect->colour_param;
            if(p==WP_SHADING||p==WP_GND||p==WP_PINHOLE||p==WP_WEDGE)continue;   /* R5-42: on Effects (live) */
            if(p!=WP_GRAIN && !ws_effects_on)continue;   /* round 28: grain only */
            if(p<0){ws_def(&out[n++],effect->name,CK_OFF,-1,-1,effect->unavailable);continue;}
            if(p==WP_GRAIN){            /* film grain's strength (round 22, owner: film grain on colour profiles, not
                                           colour noise - no colour control); then the tile (round 21: OMKit's types) */
                /* round 30 (owner: "grain type hidden until grain is on is odd"): one control, its two bars -
                   the strength, then the tile, always there (faded while the grain is off) */
                ws_def(&out[n++],effect->name,CK_PAIR,WP_GRAIN,WP_GRAIN_TYPE,effect->colour_note);
                continue;
            }
            if(p==WP_CLARITY){ws_def(&out[n++],effect->name,CK_NUM,p,-1,effect->colour_note);continue;}
            ws_def(&out[n++],effect->name,CK_NUM,p,-1,effect->colour_note);
            ws_def(&out[n++],shape[i],CK_PAIR,p+1,p+2,"Front: radius, rear: threshold, steps over OMKIT.INI's");
        }
        break;
    case WT_FX:                         /* R5-42 (owner 2026-12-14: one effect at a time, all the ART filters' in Live
                                           View): the effect, then its strength (the vignette, Pin Hole and White Edge
                                           only; ws_ctl_hidden). The graduated ND not here (not wanted); a recipe's is
                                           kept and applied */
        ws_def(&out[n++], "Effect", CK_NUM, WP_EFFECT, -1, 0);
        ws_def(&out[n++], "Strength", CK_NUM, WP_SHADING, -1, studio_effects[FX_VIGNETTE].colour_note);
        ws_def(&out[n++], "Strength", CK_NUM, WP_PINHOLE, -1, studio_effects[FX_PINHOLE].colour_note);
        ws_def(&out[n++], "Strength", CK_NUM, WP_WEDGE, -1, studio_effects[FX_WEDGE].colour_note);
        break;
    case WT_ISO:
        ws_def(&out[n++], "ISO", CK_NUM, WP_ISO, -1, 0);
        break;
    }
    return n;
}

static const char *ws_num(int v, char buf[16])
{
    int n = 0, a = v < 0 ? -v : v;
    if (v)
        buf[n++] = v < 0 ? '-' : '+';
    if (a >= 100)
        buf[n++] = (char)('0' + a / 100 % 10);
    if (a >= 10)
        buf[n++] = (char)('0' + a / 10 % 10);
    buf[n++] = (char)('0' + a % 10);
    buf[n] = 0;
    return buf;
}

int ws_ctl_hidden(const struct ws_ctl *c, int i, const struct recipe *v)
{
    if (i >= 1 && c[0].front == WP_EFFECT) {    /* Effects: the strength of the effect in force only */
        int e = ws_effect(v);
        return !((c[i].front == WP_SHADING && e == WE_VIGNETTE) || (c[i].front == WP_PINHOLE && e == WE_PINHOLE) ||
                 (c[i].front == WP_WEDGE && e == WE_WEDGE));
    }
    if (i < 1 || c[i].kind != CK_PAIR || c[i - 1].front < 0)
        return 0;
    if (!((c[i - 1].front == WP_HALATION || c[i - 1].front == WP_GLOW) && c[i].front == c[i - 1].front + 1) &&
        !(c[i - 1].front == WP_GND && c[i].front == WP_GND_EDGE))
        return 0;
    return !ws_get(v, c[i - 1].front);
}

int ws_ctl_on(const struct ws_ctl *c, const struct recipe *v)
{
    return c->kind == CK_OFF ? 0 : c->kind == CK_KELVIN ? v->x[RX_WB] == RXW_KELVIN : 1;
}

static void ws_cat(char *b, int *n, const char *s);

const char *ws_text(const struct recipe *v, int p, char buf[16])
{
    int x = ws_get(v, p);
    if (p == WP_WBMODE)
        return rx_wb_names[x >= 0 && x < RXW_COUNT ? x : 0];
    if (p == WP_KELVIN) {               /* "5400 K" */
        int k = rx_kelvin(x), n = 0;
        char t[8];
        do t[n++] = (char)('0' + k % 10); while ((k /= 10) && n < 6);
        for (int i = 0; i < n; i++)
            buf[i] = t[n - 1 - i];
        buf[n] = ' ';
        buf[n + 1] = 'K';
        buf[n + 2] = 0;
        return buf;
    }
    if (p == WP_GRAIN_TYPE)
        return rx_grain_names[x >= 0 && x < RX_GRAIN_TYPES ? x : 0];
    if (p == WP_EFFECT)
        return ws_effect_names[x >= 0 && x < WE_COUNT ? x : 0];
    if (p == WP_ISO)
        return rx_iso_name(x);
    if (p == WP_ART)
        return ws_effect_names[ws_art_we(x)];
    if (p == WP_BASE || p == WP_BASE2)
        return rx_base_names[x >= 0 && x < RXB_COUNT ? x : 0];
    if (p == WP_BASE_MIX) {                 /* "40 %", Off */
        int n = 0;
        if (x <= 0)
            return "Off";
        if (x >= 10)
            buf[n++] = '1';
        buf[n++] = (char)('0' + x % 10);
        buf[n++] = '0';
        buf[n] = 0;
        ws_cat(buf, &n, " %");
        return buf;
    }
    if (p == WP_GRAIN || p == WP_GRAIN_COLOUR) {   /* Off, Low, Med, High; the colour: None.. */
        static const char *const level[RX_GRAIN_MAX + 1] = {"Off", "Low", "Med", "High"};
        return x > 0 && x <= RX_GRAIN_MAX ? level[x] : p == WP_GRAIN ? "Off" : "None";
    }
    if (p == WP_BORDER)
        return ws_border_text(x, buf);
    if (p == WP_CSAT) {                     /* "+15 %", "0" */
        char t[16];
        int n = 0;
        buf[0] = 0;
        ws_cat(buf, &n, ws_num(5 * x, t));
        if (x)
            ws_cat(buf, &n, " %");
        return buf;
    }
    if (p == WP_GND) {                      /* "Top 2", "Bottom 1": the side darkened and its stops */
        int n = 0, a = x < 0 ? -x : x;
        if (!x)
            return "Off";
        ws_cat(buf, &n, x > 0 ? "Top " : "Bottom ");
        buf[n++] = (char)('0' + a);
        buf[n] = 0;
        return buf;
    }
    if (p == WP_GND_EDGE) {
        static const char *const edge[RX_GND_EDGE_MAX + 1] = {"Soft", "Medium", "Hard"};
        return edge[x >= 0 && x <= RX_GND_EDGE_MAX ? x : 0];
    }
    if (p == WP_GND_LINE || p == WP_GND_TILT) {    /* "+15 %", "-20 deg" */
        char t[16];
        int n = 0;
        buf[0] = 0;
        ws_cat(buf, &n, ws_num(p == WP_GND_LINE ? 5 * x : 10 * x, t));
        ws_cat(buf, &n, p == WP_GND_LINE ? " %" : " deg");
        return buf;
    }
    if (is_strength(p))                     /* 1..5, no sign */
        return x ? ws_num(x, buf) + 1 : "Off";
    if (p >= WP_TINT && p < WP_BALANCE) {
        int b = (p - WP_TINT) / 2, s = ws_get(v, WP_TINT + 2 * b + 1);
        if (!s)
            return (p - WP_TINT) & 1 ? "-" : "Off";
        if (is_tint_colour(p))
            return ws_sectors[x % 12];
        buf[0] = (char)(x >= 10 ? '1' : '0' + x);
        buf[1] = x >= 10 ? '0' : 0;
        buf[2] = 0;
        return buf;
    }
    return ws_num(x, buf);
}

static void ws_cat(char *b, int *n, const char *s)
{
    while (*s && *n < 15)
        b[(*n)++] = *s++;
    b[*n] = 0;
}

const char *ws_summary(int t, const struct recipe *v, char buf[16])
{
    int n = 0, k = 0;
    char t2[16];
    buf[0] = 0;
    switch (t) {
    case WT_COLOUR:
        for (int i = 0; i < 12; i++)
            k += v->look.sat[i] || v->v[EV_HUE + i] || v->v[EV_LIGHT + i];
        if (!k)
            return "Off";
        ws_cat(buf, &n, ws_num(k, t2) + (k > 0));
        ws_cat(buf, &n, k > 1 ? " hues" : " hue");
        return buf;
    case WT_SPLIT:
        for (int b = 0; b < 3; b++)
            k += v->v[EV_TINTS + 2 * b + 1] != 0 || v->x[RX_GR_LUM + b] != 0;
        k += v->x[RX_GR_SAT] != 0 || v->x[RX_GR_GLUM] != 0;
        if (!k)
            return "Off";
        ws_cat(buf, &n, ws_num(k, t2) + 1);
        ws_cat(buf, &n, k > 1 ? " zones" : " zone");
        return buf;
    case WT_WB:
        if (v->x[RX_WB] == RXW_KELVIN)
            ws_cat(buf, &n, ws_text(v, WP_KELVIN, t2));
        else if (v->x[RX_WB])
            ws_cat(buf, &n, rx_wb_names[v->x[RX_WB] % RXW_COUNT]);
        if (!v->look.wb_ab && !v->look.wb_gm)
            return n ? buf : "Off";
        if (n)
            return buf;                     /* a mode: the shift is in the tool */
        ws_cat(buf, &n, "A");
        ws_cat(buf, &n, ws_num(v->look.wb_ab, t2));
        ws_cat(buf, &n, " G");
        ws_cat(buf, &n, ws_num(v->look.wb_gm, t2));
        return buf;
    case WT_TONE: {
        int b = v->v[EV_BLACKS], w = v->v[EV_WHITES], s = v->look.shadows, m = v->look.midtones,
            h = v->look.highlights, c = v->look.contrast;
        int rgb = 0;
        for (int i = 0; i < RX_RGB_N; i++)
            rgb |= v->x[RX_RGB + i];
        if (!b && !w && !s && !m && !h && !c)
            return rgb ? "RGB" : "Straight";
        if (c > 0 || (s < 0 && h > 0))
            return "S-curve";
        if (c < 0 || (s > 0 && h < 0))
            return "Soft";
        return b > 0 ? "Faded" : "Custom";
    }
    case WT_MIX:
        for (int i = 0; i < COL_MIX; i++)
            k |= v->v[EV_MIX + i];
        return k ? "On" : "Off";
    case WT_DETAIL:
        k = (v->x[RX_HALATION] > 0) + (v->x[RX_GLOW] > 0) + (v->x[RX_GRAIN] > 0) + (v->x[RX_CLARITY] != 0);
        if (!v->v[EV_SHARP])
            return k >= 2 ? "Effects" : v->x[RX_HALATION] ? "Halation" : v->x[RX_GLOW] ? "Glow" : v->x[RX_GRAIN] ?
                   "Grain" : k ? "Clarity" : "Standard";
        ws_cat(buf, &n, "Sharp ");
        ws_cat(buf, &n, ws_num(v->v[EV_SHARP], t2));
        if (k)
            ws_cat(buf, &n, " +fx");
        return buf;
    case WT_FX:                             /* the effect in force (the core's when a recipe has several) */
        return v->x[RX_BORDER] && !ws_effect(v) ? "Border" : ws_effect_names[ws_effect(v)];
    case WT_ISO:
        return rx_iso_name(v->x[RX_ISO]);
    }
    return buf;
}
