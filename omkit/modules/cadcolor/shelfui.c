/* The shelf's drawing primitives over the display list (as tools/shelf/frames.c on the host, without its browser path):
 * the panel's canvas is 256 x 256 pixels, y down; CANI points are quarter pixels, y up */
#include "shelfui.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/draw.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/display.h"

/* A rounded box in rgba (alpha in the low byte, as the display list's); stroke: 0 filled, else the outline's width in
 * quarter pixels */
void shelf_box_rgba(void *ctx, int x, int y, int w, int h, int r, unsigned rgba, unsigned stroke)
{
    if (w <= 0 || h <= 0)
        return;
    int a = 4 * x, b = 4 * ((int)((struct display_list *)ctx)->height - y), c = a + 4 * w, d = b - 4 * h;
    r *= 4;
    if (r > 2 * w)
        r = 2 * w;
    if (r > 2 * h)
        r = 2 * h;
    if (!r) {
        const unsigned char ops[] = {2, 4, 4, 4, 0};
        short xy[] = {a, b, c, b, c, d, a, d};
        display_path(ctx, ops, xy, 5, 4, rgba, stroke);
    } else {
        const unsigned char ops[] = {2, 4, 10, 4, 10, 4, 10, 4, 10, 0};
        short xy[] = {a + r, b, c - r, b, c, b, c, b - r, c, d + r, c, d, c - r, d, a + r, d, a, d, a, d + r, a, b - r,
                      a, b, a + r, b};
        display_path(ctx, ops, xy, 10, 13, rgba, stroke);
    }
}

void shelf_box(void *ctx, int x, int y, int w, int h, int r, unsigned rgb)
{
    shelf_box_rgba(ctx, x, y, w, h, r, rgb << 8 | 255, 0);
}

void shelf_oval(void *ctx, int x, int y, int w, int h, unsigned rgb)
{
    if (w <= 0 || h <= 0)
        return;
    int rx = w * 2, ry = h * 2, cx = 4 * x + rx, cy = 4 * ((int)((struct display_list *)ctx)->height - y) - ry;
    int u = (rx * 552 + 500) / 1000, v = (ry * 552 + 500) / 1000;
    const unsigned char ops[] = {2, 12, 12, 12, 12, 0};
    short xy[] = {cx + rx, cy, cx + rx, cy + v, cx + u, cy + ry, cx, cy + ry, cx - u, cy + ry, cx - rx, cy + v, cx - rx, cy,
                  cx - rx, cy - v, cx - u, cy - ry, cx, cy - ry, cx + u, cy - ry, cx + rx, cy - v, cx + rx, cy};
    display_path(ctx, ops, xy, 6, 13, rgb << 8 | 255, 0);
}
