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

void shelf_fade(void *ctx, int x, int y, int w, int h, unsigned left, unsigned right)
{
    int bands = w < 4 ? w : 4;

    for (int i = 0; i < bands; i++) {
        unsigned rgb = 0;
        for (int shift = 0; shift <= 16; shift += 8) {
            unsigned a = (left >> shift) & 255, b = (right >> shift) & 255;
            rgb |= ((a * (2 * bands - 2 * i - 1) + b * (2 * i + 1)) / (2 * bands)) << shift;
        }
        int start = w * i / bands;
        shelf_box(ctx, x + start, y, w * (i + 1) / bands - start, h, 0, rgb);
    }
}

void shelf_type(void *ctx, int x, int y, int size, int width, enum shelf_font font, int centre, unsigned rgb, const char *s)
{
    (void)font;
    display_type(ctx, x, y, size * 3 / 4, width, centre, rgb << 8 | 255, s);
}

u32 shelfui_frame(u8 *buf, u32 cap, const struct shelf *s, const char (*names)[SHELF_NAME + 1], const char *applied)
{
    struct shelf_look looks[10];
    struct display_list d;
    int i, k;

    if (!s->open || s->count < 1 || s->count > 10)
        return 0;
    for (i = 0; i < s->count; i++) {
        for (k = 0; k < SHELF_NAME + 1; k++)
            looks[i].name[k] = k < SHELF_NAME ? names[i][k] : 0;
        looks[i].colour = shelf_jacket(looks[i].name);
    }
    display_begin(&d, buf, cap);
    shelf_draw_panel(&d, s, looks, applied);
    return display_finish(&d);
}
