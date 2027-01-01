/* Studio's workspace (workspace.h; MIGRATION.md step 5): every control's range is exactly what a saved recipe may hold
 * (recipe_check), values are held there, tint colours wrap the shorter way, the adjustments survive a change of base or
 * blend, a blend at 0 % and 100 % gives exactly A and B plus the adjustments, and a reset drops one control only */
#include <stdio.h>
#include <string.h>
#include "../recipemix.c"
#include "../colmap.c"
#include "../looks.c"
#include "../film.c"
#include "../filmfit.c"
#include "../workspace.c"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static void fill(struct recipe *r, int seed)
{
    memset(r, 0, sizeof(*r));
    for (int i = 0; i < 12; i++) {
        r->look.sat[i] = (signed char)((seed + i) % 11 - 5);
        r->v[EV_HUE + i] = r->look.hue[i] = (signed char)((seed * 3 + i) % 15 - 7);
        r->v[EV_LIGHT + i] = r->look.light[i] = (signed char)((seed * 5 + 2 * i) % 15 - 7);
    }
    for (int i = 0; i < COL_MIX; i++)
        r->v[EV_MIX + i] = (signed char)((seed * 7 + i) % 15 - 7);
    for (int i = 0; i < 3; i++) {
        r->v[EV_TINTS + 2 * i] = (signed char)((seed + 5 * i) % 12);
        r->v[EV_TINTS + 2 * i + 1] = (signed char)((seed + i) % 11);
    }
    r->v[EV_BALANCE] = (signed char)(seed % 11 - 5);
    r->v[EV_BLACKS] = (signed char)(seed % 15 - 7);
    r->v[EV_WHITES] = (signed char)(7 - seed % 15);
    r->v[EV_SHARP] = (signed char)(seed % 8 - 5);
    r->look.sharpness = (signed char)(r->v[EV_SHARP] < -2 ? -2 : r->v[EV_SHARP]);
    r->look.contrast = (signed char)(seed % 5 - 2);
    r->look.shadows = (signed char)(seed % 15 - 7);
    r->look.midtones = (signed char)(3 - seed % 7);
    r->look.highlights = (signed char)(seed % 9 - 4);
    r->look.wb_ab = (signed char)(seed % 15 - 7);
    r->look.wb_gm = (signed char)(2 - seed % 5);
    r->look.wb_on = 1;
}

static void open_on(struct ws_draft *d, const struct recipe *base)
{
    memset(d, 0, sizeof(*d));
    d->src = -1;
    d->base_src = WS_NEUTRAL;
    d->base = *base;
    d->blend = -1;
}

static int is_colour(int p) { return p >= WP_TINT && p < WP_BALANCE && !((p - WP_TINT) & 1); }

/* Every parameter some control reaches, from the tool table itself */
static int reached[WP_COUNT];
static void tools(void)
{
    struct ws_ctl c[WS_CTLS];
    for (int ch = 0; ch < WS_CHANNELS; ch++)   /* the Tone curve's channels: R G B their own points; the grade's zones */
    for (int t = 0; t < WT_COUNT; t++)
        for (int s = 0; s < 12; s++) {
            ws_channel = ch;
            ws_zone = ch;
            int n = ws_controls(t, s, c);
            CHECK(n > 0 && n <= WS_CTLS);
            for (int i = 0; i < n; i++) {
                CHECK(c[i].label && c[i].label[0]);
                if (c[i].kind == CK_NUM || c[i].kind == CK_PAIR || c[i].kind == CK_KELVIN) {
                    CHECK(c[i].front >= 0 && (c[i].front < WP_COUNT || c[i].front == WP_EFFECT));
                    reached[c[i].front == WP_EFFECT ? WP_ART : c[i].front] = 1;   /* the effect: the ART effect's */
                }
                if (c[i].kind == CK_PAIR) {
                    CHECK(c[i].rear == c[i].front + 1 || (c[i].front == WP_GRAIN && c[i].rear == WP_GRAIN_TYPE));
                    reached[c[i].rear] = 1;
                } else
                    CHECK(c[i].rear == -1);
                if (c[i].kind == CK_OFF)
                    CHECK(c[i].note && c[i].note[0] && c[i].front == -1);   /* shown, never writes */
            }
        }
    for (int p = 0; p < WP_COUNT; p++)
        CHECK(reached[p] || p == WP_GRAIN_COLOUR || (p >= WP_GFINE && p < WP_GFINE + 3) ||
              (p >= WP_GND && p <= WP_GND_TILT) || p == WP_BORDER || p >= WP_CSAT);   /* the border: the strip's only (D223); a zone's fine hue:
                                                        its Hue's steps (ws_step) */   /* every setting a recipe holds has a control, but the grain's
                                                        colour (round 22: film grain only; kept in the format) */
    ws_channel = 2;
    CHECK(ws_controls(WT_TONE, 0, c) == 5 && c[0].front == WP_RGB + 5 && c[4].front == WP_RGB + 9);   /* G: no Contrast */
    ws_channel = 0;
    ws_zone = 3;
    CHECK(ws_controls(WT_SPLIT, 0, c) == 3 && c[0].front == WP_GHUE);   /* global: no Blending or Balance */
    ws_zone = 1;
    CHECK(ws_controls(WT_SPLIT, 0, c) == 5 && c[0].front == WP_TINT + 2 && c[2].front == WP_GLUM + 1);
    {   /* a zone's hue in 10 degree steps: its colour and between; reset both */
        struct ws_draft d;
        struct recipe v;
        memset(&d, 0, sizeof(d));
        d.blend = WS_OFF;
        d.base.v[EV_TINTS + 2] = 3;         /* midtones Red, position 9 */
        ws_value(&d, &v);
        CHECK(ws_grade_pos(&v, 1) == 9 && ws_grade_deg(9) == 330 && ws_grade_deg(6) == 0);   /* the tints' Red 330, Red-orange 0 */
        ws_step(&d, WP_TINT + 2, -1);       /* back 10 degrees: on in the tints' order */
        ws_value(&d, &v);
        CHECK(v.v[EV_TINTS + 2] == 3 && v.x[RX_GR_FINE + 1] == 1 && ws_grade_pos(&v, 1) == 10 && ws_grade_deg(10) == 320);
        ws_step(&d, WP_TINT + 2, -1);
        ws_value(&d, &v);
        CHECK(v.v[EV_TINTS + 2] == 4 && v.x[RX_GR_FINE + 1] == -1 && ws_grade_pos(&v, 1) == 11);
        ws_step(&d, WP_TINT + 2, 12);
        ws_value(&d, &v);
        CHECK(ws_grade_pos(&v, 1) == 35 && v.v[EV_TINTS + 2] == 0 && v.x[RX_GR_FINE + 1] == -1);   /* round */
        ws_reset(&d, WP_TINT + 2);
        ws_value(&d, &v);
        CHECK(v.v[EV_TINTS + 2] == 3 && !v.x[RX_GR_FINE + 1]);
        ws_step(&d, WP_GHUE, 1);            /* 10 degrees more: position back one */
        ws_value(&d, &v);
        CHECK(v.x[RX_GR_HUE] == 35);
    }
    CHECK(ws_controls(WT_TONE, 0, c) == 6 && c[5].front == WP_CONTRAST);
    CHECK(ws_controls(WT_COLOUR, 13, c) == 3 && c[0].front == WP_HUE + 1);   /* the sector wraps */
}

/* A control's range is the recipe's: its ends pass recipe_check and one past them fails */
static void ranges(void)
{
    struct recipe zero, r;
    memset(&zero, 0, sizeof(zero));
    for (int p = 0; p < WP_COUNT; p++) {
        int lo = ws_lo(p), hi = ws_hi(p);
        CHECK(lo <= 0 && hi > 0);
        r = zero;
        ws_put(&r, p, lo);
        CHECK(!recipe_check(&r));
        ws_put(&r, p, hi);
        CHECK(!recipe_check(&r));
        if (p == WP_SHARP)                  /* the look's Sharpness copy is -2..2: ws_value holds it, not the control */
            continue;
        ws_put(&r, p, lo - 1);
        CHECK(recipe_check(&r));
        ws_put(&r, p, hi + 1);
        CHECK(recipe_check(&r));
    }
}

/* Setting, stepping and holding: every value of every control, over three bases */
static void values(void)
{
    struct ws_draft d;
    struct recipe base, v;
    for (int seed = 0; seed < 3; seed++) {
        fill(&base, seed * 4 + 1);
        CHECK(!recipe_check(&base));
        for (int p = 0; p < WP_COUNT; p++) {
            int lo = ws_lo(p), hi = ws_hi(p);
            for (int x = lo - 3; x <= hi + 3; x++) {
                open_on(&d, &base);
                ws_set(&d, p, x);
                ws_value(&d, &v);
                int want = is_colour(p) ? (x % 12 + 12) % 12 : p == WP_GHUE ? (x % 36 + 36) % 36 : x < lo ? lo : x > hi ? hi : x;
                CHECK(ws_get(&v, p) == want && d.dirty && !recipe_check(&v));
                for (int q = 0; q < WP_COUNT; q++)
                    if (q != p)
                        CHECK(ws_get(&v, q) == ws_get(&base, q) || (p == WP_SHARP && q == WP_SHARP));
                if (is_colour(p))
                    CHECK(d.adj[p] >= -5 && d.adj[p] <= 6);
                if (p == WP_GHUE)
                    CHECK(d.adj[p] >= -17 && d.adj[p] <= 18);   /* the shorter way round */
            }
            /* a dial's steps from either end stop there (a colour wraps) */
            open_on(&d, &base);
            ws_step(&d, p, 100);
            ws_value(&d, &v);
            if (is_colour(p)) {             /* a zone's hue: 24 steps of 10 degrees */
                struct recipe b0;
                open_on(&d, &base);
                ws_value(&d, &b0);
                ws_step(&d, p, 100);
                ws_value(&d, &v);
                CHECK(ws_grade_pos(&v, (p - WP_TINT) / 2) == (ws_grade_pos(&b0, (p - WP_TINT) / 2) + 36 - 24) % 36);
            } else
                CHECK(ws_get(&v, p) == (p == WP_GHUE ? (ws_get(&base, p) + 36 - 24) % 36 : hi));
            for (int k = 0; k < 3; k++)     /* a dial turn moves at most 24 steps: Kelvin has 55 */
                ws_step(&d, p, -100);
            ws_value(&d, &v);
            CHECK(is_colour(p) || p == WP_GHUE || ws_get(&v, p) == (p == WP_PINHOLE || p == WP_WEDGE ? 1 : lo));   /* round 50: a strength holds at 1 */
        }
        /* the look mirrors the values */
        open_on(&d, &base);
        ws_set(&d, WP_HUE + 3, 6);
        ws_set(&d, WP_LIGHT + 5, -6);
        ws_set(&d, WP_SHARP, -5);
        ws_value(&d, &v);
        CHECK(v.look.hue[3] == 6 && v.look.light[5] == -6 && v.look.sharpness == -2 && v.v[EV_SHARP] == -5);
    }
    /* WB: a neutral base with a shift switches the look's WB on */
    memset(&base, 0, sizeof(base));
    open_on(&d, &base);
    ws_value(&d, &v);
    CHECK(!v.look.wb_on);
    ws_set(&d, WP_GM, 2);
    ws_value(&d, &v);
    CHECK(v.look.wb_on && v.look.wb_gm == 2);
}

/* A change of base or blend keeps the adjustments; the endpoints of a blend are exactly A and B (plus them) */
static void bases(void)
{
    struct ws_draft d;
    struct recipe a, b, v, mid;
    fill(&a, 2);
    fill(&b, 9);
    a.look.wb_on = b.look.wb_on = 1;
    open_on(&d, &a);
    ws_set(&d, WP_SAT + 4, ws_get(&a, WP_SAT + 4) - 1);
    ws_set(&d, WP_CONTRAST, ws_get(&a, WP_CONTRAST) + 1);
    ws_set(&d, WP_TINT + 2, ws_get(&a, WP_TINT + 2) + 3);
    signed char adj[WP_COUNT];
    memcpy(adj, d.adj, sizeof(adj));
    d.base = b;                             /* Start from changes */
    ws_value(&d, &v);
    CHECK(!memcmp(adj, d.adj, sizeof(adj)));
    for (int p = 0; p < WP_COUNT; p++) {
        int x = ws_get(&b, p) + adj[p], want = is_colour(p) ? (x % 12 + 12) % 12 :
                                                x < ws_lo(p) ? ws_lo(p) : x > ws_hi(p) ? ws_hi(p) : x;
        CHECK(ws_get(&v, p) == want);
    }
    /* Blend with B at 0 %, 100 % and 40 % */
    d.base = a;
    d.b = b;
    d.blend = 3;
    for (int share = 0; share <= 100; share += 100) {
        struct recipe end = share ? b : a;
        d.share = share;
        ws_value(&d, &v);
        for (int p = 0; p < WP_COUNT; p++) {
            int x = ws_get(&end, p) + adj[p], want = is_colour(p) ? (x % 12 + 12) % 12 :
                                                    x < ws_lo(p) ? ws_lo(p) : x > ws_hi(p) ? ws_hi(p) : x;
            CHECK(ws_get(&v, p) == want);
        }
    }
    d.share = 40;
    memset(d.adj, 0, sizeof(d.adj));
    CHECK(!recipe_mix(&a, &b, 40, &mid));
    ws_value(&d, &v);
    CHECK(!memcmp(v.v, mid.v, EV_COUNT) && !memcmp(v.look.sat, mid.look.sat, 12) && v.look.contrast == mid.look.contrast);
    /* A refused blend (out of range B) falls back to the base */
    d.b.v[EV_BALANCE] = 9;
    ws_value(&d, &v);
    CHECK(!memcmp(v.v, a.v, EV_COUNT));
}

/* INFO: one control's adjustment only */
static void resets(void)
{
    struct ws_draft d;
    struct recipe base, v;
    fill(&base, 5);
    open_on(&d, &base);
    for (int p = 0; p < WP_COUNT; p++)
        ws_step(&d, p, p % 2 ? 1 : -1);
    d.dirty = 0;
    ws_reset(&d, WP_TINT + 1);
    CHECK(!d.adj[WP_TINT + 1] && d.dirty);
    int others = 0;
    for (int p = 0; p < WP_COUNT; p++)
        others += p != WP_TINT + 1 && d.adj[p];
    CHECK(others > WP_COUNT / 2);
    ws_value(&d, &v);
    CHECK(ws_get(&v, WP_TINT + 1) == ws_get(&base, WP_TINT + 1));
    d.dirty = 0;
    ws_reset(&d, WP_TINT + 1);              /* nothing to reset: not dirty */
    CHECK(!d.dirty);
    ws_reset(&d, -1);
    ws_reset(&d, WP_COUNT + 1);         /* WP_COUNT is the Effects choice (WP_EFFECT) */
    CHECK(!d.dirty);
}

/* The texts the rows and the tool list show */
static void texts(void)
{
    struct recipe r;
    char b[16];
    memset(&r, 0, sizeof(r));
    CHECK(!strcmp(ws_text(&r, WP_TINT, b), "Off") && !strcmp(ws_text(&r, WP_TINT + 1, b), "-"));
    r.v[EV_TINTS + 1] = 10;
    r.v[EV_TINTS] = 11;
    CHECK(!strcmp(ws_text(&r, WP_TINT, b), "Yellow-green") && !strcmp(ws_text(&r, WP_TINT + 1, b), "10"));
    r.look.sat[2] = -5;
    CHECK(!strcmp(ws_text(&r, WP_SAT + 2, b), "-5") && !strcmp(ws_text(&r, WP_SAT, b), "0"));
    CHECK(!strcmp(ws_summary(WT_COLOUR, &r, b), "1 hue") && !strcmp(ws_summary(WT_SPLIT, &r, b), "1 zone"));
    CHECK(!strcmp(ws_summary(WT_TONE, &r, b), "Straight") && !strcmp(ws_summary(WT_DETAIL, &r, b), "Standard"));
    r.look.contrast = 1;
    r.v[EV_SHARP] = -5;
    r.look.wb_ab = -7;
    r.look.wb_gm = 3;
    CHECK(!strcmp(ws_summary(WT_TONE, &r, b), "S-curve") && !strcmp(ws_summary(WT_DETAIL, &r, b), "Sharp -5"));
    CHECK(!strcmp(ws_summary(WT_WB, &r, b), "A-7 G+3") && !strcmp(ws_summary(WT_MIX, &r, b), "Off"));
    for (int i = 0; i < 12; i++)
        r.v[EV_HUE + i] = 7;
    CHECK(!strcmp(ws_summary(WT_COLOUR, &r, b), "12 hues"));
}

/* Recipe format v2 in the workspace: the WB mode is a choice that survives a change of base, Kelvin acts only in
 * Kelvin mode, the effects' rows are editable with their note, Paste White balance and Detail carry them */
static void format_v2(void)
{
    struct ws_draft d;
    struct recipe a, b, v;
    struct ws_ctl c[WS_CTLS];
    char t[16];
    fill(&a, 3);
    fill(&b, 6);
    b.x[RX_WB] = RXW_CLOUDY;
    b.x[RX_HALATION] = 2;
    open_on(&d, &a);
    ws_value(&d, &v);
    CHECK(v.x[RX_WB] == RXW_CAMERA && !strcmp(ws_text(&v, WP_WBMODE, t), "Camera's"));
    ws_set(&d, WP_WBMODE, RXW_DAYLIGHT);
    d.base = b;                             /* the mode chosen stays over another base */
    ws_value(&d, &v);
    CHECK(v.x[RX_WB] == RXW_DAYLIGHT && v.x[RX_HALATION] == 2);
    ws_reset(&d, WP_WBMODE);
    ws_value(&d, &v);
    CHECK(v.x[RX_WB] == RXW_CLOUDY && !strcmp(ws_summary(WT_WB, &v, t), "Cloudy"));
    CHECK(ws_controls(WT_WB, 0, c) == 3 && c[0].front == WP_WBMODE && c[1].kind == CK_KELVIN && c[2].kind == CK_PAIR);
    CHECK(!ws_ctl_on(&c[1], &v) && ws_ctl_on(&c[0], &v) && ws_ctl_on(&c[2], &v));
    ws_set(&d, WP_WBMODE, RXW_KELVIN);
    ws_set(&d, WP_KELVIN, -2);
    ws_value(&d, &v);
    CHECK(ws_ctl_on(&c[1], &v) && !strcmp(ws_text(&v, WP_KELVIN, t), "5000 K") && !strcmp(ws_summary(WT_WB, &v, t), "5000 K"));
    v.x[RX_KELVIN] = RX_KELVIN_HI;
    CHECK(!strcmp(ws_text(&v, WP_KELVIN, t), "14000 K"));
    /* Detail: Sharpness, Halation and its shape (radius front, threshold rear), Glow and its shape, Grain (grain, its
     * colour), Clarity - each with a note */
    int n = ws_controls(WT_DETAIL, 0, c);
    CHECK(n == 7 && c[1].front == WP_HALATION && c[2].kind == CK_PAIR && c[2].front == WP_HALATION + 1 &&
          c[2].rear == WP_HALATION + 2 && c[3].front == WP_GLOW && c[4].rear == WP_GLOW + 2);
    /* round 30: Grain one pair - its strength, then its tile */
    CHECK(c[1].kind == CK_NUM && c[1].note && c[5].kind == CK_PAIR && c[5].front == WP_GRAIN &&
          c[5].rear == WP_GRAIN_TYPE && c[6].front == WP_CLARITY);
    /* R5-42 (owner 2026-12-14: one effect at a time): Effects - the effect, then the strength of the vignette, Pin Hole
     * or White Edge, only the one in force shown */
    struct ws_ctl e[WS_CTLS];
    CHECK(ws_controls(WT_FX, 0, e) == 4 && e[0].front == WP_EFFECT && e[0].kind == CK_NUM);
    CHECK(e[1].front == WP_SHADING && e[2].front == WP_PINHOLE && e[3].front == WP_WEDGE && e[3].note);
    memset(&v, 0, sizeof(v));
    CHECK(ws_effect(&v) == WE_NONE && ws_ctl_hidden(e, 1, &v) && ws_ctl_hidden(e, 2, &v) && ws_ctl_hidden(e, 3, &v));
    CHECK(!strcmp(ws_summary(WT_FX, &v, t), "None") && !strcmp(ws_text(&v, WP_EFFECT, t), "None"));
    CHECK(ws_lo(WP_EFFECT) == 0 && ws_hi(WP_EFFECT) == WE_COUNT - 1 && ws_hi(WP_ART) == RX_ART_EFFECTS);
    CHECK(!strcmp(ws_text(&v, WP_PINHOLE, t), "Off") && ws_lo(WP_WEDGE) == 0 && ws_hi(WP_PINHOLE) == RX_ART_MAX);
    v.x[RX_SHADING] = -2;
    CHECK(!strcmp(ws_summary(WT_FX, &v, t), "Vignette") && !strcmp(ws_summary(WT_DETAIL, &v, t), "Standard"));
    CHECK(!ws_ctl_hidden(e, 1, &v) && ws_ctl_hidden(e, 2, &v));
    v.x[RX_PINHOLE] = 3;                    /* an older recipe with two: the core's order */
    CHECK(!strcmp(ws_summary(WT_FX, &v, t), "Pin Hole") && !strcmp(ws_text(&v, WP_PINHOLE, t), "3") && !rx_check(v.x));
    CHECK(ws_ctl_hidden(e, 1, &v) && !ws_ctl_hidden(e, 2, &v));
    v.x[RX_WHITE_EDGE] = 2;
    CHECK(!strcmp(ws_summary(WT_FX, &v, t), "White Edge") && !ws_ctl_hidden(e, 3, &v));
    v.x[RX_ART] = 3;
    CHECK(ws_effect(&v) == WE_BLUR_TB && !strcmp(ws_summary(WT_FX, &v, t), "Blur top/bottom") &&
          ws_ctl_hidden(e, 3, &v) && !strcmp(ws_text(&v, WP_ART, t), "Blur top/bottom") && !rx_check(v.x));
    v.x[RX_ART] = RX_ART_EFFECTS + 1;
    CHECK(rx_check(v.x) == 1 + RX_ART);
    v.x[RX_ART] = 0;
    v.x[RX_WHITE_EDGE] = RX_ART_MAX + 1;
    CHECK(rx_check(v.x) == 1 + RX_WHITE_EDGE);
    {   /* the border: its own, beside the effect; the words of its value */
        struct recipe r;
        memset(&r, 0, sizeof(r));
        CHECK(!strcmp(ws_text(&r, WP_BORDER, t), "None") && ws_lo(WP_BORDER) == -5 && ws_hi(WP_BORDER) == 5);
        r.x[RX_BORDER] = -5;
        CHECK(!strcmp(ws_text(&r, WP_BORDER, t), "Black 5") && !strcmp(ws_summary(WT_FX, &r, t), "Border") && !ws_effect(&r));
        r.x[RX_BORDER] = 1;
        CHECK(!strcmp(ws_text(&r, WP_BORDER, t), "White 1") && !rx_check(r.x));
        r.x[RX_BORDER] = 6;
        CHECK(rx_check(r.x) == 1 + RX_BORDER);
    }
    {   /* choosing: one effect - the others 0, its strength kept or a middle one; the dial along, held at the ends */
        struct ws_draft dr;
        struct recipe r;
        memset(&dr, 0, sizeof(dr));
        dr.blend = WS_OFF;
        dr.base.x[RX_PINHOLE] = 4;          /* the base has Pin Hole 4 */
        ws_value(&dr, &r);
        CHECK(ws_get(&r, WP_EFFECT) == WE_PINHOLE);
        ws_set(&dr, WP_EFFECT, WE_SOFT);    /* Soft Focus */
        ws_value(&dr, &r);
        CHECK(r.x[RX_ART] == 1 && !r.x[RX_PINHOLE] && !r.x[RX_SHADING] && !r.x[RX_WHITE_EDGE] && dr.dirty);
        ws_step(&dr, WP_EFFECT, -5);        /* back to Pin Hole (over Frame, Shade, White Edge), its strength 3 (a middle one: the base's was cleared) */
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_PINHOLE && r.x[RX_PINHOLE] == 3 && !r.x[RX_ART]);
        ws_step(&dr, WP_EFFECT, -1);
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_VIGNETTE && r.x[RX_SHADING] == -2 && !r.x[RX_PINHOLE]);
        ws_step(&dr, WP_EFFECT, -5);
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_NONE);
        ws_step(&dr, WP_EFFECT, 40);        /* 24 at most a turn; held at the last */
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_COUNT - 1 && r.x[RX_ART] == 2 && ws_we_art(WE_COUNT - 1) == 2);   /* Star Light */
        ws_reset(&dr, WP_EFFECT);           /* the base's again */
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_PINHOLE && r.x[RX_PINHOLE] == 4 && !r.x[RX_ART]);
        CHECK(!strcmp(ws_effect_note(WE_NONE), "One effect at a time") && ws_effect_note(WE_BLUR_TB)[0] && !strcmp(ws_effect_note(WE_FRAME), "Live View and stills, with grain"));
        /* round 50: a strength steps over 0 (the vignette) or holds at 1 - the effect stays */
        ws_set(&dr, WP_EFFECT, WE_VIGNETTE);
        ws_set(&dr, WP_SHADING, -2);
        ws_step(&dr, WP_SHADING, 1);
        ws_step(&dr, WP_SHADING, 1);
        ws_value(&dr, &r);
        /* round 51: + darker on the panel, the data's sign the other way */
        CHECK(ws_effect(&r) == WE_VIGNETTE && ws_get(&r, WP_SHADING) == 1 && r.x[RX_SHADING] == -1);
        CHECK(!strcmp(ws_text(&r, WP_SHADING, t), "+1") || !strcmp(ws_text(&r, WP_SHADING, t), "1"));
        ws_step(&dr, WP_SHADING, -1);
        ws_value(&dr, &r);
        CHECK(r.x[RX_SHADING] == 1);
        ws_step(&dr, WP_SHADING, 3);
        ws_value(&dr, &r);
        CHECK(r.x[RX_SHADING] == -3 && ws_get(&r, WP_SHADING) == 3);
        ws_set(&dr, WP_EFFECT, WE_PINHOLE);
        ws_step(&dr, WP_PINHOLE, -9);
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_PINHOLE && r.x[RX_PINHOLE] == 1);
        ws_set(&dr, WP_EFFECT, WE_WEDGE);
        ws_step(&dr, WP_WEDGE, -9);
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_WEDGE && r.x[RX_WHITE_EDGE] == 1);
        /* round 49: without [CADCOLOR] art_effects the ART effects are not offered, and a recipe's is not shown */
        ws_art_on = 0;
        ws_set(&dr, WP_EFFECT, WE_STAR);    /* round 55: held at Frame, the last without it (Soft Focus, Blur, Star Light) */
        ws_value(&dr, &r);
        CHECK(ws_effect(&r) == WE_FRAME && r.x[RX_ART] == 7 && ws_hi(WP_EFFECT) == WE_FRAME && !r.x[RX_WHITE_EDGE]);
        r.x[RX_ART] = 1;
        CHECK(ws_effect(&r) == WE_NONE);
        r.x[RX_ART] = 2;
        CHECK(ws_effect(&r) == WE_NONE);
        r.x[RX_ART] = 5;
        CHECK(ws_effect(&r) == WE_SHADE_TB && !strcmp(ws_text(&r, WP_EFFECT, t), "Shade top/bottom"));
        ws_art_on = 1;
    }
    /* round 21: the grain type - its name; round 30: never hidden (faded while the grain is off) */
    memset(&v, 0, sizeof(v));
    CHECK(!strcmp(ws_text(&v, WP_GRAIN_TYPE, t), "Classic 400") && !ws_ctl_hidden(c, 5, &v));
    v.x[RX_GRAIN] = 1;
    v.x[RX_GRAIN_TYPE] = RX_GRAIN_TYPES - 1;
    CHECK(!ws_ctl_hidden(c, 5, &v) && !strcmp(ws_text(&v, WP_GRAIN_TYPE, t), "Cine 500T") && !rx_check(v.x));
    CHECK(ws_lo(WP_GRAIN_TYPE) == 0 && ws_hi(WP_GRAIN_TYPE) == RX_GRAIN_TYPES - 1);
    v.x[RX_GRAIN_TYPE] = RX_GRAIN_TYPES;
    CHECK(rx_check(v.x) == 1 + RX_GRAIN_TYPE);
    memset(&v, 0, sizeof(v));
    CHECK(!strcmp(ws_text(&v, WP_GND, t), "Off") && !strcmp(ws_text(&v, WP_GND_EDGE, t), "Soft"));
    v.x[RX_GND] = -2;
    v.x[RX_GND_LINE] = 3;
    v.x[RX_GND_TILT] = -1;
    CHECK(!strcmp(ws_text(&v, WP_GND, t), "Bottom 2") && !strcmp(ws_text(&v, WP_GND_LINE, t), "+15 %") &&
          !strcmp(ws_text(&v, WP_GND_TILT, t), "-10 deg") && !strcmp(ws_summary(WT_FX, &v, t), "None"));
    v.x[RX_GND] = 4;
    CHECK(rx_check(v.x) == 1 + RX_GND);
    memset(&v, 0, sizeof(v));
    CHECK(!strcmp(ws_text(&v, WP_HALATION, t), "Off") && !strcmp(ws_text(&v, WP_GLOW + 1, t), "0"));
    v.x[RX_GLOW] = 4;
    CHECK(!strcmp(ws_summary(WT_DETAIL, &v, t), "Glow") && !strcmp(ws_text(&v, WP_GLOW, t), "4"));
    v.x[RX_HALATION] = 1;
    v.v[EV_SHARP] = 1;
    CHECK(!strcmp(ws_summary(WT_DETAIL, &v, t), "Sharp +1 +fx"));
    /* Paste: White balance takes the mode and Kelvin with the shift; Detail the effects with sharpness */
    open_on(&d, &a);
    b.x[RX_WB] = RXW_KELVIN;
    b.x[RX_KELVIN] = 7;
    b.x[RX_GLOW + 1] = -2;
    CHECK(ws_paste(&d, WT_WB, &b) >= 2);
    ws_value(&d, &v);
    CHECK(v.x[RX_WB] == RXW_KELVIN && v.x[RX_KELVIN] == 7 && v.look.wb_ab == b.look.wb_ab && !v.x[RX_HALATION]);
    CHECK(ws_paste(&d, WT_DETAIL, &b) >= 3);
    ws_value(&d, &v);
    CHECK(v.x[RX_HALATION] == 2 && v.x[RX_GLOW + 1] == -2 && v.v[EV_SHARP] == b.v[EV_SHARP] && !recipe_check(&v));
}

int main(void)
{
    ws_base_on = ws_effects_on = 1;         /* every row; round 28's defaults checked below */
    ws_art_on = 1;                          /* round 49: the ART effects offered (art_effects = on) */
    {
        struct ws_ctl c[WS_CTLS];
        ws_base_on = ws_effects_on = 0;
        CHECK(ws_controls(WT_BASE, 0, c) == 3);                          /* Start from, Blend with, Amount */
        CHECK(ws_controls(WT_DETAIL, 0, c) == 2 && c[1].front == WP_GRAIN && c[1].rear == WP_GRAIN_TYPE);   /* round 30 */
        ws_base_on = ws_effects_on = 1;
    }
    format_v2();
    tools();
    ranges();
    values();
    bases();
    resets();
    texts();
    if (failed)
        return 1;
    puts("ok");
    return 0;
}
