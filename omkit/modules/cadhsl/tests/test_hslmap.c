/* Host test of CADHSL's arithmetic (../hslmap.c), built by omkit/build.py --test against the pinned OMKit's SDK headers.
 * Checks: the settings text to steps (good, short, bad lists); the legacy tables (firmware/om5ii/hsl.s hue_lut,
 * light_lut); the record order (colour 2 * (r % 6) + r / 6, legacy sector_of_record); the block: layout 1, only the
 * sector-shifts part present, each record's hue shift and luma addition, nothing else written. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../hslmap.c"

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

int main(void)
{
    static u8 b[OMK_ISPB_SIZE];
    signed char h[HSL_COLOURS], l[HSL_COLOURS], z[HSL_COLOURS] = {0};
    u32 r, c, i, seen = 0;

    CHECK(hsl_parse("1,2,3,4,5,6,7,-1,-2,-3,-4,-5", h) == 0);
    CHECK(h[0] == 1 && h[6] == 7 && h[7] == -1 && h[11] == -5);
    CHECK(hsl_parse(" -7 , +7,0", h) == 0 && h[0] == -7 && h[1] == 7 && h[2] == 0 && h[11] == 0);
    CHECK(hsl_parse("", h) == 0 && !hsl_any(h, z));
    CHECK(hsl_parse(0, h) == 0);
    CHECK(hsl_parse("8", h) == -1 && h[0] == 0);
    CHECK(hsl_parse("1,x", h) == -1 && h[0] == 0);
    CHECK(hsl_parse("1,,2", h) == -1);
    CHECK(hsl_parse("0,0,0,0,0,0,0,0,0,0,0,0,0", h) == -1);       /* 13 values */
    CHECK(hsl_parse("1 2", h) == -1);

    CHECK(hsl_hue_field(0) == 0 && hsl_hue_field(1) == -1000 && hsl_hue_field(-7) == 7000 && hsl_hue_field(7) == -7000);
    CHECK(hsl_light_field(0) == 0 && hsl_light_field(1) == 25 && hsl_light_field(2) == 50 && hsl_light_field(-7) == -300);
    CHECK(hsl_hue_field(8) == 0 && hsl_light_field(-8) == 0);
    for (r = 0; r < 12; r++) {
        c = hsl_record_colour(r);
        CHECK(c == 2 * (r % 6) + r / 6);
        seen |= 1u << c;
    }
    CHECK(seen == 0xfff);

    for (c = 0; c < 12; c++) {
        h[c] = (signed char)((int)c - 6);
        l[c] = (signed char)(6 - (int)c);
    }
    CHECK(hsl_any(h, l) && hsl_any(z, l) && hsl_any(h, z) && !hsl_any(z, z));
    memset(b, 0, sizeof(b));
    hsl_block(b, h, l);
    CHECK(get(b + OMK_ISPB_LAYOUT) == 1);
    CHECK(get(b + OMK_ISPB_PRESENT) == OMK_ISPB_P_SHIFTS);
    for (r = 0; r < 12; r++) {
        const u8 *rec = b + OMK_ISPB_SECTORS + OMK_ISPB_REC_SIZE * r;

        c = hsl_record_colour(r);
        CHECK(get(rec + OMK_ISPB_REC_HUE) == hsl_hue_field(h[c]));
        CHECK(get(rec + OMK_ISPB_REC_LUMA) == hsl_light_field(l[c]));
        CHECK(get(rec + OMK_ISPB_REC_CHROMA) == 0);
        for (i = 0; i < OMK_ISPB_REC_HUE; i++)
            CHECK(rec[i] == 0);
    }
    for (i = 4; i < OMK_ISPB_SECTORS; i++)
        CHECK(b[i] == 0);
    for (i = OMK_ISPB_PROFILES; i < OMK_ISPB_SIZE; i++)
        CHECK(b[i] == 0);
    if (failed)
        return 1;
    puts("ok");
    return 0;
}
