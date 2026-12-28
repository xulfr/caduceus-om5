/* photonote.c on the host: every value a recipe can hold there and back, the longest text, text that is not ours or damaged */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../looks.c"
#include "../recipemix.c"
#include "../editui.c"
#include "../photonote.c"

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
    if (n->slot && !n->film)
        memset(n->cells, 0, sizeof(n->cells));
}

int main(void)
{
    static struct pn_note a, b;
    char t[PN_FIELD + 1], u[PN_FIELD + 1];
    int longest = 0, n;

    for (int i = 0; i < 200000; i++) {
        fill(&a, i < 2 ? i : i == 2 ? 3 : 2);
        memset(t, ' ', sizeof(t));
        n = pn_write(&a, t);
        CHECK(n > 0 && n <= PN_MAX && !t[n] && pn_ours((const u8 *)t));
        for (int k = 0; k < n; k++)
            if (t[k] < 32 || t[k] > 126)
                failed++;
        if (n > longest)
            longest = n;
        t[n] = ' ';                         /* as in the field: spaces, then core's flag */
        memcpy(t + 108, " RAWFX=ok", 9);
        CHECK(pn_read(t, PN_FIELD, &b) && !memcmp(&a, &b, sizeof(a)));
        if (failed) {
            printf("at %d\n", i);
            return 1;
        }
        if (i % 50 == 0) {                  /* one character changed: refused, or by the sum's chance never outside a range */
            memcpy(u, t, sizeof(u));
            u[rand() % n] ^= (char)(1 + rand() % 30);
            if (pn_read(u, PN_FIELD, &b))
                CHECK(pn_write(&b, u) > 0);
        }
    }
    CHECK(longest == PN_MAX);
    fill(&a, 3);
    a.hue[3] = 2;
    n = pn_write(&a, t);
    CHECK(n < 24);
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
