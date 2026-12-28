/* Host test of CADCOLOR's arithmetic (../colmap.c), built by omkit/build.py --test against the pinned OMKit's SDK headers.
 * Checks: the settings text to steps (good, short, bad lists); the legacy tables (firmware/om5ii/hsl.s hue_lut,
 * light_lut); the record order (colour 2 * (r % 6) + r / 6, legacy sector_of_record); the block: layout 1, only the
 * sector-shifts part present, each record's hue shift and luma addition, nothing else written; the Color Mix matrix
 * against the legacy model (tests/colour_mix.py: Q8, halved) and both parts in one block. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../colmap.c"

static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);             \
            failed++;                                                           \
        }                                                                       \
    } while (0)

static s16 get(const u8 *p)
{
    return (s16)(p[0] | p[1] << 8);
}

/* The R G B curves' deltas: nothing set changes nothing; a point's step lands at it, others' channels untouched;
   the curve stays rising (a delta's slope under the camera tone's 16 a level) */
static void rgb_deltas(void)
{
    static s16 d[3][256];
    signed char p[15] = {0};
    CHECK(!col_rgb_deltas(p, d) && !d[0][0] && !d[2][255]);
    p[0] = 10;                              /* R black +10 */
    p[7] = -10;                             /* G midtones -10 */
    p[14] = 10;                             /* B white +10 */
    CHECK(col_rgb_deltas(p, d) == 1);
    CHECK(d[0][0] == 10 * COL_RGB_STEP && d[0][64] == 0 && d[0][255] == 0);
    CHECK(d[1][128] == -10 * COL_RGB_STEP && d[1][0] == 0 && d[1][64] == 0 && d[1][192] == 0);
    CHECK(d[2][255] == 10 * COL_RGB_STEP && d[2][192] == 0 && !d[2][0]);
    for (int c = 0; c < 3; c++)
        for (int i = 1; i < 256; i++)
            CHECK(16 + d[c][i] - d[c][i - 1] > 0);
    for (int i = 0; i < 15; i++)
        p[i] = (signed char)(i & 1 ? 10 : -10);   /* the steepest: neighbours apart by 20 steps */
    for (int c = 0; c < 3; c++)
        for (int i = 0; i < 256; i++)
            d[c][i] = 0;
    col_rgb_deltas(p, d);
    for (int c = 0; c < 3; c++)
        for (int i = 1; i < 256; i++)
            CHECK(16 + d[c][i] - d[c][i - 1] > 0);
}

/* The grade over the tints: a zone's luminance the same on R, G and B, most in its zone; the global zone's tint
   everywhere and its luminance none at black and white; fine hue between two colours; blending widens the ends */
static void grade_deltas(void)
{
    static s16 d[3][256], e[3][256];
    signed char t[COL_TINTS] = {0}, g[10] = {0};
    CHECK(col_tone_deltas(t, g, 0, 0, 0, d) == 0);
    g[3] = 10;                              /* shadows +10 */
    CHECK(col_tone_deltas(t, g, 0, 0, 0, d) == 1);
    CHECK(d[0][0] == 10 * COL_GRADE_LUM && d[1][0] == d[0][0] && d[2][0] == d[0][0] && d[0][128] == 0 && d[0][255] == 0);
    g[3] = 0;
    g[9] = -10;                             /* global luminance -10 */
    col_tone_deltas(t, g, 0, 0, 0, d);
    CHECK(d[0][0] == 0 && d[0][255] == 0 && d[0][128] < -9 * COL_GRADE_LUM && d[0][128] == d[2][128]);
    g[9] = 0;
    g[7] = 18;                              /* global hue position 18 (60 - 180 = 240 degrees, blue), strength 10 */
    g[8] = 10;
    col_tone_deltas(t, g, 0, 0, 0, d);
    CHECK(d[2][0] == 320 && d[2][255] == 320 && d[0][128] == -160 && d[1][128] == -160);
    g[7] = g[8] = 0;
    t[2] = 0;                               /* midtones Yellow, strength 10, then 10 degrees on (fine +1) */
    t[3] = 10;
    col_tone_deltas(t, g, 0, 0, 0, d);
    g[1] = 1;
    col_tone_deltas(t, g, 0, 0, 0, e);
    CHECK(d[0][128] == d[1][128] && e[0][128] > e[1][128]);   /* yellow: R = G; 50 degrees: R over G */
    g[1] = 0;
    t[3] = 0;
    t[0] = 6;                               /* shadows Blue, strength 10: blending + reaches further up */
    t[1] = 10;
    col_tone_deltas(t, g, 0, 0, 0, d);
    g[6] = 5;
    col_tone_deltas(t, g, 0, 0, 0, e);
    CHECK(e[2][96] > d[2][96] && e[2][0] == d[2][0]);
    g[6] = -5;
    col_tone_deltas(t, g, 0, 0, 0, e);
    CHECK(e[2][96] < d[2][96] && e[2][0] == d[2][0]);
}

int main(void)
{
    grade_deltas();
    rgb_deltas();
    static u8 b[OMK_ISPB_SIZE];
    signed char h[COL_COLOURS], l[COL_COLOURS], z[COL_COLOURS] = {0};
    u32 r, c, i, seen = 0;

    CHECK(col_parse_range("1,2,3,4,5,6,7,-1,-2,-3,-4,-5", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == 0);
    CHECK(h[0] == 1 && h[6] == 7 && h[7] == -1 && h[11] == -5);
    CHECK(col_parse_range(" -7 , +7,0", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == 0 && h[0] == -7 && h[1] == 7 && h[2] == 0 && h[11] == 0);
    CHECK(col_parse_range("", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == 0 && !(col_any(h, COL_COLOURS) || col_any(z, COL_COLOURS)));
    CHECK(col_parse_range(0, h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == 0);
    CHECK(col_parse_range("8", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == -1 && h[0] == 0);
    CHECK(col_parse_range("1,x", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == -1 && h[0] == 0);
    CHECK(col_parse_range("1,,2", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == -1);
    CHECK(col_parse_range("0,0,0,0,0,0,0,0,0,0,0,0,0", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == -1);       /* 13 values */
    CHECK(col_parse_range("1 2", h, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX) == -1);

    CHECK(col_hue_field(0) == 0 && col_hue_field(1) == -1000 && col_hue_field(-7) == 7000 && col_hue_field(7) == -7000);
    CHECK(col_light_field(0) == 0 && col_light_field(1) == 25 && col_light_field(2) == 50 && col_light_field(-7) == -300);
    CHECK(col_hue_field(8) == 0 && col_light_field(-8) == 0);
    for (r = 0; r < 12; r++) {
        c = col_record_colour(r);
        CHECK(c == 2 * (r % 6) + r / 6);
        seen |= 1u << c;
    }
    CHECK(seen == 0xfff);

    for (c = 0; c < 12; c++) {
        h[c] = (signed char)((int)c - 6);
        l[c] = (signed char)(6 - (int)c);
    }
    CHECK((col_any(h, COL_COLOURS) || col_any(l, COL_COLOURS)) && (col_any(z, COL_COLOURS) || col_any(l, COL_COLOURS)) && (col_any(h, COL_COLOURS) || col_any(z, COL_COLOURS)) && !(col_any(z, COL_COLOURS) || col_any(z, COL_COLOURS)));
    memset(b, 0, sizeof(b));
    col_put_hsl(b, h, l);
    CHECK(get(b + OMK_ISPB_LAYOUT) == 1);
    CHECK(get(b + OMK_ISPB_PRESENT) == OMK_ISPB_P_SHIFTS);
    for (r = 0; r < 12; r++) {
        const u8 *rec = b + OMK_ISPB_SECTORS + OMK_ISPB_REC_SIZE * r;

        c = col_record_colour(r);
        CHECK(get(rec + OMK_ISPB_REC_HUE) == col_hue_field(h[c]));
        CHECK(get(rec + OMK_ISPB_REC_LUMA) == col_light_field(l[c]));
        CHECK(get(rec + OMK_ISPB_REC_CHROMA) == 0);
        for (i = 0; i < OMK_ISPB_REC_HUE; i++)
            CHECK(rec[i] == 0);
    }
    for (i = 4; i < OMK_ISPB_SECTORS; i++)
        CHECK(b[i] == 0);
    for (i = OMK_ISPB_PROFILES; i < OMK_ISPB_SIZE; i++)
        CHECK(b[i] == 0);
    {
        /* Color Mix: tests/colour_mix.py matrix([1, 2, -3, 0, 7, -7]) is, Q8 by rows,
         * [120, 24, 112 / -8, 264, 0 / -24, -24, 304]; Q7 is half of it */
        static const s16 want[9] = {60, 12, 56, -4, 132, 0, -12, -12, 152};
        signed char mix[COL_MIX] = {1, 2, -3, 0, 7, -7}, zmix[COL_MIX] = {0};
        s16 f[9];
        u32 row;

        col_mix_matrix(mix, f);
        for (i = 0; i < 9; i++)
            CHECK(f[i] == want[i]);
        col_mix_matrix(zmix, f);
        for (i = 0; i < 9; i++)
            CHECK(f[i] == (i % 4 == 0 ? 128 : 0));
        mix[0] = 7, mix[1] = -7, mix[2] = -7, mix[3] = 7, mix[4] = 7, mix[5] = 7;
        col_mix_matrix(mix, f);
        for (row = 0; row < 3; row++)
            CHECK(f[3 * row] + f[3 * row + 1] + f[3 * row + 2] == 128);
        CHECK(col_parse_range("1,2,-3,0,7,-7", mix, COL_MIX, -COL_STEP_MAX, COL_STEP_MAX) == 0 && mix[4] == 7);
        CHECK(col_parse_range("1,2,-3,0,7,-7,1", mix, COL_MIX, -COL_STEP_MAX, COL_STEP_MAX) == -1);
        memset(b, 0, sizeof(b));
        col_put_hsl(b, h, l);
        col_put_mix(b, (signed char[COL_MIX]){1, 2, -3, 0, 7, -7});
        CHECK(get(b + OMK_ISPB_PRESENT) == (OMK_ISPB_P_SHIFTS | OMK_ISPB_P_MATRIX));
        for (i = 0; i < 9; i++)
            CHECK(get(b + OMK_ISPB_MATRIX + 2 * i) == want[i]);
        CHECK(get(b + OMK_ISPB_SECTORS + OMK_ISPB_REC_HUE) == col_hue_field(h[0]));
    }
    {
        /* Tone over the camera's gamma: reference values from the legacy model (tests/st_assert.mjs), computed
         * independently in Python: sums per channel, then channel c at nodes 0, 40, 128, 200, 255 */
        static const struct {
            signed char tints[COL_TINTS];
            int blacks, whites, balance;
            s32 sum[3];
            s16 at[15];
        } ref[] = {
            {{6, 3, 2, 1, 9, 5}, 2, -1, 0, {2791, 6189, 6638},
             {112, 104, 32, -67, -215, 112, 78, -16, -13, 55, 256, 146, -16, -56, -80}},
            {{0, 10, -1, 0, 4, 7}, -3, 5, 2, {20926, 3355, 5448},
             {-80, -112, 4, 272, 507, -80, -112, -9, 130, 176, -560, -272, 4, 272, 507}},
        };
        static const u32 node[5] = {0, 40, 128, 200, 255};
        static s16 d[3][256];
        static u16 cam[3 * 256];
        signed char none[COL_TINTS] = {1, 0, 1, 0, 1, 0};
        u32 t, c, n;
        s32 sum;

        for (t = 0; t < sizeof(ref) / sizeof(ref[0]); t++) {
            CHECK(col_tone_deltas(ref[t].tints, 0, ref[t].blacks, ref[t].whites, ref[t].balance, d) == 1);
            for (c = 0; c < 3; c++) {
                for (sum = 0, n = 0; n < 256; n++)
                    sum += d[c][n];
                CHECK(sum == ref[t].sum[c]);
                for (n = 0; n < 5; n++)
                    CHECK(d[c][node[n]] == ref[t].at[5 * c + n]);
            }
        }
        CHECK(col_tone_deltas(none, 0, 0, 0, -3, d) == 0);
        /* the gamma part: c' = clamp(c + d[c >> 4]); a ramp camera gamma and the first reference */
        col_tone_deltas(ref[0].tints, 0, ref[0].blacks, ref[0].whites, 0, d);
        for (c = 0; c < 3; c++)
            for (n = 0; n < 256; n++)
                cam[256 * c + n] = (u16)(n * 4095 / 255);
        memset(b, 0, sizeof(b));
        col_put_gamma(b, cam, d);
        CHECK(get(b + OMK_ISPB_PRESENT) == OMK_ISPB_P_GAMMA && get(b + OMK_ISPB_LAYOUT) == 1);
        for (c = 0; c < 3; c++)
            for (n = 0; n < 256; n++) {
                s32 v = cam[256 * c + n] + d[c][cam[256 * c + n] >> 4];

                v = v < 0 ? 0 : v > 4095 ? 4095 : v;
                CHECK(get(b + OMK_ISPB_GAMMA + 512 * c + 2 * n) == v);
            }
        CHECK(get(b + OMK_ISPB_GAMMA) == 112);                  /* black lifted by the shadow tint and Blacks */
        CHECK(col_parse_range("6,3,2,1,9,5", none, COL_TINTS, 0, 11) == 0 && none[4] == 9);
        CHECK(col_parse_range("12,3", none, COL_TINTS, 0, 11) == -1);
    }
    if (failed)
        return 1;
    {   /* R4-8: a WB temperature change as the gains of R and B */
        int kr, kb, kr2, kb2;
        CHECK(col_wb_kelvin_gains(5300, 5300, &kr, &kb) == 0 && kr == 128 && kb == 128);
        CHECK(col_wb_kelvin_gains(5300, 7500, &kr, &kb) == 0 && kr > 140 && kb < 110);    /* Shade: warmer */
        CHECK(col_wb_kelvin_gains(7500, 5300, &kr2, &kb2) == 0 && kr2 < 128 && kb2 > 128);  /* back: cooler */
        CHECK(kr * kr2 / 128 >= 124 && kr * kr2 / 128 <= 132);                       /* the two undo each other */
        CHECK(col_wb_kelvin_gains(14000, 2000, &kr, &kb) == 0 && kr == 64 && kb == 256);  /* clamped */
        CHECK(col_wb_kelvin_gains(0, 5300, &kr, &kb) == -1 && col_wb_kelvin_gains(5300, 30000, &kr, &kb) == -1);
        u8 blk[OMK_ISPB_SIZE] = {0};
        signed char nomix[COL_MIX] = {0};
        CHECK(col_put_mix_wb_k(blk, nomix, 0, 0, 128, 128) == 0);
        CHECK(col_put_mix_wb_k(blk, nomix, 0, 0, 160, 96) == 1);
        CHECK((s16)(blk[OMK_ISPB_MATRIX] | blk[OMK_ISPB_MATRIX + 1] << 8) == 160);
        CHECK((s16)(blk[OMK_ISPB_MATRIX + 8] | blk[OMK_ISPB_MATRIX + 9] << 8) == 128);
        CHECK((s16)(blk[OMK_ISPB_MATRIX + 16] | blk[OMK_ISPB_MATRIX + 17] << 8) == 96);
    }
    {   /* R4-9 experiment: a mono draft as grey rows, the same in R, G and B, summing to 128 */
        u8 blk[OMK_ISPB_SIZE] = {0};
        for (int f = 0; f < 9; f++) for (int lv = 1; lv <= 3; lv++) {
            CHECK(col_put_mono(blk, f, lv) == 1);
            s16 m[9];
            for (int i = 0; i < 9; i++) m[i] = (s16)(blk[OMK_ISPB_MATRIX + 2 * i] | blk[OMK_ISPB_MATRIX + 2 * i + 1] << 8);
            for (int c = 0; c < 3; c++) CHECK(m[c] == m[3 + c] && m[c] == m[6 + c]);
            CHECK(m[0] + m[1] + m[2] == 128);
        }
    }
    puts("ok");
    return 0;
}
