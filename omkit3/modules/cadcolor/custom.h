/* C1..C4 custom-mode recall (research/OM5II-CUSTOM-MODE-RECALL-2026-12-07.md). The camera's custom slots keep the
 * profile cells but not CADCOLOR's own state (its colour tables, curve, effects), so CADCOLOR keeps that part per custom
 * mode itself:
 *  - a recipe applied while the dial's custom mode n is in force (core API 39, pm_custom) is linked to n;
 *  - entering a custom mode from none keeps the state in force as the base; a linked mode then gets its link;
 *  - an unlinked custom mode, or leaving them, puts the base back once a link was put on (the camera does the same
 *    with its own settings: the dial's recall saves them first; see the research note).
 * The links stay over a power-off (CUSTOM.DAT in the module folder); the base does not, as CADCOLOR's state does not.
 * Plain C, also built on the host (tests/test_custom.c) */
#ifndef CUSTOM_H
#define CUSTOM_H

#include "recipemix.h"
#include "film.h"

#define CM_SLOTS 4                          /* C1..C4 */
#define CM_FILE "CUSTOM.DAT"                /* the links (kind 0, CM_SLOTS records) */
#define CM_STYLE "STYLE.DAT"              /* Studio: the palette chosen in the camera (More > Studio colours) */
#define CM_CURRENT "CURRENT.DAT"            /* Studio: each profile's state as applied (kind 1), back after a power-off */
#define CM_KIND_LINKS 0
#define CM_KIND_CURRENT 1
#define CM_X 16                             /* the format v2 fields in a version 1 or 2 record */
#define CM_X_END (RX_FILM + RX_FILM_N)      /* ... before the later ones, which follow the film's cells */

/* R5-9: a Monochrome recipe held by Color Creator. That home is gone (D189): written as zeros, kept for the record's
 * layout; what an older card wrote is not used */
struct cm_mono {
    u8 on;
    signed char filter, level, toning;      /* mono.h: MC_FILTER 0..8, MC_LEVEL 0..3, MC_TONING 0..4 */
};

/* One profile's CADCOLOR state: what values_done gives it */
struct cm_state {
    u8 used;                                /* a link: 1 set; the base: 1 kept */
    u8 k;                                   /* the profile slot (0-based) */
    u8 on;                                  /* own settings on (own_t.on) */
    u8 index;                               /* held_t.index: look + 1, 0 none */
    char name[LOOK_NAME];                   /* held_t.name (not ended when it fills them) */
    signed char v[EV_COUNT];
    signed char x[CM_X];                    /* the format v2 fields a version 1 or 2 record has (RX_* below CM_X) */
    struct rx_curve curve;
    struct cm_mono mono;                    /* file version 2; 0 in a version 1 record */
    signed char x_more[CM_X_END - CM_X];    /* the fields from CM_X on: file version 3 RX_GRAIN_TYPE, version 4 also
                                               RX_BASE..RX_BASE_MIX, version 5 RX_RGB's, version 6 RX_GRADE's,
                                               version 7 RX_PINHOLE, RX_WHITE_EDGE, version 8 RX_ART, version 9 RX_FILM;
                                               0 before */
    signed char cells[FILM_CELLS];          /* file version 9: the look's camera settings (film.h), for its film's tables */
    signed char x_end[RX_COUNT - CM_X_END]; /* the fields after the film's: file version 10 RX_BORDER, RX_ISO,
                                               version 11 RX_SAT, RX_PARTS */
};
#define CM_STATE_V10 (sizeof(struct cm_state) - (RX_COUNT - RX_SAT))        /* a version 10 record's length */
#define CM_STATE_V9 (sizeof(struct cm_state) - (RX_COUNT - CM_X_END))      /* a version 9 record's length */
#define CM_STATE_V8 (CM_STATE_V9 - FILM_CELLS - (CM_X_END - RX_FILM))   /* a version 8 record's length */
#define CM_STATE_V7 (CM_STATE_V8 - (RX_FILM - RX_ART))                      /* a version 7 record's length */
#define CM_STATE_V6 (CM_STATE_V8 - (RX_FILM - RX_PINHOLE))                  /* a version 6 record's length */
#define CM_STATE_V5 (CM_STATE_V8 - (RX_FILM - RX_GRADE))                    /* a version 5 record's length */
#define CM_STATE_V4 (CM_STATE_V8 - (RX_FILM - RX_RGB))                      /* a version 4 record's length */
#define CM_STATE_V3 (CM_STATE_V8 - (RX_FILM - RX_BASE))                     /* a version 3 record's length */
#define CM_STATE_V2 (CM_STATE_V8 - (RX_FILM - CM_X))                        /* a version 2 record's length */
#define CM_STATE_V1 (CM_STATE_V2 - sizeof(struct cm_mono))                  /* a version 1 record's length */
/* A record's format v2 fields as one array, and back */
void cm_x_get(const struct cm_state *s, signed char x[RX_COUNT]);
void cm_x_set(struct cm_state *s, const signed char x[RX_COUNT]);

/* The dial's custom mode as seen at each poll */
struct cm_track {
    u8 last;                                /* 0 none, 1..4 */
    u8 touched;                             /* a link was put on since the base was kept */
};

#define CM_SAVE_BASE 1u                     /* keep the state in force as the base, before anything else */
#define CM_APPLY 2u                         /* put on the link of the mode now in force */
#define CM_RESTORE 4u                       /* put the base back */

/* What to do on seeing custom mode now (0..4; above 4 counts as 0); linked: now has a link. 0 - nothing (no change) */
unsigned cm_seen(struct cm_track *t, unsigned now, int linked);

/* The file: "CDCM", version 11, or 10 when no record has Saturation or a film's part given up, or 9 when none has a field
 * past the film's: a card from before reads those (1 to 10 read, each without the fields that came after it, above), 3 bytes 0, then CM_SLOTS records. cm_pack: its length (buf CM_FILE_MAX). cm_parse: 0 read,
 * else -1; a record out of range (k >= max_k, a curve over RC_POINTS) is dropped (used 0) */
#define CM_FILE_MAX (8 + CM_SLOTS * sizeof(struct cm_state))
u32 cm_pack(const struct cm_state links[CM_SLOTS], u8 *buf);
int cm_parse(const u8 *buf, u32 n, u32 max_k, struct cm_state links[CM_SLOTS]);
/* The same for n records (at most CM_SLOTS) of a kind: header byte 5 is the kind */
u32 cm_pack_n(const struct cm_state *s, u32 n, u8 kind, u8 *buf);
int cm_parse_n(const u8 *buf, u32 len, u8 kind, u32 n, u32 max_k, struct cm_state *s);

#endif
