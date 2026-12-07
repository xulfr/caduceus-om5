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
    if (failed)
        return 1;
    puts("ok");
    return 0;
}
