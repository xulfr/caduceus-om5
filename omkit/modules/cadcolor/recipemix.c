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
    return k ? MIX_NFIELDS + 4 + k : 0;
}

const char *const rx_wb_names[RXW_COUNT] = {"Camera's", "Auto", "Daylight", "Shade", "Cloudy", "Kelvin"};
/* The camera's Kelvin steps (setting 1632, its 56 values: OMKit's pmkey.h pmk_kelvin, CADWB's wbrec.c) */
static const unsigned short rx_kelvins[RX_KELVIN_HI - RX_KELVIN_LO + 1] = {
    2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800, 2900, 3000,
    3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000, 5200, 5400, 5600, 5800,
    6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800, 10000, 11000, 12000, 13000, 14000};

int rx_check(const signed char x[RX_COUNT])
{
    if (x[RX_WB] < 0 || x[RX_WB] >= RXW_COUNT)
        return 1 + RX_WB;
    if (x[RX_KELVIN] < RX_KELVIN_LO || x[RX_KELVIN] > RX_KELVIN_HI)
        return 1 + RX_KELVIN;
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
    static const signed char camera[RXW_COUNT] = {-1, 0, 18, 3, 1, 9};

    return mode >= 0 && mode < RXW_COUNT ? camera[mode] : -1;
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
    mix_wb(a->x[RX_WB], a->x[RX_KELVIN], b->x[RX_WB], b->x[RX_KELVIN], w, &c, &s);
    r.x[RX_WB] = (signed char)c;
    r.x[RX_KELVIN] = (signed char)s;
    *out = r;
    return 0;
}
#undef LOOK_AT
#undef V_AT
#undef MIX_NFIELDS
