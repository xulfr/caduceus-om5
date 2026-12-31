/* CADNNT with an engine of the test's own: right answers, a wrong map, a wrong mark, a damaged file, a run that does not end */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cadnnt.c"

struct omk_file_s { const unsigned char *p; u32 n; };
static unsigned char file[3][4096], good[3][512];
static u32 file_n;
static struct omk_file_s open_file;
static char logged[8192];
static int mode, freed, runs, every_on;
static void (*tick)(void *);
static u32 *seen_par;
static unsigned char pool[3][4096] __attribute__((aligned(64)));
static int pools;

static void t_log(omk_mod *m, int level, const char *f, ...)
{
    va_list v;
    size_t n = strlen(logged);

    (void)m, (void)level;
    va_start(v, f);
    vsnprintf(logged + n, sizeof(logged) - n, f, v);
    va_end(v);
    strncat(logged, "\n", sizeof(logged) - strlen(logged) - 1);
}
static omk_file *t_open(omk_mod *m, const char *name, const char *how)
{
    (void)m, (void)how;
    if (strcmp(name + 3, ".NNT"))
        return 0;
    open_file.p = file[name[2] - '1'];
    open_file.n = file_n;
    return (omk_file *)&open_file;
}
static u32 t_read(omk_file *f, void *b, u32 n)
{
    struct omk_file_s *o = (struct omk_file_s *)f;

    n = n < o->n ? n : o->n;
    memcpy(b, o->p, n);
    o->p += n, o->n -= n;
    return n;
}
static void t_close(omk_file *f) { (void)f; }
static u32 t_ms(void) { return 30000; }
static int t_int(omk_mod *m, const char *k, int d) { (void)m; return strcmp(k, "passes") ? d : 2; }
static int t_bool(omk_mod *m, const char *k, int d) { (void)m, (void)k, (void)d; return 1; }
static int t_every(omk_mod *m, u32 ms, void (*fn)(void *), void *c) { (void)m, (void)c; every_on = ms != 0; tick = fn; return 0; }
static int e_load(omk_mod *m, const char *n, u32 p, u32 r, omk_engine_prog *g)
{
    (void)m;
    memset(g, 0, sizeof(*g));
    g->rows = 64, g->block = pool[0];
    return strcmp(n + 3, ".DSP") || p != 8 || r != 4 ? -3 : 0;
}
static void *e_memory(omk_mod *m, u32 n) { (void)m; return n > sizeof(pool[0]) ? 0 : pool[pools++ % 2 + (n > 64)]; }
static int e_free(omk_mod *m, void *b) { (void)m, (void)b; freed++; return 0; }
static int e_run(omk_mod *m, const omk_engine_prog *g, const void *par_, u32 wait, omk_engine_res *r)
{
    u32 x = head.seed * 1103515245u + 12345u;

    (void)m, (void)g;
    memset(r, 0, sizeof(*r));
    seen_par = (u32 *)par_;
    runs++;
    if (wait <= 100 || seen_par[0] != (u32)(uptr)mem || ((u32 *)(mem + head.picture))[0] != x >> 8 || mem[map[0].at] != 0x5a)
        r->outcome = OMK_ENGINE_REFUSED;
    if (mode == 3)
        r->outcome = OMK_ENGINE_LATE;
    memcpy(mem + map[0].at, good[set], 512);
    if (mode == 1 && set == 1)
        mem[map[0].at + 64 + 31] ^= 1;      /* counts */
    mem[map[0].at + 33] ^= 1;               /* past `valid`: does not */
    r->words[0] = mode == 2 ? 0 : RESULT_DONE;
    r->start_us = 100, r->done_us = 100 + 1000 * (u32)runs;
    return 0;
}
static const omk_engine engine = {OMK_ENGINE_VERSION, sizeof(omk_engine), e_load, e_memory, e_free, e_run, 0, 0};
static int t_find(omk_mod *m, const char *n, u32 v, const void **t, u32 *s)
{
    (void)m, (void)s;
    *t = &engine;
    return strcmp(n, "core.engine") || v != OMK_ENGINE_VERSION;
}

static void make(void)
{
    u32 i, k;

    for (i = 0; i < 3; i++) {
        nnt_head h = {{'N', 'N', 'T', 'T'}, 1, 1, 256, 2048, 1024, 16, 7 + i, 5, 0, {0}};
        nnt_map q = {"head", 256, 8, 32, 0, {0, 0}};

        for (k = 0; k < 256; k++)
            file[i][128 + k] = (unsigned char)(k * 7 + i);
        for (k = 0; k < 512; k++)
            good[i][k] = (unsigned char)(k * 5 + i);
        h.hash = hash_words((u32 *)(void *)(file[i] + 128), 64);
        mem = good[i];
        q.at = 0;
        q.hash = hash_map(&q);
        q.at = 256;
        memcpy(file[i], &h, 64);
        memcpy(file[i] + 64, &q, 32);
    }
    file_n = 128 + 256;
}

static int go(int how, const char *want)
{
    omk_api a;
    int i;

    memset(&a, 0, sizeof(a));
    a.version = OMK_API_VERSION, a.size = sizeof(a);
    a.log = t_log, a.file_open = t_open, a.file_read = t_read, a.file_close = t_close, a.ms = t_ms, a.cfg_int = t_int;
    a.cfg_bool = t_bool, a.every = t_every, a.svc_find = t_find;
    mode = how, runs = freed = 0, logged[0] = 0;
    mem = 0, set = sets_right = over = 0;
    if (module_init(&a, (omk_mod *)&a))
        return 1;
    for (i = 0; i < 50 && every_on; i++)
        tick(0);
    if (every_on || !strstr(logged, want)) {
        printf("case %d: no \"%s\" in\n%s", how, want, logged);
        return 1;
    }
    return 0;
}

int main(void)
{
    int bad;

    make();
    bad = go(0, "finished: 3 of 3 networks right\n") || runs != 6 || freed != 6 || !strstr(logged, "NN3: ALL RIGHT: 2 of 2 runs right; engine time 5000 to 6000 us, 5500 on average");
    bad |= go(1, "finished: 2 of 3 networks right\n") || !strstr(logged, "NN2 run 1: map head is WRONG") || !strstr(logged, "NN2: WRONG: 0 of 2");
    bad |= go(2, "finished: 0 of 3 networks right\n");
    bad |= go(3, "stopped: a run did not end") || runs != 1 || freed;
    file[1][200] ^= 1;
    bad |= go(0, "finished: 1 of 3 networks right; stopped: a file is damaged");
    file[1][200] ^= 1;
    file[0][4] = 2;
    bad |= go(0, "stopped: a file is not what this module reads");
    puts(bad ? "FAILED" : "ok");
    return bad;
}
