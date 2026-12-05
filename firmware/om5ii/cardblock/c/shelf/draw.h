#ifndef CADUCEUS_SHELF_DRAW_H
#define CADUCEUS_SHELF_DRAW_H
#include "shelf.h"

/* Logical canvas 720 x 480. Colours are RGB888. Text y is its baseline.
 * Names supplied by the adapter are validated, terminated, at most 12 bytes.
 * The library order is frozen for the visit. */
struct shelf_look {
    char name[13];
    unsigned int colour; /* Jacket colour, independent of the position. */
};
enum shelf_font { LABEL, TITLE, SERIAL };
unsigned int shelf_jacket(const char *name);
void shelf_cassette(void *ctx,int x,int y,int scale,int recess,const struct shelf_look *look,int index);
void shelf_box(void *ctx, int x, int y, int width, int height, int radius, unsigned int rgb);
void shelf_fade(void *ctx, int x, int y, int width, int height, unsigned int left, unsigned int right);
void shelf_oval(void *ctx, int x, int y, int width, int height, unsigned int rgb);
void shelf_type(void *ctx, int x, int baseline, int size, int max_width, enum shelf_font font,
                int centred, unsigned int rgb, const char *label);
void shelf_draw(void *ctx, const struct shelf *s, const struct shelf_look *looks,
                const char *applied_name, int direction, int progress);
void shelf_draw_panel(void *ctx, const struct shelf *s, const struct shelf_look *looks, const char *applied_name);
#endif
