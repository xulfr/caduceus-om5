/* Studio's library (R5-16, owner 2026-12-11: "looks are recipes"; D271): its lists, drawn as a filmstrip.
 *   Colour   New recipe, then your colour recipes
 *            then, on the strip (D431), the films and the recipes that brought their film from A to Z
 *   Mono     as Colour for black and white: the recipes of a Monochrome Profile and those made on a black and white film
 *   Stock    the camera's own picture modes, then its ART filters (only the ones with a name), then its Picture Mode
 *            screen. The strip (D96, lib_split) lists the two apart, Camera and Art, one line each
 *   Add      what a recipe can be made from: another camera's looks. On the strip it is no list of the dial's: the
 *            options open it, and the films and loaded recipes taken off the lists are its first
 * Favourites first on Colour and Mono, but on the strip, where they are the first of the groups (groups.h, lib_group). A row is an item: a recipe's list index (>= 0) or a marker. Shared by the drawing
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
enum { LT_COLOUR, LT_MONO, LT_STOCK, LT_CAMERA = LT_STOCK, LT_ART, LT_FILM, LT_ADD, LIB_TABS_ALL };
/* The first film preset of the colour items: from here to the first recipe they are films; -1 none. And by colour item, 1 - a
 * recipe on a black and white film: listed in Mono (0: none are). Set by the caller */
extern int lib_film_at;
extern const unsigned char *lib_bw;
/* D431, the strip: by colour item, 1 - a film or a recipe that brought its own, listed after yours from A to Z by lib_name_of; 2 - a film
 * taken off the lists: under Add; 3 - one with a recipe in its place: nowhere. 0 (the whole table: the lists before) - the other recipes */
enum { LF_NONE, LF_FILM, LF_GONE, LF_EDITED };
extern const unsigned char *lib_film_row;
extern const unsigned char *lib_mono_gone;  /* by black and white recipe, 1 - taken off the lists: under Add (D463). 0 none */
extern const char *(*lib_name_of)(int item);
/* A group's items in place of a list's: lib_group_n of them, -1 no group is shown */
extern const short *lib_group;
extern int lib_group_n;
/* 1 - four tabs: Stock is Camera (the picture modes) and Art (the filters), and no list holds Settings or the camera's
 * Picture Mode screen. Set by the caller before any of these */
extern int lib_split;
/* 1 - over a RAW in Play (rawedit.h): only what its development takes, the recipes and the films; no New recipe */
extern int lib_raw;
int lib_order_of(int a, int b);             /* by lib_name_of: -1, 0, 1 */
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

/* Colour indices first, then monochrome; each kind's first `looks` indices are what Add lists, the rest your recipes.
 * Favourites: one byte per local index. Only the rows of tab `tab`, favourites first */
struct lib_kind { int n, looks; const u8 *fav; };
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
/* The tab an item is on: of `colours` colour items the first `adds` are Add's, as the first MONO_PRESETS after them */
int lib_tab_of(int item, int adds, int colours);
/* Where Base and Copy from offer recipes to build on, a line that stops at its ends: yours first, then what Add lists. An
 * index of n, of which the first `adds` are Add's, to its place on that line, and back; below 0 (Neutral, None) as it is */
int lib_line_place(int index, int adds, int n);
int lib_line_at(int place, int adds, int n);
int lib_selectable(int item);
/* The tab after (dir > 0) or before t, round them all */
int lib_tab_next(int t, int dir);
/* A stock mode's name without its variant ("Pin Hole"), into out (cap bytes); the variant 0 none, 1.. I, II, III */
int lib_family(unsigned m, char *out, int cap);
/* The row holding item: -1 none */
int lib_find(const struct lib_list *l, int item);
/* delta selectable rows on from row, wrapping (Up and Down, the front dial) */
int lib_step(const struct lib_list *l, int row, int delta);

#endif
