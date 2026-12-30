/* The picture on the camera's screen, read from the display controller: where it is in memory and which part is shown.
 * Read in Ghidra (OM-5 Mark II 1.1); the registers' meanings are OM-Emu's (emu/src/dev/vsccompose2.mjs). Nothing is hooked
 * or written. The includer has omk_types.h. */
#ifndef VIEW_H
#define VIEW_H

#include "front.h"

#ifndef FW                                  /* the host test maps these into an array */
#define FW(a) (a)
#endif
#define V32(a) (*(const volatile u32 *)FW(a))

#define DISPLAYS 0xa26df254u                /* bit 0 the screen, 1 the viewfinder (both channel 0), 2 HDMI (channel 1) */
#define SHOWN 0xa26df38cu                   /* the picture last given to channel 0 (0x601a543a) */
#define VSC 0x9c000000u                     /* channel 0's registers */
#define VSC_ON 0x30u                        /* bit 5: the picture's plane */
#define VSC_STRIDE 0x50u                    /* 64-byte units */
#define VSC_OFFSET 0x80u                    /* low 5 bits: the first pixel past the 64-byte boundary */
#define VSC_AREA_W 0xa4u                    /* low half: the plane's width on the screen */
#define VSC_AREA_H 0xacu
#define VSC_SCALE 0x104u                    /* bit 0 across, bit 4 down; +4 and +12: source steps a pixel, 1/4096 */
#define VSC_KIND 0x194u                     /* bits 20..23: 0 is Y Cb Y Cr, two bytes a pixel */

/* The picture on the screen now; 0 - none (HDMI alone, or nothing) */
static inline u32 view_picture(void)
{
    u32 a = V32(DISPLAYS) & 3u ? V32(SHOWN) : 0;

    return a & 0xffffff ? a : 0;
}

/* The shown part of it, fitted to the detector's picture. *base: 64-byte aligned, past the cache. 0; -1 not a picture this can
 * take */
static inline int view_geometry(u32 picture, front_geom *g, u32 *base)
{
    u32 scale = V32(VSC + VSC_SCALE), across = 4096, down = 4096, w, h;

    if (!(V32(VSC + VSC_ON) & 0x20u) || (V32(VSC + VSC_KIND) >> 20 & 15u) || (scale & ~0x11u))
        return -1;
    if (scale & 1u)
        across = V32(VSC + VSC_SCALE + 4);
    if (scale & 16u)
        down = V32(VSC + VSC_SCALE + 12);
    w = V32(VSC + VSC_AREA_W) & 0xffffu;
    h = V32(VSC + VSC_AREA_H) & 0xffffu;
    if (across >> 16 || down >> 16 || !w || w > 4096 || !h || h > 4096)
        return -1;
    g->stride = (V32(VSC + VSC_STRIDE) & 0x3ffu) * 64u;
    g->x = ((V32(VSC + VSC_OFFSET) & 31u) + (picture & 63u) / 2u) & ~1u;
    g->y = 0;
    /* the firmware's steps end just short of the last source column and row */
    g->w = scale & 1u ? (((w - 1u) * across >> 12) + 2u) & ~1u : w & ~1u;
    g->h = scale & 16u ? (h * down >> 12) + 1u : h;
    *base = picture & ~63u;
    return front_fit(g);
}

static inline int view_same(const front_geom *a, const front_geom *b)
{
    return a->stride == b->stride && a->x == b->x && a->w == b->w && a->h == b->h;
}

#endif
