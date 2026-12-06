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
 *  - the look's Sharpness cell stays -2..2; the stills value below it (EV_SHARP -5..-3) blends on its own.
 * Monochrome recipes are not mixed (their filter and toning are discrete). */
#ifndef RECIPEMIX_H
#define RECIPEMIX_H

#include "looks.h"
#include "editui.h"

struct recipe {
    look_t look;
    signed char v[EV_COUNT];
};

#define MIX_MAX 100

int mix_value(int a, int b, int w, int lo, int hi);
/* One tint (colour 0..11, strength 0..10) of A and B at w: *c, *s */
void mix_tint(int ca, int sa, int cb, int sb, int w, int *c, int *s);
/* out = A and B at B's share w (0..100); out's name is A's. 0; -1 bad arguments or a value of A or B out of range */
int recipe_mix(const struct recipe *a, const struct recipe *b, int w, struct recipe *out);
/* Values out of their ranges: 0 none, else the first bad field + 1 */
int recipe_check(const struct recipe *r);

#endif
