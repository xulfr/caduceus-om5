/* Recipe mixing (Profile Studio plan, section 3): two colour recipes, A and B, blended into a new, independent draft.
 * Not the RGB Colour Mix instrument. Plain C, also built on the host (tests/test_recipemix.c); the browser's
 * tools/profile-studio/mix.mjs follows the same rules and is tested against the same vectors (tests/mix_vectors.h).
 *
 * A recipe is what applying it gives a Colour Profile: the look's camera cells (12 saturations, Contrast, Sharpness,
 * tone, the WB shift) and CADCOLOR's own settings (EV_*: hue and lightness of the 12 colours, Colour Mix, the three
 * tints, tint balance, blacks, whites, stills Sharpness), as CADCOLOR resolves a library entry (cadcolor.c).
 *
 * The rules, B's share w = 0..100 %:
 *  - w 0 is A exactly and w 100 is B exactly (every byte, the name aside);
 *  - signed continuous values: a + (b - a) * w / 100, the change from A rounded half away from zero, then held in the
 *    value's range (so mixing is symmetric about A: A -1, B -2 at 50 % gives -2, A 1, B 2 gives 2);
 *  - a tint (colour 0..11 on the wheel, strength 0..10): the strengths blend; the colour turns along the shorter way
 *    round (11 -> 0 is one step; six steps either way go clockwise) by the same share when both tints are on; when one
 *    tint is off (strength 0) its colour is ignored and the other's is kept; both off: A's colour, strength 0;
 *  - the WB shift: on when either recipe has one; a recipe without one then counts as no shift (0, 0) in the blend
 *    (neither: off, the stored values blend as they are);
 *  - the look's Sharpness cell stays -2..2; the stills value below it (EV_SHARP -5..-3) blends on its own;
 *  - "the larger share" is B's when w > 50, else A's (a tie goes to A, the recipe the draft starts from);
 *  - an effect (halation, glow): on or off as the recipe with the larger share has it; when on, its strength is the
 *    two strengths blended by the share (an effect that is off counts as strength 0), at least 1; its radius and
 *    threshold blend when both are on, else they are the one that is on's (neither: blended as they are);
 *  - the WB mode: the larger share's, except that two modes with a colour temperature (Daylight, Shade, Cloudy, Kelvin)
 *    that differ give Kelvin, their temperatures blended (in K, by the share) and held to the camera's nearest step.
 *    The Kelvin of a recipe not in Kelvin mode is the larger share's. The A-B / G-M shift blends as above on top.
 *  - the camera base (R5-25): each recipe gives each picture mode a share (RX_BASE's 10 - mix, RX_BASE2's mix, in tens);
 *    the blend's shares are A's x (100 - w) + B's x w, and it keeps the two largest (a tie: the lower mode first), the
 *    second's share of those two rounded to tens (0: none);
 *  - the film (RX_FILM): the larger share's, a film or none - two films' tables are not blended;
 *  - the ART effect and the border: the larger share's, or the other's when one has none;
 *  - the ISO (RX_ISO): the larger share's, an ISO or none;
 *  - Saturation (RX_SAT): by share; the parts of the film given up (RX_PARTS): with the film;
 * Monochrome recipes are not mixed (their filter and toning are discrete). */
#ifndef RECIPEMIX_H
#define RECIPEMIX_H

#include "looks.h"
#include "editui.h"

/* Recipe format v2 (ROADMAP section 3): the fields after the look and CADCOLOR's settings, x[RX_COUNT]. Every one is 0
 * in a recipe saved before them (and in a look from LOOKS.BIN): the camera's WB, no effects */
#define RX_WB 0                             /* the WB mode: enum rx_wb */
#define RX_KELVIN 1                         /* Kelvin mode's temperature: the camera's step from 5400 K, -35..20 */
#define RX_HALATION 2                       /* strength 0..5 (0 off), radius -2..2, threshold -2..2 (0: the default) */
#define RX_GLOW 5                           /* the same three */
#define RX_GRAIN 8                          /* grain strength 0..3: Off, Low, Medium, High (core API 38's tile gains) */
#define RX_GRAIN_COLOUR 9                   /* colour noise in the grain 0..3: none (luma grain), low, medium, high */
#define RX_CLARITY 10                       /* clarity -5..5: local contrast, + crisper, - softer (core API 38) */
#define RX_SHADING 11                       /* vignette -5..5: the firmware's shading pass, - darker corners (core API 38) */
#define RX_GND 12                           /* graduated ND -3..3 stops: + darkens above the line (a sky), - below
                                               (core API 42: the firmware's band shading with CADCOLOR's mask) */
#define RX_GND_LINE 13                      /* the line -10..10 x 5 % of the height from the middle, + lower */
#define RX_GND_EDGE 14                      /* its transition 0..2: soft (20 % of the height), medium, hard (5 %) */
#define RX_GND_TILT 15                      /* its tilt -9..9 x 10 degrees, + clockwise */
#define RX_GRAIN_TYPE 16                    /* the grain's tile, 0..RX_GRAIN_TYPES-1 in rx_grain_files' order (0: Classic 400,
                                               also a recipe saved before it); chosen, not mixed: from the larger share */
#define RX_BASE 17                          /* R5-25: the camera's picture mode the recipe sits on, enum rx_base (0: Natural,
                                               the Colour Profile's own; also a recipe saved before it) */
#define RX_BASE2 18                         /* a second picture mode mixed in, enum rx_base ... */
#define RX_BASE_MIX 19                      /* ... its share 0..RX_BASE_MIX_MAX x 10 % (0: none; then RX_BASE2 is 0) */
#define RX_RGB 20                           /* R G B curves (owner 2026-12-14): per channel black, shadows, midtones,
                                               highlights, white -RX_RGB_MAX..RX_RGB_MAX, at RX_RGB + 5 * channel + point */
#define RX_RGB_N 15
#define RX_RGB_MAX 10
#define RX_GRADE 35                         /* the colour grade (owner 2026-12-14, as RapidRaw's) over the tints (EV_TINTS): */
#define RX_GR_FINE 35                       /*   each zone's hue between its colour's: -1..1 x 10 degrees (shadows, mids, highs) */
#define RX_GR_LUM 38                        /*   each zone's luminance -10..10 */
#define RX_GR_BLEND 41                      /*   the zones' overlap -5..5 (0: as before; RapidRaw's 50) */
#define RX_GR_HUE 42                        /*   the global zone: hue 0..35 (x 10 degrees, as the tints' order), */
#define RX_GR_SAT 43                        /*   its strength 0..10, */
#define RX_GR_GLUM 44                       /*   its luminance -10..10 */
#define RX_GRADE_N 10
#define RX_PINHOLE 45                       /* R5-42 (core API 50): the ART filters' Pin Hole 0..RX_ART_MAX (0 none), */
#define RX_WHITE_EDGE 46                    /*   White Edge the same - Live View and stills */
#define RX_ART_MAX 5
#define RX_ART 47                           /* core API 51: one of the ART filters' effects, 0 none, 1..RX_ART_EFFECTS as
                                               OMK_ART_* (Soft Focus, Star Light, Blur top/bottom, left/right, Shade
                                               top/bottom, left/right, Frame) - stills (core 0076) */
#define RX_ART_EFFECTS 7
#define RX_GR_LUM_MAX 10
#define RX_GR_BLEND_MAX 5
#define RX_FILM 48                          /* the film preset the recipe sits on (film.h): its file's id in 4 bytes, little
                                               endian, 0 none (the camera's own colours). Any value is taken: a film not
                                               on the card. Chosen with Start from or Blend with, not a setting of its own */
#define RX_FILM_N 4
#define RX_BORDER 52                        /* a border on the picture (core.stills_fx 4): -5..-1 black, 1..5 white, wider the
                                               further from 0; 0 none - Live View and the JPEG */
#define RX_BORDER_MAX 5
#define RX_ISO 53                           /* D230: the ISO the recipe sets, 0 none (the photographer's own stays), else its
                                               place in the camera's list: 1 L64, 2 L100, 3 200 .. RX_ISO_MAX 25600 in thirds
                                               of a stop. Chosen, not mixed: from the larger share */
#define RX_ISO_MAX 24
#define RX_SAT 54                           /* D341: the whole picture's saturation, x 5 %: RX_SAT_MIN (none, black and white) ..
                                               RX_SAT_MAX (+50 %) - the gains of Cb and Cr */
#define RX_SAT_MIN (-20)
#define RX_SAT_MAX 10
#define RX_PARTS 55                         /* D341: the parts of its film the recipe has given up (film.h enum film_part): there
                                               the sliders lie over the camera's own tables. 0: the film whole, or no film */
#define RX_COUNT 56
#define RX_GRAIN_TYPES 11
#define RX_BASE_MIX_MAX 10
#define RX_GND_MAX 3
#define RX_GND_LINE_MAX 10
#define RX_GND_EDGE_MAX 2
#define RX_GND_TILT_MAX 9
#define RX_CLARITY_MAX 5
#define RX_GRAIN_MAX 3
#define RX_FX_MAX 5
#define RX_SHAPE 2
#define RX_KELVIN_LO (-35)                  /* 2000 K */
#define RX_KELVIN_HI 20                     /* 14000 K */
/* RXW_CAMERA: not set, the recipe leaves the camera's WB as it is. The others are the camera's WB modes of those names */
enum rx_wb { RXW_CAMERA, RXW_AUTO, RXW_DAYLIGHT, RXW_SHADE, RXW_CLOUDY, RXW_KELVIN, RXW_COUNT };
extern const char *const rx_wb_names[RXW_COUNT];
/* R5-25: the camera's picture modes a Colour Profile's recipe may sit on: their tone and saturation (core API 45) under
 * the recipe's own. A blend of two recipes blends their modes: each recipe is a share of up to two modes, the blend
 * keeps the two with the largest shares (recipe_mix) */
enum rx_base { RXB_NATURAL, RXB_VIVID, RXB_MUTED, RXB_PORTRAIT, RXB_COUNT };
extern const char *const rx_base_names[RXB_COUNT];
/* The share (0..RX_BASE_MIX_MAX) of mode m in the recipe's fields x */
int rx_base_share(const signed char x[RX_COUNT], int m);
/* OMKit's bundled grain tiles (OMKIT/GRAIN, CC BY 4.0): their 8.3 file names and the names Studio shows */
extern const char *const rx_grain_files[RX_GRAIN_TYPES];
extern const char *const rx_grain_names[RX_GRAIN_TYPES];

/* A freeform tone curve (ROADMAP section 4): n points (in, out) on Y, 0..255 each, in strictly increasing; n 0 - none
 * (the camera's tone as it is), else 2..RC_POINTS. Read as a monotone cubic through the points (Fritsch-Carlson tangents
 * held to three times the smaller neighbouring slope: no overshoot where the points rise or fall), flat past the first
 * and the last point. CADCOLOR lays it over the camera's own tone (core API 37) as the ISPB tone part */
#define RC_POINTS 8
struct rx_curve {
    u8 n;
    u8 pt[2 * RC_POINTS];                   /* in 0, out 0, in 1, out 1, ... */
};
struct recipe {
    look_t look;
    signed char v[EV_COUNT];
    signed char x[RX_COUNT];
    struct rx_curve curve;
};

#define MIX_MAX 100

int mix_value(int a, int b, int w, int lo, int hi);
/* One tint (colour 0..11, strength 0..10) of A and B at w: *c, *s */
void mix_tint(int ca, int sa, int cb, int sb, int w, int *c, int *s);
/* out = A and B at B's share w (0..100); out's name is A's. 0; -1 bad arguments or a value of A or B out of range */
int recipe_mix(const struct recipe *a, const struct recipe *b, int w, struct recipe *out);
/* Values out of their ranges: 0 none, else the first bad field + 1 */
int recipe_check(const struct recipe *r);
/* The format v2 fields alone out of their ranges: 0 none, else the first bad field + 1 */
int rx_check(const signed char x[RX_COUNT]);
/* A border's value as "White 3", "Black 1", "None"; buf of 8 */
const char *ws_border_text(int x, char *buf);

/* One effect (strength, radius, threshold) of A and B at w: out */
void mix_effect(const signed char a[3], const signed char b[3], int w, signed char out[3]);
/* The WB mode and Kelvin step of A and B at w: *mode, *step */
void mix_wb(int ma, int ka, int mb, int kb, int w, int *mode, int *step);
/* The Kelvin of a step (RX_KELVIN_LO..RX_KELVIN_HI): the camera's 2000..14000 K; the step nearest a Kelvin (a tie: the
 * lower) */
int rx_kelvin(int step);
int rx_kelvin_step(int kelvin);
/* A mode's colour temperature in K (Kelvin mode: its step's); 0 - none (Auto, the camera's) */
int rx_wb_kelvin(int mode, int step);
/* The camera's number for a WB mode (setting 1578), -1 for RXW_CAMERA. Setting 1578's stock descriptor lists its 13
 * values in the WB menu's order, 0, 6, 8, 7, 1, 3, 18, 17, 13..16, 9 (Auto, Daylight, Shade, Cloudy, Incandescent,
 * Fluorescent, Underwater, Flash, One-touch 1..4, Custom Kelvin). The shift cells follow another order, the firmware's
 * shift table's 0, 18, 3, 1, 6, 17, 7, 8, 13..16, 9 (cadcolor.c wb_order). Camera, 2026-12-07: a recipe with Daylight
 * written as 18 (the shift table's second) left the camera on Underwater, so 18 is Underwater and Daylight is 6 */
int rx_wb_camera(int mode);
/* An ISO (0..RX_ISO_MAX) as Studio shows it ("None", "L64", "400"), and as the camera counts it (setting 1701: 256 a stop,
 * ISO 100 is 1280; 0 for none). rx_iso_from: the place of a camera's value, the nearest in the list; 0 for 0 */
const char *rx_iso_name(int i);
int rx_iso_camera(int i);
int rx_iso_from(int value);

/* The curve: 0 valid (none, or 2..RC_POINTS points rising in `in`), else 1 */
int rc_check(const struct rx_curve *c);
/* The 10-bit form of an 8-bit level: round(v * 1023 / 255), the camera's linear tone */
int rc_lin(int v);
/* The curve at x (0..1023, 10-bit Y): 0..1023; none - x */
int rc_eval(const struct rx_curve *c, int x);
/* 1 when the curve changes nothing: none, or every 8-bit level v gives rc_lin(v) */
int rc_identity(const struct rx_curve *c);
/* The tone part's 256 nodes (0..1023): the curve laid over `camera` (the camera's own tone, 256 nodes; 0 - the linear
 * tone), node i = rc_eval(c, camera[i]) */
void rc_nodes(const struct rx_curve *c, const u16 *camera, u16 out[256]);
/* A and B at B's share w (0..100): w 0 A, 100 B exactly; between, the points at the inputs of both (the union, in
 * order; more than RC_POINTS: the larger share's inputs, or the other's when it has none), each output the two curves
 * there blended by mix_value in 10 bits and rounded back to 8 (a curve that is none counts as the straight line). A
 * result that changes nothing is none */
void rc_mix(const struct rx_curve *a, const struct rx_curve *b, int w, struct rx_curve *out);

#endif
