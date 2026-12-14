/* CADCOLOR's arithmetic (colmap.h). The tables and the mix model are Caduceus's own:
 * - Hue / Lightness (firmware/om5ii/hsl.s, alpha12 onwards): a positive hue step turns the colour's hue backwards by
 *   1000 / 32768 of a turn (about 11 degrees) a step; a lightness step adds to Y, 25 and then 50 units a step (OMKit
 *   color-pipeline.md 3.5: luma addition 128 ~ +0.12 Y).
 * - Color Mix (firmware/om5ii/cardblock/mix.s, from the OM-3 project's model, androidfanman/caduceus-om3, Apache-2.0):
 *   column j of M (Q8): M[next][j] = 8 (h - s), M[prev][j] = 8 (-h - s), the diagonal 256 minus its row's other two.
 *   Every entry is a multiple of 8, so F = M / 2 is exact in Q7 and its rows sum to 128, as OMKit's matrix part needs. */
#include "omk_ispb.h"
#include "colmap.h"

static const s16 hue_lut[2 * COL_STEP_MAX + 1] = {7000, 6000, 5000, 4000, 3000, 2000, 1000, 0,
                                                 -1000, -2000, -3000, -4000, -5000, -6000, -7000};
static const s16 light_lut[2 * COL_STEP_MAX + 1] = {-300, -250, -200, -150, -100, -50, -25, 0,
                                                   25, 50, 100, 150, 200, 250, 300};
static const u8 colour_of_record[COL_COLOURS] = {0, 2, 4, 6, 8, 10, 1, 3, 5, 7, 9, 11};

s16 col_hue_field(int step)
{
    return step < -COL_STEP_MAX || step > COL_STEP_MAX ? 0 : hue_lut[step + COL_STEP_MAX];
}

s16 col_light_field(int step)
{
    return step < -COL_STEP_MAX || step > COL_STEP_MAX ? 0 : light_lut[step + COL_STEP_MAX];
}

u32 col_record_colour(u32 r)
{
    return r < COL_COLOURS ? colour_of_record[r] : 0;
}

int col_parse(const char *text, signed char *out, u32 n)
{
    return col_parse_range(text, out, n, -COL_STEP_MAX, COL_STEP_MAX);
}

int col_parse_range(const char *text, signed char *out, u32 n, int min, int max)
{
    u32 got = 0, k;
    int v, neg, digits;

    for (k = 0; k < n; k++)
        out[k] = 0;
    if (!text)
        return 0;
    for (;;) {
        while (*text == ' ' || *text == '\t')
            text++;
        if (!*text)
            return 0;
        if (got == n)
            goto bad;
        neg = 0;
        if (*text == '-' || *text == '+')
            neg = *text++ == '-';
        for (v = 0, digits = 0; *text >= '0' && *text <= '9' && digits < 3; text++, digits++)
            v = v * 10 + (*text - '0');
        if (!digits || (neg ? -v : v) < min || (neg ? -v : v) > max)
            goto bad;
        out[got++] = (signed char)(neg ? -v : v);
        while (*text == ' ' || *text == '\t')
            text++;
        if (*text == ',')
            text++;
        else if (*text)
            goto bad;
    }
bad:
    for (k = 0; k < n; k++)
        out[k] = 0;
    return -1;
}

int col_any(const signed char *v, u32 n)
{
    u32 k;

    for (k = 0; k < n; k++)
        if (v[k])
            return 1;
    return 0;
}

static void put16(u8 *p, s16 v)
{
    p[0] = (u8)v;
    p[1] = (u8)((u16)v >> 8);
}

static void add_part(u8 *block, u32 part)
{
    u32 present = block[OMK_ISPB_PRESENT] | block[OMK_ISPB_PRESENT + 1] << 8;

    put16(block + OMK_ISPB_LAYOUT, 1);
    put16(block + OMK_ISPB_PRESENT, (s16)(present | part));
}

void col_put_hsl(u8 *block, const signed char hue[COL_COLOURS], const signed char light[COL_COLOURS])
{
    u32 r, c;

    add_part(block, OMK_ISPB_P_SHIFTS);
    for (r = 0; r < COL_COLOURS; r++) {
        u8 *rec = block + OMK_ISPB_SECTORS + OMK_ISPB_REC_SIZE * r;

        c = colour_of_record[r];
        put16(rec + OMK_ISPB_REC_HUE, col_hue_field(hue[c]));
        put16(rec + OMK_ISPB_REC_LUMA, col_light_field(light[c]));
    }
}

static int clamp(int v)
{
    return v < -COL_STEP_MAX ? -COL_STEP_MAX : v > COL_STEP_MAX ? COL_STEP_MAX : v;
}

void col_mix_matrix(const signed char mix[COL_MIX], s16 f[9])
{
    u32 j, i;
    int h, s;

    for (i = 0; i < 9; i++)
        f[i] = 0;
    for (j = 0; j < 3; j++) {
        h = clamp(mix[2 * j]);
        s = clamp(mix[2 * j + 1]);
        f[3 * ((j + 1) % 3) + j] = (s16)(4 * (h - s));          /* 8 (h - s), Q8 -> Q7 */
        f[3 * ((j + 2) % 3) + j] = (s16)(4 * (-h - s));
    }
    for (i = 0; i < 3; i++)
        f[4 * i] = (s16)(128 - f[3 * i + (i + 1) % 3] - f[3 * i + (i + 2) % 3]);
}

void col_put_mix(u8 *block, const signed char mix[COL_MIX])
{
    s16 f[9];
    u32 i;

    col_mix_matrix(mix, f);
    add_part(block, OMK_ISPB_P_MATRIX);
    for (i = 0; i < 9; i++)
        put16(block + OMK_ISPB_MATRIX + 2 * i, f[i]);
}

/* R4-8: a black body's linear sRGB, R / G and B / G in Q10, by mired 70..500 in steps of 10 (14286 K .. 2000 K): Planck's
 * law over Wyman, Sloan and Shirley's fit of the CIE 1931 observer, XYZ to linear sRGB (6504 K comes out within 6 % of
 * neutral). The camera's WB is its own, so this is an approximation to judge on the camera */
static const u16 bb_rgb[44][2] = {
    {821, 1730}, {845, 1642}, {871, 1556}, {899, 1473}, {929, 1392}, {961, 1314}, {995, 1240}, {1031, 1169},
    {1069, 1101}, {1109, 1037}, {1151, 976}, {1194, 918}, {1240, 863}, {1287, 811}, {1337, 761}, {1388, 715},
    {1441, 670}, {1497, 628}, {1554, 589}, {1613, 551}, {1675, 515}, {1738, 481}, {1804, 449}, {1872, 418},
    {1942, 389}, {2015, 362}, {2090, 335}, {2168, 310}, {2248, 286}, {2331, 264}, {2417, 242}, {2506, 221},
    {2597, 201}, {2692, 182}, {2791, 164}, {2892, 147}, {2997, 130}, {3106, 114}, {3218, 99}, {3335, 84},
    {3456, 70}, {3581, 56}, {3710, 42}, {3845, 30}};

static void bb_at(int kelvin, u32 *r, u32 *b)
{
    u32 m = (u32)(1000000 / kelvin), i, f;

    m = m < 70 ? 70 : m > 500 ? 500 : m;
    i = (m - 70) / 10;
    f = (m - 70) % 10;
    if (i >= 43) {
        *r = bb_rgb[43][0];
        *b = bb_rgb[43][1];
        return;
    }
    *r = (bb_rgb[i][0] * (10 - f) + bb_rgb[i + 1][0] * f + 5) / 10;
    *b = (bb_rgb[i][1] * (10 - f) + bb_rgb[i + 1][1] * f + 5) / 10;
}

int col_wb_kelvin_gains(int from, int to, int *kr, int *kb)
{
    u32 r0, b0, r1, b1, g;

    if (from < 1000 || to < 1000 || from > 20000 || to > 20000)
        return -1;
    bb_at(from, &r0, &b0);
    bb_at(to, &r1, &b1);
    /* white balanced for `to` instead of `from`: each channel divided by the light `to` assumes, times the one `from` did */
    g = (r0 * 128 + r1 / 2) / r1;
    *kr = (int)(g < 64 ? 64 : g > 256 ? 256 : g);
    g = (b0 * 128 + b1 / 2) / b1;
    *kb = (int)(g < 64 ? 64 : g > 256 ? 256 : g);
    return 0;
}

/* R4-9 (experiment): a colour filter's share of R, G, B in Q7 over the luma's, by the filter's value (mono.c's list:
 * None, Yellow, Orange, Red, Green, Yellow-Green, Magenta, Blue, Cyan) - a black and white film's filters, roughly */
static const u8 mono_tx[9][3] = {{128, 128, 128}, {128, 128, 38}, {128, 77, 19}, {128, 32, 6}, {51, 128, 51},
                                {90, 128, 38}, {128, 38, 128}, {38, 64, 128}, {38, 128, 128}};

int col_put_mono(u8 *block, int filter, int level)
{
    static const u8 luma[3] = {38, 76, 14};  /* Rec. 601 in Q7 */
    s32 w[3], sum = 0;
    u32 i, c;

    if (filter < 0 || filter > 8)
        filter = 0;
    level = level < 0 ? 0 : level > 3 ? 3 : level;
    for (c = 0; c < 3; c++) {               /* the filter's transmission, level 0 none .. 3 full (2 the camera's own) */
        s32 t = 128 + (((s32)mono_tx[filter][c] - 128) * level + 1) / 3;
        w[c] = luma[c] * t;
        sum += w[c];
    }
    add_part(block, OMK_ISPB_P_MATRIX);
    for (c = 0; c < 3; c++)
        w[c] = (w[c] * 128 + sum / 2) / sum;
    w[1] = 128 - w[0] - w[2];               /* every row sums to 128: grey stays grey */
    for (i = 0; i < 3; i++)
        for (c = 0; c < 3; c++)
            put16(block + OMK_ISPB_MATRIX + 2 * (3 * i + c), (s16)w[c]);
    return 1;
}

int col_put_mix_wb(u8 *block, const signed char mix[COL_MIX], int ab, int gm)
{
    return col_put_mix_wb_k(block, mix, ab, gm, 128, 128);
}

int col_put_mix_wb_k(u8 *block, const signed char mix[COL_MIX], int ab, int gm, int kr, int kb)
{
    s16 f[9];
    s32 g[3], v;
    u32 i, c;

    if (!ab && !gm && kr == 128 && kb == 128)
        return col_any(mix, COL_MIX) ? (col_put_mix(block, mix), 1) : 0;
    ab = ab < -14 ? -14 : ab > 14 ? 14 : ab;
    gm = gm < -14 ? -14 : gm > 14 ? 14 : gm;
    kr = kr < 64 ? 64 : kr > 256 ? 256 : kr;
    kb = kb < 64 ? 64 : kb > 256 ? 256 : kb;
    g[0] = ((128 + 3 * ab) * kr + 64) >> 7; /* A: warmer, red up and blue down; B the other way; then the Kelvin's gains */
    g[1] = 128 + 3 * gm;                    /* G: greener; M: green down */
    g[2] = ((128 - 3 * ab) * kb + 64) >> 7;
    col_mix_matrix(mix, f);
    add_part(block, OMK_ISPB_P_MATRIX);
    for (i = 0; i < 3; i++)
        for (c = 0; c < 3; c++) {
            v = (s32)f[3 * i + c] * g[i];
            v = v >= 0 ? (v + 64) >> 7 : -((-v + 64) >> 7);
            put16(block + OMK_ISPB_MATRIX + 2 * (3 * i + c), (s16)v);
        }
    return 1;
}

/* 64 cos(10 k degrees): a tint's R, G, B at hue position p (0..35, 10 degrees a step, 0 Yellow) is
 * 64 cos(60 - 10 p - 120 c); every third the legacy hsl.s tint_rgb */
static const signed char cos64[36] = {64, 63, 60, 55, 49, 41, 32, 22, 11, 0, -11, -22, -32, -41, -49, -55, -60, -63,
                                      -64, -63, -60, -55, -49, -41, -32, -22, -11, 0, 11, 22, 32, 41, 49, 55, 60, 63};
static int tint_at(int pos, int c)
{
    return cos64[((6 - pos - 12 * c) % 36 + 36) % 36];
}

static s32 asr(s32 x, u32 n)                /* x >> n rounding down, as the CPU's asr and JavaScript's >> */
{
    return x >= 0 ? x >> n : -((-x + (1 << n) - 1) >> n);
}

int col_tone_deltas(const signed char tints[COL_TINTS], const signed char *grade, int blacks, int whites, int balance,
                    s16 d[3][256])
{
    static const signed char none[10];
    s32 t[3][3], tg[3], lum[3], glum, u, v, w, x2, x4, cc, bb = 20 * blacks, ww = -20 * whites, x, any = 0, blend;
    u32 z, c, i;
    int k, s;

    if (!grade)
        grade = none;
    for (z = 0; z < 3; z++) {
        k = tints[2 * z];
        s = tints[2 * z + 1];
        for (c = 0; c < 3; c++)
            t[z][c] = k >= 0 && k < 12 && s > 0 && s <= 10 ? asr(s * tint_at(3 * k + grade[z], (int)c), 1) : 0;
        lum[z] = grade[3 + z] * COL_GRADE_LUM;
    }
    s = grade[8];
    for (c = 0; c < 3; c++)
        tg[c] = s > 0 && s <= 10 ? asr(s * tint_at(grade[7], (int)c), 1) : 0;
    glum = grade[9] * COL_GRADE_LUM;
    blend = grade[6] < -5 ? -5 : grade[6] > 5 ? 5 : grade[6];
    balance = balance < -5 ? -5 : balance > 5 ? 5 : balance;
    cc = 128 - 16 * balance;
    for (i = 0; i < 256; i++) {
        u = (s32)i - 128;
        v = !balance ? u : (s32)i < cc ? ((s32)i - cc) * 128 / cc : ((s32)i - cc) * 128 / (256 - cc);
        x2 = v * v;                         /* the shadows' or highlights' share, Q14 */
        x4 = x2 * x2 >> 14;
        /* Blending: + the end zones reach further into the mids (towards |v|), - less far (towards v^4) */
        w = blend >= 0 ? x2 + ((v < 0 ? -v : v) * 128 - x2) * blend / 5 : x2 + (x4 - x2) * -blend / 5;
        /* the global zone: its tint everywhere, its luminance most in the mids (none at black and white) */
        s32 gw = (s32)i * (s32)(255 - (s32)i) * 1008 / 1000, gl = asr(gw * glum, 14);
        for (c = 0; c < 3; c++) {
            x = asr(w * (t[v < 0 ? 0 : 2][c] + lum[v < 0 ? 0 : 2]) + (16384 - w) * (t[1][c] + lum[1]), 14) + tg[c] + gl -
                asr((u < 0 ? bb : ww) * u, 5);
            d[c][i] = (s16)x;
            any |= x != 0;
        }
    }
    return any != 0;
}

int col_rgb_deltas(const signed char pts[15], s16 d[3][256])
{
    int any = 0;

    for (u32 c = 0; c < 3; c++) {
        const signed char *o = pts + 5 * c;
        if (!(o[0] | o[1] | o[2] | o[3] | o[4]))
            continue;
        any = 1;
        for (u32 i = 0; i < 256; i++) {
            u32 k = i >> 6, a = k * 64, len = k < 3 ? 64 : 63;
            s32 t = k < 4 ? (s32)((i - a) * 4096 / len) : 0;             /* Q12 along the segment */
            s32 s = (t * t >> 12) * (3 * 4096 - 2 * t) >> 12;            /* smoothstep, Q12 */
            s32 v = k < 4 ? o[k] * (4096 - s) + o[k + 1] * s : o[4] * 4096;
            s32 x = d[c][i] + (v * COL_RGB_STEP >> 12);
            d[c][i] = (s16)x;
        }
    }
    return any;
}

void col_put_tone(u8 *block, const u16 tone[256])
{
    add_part(block, OMK_ISPB_P_TONE);
    for (u32 i = 0; i < 256; i++)
        put16(block + OMK_ISPB_TONE + 2 * i, (s16)(tone[i] > 1023 ? 1023 : tone[i]));
}

void col_put_gains(u8 *block, u16 cb, u16 cr)
{
    add_part(block, OMK_ISPB_P_GAINS);
    put16(block + OMK_ISPB_CB, (s16)cb);
    put16(block + OMK_ISPB_CR, (s16)cr);
}

void col_put_gamma(u8 *block, const u16 *camera, const s16 d[3][256])
{
    u32 c, i;
    s32 v;

    add_part(block, OMK_ISPB_P_GAMMA);
    for (c = 0; c < 3; c++)
        for (i = 0; i < 256; i++) {
            v = camera[256 * c + i];
            v = v > 4095 ? 4095 : v;
            v += d[c][v >> 4];
            v = v < 0 ? 0 : v > 4095 ? 4095 : v;
            put16(block + OMK_ISPB_GAMMA + 512 * c + 2 * i, (s16)v);
        }
}
