#ifndef STUDIOARCHIVE_H
#define STUDIOARCHIVE_H
#include "editui.h"
#include "looks.h"
#include "omk_api.h"
#define STUDIO_COPIES 8
struct studio_copy { look_t look; signed char values[EV_COUNT]; };
struct studio_archive {
    u32 version, generation, bank, stars, count;
    struct studio_copy copies[STUDIO_COPIES];
    u32 crc;
};
/* Read the newest verified generation for this imported bank. Missing pair = empty.
 * Existing but unrecognised pair = read only, so the photographer can recover it. */
int studio_read(const omk_api *,omk_mod *,u32 bank,struct studio_archive *);
int studio_write(const omk_api *,omk_mod *,struct studio_archive *);
#endif
