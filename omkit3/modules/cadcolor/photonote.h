/* The recipe a photo was taken with, as a line of text in the photo itself (omkit3/DECISIONS.md D130): the camera writes it
 * into the EXIF UserComment of the JPEG and the ORF while it makes them (core's exif_comment), so no file is opened again.
 *
 *     Caduceus Portra 400: <the values>
 *
 * The values are what the colour tables were made from, so that Studio can undo them on the saved photo: packed bits with a
 * check sum, in the 85 characters of ZeroMQ's Z85 (no space, quote, backslash or ~). At most PN_MAX characters: the last 9 of
 * UserComment's 117 are core's own (" RAWFX=ok"). Everything a recipe can hold fits; a part that is all 0 takes one bit.
 *
 * Plain C, also built on the host (tests/test_photonote.c) */
#ifndef PHOTONOTE_H
#define PHOTONOTE_H

#include "omk_types.h"
#include "looks.h"
#include "recipemix.h"
#include "film.h"

#define PN_FIELD 117                        /* UserComment's characters after its 8 byte code */
#define PN_MAX 108
#define PN_TAG "Caduceus"

struct pn_note {
    char name[LOOK_NAME + 1];               /* the recipe's, "" not known */
    u8 slot;                                /* Colour Profile 1..3, 0 Color Creator: another picture mode, another photo */
    signed char hue[12], light[12], mix[6], tints[6], balance, blacks, whites;     /* as prof_t's (cadcolor.c) */
    signed char ab, gm;                     /* the white balance shift the recipe sets */
    signed char base[3], rgb[RX_RGB_N], grade[RX_GRADE_N];
    signed char cells[FILM_CELLS];          /* the camera's settings: written with a film alone, else the maker's notes have them */
    u32 film;
    struct rx_curve curve;
};

/* The text for n, ended with 0: its length; 0 - a value out of its range (no text) */
int pn_write(const struct pn_note *n, char out[PN_MAX + 1]);
/* The text t[0..len-1] back: 1 - a whole one of ours; 0 - not (n is then all 0) */
int pn_read(const char *t, u32 len, struct pn_note *n);
/* UserComment's PN_FIELD characters t start as ours do, whole or not */
int pn_ours(const u8 *t);

#endif
