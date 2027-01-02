/* The recipe a photo was taken with, as a line of text in the photo itself (omkit3/DECISIONS.md D130): the camera writes it
 * into the EXIF UserComment of the JPEG and the ORF while it makes them (core's exif_comment), so no file is opened again.
 *
 *     Caduceus Portra 400: <the values>
 *
 * The values are what the colour tables were made from, so that Studio can undo them on the saved photo: packed bits with a
 * check sum, in the 85 characters of ZeroMQ's Z85 (no space, quote, backslash or ~). At most PN_MAX characters: the last 9 of
 * UserComment's 117 are core's own (" RAWFX=ok"). A part that is all 0 takes one bit.
 *
 * Behind them (D240) the rest of the recipe, which no table is made from, so that the photo passes the whole of it on: LookLab
 * opens it, and a recipe file is made of such lines (recfile.h). A reader from before D240 stops in front of it. The
 * values of the tables always fit; the rest is shortened, and says so, where the text would grow past PN_MAX (pn_whole).
 * New fields: another group at the end of pn_part and of looklab/photocode.js's table, 0 = off; never one in between.
 * docs/FORMATS.md, "The recipe in a photo".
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
#define PN_LINE 128                         /* a line of a recipe file: nothing has to be left out there */
#define PN_TAG "Caduceus"

enum pn_whole {
    PN_TABLES,                              /* what the tables are made from: a photo from before D240, or no room */
    PN_ALL,                                 /* the whole recipe */
    PN_NO_CELLS                             /* ... but `cells`, for which there was no room */
};

struct pn_note {
    char name[LOOK_NAME + 1];               /* the recipe's, "" not known */
    u8 slot;                                /* Colour Profile 1..3, 0 Color Creator: another picture mode, another photo */
    signed char hue[12], light[12], mix[6], tints[6], balance, blacks, whites;     /* as prof_t's (cadcolor.c) */
    signed char ab, gm;                     /* the white balance shift the recipe sets */
    signed char base[3], rgb[RX_RGB_N], grade[RX_GRADE_N];
    signed char cells[FILM_CELLS];          /* the recipe's camera settings (film.h). A photo's own are in its maker's notes */
    u32 film;
    struct rx_curve curve;
    u8 whole;                               /* enum pn_whole; to write: PN_ALL asks for all that fits */
    signed char wb, kelvin, sharp;          /* RX_WB, RX_KELVIN, EV_SHARP */
    signed char optics[6];                  /* RX_HALATION's three, RX_GLOW's */
    signed char grain[3];                   /* RX_GRAIN, RX_GRAIN_COLOUR, RX_GRAIN_TYPE */
    signed char clarity, shading;
    signed char gnd[4];                     /* RX_GND.. */
    signed char art[3];                     /* RX_PINHOLE, RX_WHITE_EDGE, RX_ART */
    signed char border, iso;                /* RX_BORDER, RX_ISO (CADCOLOR 0.77) */
    signed char sat, parts;                 /* RX_SAT, RX_PARTS (D341) */
    signed char cut;                        /* 1: the recipe's settings that no table is made from had no room, but these two */
    signed char zero;                       /* 1: a white balance shift is set, to 0 and 0 (CADCOLOR 0.78) */
};

/* The text for n, ended with 0: its length; 0 - a value out of its range, or more set than there is room for what the tables
 * are made from (no text: a photo that says too little would be undone wrongly) */
int pn_write(const struct pn_note *n, char out[PN_MAX + 1]);
/* The same for a line of a recipe file: the whole recipe always */
int pn_line(const struct pn_note *n, char out[PN_LINE + 1]);
/* The text t[0..len-1] (of a photo's field: PN_MAX of it) back: 1 - a whole one of ours; 0 - not (n is then all 0) */
int pn_read(const char *t, u32 len, struct pn_note *n);
/* UserComment's PN_FIELD characters t start as ours do, whole or not */
int pn_ours(const u8 *t);
/* The fields of n that are x's (RX_COUNT, recipemix.h) from it, and back; not the film, the base, the curves and the grade */
void pn_x_get(const signed char *x, struct pn_note *n);
/* n as a recipe. What the photo does not say is the camera's own (white balance) or 0 */
void pn_recipe(const struct pn_note *n, struct recipe *r);
/* A recipe as a note of the whole of it: pn_recipe gives it back */
void pn_of(const struct recipe *r, struct pn_note *n);
/* n bytes are this many characters */
#define PN_Z85(n) ((n) / 4 * 5 + ((n) % 4 ? (n) % 4 + 1 : 0))
/* b[0..n-1] (with 0s up to the next multiple of 4) as text, not ended: its length; and back: the bytes, 0 - not such a
 * text or longer than cap */
u32 pn_z85(const u8 *b, u32 n, char *out);
u32 pn_unz85(const char *t, u32 len, u8 *b, u32 cap);
/* The check sum of a name and the bytes b[2..n-1]: 16 bits, kept in b[0] and b[1] */
u32 pn_sum(const char *name, u32 len, const u8 *b, u32 n);

#endif
