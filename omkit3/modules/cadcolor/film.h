/* Film looks: OMKit's film presets (OMKIT\FILMLOOK\*.ISP, docs/formats/isp.md) as looks of Studio (omkit3/DECISIONS.md
 * D111). FILMLOOK, their own module, cannot run beside CADCOLOR (the ISP colour service has one owner), so Studio reads
 * the same files from the same folder (core.folder_read, patch 0042) and publishes the preset's block itself, with the
 * recipe's settings over it.
 *
 * A recipe names its film by the CRC-32 of the file's name (RX_FILM, recipemix.h): no order of the folder, no copy of the
 * preset's tables in the library. A film that is not on the card gives the recipe's settings over the camera's own colours.
 *
 * Plain C, also built on the host (tests/test_film.c) */
#ifndef FILM_H
#define FILM_H

#include "omk_types.h"
#include "looks.h"

#define FILM_MAX 64                         /* files listed: as FILMLOOK's own list (OMK_LOOK_MAX) */
#define FILM_FOLDER "FILMLOOK"
#define FILM_FILE_NAME 40                   /* OMK_NAME_MAX */
#define FILM_FILE_MAX 16384                 /* the largest preset FILMLOOK reads */
#define FILM_CELLS 16                       /* a look's camera settings that act on the tables: 12 saturations, Contrast,
                                               Highlights, Midtones, Shadows (Sharpness stays the camera's cell) */
#define FILM_CONTRAST 12
#define FILM_HIGHLIGHTS 13
#define FILM_MIDTONES 14
#define FILM_SHADOWS 15

/* The parts of a film's tables that a recipe can give up, one by one, for the camera's own under its sliders (RX_PARTS) */
enum film_part {
    FILM_P_COLOUR = 1,                      /* the matrix: Colour Mix */
    FILM_P_SAT = 2,                         /* the gains of Cb and Cr: Saturation */
    FILM_P_TONE = 4,                        /* gamma and tone: the tone curve, R G B curves, black and white point */
    FILM_P_SHIFTS = 8,                      /* the sectors: each of the twelve colours' hue, lightness, saturation */
    FILM_P_ALL = 15
};

struct film {
    char file[FILM_FILE_NAME];              /* as the folder gives it */
    char stem[LOOK_NAME + 1];               /* the file's name without its extension, upper case, cut to a look name */
    char name[LOOK_NAME + 1];               /* what Studio shows */
    u32 id;                                 /* never 0 */
    u32 rgb;                                /* the band on its cassette, 0xRRGGBB */
    u8 mono;                                /* known to be black and white */
};

/* The films of the n files in names (room for FILM_MAX in out), by file name; a name that is no .ISP is left out: their
 * number */
int film_list(const char (*names)[FILM_FILE_NAME], u32 n, struct film *out);
/* The film with this id: its place, -1 none */
int film_find(const struct film *f, int n, u32 id);
/* The id in a recipe's fields and back (4 bytes, little endian) */
u32 film_id_get(const signed char *x);
void film_id_put(signed char *x, u32 id);
/* 1 - one of OMKit's black and white films, whether it is on the card or not */
int film_is_mono(u32 id);
/* A look's settings for film_edit */
void film_cells(const look_t *l, signed char cells[FILM_CELLS]);

/* A preset file of n bytes: its ISP block (OMK_ISPB_SIZE bytes in the file), or 0 and why not in *why. Only a block with
 * all five parts: Studio's settings need each of them to work on */
const u8 *film_block(const u8 *file, u32 n, const char **why);

/* The recipe's settings over the film's block:
 *  - the matrix: the film's after m (Colour Mix and the preview's white balance, Q7; 0 - none);
 *  - the tone: Shadows, Midtones and Highlights move the curve at the points FILMLOOK's own editor moves, Contrast its
 *    two ends apart;
 *  - each of the 12 colours' saturation, hue and lightness on the film's sectors, with the weights a Colour Profile has.
 * The tints, R G B curves and the freeform curve go over the film's gamma and tone as over the camera's (cadcolor.c) */
void film_matrix(u8 *block, const s16 m[9]);
void film_tone(u8 *block, const signed char cells[FILM_CELLS]);
void film_sectors(u8 *block, const signed char hue[12], const signed char light[12], const signed char sat[12]);
/* The parts in `parts` (enum film_part) are taken out of a film's block, as if it had none; film_keep: those not in `parts` are
 * put over `to`, a whole block of the camera's */
void film_drop(u8 *block, int parts);
void film_keep(u8 *to, const u8 *film, int parts);
/* A film that a recipe brings with it (D410): its tables in a line of a recipe file (recfile.h), made by LookLab from a LUT or from a
 * preset of the photographer's own, so that the recipe is one thing with no file beside it. Its id is the CRC-32 of its tables:
 * the same LUT is the same film on every card. docs/FORMATS.md "A film in the file" has the bits; looklab/filmpack.js writes them.
 * Nothing is unpacked until the film is used */
#define FILM_CARRY 24                       /* films carried at most */
#define FILM_POOL 28672                     /* their packed bytes at most; one is 0.9 to 1.5 KB */
#define FILM_PACKED 1600                    /* one at most */
/* Studio's sliders set to what a film does, part by part (filmfit.h) */
struct film_values {
    u8 parts;                               /* enum film_part: the ones that have values */
    signed char sat, mix[6], hue[12], light[12], cell[12], bw[2], rgb[15];
    u8 curve[8];
};
void film_carry_none(void);
/* One more: 1 - there now (or already), 0 - not one, -1 - no room */
int film_carry(const char *name, u32 len, const u8 *packed, u32 n);
/* The k'th of them, its packed bytes in *packed, *n; 0 - no more */
const struct film *film_carried(u32 k, const u8 **packed, u32 *n);
/* The one with this id, 0 none; its slider values, 0 none; its tables into block (OMK_ISPB_SIZE): 1, 0 - damaged or none */
const struct film *film_carried_find(u32 id);
const struct film_values *film_carried_values(u32 id);
int film_carried_block(u32 id, u8 *block);

/* The gamma and tone parts as arrays (3 x 256, 256) */
void film_gamma_get(const u8 *block, u16 *gamma);
void film_tone_get(const u8 *block, u16 *tone);

#endif
