/* A saved photo for Studio (omkit3/DECISIONS.md D118): what its JPEG says about how it was taken, and its picture made small
 * enough for the screen. Baseline JPEG as the camera writes it (Huffman, 8 bits, up to 2 x 2 chroma); the picture is
 * decoded at 1/8, 1/4, 1/2 or whole size, whichever is just over what is asked, then averaged down. In steps, for the core
 * task. The file is not trusted: every offset and length is checked, damage ends in grey and never outside the buffers.
 *
 * Plain C, also built on the host (tests/test_photo.c) */
#ifndef PHOTOJPG_H
#define PHOTOJPG_H

#include "omk_types.h"

/* Bytes at..at+n of the file into buf: how many came */
struct pj_src {
    int (*read)(void *ctx, u32 at, u8 *buf, u32 n);
    void *ctx;
    u32 size;
};

enum { PJ_HAS_MODE = 1, PJ_HAS_CONTRAST = 2, PJ_HAS_TONE = 4, PJ_HAS_SAT = 8, PJ_HAS_COMMENT = 16 };
#define PJ_COMMENT 117                      /* the characters of the camera's UserComment */
struct pj_info {
    u16 w, h;                               /* the main picture, as stored (not turned) */
    u8 turn;                                /* quarter turns clockwise to show it upright: 0..3 */
    u8 has;                                 /* PJ_HAS_*: what the maker's notes gave */
    u16 iso;                                /* 0 not known */
    u16 mode;                               /* the camera's picture mode as the notes number it (PJ_M_*) */
    signed char contrast, highlights, midtones, shadows, sat[12];
    char comment[PJ_COMMENT];               /* the EXIF UserComment, where it is ASCII; spaces after its end */
    u32 preview_at, preview_len;            /* the large preview in the file, 0 none */
    u32 thumb_at, thumb_len;                /* the EXIF's own small one, 0 none */
};
enum { PJ_M_VIVID = 1, PJ_M_NATURAL, PJ_M_MUTED, PJ_M_PORTRAIT, PJ_M_IENHANCE, PJ_M_EPORTRAIT, PJ_M_CC, PJ_M_UNDERWATER,
       PJ_M_CP1, PJ_M_CP3 = 11, PJ_M_MP1, PJ_M_MP3 = 14, PJ_M_ART = 17, PJ_M_MP4, PJ_M_MONOTONE = 256, PJ_M_SEPIA = 512 };

#define PJ_IO 8192
#define PJ_LINE 1408                        /* the widest line at 1/8 (11264 pixels) */
#define PJ_BAND 16384                       /* a row of blocks of one colour part: 1024 x 16, or PJ_LINE x 2 */
#define PJ_OUT 512                          /* the widest picture asked for */

struct pj_huff {
    u16 fast[512];                          /* 9 bits ahead: length << 8 | symbol, 0 longer */
    s32 last[18], first[17];                /* the largest code of each length, its symbol's place less the code */
    u8 sym[256];
};
struct pj_dec {
    struct pj_src src;
    u32 at, end, buf_at, buf_n;             /* the file's bytes of this picture; the ones in buf */
    u8 buf[PJ_IO];
    u32 bits, have;                         /* the bit reader */
    int marker;                             /* a marker was met: zero bits from there on */
    u16 quant[4][64];
    struct pj_huff huff[4];                 /* DC 0, 1, AC 0, 1 */
    struct { u8 h, v, q, dc, ac, nx, ny; s32 pred; } part[3];
    u32 parts, hmax, vmax, w, h, restart, left;
    u32 n;                                  /* the size decoded: n / 8 */
    u32 mcux, mcuy, row;                    /* blocks groups across, down, and the next row */
    u32 lw, lh, line;                       /* the picture at n / 8, and the lines given on */
    u32 ow, oh;                             /* the picture asked for, as stored */
    u32 oy;                                 /* the output line being added up */
    u32 sum[PJ_OUT][3];
    u8 band[3][PJ_BAND];
    /* A finished line of ow pixels (3 bytes R, G, B each), from the top */
    void (*out)(void *ctx, u32 y, const u8 *rgb, u32 n);
    void *out_ctx;
    u8 done[PJ_OUT * 3];
};

/* The file's header into *out, with d's buffer as work space. 0; -1 no JPEG */
int pj_scan(struct pj_dec *d, const struct pj_src *src, struct pj_info *out);
/* Ready to decode the JPEG at..at+len to fit boxw x boxh (at most PJ_OUT, PJ_OUT), d->ow x d->oh then. 0; -1 not a JPEG this reads;
 * -2 its shape is not w x h's (0: not asked): a preview with bars */
int pj_open(struct pj_dec *d, const struct pj_src *src, u32 at, u32 len, u32 boxw, u32 boxh, u32 w, u32 h);
/* One row of blocks more. 1 - the picture is complete, 0 - more to do */
int pj_step(struct pj_dec *d);

#endif
