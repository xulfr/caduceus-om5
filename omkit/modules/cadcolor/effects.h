/* The effects a recipe may carry and where they work (MIGRATION.md step 8). colour_param: the colour workspace's first
 * parameter of the effect (enum ws_param: strength, then radius and threshold), -1 - a colour recipe has none;
 * colour_note: why it does not show on a Colour Profile yet (it is saved in the recipe all the same). mono_control: the
 * mono recipe's control (a nonnegative one applies), -1 none; unavailable: the reason shown where a kind has none */
#ifndef STUDIO_EFFECTS_H
#define STUDIO_EFFECTS_H
#include "mono.h"
#include "workspace.h"

enum studio_effect { FX_HALATION, FX_GLOW, FX_GRAIN, FX_CLARITY, FX_VIGNETTE, FX_GND, FX_COUNT };
struct effect_capability {
    const char *name, *unavailable, *colour_note;
    int colour_param, mono_control;
};
#define FX_FILM_NOTE "On Color Creator's stills (core 0023): strength, radius and threshold"
static const struct effect_capability studio_effects[FX_COUNT]={
    {"Halation","Stills only",FX_FILM_NOTE,WP_HALATION,-1},
    {"Glow","Stills only",FX_FILM_NOTE,WP_GLOW,-1},
    {"Grain","Mono only","Film grain on the Colour Profile's stills (core 0023), finer in Live View (core 0052)",WP_GRAIN,
     MC_GRAIN},
    {"Clarity","Not available",
     "Local contrast on Color Creator's stills (core 0023), without halation or glow on that recipe",WP_CLARITY,-1},
    {"Vignette","Not available",
     "Corners darker - or lighter +, the camera's own shading on Color Creator's stills (core 0023), without halation or "
     "glow on that recipe",WP_SHADING,MC_SHADING},
    {"Graduated ND","Not available",
     "Front: stops, + the top darker, - the bottom; rear: the line. Color Creator's stills (core 0034); in place of "
     "the vignette, without halation or glow",WP_GND,-1}
};
#endif
