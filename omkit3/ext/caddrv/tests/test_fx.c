/* CADDRV host test: fx.c against a stand-in of core.stills_fx. The profile in force with its grain, glow and halation is
 * the service's subject (key 11 for a Colour Profile, 9 for Color Creator), none on a Monochrome Profile or another mode;
 * the subject is given again only when it changes; prof_effects answers -3 for what the service cannot make. Run by
 * omkit3/build.py --test. Prints "ok" */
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

static u32 s_state(void)
{
    return 0;
}

static const omk_stillfx svc = {OMK_STILLFX_VERSION, sizeof(omk_stillfx), s_take, s_subject, s_state};

static int f_svc_find(omk_mod *m, const char *name, u32 min_version, const void **table, u32 *size)
{
    (void)m;
    if (strcmp(name, OMK_STILLFX_SVC) || min_version > OMK_STILLFX_VERSION)
        return -2;
    *table = &svc;
    *size = sizeof(svc);
    return 0;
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

int main(void)
{
    static omk_api a;
    omk_prof_fx f;

    a.svc_find = f_svc_find;
    a.log = f_log;
    a.cfg_str = f_cfg_str;
    api = &a;
    cad_fx_service();
    CHECK(calls == 0);                      /* not taken: nothing */
    CHECK(cad_fx_install() == 0 && takes == 1 && taker == &me);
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
    f.clarity = 2;                          /* not made by the service: -3, the rest still made */
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == -3);
    cad_fx_service();
    CHECK(calls == 3);
    f.clarity = 0;
    f.shape[0] = 1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == -3);
    CHECK(cad_prof_effects(&me, OMK_PROF_MONO(1), &f) == -3);   /* a Monochrome Profile: kept only */
    mode_now = OMK_PROF_MONO(1);
    cad_fx_service();
    CHECK(calls == 4 && !have);
    mode_now = OMK_PROF_STOCK(3);           /* a stock mode: none, already given */
    cad_fx_service();
    CHECK(calls == 4);
    memset(&f, 0, sizeof(f));
    f.tile = -1;
    CHECK(cad_prof_effects(&me, OMK_PROF_CC, &f) == 0);         /* all 0: none */
    CHECK(cad_prof_effects(&me, 0, &f) == -1 && cad_prof_effects(&me, 0x21, &f) == -1);
    /* [CADDRV] fx_test: that subject whatever the mode */
    CHECK(test_parse("11,2,3") == -1 && test_parse("11,2,3,0,0x") == -1 && test.key == 0);
    CHECK(test_parse("11,2,3,1,0") == 0 && test.key == 11 && test.grain == 2 && test.tile == 2 && test.bloom == 1);
    cad_fx_service();
    CHECK(calls == 5 && have && last.key == 11 && last.tile == 2 && last.grain == 2 && last.bloom == 1);
    if (!failed)
        puts("ok");
    return failed != 0;
}
