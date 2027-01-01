/* Studio's workspace (tools/profile-studio/design/STUDIO-UX-SPEC.md 5.2, MIGRATION.md section 2): one colour recipe
 * being edited, held as what it starts from, an optional blend with a second recipe, and the adjustments made over
 * them: value = clamp(recipe_mix(base, B, share) + adj). Changing the base or the blend keeps the adjustments. Plain C,
 * also built on the host (tests/test_studioflow.c) */
#ifndef WORKSPACE_H
#define WORKSPACE_H

#include "recipemix.h"

/* The settings one control can change: an index into the adjustments */
enum ws_param {
    WP_SAT = 0, WP_HUE = 12, WP_LIGHT = 24,             /* twelve colours each, clockwise from Yellow */
    WP_MIX = 36,                                        /* red, green, blue: hue, strength */
    WP_TINT = 42,                                       /* shadows, midtones, highlights: colour 0..11, strength 0..10 */
    WP_BALANCE = 48, WP_BLACKS, WP_WHITES, WP_SHADOWS, WP_MIDTONES, WP_HIGHLIGHTS, WP_CONTRAST, WP_AB, WP_GM,
    WP_SHARP,
    /* recipe format v2 (recipemix.h x[]) */
    WP_HALATION,                                        /* strength 0..5, radius -2..2, threshold -2..2 */
    WP_GLOW = WP_HALATION + 3,                          /* the same */
    WP_WBMODE = WP_GLOW + 3,                            /* enum rx_wb: chosen, not stepped from the base (below) */
    WP_KELVIN,                                          /* the Kelvin step, RX_KELVIN_LO..RX_KELVIN_HI */
    WP_GRAIN, WP_GRAIN_COLOUR,                          /* 0..RX_GRAIN_MAX each */
    WP_CLARITY, WP_SHADING,                             /* -RX_CLARITY_MAX..RX_CLARITY_MAX each */
    WP_GND, WP_GND_LINE, WP_GND_EDGE, WP_GND_TILT,      /* the graduated ND (recipemix.h RX_GND..RX_GND_TILT) */
    WP_GRAIN_TYPE,                                      /* the grain's tile (RX_GRAIN_TYPE): chosen, as the WB mode */
    WP_BASE, WP_BASE2,                                  /* R5-25: the camera base and a second one (enum rx_base), chosen */
    WP_BASE_MIX,                                        /* the second's share 0..RX_BASE_MIX_MAX (x 10 %) */
    WP_RGB,                                             /* R G B curves: RX_RGB's 15 points, 5 a channel */
    WP_GRADE = WP_RGB + RX_RGB_N,                       /* the colour grade, RX_GRADE's fields in order: */
    WP_GFINE = WP_GRADE, WP_GLUM = WP_GRADE + 3,        /*   each zone's fine hue, luminance */
    WP_GBLEND = WP_GRADE + 6, WP_GHUE, WP_GSAT, WP_GGLUM,   /*   the overlap; the global zone's hue, strength, luminance */
    WP_PINHOLE = WP_GRADE + RX_GRADE_N, WP_WEDGE,      /* R5-42: Pin Hole, White Edge (RX_PINHOLE, RX_WHITE_EDGE) */
    WP_ART,                                             /* the ART filters' effect (RX_ART): chosen, as the WB mode */
    WP_BORDER,                                          /* the border (RX_BORDER): - black, + white */
    WP_ISO,                                             /* D230: the recipe's ISO (RX_ISO): chosen, as the WB mode */
    WP_CSAT,                                            /* D341: the whole picture's saturation (RX_SAT) */
    WP_PARTS,                                           /* D341: the film's parts given up (RX_PARTS): no control, ws_part_open's */
    WP_COUNT
};
/* The Effects page's one choice (owner 2026-12-14: one effect at a time): not an adjustment of its own - it reads the
 * effect in force from the vignette, Pin Hole, White Edge and the ART effect, and choosing one sets those (ws_set,
 * ws_step, ws_reset take it; ws_get reads it) */
#define WP_EFFECT WP_COUNT
/* Round 53: Shade and Frame are the core's own masks (core 0080: Live View and stills), so they come before the ART
   effects made by the firmware's planner (stills only, [CADCOLOR] art_effects). RX_ART keeps its values (OMK_ART_*):
   ws_art_we / ws_we_art map between them */
/* Round 54: Soft Focus and Blur in Live View too (core 0081: a blurred copy; their stills the planner's), so only Star
   Light (a still of it hung the card write, round 49) stays behind art_effects */
enum ws_fx { WE_NONE, WE_VIGNETTE, WE_PINHOLE, WE_WEDGE, WE_SHADE_TB, WE_SHADE_LR, WE_FRAME, WE_SOFT, WE_BLUR_TB,
             WE_BLUR_LR, WE_STAR, WE_COUNT };
#define WE_ART WE_SHADE_TB                  /* the first from RX_ART */
#define WE_PLANNER WE_SOFT                  /* the first whose stills are the firmware planner's */
#define WE_GATED WE_SOFT                    /* the first offered only with art_effects (round 55: their stills hung) */
typedef char ws_fx_count_ok[WE_COUNT == WE_ART + RX_ART_EFFECTS ? 1 : -1];
int ws_art_we(int rx);                      /* RX_ART 1..RX_ART_EFFECTS -> its WE_*; else WE_NONE */
int ws_we_art(int e);                       /* WE_ART.. -> RX_ART; else 0 */
extern const char *const ws_effect_names[WE_COUNT];
/* The effect in force (enum ws_fx): the ART effect, else White Edge, else Pin Hole, else the vignette - the core's
   order when a recipe has several */
int ws_effect(const struct recipe *v);
/* Where it works and what it costs, a line */
const char *ws_effect_note(int e);
#define WP_V1_COUNT WP_HALATION             /* the adjustments before format v2 (a saved blend's first section) */
/* The WB mode is a choice, not an amount: its adjustment is the mode chosen + 1 (0: the base's mode), so a change of
 * base or blend keeps the mode chosen */
#define WS_NEUTRAL (-1)                     /* base_src: neutral settings */
#define WS_CAPTURE (-2)                     /* base_src: the Colour Profile's settings as they are */
#define WS_OFF (-1)                         /* blend: none */
#define WS_KEPT (-3)                        /* base_src, blend: the values a saved blend kept (no library index) */

struct ws_draft {
    int src;                                /* the library index it was opened on, -1 a new recipe */
    int base_src;                           /* Start from: WS_NEUTRAL, WS_CAPTURE or a library index */
    struct recipe base, b;                  /* the values of Start from and Blend with (values, not references) */
    int blend;                              /* Blend with: a library index, WS_KEPT, WS_OFF */
    int share;                              /* B's share 0..100 % */
    signed char adj[WP_COUNT];
    struct rx_curve curve;                  /* the freeform tone curve edited in Points mode, when curve_own */
    int curve_own;                          /* 0: the curve is the base's (and blend's); 1: `curve`, as edited */
    int dirty;
};

int ws_lo(int p);
int ws_hi(int p);
int ws_get(const struct recipe *r, int p);
/* The recipe the draft gives; the look's copies of hue, lightness, Sharpness and the WB switch follow the values */
void ws_value(const struct ws_draft *d, struct recipe *out);
/* Setting p to v (held in range; a tint colour wraps): the adjustment follows */
void ws_set(struct ws_draft *d, int p, int v);
void ws_step(struct ws_draft *d, int p, int steps);
/* D341: a film taken apart (filmfit.h). ws_shown: the draft's recipe as its sliders and curves should show it, a film's parts at
 * what the film does. ws_part: the part (enum film_part) of a film that setting p is of, 0 none. ws_part_open: these parts as sliders
 * from now on - the draft's values become those shown; the parts opened. ws_edit: ws_step on what is shown: the part of p is
 * opened first. One that cannot be opened stays the film's with the step over it, as ws_step alone. ws_part_close: these
 * parts as the draft's start has them again (the film's own). ws_part_take: a part from another recipe (ff_take): 1, or 0 not possible */
void ws_shown(const struct ws_draft *d, struct recipe *out);
int ws_part(int p);
int ws_part_open(struct ws_draft *d, int parts);
void ws_edit(struct ws_draft *d, int p, int steps);
void ws_part_close(struct ws_draft *d, int parts);
int ws_part_take(struct ws_draft *d, const struct recipe *from, int part);
/* The adjustment of p dropped: the value is the base's (and blend's) again */
void ws_reset(struct ws_draft *d, int p);

/* Tools and their controls */
enum ws_tool { WT_BASE, WT_WB, WT_TONE, WT_COLOUR, WT_MIX, WT_SPLIT, WT_DETAIL, WT_FX, WT_ISO, WT_COUNT, WT_PARTS = WT_COUNT };   /* the rail's order (owner
                                                                  2026-12-14: light, then colour, then detail); WT_PARTS: the strip's page of
                                                                  where each part comes from (D434), no tool of the panels */
enum ws_kind {
    CK_NUM,                                 /* one value, either dial */
    CK_PAIR,                                /* front and rear values (a tint: colour and strength) */
    CK_START, CK_BLEND, CK_AMOUNT,          /* the Base tool's rows (the caller resolves recipes) */
    CK_OFF,                                 /* shown but not available: `note` says why */
    CK_KELVIN,                              /* one value, either dial, only while the WB mode is Kelvin (else `note`) */
};
struct ws_ctl {
    const char *label, *note;               /* note: of a CK_OFF or CK_KELVIN row; of a CK_NUM row, shown under it */
    signed char kind, front, rear;          /* params (enum ws_param), -1 none */
};
#define WS_CTLS 12
/* Whether control c acts on the recipe v: 0 - it is shown dimmed and its note says why */
int ws_ctl_on(const struct ws_ctl *c, const struct recipe *v);
/* R5-15: Detail's shape controls (an effect's radius and threshold, the ND's edge) while their effect is off: not
   shown and not a stop. c: the tool's controls as ws_controls gave them, i: the one asked about */
int ws_ctl_hidden(const struct ws_ctl *c, int i, const struct recipe *v);
extern const char *const ws_tool_names[WT_COUNT];
#define WS_VIEWS 3
extern const char *const ws_view_names[WT_COUNT][WS_VIEWS];
int ws_views(int t);                                    /* a tool's views (INFO cycles them), at least 1 */
extern const char *const ws_sectors[12];
/* Tool t's controls: their number. The Colour tool's are its tabs, Hue, Saturation and Lightness, acting on sector
 * (Up and Down choose the sector there, the rear dial the tab) */
int ws_controls(int t, int sector, struct ws_ctl out[WS_CTLS]);
/* Round 28 (owner): the Base page's camera base and Mix in, and the stills-only effects (halation, glow, clarity,
 * vignette, the graduated ND) left out of Studio until they are rethought; [CADCOLOR] camera_base, effects = on */
extern int ws_base_on, ws_effects_on;
extern int ws_art_on;                       /* [CADCOLOR] art_effects (round 49, default off): the ART effects offered */
int ws_effect_count(void);
/* The Tone curve's channel (owner 2026-12-14): 0 RGB - the tone's points and Contrast; 1..3 R, G, B - that channel's
   five points (WP_RGB) */
extern int ws_channel;
#define WS_CHANNELS 4
/* The Colour grade's zone (owner 2026-12-14, RapidRaw's three wheels and its global one): 0 shadows, 1 midtones,
   2 highlights - Hue, Saturation, Luminance, then Blending and Balance; 3 global - its Hue, Saturation, Luminance */
extern int ws_zone;
#define WS_ZONES 4
/* A zone's hue (0..35, 10 degrees a step in the tints' order: 0 Yellow, 3 Orange ...), and its hue in degrees as a
   colour wheel's (0 red, 60 yellow, 120 green) */
int ws_grade_pos(const struct recipe *v, int zone);
int ws_grade_deg(int pos);
/* A short text of the tool's state for the tool list, from the value (Base: the caller's) */
const char *ws_summary(int t, const struct recipe *v, char buf[16]);
/* The text of a value: "+2", "0", "Orange", "Off" */
const char *ws_text(const struct recipe *v, int p, char buf[16]);
/* Paste from (owner roadmap, as Lightroom's sync): tool t's settings set to src's, the other tools' left as they are.
 * The number of settings that changed; 0 for Base (no settings of its own) */
int ws_paste(struct ws_draft *d, int t, const struct recipe *src);
/* 1 - tool t is set the same in both */
int ws_same(int t, const struct recipe *a, const struct recipe *b);


#endif
