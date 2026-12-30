/* CADDRV host test: fx.c against a stand-in of core.stills_fx (version 4). The profile in force with its grain, glow,
 * halation and masks is the service's subject (key 11 for a Colour Profile, 9 for Color Creator, 12 for a Monochrome
 * Profile), none on another mode; the subject is given again only when it changes; the ART effects Shade and Frame as
 * the masks' form, a Monochrome Profile's shading only with another mask; version 3's clarity, shape steps, Soft Focus,
 * Star Light and Blur; prof_effects answers -3 for the graduated ND alone. Run by omkit3/build.py --test. Prints "ok" */
#include <stdio.h>
#include <string.h>
#include "../fx.c"

static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #c);                     \
            failed++;                                                           \
        }                                                                       \
    } while (0)

/* CADDRV's globals (main.c) and the mode in force (prof.c) */
static long me_buf[16];                   /* an omk_mod (opaque to an extension) */
#define me (*(omk_mod *)me_buf)
static u32 mode_now;
omk_mod *self = &me;
const omk_ext_api *x;
const omk_api *api;

u32 cad_pm_mode(void)
{
    return mode_now;
}

/* a RAW edit's look (raw.c) */
static omk_prof_fx raw_fx;
static u32 raw_prof;

const omk_prof_fx *cad_raw_fx(u32 *prof)
{
    if (!raw_prof)
        return 0;
    *prof = raw_prof;
    return &raw_fx;
}

/* the stand-in service */
static omk_mod *taker;
static u32 takes, calls;
static int have, set_rc;
static omk_stillfx_subject last;

static int s_take(omk_mod *m)
{
    taker = m;
    takes++;
    return 0;
}

static int s_subject(omk_mod *m, const omk_stillfx_subject *s)
{
    CHECK(m == &me);
    calls++;
    have = s != 0;
    if (s)
        last = *s;
    return set_rc;
}

static u32 st_flags;

static u32 s_state(void)
{
    return st_flags;
}

static const omk_stillfx svc = {OMK_STILLFX_VERSION, sizeof(omk_stillfx), s_take, s_subject, s_state};

/* the stand-in core.stills_ready */
static u32 r_keys = ~0u, r_joins, r_holds;
static int r_off;                           /* [CADDRV] stills_ready = off */

static int r_join(omk_mod *m, u32 keys)
{
    CHECK(m == &me);
    r_joins++;
    r_keys = keys;
    return 0;
}

static int r_hold(omk_mod *m, u32 keys)
{
    CHECK(m == &me);
    r_holds++;
    r_keys = keys;
    return 0;
}

static u32 r_state(omk_stillready_state *s)
{
    (void)s;
    return r_keys;
}

static const omk_stillready rsvc = {OMK_STILLREADY_VERSION, sizeof(omk_stillready), r_join, r_hold, r_state};

static int f_svc_find(omk_mod *m, const char *name, u32 min_version, const void **table, u32 *size)
{
    (void)m;
    if (!strcmp(name, OMK_STILLREADY_SVC) && min_version <= OMK_STILLREADY_VERSION) {
        *table = &rsvc;
        *size = sizeof(rsvc);
        return 0;
    }
    if (strcmp(name, OMK_STILLFX_SVC) || min_version > OMK_STILLFX_VERSION)
        return -2;
    *table = &svc;
    *size = sizeof(svc);
    return 0;
}

static int f_cfg_bool(omk_mod *m, const char *key, int def)
{
    (void)m;
    return strcmp(key, "stills_ready") ? def : !r_off;
}

static const char *f_cfg_str(omk_mod *m, const char *key, const char *def)
{
    (void)m, (void)key;
    return def;
}

static void f_log(omk_mod *m, int level, const char *fmt, ...)
{
    (void)m, (void)level, (void)fmt;
}

static u32 crop_now;
static int c_set(struct omk_mod *m, u32 c) { CHECK(m == &me); crop_now = c; return 0; }
static u32 c_state(void) { return crop_now; }
static const omk_crop crops = {OMK_CROP_VERSION, sizeof(omk_crop), 0, c_set, c_state};

int main(void)
{
    static omk_api a;
    omk_prof_fx f;
    int i;

    a.svc_find = f_svc_find;
    a.log = f_log;
    a.cfg_str = f_cfg_str;
    a.cfg_bool = f_cfg_bool;
    api = &a;
    cad_fx_service();
    CHECK(calls == 0);                      /* not taken: nothing */
    cad_fx_ready_service();
    CHECK(r_joins == 0 && r_holds == 0);    /* not taken: nothing held */
    CHECK(cad_fx_install() == 0 && takes == 1 && taker == &me);
    /* core.stills_ready: joined holding every profile key; then only what the profile in force waits for */
    CHECK(r_joins == 1 && r_keys == (1u << 9 | 1u << 11 | 1u << 12));
    mode_now = OMK_PROF_STOCK(3);           /* a stock mode: nothing */
    cad_fx_ready_service();
    CHECK(r_keys == 0 && calls == 0);       /* nothing to wait for: the subject (none) at the tick */
    mode_now = OMK_PROF_COLOR(1);           /* a profile without effects: nothing */
    cad_fx_ready_service();
    CHECK(r_keys == 0);
    mode_now = 0;
    calls = 0;
    given_rc = 1;
    memset(&f, 0, sizeof(f));
    f.tile = 1;
    f.grain = 2;
    f.optics[OMK_OPTICS_BLOOM] = 3;
    f.optics[OMK_OPTICS_HALATION] = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_COLOR(2), &f) == 0);
    CHECK(calls == 0);                      /* kept; the subject at the tick */
    mode_now = OMK_PROF_COLOR(2);
    cad_fx_service();
    CHECK(calls == 1 && have && last.key == OM5M2_KEY_COLOR_PROFILE && last.tile == 1 && last.grain == 2 &&
          last.bloom == 3 && last.halation == 1 && last.chroma == 0);
    cad_fx_service();
    CHECK(calls == 1);                      /* unchanged: not given again */
    /* its grain's tile on its way (core's PENDING): key 11 held; loaded: released */
    st_flags = OMK_STILLFX_IN_FORCE | OMK_STILLFX_PENDING;
    cad_fx_ready_service();
    CHECK(r_keys == 1u << 11);
    st_flags = OMK_STILLFX_IN_FORCE | OMK_STILLFX_GRAIN;
    cad_fx_ready_service();
    CHECK(r_keys == 0);
    i = (int)r_holds;
    cad_fx_ready_service();
    CHECK((int)r_holds == i);               /* unchanged: not said again */
    st_flags = 0;
    /* a profile's new effects: given at once by the ready service, not held after that */
    f.grain = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_COLOR(2), &f) == 0);
    cad_fx_ready_service();
    CHECK(calls == 2 && last.grain == 1 && r_keys == 0);
    f.grain = 2;
    CHECK(cad_prof_effects(&me, OMK_PROF_COLOR(2), &f) == 0);
    cad_fx_service();
    calls = 1;
    mode_now = OMK_PROF_COLOR(1);           /* a profile without effects: none */
    cad_fx_service();
    CHECK(calls == 2 && !have);
    cad_fx_service();
    CHECK(calls == 2);
    mode_now = OMK_PROF_CC;                 /* Color Creator: key 9 */
    f.grain = 0;
    f.tile = -1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 3 && have && last.key == OM5M2_KEY_COLOR_CREATOR && last.grain == 0 && last.bloom == 3);
    CHECK(last.ext == OMK_STILLFX_EXT4 && last.clarity == 0 && last.art == 0);
    f.gnd = 2;                              /* the graduated ND: not made (left out), -3; the rest still made */
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == -3);
    cad_fx_service();
    CHECK(calls == 3);
    f.gnd = 0;
    /* version 3: clarity, the shape steps, Soft Focus, Star Light and Blur - made, with the grain */
    f.clarity = 7;                          /* held to 5 */
    f.shape[0] = 1;
    f.shape[3] = -3;                        /* held to -2 */
    f.grain = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 4 && last.clarity == 5 && last.shape[0] == 1 && last.shape[3] == -2 && last.grain == 1 &&
          last.ext == OMK_STILLFX_EXT4);
    f.art = OMK_ART_STAR;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 5 && last.art == OMK_STILLFX_ART_STAR && last.form == 0 && last.grain == 1);
    f.art = OMK_ART_BLUR_LR;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 6 && last.art == OMK_STILLFX_ART_BLUR_LR);
    f.art = OMK_ART_SOFT;
    f.clarity = 0;
    f.shape[0] = f.shape[3] = 0;
    f.grain = 0;
    f.optics[OMK_OPTICS_BLOOM] = f.optics[OMK_OPTICS_HALATION] = 0;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);     /* Soft Focus alone: a subject */
    cad_fx_service();
    CHECK(calls == 7 && have && last.art == OMK_STILLFX_ART_SOFT && last.key == OM5M2_KEY_COLOR_CREATOR);
    f.art = 0;
    f.border = -9;                          /* a border alone: a subject, held to -5 */
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 8 && have && last.border == -5 && !last.art);
    f.border = 0;
    f.optics[OMK_OPTICS_BLOOM] = 3;
    f.optics[OMK_OPTICS_HALATION] = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    calls = 3;
    /* the masks: shading, Pin Hole, White Edge, Shade and Frame as the form - made */
    f.art = OMK_ART_SHADE_LR;
    f.shading = -7;                         /* held to -5 */
    f.pinhole = 2;
    f.white_edge = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 4 && have && last.key == OM5M2_KEY_COLOR_CREATOR && last.shading == -5 && last.pinhole == 2 &&
          last.white_edge == 1 && last.form == OMK_STILLFX_FORM_SHADE_LR && last.bloom == 3);
    f.art = OMK_ART_FRAME;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 5 && last.form == OMK_STILLFX_FORM_FRAME);
    /* the masks alone */
    memset(&f, 0, sizeof(f));
    f.tile = -1;
    f.shading = 3;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(calls == 6 && have && last.shading == 3 && !last.grain && !last.bloom && !last.halation);
    /* a Monochrome Profile: key 12; its shading alone is the camera's own (none of ours), with Pin Hole ours */
    f.optics[OMK_OPTICS_HALATION] = 2;
    CHECK(cad_prof_effects(&me, OMK_PROF_MONO(1), &f) == 0);
    mode_now = OMK_PROF_MONO(1);
    cad_fx_service();
    CHECK(calls == 7 && have && last.key == OM5M2_KEY_MONO_PROFILE && last.halation == 2 && last.shading == 0);
    f.pinhole = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_MONO(1), &f) == 0);
    cad_fx_service();
    CHECK(calls == 8 && last.shading == 3 && last.pinhole == 1);
    f.optics[OMK_OPTICS_HALATION] = 0;
    f.pinhole = 0;
    CHECK(cad_prof_effects(&me, OMK_PROF_MONO(1), &f) == 0);   /* its shading alone: no subject */
    cad_fx_service();
    CHECK(calls == 9 && !have);
    mode_now = OMK_PROF_STOCK(3);           /* a stock mode: none, already given */
    cad_fx_service();
    CHECK(calls == 9);
    memset(&f, 0, sizeof(f));
    f.tile = -1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);         /* all 0: none */
    CHECK(cad_prof_effects(&me, 0, &f) == -1 && cad_prof_effects(&me, 0x21, &f) == -1);
    /* [CADDRV] fx_test: that subject whatever the mode */
    CHECK(test_parse("11,2,3") == -1 && test_parse("11,2,3,0,0x") == -1 && test_parse("11,2,3,0,0,5,1") == -1 &&
          test_parse("11,2,3,0,0,11,0,0,0") == -1 && test.key == 0);
    CHECK(test_parse("11,2,3,1,0") == 0 && test.key == 11 && test.grain == 2 && test.tile == 2 && test.bloom == 1 &&
          test.shading == 0 && !test.pinhole);
    cad_fx_service();
    CHECK(calls == 10 && have && last.key == 11 && last.tile == 2 && last.grain == 2 && last.bloom == 1);
    CHECK(test_parse("12,0,1,0,0,2,4,0,3") == 0 && test.key == 12 && test.shading == -3 && test.pinhole == 4 &&
          test.form == 3 && test.clarity == 0 && test.art == 0);
    CHECK(test_parse("12,0,1,0,0,5,0,0,0,8,2") == 0 && test.clarity == 3 && test.art == 2 &&
          test.ext == OMK_STILLFX_EXT4);
    CHECK(test_parse("12,0,1,0,0,5,0,0,0,11,2") == -1 && test_parse("12,0,1,0,0,5,0,0,0,8") == -1);
    CHECK(test_parse("12,0,1,0,0,5,0,0,0,5,0,8") == 0 && test.border == 3 && !test.clarity);
    CHECK(test_parse("12,0,1,0,0,5,0,0,0,5,0,11") == -1 && test_parse("12,0,1,0,0,5,0,0,0,5,0,8,1") == -1);
    CHECK(test_parse("12,0,1,0,0,5,0,0,0,8,2") == 0 && test.border == 0);
    /* the photo shapes: none here, then passed on to core's */
    CHECK(cad_crop_state() == CADDRV_NO_CROP && cad_crop_set(&me, OMK_CROP_XPAN) == -3);
    crop = &crops;
    CHECK(cad_crop_set(&me, OMK_CROPS) == -1 && cad_crop_set(&me, OMK_CROP_5_4) == 0 && cad_crop_state() == OMK_CROP_5_4);
    /* refused by core: nothing comes, nothing held */
    test.key = 0;
    mode_now = OMK_PROF_CC;
    f.grain = 0;
    f.tile = -1;
    f.optics[OMK_OPTICS_BLOOM] = 2;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    set_rc = -1;
    st_flags = OMK_STILLFX_PENDING;
    cad_fx_ready_service();
    CHECK(given_rc == -1 && r_keys == 0);
    set_rc = 0;
    cad_fx_ready_service();                 /* the same subject: not given again, PENDING ignored after a refusal */
    CHECK(r_keys == 0);
    given_rc = 1;
    cad_fx_ready_service();                 /* given again (0): held while PENDING */
    CHECK(given_rc == 0 && r_keys == 1u << 9);
    st_flags = 0;
    cad_fx_ready_service();
    CHECK(r_keys == 0);
    /* a RAW edit's look (raw.c) comes before the mode in force; without effects: none; the edit over: the mode's again */
    f.optics[OMK_OPTICS_BLOOM] = 3;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);
    cad_fx_service();
    CHECK(have && last.key == OM5M2_KEY_COLOR_CREATOR && last.bloom == 3);
    raw_prof = OMK_PROF_MONO(2);
    raw_fx.tile = -1;
    raw_fx.optics[OMK_OPTICS_HALATION] = 2;
    CHECK(cad_fx_on_its_way());             /* not given yet */
    cad_fx_service();
    CHECK(have && last.key == OM5M2_KEY_MONO_PROFILE && last.halation == 2 && last.bloom == 0 && !cad_fx_on_its_way());
    raw_prof = OMK_PROF_COLOR(1);
    raw_fx.optics[OMK_OPTICS_HALATION] = 0;
    cad_fx_service();
    CHECK(!have && !cad_fx_on_its_way());
    raw_prof = 0;
    cad_fx_service();
    CHECK(have && last.key == OM5M2_KEY_COLOR_CREATOR && last.bloom == 3);
    if (!failed)
        puts("ok");
    return failed != 0;
}
