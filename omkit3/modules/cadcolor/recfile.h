/* The recipe files (omkit3/DECISIONS.md D270, D463), in OMKIT\RECIPES, a folder that no module owns, so that it is easy to find:
 *
 *   IMPORT.TXT   the loaded recipes: a release's starters, or LookLab's list. Studio never writes it. Deleted: they are gone
 *   CAMERA.TXT   the camera's own: every recipe made or changed here, whole, the groups, and what was taken off the lists. Only
 *                Studio writes it. Deleted: the loaded ones are as they came, and nothing else is there
 *
 * In Studio they are one list. A recipe of CAMERA.TXT with the name of a loaded one stands in its place (studio_copy.loaded,
 * changed), and Restore reads the loaded one again; without that one it is a recipe like any other. docs/FORMATS.md "Recipe files" has
 * the lines, the same in both:
 *
 *   # Caduceus recipes 1, save 41          the format, and the number of the camera's last save in it
 *   # Film Teal look: <code>             a film that recipes here are made on, its tables and slider values (film.h film_carry)
 *   # Favourites, # Group Street, ..   a tab and "Recipe: Golden Hour" for each thing in it (groups.h)
 *   41* Caduceus Portra 400: <code>        a colour recipe: the save it was last changed in, * a favourite; then the line
 *                                          of photonote.h, with nothing left out
 *   + <code>                               what the recipe above was mixed from (studioarchive.h), which only Studio reads
 *   Caduceus-BW Red Filter: <code>         a black and white one (0: never changed in the camera)
 *   # End: 3 recipes                       a file cut short has none
 *
 * A save writes CAMERA.BAK, reads it back, then CAMERA.TXT, and reads that back: one of the two is whole at every moment.
 * CAMERA.TXT is used where it is whole; else the safety copy. No CAMERA.TXT at all is the photographer's doing, and the safety
 * copy has no say in it, unless CAMERA.NEW is there: a save was under way.
 *
 * Before D463 there was one file, RECIPES.TXT in the module's folder. Without a CAMERA.TXT its recipes are the camera's own; the first
 * save writes them to CAMERA.TXT and leaves one line in it, RF_MOVED. Plain C, also built on the host */
#ifndef RECFILE_H
#define RECFILE_H
#include "caddrv.h"
#include "studioarchive.h"
#include "mono.h"
#include "omk_folder.h"

#define RF_FOLDER "RECIPES"
#define RF_LOADED RF_FOLDER "/IMPORT.TXT"
#define RF_FILE RF_FOLDER "/CAMERA.TXT"
#define RF_BAK RF_FOLDER "/CAMERA.BAK"
#define RF_NEW RF_FOLDER "/CAMERA.NEW"
#define RF_OLD "RECIPES.TXT"
#define RF_OLD_BAK "RECIPES.BAK"
#define RF_MOVED "# Moved to OMKIT/RECIPES/CAMERA.TXT"
#define RF_FORMAT 2                         /* a file of a later one is read, and left alone. 1: no film in it, and written so,
                                               for a card from before D410; such a card only reads a 2 (it would drop the films) */

/* core's service for that folder, set by the caller before any of these; 0: no recipes, and none saved */
extern const omk_folder *rec_folder;
/* When set, 1 for a film of a file's own (film.h film_carry) that is in use beside the recipes: it is saved too */
extern int (*rec_film_used)(u32 id);

/* Both libraries from the card. 1 - they can be saved; 0 - read only (no whole copy, a later format, too many recipes in
 * the camera's file: it stays as it is). No file at all: no recipes, writable. Loaded recipes that find no room are left out */
int recipes_read(const omk_api *api, omk_mod *m, struct studio_archive *colour, struct mono_archive *mono);
/* Write the camera's file. 1 - on the card, read back; 0 - not (busy, another file there than the one read, a write that failed) */
int recipes_write(const omk_api *api, omk_mod *m, const struct studio_archive *colour, const struct mono_archive *mono);
/* A changed recipe of the loaded file as it came, in its place in the library: colour recipe i, or black and white one i of mono. 1;
 * 0 - the file is not the one that was read */
int recipes_restore(const omk_api *api, omk_mod *m, struct studio_archive *colour, struct mono_archive *mono, int bw, u32 i);
/* D333: the camera's file could not be read in full: 1 - damaged, what is shown is the safety copy; 2 - whole, but not all of its
 * + lines. The next recipes_write first keeps the file as recipes_kept_name(), DAMAGED1.TXT to DAMAGED9.TXT; 0 after it.
 * With all nine taken by others the recipes are read only */
int recipes_damaged(void);
const char *recipes_kept_name(void);
/* The number the next save gets: what is changed for it carries it (studio_copy.saved, mono_look.saved) */
u32 recipes_next(void);
/* The first of "name", "name 2", "name 3".. for which used(name, ctx) is 0, at most LOOK_NAME characters */
void recipe_name(char out[LOOK_NAME + 1], const char *from, int (*used)(const char *name, void *ctx), void *ctx);

/* The file at path, in the module's folder or FOLDER/NAME (rec_folder), into buf: 0 none on the card, -1 unreadable (too long), else its length */
int rec_load(const omk_api *api, omk_mod *m, const char *path, u8 *buf, u32 cap);
/* Boot only: when set, 1 for a path known not to be there (one listing instead of an open per missing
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
