/* D230, D233: a recipe's own ISO (recipemix.h RX_ISO). While a recipe with one is in force the camera's ISO is the recipe's;
 * the photographer's own is kept and comes back once a recipe without one, or no recipe, is. The dial stays theirs: an
 * ISO dialled while the recipe is in force stands until another recipe comes, and their earlier ISO then comes back all the
 * same. The custom modes C1..C4 have an ISO of their own in the camera, so each keeps its own account here. Only
 * decisions; the caller reads and writes. Plain C, also built on the host (tests/test_isohold.c) */
#ifndef ISOHOLD_H
#define ISOHOLD_H
#include "omk_types.h"

#define IH_MODES 5                          /* none, C1..C4 */
#define IH_FILE "ISO.DAT"
#define IH_BYTES (4 + IH_MODES * 10)

struct iso_mode {
    u8 held;                                /* the camera's ISO is a recipe's */
    s16 user;                               /* held: the photographer's own, */
    s16 wrote;                              /* what was written over it, */
    u32 key;                                /* and for which recipe (ih_key) */
};
struct iso_hold {
    struct iso_mode m[IH_MODES];
    int last;                               /* the custom mode of the last call, -1 none yet */
};
enum ih_act {
    IH_NONE,
    IH_TAKE,                                /* a recipe's ISO over the photographer's own: keep that on the card first */
    IH_NEXT,                                /* another recipe's over the one before */
    IH_BACK                                 /* the photographer's own back */
};
/* A recipe in force, as a number: its picture profile, its name (n characters at most) and its ISO */
u32 ih_key(u32 prof, const char *name, u32 n, int iso);
/* What to do: custom mode 0..4, cur the camera's ISO now, want the recipe's (0 none; both as the camera counts), key its
 * number. *value: the ISO to write */
enum ih_act ih_see(struct iso_hold *h, u32 custom, int cur, int want, u32 key, int *value);
/* It is done: the account follows */
void ih_done(struct iso_hold *h, u32 custom, enum ih_act act, int cur, int want, u32 key);
/* ISO.DAT. ih_read: 1 read, 0 not one of ours (h empty) */
void ih_write(const struct iso_hold *h, u8 out[IH_BYTES]);
int ih_read(const u8 *b, u32 n, struct iso_hold *h);
#endif
