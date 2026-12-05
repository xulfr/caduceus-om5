/* CADCOLOR's full-screen frames (fullscreen.h) */
#include "fullscreen.h"

#define HEAD 64

static u32 full_rd16(const u8 *p)
{
    return p[0] | p[1] << 8;
}

static u32 full_rd32(const u8 *p)
{
    return full_rd16(p) | full_rd16(p + 2) << 16;
}

static void full_wr16(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
}

static void full_wr32(u8 *p, u32 v)
{
    full_wr16(p, v & 0xffff);
    full_wr16(p + 2, v >> 16);
}

u32 full_frame(u8 *buf, u32 n, u32 cap)
{
    u32 count, size, o, r, i, nseg, npts, w, x, y;
    u8 *q;
    static const u8 seg[8] = {2, 4, 4, 4, 0, 0, 0, 0};   /* MOVE_TO, 3 LINE_TO, CLOSE, padding */

    if (n < HEAD || full_rd16(buf + 4) != 256 || full_rd16(buf + 6) != 256 || n + FULL_EXTRA > cap)
        return 0;
    count = full_rd16(buf + 8);
    size = full_rd32(buf + 12);
    if (HEAD + size != n)
        return 0;
    for (r = 0, o = HEAD; r < count; r++) {             /* scaled first, where the records are */
        if (o + 16 > n)
            return 0;
        w = full_rd32(buf + o + 8);
        if (buf[o] == 3 && w) {                         /* the stroke's width (float bits) twice, at most 16 */
            w += 1u << 23;
            full_wr32(buf + o + 8, w > 0x41800000u ? 0x41800000u : w);
        }
        nseg = full_rd16(buf + o + 12);
        npts = full_rd16(buf + o + 14);
        o += 16 + ((nseg + 3) & ~3u);
        if (o + 4 * npts > n)
            return 0;
        for (i = 0; i < npts; i++, o += 4) {
            x = full_rd16(buf + o);
            y = full_rd16(buf + o + 2);
            full_wr16(buf + o, x * 15 / 8 + 4 * 120);
            full_wr16(buf + o + 2, y * 15 / 8);
        }
    }
    if (o != n)
        return 0;
    for (i = n; i-- > HEAD;)                            /* room for the background, first */
        buf[i + FULL_EXTRA] = buf[i];
    q = buf + HEAD;
    for (i = 0; i < FULL_EXTRA; i++)
        q[i] = 0;
    q[0] = 1;                                           /* fill */
    full_wr32(q + 4, FULL_BACK);
    full_wr16(q + 12, 5);
    full_wr16(q + 14, 4);
    for (i = 0; i < 8; i++)
        q[16 + i] = seg[i];
    full_wr16(q + 24, 0);                                    /* the screen's corners, quarter pixels */
    full_wr16(q + 26, 0);
    full_wr16(q + 28, 4 * 720);
    full_wr16(q + 30, 0);
    full_wr16(q + 32, 4 * 720);
    full_wr16(q + 34, 4 * 480);
    full_wr16(q + 36, 0);
    full_wr16(q + 38, 4 * 480);
    full_wr16(buf + 4, 720);
    full_wr16(buf + 6, 480);
    full_wr16(buf + 8, count + 1);
    full_wr32(buf + 12, size + FULL_EXTRA);
    return n + FULL_EXTRA;
}
