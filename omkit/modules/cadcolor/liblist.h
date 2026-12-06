/* Studio's library list (tools/profile-studio/design/STUDIO-UX-SPEC.md 5.1, owner 2026-12-06): three tabs - Your recipes
 * (New recipe, then the recipes you saved, colour then monochrome), Looks (what came from the computer and the camera's
 * mono presets: finished recipes to apply or start from) and Camera (Picture modes). Favourites first within each section. A row is an item: a recipe's list index (>= 0) or a marker. Shared by the
 * drawing (studioui.c) and the keys (cadcolor.c). Plain C, also built on the host */
#ifndef LIBLIST_H
#define LIBLIST_H

#include "omk_types.h"

#include "looks.h"
#include "studioarchive.h"
#include "mono.h"

#define LIB_ROWS (LOOK_MAX + STUDIO_COPIES + MONO_MAX + 8)   /* every recipe and the rows of their own */
/* Headings and the separator are never selected (older layouts); New recipe and Picture modes are */
enum { LR_YOURS = -1, LR_LOOKS = -2, LR_SEP = -4, LR_NEW = -5, LR_STOCK = -6 };
/* Tabs along the top (owner, 2026-12-06): one kind of recipe at a time, the rear dial moves between them */
enum { LT_YOURS, LT_LOOKS, LT_CAMERA, LIB_TABS };
struct lib_list {
    short row[LIB_ROWS];
    int n;
    int tab;                                /* the tab these rows are */
};

/* Colour indices first, then monochrome; each kind's first `looks` indices are looks, the rest your recipes. Favourites:
 * one byte per local index. Only the rows of `tab`: Your recipes - New recipe, then your colour and mono recipes;
 * Looks - the looks and the mono presets; Camera - Picture modes. Favourites first */
void lib_build(struct lib_list *l, int tab, int colours, int colour_looks, const u8 *colour_fav, int monos,
               int mono_looks, const u8 *mono_fav);
/* The tab an item is on */
int lib_tab_of(int item, int colours, int colour_looks, int mono_looks);
int lib_selectable(int item);
/* The row holding item: -1 none */
int lib_find(const struct lib_list *l, int item);
/* delta selectable rows on from row, wrapping (Up and Down, the front dial) */
int lib_step(const struct lib_list *l, int row, int delta);
/* Row heights: 26 a heading, 10 the separator, LIB_ROW_H a selectable row */
#define LIB_ROW_H 50
int lib_height(int item);

#endif
