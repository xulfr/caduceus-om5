/* CADDRV: effects on a profile's pictures (service version 2, prof_effects; 0.2.0 API 38/42/50/51). Kept per profile
 * here. Made by core's still effects through its service core.stills_fx (omk_stillfx.h version 3, OMKit patches 0020,
 * 0021 and 0027; DECISIONS.md D43, D46, D61-D66): the profile in force - a Colour Profile, Color Creator or a Monochrome
 * Profile - is the service's subject, by its stills' job key (OM5M2_KEY_*), with its grain, glow (Bloom), halation and
 * masks: the vignette (shading), Pin Hole, White Edge, and the ART effects Shade (top and bottom, left and right) and
 * Frame; and (version 3) clarity, the glow and halation shape steps and the ART effects Soft Focus, Star Light and Blur
 * (top and bottom, left and right), with the grain and masks as well (core makes them together, D64). A Monochrome
 * Profile's shading is its own (the camera's, its stills' last pass): it goes into the masks only with another mask,
 * since the masks' pass takes the place of that one. The graduated ND alone answers -3 and stays kept (left out by the
 * owner). CADDRV hooks nothing for this.
 * [CADDRV] fx_test = key,grain,tile,bloom,halation[,shading,pinhole,white_edge,form[,clarity,art[,border]]] (a test key, OM-Emu's
 * stillsfx card): that subject whatever the mode in force - the emulator takes no still, so its runs check the way to
 * core's driver, not a picture. shading -5..5 as 0..10 (5 none), clarity and
 * border -5..5 as 0..10. The photo shapes (core.crop) are passed on at the end of this file */
#include "cad.h"
#include "omk_stillfx.h"
#include "omk_crop.h"
#include "omk_stillready.h"
#include "omk_om5m2.h"

#define FX_PROFILES 0x21                    /* OMK_PROF_COLOR(n), OMK_PROF_MONO(n): the profile numbers below 0x21 */

static omk_prof_fx kept[FX_PROFILES];
static const omk_stillfx *sfx;              /* core.stills_fx, taken in ext_init; 0 - none */
static omk_stillfx_subject given;           /* the subject last given */
static int given_rc = 1;                    /* its answer; 1 - none given yet */
static omk_stillfx_subject test;            /* [CADDRV] fx_test; key 0 - none */
static void fx_zero(omk_stillfx_subject *s);
static const omk_stillready *sr;            /* core.stills_ready, joined in ext_init; 0 - none (or [CADDRV] stills_ready
                                               = off) */
static u32 sr_keys = ~0u;                   /* the keys held, as core took them */
static void fx_ready_install(void);
#define SR_ALL (OMK_STILLREADY_KEY(OM5M2_KEY_COLOR_CREATOR) | OMK_STILLREADY_KEY(OM5M2_KEY_COLOR_PROFILE) | \
                OMK_STILLREADY_KEY(OM5M2_KEY_MONO_PROFILE))

/* "key,grain,tile,bloom,halation[,shading,pinhole,white_edge,form[,clarity,art[,border]]]" (decimal; tile from 1, 0 the first;
 * shading, clarity and border 0..10 for -5..5) into test; 0, or -1 not that */
static int test_parse(const char *p)
{
    u32 v[12], i, n;

    for (v[11] = 5, i = 0; i < 12; i++) {
        for (n = 0, v[i] = 0; *p >= '0' && *p <= '9' && n < 5; p++, n++)
            v[i] = v[i] * 10 + (u32)(*p - '0');
        if (!n)
            return -1;
        if (i == 4 && !*p) {
            v[5] = 5;
            v[6] = v[7] = v[8] = 0;
            v[9] = 5;
            v[10] = 0;
            break;
        }
        if (i == 8 && !*p) {
            v[9] = 5;
            v[10] = 0;
            break;
        }
        if (i == 10 && !*p)
            break;
        if (i < 11 && *p++ != ',')
            return -1;
    }
    if (*p || v[5] > 10 || v[9] > 10 || v[11] > 10)
        return -1;
    fx_zero(&test);
    test.key = v[0];
    test.grain = (u8)v[1];
    test.tile = (s16)((s32)v[2] - 1);
    test.bloom = (u8)v[3];
    test.halation = (u8)v[4];
    test.shading = (signed char)((s32)v[5] - 5);
    test.pinhole = (u8)v[6];
    test.white_edge = (u8)v[7];
    test.form = (u8)v[8];
    test.ext = OMK_STILLFX_EXT4;
    test.clarity = (signed char)((s32)v[9] - 5);
    test.art = (u8)v[10];
    test.border = (signed char)((s32)v[11] - 5);
    return 0;
}

static int fx_empty(const omk_prof_fx *f)
{
    return !f->optics[0] && !f->optics[1] && !f->grain && !f->clarity && !f->shading && !f->gnd && !f->pinhole &&
           !f->white_edge && !f->art && !f->border;
}

/* No subject (key 0, tile -1, every effect 0), field by field (no memset in an extension) */
static void fx_zero(omk_stillfx_subject *s)
{
    u8 *b = (u8 *)s;
    u32 i;

    for (i = 0; i < sizeof(*s); i++)
        b[i] = 0;
    s->tile = -1;
}

static void fx_copy(omk_stillfx_subject *d, const omk_stillfx_subject *s)
{
    const u8 *a = (const u8 *)s;
    u8 *b = (u8 *)d;
    u32 i;

    for (i = 0; i < sizeof(*s); i++)
        b[i] = a[i];
}

/* The ART effect as the service's form: Shade top and bottom, left and right, Frame; 0 the others (or none) */
static u8 fx_form(u32 art)
{
    return art == OMK_ART_SHADE_TB ? OMK_STILLFX_FORM_SHADE_TB : art == OMK_ART_SHADE_LR ? OMK_STILLFX_FORM_SHADE_LR :
           art == OMK_ART_FRAME ? OMK_STILLFX_FORM_FRAME : 0;
}

/* ... as the service's ART effect of the phase `raw` (version 3): Soft Focus, Star Light, Blur; 0 the others */
static u8 fx_art(u32 art)
{
    return art == OMK_ART_SOFT ? OMK_STILLFX_ART_SOFT : art == OMK_ART_STAR ? OMK_STILLFX_ART_STAR :
           art == OMK_ART_BLUR_TB ? OMK_STILLFX_ART_BLUR_TB : art == OMK_ART_BLUR_LR ? OMK_STILLFX_ART_BLUR_LR : 0;
}

static s32 fx_bound(s32 v, s32 lim)
{
    return v < -lim ? -lim : v > lim ? lim : v;
}

/* The effects core.stills_fx cannot make: the graduated ND (left out) */
static int fx_unmade(const omk_prof_fx *f)
{
    return f->gnd != 0;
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
    if (prof && prof < FX_PROFILES)
        return OMK_PROF_IS_MONO(prof) ? OM5M2_KEY_MONO_PROFILE : OM5M2_KEY_COLOR_PROFILE;
    return 0;
}

/* The subject of profile prof's effects f (stills key key) into s; 0 - none of them made */
static int fx_subject(u32 key, u32 prof, const omk_prof_fx *f, omk_stillfx_subject *s)
{
    u32 i;

    fx_zero(s);
    s->pinhole = f->pinhole <= 5 ? f->pinhole : 5;
    s->white_edge = f->white_edge <= 5 ? f->white_edge : 5;
    s->form = fx_form(f->art);
    s->shading = (signed char)fx_bound(f->shading, 5);
    if (OMK_PROF_IS_MONO(prof) && !s->pinhole && !s->white_edge && !s->form)
        s->shading = 0;                     /* its own shading, the camera's (above) */
    s->grain = f->grain;
    s->bloom = f->optics[OMK_OPTICS_BLOOM];
    s->halation = f->optics[OMK_OPTICS_HALATION];
    s->ext = OMK_STILLFX_EXT4;
    s->clarity = (signed char)fx_bound(f->clarity, 5);
    for (i = 0; i < 4; i++)
        s->shape[i] = (signed char)fx_bound(f->shape[i], 2);
    s->art = fx_art(f->art);
    s->border = (signed char)fx_bound(f->border, 5);
    if (!s->grain && !s->bloom && !s->halation && !s->shading && !s->pinhole && !s->white_edge && !s->form &&
        !s->clarity && !s->art && !s->border)
        return 0;
    s->key = key;
    s->tile = f->tile;
    s->chroma = f->chroma;
    return 1;
}

static int same_subject(const omk_stillfx_subject *a, const omk_stillfx_subject *b)
{
    const u8 *p = (const u8 *)a, *q = (const u8 *)b;
    u32 i;

    for (i = 0; i < sizeof(*a); i++)
        if (p[i] != q[i])
            return 0;
    return 1;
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
        LOG(OMK_LOG_WARN, "fx: core's still effects not taken (%d): the profiles' effects kept, not made", rc);
        return -1;
    }
    sfx = t;
    fx_ready_install();
    {
        const char *k = api->cfg_str(self, "fx_test", "");

        if (*k && test_parse(k))
            LOG(OMK_LOG_WARN, "fx: fx_test = %s: not key,grain,tile,bloom,halation[,...] - left out", k);
        else if (*k)
            LOG(OMK_LOG_WARN, "fx: fx_test = %s: that subject whatever the mode in force (a test key)", k);
    }
    return 0;
}

/* The profile whose stills come next and its effects: the look of a RAW edit in Play (raw.c), else the mode in force */
static u32 fx_mode(const omk_prof_fx **f)
{
    u32 prof;

    *f = cad_raw_fx(&prof);
    if (*f) {
        if (fx_empty(*f))
            *f = 0;
        return prof;
    }
    prof = cad_pm_mode();
    *f = fx_key(prof) ? cad_fx_of(prof) : 0;
    return prof;
}

/* The subject for the mode in force into s (key 0 - none): the profile's grain, glow, halation and masks, the test
 * key's whatever the mode */
static void fx_want(omk_stillfx_subject *s)
{
    const omk_prof_fx *f;
    u32 prof = fx_mode(&f), key = fx_key(prof);

    fx_zero(s);
    if (test.key)
        fx_copy(s, &test);
    else if (f && !fx_subject(key, prof, f, s))
        fx_zero(s);
}

/* Core task (the tick, every 500 ms: a profile's new effects or a change of the profile in force reach the stills from
 * the next tick on): the profile in force with its grain, glow, halation and masks as core's subject; none on another
 * mode */
void cad_fx_service(void)
{
    omk_stillfx_subject s;
    int rc;

    if (!sfx)
        return;
    fx_want(&s);
    if (given_rc != 1 && same_subject(&s, &given))
        return;
    rc = sfx->subject(self, s.key ? &s : 0);
    if (rc)
        LOG(OMK_LOG_WARN, "fx: core's still effects refused the profile's (%d): not made", rc);
    fx_copy(&given, &s);
    given_rc = rc;
}

/* core.stills_ready (D49-D51): the stills of the profile in force wait while what its effects need is still on its
 * way - the subject not given yet for it, or core's still effects say PENDING (the route, the grain's tile from the
 * card). Only that profile's key, only for what it uses: a profile with no effects, a stock mode and Natural never
 * wait for CADDRV. The tables are CADCOLOR's own hold. ext_init: joined holding every profile key (nothing known yet);
 * then the core loop every 50 ms */
static int fx_pending(u32 *key)
{
    omk_stillfx_subject s;
    const omk_prof_fx *f;

    *key = fx_key(fx_mode(&f));
    if (!*key || !sfx)
        return 0;
    fx_want(&s);
    if (!s.key)
        return 0;                           /* nothing of ours on its stills */
    *key = s.key;
    if (given_rc == 1 || !same_subject(&s, &given))
        return 1;                           /* not given yet: the next tick */
    if (given_rc)
        return 0;                           /* refused: nothing comes */
    return (sfx->state() & OMK_STILLFX_PENDING) != 0;
}

int cad_fx_on_its_way(void)
{
    u32 key;

    return fx_pending(&key);
}

void cad_fx_ready_service(void)
{
    u32 key, keys;

    if (!sr)
        return;
    if (fx_pending(&key))
        cad_fx_service();                   /* given at once, not at the next tick */
    keys = fx_pending(&key) ? OMK_STILLREADY_KEY(key) : 0;
    if (keys != sr_keys && !sr->hold(self, keys))
        sr_keys = keys;
}

static void fx_ready_install(void)
{
    const void *t = 0;
    u32 size = 0;

    if (!api->cfg_bool(self, "stills_ready", 1)) {
        LOG(OMK_LOG_INFO, "fx: stills ready off ([CADDRV] stills_ready): a still right after power-on may lack the "
            "profile's effects");
        return;
    }
    if (api->svc_find(self, OMK_STILLREADY_SVC, OMK_STILLREADY_VERSION, &t, &size) || size < sizeof(omk_stillready)) {
        LOG(OMK_LOG_WARN, "fx: core has no stills ready service: a still right after power-on may lack the effects");
        return;
    }
    if (((const omk_stillready *)t)->join(self, SR_ALL)) {
        LOG(OMK_LOG_WARN, "fx: core's stills ready refused CADDRV: not held");
        return;
    }
    sr = t;
    sr_keys = SR_ALL;
}

int cad_prof_effects(omk_mod *m, u32 prof, const omk_prof_fx *fx)
{
    if (!m || !fx || !prof || prof >= FX_PROFILES)
        return -1;
    kept[prof] = *fx;                       /* core's subject follows at the next tick (core task) */
    if (fx_empty(fx))
        return 0;
    if (!sfx || !fx_key(prof) || fx_unmade(fx))
        return -3;                          /* kept; what core's still effects make is made, the ND not */
    return 0;
}

/* The photo shapes (core.crop, DECISIONS.md D220): CADDRV is the owner, the module's choice is passed on */
static const omk_crop *crop;

int cad_crop_install(void)
{
    const void *t = 0;
    u32 size = 0;
    int rc;

    if (api->svc_find(self, OMK_CROP_SVC, OMK_CROP_VERSION, &t, &size) || size < sizeof(omk_crop))
        return -1;
    rc = ((const omk_crop *)t)->take(self);
    if (rc) {
        LOG(OMK_LOG_WARN, "crop: core's photo crops not taken (%d)", rc);
        return -1;
    }
    crop = t;
    return 0;
}

int cad_crop_set(omk_mod *m, u32 c)
{
    return !m || c >= OMK_CROPS ? -1 : crop ? crop->set(self, c) : -3;
}

u32 cad_crop_state(void)
{
    return crop ? crop->state() : CADDRV_NO_CROP;
}
