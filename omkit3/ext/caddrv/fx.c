/* CADDRV: effects on a profile's pictures (service version 2, prof_effects; 0.2.0 API 38/42/50/51). Kept per profile
 * here. Grain, glow (Bloom) and halation are made by core's still effects through its service core.stills_fx
 * (omk_stillfx.h, OMKit patch 0020; DECISIONS.md D43): the profile in force - a Colour Profile or Color Creator - is the
 * service's subject, by its stills' job key (OM5M2_KEY_*). The rest (clarity, shading, the graduated ND, Pin Hole, White
 * Edge, the ART effects, the glow and halation shape steps) answers -3 and stays kept. Monochrome Profiles take their own
 * list on this camera and are not a subject: their effects are kept only. CADDRV hooks nothing for this.
 * [CADDRV] fx_test = key,grain,tile,bloom,halation (a test key, OM-Emu's stillsfx card): that subject whatever the mode
 * in force - the emulator takes no still, so its runs check the way to core's driver, not a picture. */
#include "cad.h"
#include "omk_stillfx.h"
#include "omk_om5m2.h"

#define FX_PROFILES 0x21                    /* OMK_PROF_COLOR(n), OMK_PROF_MONO(n): the profile numbers below 0x21 */

static omk_prof_fx kept[FX_PROFILES];
static const omk_stillfx *sfx;              /* core.stills_fx, taken in ext_init; 0 - none */
static omk_stillfx_subject given;           /* the subject last given */
static int given_rc = 1;                    /* its answer; 1 - none given yet */
static omk_stillfx_subject test;            /* [CADDRV] fx_test; key 0 - none */

/* "key,grain,tile,bloom,halation" (decimal; tile from 1, 0 the first) into test; 0, or -1 not that */
static int test_parse(const char *p)
{
    u32 v[5], i, n;

    for (i = 0; i < 5; i++) {
        for (n = 0, v[i] = 0; *p >= '0' && *p <= '9' && n < 5; p++, n++)
            v[i] = v[i] * 10 + (u32)(*p - '0');
        if (!n || (i < 4 && *p++ != ','))
            return -1;
    }
    if (*p)
        return -1;
    test.key = v[0];
    test.grain = (u8)v[1];
    test.tile = (s16)((s32)v[2] - 1);
    test.bloom = (u8)v[3];
    test.halation = (u8)v[4];
    return 0;
}

static int fx_empty(const omk_prof_fx *f)
{
    return !f->optics[0] && !f->optics[1] && !f->grain && !f->clarity && !f->shading && !f->gnd && !f->pinhole &&
           !f->white_edge && !f->art;
}

/* The effects core.stills_fx cannot make: any of them set */
static int fx_unmade(const omk_prof_fx *f)
{
    return f->clarity || f->shading || f->gnd || f->pinhole || f->white_edge || f->art || f->shape[0] || f->shape[1] ||
           f->shape[2] || f->shape[3];
}

/* The effects kept for prof, 0 - none (core task, the take tap) */
const omk_prof_fx *cad_fx_of(u32 prof)
{
    return prof && prof < FX_PROFILES && !fx_empty(&kept[prof]) ? &kept[prof] : 0;
}

/* The stills' job key of a profile that can be the subject, 0 - none */
static u32 fx_key(u32 prof)
{
    if (prof == OMK_PROF_CC)
        return OM5M2_KEY_COLOR_CREATOR;
    if (prof && prof < FX_PROFILES && !OMK_PROF_IS_MONO(prof))
        return OM5M2_KEY_COLOR_PROFILE;
    return 0;
}

/* ext_init: core's still effects taken (from the init only: spare memory and the phase `raw` come with it). 0, or -1 no
 * such service in this core */
int cad_fx_install(void)
{
    const void *t = 0;
    u32 size = 0;
    int rc;

    if (api->svc_find(self, OMK_STILLFX_SVC, OMK_STILLFX_VERSION, &t, &size) || size < sizeof(omk_stillfx))
        return -1;
    rc = ((const omk_stillfx *)t)->take(self);
    if (rc) {
        LOG(OMK_LOG_WARN, "fx: core's still effects not taken (%d): grain, glow and halation kept, not made", rc);
        return -1;
    }
    sfx = t;
    {
        const char *k = api->cfg_str(self, "fx_test", "");

        if (*k && test_parse(k))
            LOG(OMK_LOG_WARN, "fx: fx_test = %s: not key,grain,tile,bloom,halation - left out", k);
        else if (*k)
            LOG(OMK_LOG_WARN, "fx: fx_test = %s: that subject whatever the mode in force (a test key)", k);
    }
    return 0;
}

/* Core task (the tick, every 500 ms: a profile's new effects or a change of the profile in force reach the stills from
 * the next tick on): the profile in force with its grain, glow and halation
 * as core's subject; none on another mode */
void cad_fx_service(void)
{
    omk_stillfx_subject s;
    const omk_prof_fx *f;
    u32 prof, key;
    int rc;

    if (!sfx)
        return;
    prof = cad_pm_mode();
    key = fx_key(prof);
    f = key ? cad_fx_of(prof) : 0;
    s.key = 0;
    s.tile = -1;
    s.grain = s.bloom = s.halation = s.reserved = 0;
    s.chroma = 0;
    if (test.key)
        s = test;
    else if (f && (f->grain || f->optics[OMK_OPTICS_BLOOM] || f->optics[OMK_OPTICS_HALATION])) {
        s.key = key;
        s.tile = f->tile;
        s.grain = f->grain;
        s.bloom = f->optics[OMK_OPTICS_BLOOM];
        s.halation = f->optics[OMK_OPTICS_HALATION];
        s.chroma = f->chroma;
    }
    if (given_rc != 1 && s.key == given.key && s.tile == given.tile && s.grain == given.grain &&
        s.bloom == given.bloom && s.halation == given.halation && s.chroma == given.chroma)
        return;
    rc = sfx->subject(self, s.key ? &s : 0);
    if (rc)
        LOG(OMK_LOG_WARN, "fx: core's still effects refused the profile's (%d): not made", rc);
    given = s;
    given_rc = rc;
}

int cad_prof_effects(omk_mod *m, u32 prof, const omk_prof_fx *fx)
{
    if (!m || !fx || !prof || prof >= FX_PROFILES)
        return -1;
    kept[prof] = *fx;                       /* core's subject follows at the next tick (core task) */
    if (fx_empty(fx))
        return 0;
    if (!sfx || !fx_key(prof) || fx_unmade(fx))
        return -3;                          /* kept; what core's still effects make is made, the rest not */
    return 0;
}
