/* CADFIND host test: the subject in the camera's own controls (panel.h): values, press, dial, pictures; the claims'
 * form. Prints "ok" */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "panel.h"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #c); failed = 1; } } while (0)

static u32 names(model_name *m, const char *const *files, u32 n)
{
    u32 i;

    for (i = 0; i < n; i++)
        CHECK(!model_label(files[i], &m[i]));
    return n;
}

static void test_values(void)
{
    static const char *const three[] = {"ANIMAL.BIN", "BIRD.BIN", "CAR.BIN"};
    static const char *const many[] = {"BIRD.BIN", "CAR.BIN", "MOTOR.BIN", "FISH.BIN", "PERSON.BIN", "PLANE.BIN", "TRAIN.BIN"};
    model_name m[MODELS] = {{{0}, {0}}};
    panel_list l;
    u32 n, i, v;

    panel_make(&l, m, 0);
    CHECK(l.n == 1 && panel_step(&l, 0, 1) == 0 && panel_toggle(&l, m, 0, 0) == 0);
    n = names(m, three, 3);
    panel_make(&l, m, n);
    CHECK(l.n == 4 && !memcmp(l.code, "\0\5\4\1", 4) && !memcmp(l.model, "\0\1\2\3", 4));
    for (i = 0; i <= n; i++)
        CHECK(panel_choice(&l, panel_value(m, i)) == i);
    CHECK(panel_choice(&l, 3) == 0);        /* a value not offered: off */
    CHECK(panel_toggle(&l, m, 2, 2) == 0);  /* on: off */
    CHECK(panel_toggle(&l, m, 0, 2) == 4);  /* off: the last one */
    CHECK(panel_toggle(&l, m, 0, 0) == 5);  /* none yet: the first */
    for (i = 0, v = 4; i < 4; i++)
        v = panel_step(&l, v, 1);
    CHECK(v == 4 && panel_step(&l, 0, 0) == 1 && panel_step(&l, 1, 1) == 0 && panel_step(&l, 4, 0) == 5);
    n = names(m, many, 7);
    panel_make(&l, m, n);
    CHECK(l.n == 1 + PANEL_MAX && !memcmp(l.code, "\0\4\1\6\2", 5) && !memcmp(l.model, "\0\1\2\4\6", 5));
    CHECK(panel_choice(&l, panel_value(m, 3)) == 2);        /* chosen in the INI file: shown as its kind */
    CHECK(panel_choice(&l, panel_value(m, 7)) == 0);
}

static void test_pictures(void)
{
    static const u8 ink[3] = {13, 14, 15};
    static u8 cv[80 * 60], back[80 * 60];
    static volatile u8 out[4 + 8 * 80 * 60];
    static const u32 size[][2] = {{80, 60}, {40, 32}, {77, 60}};
    u32 i, k, w, h, n, v, bytes, pass;

    CHECK(ICONS == PANEL_KINDS);
    for (pass = 0; pass < 3; pass++) {
        w = size[pass][0], h = size[pass][1];
        for (v = 1; v <= PANEL_KINDS; v++) {
            memset(cv, 0, sizeof(cv));
            panel_icon(cv, w, 4, 2, v, ink);
            for (i = n = 0; i < w * h; i++)
                n += cv[i] == 13;
            CHECK(n > 120);
            panel_outline(cv, w, h, 1, 4);
            for (i = 0; i < w * h; i++) {   /* next to the sign 7, never bare */
                if (cv[i] < 13)
                    continue;
                k = i % w;
                CHECK(k && k + 1 < w && i >= w && i + w < w * h);
                CHECK(cv[i - 1] && cv[i + 1] && cv[i - w] && cv[i + w] && cv[i - 1] != 9 && cv[i + w] != 9);
            }
            memset((void *)out, 0xee, sizeof(out));
            bytes = panel_bytes(panel_encode(cv, w, h, 0));
            n = panel_encode(cv, w, h, out);
            CHECK(bytes == panel_bytes(n) && out[bytes] == 0xee && !(bytes & 3));
            CHECK(!panel_decode(out, bytes, back, w, h) && !memcmp(cv, back, w * h));
            /* the camera's own stop after the last code's bytes */
            k = 4 + (n - 1) / 5 * 8 + 12 * ((n - 1) % 5) / 8 + 2;
            CHECK(!panel_decode(out, k, back, w, h) && panel_decode(out, k - 1, back, w, h) == -1);
            CHECK(panel_decode(out, bytes, back, w + 1, h) == -1);
        }
    }
}

/* The words controls.c changes, each declared once (core refuses one that is not, and a stock value other than declared) */
static void test_claims(void)
{
    char line[256], kind[16];
    u32 a, v, words = 0, jumps = 0, seen[128], i;
    FILE *f = fopen(CLAIMS, "r");

    CHECK(f != 0);
    while (f && fgets(line, sizeof(line), f)) {
        if (line[0] == '#')
            continue;
        CHECK(sscanf(line, "%15s %x %x", kind, &a, &v) >= 2);
        if (!strcmp(kind, "memory"))
            continue;
        if (!strcmp(kind, "jump")) {            /* main.c's: the frames; the arrow pad and the sign */
            CHECK(a == 0x60cc24b0u || a == 0x60cc1e28u || a == 0x606ddbdau || a == 0x606dd655u || a == 0x60d3c1d5u || a == 0x60ebac74u);
            jumps++;
            continue;
        }
        CHECK(!strcmp(kind, "word") && !(a & 3) && words < 128);
        for (i = 0; i < words; i++)
            CHECK(seen[i] != a);
        seen[words++] = a;
    }
    CHECK(words == 4 + 2 * 8 + 5 + 3 * 5 + 5 + 1 && jumps == 6);
    if (f)
        fclose(f);
}

int main(void)
{
    test_values();
    test_pictures();
    test_claims();
    if (!failed)
        puts("ok");
    return failed != 0;
}
