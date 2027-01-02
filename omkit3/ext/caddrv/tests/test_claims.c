/* CADDRV host test: res/claims.txt against the code. The timeout's words (uitime.h) are declared with stock values that
 * decode to the stock time at every site, and ut_word gives each site any time with the opcode bytes kept; the jump
 * sites and the words CADDRV switches are declared, with the stock bytes its sources check. Run by omkit3/build.py
 * --test with CLAIMS defined as the file's path. Prints "ok" */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "omk_types.h"
#include "uitime.h"
#include "pmkey.h"
#include "stack.h"

#define LO 0x60e3c000u
#define HI 0x60e3e000u
static u8 mem[HI - LO];                     /* the timer's code as the declared words give it */
static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #c);                     \
            failed++;                                                           \
        }                                                                       \
    } while (0)

typedef struct {
    char kind[8];
    u32 addr, n;
    u8 b[8];
    u32 word, len;
} claim;
static claim cl[64];
static u32 ncl;

static void load(const char *path)
{
    char line[256], *p;
    FILE *f = fopen(path, "r");

    CHECK(f != 0);
    while (f && fgets(line, sizeof(line), f)) {
        claim *c = &cl[ncl];
        int used;

        if ((p = strchr(line, '#')))
            *p = 0;
        if (sscanf(line, "%7s %x%n", c->kind, &c->addr, &used) < 2)
            continue;
        p = line + used;
        if (!strcmp(c->kind, "jump"))
            while (c->n < 8 && sscanf(p, "%hhx%n", &c->b[c->n], &used) == 1) {
                c->n++;
                p += used;
            }
        else if (!strcmp(c->kind, "word"))
            sscanf(p, "%x", &c->word);
        else if (!strcmp(c->kind, "region"))
            sscanf(p, "%x", &c->len);
        ncl++;
    }
    if (f)
        fclose(f);
}

static const claim *find(const char *kind, u32 addr)
{
    u32 i;

    for (i = 0; i < ncl; i++)
        if (!strcmp(cl[i].kind, kind) && (cl[i].addr == addr ||
            (!strcmp(kind, "region") && addr >= cl[i].addr && addr < cl[i].addr + cl[i].len)))
            return &cl[i];
    return 0;
}

int main(void)
{
    static const u8 pmkey[5] = {0xcf, 0xf0, 0xf8, 0xfe, 0xc8};  /* pmkey.c cad_pmkey_install */
    static const u8 built[5] = {0xdd, 0x2d, 0xac, 0xa1, 0xff};  /* pmkey.c cad_entry_install */
    static const u8 scp[5] = {0xdd, 0xd8, 0x5a, 0x04, 0x00};
    static const u8 shot[5] = {0xcd, 0x58, 0x05, 0x00, 0x00};
    const claim *c;
    u32 i, k, a, ms;

    load(CLAIMS);
    CHECK(ncl > 10);
    /* the jumps, with the stock bytes the sources check */
    CHECK((c = find("jump", PMK_ACTION)) && c->n >= 5 && !memcmp(c->b, pmkey, 5));
    CHECK((c = find("jump", 0x60ed5df9)) && c->n >= 5 && !memcmp(c->b, built, 5));
    CHECK((c = find("jump", 0x60ecf516)) && c->n >= 5 && !memcmp(c->b, scp, 5));
    /* the words and regions CADDRV switches */
    CHECK((c = find("word", 0x61234464)) && c->word == 0x60ed6476);         /* pmkey.c PM_DELETE_WORD, its stock */
    CHECK((c = find("jump", 0x614ce874)) && c->n == 5 && !memcmp(c->b, shot, 5));   /* raw.c SHOT_SITE */
    CHECK((c = find("word", 0x612a162c)) && c->word == 0x60f17b99);         /* raw.c KEY_WORD, END_WORD, START_WORD */
    CHECK((c = find("word", 0x612a1628)) && c->word == 0x60f3d463);         /* ... PRESS_WORD, REC_WORD */
    CHECK((c = find("word", 0x61237d40)) && c->word == 0x60edbb45);
    CHECK((c = find("word", 0x61237e04)) && c->word == 0x60ede8c9);         /* TOUCH_WORD */
    CHECK((c = find("word", 0x61237d0c)) && c->word == 0x60edb5a7);         /* PLAY_WORD, PLAY_UP_WORD */
    CHECK((c = find("word", 0x61237f2c)) && c->word == 0x60ee0df6);
    CHECK((c = find("word", 0x60bb5d78)) && c->word == 0x608e3130);
    CHECK((c = find("word", 0x60bb5d90)) && c->word == 0x608e35bb);
    CHECK((c = find("word", STACK_WORD)) && c->word == STACK_STOCK);        /* stack.c: the branch's two bytes alone, to NOPs */
    CHECK((STACK_STOCK ^ STACK_ANY) >> 16 == 0 && (STACK_ANY & 0xffff) == 0xcbcb && (STACK_STOCK & 0xff) == 0xc9);
    CHECK(find("region", 0x620c8984));                                         /* draw.c TP_CB */
    CHECK(find("region", 0xa407f540 - 0x40000000) && find("region", 0xa407f540 - 0x40000000 + 0x7fffc));   /* prof.c */
    /* the timer's words: each declared, together the stock time at every site */
    for (i = 0; i < UT_PM_SITES; i++)
        for (k = 1; k <= 2; k++) {
            a = (ut_pm_sites[i] + k) & ~3u;
            CHECK((c = find("word", a)) != 0);
            if (c)
                memcpy(mem + (a - LO), &c->word, 4);
        }
    for (i = 0; i < UT_PM_SITES; i++)      /* the call and its event live outside the declared words: put them */
        mem[ut_pm_sites[i] - LO] = 0x2d;
    for (i = 0; i < UT_PM_SITES; i++)
        CHECK((s16)(mem[ut_pm_sites[i] + 1 - LO] | mem[ut_pm_sites[i] + 2 - LO] << 8) == UT_STOCK_MS);
    /* ut_word: any time at every site, the other bytes of each word kept */
    for (ms = 1000; ms <= 32767; ms += 3889) {
        static u8 m2[HI - LO];

        memcpy(m2, mem, sizeof(m2));
        for (i = 0; i < ncl; i++)
            if (!strcmp(cl[i].kind, "word") && cl[i].addr >= LO && cl[i].addr < HI) {
                u32 v = ut_word(cl[i].addr, cl[i].word, ut_pm_sites, UT_PM_SITES, ms), b;

                for (b = 0; b < 4; b++)
                    if (((v >> (8 * b)) & 0xff) != ((cl[i].word >> (8 * b)) & 0xff)) {
                        u32 at = cl[i].addr + b, s, hit = 0;

                        for (s = 0; s < UT_PM_SITES; s++)
                            hit |= at == ut_pm_sites[s] + 1 || at == ut_pm_sites[s] + 2;
                        CHECK(hit);                 /* only an immediate's byte changes */
                    }
                memcpy(m2 + (cl[i].addr - LO), &v, 4);
            }
        for (i = 0; i < UT_PM_SITES; i++)
            CHECK((u32)(u16)(m2[ut_pm_sites[i] + 1 - LO] | m2[ut_pm_sites[i] + 2 - LO] << 8) == ms);
    }
    if (!failed)
        printf("ok\n");
    return failed != 0;
}
