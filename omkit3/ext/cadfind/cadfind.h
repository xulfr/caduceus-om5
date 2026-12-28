/* CADFIND's public side: the subject a detector looks for, the service "cadfind.subject". For Studio and for the camera's own
 * controls (CADDRV): what can be chosen is what the card holds, one detector a kind of subject. CPU 0. */
#ifndef CADFIND_H
#define CADFIND_H

#include "omk_types.h"

#define CADFIND_SVC "cadfind.subject"
#define CADFIND_SVC_VERSION 1
#define CADFIND_NAME 13                     /* a subject's name with its terminator, for the screen */
#define CADFIND_OFF 0u                      /* the choice "Off"; 1..count - a detector of the card */

typedef struct {
    u32 version, size;
    u32 (*count)(void);                     /* detectors on the card: choices 0..count */
    const char *(*name)(u32 choice);        /* "Off", "Birds", ...; 0 - no such choice */
    u32 (*get)(void);                       /* the choice in force */
    int (*set)(u32 choice);                 /* 0; -1 no such choice. In force within about a second, kept over power-off */
} cadfind_subject;

#endif
