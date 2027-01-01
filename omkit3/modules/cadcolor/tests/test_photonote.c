/* photonote.c on the host: every value a recipe can hold there and back, the longest text, text that is not ours or damaged */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../looks.c"
#include "../recipemix.c"
#include "../editui.c"
#include "../colmap.c"
#include "../film.c"
#include "../photonote.c"

#include "note_lines.h"

#define OLD_NOTE "Caduceus Portra 400: nLMWrMV)T$D+l]4YsT/g2MRwZVzx0xqH>O)n(yf"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("%d: %s\n", __LINE__, #c); failed++; } } while (0)

static int pick(int lo, int hi, int how)      /* 0 the least, 1 the most, 2 any, 3 nothing */
{
    return how == 0 ? lo : how == 1 ? hi : how == 2 ? lo + rand() % (hi - lo + 1) : 0;
}

static void fill(struct pn_note *n, int how)
{
    signed char *f = (signed char *)n;

    memset(n, 0, sizeof(*n));
    for (u32 i = 0; i < PN_PARTS; i++) {
        int h = how == 2 && rand() % 3 == 0 ? 3 : how;
        for (u32 k = 0; k < pn_part[i].n; k++)
            f[pn_part[i].at + k * pn_part[i].step] = (signed char)pick(pn_part[i].lo, pn_part[i].hi, h);
    }
    n->slot = (u8)(how == 2 ? rand() % 4 : 3);
    n->whole = PN_ALL;
    n->cut = 0;                             /* the writer's own */
    if (how < 2)
        n->sat = n->parts = 0;              /* with them there is no room for all of it (cut) */
    n->film = how == 3 || (how == 2 && rand() % 2) ? 0 : 0xfffffff0u + (u32)how;
    if (how != 3 && (how != 2 || rand() % 2)) {
        n->curve.n = (u8)(how == 2 ? 2 + rand() % 7 : 8);
        for (int i = 0; i < n->curve.n; i++) {
            n->curve.pt[2 * i] = (u8)(i * 32 + (how == 2 ? rand() % 32 : 31));
            n->curve.pt[2 * i + 1] = (u8)(how == 2 ? rand() : 255);
        }
    }
    for (int i = 0, m = how == 2 ? rand() % 13 : how == 3 ? 0 : 12; i < m; i++)
        n->name[i] = (char)(how == 2 ? 33 + rand() % 94 : 'W');
}

/* What a reader from before D240 gives: the note without the rest */
static void tables_only(struct pn_note *n)
{
    for (u32 i = PN_TABLE_PARTS; i < PN_PARTS; i++)
        for (u32 k = 0; k < pn_part[i].n; k++)
            ((signed char *)n)[pn_part[i].at + k * pn_part[i].step] = 0;
    n->whole = PN_TABLES;
}
/* Saturation and a film's parts act on the tables but stand in the rest: they stay when that is cut, or there is no note */
static void cut(const struct pn_note *b, struct pn_note *a)
{
    signed char sat = a->sat, parts = a->parts;

    tables_only(a);
    a->sat = sat;
    a->parts = parts;
    if (parts == FILM_P_ALL && !b->film) {
        a->film = 0;
        a->parts = 0;
    }
}
static void no_cells(struct pn_note *n)
{
    if (n->slot && !n->film)
        memset(n->cells, 0, sizeof(n->cells));
}

/* A photo from before D240 (made with that writer): read as it was, and Studio from then reads today's (the bits up to
 * the rest are the same) */
static void old_note(void)
{
    struct pn_note a, b;
    char t[PN_MAX + 1];
    const char *old = OLD_NOTE;

    CHECK(pn_read(old, (u32)strlen(old), &a));
    CHECK(!strcmp(a.name, "Portra 400") && a.slot == 1 && a.whole == PN_TABLES);
    CHECK(a.hue[3] == 2 && a.light[11] == -3 && a.tints[1] == 4 && a.blacks == 1 && a.ab == 2 && a.gm == -1 && a.rgb[7] == -10);
    CHECK(pn_write(&a, t) && !strcmp(t, old));      /* without the rest: the same text to the character */
    b = a;
    b.whole = PN_ALL;
    b.sharp = -1;
    b.optics[0] = 3;
    b.cells[0] = 2;
    CHECK(pn_write(&b, t) > (int)strlen(old) && pn_read(t, (u32)strlen(t), &a) && !memcmp(&a, &b, sizeof(a)));
}

/* The lines LookLab's own reader and writer are tested against too (tests/bank_test.cjs) */
static void lines(void)
{
    struct pn_note a;
    char t[PN_MAX + 1];

    for (u32 i = 0; i < sizeof(note_lines) / sizeof(note_lines[0]); i++) {
        CHECK(pn_read(note_lines[i], (u32)strlen(note_lines[i]), &a) && a.whole == PN_ALL);
        CHECK(pn_write(&a, t) && !strcmp(t, note_lines[i]));
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) {                         /* lines for note_lines.h: any notes that fit */
        static struct pn_note m, c;
        char s[PN_MAX + 1];
        srand(240);
        for (int i = 0; i < atoi(argv[1]);) {
            fill(&m, 2);
            m.slot = 1;
            if (pn_write(&m, s) && pn_read(s, (u32)strlen(s), &c) && c.whole == PN_ALL && ++i)
                puts(s);
        }
        return 0;
    }
    static struct pn_note a, b;
    char t[PN_FIELD + 1], u[PN_FIELD + 1];
    int longest = 0, n, all = 0, short_of = 0, none = 0;

    for (int i = 0; i < 200000; i++) {
        fill(&a, i < 2 ? i : i == 2 ? 3 : 2);
        memset(t, ' ', sizeof(t));
        n = pn_write(&a, t);
        if (!n && (a.sat || a.parts)) {
            none++;
            continue;
        }
        CHECK(n > 0 && n <= PN_MAX && !t[n] && pn_ours((const u8 *)t));
        for (int k = 0; k < n; k++)
            if (t[k] < 32 || t[k] > 126)
                failed++;
        if (n > longest)
            longest = n;
        t[n] = ' ';                         /* as in the field: spaces, then core's flag */
        memcpy(t + 108, " RAWFX=ok", 9);
        CHECK(pn_read(t, PN_MAX, &b));
        if (b.whole == PN_TABLES)
            cut(&b, &a);
        if (b.whole != PN_ALL)
            no_cells(&a);
        a.whole = b.whole;
        all += b.whole == PN_ALL;
        short_of += b.whole != PN_ALL;
        CHECK(!memcmp(&a, &b, sizeof(a)));
        {
            struct recipe r;
            pn_recipe(&b, &r);
            CHECK(!recipe_check(&r));
        }
        if (failed) {
            printf("at %d\n", i);
            return 1;
        }
        if (i % 50 == 0) {                  /* one character changed: refused, or by the sum's chance never outside a range */
            memcpy(u, t, sizeof(u));
            u[rand() % n] ^= (char)(1 + rand() % 30);
            if (pn_read(u, PN_MAX, &b))
                CHECK(pn_write(&b, u) > 0);
        }
    }
    CHECK(longest == PN_MAX && all && short_of && none < 2000);
    old_note();
    lines();
    fill(&a, 3);
    a.hue[3] = 2;
    n = pn_write(&a, t);
    CHECK(n < 26);
    /* a name with the text's own marks in it */
    strcpy(a.name, "a: b: c");
    n = pn_write(&a, t);
    CHECK(pn_read(t, (u32)n, &b) && !strcmp(b.name, "a: b: c"));
    /* not ours */
    memset(u, ' ', PN_FIELD);
    CHECK(!pn_read(u, PN_FIELD, &b) && !pn_ours((const u8 *)u));
    CHECK(!pn_read("", 0, &b) && !pn_read("Caduceus", 8, &b) && !pn_read("Caduceus: ", 10, &b) && !pn_read("Caduceus :", 10, &b));
    CHECK(!pn_read("Caduceusx y: 00000", 18, &b) && !pn_read("FILMLOOK X.ISP CRC 1: 000000", 28, &b));
    CHECK(!pn_read("Caduceus My Name Is Too Long: 0123456789", 40, &b));
    for (int k = 0; k < n; k++)
        CHECK(!pn_read(t, (u32)k, &b) && !b.hue[3]);
    /* a value the tables never have: no text */
    a.mix[1] = 8;
    CHECK(!pn_write(&a, t) && !t[0]);
    if (failed)
        return 1;
    puts("ok");
    return 0;
}
