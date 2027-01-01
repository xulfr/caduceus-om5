/* The marks at the corners of the chosen subject's frame, as the OM-3 has them: an angle just outside each corner, twice as thick
 * as the frame's line. Straight into the AF frames' own surface, a byte a pixel. Plain C, host-tested. The includer has
 * omk_types.h */
#ifndef MARKS_H
#define MARKS_H

#define MARKS_THICK 2
#define MARKS_ARM 8                         /* an angle's length, less on a frame too small for it */

static inline void marks_bar(u8 *surface, int stride, int w, int h, int x, int y, int bw, int bh, u8 colour)
{
    int i, k;

    for (k = y < 0 ? 0 : y; k < y + bh && k < h; k++)
        for (i = x < 0 ? 0 : x; i < x + bw && i < w; i++)
            surface[k * stride + i] = colour;
}

/* Round the frame fw x fh at x, y of a surface w x h. colour 0 takes them away again */
static inline void marks_draw(u8 *surface, int stride, int w, int h, int x, int y, int fw, int fh, u8 colour)
{
    const int t = MARKS_THICK;
    int ax = (fw + 2 * t) / 3, ay = (fh + 2 * t) / 3, right, low;

    if (fw < 1 || fh < 1 || w > stride)
        return;
    ax = ax < MARKS_ARM ? ax : MARKS_ARM;
    ay = ay < MARKS_ARM ? ay : MARKS_ARM;
    for (low = 0; low < 2; low++)
        for (right = 0; right < 2; right++) {
            marks_bar(surface, stride, w, h, right ? x + fw + t - ax : x - t, low ? y + fh : y - t, ax, t, colour);
            marks_bar(surface, stride, w, h, right ? x + fw : x - t, low ? y + fh + t - ay : y - t, t, ay, colour);
        }
}

#endif
