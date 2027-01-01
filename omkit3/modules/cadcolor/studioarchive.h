#ifndef STUDIOARCHIVE_H
#define STUDIOARCHIVE_H
#include "editui.h"
#include "looks.h"
#include "recipemix.h"
#include "caddrv.h"
#include "groups.h"
#include "film.h"
/* The module's RAM ceiling for colour recipes: "Not saved: too many recipes" */
#ifndef STUDIO_COPIES
#define STUDIO_COPIES 100
#endif
/* A recipe of the photographer's: the look and CADCOLOR's settings, recipe format v2's fields (recipemix.h x[]), its
 * freeform tone curve; saved - the number of the save it was last changed in on the camera (recfile.h), 0 never */
struct studio_copy { look_t look; signed char values[EV_COUNT]; signed char x[RX_COUNT]; struct rx_curve curve; u32 saved; };
#define COPY_BYTES (sizeof(look_t) + EV_COUNT)   /* 98: the look and the values, byte for byte in a mix (blend_put) */
/* A recipe saved from a blend (MIGRATION.md step 9, spec 10 decision 7): what it was made of, as values, so editing or
 * deleting A or B never changes it. base and b carry the names the workspace showed. adj: the workspace's adjustments
 * (enum ws_param, STUDIO_ADJ of them) */
#define STUDIO_ADJ 110
struct studio_blend {
    struct studio_copy base, b;
    signed char adj[STUDIO_ADJ];
    u8 share, on;
    u8 curve_own;                           /* the curve was edited over the blend (ws_draft.curve_own): the copy's own
                                               curve is the workspace's, not the blend's */
};
/* The colour recipes as the module holds them, from RECIPES.TXT (recfile.h) */
struct studio_archive {
    u32 count;
    u8 fav[STUDIO_COPIES];
    struct studio_copy copies[STUDIO_COPIES];
    struct studio_blend blends[STUDIO_COPIES];  /* copy i's blend, on 0 for a plain recipe */
    struct groups gr;                       /* of both libraries' recipes, the films and the camera's modes */
    u32 came_n;                             /* D433: recipes that brought their film (film_carry) and were changed in the camera, as */
    struct studio_copy came[FILM_CARRY];    /*   they came: what Restore puts back, found by name */
};
int copy_valid(const struct studio_copy *c);    /* every value in its range, a name the camera can show */
void copy_of(struct studio_copy *c, const struct recipe *r);        /* saved 0 */
int came_find(const struct studio_archive *a, const char *name);  /* its place in came, -1 none */
void recipe_of(struct recipe *r, const struct studio_copy *c);
/* The same settings, names aside */
int copy_same(const struct studio_copy *a, const struct studio_copy *b);
/* A blend as bytes: format 1, the base's and B's COPY_BYTES, the amount, flags (bit 0 curve_own), the number of
 * adjustments and they, the number of v2 fields, the base's and B's, their curves (points, then in and out of each). A
 * later writer's further adjustments and fields are skipped, an older one's missing ones 0. blend_get: 1, or 0 - not one
 * (b is then all 0) */
#define MIX_BYTES (6 + 2 * COPY_BYTES + STUDIO_ADJ + 2 * RX_COUNT + 2 * (1 + 2 * RC_POINTS))
u32 blend_put(const struct studio_blend *b, u8 *out);
int blend_get(const u8 *p, u32 n, struct studio_blend *b);
#endif
