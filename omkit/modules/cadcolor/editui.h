/* CADCOLOR's profile editor (roadmap phase 7b): Caduceus's own settings of one Color Profile, edited inside the shelf's
 * visit and drawn by Codex's portable editors (firmware/om5ii/cardblock/c/shelf/editor.c) into a CANI display list
 * (core API 28). Plain C, also built on the host (tests/test_editui.c).
 *
 * Pages (UP / DOWN): Hue, Lightness (12 colours, -7..7), Colour mix (red, green, blue: hue -7..7 on the front dial,
 * strength -7..7 on the rear), Shadow, Midtone and Highlight tint (colour 0..11 on the front dial, strength 0..10 on the
 * rear), Tint balance (-5..5), Blacks / whites (front / rear, -7..7), Sharpness (-5..2: below the camera's -2 for
 * stills only). LEFT / RIGHT choose the colour or channel; on a page with one value per dial either dial turns it.
 * INFO sets the page's value(s) under the cursor back to 0. OK keeps the draft, MENU drops it */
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

enum edit_page { EP_HUE, EP_LIGHT, EP_MIX, EP_SHADOWS, EP_MIDTONES, EP_HIGHLIGHTS, EP_BALANCE, EP_TONE, EP_SHARP,
                 EP_COUNT };
enum edit_key { EK_UP, EK_DOWN, EK_LEFT, EK_RIGHT, EK_FRONT, EK_REAR, EK_OK, EK_MENU, EK_INFO };
enum edit_result { ER_NONE, ER_REDRAW, ER_SAVE, ER_CANCEL };

struct edit {
    int open, page, lane;
    signed char v[EV_COUNT];
    signed char tone[3];                    /* the profile's tone, shadows, midtones, highlights (the curve only) */
};

void edit_open(struct edit *e, const signed char v[EV_COUNT], const signed char tone[3]);
/* steps: the dial's signed steps (EK_FRONT, EK_REAR); the editor closes on ER_SAVE and ER_CANCEL */
enum edit_result edit_key(struct edit *e, enum edit_key key, int steps);
/* Values out of their ranges: 0 - none, else the first bad index + 1 */
int edit_check(const signed char v[EV_COUNT]);
/* The open editor's CANI bytes in buf, their number; 0 - the frame did not fit */
struct editor_canvas;
void edit_instrument(const struct edit *, const struct editor_canvas *);
u32 edit_frame(u8 *buf, u32 cap, const struct edit *e);

#endif
