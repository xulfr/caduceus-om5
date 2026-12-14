/* CADCOLOR's settings draft: the layout of its values (EV_*), as Studio's recipes and CURRENT.DAT keep them, and
 * their ranges (edit_check). The compact shelf's editor over it (roadmap phase 7b: pages, keys, frames) was removed on
 * 2026-12-10 with the shelf; Studio edits through workspace.c. Plain C, also built on the host (tests/test_editui.c) */
#ifndef EDITUI_H
#define EDITUI_H

#include "omk_types.h"

/* The draft: the layout of CADCOLOR's settings */
#define EV_HUE 0
#define EV_LIGHT 12
#define EV_MIX 24                           /* hue, strength of red, green, blue */
#define EV_TINTS 30                         /* colour, strength of shadows, midtones, highlights */
#define EV_BALANCE 36
#define EV_BLACKS 37
#define EV_WHITES 38
#define EV_SHARP 39                         /* -5..2; below -2 stills only, the stored Sharpness then -2 (core API 29) */
#define EV_COUNT 40

struct edit {
    signed char v[EV_COUNT];                /* the draft's values */
};

/* Values out of their ranges: 0 - none, else the first bad index + 1 */
int edit_check(const signed char v[EV_COUNT]);

#endif
