/* CADHSL: Caduceus's Hue and Lightness for each of the 12 colours of a Color Profile, as an OMKit module. Not a release:
 * host tests and OM-Emu only, never on a camera (research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md).
 *
 * The profiles themselves stay CREATPRF's (OMKit, upstream): it owns the profile service, shows Color Profile 1..3 and
 * makes the camera build the profile's colours from its 12 saturations. CADHSL owns the ISP colour service and, while a
 * Color Profile with any Hue or Lightness step is active, publishes a sector-shifts block (core API 22, omkit/patches/0002):
 * the hue shift and luma addition of each record the camera built, as the legacy builder_hook wrote them. Otherwise the
 * camera's own tables. It follows the active profile with prof_get on core's step (only the profile owner is called on a
 * change), so a change reaches the tables within about 250 ms.
 *
 * Settings, [CADHSL] in OMKIT.INI: for n = 1..3, cpN_hue and cpN_light = 12 steps -7..7, comma separated, in the camera's
 * colour order (missing ones 0). A bad list is ignored (all 0) with a warning. scope = both (default), live, stills. */
#include "omk_api.h"
#include "omk_ispb.h"
#include "hslmap.h"

#define PROFILES 3
#define STEP_MS 250

static const omk_api *api;
static omk_mod *self;
static signed char hue[PROFILES][HSL_COLOURS], light[PROFILES][HSL_COLOURS];
static u8 *block;
static u32 shown = 0xffffffffu;             /* the profile whose tables are in force; ~0 - none published yet */
static u32 wanted;                          /* the profile to publish for (OMK_PROF_NONE - the camera's own) */

static void read_list(u32 p, const char *what, signed char *out)
{
    char key[16] = "cpN_";
    const char *text;
    u32 i;

    key[2] = (char)('1' + p);
    for (i = 0; what[i] && i < 10; i++)
        key[4 + i] = what[i];
    key[4 + i] = 0;
    text = api->cfg_str(self, key, "");
    if (hsl_parse(text, out))
        api->log(self, OMK_LOG_WARN, "%s = %s: not 12 steps -7..7, all 0", key, text);
}

/* The profile whose steps apply, or OMK_PROF_NONE */
static u32 target(u32 prof)
{
    u32 n;

    if (prof == OMK_PROF_NONE || OMK_PROF_IS_MONO(prof))
        return OMK_PROF_NONE;
    n = OMK_PROF_NUM(prof);
    if (n < 1 || n > PROFILES || !hsl_any(hue[n - 1], light[n - 1]))
        return OMK_PROF_NONE;
    return prof;
}

/* Publish for `wanted` unless it is in force; a refusal as too soon (-2) is tried again at the next step */
static void publish(void)
{
    int rc;
    u32 n;

    if (wanted == shown)
        return;
    if (wanted == OMK_PROF_NONE) {
        rc = api->isp_override(self, 0, 0);
    } else {
        n = OMK_PROF_NUM(wanted) - 1;
        for (rc = 0; rc < OMK_ISPB_SIZE; rc++)
            block[rc] = 0;
        hsl_block(block, hue[n], light[n]);
        rc = api->isp_override(self, block, OMK_ISPB_SIZE);
    }
    if (rc == -2)
        return;
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "colour tables refused, code %d", rc);
        shown = wanted;                     /* not again for the same profile */
        return;
    }
    shown = wanted;
    if (wanted == OMK_PROF_NONE)
        api->log(self, OMK_LOG_INFO, "the camera's own hue and lightness");
    else
        api->log(self, OMK_LOG_INFO, "color profile %u: hue and lightness on", OMK_PROF_NUM(wanted));
}

static void step(void *ctx)
{
    (void)ctx;
    wanted = target(api->prof_get());
    publish();
}

int module_init(const omk_api *a, omk_mod *m)
{
    const char *scope;
    u32 colors = 0, monos = 0, p, isp_scope = OMK_ISP_LIVE | OMK_ISP_STILLS;
    int rc;

    if (a->version < OMK_API_VERSION || a->size < sizeof(*a))
        return 1;                           /* core without the sector shifts (API 22) */
    api = a;
    self = m;
    OMK_MODULE_KIND(api, self);
    if (!api->prof_count(&colors, &monos) || !colors) {
        api->log(self, OMK_LOG_WARN, "this camera has no colour profiles, nothing to do");
        return 2;
    }
    for (p = 0; p < PROFILES; p++) {
        read_list(p, "hue", hue[p]);
        read_list(p, "light", light[p]);
    }
    scope = api->cfg_str(self, "scope", "both");
    if (scope[0] == 'l')
        isp_scope = OMK_ISP_LIVE;
    else if (scope[0] == 's')
        isp_scope = OMK_ISP_STILLS;
    block = api->alloc(self, OMK_ISPB_SIZE);
    if (!block)
        return 3;
    rc = api->isp_scope(self, isp_scope);   /* takes the ISP service: from module_init only */
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "the ISP colour service is not available, code %d", rc);
        return 4;
    }
    rc = api->every(self, STEP_MS, step, 0);
    if (rc)
        return 5;
    for (p = 0; p < PROFILES; p++)
        if (hsl_any(hue[p], light[p]))
            api->log(self, OMK_LOG_INFO, "color profile %u: hue and lightness set", p + 1);
    step(0);
    return 0;
}
