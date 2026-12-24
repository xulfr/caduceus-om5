/* Studio's library (R5-16, owner 2026-12-11: "looks are recipes"): three tabs, drawn as a filmstrip (Colour, Mono) and
 * a compact list (Stock).
 *   Colour   New look first, the card's looks (one edited in camera shows as the copy standing in for it), then the
 *            recipes made in camera, Settings last
 *   Mono     the same for monochrome: New, the presets (or their edited copies), your mono recipes, Settings
 *   Stock    the camera's own picture modes, then its ART filters (only the ones with a name), then its Picture Mode
 *            screen. The strip (D96, lib_split) lists the two apart, Camera and Art, one line each
 * Favourites first on Colour and Mono. A row is an item: a recipe's list index (>= 0) or a marker. Shared by the drawing
 * (studioui.c) and the keys (cadcolor.c). Plain C, also built on the host */
#ifndef LIBLIST_H
#define LIBLIST_H

#include "omk_types.h"

#include "looks.h"
#include "studioarchive.h"
#include "mono.h"
#include "film.h"

#define LIB_STOCK_MAX 48                    /* the camera's own picture modes (core API 36; 41 on OM-5 Mark II 1.1) */
#define LIB_ROWS (LOOK_MAX + FILM_MAX + STUDIO_COPIES + MONO_MAX + LIB_STOCK_MAX + 8)   /* every recipe and the rows of their own */
/* Headings and the separator are never selected (older layouts); New recipe, the camera's modes and its Picture Mode
 * screen are. The camera's mode k (0.. in the order of its list) is the item LR_MODE_BASE - k */
enum { LR_YOURS = -1, LR_LOOKS = -2, LR_SEP = -4, LR_NEW = -5, LR_STOCK = -6, LR_SETTINGS = -7, LR_NEW_MONO = -8,
       LR_MODE_BASE = -16 };   /* Settings: the last row of each Recipes page (R4-6); New recipe: colour, LR_NEW_MONO mono */
#define LR_IS_MODE(it) ((it) <= LR_MODE_BASE && (it) > LR_MODE_BASE - LIB_STOCK_MAX)
#define LR_MODE(k) (LR_MODE_BASE - (k))
#define LR_MODE_INDEX(it) (LR_MODE_BASE - (it))
/* The tabs (R5-16) */
enum { LT_COLOUR, LT_MONO, LT_STOCK, LIB_TABS, LT_CAMERA = LT_STOCK, LT_ART, LT_FILM, LIB_TABS_ALL };
/* 1 - four tabs: Stock is Camera (the picture modes) and Art (the filters), and no list holds Settings or the camera's
 * Picture Mode screen. Set by the caller before any of these */
extern int lib_split;
/* D111: the strip's fifth tab, Film, beside Colour: the film presets and the recipes made on one. lib_films: a byte per
 * colour item, 1 on the Film tab (0: no Film tab), lib_films_n of them; set by the caller before any of these */
extern const u8 *lib_films;
extern int lib_films_n;
int lib_tab_count(void);                         /* the tabs there are ... */
int lib_tab_at(int place);                  /* ... from left to right as the strip shows them */
int lib_tab_place(int t);
/* The camera's modes by index (core API 36's UI numbers), set by the caller before lib_build and lib_tab_of: which
 * are ART filters (the Art page) and which the Camera page. 0: none are */
extern const unsigned char *lib_stock_mode;
/* D117: by the same index, 1 - unticked in the camera's Picture Mode Settings: in no list (0: all are listed); and
 * lib_no_art, 1 - no ART filter is ticked: no Art tab */
extern const unsigned char *lib_stock_hidden;
extern int lib_no_art;
struct lib_list {
    short row[LIB_ROWS];
    int n;
    int tab;                                /* the tab these rows are */
};

/* Colour indices first, then monochrome; each kind's first `looks` indices are looks, the rest your recipes. Favourites:
 * one byte per local index. origin (R5-16, may be 0): one byte per local index, for a recipe the look (1 + its local
 * index) it stands in for, 0 none - that look's row shows the recipe instead, in the look's place. Only the rows of tab
 * `tab`, favourites first */
struct lib_kind { int n, looks; const u8 *fav; const signed char *origin; };
void lib_build(struct lib_list *l, int tab, const struct lib_kind *colour, const struct lib_kind *mono, int stocks);
/* The camera's picture mode m (its UI number, core API 36) in English: the camera's own strings are in its language and
 * font, which a module cannot draw. 0 - not one we know */
const char *lib_mode_name(unsigned m);
/* 1 - an ART filter */
int lib_mode_art(unsigned m);
/* 1 - shown on Stock: a mode with a name (the camera lists some it does not name for us, as "Art Filter 58") */
int lib_mode_named(unsigned m);
/* A colour standing for mode m on its row (0xRRGGBB) */
unsigned lib_mode_rgb(unsigned m);
/* The tab an item is on */
int lib_tab_of(int item, int colours);
int lib_selectable(int item);
/* The tab after (dir > 0) or before t, round them all */
int lib_tab_next(int t, int dir);
/* Stock (R5-16): the row a mode's item is drawn on - its ART filter's variants (I, II, III) share one; the picture
 * modes are chips, LIB_CHIPS a row. lib_family: the name without the variant ("Pin Hole"), into out (cap bytes); the
 * variant 0 none, 1.. I, II, III */
#define LIB_CHIPS 3
int lib_family(unsigned m, char *out, int cap);
/* Stock's layout: for each list row its line (rowof) and its place on the line (colof); the picture modes LIB_CHIPS a
 * line, an ART filter's variants one line, the Picture Mode screen its own. The number of lines */
int lib_stock_layout(const struct lib_list *l, short *rowof, short *colof);
/* The list row on line `line` at place `col` (the nearest there is), -1 none */
int lib_stock_at(const struct lib_list *l, const short *rowof, const short *colof, int line, int col);
/* The row holding item: -1 none */
int lib_find(const struct lib_list *l, int item);
/* delta selectable rows on from row, wrapping (Up and Down, the front dial) */
int lib_step(const struct lib_list *l, int row, int delta);
/* Row heights: 26 a heading, 10 the separator, LIB_ROW_H a selectable row */
#define LIB_ROW_H 50
int lib_height(int item);

#endif
