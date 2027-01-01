/* CADFIND host test: the boxes against the network's decoding worked out in floating point, the choice of the subject from
 * pass to pass, the display's registers, the list's sizes. Prints "ok" */
#define fabs(v) __builtin_fabs(v)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "omk_types.h"

static u32 reg[0x100], displays, shown;
static volatile u32 *model(u32 a)
{
    if (a == 0xa26df254u)
        return &displays;
    if (a == 0xa26df38cu)
        return &shown;
    if (a >= 0x9c000000u && a < 0x9c000400u && !(a & 3))
        return &reg[(a - 0x9c000000u) / 4];
    printf("address %x outside the model\n", a);
    exit(1);
}
#define FW(a) model(a)
#include "../view.h"
#include "../find.h"
#include "../label.h"
#include "../marks.h"
#include "../model.h"
#include "../probe.h"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failed++; } } while (0)

static u32 seed = 1;
static u32 rnd(void)
{
    seed = seed * 1103515245u + 12345u;
    return seed >> 8;
}

#define MEM 0x100000u
static union { u8 b[MEM]; s16 h[MEM / 2]; u32 w[MEM / 4]; } net;
static find_head head;

static void make_head(void)
{
    static const u16 cell[3] = {8, 16, 32};
    u32 i, k, at = 0x1000;

    memset(&head, 0, sizeof(head));
    memcpy(head.magic, "BIRD", 4);
    head.version = 1;
    head.heads = 3;
    head.memory = MEM;
    head.blob = 0x1000;
    head.picture = MEM - 512 * 384 * 4;
    head.width = 512;
    head.height = 384;
    for (i = 0; i < 3; i++) {
        find_map *m = &head.map[i];

        m->at = at;
        m->cell = cell[i];
        m->cols = (u16)(512 / cell[i]);
        m->rows = (u16)(384 / cell[i]);
        m->channels = 8;
        m->vectors = (u16)(m->cols > 32 ? 2 : 1);
        for (k = 0; k < 5; k++)
            m->unit[k] = (s32)((1 << 24) / (700.0 + 813.0 * k + 97.0 * i));
        at += m->rows * 8u * m->vectors * 64u;
    }
}

static s16 *value(u32 i, u32 c, u32 x, u32 y)
{
    const find_map *m = &head.map[i];

    return &net.h[m->at / 2 + (y * m->channels + c) * m->vectors * 32u + x];
}

static double real(u32 i, u32 c, u32 x, u32 y)
{
    return *value(i, c, x, y) * (double)head.map[i].unit[c] / (1 << 24);
}

static double clampd(double v, double lim)
{
    return v > lim ? lim : v < -lim ? -lim : v;
}

static void quiet(void)
{
    u32 i, x, y;

    for (i = 0; i < 3; i++)
        for (y = 0; y < head.map[i].rows; y++)
            for (x = 0; x < head.map[i].cols; x++)
                *value(i, 0, x, y) = (s16)(-6000 - (s32)(rnd() % 20000));
}

static void put(u32 i, u32 x, u32 y, double score, double dx, double dy, double w, double h)
{
    double v[5];
    u32 k;

    v[0] = score, v[1] = dx, v[2] = dy, v[3] = w, v[4] = h;
    for (k = 0; k < 5; k++)
        *value(i, k, x, y) = (s16)(v[k] * (1 << 24) / head.map[i].unit[k] + (v[k] < 0 ? -0.5 : 0.5));
}

static void test_cells(void)
{
    u32 t, k;

    for (t = 0; t < 20000; t++) {
        u32 i = rnd() % 3, x = rnd() % head.map[i].cols, y = rnd() % head.map[i].rows;
        const find_map *m = &head.map[i];
        double cell = m->cell, w, h;
        find_box b;

        for (k = 0; k < 5; k++)
            *value(i, k, x, y) = (s16)rnd();
        b = find_cell(m, (const volatile s16 *)(net.b + m->at), x, y, 0);
        w = clampd(real(i, 3, x, y), 12);
        h = clampd(real(i, 4, x, y), 12);
        CHECK(fabs(b.x / 16.0 - (x + 0.5 + clampd(real(i, 1, x, y), 16)) * cell) < 0.1 * cell / 8 + 0.1);
        CHECK(fabs(b.y / 16.0 - (y + 0.5 + clampd(real(i, 2, x, y), 16)) * cell) < 0.1 * cell / 8 + 0.1);
        CHECK(fabs(b.w / 16.0 - w * w * cell) < 0.1 * cell + 0.1);
        CHECK(fabs(b.h / 16.0 - h * h * cell) < 0.1 * cell + 0.1);
        CHECK(fabs(find_real(*value(i, 0, x, y), m->unit[0]) / 65536.0 - real(i, 0, x, y)) < 0.01);
        if (failed)
            return;
    }
}

static find_pool pool;
static void test_boxes(void)
{
    find_box b[FIND_BOXES];
    double p = 0.880797, q = 0.731059, want;
    s32 top;
    u32 n, i;

    quiet();
    CHECK(find_boxes(&head, net.b, FIND_KEEP, &pool, b, &top) == 0 && !pool.cells);
    put(1, 10, 5, 2.0, 0.25, -0.25, 2, 1.5);          /* 64 x 36 round (172, 84) */
    put(1, 11, 5, 1.0, -0.25, -0.25, 2, 1.5);         /* the same one, seen by its neighbour 8 further right */
    put(2, 12, 8, 0.5, 0, 0, 1, 1);                   /* another one, 32 x 32 round (400, 272) */
    put(0, 3, 3, -0.1, 0, 0, 2, 2);                   /* good enough to go on with, not to start with */
    n = find_boxes(&head, net.b, FIND_KEEP, &pool, b, &top);
    want = 172 + 8 * q * q / (p * p + q * q);
    CHECK(n == 3 && abs(top - 0x20000) < 200 && pool.cells == 4);
    CHECK(fabs(b[0].x / 16.0 - want) < 0.4 && abs(b[0].y - 84 * 16) < 4 && abs(b[0].w - 1024) < 16);
    CHECK(abs(b[1].x - 400 * 16) < 4 && abs(b[1].y - 272 * 16) < 4 && b[1].score < b[0].score && b[2].score < b[1].score);
    quiet();
    for (i = 0; i < 40; i++)                /* more than are kept: the best, in order */
        put(0, 1 + (i % 10) * 6, 2 + i / 10 * 10, 0.1 + ((i * 7) % 40) * 0.05, 0, 0, 1.5, 1.5);
    n = find_boxes(&head, net.b, FIND_KEEP, &pool, b, &top);
    CHECK(n == FIND_BOXES);
    for (i = 0; i < n; i++)
        CHECK(fabs(b[i].score / 65536.0 - (0.1 + (39 - i) * 0.05)) < 0.01);
    for (i = 0; i < 48 * 64; i++)           /* more cells than there is room for: the best stay */
        put(0, i % 64, i / 64, -2 + (i * 7 % 3072) * 0.001, 0, 0, 1, 1);
    find_collect(&head, net.b, &pool);
    CHECK(pool.cells == FIND_CELLS);
    for (i = 0; i < pool.cells; i++)
        CHECK(pool.cell[i].score / 65536.0 > -2 + (3072 - (int)FIND_CELLS) * 0.001 - 0.01);
}

static find_box box(double s, s32 x, s32 y, s32 w, s32 h)
{
    find_box b;

    b.score = (s32)(s * 65536), b.x = x * 16, b.y = y * 16, b.w = w * 16, b.h = h * 16;
    return b;
}

#define MID 256 * 16, 192 * 16
static void test_follow(void)
{
    find_subject s;
    find_box b[3];
    u32 i;

    memset(&s, 0, sizeof(s));
    b[0] = box(-0.2, 250, 190, 60, 40);
    for (i = 0; i < 4; i++)
        CHECK(!find_follow(&s, b, 1, MID, 0, 1) && !s.on);      /* not good enough for a new one */
    b[0] = box(0.7, 100, 100, 60, 40);
    CHECK(find_value(&b[0], MID) < 0);
    b[0] = box(0.7, 230, 180, 60, 40);
    CHECK(!find_follow(&s, b, 1, MID, 0, 1) && !s.on);           /* one pass is not enough */
    b[1] = box(0.9, 310, 240, 60, 40);
    CHECK(!find_follow(&s, b + 1, 1, MID, 0, 1) && !s.on);       /* nor one here and one there */
    CHECK(!find_follow(&s, b, 1, MID, 0, 1) && find_follow(&s, b, 1, MID, 0, 1) && s.on && s.box.x == 230 * 16);

    memset(&s, 0, sizeof(s));                                   /* two: the better one at the side, the other in the middle */
    b[0] = box(1.2, 60, 60, 80, 60), b[1] = box(0.6, 250, 200, 80, 60);
    CHECK(!find_follow(&s, b, 2, MID, 0, 1) && find_follow(&s, b, 2, MID, 0, 1) && s.box.x == 250 * 16);
    CHECK(s.others == 1 && s.other[0].x == 60 * 16);
    find_follow(&s, b, 0, MID, 0, 0);
    CHECK(s.others == 1);                                       /* a closer look says nothing of the others */
    memset(&s, 0, sizeof(s));                                   /* and with the AF target over the first */
    CHECK(!find_follow(&s, b, 2, 60 * 16, 60 * 16, 0, 1) && find_follow(&s, b, 2, 60 * 16, 60 * 16, 0, 1) && s.box.x == 60 * 16);

    for (i = 0; i < 10; i++)                                    /* held: it stays, however much better the other is */
        CHECK(find_follow(&s, b, 2, MID, 1, 1) && s.box.x == 60 * 16);
    for (i = 1; i < FIND_SWITCH; i++)                           /* not held: the target moved to the other */
        CHECK(find_follow(&s, b, 2, MID, 0, 1) && s.box.x == 60 * 16);
    CHECK(find_follow(&s, b, 2, MID, 0, 1) && s.box.x == 250 * 16);

    memset(&s, 0, sizeof(s));                                   /* an eagle, and a box round everything that came first */
    b[0] = box(0.4, 256, 192, 480, 360), b[1] = box(1.5, 280, 200, 90, 60);
    CHECK(!find_follow(&s, b, 1, MID, 0, 1) && find_follow(&s, b, 1, MID, 0, 1) && s.box.w == 480 * 16);
    for (i = 1; i < FIND_SWITCH; i++)
        CHECK(find_follow(&s, b, 2, MID, 1, 1) && s.box.w == 480 * 16 && !s.others);
    CHECK(find_follow(&s, b, 2, MID, 1, 1) && s.box.w == 90 * 16 && !s.others);     /* the same animal: held or not */

    for (i = 1; i < FIND_LOST_PASSES; i++)
        CHECK(!find_follow(&s, b, 0, MID, 0, 1) && s.on && s.lost == i);
    CHECK(!find_follow(&s, b, 0, MID, 0, 1) && !s.on);
    find_follow(&s, b + 1, 1, MID, 0, 1), find_follow(&s, b + 1, 1, MID, 0, 1);
    CHECK(s.on);
    for (i = 1; i < FIND_HELD_PASSES; i++)                      /* behind a branch while the camera focuses on it */
        CHECK(!find_follow(&s, b, 0, MID, 1, 1) && s.on);
    b[0] = box(0.5, 200, 200, 80, 60);                          /* and out again further on */
    CHECK(find_follow(&s, b, 1, MID, 1, 1) && s.on && s.box.x == 200 * 16 && !s.lost);
}

/* The photographer's lock: what it takes, what it holds on to, the dial, a pause, its end */
static void test_lock(void)
{
    find_subject s;
    find_box b[4], a[3];
    u32 i;

    memset(&s, 0, sizeof(s));
    CHECK(!find_lock(&s, MID) && !s.on && !find_step(&s, MID, 1, 0) && !s.locked);     /* nothing there */
    b[0] = box(0.5, 60, 60, 40, 30), b[1] = box(0.5, 460, 330, 40, 30), b[2] = box(0.5, 60, 330, 40, 30);
    for (i = 0; i < 3; i++)
        CHECK(!find_follow(&s, b, 3, MID, 0, 1) && !s.on);          /* all too far from the target for a frame */
    CHECK(s.others == 3 && find_lock(&s, 440 * 16, 300 * 16) && s.on && s.locked && s.box.x == 460 * 16 && s.others == 2);

    memset(&s, 0, sizeof(s));                                   /* four in a row, the second one is the subject */
    b[0] = box(0.7, 100, 200, 60, 40), b[1] = box(0.9, 220, 200, 60, 40), b[2] = box(1.4, 330, 200, 60, 40), b[3] = box(0.7, 440, 200, 60, 40);
    find_follow(&s, b, 4, 220 * 16, 200 * 16, 0, 1), find_follow(&s, b, 4, 220 * 16, 200 * 16, 0, 1);
    CHECK(s.on && !s.locked && s.box.x == 220 * 16 && s.others == 3);
    CHECK(find_lock(&s, MID) && s.box.x == 220 * 16);            /* the white one, wherever the target is */
    for (i = 0; i < 20; i++)
        CHECK(find_follow(&s, b, 4, 330 * 16, 200 * 16, 0, 1) && s.box.x == 220 * 16);
    CHECK(find_step(&s, MID, 1, 0) && s.box.x == 330 * 16 && s.locked && s.others == 3);
    CHECK(find_step(&s, MID, 1, 0) && s.box.x == 440 * 16);
    CHECK(find_step(&s, MID, 1, 0) && s.box.x == 100 * 16);        /* round */
    CHECK(find_step(&s, MID, 0, 0) && s.box.x == 440 * 16);
    CHECK(find_step(&s, MID, 0, 0) && s.box.x == 330 * 16);
    CHECK(find_step(&s, MID, 0, 0) && s.box.x == 220 * 16 && s.others == 3);
    b[0].y = 212 * 16, b[3].y = 188 * 16;                       /* up and down: from the top, then from the left */
    find_follow(&s, b, 4, MID, 0, 1);
    CHECK(find_step(&s, MID, 1, 1) && s.box.x == 330 * 16 && find_step(&s, MID, 1, 1) && s.box.x == 100 * 16);
    CHECK(find_step(&s, MID, 1, 1) && s.box.x == 440 * 16 && find_step(&s, MID, 1, 1) && s.box.x == 220 * 16);
    CHECK(find_step(&s, MID, 0, 1) && s.box.x == 440 * 16 && find_step(&s, MID, 1, 1) && s.box.x == 220 * 16 && s.locked);
    b[0].y = b[3].y = 200 * 16;
    find_follow(&s, b, 4, MID, 0, 1);
    CHECK(find_follow(&s, b, 4, MID, 0, 1) && s.box.x == 220 * 16 && s.others == 3);

    a[0] = b[0], a[1] = b[2], a[2] = b[3];                      /* gone: the ones beside it are not it, though near and alike */
    for (i = 1; i < FIND_HELD_PASSES; i++)
        CHECK(!find_follow(&s, a, 3, MID, 0, 1) && s.on && s.locked && s.box.x == 220 * 16 && s.lost == i);
    a[1] = box(0.4, 235, 190, 60, 40);                          /* and back */
    CHECK(find_follow(&s, a, 2, MID, 0, 1) && s.locked && !s.lost && s.box.x == 235 * 16);

    a[0] = box(0.5, 238, 192, 58, 42), a[1] = box(2.5, 262, 200, 60, 40);       /* a better one that covers a part of it */
    CHECK(find_follow(&s, a, 2, MID, 0, 1) && s.box.x < 240 * 16);

    s.others = 0;                                               /* a photo is taken; it has gone on a little meanwhile */
    find_pause(&s);
    CHECK(s.on && s.locked);
    a[0] = box(0.5, 290, 180, 60, 40), a[1] = box(0.9, 300, 260, 60, 40);
    CHECK(find_follow(&s, a, 2, MID, 0, 1) && s.box.x == 290 * 16);

    for (i = 0; i < FIND_HELD_PASSES; i++)                      /* lost: the lock ends, and the next subject has none */
        CHECK(!find_follow(&s, a, 0, MID, 0, 1));
    CHECK(!s.on && !s.locked);
    find_follow(&s, b + 1, 1, MID, 0, 1), find_follow(&s, b + 1, 1, MID, 0, 1);
    CHECK(s.on && !s.locked);
    find_pause(&s);
    CHECK(!s.on);
}

static void test_label(void)
{
    static u8 p[448 * 240 + 1];
    static const int at[][2] = {{100, 100}, {0, 0}, {447, 5}, {440, 239}, {65535, 65535}, {30, 12}};
    u32 k;

    for (k = 0; k < sizeof(at) / sizeof(at[0]); k++) {
        int x, y, x0 = 999, y0 = 999, x1 = -1, y1 = -1, n = 0;

        memset(p, 0, sizeof(p));
        label_draw(p, 448, 360, 200, at[k][0], at[k][1], 4, LABEL_BLACK);
        for (y = 0; y < 240; y++)
            for (x = 0; x < 448; x++) {
                u8 v = p[y * 448 + x];

                if (!v)
                    continue;
                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
                n += v == 4;
                CHECK(v == 4 || v == 1);
            }
        CHECK(n > 90 && x1 < 360 && y1 < 200 && x1 - x0 == LABEL_W - 1 && y1 - y0 == LABEL_H_ - 1);
        if (!k || k == 5)
            CHECK(x0 == at[k][0] && y1 == at[k][1] - 2);
    }
    label_draw(p, 448, 20, 200, 0, 0, 4, LABEL_BLACK);                       /* no room: nothing, and no write outside */
    CHECK(!p[448 * 240]);
}

/* Each mark outside its corner, none of the frame's own pixels, inside the surface, and gone in colour 0 */
static void test_marks(void)
{
    static u8 p[448 * 240 + 1];
    static const int at[][5] = {{100, 100, 40, 30, 4 * 28}, {100, 100, 9, 9, 4 * 12}, {0, 0, 40, 30, 52}, {330, 180, 40, 30, 28},
                                {-5, 230, 20, 20, 0}, {65535, 65535, 65535, 65535, 0}, {50, 50, 1, 1, 0}, {50, 50, 0, 9, 0}};
    u32 k;

    for (k = 0; k < sizeof(at) / sizeof(at[0]); k++) {
        int x, y, n = 0, fx = at[k][0], fy = at[k][1], w = at[k][2], h = at[k][3];

        memset(p, 0, sizeof(p));
        marks_draw(p, 448, 360, 200, fx, fy, w, h, 4);
        for (y = 0; y < 240; y++)
            for (x = 0; x < 448; x++)
                if (p[y * 448 + x]) {
                    n++;
                    CHECK(p[y * 448 + x] == 4 && x < 360 && y < 200 && (x < fx || x >= fx + w || y < fy || y >= fy + h));
                    CHECK(x >= fx - 2 && x < fx + w + 2 && y >= fy - 2 && y < fy + h + 2);
                }
        CHECK(k > 3 || n == at[k][4]);
        CHECK(k || (p[98 * 448 + 98] && p[98 * 448 + 105] && !p[98 * 448 + 106] && p[131 * 448 + 141] && p[124 * 448 + 141] && !p[123 * 448 + 141]));
        marks_draw(p, 448, 360, 200, fx, fy, w, h, 0);
        for (n = 0; n < 448 * 240 && !p[n]; n++)
            ;
        CHECK(n == 448 * 240 && !p[n]);
    }
}

/* The others' heads: found, carried along, each its own, and gone after some whole pictures without */
static void test_other_heads(void)
{
    static find_heads h;
    static find_pool p;
    find_box o[2];
    u32 i;

    memset(&h, 0, sizeof(h)), memset(&p, 0, sizeof(p));
    o[0] = box(1, 100, 100, 60, 40), o[1] = box(1, 300, 200, 60, 40);
    p.beak[0] = box(1, 120, 90, 16, 14), p.beak[1] = box(1, 200, 90, 16, 14), p.beaks = 2;
    find_other_heads(&h, &p, o, 2, 1);
    CHECK(h.n == 2 && h.of[0].on && h.of[0].head.x == 120 * 16 && !h.of[1].on);
    CHECK(find_known_head(&h, &o[0]) == &h.of[0].head && !find_known_head(&h, &o[1]));
    p.beaks = 0;
    o[1] = box(1, 108, 104, 60, 40), o[0] = box(1, 300, 200, 60, 40);      /* in another order, and it moved */
    for (i = 0; i < 30; i++)
        find_other_heads(&h, &p, o, 2, 0);                              /* closer looks say nothing about it */
    CHECK(!h.of[0].on && h.of[1].on == FIND_HEAD_PASSES && h.of[1].head.x == 128 * 16 && h.of[1].head.y == 94 * 16);
    for (i = 1; i < FIND_HEAD_PASSES; i++)
        find_other_heads(&h, &p, o, 2, 1);
    CHECK(h.of[1].on == 1);
    find_other_heads(&h, &p, o, 2, 1);
    CHECK(!h.of[1].on);
    find_other_heads(&h, &p, o, 0, 1);
    CHECK(!h.n);
}

static void test_zoom(void)
{
    find_zoom z = {128 * 16, 96 * 16, 0, 0, 512 * 16, 384 * 16};
    find_box b[3];
    s32 x, y;

    b[0] = box(1, 256, 192, 100, 80), b[1] = box(2, 20, 100, 38, 40), b[2] = box(2, 300, 360, 60, 44);
    CHECK(find_zoomed(&z, b, 3) == 1 && b[0].x == 256 * 16 && b[0].y == 192 * 16 && b[0].w == 50 * 16 && b[0].score == 65536 - FIND_ZOOM_LESS);
    z.at_x = z.at_y = 0;                                        /* the picture's own edges cut nothing */
    b[0] = box(2, 20, 20, 38, 38), b[1] = box(1, 500, 100, 24, 40);
    CHECK(find_zoomed(&z, b, 2) == 1 && b[0].x == 160);
    z.at_x = 100 * 16, z.lead_x = 40 * 16;
    x = 60 * 16, y = 10 * 16;
    find_out(&z, &x, &y);
    CHECK(x == 150 * 16 && y == 5 * 16);
}

static void test_reach(void)
{
    find_box b = box(1, 40, 200, 80, 60);                       /* reach 62..578, 60..420 */
    s32 x = 20 * 16, y = 190 * 16, lo = 62 * 16, hi = 578 * 16, up = 60 * 16, dn = 420 * 16;

    CHECK(find_reach(&b, lo, hi, up, dn, &x, &y) && x == lo && y == 190 * 16);
    b.x = 20 * 16;                                              /* 46 at the most: out of reach */
    CHECK(!find_reach(&b, lo, hi, up, dn, &x, &y) || x == lo);
    x = 20 * 16;
    CHECK(!find_reach(&b, lo, hi, up, dn, &x, &y));
    x = 300 * 16;
    CHECK(find_reach(&b, lo, hi, up, dn, &x, &y) && x == 300 * 16);
}

static void test_frames(void)
{
    find_box b = box(1, 300, 200, 60, 40);
    find_frame f = find_to_frame(&b);

    CHECK(f.x >= 374 && f.x <= 375 && f.y >= 249 && f.y <= 250 && f.w >= 74 && f.w <= 76 && f.h >= 49 && f.h <= 51);
    b = box(1, 508, 2, 40, 30);
    f = find_to_frame(&b);
    CHECK(f.x + f.w / 2 <= 636 && f.y - f.h / 2 >= 3 && f.w >= 16 && f.h >= 16);
}

static void test_head(void)
{
    find_head h = head;

    CHECK(sizeof(find_map) == 36 && sizeof(find_eyes) == 20 && sizeof(find_head) == 32 + FIND_HEADS * 36 + 20 + 12 + 8 + 24 + 16 && sizeof(find_head) <= FIND_HEAD_BYTES && (u8 *)&head.beaks - (u8 *)&head == 216 && !find_head_bad(&head, 512, 384));
    h.magic[1] = 'x';
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.map[2].at = MEM - 64;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.picture += 64;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    CHECK(find_head_bad(&head, 480, 384) != 0);
    h = head, h.piece[0] = 1;                                   /* version 1: one run, whatever is there */
    CHECK(find_runs(&h) == 1 && find_run_at(&h, 0) == 0 && !find_head_bad(&h, 512, 384));
    h.version = 2;
    CHECK(find_head_bad(&h, 512, 384) != 0);                    /* no tag */
    memcpy(h.pieces_magic, "SEG1", 4);
    h.piece[1] = 3;
    CHECK(!find_head_bad(&h, 512, 384) && find_runs(&h) == 3 && find_run_at(&h, 1) == 1024 && find_run_at(&h, 2) == 3072);
    h.piece[1] = 1;
    CHECK(find_head_bad(&h, 512, 384) != 0);                    /* not after the one before */
    h.piece[1] = 4;
    CHECK(find_head_bad(&h, 512, 384) != 0);                    /* not in the blob */
}

/* A map of 12 channels: a head's score, place and side; none in a detector without the tag */
static void beak_put(u32 x, u32 y, double score, double dx, double dy, double side)
{
    double v[4];
    u32 k;

    v[0] = score, v[1] = dx, v[2] = dy, v[3] = side;
    for (k = 0; k < 4; k++)
        *value(0, 8 + k, x, y) = (s16)(v[k] * (1 << 24) / head.beaks.unit[k] + (v[k] < 0 ? -0.5 : 0.5));
}

static void test_beaks(void)
{
    find_head keep = head, h;
    find_box b = box(2, 200, 160, 80, 48);                      /* 160..240, 136..184 */
    const find_box *a;
    u32 i, k;

    memset(&net, 0, sizeof(net));
    find_collect_beaks(&head, net.b, &pool);
    CHECK(!pool.beaks && !find_best_beak(&pool, &b));
    memcpy(head.beaks.magic, "HED1", 4);
    for (k = 0; k < 4; k++)
        head.beaks.unit[k] = (1 << 24) / (900 + 500 * (s32)k);
    CHECK(find_head_bad(&head, 512, 384) != 0);                 /* 8 channels: no heads in it */
    head.map[0].channels = 12;
    for (i = 1; i < 3; i++)
        head.map[i].at += 48 * 4 * 128;
    CHECK(!find_head_bad(&head, 512, 384));
    h = head, h.beaks.unit[3] = 0;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.beaks.map = 3;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    for (k = 0; k < 48; k++)
        for (i = 0; i < 64; i++)
            beak_put(i, k, -5, 0, 0, 1);
    beak_put(40, 20, 6, 0, 0, 1);                               /* another bird's, better */
    beak_put(22, 18, -0.9, 0, 0, 1);                            /* 29 %: not enough */
    find_collect_beaks(&head, net.b, &pool);
    CHECK(pool.beaks == 1 && !find_best_beak(&pool, &b));
    beak_put(23, 18, -0.8, 0.25, -0.5, 1.5);                    /* 18 pixels, round (190, 144) */
    beak_put(20, 17, 3, -2, 0, 1);                              /* better, its middle left of the box */
    find_collect_beaks(&head, net.b, &pool);
    a = find_best_beak(&pool, &b);
    CHECK(a && abs(a->x - 190 * 16) < 3 && abs(a->y - 144 * 16) < 3 && abs(a->w - 18 * 16) < 4 && a->w == a->h);
    for (i = 0; i < 64 * 48; i++)                               /* more than there is room for: the best stay */
        beak_put(i % 64, i / 64, 0.001 * (i * 7 % 3072), 0, 0, 1);
    find_collect_beaks(&head, net.b, &pool);
    CHECK(pool.beaks == FIND_HEADS_SEEN);
    for (i = 0; i < pool.beaks; i++)
        CHECK(pool.beak[i].score / 65536.0 > 0.001 * (3072 - (int)FIND_HEADS_SEEN) - 0.01);
    head = keep;
}

static double sixteen(double v)
{
    return v * 16;
}

static void eye(u32 x, u32 y, double score, double dx, double dy)
{
    double v[3];
    u32 k;

    v[0] = score, v[1] = dx, v[2] = dy;
    for (k = 0; k < 3; k++)
        *value(0, 5 + k, x, y) = (s16)(v[k] * (1 << 24) / head.eyes.unit[k] + (v[k] < 0 ? -0.5 : 0.5));
}

static int eye_in(const find_box *b, s32 *x, s32 *y)
{
    const find_spot *e;

    find_collect(&head, net.b, &pool);
    e = find_best_eye(&pool, b, FIND_EYE_LEAST);
    if (e)
        *x = e->x, *y = e->y;
    return e != 0;
}

static void test_eyes(void)
{
    find_head h;
    find_box b = box(2, 200, 160, 80, 48), edge = box(2, 505, 380, 60, 60);     /* 160..240, 136..184; past the corner */
    find_frame f;
    s32 x = 0, y = 0;
    u32 i, k;

    memset(&net, 0, sizeof(net));
    CHECK(!eye_in(&b, &x, &y));       /* a detector without eyes */
    memcpy(head.eyes.magic, "EYE1", 4);
    head.eyes.map = 0;
    for (k = 0; k < 3; k++)
        head.eyes.unit[k] = (1 << 24) / (900 + 700 * (s32)k);
    CHECK(!find_head_bad(&head, 512, 384));
    for (k = 0; k < head.map[0].rows; k++)
        for (i = 0; i < head.map[0].cols; i++)
            eye(i, k, -5, 0, 0);
    CHECK(!eye_in(&b, &x, &y));
    eye(40, 20, 6, 0, 0);                             /* another bird's, better */
    eye(22, 18, -0.9, 0, 0);                          /* 29 %: not enough */
    CHECK(!eye_in(&b, &x, &y));
    eye(23, 18, -0.8, 0.25, -0.5);
    CHECK(eye_in(&b, &x, &y) && fabs(x - sixteen(23.75 * 8)) < 3 && fabs(y - sixteen(18 * 8)) < 3);
    eye(20, 17, 3, -2, 0);                            /* the best cell, its place left of the box */
    CHECK(eye_in(&b, &x, &y) && fabs(x - sixteen(23.75 * 8)) < 3);
    eye(28, 21, 1, 0.5, 0.25);
    CHECK(eye_in(&b, &x, &y) && fabs(x - sixteen(29 * 8)) < 3 && fabs(y - sixteen(21.75 * 8)) < 3);
    f = find_eye_frame(&b, x, y);
    CHECK(abs(f.x - 290) <= 1 && abs(f.y - 217) <= 1 && f.w >= 16 && f.w <= 18 && f.h >= 16);
    eye(63, 47, 2, 0, 0);
    CHECK(eye_in(&edge, &x, &y) && fabs(x - sixteen(63.5 * 8)) < 3);
    h = head, h.eyes.map = 3;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.map[0].channels = 7;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.eyes.unit[2] = 0;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    memset(&head.eyes, 0, sizeof(head.eyes));
}

/* The same picture and number as tools/nn/package.py's: worked out there */
static void test_check(void)
{
    static u32 pix[4];
    u32 i, was;

    find_check_picture(pix, 4, 20261231);
    CHECK(pix[0] == 0xf11ca6 && pix[3] == 0x7514ed);
    for (i = 0; i < MEM / 4; i++)
        net.w[i] = i * 0x01000193u;
    was = find_check_hash(&head, net.b);
    CHECK(was == 0xa9ca6087);
    *value(2, 7, 15, 11) ^= 1;                        /* the last value of all */
    CHECK(find_check_hash(&head, net.b) != was);
    *value(2, 7, 15, 11) ^= 1;
    *value(2, 7, 16, 11) ^= 1;                        /* past the columns: the engine leaves what it likes there */
    CHECK(find_check_hash(&head, net.b) == was);
}

static void test_layers(void)
{
    find_layer l = {0x40, {11, 12, 0, 0}, head.map[2].at, head.map[2].cols, head.map[2].vectors, 0, 0, "far"};
    find_head one = head;
    u32 was[FIND_CUT];

    l.lines = (u32)head.map[2].rows * head.map[2].channels;
    one.map[0] = head.map[2];
    one.heads = 1;
    CHECK(sizeof(find_head) <= FIND_HEAD_BYTES && sizeof(find_layer) == 40 && find_layer_good(&head, &l));
    CHECK(find_hash(FIND_HASH, net.b + l.map, l.lines, l.cols, l.vectors) == find_check_hash(&one, net.b));
    net.w[16] = 0, net.w[17] = 5, net.w[18] = 6;        /* a word of the list that is 0 comes back too */
    find_layer_cut(&l, net.b, was, 0);
    CHECK(net.w[16] == 11 && net.w[17] == 12 && net.w[18] == 6);
    find_layer_cut(&l, net.b, was, 1);
    CHECK(net.w[16] == 0 && net.w[17] == 5 && net.w[18] == 6);
    l.at = head.blob - 12;
    CHECK(!find_layer_good(&head, &l));
    l.at = 0x40, l.map = head.memory - 64;
    CHECK(!find_layer_good(&head, &l));
}

static void lcd(u32 sw, u32 sh, u32 dw, u32 dh)         /* as the firmware's setter works the steps out */
{
    reg[VSC_ON / 4] = 0x20;
    reg[VSC_STRIDE / 4] = 0x3c;
    reg[VSC_AREA_W / 4] = 0x780000 | dw;
    reg[VSC_AREA_H / 4] = dh;
    reg[VSC_SCALE / 4] = 0x11;
    reg[VSC_SCALE / 4 + 1] = ((sw << 12) - 4097) / (dw - 1);
    reg[VSC_SCALE / 4 + 3] = 4 * (((sh - 1) * 1024 + dh - 1) / dh);
    reg[VSC_KIND / 4] = 0x100;
}

static u8 block[FRONT_BYTES];
static void test_view(void)
{
    front_geom g;
    u32 base, i;
    static const u16 s[][4] = {{1280, 960, 640, 480}, {1620, 1080, 720, 480}, {1440, 1080, 1024, 768}, {1920, 1080, 720, 404},
                               {640, 480, 640, 480}, {960, 960, 480, 480}};

    displays = 1, shown = 0xa8001000u;
    CHECK(view_picture() == shown);
    displays = 4;
    CHECK(view_picture() == 0);
    for (i = 0; i < sizeof(s) / sizeof(s[0]); i++) {
        lcd(s[i][0], s[i][1], s[i][2], s[i][3]);
        CHECK(!view_geometry(shown, &g, &base) && base == shown && g.stride == 3840 && !g.x);
        CHECK(abs((int)g.w - s[i][0]) <= 2 && abs((int)g.h - s[i][1]) <= 3 && !front_build(&g, block, FRONT_H_));
        CHECK(g.to_w <= 512 && g.to_h <= 384 && (g.to_w == 512 || g.to_h == 384));
    }
    reg[VSC_OFFSET / 4] = 6;
    CHECK(!view_geometry(shown + 0x20, &g, &base) && g.x == 22 && base == shown);
    reg[VSC_OFFSET / 4] = 0;
    reg[VSC_KIND / 4] = 0x300100;
    CHECK(view_geometry(shown, &g, &base) == -1);
    reg[VSC_KIND / 4] = 0x100, reg[VSC_ON / 4] = 0;
    CHECK(view_geometry(shown, &g, &base) == -1);
}

static void test_models(void)
{
    static const char text[] = "123456781234567";
    model_name m[4];
    u32 w[4];

    memcpy(w, text, 16);
    CHECK(model_crc(w, 2) == 0x9ae0daafu);      /* zlib.crc32(b"12345678") */
    CHECK(!model_label("BIRD.BIN", &m[0]) && !strcmp(m[0].file, "BIRD") && !strcmp(m[0].label, "Birds"));
    CHECK(!model_label("DOG.BIN", &m[1]) && !strcmp(m[1].label, "Dog"));
    CHECK(!model_label("SQUIRREL.BIN", &m[2]) && !strcmp(m[2].file, "SQUIRREL") && !strcmp(m[2].label, "Squirrel"));
    CHECK(model_label("LONGNAMES.BIN", &m[3]) == -1 && model_label(".BIN", &m[3]) == -1);
    CHECK(model_find(m, 3, "DOG") == 2 && !model_find(m, 3, "-") && !model_find(m, 3, "BIRDS") && !model_find(m, 3, "BIR"));
}

static void test_probe(void)
{
    static u32 block[PROBE_OUT / 4 + 0x80];
    const volatile u8 *b = (const volatile u8 *)block;
    u32 w[9], i;

    block[PROBE_OUT / 4] = 1;
    probe_fill((volatile u8 *)block);
    CHECK(!block[PROBE_OUT / 4] && !strcmp(probe_at[3].name, "wait"));
    CHECK(block[0] == probe_at[3].word[1] && block[255] == probe_at[3].word[2]);    /* the emulator read tools/nn/probe.py's */
    memcpy(w, probe_at[1].word, sizeof(w));
    CHECK(!probe_wrong(&probe_at[1], w, b));
    w[2]++;
    CHECK(probe_wrong(&probe_at[1], w, b) == 4 && !(probe_at[1].need & 4));
    CHECK(!strcmp(probe_at[4].name, "lanes"));                /* it copies the first vectors */
    memcpy(w, probe_at[4].word, sizeof(w));
    CHECK(probe_wrong(&probe_at[4], w, b) == 0xff0000);
    for (i = 0; i < 0x80; i++)
        block[PROBE_OUT / 4 + i] = block[i];
    CHECK(!probe_wrong(&probe_at[4], w, b));
}

static void test_trial(void)
{
    char line[TRIAL_LINE + 1] = "", text[TRIAL_BYTES + 1];
    model_trial t, u;
    u32 crc = 0, i, n;

    trial_line(line, "passed", 0x0b1fd09fu);
    CHECK(!strcmp(line, "passed 0b1fd09f\r\n"));
    CHECK(trial_is(line, "passed", &crc) && crc == 0x0b1fd09fu && !trial_is(line, "trying", 0));
    trial_parse(&t, line, TRIAL_LINE);      /* CADFIND 0.7's file */
    CHECK(t.n == 1 && t.passed[0] == 0x0b1fd09fu && !t.trying);
    line[8] = 'x', crc = 1;
    CHECK(!trial_is(line, "passed", &crc) && crc == 1);
    trial_parse(&t, line, TRIAL_LINE);
    CHECK(!t.n && !t.trying);

    trial_pass(&t, 5, 1), trial_pass(&t, 6, 1), trial_pass(&t, 5, 1);
    CHECK(t.n == 2 && trial_passed(&t, 5) && trial_passed(&t, 6) && !trial_passed(&t, 7));
    t.trying = 1, t.crc = 7, t.number = 0x1f;
    memset(text, 0, sizeof(text));
    n = trial_text(&t, text);
    CHECK(n == 68 && !strcmp(text, "passed 00000006\r\npassed 00000005\r\ntrying 00000007\r\nnumber 0000001f\r\n"));
    trial_parse(&u, text, n);
    CHECK(u.n == 2 && u.trying && u.crc == 7 && u.number == 0x1f && trial_passed(&u, 5));
    trial_pass(&u, 6, 0);
    CHECK(u.n == 1 && !trial_passed(&u, 6));
    for (i = 100; i < 120; i++)
        trial_pass(&u, i, 1);
    CHECK(u.n == MODELS && trial_passed(&u, 119) && trial_passed(&u, 112) && !trial_passed(&u, 111));
    u.trying = 1;
    CHECK(trial_text(&u, text) == TRIAL_BYTES);

    /* trial 5 under way: the next start after a switch-off, and after the camera went down (the store then has an older one) */
    t.trying = 1, t.number = 5;
    CHECK(!trial_went_down(&t, trial_ended(&t, 0, 0)) && trial_went_down(&t, 4) && trial_went_down(&t, 0));
    CHECK(trial_went_down(&t, trial_ended(&t, 1, 0)));          /* it failed and never worked here: off */
    CHECK(!trial_went_down(&t, trial_ended(&t, 1, 1)));         /* it failed after it had worked: kept */
    t.trying = 0;
    CHECK(!trial_ended(&t, 0, 1) && !trial_went_down(&t, 0));
}

static void test_crop(void)
{
    /* the camera's frame lines in the viewfinder, 640 x 480: XPan 121..358, 21:9 102..377, 5:4 20..620 */
    static const u32 shape[3][2] = {{65, 24}, {21, 9}, {5, 4}};
    find_box b[4];
    u32 i;

    for (i = 0; i < 3; i++) {
        memset(b, 0, sizeof(b));
        b[0].x = 320 * 64 / 5, b[0].y = (i == 0 ? 116 : i == 1 ? 97 : 5) * 64 / 5, b[0].score = 1;      /* over the line, but in 5:4 */
        b[1].x = 320 * 64 / 5, b[1].y = (i == 0 ? 126 : i == 1 ? 107 : 5) * 64 / 5, b[1].score = 2;
        b[2].x = 10 * 64 / 5, b[2].y = 240 * 64 / 5, b[2].score = 3;
        b[3].x = 630 * 64 / 5, b[3].y = (i == 0 ? 364 : i == 1 ? 383 : 240) * 64 / 5, b[3].score = 4;
        CHECK(find_in_crop(b, 4, shape[i][0], shape[i][1]) == 2);
        CHECK(i == 2 ? b[0].score == 1 && b[1].score == 2 : b[0].score == 2 && b[1].score == 3);
    }
}

int main(void)
{
    make_head();
    test_head();
    test_eyes();
    test_beaks();
    test_check();
    test_layers();
    test_cells();
    test_boxes();
    test_follow();
    test_lock();
    test_label();
    test_marks();
    test_other_heads();
    test_zoom();
    test_reach();
    test_frames();
    test_view();
    test_models();
    test_trial();
    test_crop();
    test_probe();
    if (!failed)
        puts("ok");
    return failed != 0;
}
