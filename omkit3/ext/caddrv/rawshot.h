/* A RAW edit's shooting parameters (E148 1.100; raw.c): the fields of S that make the camera's new JPEG a profile's, as
 * the still path's own hook writes them for a photo (OMKit's profshot.h, the same offsets: 0x614d06ee fills S for a RAW
 * edit as 0x602c8139 does for a photo), and those of the white balance (read in OM-Emu: 0x614ce7d9 called on an empty S
 * after each value of settings 1578, 1632 and the shifts). Plain C over S's bytes, also run by the host tests */
#ifndef RAWSHOT_H
#define RAWSHOT_H

#include "caddrv.h"

/* EXIF in S, which the JPEG's header is made from (0x614ceae2 calls the header builder 0x6033085c with it). The RAW's own
 * tags come into S when it is loaded: 0x614d0292 copies the camera's template and 0x614d06b2 reads 457 tags by the table
 * 0x615df2ec, among them UserComment (row 0x615df460) - so a new JPEG has the text of the shot unless it is replaced */
#define RS_COMMENT 0xf7c                    /* 125 bytes: an 8 byte code, 117 characters */
#define RS_COMMENT_TEXT 117
#define RS_COMMENT_WORD 8                   /* the characters by which a module's texts are known */

#define RS_WB_PRESET 0x700e                 /* u16: the preset's code */
#define RS_WB_KELVIN 0x7010                 /* u16 */
#define RS_WB_KIND 0x7012                   /* u16: 0 auto, 1 preset, 2 custom, 3 Kelvin, 4 underwater */
#define RS_SHARP 0x7016                     /* u16 */
#define RS_CONTRAST 0x701c                  /* u16 */
#define RS_GRADATION 0x701e                 /* u16: 0 Normal */
#define RS_EFFECT 0x7021                    /* u8 */
#define RS_SATURATION 0x703c                /* u16 */
#define RS_MODE 0x703f                      /* u8: 11 a colour profile, 12 a monochrome one */
#define RS_FILTER 0x7040                    /* u8 */
#define RS_TONING 0x7041                    /* u8 */
#define RS_SAT12 0x7044                     /* u16 x 12 */
#define RS_ART_EFFECT 0x705c                /* u8: this and the two at 0x7320 an ART filter's */
#define RS_NUMBER 0x705d                    /* u8 */
#define RS_LEVEL 0x705e                     /* u8 */
#define RS_GRAIN 0x705f                     /* u8 */
#define RS_SHADING 0x7060                   /* u8 */
#define RS_WB_AB 0x706c                     /* s16 */
#define RS_WB_GM 0x706e                     /* s16 */
#define RS_WB_CUSTOM 0x708c                 /* u16: 1..4 */
#define RS_TONE_L 0x731d                    /* u8 */
#define RS_TONE_H 0x731e
#define RS_TONE_M 0x731f
#define RS_ART 0x7320                       /* u8 x 2 */
#define RS_ART_BKT 0x7338                   /* u8: 1 a frame of ART bracketing */

static void rs_put16(u8 *s, u32 off, s32 v)
{
    s[off] = (u8)v;                         /* little endian, may be unaligned */
    s[off + 1] = (u8)((u32)v >> 8);
}

/* The place of WB mode `wb` (setting 1578) in the order of the camera's shift settings (1580.. A-B, 1593.. G-M), -1 not
 * a mode */
static inline int rs_wb_index(s32 wb)
{
    static const u8 order[13] = {0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9};
    int i;

    for (i = 0; i < 13; i++)
        if (order[i] == wb)
            return i;
    return -1;
}

static void rs_wb(u8 *s, const caddrv_raw *r)
{
    s32 kind = -1, preset = 0;

    switch (r->wb) {
    case 0: kind = 0; break;
    case 6: kind = 1; preset = 8; break;    /* sunny */
    case 8: kind = 1; preset = 11; break;   /* shade */
    case 7: kind = 1; preset = 9; break;    /* cloudy */
    case 1: kind = 1; preset = 0; break;    /* tungsten */
    case 3: kind = 1; preset = 4; break;    /* fluorescent */
    case 17: kind = 1; preset = 13; break;  /* flash */
    case 18: kind = 4; break;
    case 13: case 14: case 15: case 16: kind = 2; break;
    case 9: kind = 3; break;
    }
    if (kind >= 0) {
        rs_put16(s, RS_WB_KIND, kind);
        if (kind == 1)
            rs_put16(s, RS_WB_PRESET, preset);
        else if (kind == 2)
            rs_put16(s, RS_WB_CUSTOM, r->wb - 12);
        else if (kind == 3)
            rs_put16(s, RS_WB_KELVIN, r->kelvin);
    }
    if (r->wb_shift) {
        rs_put16(s, RS_WB_AB, r->wb_ab);
        rs_put16(s, RS_WB_GM, r->wb_gm);
    }
}

/* S as the camera filled it for a RAW edit with its current settings, whatever its picture mode -> look r's */
static void raw_fields(u8 *s, const caddrv_raw *r)
{
    u32 i, mono = OMK_PROF_IS_MONO(r->prof) != 0, stock = r->prof == OMK_PROF_NONE;

    s[RS_MODE] = stock ? (u8)r->stock : mono ? 12 : 11;
    s[RS_NUMBER] = (u8)(stock ? 0 : OMK_PROF_NUM(r->prof));
    rs_put16(s, RS_CONTRAST, r->contrast);
    rs_put16(s, RS_SHARP, r->sharp);
    rs_put16(s, RS_SATURATION, 0);
    rs_put16(s, RS_GRADATION, 0);
    s[RS_EFFECT] = 0;
    s[RS_ART_EFFECT] = 0;                   /* as the firmware leaves an ART mode for Natural (0x614d06ee) */
    s[RS_ART] = 0;
    s[RS_ART + 1] = 0;
    for (i = 0; i < 12; i++)
        rs_put16(s, RS_SAT12 + 2 * i, mono ? 0 : r->sat[i]);
    s[RS_TONE_H] = (u8)r->high;
    s[RS_TONE_M] = (u8)r->mid;
    s[RS_TONE_L] = (u8)r->shadow;
    s[RS_FILTER] = (u8)(mono ? r->filter : 0);
    s[RS_TONING] = (u8)(mono ? r->toning : 0);
    s[RS_LEVEL] = (u8)(mono ? r->level : 0);
    s[RS_GRAIN] = (u8)(mono ? r->grain : 0);
    s[RS_SHADING] = (u8)(mono ? r->shading : 0);
    rs_wb(s, r);
}

/* UserComment for a JPEG made with the text's look: t[0..n-1]; n 0 - made without one: a text of the shot that starts with
 * `word` is taken out (it tells of another look), any other stays */
static void raw_comment(u8 *s, const char *t, u32 n, const char *word)
{
    u8 *c = s + RS_COMMENT;
    u32 i;

    if (n > RS_COMMENT_TEXT)
        n = 0;
    for (i = 0; !n && i < RS_COMMENT_WORD; i++)
        if (!word[0] || c[8 + i] != (u8)word[i])
            return;
    for (i = 0; i < 8; i++)
        c[i] = 0;                           /* without a text as the camera has it: no code, spaces */
    if (n) {
        c[0] = 'A';                         /* immediates: no table read on another CPU */
        c[1] = 'S';
        c[2] = 'C';
        c[3] = c[4] = 'I';
    }
    for (i = 0; i < RS_COMMENT_TEXT; i++)
        c[8 + i] = i < n ? (u8)t[i] : ' ';
}

#endif
