/* Host test of CADCOLOR's reader of the other cameras' look files (../lookbank.c), built by omkit3/build.py --test. The
 * files are put together here, field by field, from the two projects' format documents. Prints "ok".
 * With arguments (a look file, then a CURVES.BIN) it prints the looks read from them: for the projects' own files, which
 * are not ours to keep here */
#include <stdio.h>
#include <string.h>

#include "../editui.c"
#include "../looks.c"
#include "../recipemix.c"
#include "../colmap.c"
#include "../film.c"
#include "../photonote.c"
#include "../lookbank.c"

static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);             \
            failed++;                                                           \
        }                                                                       \
    } while (0)

static void le16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void put32(u8 *p, u32 v) { le16(p, v); le16(p + 2, v >> 16); }

/* One file for the fake core API: file_open gives it for any name */
struct omk_file { const u8 *data; u32 len, at; };
static struct omk_file file;
static omk_file *f_open(omk_mod *m, const char *path, const char *mode)
{
    (void)m; (void)path; (void)mode;
    file.at = 0;
    return file.data ? &file : 0;
}
static u32 f_read(omk_file *f, void *out, u32 n)
{
    if (n > f->len - f->at)
        n = f->len - f->at;
    memcpy(out, f->data + f->at, n);
    f->at += n;
    return n;
}
static void f_close(omk_file *f) { (void)f; }
static const omk_api api = {.file_open = f_open, .file_read = f_read, .file_close = f_close};

static u8 om3[OM3_LEN], curves[BANK_CURVES], ep7[BANK_FILE_MAX], films[8 + 40 + 700 + OM3_LEN + BANK_CURVES];
static struct recipe r[LOOK_MAX];
static int skipped;

static void om3_seal(void) { put32(om3 + 8, looks_crc32(om3 + 12, OM3_LEN - 12)); }
static void curves_seal(void) { put32(curves + 8, looks_crc32(curves + 12, BANK_CURVES - 12)); }

/* Place 0 empty, 1 a look with everything, 2 one without a name, 3 with a Channel Swap, 4 in Auto WB */
static void om3_make(void)
{
    u8 *b = om3 + 32 + 64;

    memset(om3, 0, sizeof(om3));
    memcpy(om3, "OM3P", 4);
    put32(om3 + 4, OM3_LEN);
    le16(om3 + 12, 1);
    le16(om3 + 14, OM3_LOOKS);
    om3[32 + 50] = 1;                       /* VigFix in an empty place */
    b[0] = 5, b[11] = (u8)-5, b[12] = 4, b[23] = (u8)-4, b[24] = 5, b[35] = (u8)-5;
    b[36] = 1, b[37] = 3, b[38] = (u8)-2, b[39] = (u8)-3, b[40] = 6, b[41] = 2, b[43] = (u8)-4;
    b[44] = 1, b[45] = 2, b[46] = (u8)-3, b[47] = (u8)-3, b[49] = 2, b[51] = 2, b[52] = (u8)-5;
    b[53] = 4, b[54] = 3, b[55] = 9, b[56] = (u8)-4, b[57] = 4, b[58] = (u8)-2;
    b[59] = (u8)-3, b[60] = (u8)-2;         /* 5500 K */
    b[61] = 1, b[62] = 1;                   /* 12: Custom */
    memcpy(om3 + OM3_NAMES + 16, "Kodachrome 64", 13);
    om3[32 + 128] = 1;
    om3[32 + 128 + 61] = 3;                 /* Cloudy */
    om3[32 + 192] = 1;
    memcpy(om3 + OM3_NAMES + 48, "Swapped", 7);
    om3[32 + 256 + 42] = (u8)-2;            /* the stock Sharpness, before v0.22 */
    memcpy(om3 + OM3_NAMES + 64, "Ektachrome E100", 15);
    om3_seal();

    memset(curves, 0, sizeof(curves));
    memcpy(curves, "OM3K", 4);
    le16(curves + 4, 2);
    le16(curves + 6, BANK_CURVES);
    le16(curves + 12, OM3_LOOKS);
    b = curves + 32 + 20;
    put32(b, looks_crc32(om3 + 32 + 64, 64));
    b[4] = 0xf2, b[11] = 0x07;              /* red 0 % +2, 25 % -1; blue white 7 */
    b[12] = 3, b[17] = (u8)-6, b[18] = 0x80 | 3 << 5;
    b = curves + 32 + 60;
    put32(b, looks_crc32(om3 + 32 + 192, 64));
    b[19] = 6;
    b = curves + 32 + 80;                   /* made for another record: not this look's */
    put32(b, 1);
    b[4] = 1;
    curves_seal();
}

static void om3_test(void)
{
    om3_make();
    CHECK(bank_kind(om3, OM3_LEN) == BANK_OM3);
    CHECK(bank_parse(om3, OM3_LEN, curves, BANK_CURVES, 0, 0, r, &skipped) == 3 && skipped == 1);
    CHECK(!strcmp(r[0].look.name, "Kodachrome64") && !strcmp(r[1].look.name, "Look 3") &&
          !strcmp(r[2].look.name, "Ektachr E100"));
    CHECK(r[0].look.hue[0] == 5 && r[0].look.hue[11] == -5 && r[0].v[EV_HUE] == 5 && r[0].v[EV_HUE + 11] == -5);
    CHECK(r[0].v[EV_LIGHT] == 4 && r[0].v[EV_LIGHT + 11] == -4 && r[0].look.sat[0] == 5 && r[0].look.sat[11] == -5);
    CHECK(r[0].look.wb_on == 1 && r[0].look.wb_ab == 3 && r[0].look.wb_gm == -2);
    CHECK(r[0].v[EV_BLACKS] == -3 && r[0].v[EV_WHITES] == 6 && r[0].look.contrast == 2);
    CHECK(r[0].v[EV_SHARP] == -5 && r[0].look.sharpness == -2 && r[0].x[RX_SHADING] == -4);
    CHECK(r[0].look.shadows == 1 && r[0].look.midtones == 2 && r[0].look.highlights == -3);
    CHECK(r[0].x[RX_GLOW] == 3 && !r[0].x[RX_CLARITY] && r[0].x[RX_GRAIN] == 2 && r[0].x[RX_HALATION] == 4);
    CHECK(r[0].v[EV_TINTS] == 4 && r[0].v[EV_TINTS + 1] == 6);              /* +3: strength 6 */
    CHECK(r[0].v[EV_TINTS + 4] == 9 && r[0].v[EV_TINTS + 5] == 7);          /* -4: strength 7 */
    CHECK(!r[0].v[EV_TINTS + 3] && r[0].v[EV_BALANCE] == -2);
    CHECK(r[0].x[RX_WB] == RXW_KELVIN && rx_kelvin(r[0].x[RX_KELVIN]) == 5400);   /* 5500: a tie, the lower */
    CHECK(r[0].x[RX_RGB] == 4 && r[0].x[RX_RGB + 1] == -2 && r[0].x[RX_RGB + 14] == 10);
    CHECK(r[0].v[EV_MIX] == 3 && r[0].v[EV_MIX + 5] == -6 && r[0].x[RX_HALATION + 1] == 1);
    CHECK(r[1].x[RX_WB] == RXW_CLOUDY && r[1].look.hue[0] == 1);
    CHECK(r[2].x[RX_WB] == RXW_AUTO && r[2].look.sharpness == -2 && r[2].v[EV_SHARP] == -2 && !r[2].x[RX_RGB]);
    /* without the curves, or with damaged ones: the looks alone, as on the OM-3 */
    CHECK(bank_parse(om3, OM3_LEN, 0, 0, 0, 0, r, &skipped) == 4 && !skipped && !r[0].x[RX_RGB] && !r[0].v[EV_MIX]);
    curves[40]++;
    CHECK(bank_parse(om3, OM3_LEN, curves, BANK_CURVES, 0, 0, r, &skipped) == 4 && !r[0].x[RX_RGB]);
    /* Color Channels (+19) and the grain byte (+18) as the OM-3's v0.42 checks them: with one it would not take, no curves */
    for (int v = 1; v < 512; v++) {
        int swap = v < 256, bw = v >= 6 && v < 0x40 && (v & 15) >= 6 && (v & 15) < 15, g = v & 255,
            ok = swap ? v < 6 || bw : !g || ((g & 0x80) && (g & 7) < 6 && (g & 0x18) != 0x18);
        om3_make();
        curves[32 + 60 + 19] = (u8)(swap ? v : 0);
        curves[32 + 60 + 18] = (u8)(swap ? 0 : g);
        curves_seal();
        CHECK(bank_parse(om3, OM3_LEN, curves, BANK_CURVES, 0, 0, r, &skipped) == (ok && swap ? 3 : 4) && !r[0].x[RX_RGB] == !ok);
    }
    om3_make();
    CHECK(bank_parse(om3, OM3_LEN - 1, 0, 0, 0, 0, r, &skipped) == -1);
    om3[40]++;
    CHECK(bank_parse(om3, OM3_LEN, 0, 0, 0, 0, r, &skipped) == -1);
    om3_make();
    om3[32 + 64 + 57] = 6;                  /* a value past its range */
    om3_seal();
    CHECK(bank_parse(om3, OM3_LEN, 0, 0, 0, 0, r, &skipped) == -1);
}

/* D234: each look's own ISO, onto the look its entry was made for and to this camera's list */
static void iso_test(void)
{
    static u8 f[BANK_ISO];
    static const u16 value[4] = {1194, 2133, 3840, 0};      /* L80, 1000, 102400, none */

    om3_make();
    for (int bad = 0; bad < 6; bad++) {
        memset(f, 0, sizeof(f));
        memcpy(f, "OMPI", 4);
        put16(f + 4, 1);
        put16(f + 6, BANK_ISO);
        put16(f + 12, OM3_LOOKS);
        for (int j = 1; j < 5; j++) {
            put32(f + 16 + 8 * j, looks_crc32(om3 + 32 + 64 * j, 64));
            put16(f + 20 + 8 * j, value[j - 1]);
        }
        if (bad == 1)                       /* the first look's entry made for another record */
            f[16 + 8]++;
        if (bad == 2)
            put16(f + 20 + 8 * 19, 3841);
        if (bad == 3)
            f[22 + 8 * 7] = 1;
        if (bad == 4)
            put16(f + 12, 19);
        put32(f + 8, looks_crc32(f + 12, BANK_ISO - 12) + (bad == 5));
        CHECK(bank_parse(om3, OM3_LEN, 0, 0, f, BANK_ISO, r, &skipped) == 4);
        CHECK(r[0].x[RX_ISO] == (bad ? 0 : rx_iso_from(1194)) && !r[3].x[RX_ISO]);
        CHECK(!strcmp(rx_iso_name(r[1].x[RX_ISO]), bad > 1 ? "None" : "1000") && r[2].x[RX_ISO] == (bad > 1 ? 0 : RX_ISO_MAX));
    }
    CHECK(bank_parse(om3, OM3_LEN, 0, 0, f, BANK_ISO - 1, r, &skipped) == 4 && !r[1].x[RX_ISO]);
}

/* RECIPES.TXT (D242): 32 of the lines at their longest fit the buffer; what is not a line of ours is counted */
static void notes_test(void)
{
    static u8 buf[BANK_FILE_MAX + 1];
    static struct pn_note a;
    struct recipe want;
    char t[PN_MAX + 1];
    int skipped, n = 0;

    CHECK(LOOK_MAX * (PN_LINE + 2) <= BANK_FILE_MAX);
    memset(&a, 0, sizeof(a));
    strcpy(a.name, "Night @ 9");
    a.whole = PN_ALL;
    a.hue[2] = -4;
    a.cells[FILM_SHADOWS] = 5;
    a.sharp = -5;
    a.wb = RXW_SHADE;
    a.film = 0x12345678;
    a.gnd[0] = -2;
    a.curve.n = 2;
    a.curve.pt[2] = 200;
    a.curve.pt[3] = 255;
    CHECK(pn_write(&a, t));
    for (int i = 0; i < LOOK_MAX + 1; i++)
        n += sprintf((char *)buf + n, "%s\n", t);
    CHECK(bank_kind(buf, (u32)n) == BANK_NOTES && bank_parse(buf, (u32)n, 0, 0, 0, 0, r, &skipped) == LOOK_MAX && skipped == 1);
    pn_recipe(&a, &want);
    strcpy(want.look.name, "Night ? 9");
    CHECK(!memcmp(&r[0], &want, sizeof(want)) && !memcmp(&r[31], &want, sizeof(want)));
    CHECK(want.look.shadows == 5 && want.look.sharpness == -2 && want.v[EV_SHARP] == -5 && film_id_get(want.x + RX_FILM) == 0x12345678);
    n = sprintf((char *)buf, "\xef\xbb\xbf# mine\r\n%s\r\nhello\r\n%.20s\r\n%s", t, t, t);   /* no end of line at the end */
    CHECK(bank_kind(buf, (u32)n) == BANK_NOTES && bank_parse(buf, (u32)n, 0, 0, 0, 0, r, &skipped) == 2 && skipped == 2);
    CHECK(bank_kind((const u8 *)"Caduceus", 8) == BANK_UNKNOWN && bank_kind((const u8 *)"\xef\xbb\xbf", 4) == BANK_UNKNOWN);
}

static void films_test(void)
{
    static u8 buf[BANK_FILE_MAX];
    u32 at = 8 + 60;

    om3_make();
    memset(films, 0, sizeof(films));
    memcpy(films, "OMFS", 4);
    le16(films + 4, 1);
    le16(films + 6, 3);
    memcpy(films + 8, "NAMES.BIN", 9);
    put32(films + 20, at);
    put32(films + 24, 600);
    memcpy(films + 28, "LOOKS.BIN", 9);
    put32(films + 40, at + 600);
    put32(films + 44, OM3_LEN);
    memcpy(films + 48, "CURVES.BIN", 10);
    put32(films + 60, at + 600 + OM3_LEN);
    put32(films + 64, BANK_CURVES);
    memcpy(films + at + 600, om3, OM3_LEN);
    memcpy(films + at + 600 + OM3_LEN, curves, BANK_CURVES);
    file.data = films;
    file.len = at + 600 + OM3_LEN + BANK_CURVES;
    CHECK(bank_file(&api, 0, "FILMS.BIN", "LOOKS.BIN", buf, sizeof(buf)) == OM3_LEN && !memcmp(buf, om3, OM3_LEN));
    CHECK(bank_file(&api, 0, "FILMS.BIN", "CURVES.BIN", buf, BANK_CURVES) == BANK_CURVES && !memcmp(buf, curves, BANK_CURVES));
    CHECK(!bank_file(&api, 0, "FILMS.BIN", "LOOKS", buf, sizeof(buf)));
    CHECK(!bank_file(&api, 0, "FILMS.BIN", "CURVES.BIN", buf, BANK_CURVES - 1));
    file.len -= 1;                          /* cut short */
    CHECK(!bank_file(&api, 0, "FILMS.BIN", "CURVES.BIN", buf, sizeof(buf)));
    put32(films + 40, 4);                   /* a part inside the directory */
    CHECK(!bank_file(&api, 0, "FILMS.BIN", "LOOKS.BIN", buf, sizeof(buf)));
    file.data = om3;                        /* a file that is no container: itself */
    file.len = OM3_LEN;
    CHECK(bank_file(&api, 0, "LOOKS.BIN", "LOOKS.BIN", buf, sizeof(buf)) == OM3_LEN && !memcmp(buf, om3, OM3_LEN));
    CHECK(bank_file(&api, 0, "LOOKS.BIN", "LOOKS.BIN", buf, OM3_LEN) == OM3_LEN);
    CHECK(!bank_file(&api, 0, "LOOKS.BIN", "LOOKS.BIN", buf, OM3_LEN - 1));
    file.len = 5;
    CHECK(bank_file(&api, 0, "LOOKS.BIN", "LOOKS.BIN", buf, sizeof(buf)) == 5);
    file.data = 0;
    CHECK(!bank_file(&api, 0, "LOOKS.BIN", "LOOKS.BIN", buf, sizeof(buf)));
}

static u32 ep7_seal(int version, u32 n)
{
    u32 base = 64 + 64 * n;

    memcpy(ep7, "EP7B", 4);
    le16(ep7 + 4, (u32)version);
    le16(ep7 + 6, 64);
    put32(ep7 + 8, 1100);
    put32(ep7 + 12, 64 * n);
    le16(ep7 + 24, n);
    le16(ep7 + 26, 64);
    if (version == 4) {
        put32(ep7 + 32, looks_crc32(ep7 + base, 16 * n));
        le16(ep7 + 36, 16);
    }
    put32(ep7 + 16, lb_crc2(ep7, 16, ep7 + 20, base - 20));
    return base + (version == 4 ? 16 * n : 0);
}

static void ep7_test(void)
{
    u8 *b = ep7 + 64, *e;
    u32 len;

    memset(ep7, 0, sizeof(ep7));
    b[0] = 5, b[1] = (u8)-7, b[12] = 3, b[25] = 1, b[26] = 2, b[27] = (u8)-1, b[28] = 1, b[29] = 3, b[30] = (u8)-2;
    b[32] = 1, b[33] = (u8)-3, b[34] = 2, b[35] = (u8)-4, b[36] = 1, b[37] = 6, b[38] = 0xd5, b[43] = 0xb0, b[44] = 1;
    b[46] = 3, b[47] = 1;
    memcpy(b + 48, "Portra 400", 10);
    b[61] = 2 | 0x30, b[62] = 9 | 0xe0;     /* shadows colour 2 +3, highlights colour 9 -2 */
    b += 64;                                /* no tone block: the saturations at +33 */
    b[33] = 4, b[44] = (u8)-5, b[28] = 3, b[29] = 2, b[46] = 1;
    memcpy(b + 48, "Plain", 5);
    b += 64;
    b[45] = 1, b[46] = 2;
    memcpy(b + 48, "Tri-X", 5);
    e = ep7 + 64 + 192;
    e[2] = 8, e[4] = (u8)-8, e[3] = 16, e[6] = 16, e[1] = 0, e[5] = 0;
    len = ep7_seal(4, 3);
    CHECK(bank_kind(ep7, len) == BANK_EP7);
    CHECK(bank_parse(ep7, len, 0, 0, 0, 0, r, &skipped) == 2 && skipped == 1);
    CHECK(!strcmp(r[0].look.name, "Portra 400") && !strcmp(r[1].look.name, "Plain"));
    CHECK(r[0].look.hue[0] == -5 && r[0].look.hue[1] == 7 && r[0].v[EV_HUE] == -5 && r[0].v[EV_LIGHT] == 3);
    CHECK(r[0].look.sat[0] == 5 && r[0].look.sat[1] == -3 && r[0].look.sat[11] == -5);
    CHECK(r[0].look.wb_on == 1 && r[0].look.wb_ab == 2 && r[0].look.wb_gm == -1 && r[0].x[RX_WB] == RXW_DAYLIGHT);
    CHECK(r[0].x[RX_GLOW] == 3 && r[0].x[RX_HALATION] == 3 && r[0].x[RX_SHADING] == -2);
    CHECK(r[0].v[EV_BLACKS] == -3 && r[0].v[EV_WHITES] == 2 && r[0].look.highlights == -4 && r[0].look.midtones == 1 &&
          r[0].look.shadows == 6);
    CHECK(r[0].v[EV_TINTS] == 2 && r[0].v[EV_TINTS + 1] == 6 && r[0].v[EV_TINTS + 4] == 3 && r[0].v[EV_TINTS + 5] == 4);
    CHECK(r[1].look.sat[0] == 4 && r[1].look.sat[11] == -5 && r[1].x[RX_CLARITY] == 2 && !r[1].x[RX_GLOW]);
    CHECK(bank_parse(ep7, len - 1, 0, 0, 0, 0, r, &skipped) == -1);
    ep7[64 + 192]++;                        /* the extension's own CRC */
    CHECK(bank_parse(ep7, len, 0, 0, 0, 0, r, &skipped) == -1);
    ep7[64 + 192]--;
    ep7[70]++;
    CHECK(bank_parse(ep7, len, 0, 0, 0, 0, r, &skipped) == -1);
    ep7[70]--;
    ep7[64 + 1] = 8;
    len = ep7_seal(3, 3);
    CHECK(bank_parse(ep7, len, 0, 0, 0, 0, r, &skipped) == -1);
    ep7[64 + 1] = 7;
    len = ep7_seal(3, 3);
    CHECK(bank_parse(ep7, len, 0, 0, 0, 0, r, &skipped) == 2 && !r[0].v[EV_MIX] && r[0].look.hue[1] == -7);
}

/* A Colour Mix, as the matrix the two cameras make of it, read back */
static void mix_test(void)
{
    static const u8 next[3] = {3, 6, 2}, prev[3] = {5, 1, 4};

    for (int h = -7; h <= 7; h++)
        for (int s = -7; s <= 7; s++) {
            u32 len;
            memset(ep7, 0, sizeof(ep7));
            ep7[64 + 46] = 1;
            ep7[64 + 48] = 'M';
            for (int i = 0; i < 3; i++) {
                int hh = i == 1 ? -h : h;
                ep7[128 + next[i]] = (u8)(4 * (hh - s));
                ep7[128 + prev[i]] = (u8)(4 * (-hh - s));
            }
            len = ep7_seal(4, 1);
            CHECK(bank_parse(ep7, len, 0, 0, 0, 0, r, &skipped) == 1);
            for (int i = 0; i < 3; i++)
                CHECK(r[0].v[EV_MIX + 2 * i] == (i == 1 ? -h : h) && r[0].v[EV_MIX + 2 * i + 1] == s);
        }
}

static void list(const char *name, const signed char *v, int n)
{
    int any = 0;

    for (int i = 0; i < n; i++)
        any |= v[i];
    if (!any)
        return;
    printf(" %s", name);
    for (int i = 0; i < n; i++)
        printf("%c%d", i ? ',' : '=', v[i]);
}

static int show(int argc, char **argv)
{
    static u8 raw[1 << 20], a[BANK_FILE_MAX], c[BANK_CURVES], iso[BANK_ISO];
    u32 len = 0, clen = 0, ilen = 0;

    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f)
            return 2;
        file.data = raw;
        file.len = (u32)fread(raw, 1, sizeof(raw), f);
        fclose(f);
        if (i == 1)
            len = bank_file(&api, 0, "", "LOOKS.BIN", a, sizeof(a));
        if (i == 2 || !memcmp(raw, "OMFS", 4))
            clen = bank_file(&api, 0, "", "CURVES.BIN", c, sizeof(c));
        if (i == 1 && !memcmp(raw, "OMFS", 4))
            ilen = bank_file(&api, 0, "", "FILMISO.BIN", iso, sizeof(iso));
    }
    int n = bank_parse(a, len, c, clen, iso, ilen, r, &skipped);
    printf("%d looks, %d left out\n", n, skipped);
    for (int i = 0; i < n; i++) {
        const look_t *l = &r[i].look;
        const signed char wb[3] = {l->wb_on, l->wb_ab, l->wb_gm},
                          tone[5] = {l->contrast, l->sharpness, l->shadows, l->midtones, l->highlights};
        printf("%s:", l->name);
        list("sat", l->sat, 12);
        list("wb", wb, 3);
        list("tone", tone, 5);
        list("v", r[i].v, EV_COUNT);
        list("x", r[i].x, RX_COUNT);
        printf("\n");
    }
    return n < 0;
}

int main(int argc, char **argv)
{
    if (argc > 1)
        return show(argc, argv);
    om3_test();
    iso_test();
    films_test();
    notes_test();
    ep7_test();
    mix_test();
    if (!failed)
        printf("ok\n");
    return failed != 0;
}
