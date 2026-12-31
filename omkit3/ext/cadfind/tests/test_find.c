/* CADFIND host test: the boxes against the network's decoding worked out in floating point, the choice of the subject from
 * pass to pass, the display's registers, the list's sizes. Prints "ok" */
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
#include "../model.h"
#include "../probe.h"

#define fabs(v) ((v) < 0 ? -(v) : (v))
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

static void test_boxes(void)
{
    find_box b[FIND_BOXES];
    s32 top;
    u32 n, i;

    quiet();
    CHECK(find_boxes(&head, net.b, FIND_KEEP, b, &top) == 0 && top < FIND_KEEP);
    put(1, 10, 5, 2.0, 0.25, -0.25, 2, 1.5);          /* 64 x 36 round (172, 84) */
    put(1, 11, 5, 1.0, -0.75, -0.25, 2, 1.5);         /* the same one, seen by its neighbour */
    put(0, 21, 10, 2.5, 0, 0, 2.8, 2.1);              /* and by the finer map, better */
    put(2, 12, 8, 0.5, 0, 0, 1, 1);                   /* another one, 32 x 32 round (400, 272) */
    put(0, 3, 3, -0.6, 0, 0, 2, 2);                   /* good enough to go on with, not to start with */
    n = find_boxes(&head, net.b, FIND_KEEP, b, &top);
    CHECK(n == 3 && abs(top - 0x28000) < 200);
    CHECK(abs(b[0].x - 172 * 16) < 4 && abs(b[0].y - 84 * 16) < 4 && abs(b[0].w - 1003) < 16);
    CHECK(abs(b[1].x - 400 * 16) < 4 && abs(b[1].y - 272 * 16) < 4 && b[1].score < b[0].score && b[2].score < b[1].score);
    quiet();
    for (i = 0; i < 40; i++)                /* more than are kept: the best, in order */
        put(0, 1 + (i % 10) * 6, 2 + i / 10 * 10, 0.1 + ((i * 7) % 40) * 0.05, 0, 0, 1.5, 1.5);
    n = find_boxes(&head, net.b, FIND_KEEP, b, &top);
    CHECK(n == FIND_BOXES);
    for (i = 0; i < n; i++)
        CHECK(fabs(b[i].score / 65536.0 - (0.1 + (39 - i) * 0.05)) < 0.01);
}

static find_box box(double s, s32 x, s32 y, s32 w, s32 h)
{
    find_box b;

    b.score = (s32)(s * 65536), b.x = x * 16, b.y = y * 16, b.w = w * 16, b.h = h * 16;
    return b;
}

static void test_follow(void)
{
    find_subject s;
    find_box b[2];
    find_frame f;
    u32 i;

    memset(&s, 0, sizeof(s));
    b[0] = box(-0.5, 100, 100, 60, 40);
    CHECK(!find_follow(&s, b, 1) && !s.on);           /* not good enough for a new one */
    b[0] = box(0.7, 100, 100, 60, 40);
    CHECK(find_follow(&s, b, 1) && s.on && s.box.x == 1600);
    b[0] = box(3, 300, 200, 60, 40), b[1] = box(-0.5, 110, 104, 64, 40);
    CHECK(find_follow(&s, b, 2) && s.box.x == 110 * 16 && s.box.w == 62 * 16);     /* it stays with its own, though weaker */
    b[1] = box(0.2, 200, 104, 60, 40);
    for (i = 1; i < FIND_LOST_PASSES; i++)
        CHECK(!find_follow(&s, b, 2) && s.on && s.box.x == 110 * 16 && s.lost == i);
    CHECK(find_follow(&s, b, 2) && s.box.x == 300 * 16 && !s.lost);     /* lost: the best one there is */
    CHECK(!find_follow(&s, b, 0) && s.lost == 1);
    f = find_to_frame(&s.box);
    CHECK(f.x >= 374 && f.x <= 375 && f.y >= 249 && f.y <= 250 && f.w >= 74 && f.w <= 76 && f.h >= 49 && f.h <= 51);
    b[0] = box(1, 508, 2, 40, 30);
    f = find_to_frame(b);
    CHECK(f.x + f.w / 2 <= 636 && f.y - f.h / 2 >= 3 && f.w >= 16 && f.h >= 16);
}

static void test_head(void)
{
    find_head h = head;

    CHECK(sizeof(find_map) == 36 && sizeof(find_eyes) == 20 && sizeof(find_head) == 32 + FIND_HEADS * 36 + 20 + 12 + 8 && !find_head_bad(&head, 512, 384));
    h.magic[1] = 'x';
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.map[2].at = MEM - 64;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    h = head, h.picture += 64;
    CHECK(find_head_bad(&h, 512, 384) != 0);
    CHECK(find_head_bad(&head, 480, 384) != 0);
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

static void test_eyes(void)
{
    find_head h;
    find_box b = box(2, 200, 160, 80, 48), edge = box(2, 505, 380, 60, 60);     /* 160..240, 136..184; past the corner */
    find_frame f;
    s32 x = 0, y = 0;
    u32 i, k;

    memset(&net, 0, sizeof(net));
    CHECK(!find_eye(&head, net.b, &b, &x, &y));       /* a detector without eyes */
    memcpy(head.eyes.magic, "EYE1", 4);
    head.eyes.map = 0;
    for (k = 0; k < 3; k++)
        head.eyes.unit[k] = (1 << 24) / (900 + 700 * (s32)k);
    CHECK(!find_head_bad(&head, 512, 384));
    for (k = 0; k < head.map[0].rows; k++)
        for (i = 0; i < head.map[0].cols; i++)
            eye(i, k, -5, 0, 0);
    CHECK(!find_eye(&head, net.b, &b, &x, &y));
    eye(40, 20, 6, 0, 0);                             /* another bird's, better */
    eye(22, 18, -0.9, 0, 0);                          /* 29 %: not enough */
    CHECK(!find_eye(&head, net.b, &b, &x, &y));
    eye(23, 18, -0.8, 0.25, -0.5);
    CHECK(find_eye(&head, net.b, &b, &x, &y) && fabs(x - sixteen(23.75 * 8)) < 3 && fabs(y - sixteen(18 * 8)) < 3);
    eye(20, 17, 3, -2, 0);                            /* the best cell, its place left of the box */
    CHECK(find_eye(&head, net.b, &b, &x, &y) && fabs(x - sixteen(23.75 * 8)) < 3);
    eye(28, 21, 1, 0.5, 0.25);
    CHECK(find_eye(&head, net.b, &b, &x, &y) && fabs(x - sixteen(29 * 8)) < 3 && fabs(y - sixteen(21.75 * 8)) < 3);
    f = find_eye_frame(&b, x, y);
    CHECK(abs(f.x - 290) <= 1 && abs(f.y - 217) <= 1 && f.w >= 16 && f.w <= 18 && f.h >= 16);
    eye(63, 47, 2, 0, 0);
    CHECK(find_eye(&head, net.b, &edge, &x, &y) && fabs(x - sixteen(63.5 * 8)) < 3);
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
    char line[TRIAL_BYTES + 1] = "";
    u32 crc = 0;

    trial_line(line, "passed", 0x0b1fd09fu);
    CHECK(!strcmp(line, "passed 0b1fd09f\r\n"));
    CHECK(trial_is(line, "passed", &crc) && crc == 0x0b1fd09fu && !trial_is(line, "trying", 0));
    line[8] = 'x', crc = 1;
    CHECK(!trial_is(line, "passed", &crc) && crc == 1);
}

/* No site, no region: this extension only reads the firmware and calls it */
int main(void)
{
    make_head();
    test_head();
    test_eyes();
    test_check();
    test_layers();
    test_cells();
    test_boxes();
    test_follow();
    test_view();
    test_models();
    test_trial();
    test_probe();
    if (!failed)
        puts("ok");
    return failed != 0;
}
