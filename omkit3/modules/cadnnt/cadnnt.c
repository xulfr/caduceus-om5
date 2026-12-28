/* CADNNT: a test module. It runs the bird detector's layers on the camera's own image engine and compares every value with
 * what the computer worked out, then writes "all right" or what differs, and the times, to CORE.LOG. No picture, setting or
 * screen of the camera is touched, and there is no detector: the weights are random numbers.
 *
 * NN1 (narrow maps), NN2 (wide maps) and NN3 (the whole network) are made by tools/nn/camera_test.py on the detector's branch
 * (claude/project-thread-d6knxg), which describes the files: OMKIT\CADNNT\NNn.DSP and .NNT. Settings: run = on (default
 * off: nothing is loaded); after = seconds from power-on to the first (default 20); passes = runs of each (default 10).
 * One run a step of the core loop. The first answer that is not "ran to its end" stops everything. */
#include "omk_api.h"
#include "omk_engine.h"

#define LOG(level, ...) api->log(self, level, __VA_ARGS__)
#define SETS 3
#define MAPS 24
#define MEMORY_MAX 0x200000u
#define PAR_BYTES 8                         /* the memory's address, the list's place in it */
#define RESULT_DONE 0x4e4e4f4bu
#define WAIT_MS 200                         /* past the firmware's deadline of 100 ms */

typedef struct {
    char magic[4];
    u16 version, maps;
    u32 blob, memory, picture, pixels, seed, est_us, hash;
    u32 zero[7];
} nnt_head;

typedef struct {
    char name[8];
    u32 at, vectors, valid, hash, zero[2];
} nnt_map;

typedef char nnt_sizes[sizeof(nnt_head) == 64 && sizeof(nnt_map) == 32 ? 1 : -1];

static const omk_api *api;
static omk_mod *self;
static const omk_engine *eng;
static omk_engine_prog prog;
static nnt_head head;
static nnt_map map[MAPS];
static u32 *par;
static u8 *mem;
static u32 set, pass, passes, start_ms, right, best, worst, total, sets_right, over;

static u32 rolled(u32 h, u32 w)
{
    return ((h << 5 | h >> 27) ^ w) * 0x9e3779b1u;
}

static u32 hash_words(const volatile u32 *p, u32 n)
{
    u32 h = 2166136261u;

    while (n--)
        h = rolled(h, *p++);
    return h;
}

/* The first `valid` bytes of every vector of 64 */
static u32 hash_map(const nnt_map *m)
{
    const volatile u32 *p = (const volatile u32 *)(mem + m->at);
    u32 h = 2166136261u, i, k;

    for (i = 0; i < m->vectors; i++, p += 16)
        for (k = 0; k < m->valid / 4; k++)
            h = rolled(h, p[k]);
    return h;
}

static void draw_picture(void)
{
    volatile u32 *p = (volatile u32 *)(mem + head.picture);
    u32 x = head.seed, i;

    for (i = 0; i < head.pixels; i++) {
        x = x * 1103515245u + 12345u;
        p[i] = x >> 8;
    }
}

static void finish(const char *why)
{
    over = 1;
    api->every(self, 0, 0, 0);
    LOG(OMK_LOG_INFO, "finished: %u of %u networks right%s%s", sets_right, (u32)SETS, *why ? "; stopped: " : "", why);
}

static int bad_head(void)
{
    u32 i;

    if (head.magic[0] != 'N' || head.magic[1] != 'N' || head.magic[2] != 'T' || head.magic[3] != 'T' || head.version != 1 ||
        !head.maps || head.maps > MAPS || head.memory > MEMORY_MAX || (head.memory & 63) || head.blob > head.memory ||
        (head.blob & 3) || (head.picture & 63) || head.picture > head.memory || head.pixels > (head.memory - head.picture) / 4)
        return 1;
    for (i = 0; i < head.maps; i++)
        if (map[i].name[7] || (map[i].at & 63) || map[i].at > head.memory || map[i].valid > 64 || (map[i].valid & 3) ||
            map[i].vectors > (head.memory - map[i].at) / 64)
            return 1;
    return 0;
}

/* 0, or why not */
static const char *load_set(void)
{
    char name[8] = "NNn.NNT";
    u8 pad[64];
    omk_file *f;
    u32 rest;
    const char *why = 0;
    int rc;

    name[2] = (char)('1' + set);
    f = api->file_open(self, name, "r");
    if (!f)
        return "a file is missing";
    if (api->file_read(f, &head, sizeof(head)) != sizeof(head) || head.maps > MAPS ||
        api->file_read(f, map, head.maps * sizeof(*map)) != head.maps * sizeof(*map) || bad_head())
        why = "a file is not what this module reads";
    rest = -(head.maps * (u32)sizeof(*map)) & 63;
    if (!why && rest && api->file_read(f, pad, rest) != rest)
        why = "a file is too short";
    if (!why && !(mem = eng->memory(self, head.memory)))
        why = "no memory for the network";
    if (!why && (api->file_read(f, mem, head.blob) != head.blob || hash_words((u32 *)mem, head.blob / 4) != head.hash))
        why = "a file is damaged";
    api->file_close(f);
    if (why)
        return why;
    name[4] = 'D', name[5] = 'S', name[6] = 'P';
    rc = eng->load(self, name, PAR_BYTES, 4, &prog);
    if (rc) {
        LOG(OMK_LOG_WARN, "%s: not loaded (%d)", name, rc);
        return "the program does not load";
    }
    par[0] = (u32)(uptr)mem;
    par[1] = 0;
    pass = right = total = worst = 0;
    best = ~0u;
    LOG(OMK_LOG_INFO, "NN%u: %u maps, %u KB, the estimate %u us", set + 1, (u32)head.maps, head.memory >> 10, head.est_us);
    return 0;
}

static const char *run_once(void)
{
    static const char *const outcome[] = {"ran to its end", "refused by the set-up", "past the firmware's deadline",
                                          "refused by the firmware", "no answer"};
    omk_engine_res r;
    u32 i, bad = 0, us;
    int rc;

    for (i = 0; i < head.maps; i++) {       /* what an earlier run left must not pass for this one's */
        volatile u32 *p = (volatile u32 *)(mem + map[i].at);
        u32 k;

        for (k = 0; k < map[i].vectors * 16; k++)
            p[k] = 0x5a5a5a5au;
    }
    draw_picture();                         /* last: a network written in place has maps over it */
    rc = eng->run(self, &prog, par, WAIT_MS, &r);
    if (rc) {
        LOG(OMK_LOG_WARN, "NN%u: not posted (%d)", set + 1, rc);
        return "the engine did not take the request";
    }
    if (r.outcome != OMK_ENGINE_OK) {
        LOG(OMK_LOG_WARN, "NN%u run %u: %s (result %x, set-up %u, %u us)", set + 1, pass + 1,
            r.outcome <= OMK_ENGINE_GIVEN_UP ? outcome[r.outcome] : "?", r.result, r.rejected, r.done_us);
        return "a run did not end";
    }
    us = r.done_us - r.start_us;
    if (r.words[0] != RESULT_DONE)
        LOG(OMK_LOG_WARN, "NN%u run %u: the program's mark is %08x", set + 1, pass + 1, r.words[0]);
    for (i = 0; i < head.maps; i++) {
        u32 h = hash_map(&map[i]);

        if (h == map[i].hash)
            continue;
        if (!bad++)
            LOG(OMK_LOG_WARN, "NN%u run %u: map %s is WRONG (%08x, not %08x), the first of them", set + 1, pass + 1,
                map[i].name, h, map[i].hash);
    }
    right += !bad && r.words[0] == RESULT_DONE;
    total += us;
    best = us < best ? us : best;
    worst = us > worst ? us : worst;
    return 0;
}

static void step(void *ctx)
{
    const char *why;

    (void)ctx;
    if (over || api->ms() < start_ms)
        return;
    if (!mem) {
        why = load_set();
        if (why)
            finish(why);
        return;
    }
    why = run_once();
    if (why) {                              /* the blocks stay: the engine may still use them */
        finish(why);
        return;
    }
    if (++pass < passes)
        return;
    LOG(right == passes ? OMK_LOG_INFO : OMK_LOG_WARN, "NN%u: %s: %u of %u runs right; engine time %u to %u us, %u on average",
        set + 1, right == passes ? "ALL RIGHT" : "WRONG", right, passes, best, worst, total / passes);
    sets_right += right == passes;
    if (eng->free(self, prog.block) || eng->free(self, mem)) {
        finish("the engine is still busy");
        return;
    }
    mem = 0;
    if (++set == SETS)
        finish("");
}

int module_init(const omk_api *a, omk_mod *m)
{
    const void *t = 0;
    int n;

    if (a->version < OMK_API_VERSION || a->size < sizeof(*a))
        return 1;
    api = a;
    self = m;
    OMK_MODULE_KIND(api, self);
    if (!api->cfg_bool(self, "run", 0)) {
        LOG(OMK_LOG_INFO, "run = off: nothing loaded");
        return 0;
    }
    if (api->svc_find(self, OMK_ENGINE_SVC, OMK_ENGINE_VERSION, &t, 0) || !t) {
        LOG(OMK_LOG_ERROR, "this core has no %s", OMK_ENGINE_SVC);
        return 2;
    }
    eng = t;
    par = eng->memory(self, 64);
    if (!par)
        return 3;
    n = api->cfg_int(self, "passes", 10);
    passes = n < 1 ? 1 : n > 1000 ? 1000 : (u32)n;
    n = api->cfg_int(self, "after", 20);
    start_ms = (n < 0 ? 0 : n > 600 ? 600 : (u32)n) * 1000u;
    if (api->every(self, 250, step, 0))
        return 4;
    LOG(OMK_LOG_INFO, "the network's test starts %u s after power-on, %u runs of each", start_ms / 1000, passes);
    return 0;
}
