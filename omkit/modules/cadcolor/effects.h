/* The effects a recipe may carry and where they work (MIGRATION.md step 8). colour_param: the colour workspace's first
 * parameter of the effect (enum ws_param: strength, then radius and threshold), -1 - a colour recipe has none;
 * colour_note: why it does not show on a Colour Profile yet (it is saved in the recipe all the same). mono_control: the
 * mono recipe's control (a nonnegative one applies), -1 none; unavailable: the reason shown where a kind has none */
#ifndef STUDIO_EFFECTS_H
#define STUDIO_EFFECTS_H
#include "mono.h"
#include "workspace.h"

enum studio_effect { FX_HALATION, FX_GLOW, FX_GRAIN, FX_VIGNETTE, FX_COUNT };
struct effect_capability {
    const char *name, *unavailable, *colour_note;
    int colour_param, mono_control;
};
#define FX_FILM_NOTE "Strength on Color Creator's stills (core 0023); radius and threshold saved, not yet used"
static const struct effect_capability studio_effects[FX_COUNT]={
    {"Halation","Stills only",FX_FILM_NOTE,WP_HALATION,-1},
    {"Glow","Stills only",FX_FILM_NOTE,WP_GLOW,-1},
    {"Grain","Mono only","Front: grain, rear: its colour. Color Creator's stills (core 0023)",WP_GRAIN,MC_GRAIN},
    {"Vignette","Mono only",0,-1,MC_SHADING}
};
#endif
