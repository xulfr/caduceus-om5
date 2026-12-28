/* CADDRV host test: rawshot.h, the fields that make a RAW edit's JPEG a profile's. A look over S as the camera fills it for
 * each kind of picture mode: every field of the look, nothing of an ART filter or of the other kind left, no other byte
 * changed; the white balance as the camera writes it. Run by omkit3/build.py --test. Prints "ok" */
#include <stdio.h>
#include <string.h>
#include "rawshot.h"

#define SIZE 0x7400
static u8 s[SIZE], was[SIZE];
static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #c);                     \
            failed++;                                                           \
        }                                                                       \
    } while (0)

static s32 get16(u32 off)
{
    return (s16)(s[off] | s[off + 1] << 8);
}

static void fill(const caddrv_raw *r, u8 with)
{
    memset(s, with, SIZE);
    memcpy(was, s, SIZE);
    raw_fields(s, r);
}

/* The changed bytes are all in the ranges {from, to} (end 0) */
static int only(const u16 (*in)[2])
{
    u32 i, k;

    for (i = 0; i < SIZE; i++) {
        if (s[i] == was[i])
            continue;
        for (k = 0; in[k][1] && (i < in[k][0] || i >= in[k][1]); k++)
            ;
        if (!in[k][1]) {
            printf("byte %x changed\n", (unsigned)i);
            return 0;
        }
    }
    return 1;
}

int main(void)
{
    static const u16 look[][2] = {{RS_SHARP, RS_SHARP + 2}, {RS_CONTRAST, RS_GRADATION + 2}, {RS_EFFECT, RS_EFFECT + 1},
                                  {RS_SATURATION, RS_SATURATION + 2}, {RS_MODE, RS_TONING + 1}, {RS_SAT12, RS_SAT12 + 24},
                                  {RS_ART_EFFECT, RS_SHADING + 1}, {RS_TONE_L, RS_ART + 2}, {0, 0}};
    static const struct { s16 wb, kind; u32 at; s16 value; } wb[] = {
        {0, 0, 0, 0}, {6, 1, RS_WB_PRESET, 8}, {8, 1, RS_WB_PRESET, 11}, {7, 1, RS_WB_PRESET, 9}, {1, 1, RS_WB_PRESET, 0},
        {3, 1, RS_WB_PRESET, 4}, {17, 1, RS_WB_PRESET, 13}, {18, 4, 0, 0}, {13, 2, RS_WB_CUSTOM, 1},
        {16, 2, RS_WB_CUSTOM, 4}, {9, 3, RS_WB_KELVIN, 5400}};
    caddrv_raw r;
    u32 i;

    memset(&r, 0, sizeof(r));
    r.wb = -1;
    r.prof = OMK_PROF_COLOR(2);
    for (i = 0; i < 12; i++)
        r.sat[i] = (s16)(i - 5);
    r.contrast = -2;
    r.sharp = -4;
    r.high = 7;
    r.mid = -3;
    r.shadow = -7;
    r.filter = r.toning = r.level = r.grain = r.shading = 3;    /* not a colour look's */
    fill(&r, 0x5a);                         /* the camera on any mode, its own white balance: only the look's fields */
    CHECK(only(look));
    CHECK(s[RS_MODE] == 11 && s[RS_NUMBER] == 2 && get16(RS_CONTRAST) == -2 && get16(RS_SHARP) == -4);
    CHECK(get16(RS_SAT12) == -5 && get16(RS_SAT12 + 22) == 6 && get16(RS_SATURATION) == 0 && get16(RS_GRADATION) == 0);
    CHECK((signed char)s[RS_TONE_H] == 7 && (signed char)s[RS_TONE_M] == -3 && (signed char)s[RS_TONE_L] == -7);
    CHECK(!s[RS_FILTER] && !s[RS_TONING] && !s[RS_LEVEL] && !s[RS_GRAIN] && !s[RS_SHADING]);
    CHECK(!s[RS_EFFECT] && !s[RS_ART_EFFECT] && !s[RS_ART] && !s[RS_ART + 1]);

    r.prof = OMK_PROF_MONO(3);
    r.filter = 1;
    r.toning = 2;
    r.level = 3;
    r.grain = 4;
    r.shading = -5;
    fill(&r, 0xff);
    CHECK(only(look));
    CHECK(s[RS_MODE] == 12 && s[RS_NUMBER] == 3 && s[RS_FILTER] == 1 && s[RS_TONING] == 2 && s[RS_LEVEL] == 3 &&
          s[RS_GRAIN] == 4 && (signed char)s[RS_SHADING] == -5);
    for (i = 0; i < 12; i++)
        CHECK(get16(RS_SAT12 + 2 * i) == 0);

    for (i = 0; i < sizeof(wb) / sizeof(wb[0]); i++) {
        r.wb = wb[i].wb;
        r.kelvin = 5400;
        r.wb_shift = i & 1;
        r.wb_ab = -7;
        r.wb_gm = 5;
        fill(&r, 0x11);
        CHECK(get16(RS_WB_KIND) == wb[i].kind && (!wb[i].at || get16(wb[i].at) == wb[i].value));
        CHECK(get16(RS_WB_AB) == (i & 1 ? -7 : 0x1111) && get16(RS_WB_GM) == (i & 1 ? 5 : 0x1111));
        CHECK(rs_wb_index(wb[i].wb) >= 0);
    }
    /* one of the camera's own picture modes (a photo under Studio): its number, no profile's */
    memset(&r, 0, sizeof(r));
    r.wb = -1;
    r.prof = OMK_PROF_NONE;
    r.stock = OMK_BASE_VIVID;
    r.contrast = 1;
    fill(&r, 0x5a);
    CHECK(only(look));
    CHECK(s[RS_MODE] == OMK_BASE_VIVID && !s[RS_NUMBER] && get16(RS_CONTRAST) == 1 && !s[RS_FILTER] && !s[RS_ART_EFFECT]);
    CHECK(rs_wb_index(0) == 0 && rs_wb_index(9) == 12 && rs_wb_index(2) == -1);
    /* the comment: the text of this look; without one, a text of the shot that is ours goes, any other stays */
    {
        static const u16 field[][2] = {{RS_COMMENT, RS_COMMENT + 125}, {0, 0}};
        char *c = (char *)s + RS_COMMENT;

        memset(s, 0x5a, SIZE);
        memcpy(was, s, SIZE);
        raw_comment(s, "Caduceus Two: 123", 17, "Caduceus");
        CHECK(only(field) && !memcmp(c, "ASCII\0\0\0Caduceus Two: 123 ", 26) && c[124] == ' ');
        raw_comment(s, "Caduceus: 4", 11, "Caduceus");
        CHECK(!memcmp(c, "ASCII\0\0\0Caduceus: 4       ", 26));
        raw_comment(s, "", 0, "\0\0\0\0\0\0\0");
        CHECK(!memcmp(c + 8, "Caduceus: 4 ", 12));
        raw_comment(s, "", 0, "Caduceus");
        CHECK(only(field) && !memcmp(c, "\0\0\0\0\0\0\0\0            ", 20) && c[124] == ' ');
        memcpy(c + 8, "My words", 8);
        raw_comment(s, "", 0, "Caduceus");
        CHECK(!memcmp(c + 8, "My words ", 9));
        raw_comment(s, "x", 118, "Caduceus");   /* a length it never has: as none */
        CHECK(!memcmp(c + 8, "My words ", 9));
    }
    if (!failed)
        puts("ok");
    return failed != 0;
}
