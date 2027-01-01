/* photojpg.c and photocol.c on the host: a photo's file, its picture, and its colours under other tables */
#include <stdio.h>
#include <string.h>

#include "../photojpg.c"
#include "omk_photo.h"
#include "../photocol.c"
#include "photo_fixture.h"
#include "photo_noted.h"

static int bad;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad++; } } while (0)

static u8 file[NOTED_MAX];
static u32 file_n = sizeof(photo_file);
static int file_read(void *ctx, u32 at, u8 *buf, u32 n)
{
    (void)ctx;
    if (at >= file_n)
        return 0;
    n = n > file_n - at ? file_n - at : n;
    memcpy(buf, file + at, n);
    return (int)n;
}
static u8 pic[PJ_OUT][PJ_OUT][3];
static u32 lines;
static void line(void *ctx, u32 y, const u8 *rgb, u32 n)
{
    (void)ctx;
    CHECK(y == lines && y < PJ_OUT && n <= PJ_OUT);
    memcpy(pic[y], rgb, 3 * n);
    lines++;
}
static struct pj_dec dec;
static const struct pj_src src = {file_read, 0, sizeof(photo_file)};

static int decode(void)
{
    int k = 0;
    lines = 0;
    dec.out = line;
    while (!pj_step(&dec) && k < 1000)
        k++;
    return k < 1000;
}
static int near_(int x, int y, int r, int g, int b)
{
    int d = 0;
    d += pic[y][x][0] > r ? pic[y][x][0] - r : r - pic[y][x][0];
    d += pic[y][x][1] > g ? pic[y][x][1] - g : g - pic[y][x][1];
    d += pic[y][x][2] > b ? pic[y][x][2] - b : b - pic[y][x][2];
    if (d > 12)
        printf("at %d,%d: %d %d %d, not %d %d %d\n", x, y, pic[y][x][0], pic[y][x][1], pic[y][x][2], r, g, b);
    return d <= 12;
}

/* The fixture: 160 x 120, four quarters red, green, blue, grey; EXIF and notes of the kind the camera writes; a preview of 80 x 60 */
static void files(void)
{
    struct pj_info o;
    u32 seed = 1;

    memcpy(file, photo_file, sizeof(photo_file));
    CHECK(!pj_scan(&dec, &src, &o));
    CHECK(o.w == 160 && o.h == 120 && o.turn == 1 && o.iso == 800);
    CHECK(o.has == (PJ_HAS_MODE | PJ_HAS_CONTRAST | PJ_HAS_TONE | PJ_HAS_SAT) && o.mode == PJ_M_CP1 && o.contrast == 1);
    CHECK(o.highlights == 2 && o.midtones == -1 && o.shadows == -3 && o.sat[0] == 1 && o.sat[4] == 5 && o.sat[11] == 2);
    CHECK(o.preview_len > 0 && o.preview_at + o.preview_len == sizeof(photo_file));
    for (int k = 0; k < 4; k++) {           /* the preview, the picture; made larger and smaller */
        u32 bw = k < 2 ? 512 : 40, bh = k < 2 ? 384 : 30;
        CHECK(!pj_open(&dec, &src, k & 1 ? 0 : o.preview_at, k & 1 ? sizeof(photo_file) : o.preview_len, bw, bh, o.w, o.h));
        CHECK(dec.ow == bw && dec.oh == bh && decode() && lines == bh);
        CHECK(near_((int)bw / 4, (int)bh / 4, 200, 30, 30) && near_((int)bw * 3 / 4, (int)bh / 4, 30, 160, 40));
        CHECK(near_((int)bw / 4, (int)bh * 3 / 4, 30, 40, 200) && near_((int)bw * 3 / 4, (int)bh * 3 / 4, 128, 128, 128));
    }
    {                                       /* the comment, read whole; the rest of the photo as without one */
        struct pj_src s2 = src;
        s2.size = file_n = photo_noted(file, "Caduceus Portra 400: abc", 0);
        CHECK(!pj_scan(&dec, &s2, &o) && (o.has & PJ_HAS_COMMENT) && o.mode == PJ_M_CP1 && o.iso == 800 && o.sat[4] == 5);
        CHECK(!memcmp(o.comment, "Caduceus Portra 400: abc      ", 30) && o.comment[PJ_COMMENT - 1] == ' ');
        CHECK(o.preview_len > 0 && o.preview_at + o.preview_len == s2.size);
        for (u32 cut = 300; cut < s2.size; cut += 7) {      /* a file cut short */
            s2.size = file_n = cut;
            (void)pj_scan(&dec, &s2, &o);
        }
        memcpy(file, photo_file, sizeof(photo_file));
        file_n = sizeof(photo_file);
    }
    {                                       /* a thumbnail, found and made as large as the quick picture's place */
        struct pj_src s2 = src;
        u32 pic;
        CHECK(!pj_scan(&dec, &src, &o));
        pic = o.preview_len;
        s2.size = file_n = photo_thumbed(file, pic);
        CHECK(!pj_scan(&dec, &s2, &o) && o.thumb_len == pic && o.preview_len == pic && o.preview_at + pic == s2.size && o.mode == PJ_M_CP1);
        CHECK(!pj_open(&dec, &s2, o.thumb_at, o.thumb_len, 120, 90, 0, 0) && decode() && near_(30, 20, 200, 30, 30) && near_(90, 70, 128, 128, 128));
        for (u32 cut = 300; cut < s2.size; cut += 7) {
            s2.size = file_n = cut;
            if (!pj_scan(&dec, &s2, &o) && o.thumb_at)
                CHECK(o.thumb_at + o.thumb_len <= cut || o.thumb_at < cut);
        }
        memcpy(file, photo_file, sizeof(photo_file));
        file_n = sizeof(photo_file);
    }
    CHECK(pj_open(&dec, &src, 0, sizeof(photo_file), 512, 384, 3000, 2000) == -2);     /* another shape */
    CHECK(pj_open(&dec, &src, 5, 1000, 512, 384, 0, 0) == -1);
    for (int k = 0; k < 400; k++) {         /* damage: any answer, but back, and inside the picture */
        memcpy(file, photo_file, sizeof(photo_file));
        for (int j = 0; j < 1 + k % 9; j++) {
            seed = seed * 1103515245u + 12345u;
            file[(seed >> 8) % (k & 1 ? 700 : sizeof(photo_file))] = (u8)(seed >> 3);
        }
        file_n = k % 5 ? sizeof(photo_file) : (seed >> 7) % sizeof(photo_file);
        if (!pj_scan(&dec, &src, &o) && !pj_open(&dec, &src, 0, sizeof(photo_file), 512, 384, 0, 0))
            CHECK(decode());
    }
    file_n = sizeof(photo_file);
}

static void p16(u8 *b, u32 at, int v)
{
    b[at] = (u8)v;
    b[at + 1] = (u8)((unsigned)v >> 8);
}
/* Tables of the camera's kind, made up: a gamma near 1 / 2.2, a tone with some contrast, twelve windows round the circle */
static void tables(u8 *b, int contrast, int gain, int sat, int hue)
{
    memset(b, 0, OMK_ISPB_SIZE);
    p16(b, 0, 1);
    p16(b, OMK_ISPB_PRESENT, 31);
    for (int i = 0; i < 9; i++)
        p16(b, OMK_ISPB_MATRIX + 2 * i, i % 4 ? 0 : 128);
    p16(b, OMK_ISPB_CB, 144 * gain / 100);
    p16(b, OMK_ISPB_CR, 182 * gain / 100);
    for (int i = 0; i < 256; i++) {
        s32 lo = 0, hi = 4095;              /* v with (v / 4095)^2 (half of it linear) = i / 255 */
        while (lo < hi) {
            s32 m = (lo + hi) / 2, q = (s32)((unsigned)m * (unsigned)m / 4095u);
            if ((q * 7 + m) / 8 < i * 4095 / 255) lo = m + 1; else hi = m;
        }
        for (int c = 0; c < 3; c++)
            p16(b, (u32)(OMK_ISPB_GAMMA + 512 * c + 2 * i), lo);
        lo = i * 4 + contrast * ((i - 128) * i / 64 * (255 - i) / 255) / 8;
        p16(b, (u32)(OMK_ISPB_TONE + 2 * i), lo < 0 ? 0 : lo > 1023 ? 1023 : lo);
    }
    p16(b, OMK_ISPB_SECTOR_MASK, 0xfff);
    for (int r = 0; r < 12; r++) {
        u32 at = (u32)(OMK_ISPB_SECTORS + 24 * r);
        p16(b, at, (r % 6) * 5461 + (r / 6) * 2730);
        p16(b, at + 2, 5461);
        p16(b, at + 6, 1023);
        p16(b, at + OMK_ISPB_REC_CHROMA, sat);
        p16(b, at + OMK_ISPB_REC_HUE, hue);
        for (int k = 0; k < 7; k++)
            for (int n = 0; n < 16; n++)
                p16(b, (u32)(OMK_ISPB_PROFILES + 224 * r + 32 * k + 2 * n), k & 1 ? 1000 * n : n < 8 ? 2000 * n : 2000 * (15 - n));
    }
}

static struct pc_look a, z;
static struct pc_node node[PC_NODES];
static struct pc_lut lut[PC_NODES];
static int apart(u32 p, u32 q)
{
    int most = 0;
    for (int i = 8; i < 32; i += 8) {
        int d = (int)(p >> i & 255) - (int)(q >> i & 255);
        d = d < 0 ? -d : d;
        most = d > most ? d : most;
    }
    return most;
}
static u32 made(const struct pc_look *l, const u16 s[3])     /* what the camera's stage makes of this light */
{
    s32 v[3], c[3];
    pc_forward(l, s, v);
    pc_to_rgb(v, c);
    for (int i = 0; i < 3; i++)
        c[i] = c[i] < 0 ? 0 : c[i] > 4080 ? 255 : (c[i] + 8) >> 4;
    return PC_PIXEL(c[0], c[1], c[2]);
}

static void colours(void)
{
    static u8 b[OMK_ISPB_SIZE];
    u32 out, in, sum = 0, n = 0;
    int most = 0;

    tables(b, 2, 110, 20, 60);
    pc_load(&a, b);
    pc_photo(node, &a, 0, PC_NODES, PC_ALL);
    pc_same(lut);
    for (u32 k = 0; k < 2; k++) {           /* the photo's own tables, or none: the photo */
        for (u32 i = 0; i < 4096; i++) {
            in = PC_PIXEL((i & 15) * 17, (i >> 4 & 15) * 17, (i >> 8) * 17);
            pc_paint(&out, &in, 1, lut);
            CHECK(apart(in, out) <= 1);
            if (bad > 9)
                return;
        }
        pc_table(lut, node, &a, 0, PC_NODES, PC_ALL);
    }
    /* other tables: as the camera would have made it from the same light, where the photo's colours are not cut off */
    tables(b, -2, 130, -40, -200);
    pc_load(&z, b);
    pc_table(lut, node, &z, 0, PC_NODES, PC_ALL);
    for (u32 i = 0; i < 1728; i++) {
        u16 s[3];
        s[0] = (u16)(2000 + (i % 12) * (i % 12) * 380);
        s[1] = (u16)(2000 + (i / 12 % 12) * (i / 12 % 12) * 380);
        s[2] = (u16)(2000 + (i / 144) * (i / 144) * 380);
        in = made(&a, s);
        if (!(in >> 24) || !(in >> 16 & 255) || !(in >> 8 & 255) || in >> 24 == 255 || (in >> 16 & 255) == 255 || (in >> 8 & 255) == 255)
            continue;
        pc_paint(&out, &in, 1, lut);
        n++;
        sum += (u32)apart(out, made(&z, s));
        most = apart(out, made(&z, s)) > most ? apart(out, made(&z, s)) : most;
    }
    if (!(n > 600 && sum * 10 < n * 20 && most <= 14))
        printf("%u colours: %u.%02u on average, %d at most\n", n, sum / n, sum * 100 / n % 100, most), bad++;
    /* black and white: no colour is left, not even what the model misses */
    tables(b, 0, 0, 0, 0);
    pc_load(&z, b);
    pc_table(lut, node, &z, 0, PC_NODES, PC_ALL);
    for (u32 i = 0; i < 4096; i += 7) {
        in = PC_PIXEL((i & 15) * 17, (i >> 4 & 15) * 17, (i >> 8) * 17);
        pc_paint(&out, &in, 1, lut);
        CHECK(apart(out, PC_PIXEL(out >> 24, out >> 24, out >> 24)) <= 1);
        if (bad > 9)
            return;
    }
}

/* The quick way (D381): an eighth of the places, the others put in between; then the rest: as if made at once. And the photo at rest */
static void quick(void)
{
    static u8 b[OMK_ISPB_SIZE];
    static struct pc_lut all[PC_NODES];
    static struct pc_node part[PC_NODES];
    static u32 tex[64 * 48], packed[PC_PACKED(64 * 48)], back[64 * 48], half[32 * 24];
    u32 in, x, y, sum = 0, n = 0;
    int most = 0;

    tables(b, 2, 110, 20, 60);
    pc_load(&a, b);
    pc_photo(node, &a, 0, PC_NODES, PC_ALL);
    pc_photo(part, &a, 0, PC_NODES, PC_COARSE);
    tables(b, -2, 130, -40, -200);
    pc_load(&z, b);
    pc_table(all, node, &z, 0, PC_NODES, PC_ALL);
    memset(lut, 0, sizeof(lut));
    pc_table(lut, part, &z, 0, PC_NODES, PC_COARSE);
    pc_fill(lut);
    for (u32 i = 0; i < 4096; i++) {
        int d;
        in = PC_PIXEL((i & 15) * 17, (i >> 4 & 15) * 17, (i >> 8) * 17);
        pc_paint(&x, &in, 1, lut);
        pc_paint(&y, &in, 1, all);
        d = apart(x, y);
        sum += (u32)d;
        n++;
        most = d > most ? d : most;
    }
    if (sum > 4 * n || most > 60)
        printf("quick: %u.%02u on average, %d at most\n", sum / n, sum * 100 / n % 100, most), bad++;
    pc_photo(part, &a, 0, PC_NODES, PC_REST);
    CHECK(!memcmp(part, node, sizeof(part)));
    pc_table(lut, part, &z, 0, PC_NODES, PC_REST);
    CHECK(!memcmp(lut, all, sizeof(lut)));
    for (y = 0; y < 48; y++)
        for (x = 0; x < 64; x++) {
            u32 at = omk_photo_at(x, y, 64);
            tex[at] = x < 8 ? 0 : PC_PIXEL(x * 2, y * 4, 40);
            if (x >= 8)
                pc_put(packed, at, x * 2, y * 4, 40);
        }
    pc_unpack(back, packed, 0, 64 * 48);
    CHECK(!memcmp(back, tex, sizeof(tex)));
    pc_half(half, packed, 64, 0, 32 * 24 / 64);
    for (y = 0; y < 24; y++)
        for (x = 0; x < 32; x++) {
            u32 v = half[omk_photo_at(x, y, 32)];
            CHECK(x < 4 ? !v : apart(v, PC_PIXEL(x * 4 + 1, y * 8 + 2, 40)) <= 1);
            if (bad > 9)
                return;
        }
}

int main(void)
{
    files();
    colours();
    quick();
    if (!bad)
        puts("ok");
    return bad != 0;
}
