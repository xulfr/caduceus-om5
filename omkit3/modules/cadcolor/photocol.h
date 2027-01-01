/* The camera's colour stage as arithmetic (omkit3/DECISIONS.md D118): what a set of colour tables (an ISPB block, OMKit's
 * docs/formats/isp.md section 5) does to a pixel, the way back from a picture made with one set, and a photo shown as another
 * set would have made it. All in whole numbers; plain C, also built on the host (tests/test_photo.c) */
#ifndef PHOTOCOL_H
#define PHOTOCOL_H

#include "omk_types.h"
#include "omk_ispb.h"

struct pc_look {
    s32 m[9];                               /* Q7 */
    u16 gamma[3][256], tone[256];
    s32 cb, cr;                             /* Q8 */
    u32 mask;
    struct {
        u16 hs, hw, cs, cw, ls, lw;
        s16 hue, chroma, luma;
        u8 any;                             /* one of the three is not 0 */
        s16 prof[7][16];
    } sec[12];
};

/* The table of a photo: the colours at 17 x 17 x 17 places of the photo's own R, G, B */
#define PC_SIDE 17
#define PC_NODES (PC_SIDE * PC_SIDE * PC_SIDE)
struct pc_node {
    u16 scene[3];                           /* the light in front of the colour stage, 0..65535 of its full scale */
    s16 rest[3];                            /* what the model misses of the photo there (Y, Cb, Cr, Q4) */
    u16 chroma;                             /* the model's chroma there, Q4 */
    u16 pad;
};
struct pc_lut { u32 rb, g; };               /* R << 16 | B, and G: Q4, 0..4080 */

/* A whole block (all five parts) made ready */
void pc_load(struct pc_look *l, const u8 *ispb);
/* Light (0..65535) to Y 0..1023, Cb and Cr -512..512, all Q4 */
void pc_forward(const struct pc_look *l, const u16 scene[3], s32 ycc[3]);
/* The light that l made into this Y, Cb, Cr (Q4); what cannot be reached is the nearest found */
void pc_back(const struct pc_look *l, const s32 ycc[3], u16 scene[3]);
void pc_to_ycc(const u32 rgb[3], s32 ycc[3]);      /* R, G, B Q4 (0..4080) */
void pc_to_rgb(const s32 ycc[3], s32 rgb[3]);      /* not limited */

/* Nodes from..to of a photo made with l; then, for any other tables, of its colours under them. With l itself the photo comes back
 * unchanged. pc_node may be slow memory */
void pc_photo(struct pc_node *n, const struct pc_look *l, u32 from, u32 to, int part);
void pc_table(struct pc_lut *t, const struct pc_node *n, const struct pc_look *l, u32 from, u32 to, int part);
/* part: PC_COARSE every other place each way, an eighth of the work, and pc_fill puts the places between them in by what
 * pc_paint would make of the coarse ones; PC_REST the others, for a table whose coarse places are there; PC_ALL */
enum { PC_COARSE = 1, PC_REST, PC_ALL };
void pc_fill(struct pc_lut *t);
void pc_same(struct pc_lut *t);             /* the photo as it is */
/* n pixels of 4 bytes A, B, G, R (as the graphics chip reads them) through the table; 0 is no pixel of the photo: black */
void pc_paint(u32 *to, const u32 *from, u32 n, const struct pc_lut *t);
/* A photo at rest: three words for four pixels (B, G, R a pixel, 0 no photo there), so that a quarter less of slow memory is
 * read at every change, and what is left of a texture's size holds the same photo at half the width and height (pc_half) */
#define PC_PACKED(n) ((n) / 4 * 3)          /* words; n a multiple of 4 */
void pc_put(u32 *packed, u32 i, u32 r, u32 g, u32 b);   /* pixel i */
void pc_unpack(u32 *to, const u32 *packed, u32 from, u32 n);    /* pixels from.. as pc_paint takes them; multiples of 4 */
/* A texture of w x h (omk_photo_at's layout, multiples of 16) as one of half the size: its tiles from..to of w / 2 x h / 2 */
void pc_half(u32 *to, const u32 *packed, u32 w, u32 from, u32 to_tile);
#define PC_PIXEL(r, g, b) ((u32)(r) << 24 | (u32)(g) << 16 | (u32)(b) << 8 | 255u)      /* little endian */

#endif
