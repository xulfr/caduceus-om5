/* CADBIRD: a detected subject handed to the camera's own autofocus, OM-5 Mark II 1.1 (OMKIT\EXT\CADBIRD.OMX).
 * The public side: the service "cadbird.subject". A detector offers what it found; the autofocus takes the body's centre
 * while the offer is fresh. Coordinates are the firmware's AF frame: 640 x 480 over the whole Live View picture, x and y
 * the centre of the box. Research: research/OM5II-BIRD-DETECT-2026-12-24.md. */
#ifndef CADBIRD_H
#define CADBIRD_H

#include "omk_api.h"

#define CADBIRD_SVC "cadbird.subject"
#define CADBIRD_SVC_VERSION 3
#define CADBIRD_KEEP_MAX_MS 1000            /* the longest an offer may stand */

/* Where the C-AF takes a place (0x6072394a): outside it an offer does nothing */
#define CADBIRD_X0 0x3e
#define CADBIRD_X1 0x242
#define CADBIRD_Y0 0x3c
#define CADBIRD_Y1 0x1a4

typedef struct {
    s16 x, y;                               /* the place to focus on, 0..639 and 0..479 */
    u16 w, h;                               /* its size; not used by the autofocus yet (its area keeps the stock cell) */
    u32 keep_ms;                            /* how long it stands without a new offer, 1..CADBIRD_KEEP_MAX_MS */
} cadbird_box;

typedef struct {
    u32 version, size;
    int (*offer)(const cadbird_box *b);     /* CPU 0: 0; -1 a bad box */
    void (*clear)(void);                    /* CPU 0: no subject from now on */
    int (*running)(void);                   /* version 2: 1 - the C-AF is at work now */
    int (*lent)(void);                      /* version 3: 1 - the camera's target is the subject's place, put there for an S-AF, and not
                                             * the photographer's */
} cadbird_subject;

#endif
