/* The effects a recipe may carry and where they work (MIGRATION.md step 8). colour_param: the colour workspace's first
 * parameter of the effect (enum ws_param: strength, then radius and threshold), -1 - a colour recipe has none;
 * colour_note: why it does not show on a Colour Profile yet (it is saved in the recipe all the same). mono_control: the
 * mono recipe's control (a nonnegative one applies), -1 none; unavailable: the reason shown where a kind has none */
#ifndef STUDIO_EFFECTS_H
#define STUDIO_EFFECTS_H
#include "mono.h"
#include "workspace.h"

enum studio_effect { FX_HALATION, FX_GLOW, FX_GRAIN, FX_CLARITY, FX_VIGNETTE, FX_GND, FX_PINHOLE, FX_WEDGE, FX_COUNT };
struct effect_capability {
    const char *name, *unavailable, *colour_note;
    int colour_param, mono_control;
};
#define FX_FILM_NOTE "On Color Creator's stills (core 0023): strength, radius and threshold"
static const struct effect_capability studio_effects[FX_COUNT]={
    {"Halation","Stills only",FX_FILM_NOTE,WP_HALATION,MC_HALATION},
    {"Glow","Stills only",FX_FILM_NOTE,WP_GLOW,MC_GLOW},
    {"Grain","Mono only","Film grain on the Colour Profile's stills (core 0023), finer in Live View (core 0052)",WP_GRAIN,
     MC_GRAIN},
    {"Clarity","Not available",
     "Local contrast on Color Creator's stills (core 0023), without halation or glow on that recipe",WP_CLARITY,-1},
    {"Vignette","Not available",
     "Corners darker - or lighter +: in Live View (core 0073) and the camera's own shading on the stills (core 0023)",
     WP_SHADING,MC_SHADING},
    {"Graduated ND","Not available",
     "Front: stops, + the top darker, - the bottom; rear: the line. In Live View with the vignette (core 0073); on the "
     "stills in place of it (core 0034)",WP_GND,-1},
    {"Pin Hole","Not available",
     "The ART filter's: a round dark fall-off, in Live View and on the stills (core 0074); with the vignette",
     WP_PINHOLE,MC_PINHOLE},
    {"White Edge","Not available",
     "The ART filter's: the edges to white, in Live View and on the stills (core 0074); in place of the vignette and "
     "Pin Hole",WP_WEDGE,MC_WEDGE}
};
#endif
