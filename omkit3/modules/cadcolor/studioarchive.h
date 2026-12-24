#ifndef STUDIOARCHIVE_H
#define STUDIOARCHIVE_H
#include "editui.h"
#include "looks.h"
#include "recipemix.h"
#include "caddrv.h"
/* The module's RAM ceiling for colour recipes (archive v2 has no count of its own): "Not saved: too many recipes" */
#ifndef STUDIO_COPIES
#define STUDIO_COPIES 100
#endif
/* A copy: the look and CADCOLOR's settings (the record's first COPY_BYTES, as version 2 wrote them), then recipe format
 * v2's fields (recipemix.h x[]: the WB mode and Kelvin, halation, glow), all 0 in a copy saved before them, then its
 * freeform tone curve (none in a copy saved before it) */
/* R5-16: origin - the card look (1 + its index in the bank) this copy stands in for (edited in place; Restore card
 * version deletes the copy), 0 a recipe of its own; origin_name - that look's name when it was saved, so a changed
 * LOOKS.BIN cannot pair it with another look. ORIGIN_FILM: it stands in for a film, origin_name its file's
 * (film.h stem) */
#define ORIGIN_FILM (LOOK_MAX + 1)
struct studio_copy { look_t look; signed char values[EV_COUNT]; signed char x[RX_COUNT]; struct rx_curve curve;
                     signed char origin; char origin_name[LOOK_NAME + 1]; };
#define COPY_BYTES (sizeof(look_t) + EV_COUNT)   /* 98 */
/* A recipe saved from a blend (MIGRATION.md step 9, spec 10 decision 7): what it was made of, as values, so editing or
 * deleting A or B never changes it. base and b carry the names the workspace showed. adj: the workspace's adjustments
 * (enum ws_param, STUDIO_ADJ of them: the first STUDIO_ADJ_V1 in the blend's section, the format v2 ones with its
 * fields) */
#define STUDIO_ADJ 106
#define STUDIO_ADJ_V1 58
/* The longest colour record: the copy, a blend's section, the format v2 section with its four parts and the curve's
 * section with its three */
#define STUDIO_CURVE_MAX (4 + 2 + 3 * (1 + 2 * RC_POINTS))
#define STUDIO_RECORD_MAX (3 * COPY_BYTES + 4 + 1 + STUDIO_ADJ_V1 + 4 + 2 + 4 * RX_COUNT + STUDIO_CURVE_MAX + 4 + 1 + LOOK_NAME)
struct studio_blend {
    struct studio_copy base, b;
    signed char adj[STUDIO_ADJ];
    u8 share, on;
    u8 curve_own;                           /* the curve was edited over the blend (ws_draft.curve_own): the copy's own
                                               curve is the workspace's, not the blend's */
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
/* The card's look file the library was read beside (its CRC is `bank`): studio_write reads it back */
extern const char *studio_bank;
/* next carries the generation and CRC read from the card; writes generation + 1. 1 - written, verified */
int studio_write(const omk_api *,omk_mod *,struct studio_archive *);
#endif
