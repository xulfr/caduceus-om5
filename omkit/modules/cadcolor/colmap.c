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
        if (!digits || v > COL_STEP_MAX)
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
