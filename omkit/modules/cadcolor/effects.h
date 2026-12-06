/* A nonnegative parameter is a setting this recipe kind can actually apply. */
#ifndef STUDIO_EFFECTS_H
#define STUDIO_EFFECTS_H
#include "mono.h"

enum studio_effect { FX_HALATION, FX_GLOW, FX_GRAIN, FX_VIGNETTE, FX_COUNT };
struct effect_capability {
    const char *name, *unavailable;
    int colour_param, mono_control;
};
static const struct effect_capability studio_effects[FX_COUNT]={
    {"Halation","Film Look only",-1,-1},
    {"Glow","Film Look only",-1,-1},
    {"Grain","Mono only",-1,MC_GRAIN},
    {"Vignette","Mono only",-1,MC_SHADING}
};
#endif
