/* The recipe file (omkit3/DECISIONS.md D270): every recipe of the photographer's, colour and black and white, in one text
 * file that LookLab reads and writes too, RECIPES.TXT in the module's folder, and the camera's own safety copy of it,
 * RECIPES.BAK. docs/FORMATS.md "RECIPES.TXT" has the lines:
 *
 *   # Caduceus recipes 1, save 41          the format, and the number of the camera's last save in it
 *   # Film Teal look: <code>             a film that recipes here are made on, its tables and slider values (film.h film_carry)
 *   # Favourites, # Group Street, ..   a tab and "Recipe: Golden Hour" for each thing in it (groups.h)
 *   # As it came Caduceus Teal look: <code>    a recipe with its film before it was changed in the camera (studioarchive.h came)
 *   41* Caduceus Portra 400: <code>        a colour recipe: the save it was last changed in, * a favourite; then the line
 *                                          of photonote.h, with nothing left out
 *   + <code>                               what the recipe above was mixed from (studioarchive.h), which only Studio reads
 *   Caduceus-BW Red Filter: <code>         a black and white one (0: never changed in the camera)
 *   # End: 3 recipes                       a file cut short has none
 *
 * A save writes the safety copy, reads it back, then writes the file itself and reads that back: one of the two is whole at
 * every moment. The file is used where it is whole; else the safety copy. A whole file that is not the safety copy came
 * from a computer: recipes changed in the camera after the save it was made from are then missing from it, and Studio asks
 * about them (recipes_newer). Until the answer a save writes the file alone, under the number it came with, and the
 * safety copy keeps them (D331). Plain C, also built on the host */
#ifndef RECFILE_H
#define RECFILE_H
#include "caddrv.h"
#include "studioarchive.h"
#include "mono.h"

#define RF_FILE "RECIPES.TXT"
#define RF_BAK "RECIPES.BAK"
#define RF_FORMAT 2                         /* a file of a later one is read, and left alone. 1: no film in it, and written so,
                                               for a card from before D410; such a card only reads a 2 (it would drop the films) */

/* Both libraries from the card. 1 - they can be saved; 0 - read only (no whole copy, a later format, too many recipes: the
 * files stay as they are). No file at all: the starters, writable */
int recipes_read(const omk_api *api, omk_mod *m, struct studio_archive *colour, struct mono_archive *mono);
/* Write both. 1 - on the card, read back; 0 - not (busy, another file there than the one read, a write that failed) */
int recipes_write(const omk_api *api, omk_mod *m, const struct studio_archive *colour, const struct mono_archive *mono);
/* D333: RECIPES.TXT could not be read in full: 1 - damaged, what is shown is the safety copy; 2 - whole, but not all of its
 * + lines. The next recipes_write first keeps the file as recipes_kept_name(), DAMAGED1.TXT to DAMAGED9.TXT; 0 after it.
 * With all nine taken by others the recipes are read only */
int recipes_damaged(void);
const char *recipes_kept_name(void);
/* The number the next save gets: what is changed for it carries it (studio_copy.saved, mono_look.saved) */
u32 recipes_next(void);
/* The safety copy's recipes that were changed in the camera after the save the file was made from, and are not in the
 * libraries. answer 0: their number, and they are owed an answer from here on. 1: put them in, a name in use with the next
 * number; -1 when there is not room for all, -2 when the copy cannot be read: then the libraries are not to be saved.
 * -1: without them. The next recipes_write is the answer's save; when it fails they are owed again */
int recipes_newer(const omk_api *api, omk_mod *m, struct studio_archive *colour, struct mono_archive *mono, int answer);
/* The first of "name", "name 2", "name 3".. for which used(name, ctx) is 0, at most LOOK_NAME characters */
void recipe_name(char out[LOOK_NAME + 1], const char *from, int (*used)(const char *name, void *ctx), void *ctx);

/* The file at path into buf: 0 none on the card, -1 unreadable (too long), else its length */
int rec_load(const omk_api *api, omk_mod *m, const char *path, u8 *buf, u32 cap);
/* Boot only: when set, 1 for a file known not to be in the module folder (one listing instead of an open per missing
 * file, about 5 ms each on the camera); rec_load then answers missing without opening it */
extern int (*rec_absent)(const char *path);
/* The core task's one file buffer */
extern u8 *const rec_buf;
extern const u32 REC_BUF_SIZE;
#define REC_BUF REC_BUF_SIZE
/* Its end, lent between two uses (D461): what is kept there is gone once rec_uses has changed. Whoever puts n bytes into
 * rec_buf says so with rec_used(n); a film's file is short enough to leave the end alone. 0: n does not fit */
extern u32 rec_uses;
void *rec_spare(u32 n);
void rec_used(u32 n);
/* Write n bytes to path and read them back in small pieces: 1 - the card holds exactly buf */
int rec_store(const omk_api *api, omk_mod *m, const char *path, const u8 *buf, u32 n);

#endif
