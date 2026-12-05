/* CADCOLOR: Caduceus's colour engine for the Color Profiles, as an OMKit module. Not a release: host tests and OM-Emu only,
 * never on a camera (research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md).
 *
 * The profiles themselves stay CREATPRF's (OMKit, upstream): it owns the profile service, shows Color Profile 1..3 and
 * makes the camera build the profile's colours from its 12 saturations, contrast, sharpness and tone. CADCOLOR owns the
 * ISP colour service and, while a Color Profile with any of its settings is active, publishes one block with:
 * - Hue and Lightness of each of the 12 colours: the sector shifts part (core API 22, omkit/patches/0002), the hue shift and
 *   luma addition of each record the camera built, as the legacy builder_hook wrote them;
 * - Color Mix (hue and strength of red, green, blue): the matrix part, as the legacy mix_hook's matrix;
 * - Shadow / Midtone / Highlight tints, Tone Balance, Blacks and Whites: the gamma part, the camera's own gamma (API 23,
 *   omkit/patches/0003) with the legacy deltas by output level added, as the legacy st_tint did per job. Until the camera
 *   has built a picture or live view frame its gamma is not known: the block goes without this part, and again with it
 *   once it is (the emulator never builds one).
 * Otherwise the camera's own tables. The ISP service has one owner: CADCOLOR and FILMLOOK exclude each other.
 * It follows the active profile with prof_get on core's step (only the profile owner is called on a change), so a
 * change reaches the tables within about 250 ms; the gamma part changes at most once a second (OMKit's slow class).
 *
 * Settings, [CADCOLOR] in OMKIT.INI, for n = 1..3 (missing lists are 0; a bad list is ignored, all 0, with a warning):
 *   cpN_hue, cpN_light   12 steps -7..7, comma separated, in the camera's colour order
 *   cpN_mix              6 steps -7..7: hue and strength of red, green, blue
 *   cpN_tints            6 values: colour 0..11 (Yellow at the top, clockwise) and strength 0..10 of the shadow,
 *                        midtone and highlight tints (strength 0 - none)
 *   cpN_balance          -5..5: the tints' hand-over point
 *   cpN_blacks, cpN_whites  -7..7 steps
 *   scope                both (default), live, stills */
#include "omk_api.h"
#include "omk_ispb.h"
#include "colmap.h"

#define PROFILES 3
#define STEP_MS 250
#define NO_GAMMA 0xffffffffu                /* the gamma id of a block without the gamma part */

typedef struct {
    signed char hue[COL_COLOURS], light[COL_COLOURS], mix[COL_MIX], tints[COL_TINTS];
    signed char balance, blacks, whites;
} prof_t;

static const omk_api *api;
static omk_mod *self;
static prof_t prof[PROFILES];
static u8 *block;
static u16 *camera;                         /* the camera's gamma, 3 x 256 */
static s16 (*deltas)[256];                  /* 3 x 256 */
static u32 shown = OMK_PROF_NONE;           /* the profile whose tables are in force: the camera's own at start */
static u32 shown_gamma = NO_GAMMA;          /* and the camera gamma its gamma part was built on */

static void read_range(u32 p, const char *what, signed char *out, u32 n, int min, int max)
{
    char key[16] = "cpN_";
    const char *text;
    u32 i;

    key[2] = (char)('1' + p);
    for (i = 0; what[i] && i < 10; i++)
        key[4 + i] = what[i];
    key[4 + i] = 0;
    text = api->cfg_str(self, key, "");
    if (col_parse_range(text, out, n, min, max))
        api->log(self, OMK_LOG_WARN, "%s = %s: not %u values %d..%d, all 0", key, text, n, min, max);
}

static int hsl_set(const prof_t *p)
{
    return col_any(p->hue, COL_COLOURS) || col_any(p->light, COL_COLOURS);
}

static int tone_set(const prof_t *p)
{
    return col_tone_deltas(p->tints, p->blacks, p->whites, p->balance, deltas);
}

static int any_set(const prof_t *p)
{
    return hsl_set(p) || col_any(p->mix, COL_MIX) || tone_set(p);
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

/* The camera gamma's id for the gamma part (and the tables in `camera`), or NO_GAMMA: no tone, or not known yet */
static u32 camera_gamma(const prof_t *p)
{
    u32 id;

    if (!tone_set(p))
        return NO_GAMMA;
    if (api->isp_camera_gamma(self, OMK_ISP_STILLS, camera, &id) &&
        api->isp_camera_gamma(self, OMK_ISP_LIVE, camera, &id))
        return NO_GAMMA;
    return id == NO_GAMMA ? 0 : id;
}

/* Publish for `wanted` unless it is in force; a refusal as too soon (-2) is tried again at the next step */
static void publish(u32 wanted)
{
    const prof_t *p = 0;
    u32 gamma = NO_GAMMA, i;
    int rc;

    if (wanted != OMK_PROF_NONE) {
        p = &prof[OMK_PROF_NUM(wanted) - 1];
        gamma = camera_gamma(p);            /* also fills `deltas` and `camera` */
    }
    if (wanted == shown && gamma == shown_gamma)
        return;
    if (!p) {
        rc = api->isp_override(self, 0, 0);
    } else {
        for (i = 0; i < OMK_ISPB_SIZE; i++)
            block[i] = 0;
        if (hsl_set(p))
            col_put_hsl(block, p->hue, p->light);
        if (col_any(p->mix, COL_MIX))
            col_put_mix(block, p->mix);
        if (gamma != NO_GAMMA) {
            tone_set(p);
            col_put_gamma(block, camera, (const s16 (*)[256])deltas);
        }
        rc = block[OMK_ISPB_PRESENT] ? api->isp_override(self, block, OMK_ISPB_SIZE) : api->isp_override(self, 0, 0);
    }
    if (rc == -2)
        return;
    if (rc)
        api->log(self, OMK_LOG_ERROR, "colour tables refused, code %d", rc);
    else if (!p)
        api->log(self, OMK_LOG_INFO, "the camera's own colour tables");
    else
        api->log(self, OMK_LOG_INFO, "color profile %u: colour tables on%s", OMK_PROF_NUM(wanted),
                 gamma != NO_GAMMA ? ", with tone" : tone_set(p) ? ", tone when the camera's gamma is known" : "");
    shown = wanted;                         /* a refusal is not tried again for the same profile and gamma */
    shown_gamma = gamma;
}

static void step(void *ctx)
{
    (void)ctx;
    publish(target(api->prof_get()));
}

int module_init(const omk_api *a, omk_mod *m)
{
    const char *scope;
    signed char one[1];
    u32 colors = 0, monos = 0, p, isp_scope = OMK_ISP_LIVE | OMK_ISP_STILLS;
    int rc;

    if (a->version < OMK_API_VERSION || a->size < sizeof(*a))
        return 1;                           /* core without the sector shifts (API 22) or the camera gamma (API 23) */
    api = a;
    self = m;
    OMK_MODULE_KIND(api, self);
    if (!api->prof_count(&colors, &monos) || !colors) {
        api->log(self, OMK_LOG_WARN, "this camera has no colour profiles, nothing to do");
        return 2;
    }
    block = api->alloc(self, OMK_ISPB_SIZE);
    camera = api->alloc(self, 3 * 256 * sizeof(u16));
    deltas = api->alloc(self, 3 * 256 * sizeof(s16));
    if (!block || !camera || !deltas)
        return 3;
    for (p = 0; p < PROFILES; p++) {
        read_range(p, "hue", prof[p].hue, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "light", prof[p].light, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "mix", prof[p].mix, COL_MIX, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "tints", prof[p].tints, COL_TINTS, 0, 11);
        read_range(p, "balance", one, 1, -5, 5);
        prof[p].balance = one[0];
        read_range(p, "blacks", one, 1, -COL_STEP_MAX, COL_STEP_MAX);
        prof[p].blacks = one[0];
        read_range(p, "whites", one, 1, -COL_STEP_MAX, COL_STEP_MAX);
        prof[p].whites = one[0];
        for (rc = 1; rc < COL_TINTS; rc += 2)
            if (prof[p].tints[rc] > 10) {
                api->log(self, OMK_LOG_WARN, "cp%u_tints: a strength over 10, that tint off", p + 1);
                prof[p].tints[rc] = 0;
            }
    }
    scope = api->cfg_str(self, "scope", "both");
    if (scope[0] == 'l')
        isp_scope = OMK_ISP_LIVE;
    else if (scope[0] == 's')
        isp_scope = OMK_ISP_STILLS;
    rc = api->isp_scope(self, isp_scope);   /* takes the ISP service: from module_init only */
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "the ISP colour service is not available, code %d", rc);
        return 4;
    }
    if (api->every(self, STEP_MS, step, 0))
        return 5;
    for (p = 0; p < PROFILES; p++)
        if (any_set(&prof[p]))
            api->log(self, OMK_LOG_INFO, "color profile %u:%s%s%s", p + 1, hsl_set(&prof[p]) ? " hue / lightness" : "",
                     col_any(prof[p].mix, COL_MIX) ? " colour mix" : "", tone_set(&prof[p]) ? " tone" : "");
    step(0);
    return 0;
}
