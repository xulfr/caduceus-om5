/* CADCOLOR: Caduceus's colour engine for the Color Profiles, as an OMKit module. Not a release: host tests and OM-Emu only,
 * never on a camera (research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md).
 *
 * The profiles themselves stay CREATPRF's (OMKit, upstream): it owns the profile service, shows Color Profile 1..3 and
 * makes the camera build the profile's colours from its 12 saturations, contrast, sharpness and tone. CADCOLOR owns the
 * ISP colour service and, while a Color Profile with any of its settings is active, publishes one block with:
 * - Hue and Lightness of each of the 12 colours: the sector shifts part (core API 22, omkit/patches/0002), the hue shift and
 *   luma addition of each record the camera built, as the legacy builder_hook wrote them;
 * - Color Mix (hue and strength of red, green, blue): the matrix part, as the legacy mix_hook's matrix.
 * Otherwise the camera's own tables. The ISP service has one owner: CADCOLOR and FILMLOOK exclude each other.
 * It follows the active profile with prof_get on core's step (only the profile owner is called on a change), so a
 * change reaches the tables within about 250 ms.
 *
 * Settings, [CADCOLOR] in OMKIT.INI, for n = 1..3 (missing lists are 0; a bad list is ignored, all 0, with a warning):
 *   cpN_hue, cpN_light   12 steps -7..7, comma separated, in the camera's colour order
 *   cpN_mix              6 steps -7..7: hue and strength of red, green, blue
 *   scope                both (default), live, stills */
#include "omk_api.h"
#include "omk_ispb.h"
#include "colmap.h"

#define PROFILES 3
#define STEP_MS 250

typedef struct {
    signed char hue[COL_COLOURS], light[COL_COLOURS], mix[COL_MIX];
} prof_t;

static const omk_api *api;
static omk_mod *self;
static prof_t prof[PROFILES];
static u8 *block;
static u32 shown = OMK_PROF_NONE;          /* the profile whose tables are in force: the camera's own at start */

static void read_list(u32 p, const char *what, signed char *out, u32 n)
{
    char key[16] = "cpN_";
    const char *text;
    u32 i;

    key[2] = (char)('1' + p);
    for (i = 0; what[i] && i < 10; i++)
        key[4 + i] = what[i];
    key[4 + i] = 0;
    text = api->cfg_str(self, key, "");
    if (col_parse(text, out, n))
        api->log(self, OMK_LOG_WARN, "%s = %s: not %u steps -7..7, all 0", key, text, n);
}

static int hsl_set(const prof_t *p)
{
    return col_any(p->hue, COL_COLOURS) || col_any(p->light, COL_COLOURS);
}

static int any_set(const prof_t *p)
{
    return hsl_set(p) || col_any(p->mix, COL_MIX);
}

/* The profile whose settings apply, or OMK_PROF_NONE */
static u32 target(u32 active)
{
    u32 n;

    if (active == OMK_PROF_NONE || OMK_PROF_IS_MONO(active))
        return OMK_PROF_NONE;
    n = OMK_PROF_NUM(active);
    if (n < 1 || n > PROFILES || !any_set(&prof[n - 1]))
        return OMK_PROF_NONE;
    return active;
}

/* Publish for `wanted` unless it is in force; a refusal as too soon (-2) is tried again at the next step */
static void publish(u32 wanted)
{
    const prof_t *p;
    int rc;
    u32 i;

    if (wanted == shown)
        return;
    if (wanted == OMK_PROF_NONE) {
        rc = api->isp_override(self, 0, 0);
    } else {
        p = &prof[OMK_PROF_NUM(wanted) - 1];
        for (i = 0; i < OMK_ISPB_SIZE; i++)
            block[i] = 0;
        if (hsl_set(p))
            col_put_hsl(block, p->hue, p->light);
        if (col_any(p->mix, COL_MIX))
            col_put_mix(block, p->mix);
        rc = api->isp_override(self, block, OMK_ISPB_SIZE);
    }
    if (rc == -2)
        return;
    shown = wanted;                         /* a refusal is not tried again for the same profile */
    if (rc)
        api->log(self, OMK_LOG_ERROR, "colour tables refused, code %d", rc);
    else if (wanted == OMK_PROF_NONE)
        api->log(self, OMK_LOG_INFO, "the camera's own colour tables");
    else
        api->log(self, OMK_LOG_INFO, "color profile %u: colour tables on", OMK_PROF_NUM(wanted));
}

static void step(void *ctx)
{
    (void)ctx;
    publish(target(api->prof_get()));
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
        read_list(p, "hue", prof[p].hue, COL_COLOURS);
        read_list(p, "light", prof[p].light, COL_COLOURS);
        read_list(p, "mix", prof[p].mix, COL_MIX);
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
    if (api->every(self, STEP_MS, step, 0))
        return 5;
    for (p = 0; p < PROFILES; p++)
        if (any_set(&prof[p]))
            api->log(self, OMK_LOG_INFO, "color profile %u:%s%s", p + 1, hsl_set(&prof[p]) ? " hue / lightness" : "",
                     col_any(prof[p].mix, COL_MIX) ? " colour mix" : "");
    step(0);
    return 0;
}
