/* The recipe archive (tools/profile-studio/design/MIGRATION.md, step 9): the container both kinds share.
 * Two alternating generations per kind: slot A holds even generations, slot B odd ones.
 *
 * Little endian, byte offsets:
 *   0  "CADR"         4  u16 version (2 to 6)   6  u16 header size (32)
 *   8  u32 generation 12 u32 bank (colour: CRC-32 of STUDIO.BIN; mono: 0)
 *   16 u32 count      20 s8 home (-1 none)    21 u8 kind of every record    22 u16 0
 *   24 u32 favourites among the built-in recipes (bit i: built-in i)
 *   28 u32 file length, CRC included
 *   32 count records: u16 payload length, u8 kind, u8 flags (bit 0 favourite), payload
 *   then u32 CRC-32 of every byte before it
 * Colour payload: the 98-byte copy (look_t, then EV_COUNT values), then sections {u8 tag, u8 0, u16 length, data}:
 * tag 1, a saved blend (studioarchive.c: base and B copies, the amount, STUDIO_ADJ_V1 adjustments); tag 2, recipe format
 * v2's fields (studioarchive.c); tag 3, a freeform tone curve (studioarchive.c). Mono payload: 23 bytes.
 * Version 3 is version 2 with tag 2 in some record: the colour archive is written as 3 only when a recipe carries a
 * format v2 field (an effect, a WB mode), so a module from before them reads every library that has none and leaves
 * one that has them alone (read only) rather than dropping the fields on its next save. Version 4 is version 3 with tag
 * 3 (a curve) in some record, for the same reason, and version 5 is version 4 with a film (tag 2's last fields, or tag 4
 * naming a film) in some record. Version 6 has an ISO (tag 2's last field)
 * in some record. Mono archives are version 2, 3 with an effect and 6 with an ISO in some record.
 * A payload may be longer than this reader's (fields appended later): the extra bytes are skipped. A record of another
 * kind, a newer version or an unknown flag makes the generation unreadable: the module then leaves the files alone
 * (read only) and nothing is lost. Plain C, also built on the host */
#ifndef RECFILE_H
#define RECFILE_H
#include "caddrv.h"

#define REC_VERSION 6                       /* the newest this reader takes; 2 the oldest */
#define REC_VERSION_ISO 6                   /* the version of an archive with an ISO in some recipe (D231) */
#define REC_VERSION_FILM 5                  /* ... with a film look and no ISO */
#define REC_VERSION_CURVE 4                 /* ... with a curve and no film */
#define REC_VERSION_FX 3                    /* the version of an archive with format v2 fields and no curve */
#define REC_VERSION_MIN 2
#define REC_HEAD 32
#define REC_ENTRY 4                         /* a record's own bytes before its payload */
#define REC_FAV 1u
enum { REC_COLOUR = 1, REC_MONO = 2 };

struct rec_head {
    u32 generation, bank, count, builtin_favs, length;
    signed char home;
    u8 kind;
    u16 version;                            /* read: the file's; written: 0 for REC_VERSION_MIN */
};
/* Room for count records of payload bytes each */
#define REC_SIZE(count, payload) (REC_HEAD + (count) * (REC_ENTRY + (payload)) + 4)

/* The file at path into buf: 0 none on the card, -1 unreadable (too long, short read), else its length */
int rec_load(const omk_api *api, omk_mod *m, const char *path, u8 *buf, u32 cap);
/* Boot only: when set, 1 for a file known not to be in the module folder (one listing instead of an open per missing
 * file, about 5 ms each on the camera); rec_load then answers missing without opening it */
extern int (*rec_absent)(const char *path);
/* The header of a whole file of n bytes: 1 valid (magic, version, length, CRC, generation for the slot), else 0 */
int rec_head_read(const u8 *buf, u32 n, int slot, struct rec_head *h);
/* The record at *at (start: REC_HEAD): its payload, length and flags; 0 - past the end or malformed */
int rec_next(const u8 *buf, const struct rec_head *h, u32 *at, const u8 **payload, u32 *length, u32 *flags);
/* Writing: the header, then each record, then rec_close (length and CRC). 0 - no room */
u32 rec_open(u8 *buf, const struct rec_head *h);
int rec_put(u8 *buf, u32 cap, u32 *at, const void *payload, u32 length, u32 flags, u8 kind);
u32 rec_close(u8 *buf, u32 at, u32 *crc);
/* The one file buffer both kinds share: REC_BUF bytes (recfile.c) */
extern u8 *const rec_buf;
extern const u32 REC_BUF_SIZE;
#define REC_BUF REC_BUF_SIZE
/* Write n bytes to path and read them back in small pieces: 1 - the card holds exactly buf */
int rec_store(const omk_api *api, omk_mod *m, const char *path, const u8 *buf, u32 n);

#endif
