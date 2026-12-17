/* Stock picture modes edited in Studio (owner, 2026-12-14): each of the camera's own picture modes has settings of its
 * own - Contrast, Sharpness, Saturation and Gradation of i-Enhance, Vivid, Natural, Muted and Portrait, i-Enhance's
 * effect, Monotone's filter and toning, and each ART filter's effect (and the monochrome ones' filter and toning). They
 * are the camera's own settings (core API 49, prof_write): Studio writes them straight to the camera as they change,
 * no card copy. Ids and values: OMKit docs/platform/om5m2/picture-modes.md 4.5 (E148 1.1, static).
 * Plain C, also built on the host */
#ifndef STOCKEDIT_H
#define STOCKEDIT_H

#include "omk_types.h"

#define SE_MAX 6                            /* controls of one mode at most */

enum se_kind {
    SE_SLIDER,                              /* -2..2 */
    SE_GRADATION,                           /* 0 Low Key, 1 Normal, 2 High Key, 3 Auto; listed Auto, Normal, High, Low */
    SE_ENHANCE,                             /* i-Enhance's effect -1 Low, 0 Standard, 1 High */
    SE_FILTER,                              /* 0..4 None, Yellow, Orange, Red, Green */
    SE_TONING,                              /* 0..4 None, Sepia, Blue, Purple, Green */
    SE_EFFECT                               /* an ART effect code 0..9, those of `set` */
};

struct se_ctl {
    u16 cell;                               /* the camera's setting */
    u8 kind;                                /* enum se_kind */
    u8 what;                                /* SE_SLIDER: 0 Contrast, 1 Sharpness, 2 Saturation */
    u16 set;                                /* SE_EFFECT: the codes the filter offers, a bit each */
};

/* The controls of picture mode `mode` (the UI's number, as core API 36 gives it) into c, at most SE_MAX; 0 none (a
 * mode without settings of its own here: Custom, e-Portrait, Underwater, Color Creator) */
int se_controls(u32 mode, struct se_ctl *c);
/* A control's name ("Contrast", "Effect", ...) and the name of value v ("+1", "Normal", "Star Light", ...) */
const char *se_name(const struct se_ctl *c);
const char *se_text(const struct se_ctl *c, s32 v, char buf[8]);
/* v moved `steps` places along the control's own list (as the camera lists it), clamped at its ends */
s32 se_step(const struct se_ctl *c, s32 v, s32 steps);
/* The place of v in that list, 0..n-1 (n: se_count); its default (0; Gradation Normal) */
int se_place(const struct se_ctl *c, s32 v);
int se_count(const struct se_ctl *c);
s32 se_default(const struct se_ctl *c);
/* 1 - v is one of the control's values */
int se_valid(const struct se_ctl *c, s32 v);

#endif
