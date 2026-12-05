/* CADHSL's arithmetic (hslmap.h). The tables are Caduceus's own (firmware/om5ii/hsl.s, alpha12 onwards): a positive hue
 * step turns the colour's hue backwards by 1000 / 32768 of a turn (about 11 degrees) a step; a lightness step adds to Y,
 * 25 and then 50 units a step (OMKit color-pipeline.md 3.5: luma addition 128 ~ +0.12 Y). */
#include "omk_ispb.h"
#include "hslmap.h"

static const s16 hue_lut[2 * HSL_STEP_MAX + 1] = {7000, 6000, 5000, 4000, 3000, 2000, 1000, 0,
                                                 -1000, -2000, -3000, -4000, -5000, -6000, -7000};
static const s16 light_lut[2 * HSL_STEP_MAX + 1] = {-300, -250, -200, -150, -100, -50, -25, 0,
                                                   25, 50, 100, 150, 200, 250, 300};
static const u8 colour_of_record[HSL_COLOURS] = {0, 2, 4, 6, 8, 10, 1, 3, 5, 7, 9, 11};

s16 hsl_hue_field(int step)
{
    return step < -HSL_STEP_MAX || step > HSL_STEP_MAX ? 0 : hue_lut[step + HSL_STEP_MAX];
}

s16 hsl_light_field(int step)
{
    return step < -HSL_STEP_MAX || step > HSL_STEP_MAX ? 0 : light_lut[step + HSL_STEP_MAX];
}

u32 hsl_record_colour(u32 r)
{
    return r < HSL_COLOURS ? colour_of_record[r] : 0;
}

int hsl_parse(const char *text, signed char out[HSL_COLOURS])
{
    u32 n = 0, k;
    int v, neg, digits;

    for (k = 0; k < HSL_COLOURS; k++)
        out[k] = 0;
    if (!text)
        return 0;
    for (;;) {
        while (*text == ' ' || *text == '\t')
            text++;
        if (!*text)
            return 0;
        if (n == HSL_COLOURS)
            goto bad;
        neg = 0;
        if (*text == '-' || *text == '+')
            neg = *text++ == '-';
        for (v = 0, digits = 0; *text >= '0' && *text <= '9'; text++, digits++)
            v = v * 10 + (*text - '0');
        if (!digits || v > HSL_STEP_MAX)
            goto bad;
        out[n++] = (signed char)(neg ? -v : v);
        while (*text == ' ' || *text == '\t')
            text++;
        if (*text == ',')
            text++;
        else if (*text)
            goto bad;
    }
bad:
    for (k = 0; k < HSL_COLOURS; k++)
        out[k] = 0;
    return -1;
}

int hsl_any(const signed char hue[HSL_COLOURS], const signed char light[HSL_COLOURS])
{
    u32 k;

    for (k = 0; k < HSL_COLOURS; k++)
        if (hue[k] || light[k])
            return 1;
    return 0;
}

static void put16(u8 *p, s16 v)
{
    p[0] = (u8)v;
    p[1] = (u8)((u16)v >> 8);
}

void hsl_block(u8 *block, const signed char hue[HSL_COLOURS], const signed char light[HSL_COLOURS])
{
    u32 r, c;

    put16(block + OMK_ISPB_LAYOUT, 1);
    put16(block + OMK_ISPB_PRESENT, OMK_ISPB_P_SHIFTS);
    for (r = 0; r < HSL_COLOURS; r++) {
        u8 *rec = block + OMK_ISPB_SECTORS + OMK_ISPB_REC_SIZE * r;

        c = colour_of_record[r];
        put16(rec + OMK_ISPB_REC_HUE, hsl_hue_field(hue[c]));
        put16(rec + OMK_ISPB_REC_LUMA, hsl_light_field(light[c]));
    }
}
