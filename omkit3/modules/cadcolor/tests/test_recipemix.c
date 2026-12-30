/* Recipe mixing (recipemix.h): the shared vectors, endpoints, ranges, tints across sector 11 -> 0, WB, refusals */
#include <stdio.h>
#include <string.h>
#include "../recipemix.c"
#include "mix_vectors.h"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)
#define N(a) (int)(sizeof(a) / sizeof((a)[0]))

static void fill(struct recipe *r, int seed, const char *name)
{
    memset(r, 0, sizeof(*r));
    for (int i = 0; i < 12; i++) {
        r->look.hue[i] = (signed char)((seed * 3 + i) % 15 - 7);
        r->look.light[i] = (signed char)((seed * 5 + 2 * i) % 15 - 7);
        r->look.sat[i] = (signed char)((seed + i) % 11 - 5);
        r->v[EV_HUE + i] = r->look.hue[i];
        r->v[EV_LIGHT + i] = r->look.light[i];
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
    r->look.contrast = (signed char)(seed % 5 - 2);
    r->look.sharpness = r->v[EV_SHARP] < -2 ? -2 : r->v[EV_SHARP];
    r->look.shading = (signed char)(seed % 11 - 5);
    r->look.shadows = (signed char)(seed % 15 - 7);
    r->look.midtones = (signed char)((seed + 3) % 15 - 7);
    r->look.highlights = (signed char)(7 - (seed + 1) % 15);
    r->look.wb_on = (signed char)(seed & 1);
    r->look.wb_ab = r->look.wb_on ? (signed char)(seed % 15 - 7) : 0;
    r->look.wb_gm = r->look.wb_on ? (signed char)(3 - seed % 7) : 0;
    if (seed % 3) {                         /* a freeform curve on two seeds in three: 2..8 points */
        r->curve.n = (u8)(2 + seed % 7);
        for (int i = 0; i < r->curve.n; i++) {
            r->curve.pt[2 * i] = (u8)(i * 255 / (r->curve.n - 1));
            r->curve.pt[2 * i + 1] = (u8)((i * 255 / (r->curve.n - 1) + (seed * 37 + i * 11) % 61 - 30 + 256) % 256);
        }
    }
    r->x[RX_WB] = (signed char)(seed % RXW_COUNT);
    r->x[RX_KELVIN] = (signed char)(seed % 56 + RX_KELVIN_LO);
    r->x[RX_HALATION] = (signed char)(seed % 3 ? seed % 6 : 0);
    r->x[RX_HALATION + 1] = (signed char)(seed % 5 - 2);
    r->x[RX_GLOW] = (signed char)((seed / 2) % 6);
    r->x[RX_GLOW + 2] = (signed char)(2 - seed % 5);
    strncpy(r->look.name, name, LOOK_NAME);
}

int main(void)
{
    struct recipe a, b, m, n;
    int c, s;

    for (int i = 0; i < N(mix_value_vectors); i++) {
        const int *v = mix_value_vectors[i];
        CHECK(mix_value(v[0], v[1], v[2], v[3], v[4]) == v[5]);
    }
    for (int i = 0; i < N(mix_tint_vectors); i++) {
        const int *v = mix_tint_vectors[i];
        mix_tint(v[0], v[1], v[2], v[3], v[4], &c, &s);
        CHECK(c == v[5] && s == v[6]);
    }
    for (int i = 0; i < N(mix_effect_vectors); i++) {
        const int *v = mix_effect_vectors[i];
        signed char ea[3], eb[3], eo[3];
        for (int k = 0; k < 3; k++) {
            ea[k] = (signed char)v[k];
            eb[k] = (signed char)v[3 + k];
        }
        mix_effect(ea, eb, v[6], eo);
        CHECK(eo[0] == v[7] && eo[1] == v[8] && eo[2] == v[9]);
    }
    for (int i = 0; i < N(mix_base_vectors); i++) {   /* R5-25: the camera base */
        const int *v = mix_base_vectors[i];
        signed char xa[RX_COUNT] = {0}, xb[RX_COUNT] = {0}, xo[RX_COUNT] = {0};
        for (int k = 0; k < 3; k++) {
            xa[RX_BASE + k] = (signed char)v[k];
            xb[RX_BASE + k] = (signed char)v[3 + k];
        }
        mix_base(xa, xb, v[6], xo);
        CHECK(xo[RX_BASE] == v[7] && xo[RX_BASE2] == v[8] && xo[RX_BASE_MIX] == v[9]);
        CHECK(!rx_check(xo));
    }
    {                                       /* D111: a film is the larger share's, none too (a tie: A) */
        struct recipe a, b, r;
        static const int share[5] = {0, 50, 51, 99, 100};
        memset(&a, 0, sizeof(a));
        memset(&b, 0, sizeof(b));
        for (int k = 0; k < RX_FILM_N; k++)
            b.x[RX_FILM + k] = (signed char)(k * 77 - 128);
        for (int k = 0; k < 5; k++) {
            CHECK(!recipe_mix(&a, &b, share[k], &r));
            CHECK(!memcmp(r.x + RX_FILM, (share[k] > 50 ? &b : &a)->x + RX_FILM, RX_FILM_N));
        }
    }
    {                                       /* D223: a border is the larger share's, or the only one there is */
        struct recipe a, b, r;
        memset(&a, 0, sizeof(a));
        memset(&b, 0, sizeof(b));
        b.x[RX_BORDER] = 4;
        CHECK(!recipe_mix(&a, &b, 20, &r) && r.x[RX_BORDER] == 4 && !recipe_mix(&a, &b, 0, &r) && !r.x[RX_BORDER]);
        a.x[RX_BORDER] = -2;
        CHECK(!recipe_mix(&a, &b, 50, &r) && r.x[RX_BORDER] == -2 && !recipe_mix(&a, &b, 60, &r) && r.x[RX_BORDER] == 4);
    }
    {                                       /* D230: an ISO is the larger share's, none too; the camera's own values */
        struct recipe a, b, r;
        memset(&a, 0, sizeof(a));
        memset(&b, 0, sizeof(b));
        b.x[RX_ISO] = 9;
        CHECK(!recipe_mix(&a, &b, 50, &r) && !r.x[RX_ISO] && !recipe_mix(&a, &b, 51, &r) && r.x[RX_ISO] == 9);
        CHECK(!recipe_mix(&b, &a, 50, &r) && r.x[RX_ISO] == 9 && !recipe_mix(&b, &a, 51, &r) && !r.x[RX_ISO]);
        CHECK(rx_iso_camera(1) == 1109 && rx_iso_camera(2) == 1280 && rx_iso_camera(3) == 1536 &&
              rx_iso_camera(RX_ISO_MAX) == 3328 && !rx_iso_camera(0));
        for (int i = 0; i <= RX_ISO_MAX; i++)
            CHECK(rx_iso_from(rx_iso_camera(i)) == i);
        CHECK(rx_iso_from(1194) == 1 || rx_iso_from(1194) == 2);   /* the OM-3's L80 */
        CHECK(rx_iso_from(3840) == RX_ISO_MAX);
    }
    for (int i = 0; i < N(mix_wb_vectors); i++) {
        const int *v = mix_wb_vectors[i];
        mix_wb(v[0], rx_kelvin_step(v[1]), v[2], rx_kelvin_step(v[3]), v[4], &c, &s);
        CHECK(c == v[5] && rx_kelvin(s) == v[6]);
    }
    /* the Kelvin steps: 56 of them, 5400 K at 0, the nearest step (a tie: the lower) */
    CHECK(rx_kelvin(RX_KELVIN_LO) == 2000 && rx_kelvin(0) == 5400 && rx_kelvin(RX_KELVIN_HI) == 14000);
    CHECK(rx_kelvin_step(5300) == -1 && rx_kelvin_step(5301) == 0 && rx_kelvin_step(100) == RX_KELVIN_LO);
    for (int k = RX_KELVIN_LO; k <= RX_KELVIN_HI; k++)
        CHECK(rx_kelvin_step(rx_kelvin(k)) == k && (k == RX_KELVIN_LO || rx_kelvin(k) > rx_kelvin(k - 1)));
    /* the camera's mode numbers (inferred) are among setting 1578's 13 */
    {
        static const int camera[13] = {0, 6, 8, 7, 1, 3, 18, 17, 13, 14, 15, 16, 9};
        CHECK(rx_wb_camera(RXW_CAMERA) == -1 && rx_wb_camera(RXW_AUTO) == 0 && rx_wb_camera(RXW_COUNT) == -1);
        CHECK(rx_wb_camera(RXW_DAYLIGHT) == 6 && rx_wb_camera(RXW_SHADE) == 8 && rx_wb_camera(RXW_CLOUDY) == 7 &&
              rx_wb_camera(RXW_KELVIN) == 9);       /* the menu's order (1578's descriptor), not the shift table's */
        for (int m = 1; m < RXW_COUNT; m++) {
            int found = 0;
            for (int i = 0; i < 13; i++)
                found |= camera[i] == rx_wb_camera(m);
            CHECK(found);
        }
    }
    for (int sa = 1; sa < 40; sa++) {
        fill(&a, sa, "Portra");
        fill(&b, sa * 7 + 3, "Velvia");
        CHECK(!recipe_check(&a) && !recipe_check(&b));
        /* the endpoints exactly, A's name */
        CHECK(!recipe_mix(&a, &b, 0, &m) && !memcmp(&m, &a, sizeof(m)));
        CHECK(!recipe_mix(&a, &b, 100, &m) && !memcmp(m.v, b.v, EV_COUNT) && !strcmp(m.look.name, "Portra"));
        n = b;
        strcpy(n.look.name, "Portra");
        CHECK(!memcmp(&m, &n, sizeof(m)));
        for (int w = 0; w <= 100; w++) {
            CHECK(!recipe_mix(&a, &b, w, &m) && !recipe_check(&m));
            CHECK(m.look.wb_on == (a.look.wb_on || b.look.wb_on || w == 0 ? (w == 0 ? a.look.wb_on : 1) : 0) ||
                  w == 100);
            CHECK(!recipe_mix(&a, &a, w, &n) && !memcmp(&n, &a, sizeof(n)));   /* identical sources */
            for (int i = 0; i < 12; i++)                                         /* between the two, every value */
                CHECK((m.look.sat[i] - a.look.sat[i]) * (m.look.sat[i] - b.look.sat[i]) <= 0);
            for (int e = RX_HALATION; e <= RX_GLOW; e += 3)     /* an effect: on as the larger share has it */
                CHECK((m.x[e] > 0) == ((w > 50 ? b.x[e] : a.x[e]) > 0) &&
                      m.x[e] <= (a.x[e] > b.x[e] ? a.x[e] : b.x[e]));
            if (!rx_wb_kelvin(a.x[RX_WB], 0) || !rx_wb_kelvin(b.x[RX_WB], 0))   /* the mode: the larger share's */
                CHECK(m.x[RX_WB] == (w > 50 ? b.x[RX_WB] : a.x[RX_WB]));
        }
    }
    /* a recipe without a WB shift blends as no shift */
    fill(&a, 2, "A");
    fill(&b, 3, "B");
    CHECK(!a.look.wb_on && b.look.wb_on && b.look.wb_ab == -4);
    CHECK(!recipe_mix(&a, &b, 50, &m) && m.look.wb_on == 1 && m.look.wb_ab == -2);
    /* round 21: the grain type is chosen - the recipe with grain, both: the larger share (a tie: A) */
    fill(&a, 2, "A");
    fill(&b, 3, "B");
    a.x[RX_GRAIN] = 2; a.x[RX_GRAIN_TYPE] = 3;
    b.x[RX_GRAIN] = 1; b.x[RX_GRAIN_TYPE] = 9;
    CHECK(!recipe_mix(&a, &b, 50, &m) && m.x[RX_GRAIN_TYPE] == 3);
    CHECK(!recipe_mix(&a, &b, 51, &m) && m.x[RX_GRAIN_TYPE] == 9);
    b.x[RX_GRAIN] = 0;
    CHECK(!recipe_mix(&a, &b, 80, &m) && m.x[RX_GRAIN_TYPE] == 3);
    a.x[RX_GRAIN] = 0; b.x[RX_GRAIN] = 1;
    CHECK(!recipe_mix(&a, &b, 20, &m) && m.x[RX_GRAIN_TYPE] == 9);
    fill(&a, 2, "A");
    fill(&b, 3, "B");
    /* the stills Sharpness blends on its own, the cell stays -2..2 */
    a.v[EV_SHARP] = -5; a.look.sharpness = -2;
    b.v[EV_SHARP] = 1; b.look.sharpness = 1;
    CHECK(!recipe_mix(&a, &b, 25, &m) && m.v[EV_SHARP] == -3 && m.look.sharpness == -1);
    CHECK(!recipe_mix(&a, &b, 10, &m) && m.v[EV_SHARP] == -4 && m.look.sharpness == -2);
    /* tints across sector 11 -> 0 inside a recipe; a tint off keeps the other's colour */
    a.v[EV_TINTS] = 11; a.v[EV_TINTS + 1] = 6;
    b.v[EV_TINTS] = 1; b.v[EV_TINTS + 1] = 6;
    a.v[EV_TINTS + 2] = 4; a.v[EV_TINTS + 3] = 0;
    b.v[EV_TINTS + 2] = 8; b.v[EV_TINTS + 3] = 10;
    CHECK(!recipe_mix(&a, &b, 50, &m) && m.v[EV_TINTS] == 0 && m.v[EV_TINTS + 1] == 6);
    CHECK(m.v[EV_TINTS + 2] == 8 && m.v[EV_TINTS + 3] == 5);
    /* refusals: out of range sources, bad shares, no output */
    n = a;
    n.look.sat[3] = 6;
    CHECK(recipe_mix(&n, &b, 50, &m) == -1 && recipe_check(&n));
    n = a;
    n.v[EV_TINTS + 4] = 12;
    CHECK(recipe_mix(&a, &n, 50, &m) == -1);
    CHECK(recipe_mix(&a, &b, -1, &m) == -1 && recipe_mix(&a, &b, 101, &m) == -1 && recipe_mix(&a, &b, 50, 0) == -1);
    /* the freeform curve: the shared vectors, then its rules */
    {
        struct rx_curve ca, cb, co;
        u16 nodes[256], cam[256];
        for (int i = 0; i < N(rc_eval_vectors); i++) {
            const int *v = rc_eval_vectors[i];
            memset(&ca, 0, sizeof(ca));
            ca.n = (u8)v[0];
            for (int k = 0; k < 16; k++)
                ca.pt[k] = (u8)v[1 + k];
            CHECK(!rc_check(&ca) && rc_eval(&ca, v[17]) == v[18]);
        }
        for (int i = 0; i < N(rc_mix_vectors); i++) {
            const int *v = rc_mix_vectors[i];
            memset(&ca, 0, sizeof(ca));
            memset(&cb, 0, sizeof(cb));
            ca.n = (u8)v[0];
            cb.n = (u8)v[17];
            for (int k = 0; k < 16; k++) {
                ca.pt[k] = (u8)v[1 + k];
                cb.pt[k] = (u8)v[18 + k];
            }
            rc_mix(&ca, &cb, v[34], &co);
            CHECK(co.n == v[35]);
            for (int k = 0; k < 16; k++)
                CHECK(co.pt[k] == v[36 + k]);
        }
        /* none: the straight line, the camera's tone unchanged */
        memset(&ca, 0, sizeof(ca));
        CHECK(rc_identity(&ca) && rc_eval(&ca, 517) == 517);
        for (int i = 0; i < 256; i++)
            cam[i] = (u16)(i * 3 + 100 > 1023 ? 1023 : i * 3 + 100);
        rc_nodes(&ca, cam, nodes);
        CHECK(!memcmp(nodes, cam, sizeof(nodes)));
        rc_nodes(&ca, 0, nodes);
        CHECK(nodes[0] == 0 && nodes[255] == 1023 && nodes[128] == 514);
        /* checks: 1 point, 9 points, a falling input are refused; the ends are free */
        ca.n = 1;
        CHECK(rc_check(&ca));
        ca.n = 9;
        CHECK(rc_check(&ca));
        ca.n = 3;
        ca.pt[0] = 10; ca.pt[2] = 200; ca.pt[4] = 200;
        CHECK(rc_check(&ca));
        ca.pt[4] = 201;
        CHECK(!rc_check(&ca));
        /* through every point, flat past the ends, monotone where the points rise (within one 10-bit step: the
         * integer cubic's rounding), held in 0..1023 */
        ca.n = 4;
        ca.pt[0] = 16; ca.pt[1] = 30; ca.pt[2] = 90; ca.pt[3] = 60; ca.pt[4] = 160; ca.pt[5] = 200; ca.pt[6] = 240; ca.pt[7] = 250;
        for (int k = 0; k < 4; k++)
            CHECK(rc_eval(&ca, rc_lin(ca.pt[2 * k])) == rc_lin(ca.pt[2 * k + 1]));
        CHECK(rc_eval(&ca, 0) == rc_lin(30) && rc_eval(&ca, 1023) == rc_lin(250));
        for (int x = 1; x < 1024; x++)
            CHECK(rc_eval(&ca, x) >= rc_eval(&ca, x - 1) - 1);
        /* a steep S: no overshoot past the outputs' range */
        ca.n = 4;
        ca.pt[0] = 0; ca.pt[1] = 0; ca.pt[2] = 100; ca.pt[3] = 5; ca.pt[4] = 110; ca.pt[5] = 250; ca.pt[6] = 255; ca.pt[7] = 255;
        for (int x = 0; x < 1024; x++)
            CHECK(rc_eval(&ca, x) >= 0 && rc_eval(&ca, x) <= 1023 && (!x || rc_eval(&ca, x) >= rc_eval(&ca, x - 1) - 1));
        /* over the camera's tone: node i is the curve at the camera's value */
        rc_nodes(&ca, cam, nodes);
        for (int i = 0; i < 256; i++)
            CHECK(nodes[i] == rc_eval(&ca, cam[i]));
        /* the points round-trip 8 -> 10 -> 8 bits, so mixing a curve with itself gives it back */
        for (int v = 0; v < 256; v++)
            CHECK((rc_lin(v) * 255 + 511) / 1023 == v);
        /* the straight line from both: none */
        cb.n = 2;
        cb.pt[0] = 0; cb.pt[1] = 0; cb.pt[2] = 255; cb.pt[3] = 255;
        rc_mix(&cb, &cb, 50, &co);
        CHECK(co.n == 0);
        /* a recipe's curve out of range makes the recipe out of range */
        fill(&a, 4, "A");
        CHECK(a.curve.n && !recipe_check(&a));
        a.curve.pt[2] = a.curve.pt[0];
        CHECK(recipe_check(&a) && recipe_mix(&a, &b, 50, &m) == -1);
    }
    if (failed)
        return 1;
    puts("ok");
    return 0;
}
