/* CADDRV: effects on a profile's pictures (service version 2, prof_effects; 0.2.0 API 38/42/50/51). Kept per profile
 * here; what this line can make is made from them (fx.c's renderers), the rest answers -3 and stays kept. */
#include "cad.h"

#define FX_PROFILES 0x21                    /* OMK_PROF_COLOR(n), OMK_PROF_MONO(n): the profile numbers below 0x21 */

static omk_prof_fx kept[FX_PROFILES];

static int fx_empty(const omk_prof_fx *f)
{
    return !f->optics[0] && !f->optics[1] && !f->grain && !f->clarity && !f->shading && !f->gnd && !f->pinhole &&
           !f->white_edge && !f->art;
}

/* The effects kept for prof, 0 - none (core task, the take tap) */
const omk_prof_fx *cad_fx_of(u32 prof)
{
    return prof && prof < FX_PROFILES && !fx_empty(&kept[prof]) ? &kept[prof] : 0;
}

int cad_prof_effects(omk_mod *m, u32 prof, const omk_prof_fx *fx)
{
    if (!m || !fx || !prof || prof >= FX_PROFILES)
        return -1;
    kept[prof] = *fx;
    return fx_empty(fx) ? 0 : -3;           /* nothing rendered yet on this line */
}
