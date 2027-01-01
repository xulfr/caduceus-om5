/* Recipe mixing: recipemix.h */
#include "recipemix.h"
#include "colmap.h"

/* a + (b - a) * w / 100, rounded half away from zero, held in lo..hi */
int mix_value(int a, int b, int w, int lo, int hi)
{
    int d = (b - a) * w, q = (d >= 0 ? d + MIX_MAX / 2 : d - MIX_MAX / 2) / MIX_MAX, v = a + q;

    return v < lo ? lo : v > hi ? hi : v;
}

/* {offset in struct recipe, count, lo, hi} of every signed continuous value */
#define LOOK_AT(f) ((int)__builtin_offsetof(struct recipe, look.f))
#define V_AT(i) ((int)__builtin_offsetof(struct recipe, v) + (i))
static const struct {
    short at;
    signed char n, lo, hi;
} mix_fields[] = {
    {LOOK_AT(hue), 12, -7, 7}, {LOOK_AT(light), 12, -7, 7}, {LOOK_AT(sat), 12, -5, 5},
    {LOOK_AT(wb_ab), 1, -7, 7}, {LOOK_AT(wb_gm), 1, -7, 7},
    {LOOK_AT(contrast), 1, -2, 2}, {LOOK_AT(sharpness), 1, -2, 2}, {LOOK_AT(shading), 1, -5, 5},
    {LOOK_AT(shadows), 1, -7, 7}, {LOOK_AT(midtones), 1, -7, 7}, {LOOK_AT(highlights), 1, -7, 7},
    {V_AT(EV_HUE), 12, -COL_STEP_MAX, COL_STEP_MAX}, {V_AT(EV_LIGHT), 12, -COL_STEP_MAX, COL_STEP_MAX},
    {V_AT(EV_MIX), COL_MIX, -COL_STEP_MAX, COL_STEP_MAX},
    {V_AT(EV_BALANCE), 1, -5, 5}, {V_AT(EV_BLACKS), 1, -COL_STEP_MAX, COL_STEP_MAX},
    {V_AT(EV_WHITES), 1, -COL_STEP_MAX, COL_STEP_MAX}, {V_AT(EV_SHARP), 1, -5, 2},
};
#define MIX_NFIELDS ((int)(sizeof(mix_fields) / sizeof(mix_fields[0])))

static signed char *field_at(struct recipe *r, int off)
{
    return (signed char *)r + off;
}

int recipe_check(const struct recipe *r)
{
    struct recipe *m = (struct recipe *)r;
    int f, i, k;

    for (f = 0; f < MIX_NFIELDS; f++)
        for (i = 0; i < mix_fields[f].n; i++) {
            k = field_at(m, mix_fields[f].at)[i];
            if (k < mix_fields[f].lo || k > mix_fields[f].hi)
                return f + 1;
        }
    for (i = 0; i < 3; i++) {
        k = r->v[EV_TINTS + 2 * i];
        if (k < 0 || k > 11 || r->v[EV_TINTS + 2 * i + 1] < 0 || r->v[EV_TINTS + 2 * i + 1] > 10)
            return MIX_NFIELDS + 1 + i;
    }
    if (r->look.wb_on != 0 && r->look.wb_on != 1)
        return MIX_NFIELDS + 4;
    k = rx_check(r->x);
    if (k)
        return MIX_NFIELDS + 4 + k;
    return rc_check(&r->curve) ? MIX_NFIELDS + 5 + RX_COUNT : 0;
}

const char *const rx_wb_names[RXW_COUNT] = {"Camera's", "Auto", "Daylight", "Shade", "Cloudy", "Kelvin"};
const char *const rx_base_names[RXB_COUNT] = {"Natural", "Vivid", "Muted", "Portrait"};

int rx_base_share(const signed char x[RX_COUNT], int m)
{
    int mix = x[RX_BASE_MIX];

    return (x[RX_BASE] == m ? RX_BASE_MIX_MAX - mix : 0) + (x[RX_BASE2] == m ? mix : 0);
}

/* The modes of A and B by share w: the two largest shares (a tie: the lower mode), the second's share of the two in
 * tens; w 0 and 100 A's and B's as they are */
static void mix_base(const signed char *a, const signed char *b, int w, signed char *r)
{
    int s[RXB_COUNT], first = 0, second = -1, m;

    if (w <= 0 || w >= 100) {
        for (m = RX_BASE; m <= RX_BASE_MIX; m++)
            r[m] = w <= 0 ? a[m] : b[m];
        return;
    }
    for (m = 0; m < RXB_COUNT; m++)
        s[m] = (100 - w) * rx_base_share(a, m) + w * rx_base_share(b, m);
    for (m = 1; m < RXB_COUNT; m++)
        if (s[m] > s[first])
            first = m;
    for (m = 0; m < RXB_COUNT; m++)
        if (m != first && s[m] && (second < 0 || s[m] > s[second]))
            second = m;
    r[RX_BASE] = (signed char)first;
    r[RX_BASE2] = 0;
    r[RX_BASE_MIX] = 0;
    if (second >= 0) {
        m = (RX_BASE_MIX_MAX * s[second] * 2 + (s[first] + s[second])) / (2 * (s[first] + s[second]));
        if (m) {
            r[RX_BASE2] = (signed char)second;
            r[RX_BASE_MIX] = (signed char)m;
        }
    }
}
/* Classic first (the default), then the others from the finest to the coarsest (OMKit's filmlook/grain.md) */
const char *const rx_grain_files[RX_GRAIN_TYPES] = {"CLASS400.GRN", "TAB400.GRN", "CINE250.GRN", "FINE100.GRN",
    "COLOR400.GRN", "DYE160.GRN", "LAB400.GRN", "PUSH1600.GRN", "HALF400.GRN", "CLOUD200.GRN", "CINE500.GRN"};
const char *const rx_grain_names[RX_GRAIN_TYPES] = {"Classic 400", "Tabular 400", "Cine 250D", "Fine 100",
    "Color 400", "Dye 160", "Lab scan 400", "Push 1600", "Half frame", "Cloud 200", "Cine 500T"};
/* The camera's Kelvin steps (setting 1632, its 56 values: OMKit's pmkey.h pmk_kelvin, CADWB's wbrec.c) */
static const unsigned short rx_kelvins[RX_KELVIN_HI - RX_KELVIN_LO + 1] = {
    2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800, 2900, 3000,
    3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000, 5200, 5400, 5600, 5800,
    6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800, 10000, 11000, 12000, 13000, 14000};

const char *ws_border_text(int x, char *buf)
{
    const char *s = x < 0 ? "Black " : "White ";
    int n = 0;

    if (!x)
        return "None";
    while (*s)
        buf[n++] = *s++;
    buf[n++] = (char)('0' + (x < 0 ? -x : x) % 10);
    buf[n] = 0;
    return buf;
}

int rx_check(const signed char x[RX_COUNT])
{
    if (x[RX_WB] < 0 || x[RX_WB] >= RXW_COUNT)
        return 1 + RX_WB;
    if (x[RX_KELVIN] < RX_KELVIN_LO || x[RX_KELVIN] > RX_KELVIN_HI)
        return 1 + RX_KELVIN;
    for (int e = RX_GRAIN; e <= RX_GRAIN_COLOUR; e++)
        if (x[e] < 0 || x[e] > RX_GRAIN_MAX)
            return 1 + e;
    if (x[RX_GRAIN_TYPE] < 0 || x[RX_GRAIN_TYPE] >= RX_GRAIN_TYPES)
        return 1 + RX_GRAIN_TYPE;
    for (int e = RX_BASE; e <= RX_BASE2; e++)
        if (x[e] < 0 || x[e] >= RXB_COUNT)
            return 1 + e;
    if (x[RX_BASE_MIX] < 0 || x[RX_BASE_MIX] > RX_BASE_MIX_MAX)
        return 1 + RX_BASE_MIX;
    for (int e = 0; e < 3; e++)
        if (x[RX_GR_FINE + e] < -1 || x[RX_GR_FINE + e] > 1 || x[RX_GR_LUM + e] < -RX_GR_LUM_MAX ||
            x[RX_GR_LUM + e] > RX_GR_LUM_MAX)
            return 1 + RX_GR_FINE + e;
    if (x[RX_GR_BLEND] < -RX_GR_BLEND_MAX || x[RX_GR_BLEND] > RX_GR_BLEND_MAX || x[RX_GR_HUE] < 0 || x[RX_GR_HUE] > 35 ||
        x[RX_GR_SAT] < 0 || x[RX_GR_SAT] > 10 || x[RX_GR_GLUM] < -RX_GR_LUM_MAX || x[RX_GR_GLUM] > RX_GR_LUM_MAX)
        return 1 + RX_GR_BLEND;
    for (int e = RX_RGB; e < RX_RGB + RX_RGB_N; e++)
        if (x[e] < -RX_RGB_MAX || x[e] > RX_RGB_MAX)
            return 1 + e;
    for (int e = RX_PINHOLE; e <= RX_WHITE_EDGE; e++)
        if (x[e] < 0 || x[e] > RX_ART_MAX)
            return 1 + e;
    if (x[RX_ART] < 0 || x[RX_ART] > RX_ART_EFFECTS)
        return 1 + RX_ART;
    if (x[RX_BORDER] < -RX_BORDER_MAX || x[RX_BORDER] > RX_BORDER_MAX)
        return 1 + RX_BORDER;
    if (x[RX_ISO] < 0 || x[RX_ISO] > RX_ISO_MAX)
        return 1 + RX_ISO;
    if (x[RX_SAT] < RX_SAT_MIN || x[RX_SAT] > RX_SAT_MAX)
        return 1 + RX_SAT;
    if (x[RX_PARTS] < 0 || x[RX_PARTS] > 15)
        return 1 + RX_PARTS;
    if (x[RX_CLARITY] < -RX_CLARITY_MAX || x[RX_CLARITY] > RX_CLARITY_MAX)
        return 1 + RX_CLARITY;
    if (x[RX_SHADING] < -RX_CLARITY_MAX || x[RX_SHADING] > RX_CLARITY_MAX)
        return 1 + RX_SHADING;
    if (x[RX_GND] < -RX_GND_MAX || x[RX_GND] > RX_GND_MAX)
        return 1 + RX_GND;
    if (x[RX_GND_LINE] < -RX_GND_LINE_MAX || x[RX_GND_LINE] > RX_GND_LINE_MAX)
        return 1 + RX_GND_LINE;
    if (x[RX_GND_EDGE] < 0 || x[RX_GND_EDGE] > RX_GND_EDGE_MAX)
        return 1 + RX_GND_EDGE;
    if (x[RX_GND_TILT] < -RX_GND_TILT_MAX || x[RX_GND_TILT] > RX_GND_TILT_MAX)
        return 1 + RX_GND_TILT;
    for (int e = RX_HALATION; e <= RX_GLOW; e += 3) {
        if (x[e] < 0 || x[e] > RX_FX_MAX)
            return 1 + e;
        for (int i = 1; i < 3; i++)
            if (x[e + i] < -RX_SHAPE || x[e + i] > RX_SHAPE)
                return 1 + e + i;
    }
    return 0;
}

int rx_kelvin(int step)
{
    step = step < RX_KELVIN_LO ? RX_KELVIN_LO : step > RX_KELVIN_HI ? RX_KELVIN_HI : step;
    return rx_kelvins[step - RX_KELVIN_LO];
}

int rx_kelvin_step(int kelvin)
{
    int best = 0, n = (int)(sizeof(rx_kelvins) / sizeof(rx_kelvins[0]));

    for (int i = 1; i < n; i++) {
        int d = kelvin - rx_kelvins[i], e = kelvin - rx_kelvins[best];
        if ((d < 0 ? -d : d) < (e < 0 ? -e : e))
            best = i;
    }
    return best + RX_KELVIN_LO;
}

int rx_wb_kelvin(int mode, int step)
{
    /* the presets' temperatures as the camera's manual gives them */
    return mode == RXW_DAYLIGHT ? 5300 : mode == RXW_SHADE ? 7500 : mode == RXW_CLOUDY ? 6000 :
           mode == RXW_KELVIN ? rx_kelvin(step) : 0;
}

int rx_wb_camera(int mode)
{
    static const signed char camera[RXW_COUNT] = {-1, 0, 6, 8, 7, 9};   /* Daylight 6, Shade 8, Cloudy 7 */

    return mode >= 0 && mode < RXW_COUNT ? camera[mode] : -1;
}

const char *rx_iso_name(int i)
{
    static const char *const names[RX_ISO_MAX + 1] = {"None", "L64", "L100", "200", "250", "320", "400", "500", "640",
        "800", "1000", "1250", "1600", "2000", "2500", "3200", "4000", "5000", "6400", "8000", "10000", "12800", "16000",
        "20000", "25600"};

    return names[i >= 0 && i <= RX_ISO_MAX ? i : 0];
}

int rx_iso_camera(int i)
{
    int thirds = i == 1 ? 1 : i == 2 ? 3 : i + 3;     /* over ISO 50 (1024): L64, L100, then 200 and on */

    return i > 0 && i <= RX_ISO_MAX ? 1024 + 256 * thirds / 3 : 0;
}

int rx_iso_from(int value)
{
    int best = 1;

    if (value <= 0)
        return 0;
    for (int i = 2; i <= RX_ISO_MAX; i++) {
        int d = value - rx_iso_camera(i), e = value - rx_iso_camera(best);
        if ((d < 0 ? -d : d) < (e < 0 ? -e : e))
            best = i;
    }
    return best;
}

void mix_effect(const signed char a[3], const signed char b[3], int w, signed char out[3])
{
    int on = (w > MIX_MAX / 2 ? b[0] : a[0]) > 0, s = mix_value(a[0], b[0], w, 0, RX_FX_MAX);

    out[0] = (signed char)(on ? (s < 1 ? 1 : s) : 0);
    for (int i = 1; i < 3; i++)
        out[i] = (signed char)(a[0] && !b[0] ? a[i] : b[0] && !a[0] ? b[i] :
                               mix_value(a[i], b[i], w, -RX_SHAPE, RX_SHAPE));
}

void mix_wb(int ma, int ka, int mb, int kb, int w, int *mode, int *step)
{
    int ta = rx_wb_kelvin(ma, ka), tb = rx_wb_kelvin(mb, kb), larger = w > MIX_MAX / 2;

    if (w > 0 && w < MIX_MAX && ta && tb && (ma != mb || (ma == RXW_KELVIN && ka != kb))) {
        *mode = RXW_KELVIN;
        *step = rx_kelvin_step(mix_value(ta, tb, w, 2000, 14000));
        return;
    }
    *mode = larger ? mb : ma;
    *step = larger ? kb : ka;
}

/* A tint's colour along the shorter way round: the steps from a to b, -5..6 (six either way: clockwise, +6) */
static int mix_turn(int a, int b)
{
    int d = ((b - a) % 12 + 12) % 12;

    return d > 6 ? d - 12 : d;
}

void mix_tint(int ca, int sa, int cb, int sb, int w, int *c, int *s)
{
    if (sa && sb)
        *c = ((ca + mix_value(0, mix_turn(ca, cb), w, -6, 6)) % 12 + 12) % 12;
    else
        *c = sb ? cb : ca;
    *s = mix_value(sa, sb, w, 0, 10);
}

int recipe_mix(const struct recipe *a, const struct recipe *b, int w, struct recipe *out)
{
    struct recipe *ma = (struct recipe *)a, *mb = (struct recipe *)b;
    struct recipe r;
    int f, i, c, s;

    if (!a || !b || !out || w < 0 || w > MIX_MAX || recipe_check(a) || recipe_check(b))
        return -1;
    if (w == 0 || w == MIX_MAX) {           /* the endpoints exactly */
        r = w ? *b : *a;
        for (i = 0; i <= LOOK_NAME; i++)
            r.look.name[i] = a->look.name[i];
        *out = r;
        return 0;
    }
    r = *a;
    for (f = 0; f < MIX_NFIELDS; f++)
        for (i = 0; i < mix_fields[f].n; i++)
            field_at(&r, mix_fields[f].at)[i] = (signed char)mix_value(
                field_at(ma, mix_fields[f].at)[i], field_at(mb, mix_fields[f].at)[i], w, mix_fields[f].lo, mix_fields[f].hi);
    /* the WB shift: a recipe without one counts as no shift */
    r.look.wb_on = (signed char)(a->look.wb_on || b->look.wb_on);
    if (r.look.wb_on) {                     /* (neither: the unused values blend as they are, above) */
        r.look.wb_ab = (signed char)mix_value(a->look.wb_on ? a->look.wb_ab : 0, b->look.wb_on ? b->look.wb_ab : 0, w,
                                              -7, 7);
        r.look.wb_gm = (signed char)mix_value(a->look.wb_on ? a->look.wb_gm : 0, b->look.wb_on ? b->look.wb_gm : 0, w,
                                              -7, 7);
    }
    for (i = 0; i < 3; i++) {
        mix_tint(a->v[EV_TINTS + 2 * i], a->v[EV_TINTS + 2 * i + 1], b->v[EV_TINTS + 2 * i], b->v[EV_TINTS + 2 * i + 1],
                 w, &c, &s);
        r.v[EV_TINTS + 2 * i] = (signed char)c;
        r.v[EV_TINTS + 2 * i + 1] = (signed char)s;
    }
    if (r.look.sharpness < -2)
        r.look.sharpness = -2;
    for (i = RX_HALATION; i <= RX_GLOW; i += 3)
        mix_effect(a->x + i, b->x + i, w, r.x + i);
    for (i = RX_GRAIN; i <= RX_GRAIN_COLOUR; i++)    /* by share, as the browser's generic controls */
        r.x[i] = (signed char)mix_value(a->x[i], b->x[i], w, 0, RX_GRAIN_MAX);
    /* the tile: a choice - the one of the recipe with grain, both with: the larger share (a tie: A) */
    r.x[RX_GRAIN_TYPE] = !b->x[RX_GRAIN] ? a->x[RX_GRAIN_TYPE] : !a->x[RX_GRAIN] ? b->x[RX_GRAIN_TYPE] :
                         w > 50 ? b->x[RX_GRAIN_TYPE] : a->x[RX_GRAIN_TYPE];
    r.x[RX_CLARITY] = (signed char)mix_value(a->x[RX_CLARITY], b->x[RX_CLARITY], w, -RX_CLARITY_MAX, RX_CLARITY_MAX);
    r.x[RX_SHADING] = (signed char)mix_value(a->x[RX_SHADING], b->x[RX_SHADING], w, -RX_CLARITY_MAX, RX_CLARITY_MAX);
    /* the graduated ND: its stops by share; where it falls, from the recipe that has one (both: by share) */
    r.x[RX_GND] = (signed char)mix_value(a->x[RX_GND], b->x[RX_GND], w, -RX_GND_MAX, RX_GND_MAX);
    {
        static const signed char lim[3] = {RX_GND_LINE_MAX, RX_GND_EDGE_MAX, RX_GND_TILT_MAX};
        for (i = 0; i < 3; i++) {
            int f = RX_GND_LINE + i, lo = i == 1 ? 0 : -lim[i];
            r.x[f] = (signed char)(!b->x[RX_GND] ? a->x[f] : !a->x[RX_GND] ? b->x[f] :
                                   mix_value(a->x[f], b->x[f], w, lo, lim[i]));
        }
    }
    mix_wb(a->x[RX_WB], a->x[RX_KELVIN], b->x[RX_WB], b->x[RX_KELVIN], w, &c, &s);
    r.x[RX_WB] = (signed char)c;
    r.x[RX_KELVIN] = (signed char)s;
    mix_base(a->x, b->x, w, r.x);
    for (i = RX_RGB; i < RX_RGB + RX_RGB_N; i++)     /* the R G B curves' points by share */
        r.x[i] = (signed char)mix_value(a->x[i], b->x[i], w, -RX_RGB_MAX, RX_RGB_MAX);
    /* the grade: each zone's fine hue and luminance and the overlap by share (the zones' colours as the tints, above);
       the global zone's hue the shorter way round, as a tint's (one without strength takes the other's) */
    for (i = 0; i < 3; i++) {
        r.x[RX_GR_FINE + i] = (signed char)mix_value(a->x[RX_GR_FINE + i], b->x[RX_GR_FINE + i], w, -1, 1);
        r.x[RX_GR_LUM + i] = (signed char)mix_value(a->x[RX_GR_LUM + i], b->x[RX_GR_LUM + i], w, -RX_GR_LUM_MAX,
                                                    RX_GR_LUM_MAX);
    }
    r.x[RX_GR_BLEND] = (signed char)mix_value(a->x[RX_GR_BLEND], b->x[RX_GR_BLEND], w, -RX_GR_BLEND_MAX, RX_GR_BLEND_MAX);
    {
        int ha = a->x[RX_GR_HUE], hb = b->x[RX_GR_HUE], sa = a->x[RX_GR_SAT], sb = b->x[RX_GR_SAT];
        int turn = ((hb - ha) % 36 + 36) % 36;
        turn = turn > 18 ? turn - 36 : turn;
        r.x[RX_GR_HUE] = (signed char)(sa && sb ? ((ha + mix_value(0, turn, w, -18, 18)) % 36 + 36) % 36 : sb ? hb : ha);
        r.x[RX_GR_SAT] = (signed char)mix_value(sa, sb, w, 0, 10);
    }
    r.x[RX_GR_GLUM] = (signed char)mix_value(a->x[RX_GR_GLUM], b->x[RX_GR_GLUM], w, -RX_GR_LUM_MAX, RX_GR_LUM_MAX);
    for (i = RX_PINHOLE; i <= RX_WHITE_EDGE; i++)  /* R5-42: by share */
        r.x[i] = (signed char)mix_value(a->x[i], b->x[i], w, 0, RX_ART_MAX);
    /* the ART effect: a choice - the one with the larger share, or the other's when one has none */
    r.x[RX_ART] = !b->x[RX_ART] ? a->x[RX_ART] : !a->x[RX_ART] ? b->x[RX_ART] : w > 50 ? b->x[RX_ART] : a->x[RX_ART];
    r.x[RX_BORDER] = !b->x[RX_BORDER] ? a->x[RX_BORDER] : !a->x[RX_BORDER] ? b->x[RX_BORDER] :
                     w > 50 ? b->x[RX_BORDER] : a->x[RX_BORDER];     /* the border: the same */
    for (i = RX_FILM; i < RX_FILM + RX_FILM_N; i++)    /* the film: the larger share's (a tie: A) */
        r.x[i] = w > 50 ? b->x[i] : a->x[i];
    r.x[RX_PARTS] = w > 50 ? b->x[RX_PARTS] : a->x[RX_PARTS];
    r.x[RX_SAT] = (signed char)mix_value(a->x[RX_SAT], b->x[RX_SAT], w, RX_SAT_MIN, RX_SAT_MAX);
    r.x[RX_ISO] = w > 50 ? b->x[RX_ISO] : a->x[RX_ISO];    /* the ISO, the same */
    rc_mix(&a->curve, &b->curve, w, &r.curve);
    *out = r;
    return 0;
}
#undef LOOK_AT
#undef V_AT
#undef MIX_NFIELDS

/* The freeform tone curve (recipemix.h). Integer only, the same steps as tools/profile-studio/mix.mjs: slopes in Q8 of
 * 10-bit units, the segment's position and the Hermite basis in Q12, every division truncated towards zero */
int rc_check(const struct rx_curve *c)
{
    if (!c->n)
        return 0;
    if (c->n < 2 || c->n > RC_POINTS)
        return 1;
    for (int i = 1; i < c->n; i++)
        if (c->pt[2 * i] <= c->pt[2 * i - 2])
            return 1;
    return 0;
}

int rc_lin(int v)
{
    return (v * 1023 + 127) / 255;
}

int rc_eval(const struct rx_curve *c, int x)
{
    int n = c->n, k, X0, X1, Y0, Y1, h, d[RC_POINTS - 1], m0, m1, t, t2, t3, y, a;

    if (n < 2)
        return x;
    if (x <= rc_lin(c->pt[0]))
        return rc_lin(c->pt[1]);
    if (x >= rc_lin(c->pt[2 * n - 2]))
        return rc_lin(c->pt[2 * n - 1]);
    for (k = 0; k + 1 < n; k++)
        d[k] = (rc_lin(c->pt[2 * k + 3]) - rc_lin(c->pt[2 * k + 1])) * 256 /
               (rc_lin(c->pt[2 * k + 2]) - rc_lin(c->pt[2 * k]));
    for (k = 0; x >= rc_lin(c->pt[2 * k + 2]); k++)
        ;
    X0 = rc_lin(c->pt[2 * k]);
    X1 = rc_lin(c->pt[2 * k + 2]);
    Y0 = rc_lin(c->pt[2 * k + 1]);
    Y1 = rc_lin(c->pt[2 * k + 3]);
    h = X1 - X0;
    {
        int ms[2];
        for (int e = 0; e < 2; e++) {
            int i = k + e, a, b, lim;
            if (i == 0 || i == n - 1) {
                ms[e] = d[i == 0 ? 0 : n - 2];
                continue;
            }
            if ((d[i - 1] < 0) != (d[i] < 0) || !d[i - 1] || !d[i]) {
                ms[e] = 0;
                continue;
            }
            a = d[i - 1] < 0 ? -d[i - 1] : d[i - 1];
            b = d[i] < 0 ? -d[i] : d[i];
            lim = 3 * (a < b ? a : b);
            ms[e] = (d[i - 1] + d[i]) / 2;
            ms[e] = ms[e] > lim ? lim : ms[e] < -lim ? -lim : ms[e];
        }
        m0 = h * ms[0] / 256;               /* the tangents times the segment's width: 10-bit units */
        m1 = h * ms[1] / 256;
    }
    t = (x - X0) * 4096 / h;
    t2 = t * t / 4096;
    t3 = t2 * t / 4096;
    /* the Hermite cubic as the straight line between the points plus the tangents' bend (exact on a straight segment);
     * the line in Q12 as a quotient and a remainder (the product would not fit 32 bits) */
    a = (Y1 - Y0) * (x - X0);
    y = Y0 + ((a / h) * 4096 + (a % h) * 4096 / h + (3 * t2 - 2 * t3 - t) * (Y1 - Y0) + (t3 - 2 * t2 + t) * m0 +
              (t3 - t2) * m1) / 4096;
    return y < 0 ? 0 : y > 1023 ? 1023 : y;
}

int rc_identity(const struct rx_curve *c)
{
    if (c->n < 2)
        return 1;
    for (int v = 0; v < 256; v++)
        if (rc_eval(c, rc_lin(v)) != rc_lin(v))
            return 0;
    return 1;
}

void rc_nodes(const struct rx_curve *c, const u16 *camera, u16 out[256])
{
    for (int i = 0; i < 256; i++)
        out[i] = (u16)rc_eval(c, camera ? (camera[i] > 1023 ? 1023 : camera[i]) : rc_lin(i));
}

void rc_mix(const struct rx_curve *a, const struct rx_curve *b, int w, struct rx_curve *out)
{
    u8 xs[2 * RC_POINTS];
    int n = 0, i = 0, j = 0;
    struct rx_curve r;

    if (w <= 0 || w >= MIX_MAX) {
        *out = w > 0 ? *b : *a;
        return;
    }
    while (i < a->n || j < b->n) {          /* the union of the inputs, in order */
        int ta = i < a->n ? a->pt[2 * i] : 256, tb = j < b->n ? b->pt[2 * j] : 256, v = ta < tb ? ta : tb;
        xs[n++] = (u8)v;
        i += ta == v;
        j += tb == v;
    }
    if (n > RC_POINTS) {
        const struct rx_curve *keep = (w > MIX_MAX / 2 ? b : a)->n ? (w > MIX_MAX / 2 ? b : a) : (w > MIX_MAX / 2 ? a : b);
        n = keep->n;
        for (i = 0; i < n; i++)
            xs[i] = keep->pt[2 * i];
    }
    for (i = 0; i < 2 * RC_POINTS; i++)
        r.pt[i] = 0;
    r.n = (u8)n;
    for (i = 0; i < n; i++) {
        int x = rc_lin(xs[i]), y = mix_value(rc_eval(a, x), rc_eval(b, x), w, 0, 1023);
        r.pt[2 * i] = xs[i];
        r.pt[2 * i + 1] = (u8)((y * 255 + 511) / 1023);
    }
    if (rc_identity(&r))
        for (r.n = 0, i = 0; i < 2 * RC_POINTS; i++)
            r.pt[i] = 0;
    *out = r;
}
