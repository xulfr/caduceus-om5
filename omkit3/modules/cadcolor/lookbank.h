/* Look files whose looks are whole recipes (D242): LookLab's for this camera, RECIPES.TXT - lines of text as a photo carries
 * them (photonote.h), the first LOOK_MAX good ones; any other line is counted, unless it is empty or starts with # - and
 * the look files of the other Caduceus cameras (docs/FORMATS.md "Looks from other cameras"):
 *   OM-3 (androidfanman/caduceus-om3): LOOKS.BIN "OM3P", with CURVES.BIN and FILMISO.BIN beside it, or all
 *   in one FILMS.BIN "OMFS"
 *   E-P7 (cakelesscoder/caduceus-ep7): LOOKS.BIN "EP7B", versions 3 and 4
 * The files are read where their own camera has them, \OM3MOD and \EP7MOD at the top of the card (core.card_read, D140), or
 * in OMKIT/CADCOLOR, as they are. Nothing is written to those two folders. Each is checked as its own camera checks it: one that fails is left out
 * whole. What Studio has no setting for is dropped; a look that would be a different picture without it (monochrome,
 * Channel Swap) is left out and counted. Plain C, also built on the host (tests/test_lookbank.c) */
#ifndef LOOKBANK_H
#define LOOKBANK_H

#include "caddrv.h"
#include "omk_cardread.h"
#include "looks.h"
#include "recipemix.h"

#define BANK_EP7_LOOKS 32
#define BANK_FILE_MAX 4352                          /* RECIPES.TXT: LOOK_MAX lines of PN_LINE and some; an E-P7 file has 2624 */
#define BANK_CURVES 432                             /* CURVES.BIN */
#define BANK_ISO 176                                /* FILMISO.BIN (D234) */
enum bank_kind { BANK_UNKNOWN, BANK_OM5, BANK_OM3, BANK_EP7, BANK_NOTES };

/* Whose file it is, by its first bytes */
int bank_kind(const u8 *buf, u32 len);
/* The service for the other cameras' folders, 0 without it: then a path there opens nothing */
void bank_cards_use(const omk_cardread *svc);
/* `path` for reading: a name of the module's own folder, or "FOLDER\NAME" at the top of the card */
omk_file *bank_open(const omk_api *api, omk_mod *m, const char *path);
/* Core API: the file `path` (as bank_open's), or, when that is a FILMS.BIN, its part called `part`, into buf. Its length; 0 - none there,
 * longer than cap or damaged */
u32 bank_file(const omk_api *api, omk_mod *m, const char *path, const char *part, u8 *buf, u32 cap);
/* The looks of an OM-3 or E-P7 file into out (LOOK_MAX of them), *skipped: the looks left out. curves: CURVES.BIN's bytes
 * or 0 (an invalid one is ignored, as on the OM-3); iso: FILMISO.BIN's, the same. Their number; -1 - not a file its own camera would take */
int bank_parse(const u8 *buf, u32 len, const u8 *curves, u32 curves_len, const u8 *iso, u32 iso_len,
               struct recipe *out, int *skipped);

#endif
