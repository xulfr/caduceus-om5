#ifndef STUDIOARCHIVE_H
#define STUDIOARCHIVE_H
#include "editui.h"
#include "looks.h"
#include "omk_api.h"
/* The module's RAM ceiling for colour recipes (archive v2 has no count of its own): "Not saved: too many recipes" */
#ifndef STUDIO_COPIES
#define STUDIO_COPIES 100
#endif
struct studio_copy { look_t look; signed char values[EV_COUNT]; };
/* A recipe saved from a blend (MIGRATION.md step 9, spec 10 decision 7): what it was made of, as values, so editing or
 * deleting A or B never changes it. base and b carry the names the workspace showed. adj: the workspace's adjustments
 * (enum ws_param, STUDIO_ADJ of them) */
#define STUDIO_ADJ 58
struct studio_blend {
    struct studio_copy base, b;
    signed char adj[STUDIO_ADJ];
    u8 share, on;
};
/* The library as the module holds it, from STUDY2A/B.DAT (recfile.h). fav: the bank's looks (0..LOOK_MAX-1), then the
 * copies (LOOK_MAX + i). crc: the file's */
struct studio_archive {
    u32 generation, bank, count;
    signed char home;                       /* the home Colour Profile 0..2, -1 none */
    u8 fav[LOOK_MAX + STUDIO_COPIES];
    struct studio_copy copies[STUDIO_COPIES];
    struct studio_blend blends[STUDIO_COPIES];  /* copy i's blend, on 0 for a plain recipe */
    u32 crc;
};
/* The newest verified generation for this bank. 1 - writable (also: nothing on the card yet); 0 - a pair that exists but
 * is unreadable, left as it is (read only) */
int studio_read(const omk_api *,omk_mod *,u32 bank,struct studio_archive *);
/* next carries the generation and CRC read from the card; writes generation + 1. 1 - written, verified */
int studio_write(const omk_api *,omk_mod *,struct studio_archive *);
#endif
