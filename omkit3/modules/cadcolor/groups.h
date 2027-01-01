/* The photographer's groups (omkit3/DECISIONS.md D430): Favourites and up to six with names of their own, each a list of recipes, films, black
 * and white recipes and the camera's own modes, in the order they were put in. Two more lists of the same make that are no groups:
 * the films taken off the lists, and the films that have been edited (their recipe stands in the film's place, D432). They hold names,
 * as RECIPES.TXT does (recfile.h): a recipe keeps its groups under another index, a film without its file stays until it is back.
 * Plain C, also built on the host (tests/test_groups.c) */
#ifndef GROUPS_H
#define GROUPS_H
#include "omk_types.h"
#include "looks.h"

#define GR_SETS 7                           /* Favourites, which is always there, and six */
#define GR_GONE GR_SETS                     /* films off the lists */
#define GR_EDITED (GR_SETS + 1)             /* films with a recipe in their place */
#define GR_ITEMS 200                        /* in all of them together */
#define GR_NAME 23                          /* the longest: a mode's (lib_mode_name) */
enum gr_kind { GK_RECIPE, GK_FILM, GK_MONO, GK_MODE, GK_COUNT };
struct gr_item { u8 set, kind; char name[GR_NAME + 1]; };
struct groups {
    u8 sets;                                /* 1 + the named ones */
    u16 n;
    char name[GR_SETS][LOOK_NAME + 1];
    struct gr_item at[GR_ITEMS];            /* in the order they were put in, all groups mixed */
};
void gr_clear(struct groups *g);            /* Favourites, empty */
int gr_find(const struct groups *g, int set, int kind, const char *name);      /* its place in at, -1 not in it */
int gr_put(struct groups *g, int set, int kind, const char *name);     /* 1 - in it (now, or already); 0 - no room */
void gr_out(struct groups *g, int set, int kind, const char *name);
void gr_rename(struct groups *g, int kind, const char *was, const char *now);
void gr_forget(struct groups *g, int kind, const char *name);          /* out of every group */
int gr_new(struct groups *g, const char *name);     /* its number, 0 - there are six already */
void gr_drop(struct groups *g, int set);    /* the group, not what is in it */
/* The lines of RECIPES.TXT: "# Favourites", "# Group Street", "# Off the lists", "# Edited films", then for each a tab and "Recipe: Golden Hour",
 * "Film: ..", "Mono: ..", "Mode: ..". gr_line: set's line without its end into out (GR_LINE bytes hold any), its length, 0 nothing to
 * write. gr_read: 1 - p .. e was one of them and is in g now; what it does not know in it is passed over */
#define GR_LINE (64 + GR_ITEMS * (1 + 8 + GR_NAME))
u32 gr_line(const struct groups *g, int set, char *out);
int gr_read(struct groups *g, const u8 *p, const u8 *e);
#endif
