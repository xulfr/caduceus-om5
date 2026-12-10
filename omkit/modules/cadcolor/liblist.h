/* Studio's library list (R4-10, owner 2026-12-08: "treat recipes as things you create, and looks, natural etc., art
 * filters, mono stuff all as ingredients"): two halves, six pages, the rear dial steps through them.
 *   Recipes      Colour, Mono                  what you made: New recipe first, Settings last
 *   Ingredients  Looks, Mono, Camera, Art      read-only starting points: the film looks, the mono presets, the
 *                                              camera's own modes (then its Picture Mode screen), its ART filters
 * Favourites first on each page. A row is an item: a recipe's list index (>= 0) or a marker. Shared by the drawing
 * (studioui.c) and the keys (cadcolor.c). Plain C, also built on the host */
#ifndef LIBLIST_H
#define LIBLIST_H

#include "omk_types.h"

#include "looks.h"
#include "studioarchive.h"
#include "mono.h"

#define LIB_STOCK_MAX 48                    /* the camera's own picture modes (core API 36; 41 on OM-5 Mark II 1.1) */
#define LIB_ROWS (LOOK_MAX + STUDIO_COPIES + MONO_MAX + LIB_STOCK_MAX + 8)   /* every recipe and the rows of their own */
/* Headings and the separator are never selected (older layouts); New recipe, the camera's modes and its Picture Mode
 * screen are. The camera's mode k (0.. in the order of its list) is the item LR_MODE_BASE - k */
enum { LR_YOURS = -1, LR_LOOKS = -2, LR_SEP = -4, LR_NEW = -5, LR_STOCK = -6, LR_SETTINGS = -7, LR_NEW_MONO = -8,
       LR_MODE_BASE = -16 };   /* Settings: the last row of each Recipes page (R4-6); New recipe: colour, LR_NEW_MONO mono */
#define LR_IS_MODE(it) ((it) <= LR_MODE_BASE && (it) > LR_MODE_BASE - LIB_STOCK_MAX)
#define LR_MODE(k) (LR_MODE_BASE - (k))
#define LR_MODE_INDEX(it) (LR_MODE_BASE - (it))
/* The pages (R4-10): the first LT_RECIPES are Recipes, the rest Ingredients */
enum { LT_COLOUR, LT_MONO, LT_LOOKS, LT_MONO_LOOKS, LT_CAMERA, LT_ART, LIB_TABS };
#define LT_RECIPES 2
#define LT_YOURS LT_COLOUR
/* The camera's modes by index (core API 36's UI numbers), set by the caller before lib_build and lib_tab_of: which
 * are ART filters (the Art page) and which the Camera page. 0: none are */
extern const unsigned char *lib_stock_mode;
struct lib_list {
    short row[LIB_ROWS];
    int n;
    int tab;                                /* the tab these rows are */
};

/* Colour indices first, then monochrome; each kind's first `looks` indices are looks, the rest your recipes. Favourites:
 * one byte per local index. Only the rows of page `tab`, favourites first. A page can be empty (Art, with no ART
 * filters offered): the caller steps past it */
void lib_build(struct lib_list *l, int tab, int colours, int colour_looks, const u8 *colour_fav, int monos,
               int mono_looks, const u8 *mono_fav, int stocks);
/* The camera's picture mode m (its UI number, core API 36) in English: the camera's own strings are in its language and
 * font, which a module cannot draw. 0 - not one we know */
const char *lib_mode_name(unsigned m);
/* 1 - an ART filter */
int lib_mode_art(unsigned m);
/* A colour standing for mode m on its row (0xRRGGBB) */
unsigned lib_mode_rgb(unsigned m);
/* The tab an item is on */
int lib_tab_of(int item, int colours, int colour_looks, int mono_looks);
int lib_selectable(int item);
/* The page after (dir > 0) or before t, round the six */
int lib_tab_next(int t, int dir);
/* The next (dir > 0) or previous page inside t's half (Recipes or Ingredients), wrapping there */
int lib_page_next(int t, int dir);
/* The row holding item: -1 none */
int lib_find(const struct lib_list *l, int item);
/* delta selectable rows on from row, wrapping (Up and Down, the front dial) */
int lib_step(const struct lib_list *l, int row, int delta);
/* Row heights: 26 a heading, 10 the separator, LIB_ROW_H a selectable row */
#define LIB_ROW_H 50
int lib_height(int item);

#endif
