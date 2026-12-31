/* CADBIRD (cadbird.h): the missing half of the camera's own subject autofocus. The C-AF chooser of the OM-5 Mark II 1.1
 * still asks for a detected subject at every start and every frame, reads three target slots and calls a setter for the
 * chosen part; stock answers "none" (0x606d8f97), never writes the slots and has empty setters (0x606d9d45, ..48, ..4b).
 * This puts in the answer, the body slot and the body setter. There is NO detector here: until one offers a box through
 * the service, only [CADBIRD] test_box does.
 * Settings: follow = on (default off: nothing is hooked); test_box = off | left | right | sweep.
 * C-AF and C-AF+TR; S-AF never asks. In C-AF+TR a subject goes before the camera's tracker, which has the focus without one.
 * Worked on a camera with CADFIND's birds in C-AF, 31 December; the rest NOT camera-tested. */
#include "omk_ext.h"
#include "omk_om5m2.h"
#include "bird.h"

#define LOG(level, ...) api->log(self, level, __VA_ARGS__)
#define TICK_MS 50
#define REPORT_US 2000000u

static const omk_api *api;
static omk_mod *self;
static const omk_ext_api *x;
static bird_shared *sh;                     /* arena: past the cache */
static int test_box;

void bird_tramp_gate(void);                 /* thunks.s */
void bird_tramp_body(void);

/* The focus task, any CPU */
u32 bird_gate(void)
{
    return bird_gate_answer(sh, x->ticks());
}

void bird_set_body(void)
{
    bird_set_point(sh);
}

static int offer(const cadbird_box *b)
{
    if (!bird_box_ok(b))
        return -1;
    bird_put(sh, b, x->ticks());
    return 0;
}

static void clear(void)
{
    bird_put(sh, 0, 0);
}

static int running(void)
{
    return bird_running(sh, x->ticks());
}

static const cadbird_subject table = {CADBIRD_SVC_VERSION, sizeof(cadbird_subject), offer, clear, running};

/* Core task: the stand-in box, and what the focus task did since the last line */
static void tick(void *ctx)
{
    static u32 last, seen_asked, seen_set;
    u32 now = x->ticks(), asked, set;
    cadbird_box b;

    (void)ctx;
    if (bird_test_box(test_box, api->ms(), &b))
        offer(&b);
    asked = sh->asked;
    set = sh->set;
    if (((now - last) & TICK_MASK) < REPORT_US || (asked == seen_asked && set == seen_set))
        return;
    last = now;
    LOG(OMK_LOG_INFO, "asked %u, opened %u, set %u; box %d,%d; AF point kind %u at %u,%u; tracking mode %s",
        asked, sh->opened, set, (int)sh->x, (int)sh->y, R8(AF_POINT), R32(AF_POINT + 0x10), R32(AF_POINT + 0x14),
        bird_tracking() ? "on" : "off");
    seen_asked = asked;
    seen_set = set;
}

static int test_mode(const char *s)
{
    return s[0] == 'l' ? TEST_LEFT : s[0] == 'r' ? TEST_RIGHT : s[0] == 's' ? TEST_SWEEP : TEST_OFF;
}

int ext_init(const omk_api *a, omk_mod *m, const omk_ext_api *t)
{
    static const u8 gate[] = {0xdd, 0x51, 0x90, 0xfb, 0xff, 0, 0}, body[] = {0xcd, 0x4c, 0xff, 0, 4};
    u32 i;
    int c;

    if (!a || !t || a->version < 25 || a->size < sizeof(*a) || t->version < OM5M2_EXT_LEVEL || t->size < sizeof(*t))
        return 1;
    api = a;
    self = m;
    x = t;
    OMK_MODULE_KIND(api, self);
    if (!api->cfg_bool(self, "follow", 0)) {
        LOG(OMK_LOG_INFO, "follow = off: nothing hooked");
        return 0;
    }
    test_box = test_mode(api->cfg_str(self, "test_box", "off"));
    sh = api->alloc(self, sizeof(*sh));
    if (!sh)
        return 2;
    for (i = 0; i < sizeof(*sh) / 4; i++)
        ((volatile u32 *)sh)[i] = 0;
    c = x->hook_begin(self);
    if (c < 0)
        return 3;
    if (x->hook_jump(c, 0x6071ff46, gate, sizeof(gate), (void *)bird_tramp_gate) ||
        x->hook_jump(c, 0x60720412, body, sizeof(body), (void *)bird_tramp_body) ||
        x->hook_word(c, 0x6072355c, 0x00a059c8, 0x00a046c8) ||
        x->hook_region(c, SLOT_BODY - 0x40000000u, SLOTS * SLOT_BYTES) ||
        x->hook_region(c, AF_POINT - 0x40000000u, AF_POINT_BYTES))
        return 4;
    if (api->every(self, TICK_MS, tick, 0) || api->svc_offer(self, CADBIRD_SVC, CADBIRD_SVC_VERSION, &table, sizeof(table)))
        return 5;
    if (x->hook_commit(c))
        return 6;
    LOG(OMK_LOG_INFO, "C-AF asks for a subject; stand-in box %u (0 none, 1 left, 2 right, 3 sweep)", (u32)test_box);
    return 0;
}
