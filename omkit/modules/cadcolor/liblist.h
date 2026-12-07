/* Studio's library list (tools/profile-studio/design/STUDIO-UX-SPEC.md 5.1, owner 2026-12-06): three tabs - Your recipes
 * (New recipe, then the recipes you saved, colour then monochrome), Looks (what came from the computer and the camera's
 * mono presets: finished recipes to apply or start from) and Camera (the camera's own picture modes, then its Picture
 * Mode screen). Favourites first within each section. A row is an item: a recipe's list index (>= 0) or a marker. Shared by the
 * drawing (studioui.c) and the keys (cadcolor.c). Plain C, also built on the host */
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
enum { LR_YOURS = -1, LR_LOOKS = -2, LR_SEP = -4, LR_NEW = -5, LR_STOCK = -6, LR_SETTINGS = -7, LR_MODE_BASE = -16 };   /* Settings: the last row of Recipes (R4-6) */
#define LR_IS_MODE(it) ((it) <= LR_MODE_BASE && (it) > LR_MODE_BASE - LIB_STOCK_MAX)
#define LR_MODE(k) (LR_MODE_BASE - (k))
#define LR_MODE_INDEX(it) (LR_MODE_BASE - (it))
/* Tabs along the top (owner, 2026-12-06): one kind of recipe at a time, the rear dial moves between them */
enum { LT_YOURS, LT_LOOKS, LT_CAMERA, LIB_TABS };
struct lib_list {
    short row[LIB_ROWS];
    int n;
    int tab;                                /* the tab these rows are */
};

/* Colour indices first, then monochrome; each kind's first `looks` indices are looks, the rest your recipes. Favourites:
 * one byte per local index. Only the rows of `tab`: Your recipes - New recipe, then your colour and mono recipes;
 * Looks - the looks and the mono presets; Camera - the camera's `stocks` modes, then its Picture Mode screen. Favourites
 * first */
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
/* Two tabs, Recipes | Camera (owner 2026-12-07; design spike step B). [CADCOLOR] tabs = 3: the old three. The
 * Yours tab then holds New recipe, YOUR RECIPES and BUILT-IN (headings) and the Looks tab is skipped; 0 - three tabs */
extern int lib_merged;
/* The tab after (dir > 0) or before t, skipping the Looks tab while merged */
int lib_tab_next(int t, int dir);
/* The row holding item: -1 none */
int lib_find(const struct lib_list *l, int item);
/* delta selectable rows on from row, wrapping (Up and Down, the front dial) */
int lib_step(const struct lib_list *l, int row, int delta);
/* Row heights: 26 a heading, 10 the separator, LIB_ROW_H a selectable row */
#define LIB_ROW_H 50
int lib_height(int item);

#endif
