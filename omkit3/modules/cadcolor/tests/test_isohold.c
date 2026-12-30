/* A recipe's own ISO (isohold.h): the photographer's own comes back, whatever happens between */
#include <stdio.h>
#include <string.h>
#include "../isohold.c"

static struct iso_hold h;
static int iso, writes, cards;               /* the camera's ISO, the writes to it and to the card */
static u32 mode;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void see(const char *name, int want)
{
    u32 key = ih_key(1, name, 12, want);
    int v = -1;
    enum ih_act a = ih_see(&h, mode, iso, want, key, &v);

    if (a == IH_NONE)
        return;
    cards += a == IH_TAKE;
    ih_done(&h, mode, a, iso, want, key);
    iso = v;
    writes++;
}

int main(void)
{
    u8 f[IH_BYTES] = {0}, g[IH_BYTES];

    CHECK(!ih_read(f, 0, &h) && h.last == -1);
    iso = 0;                                /* Auto */
    see("Plain", 0);
    CHECK(!writes);
    see("Tri-X", 1792);
    see("Tri-X", 1792);
    CHECK(iso == 1792 && writes == 1 && cards == 1);
    see("Velvia", 1280);                    /* from one to the next: the photographer's own is still Auto */
    CHECK(iso == 1280 && writes == 2 && cards == 1);
    see("Plain", 0);
    see("Plain", 0);
    CHECK(iso == 0 && writes == 3);
    iso = 2048;                             /* dialled without a recipe's: theirs from here */
    see("Plain", 0);
    see("Tri-X", 1792);
    iso = 2560;                             /* dialled over the recipe's: stands ... */
    see("Tri-X", 1792);
    CHECK(iso == 2560);
    see("Tri-X 2", 1792);                   /* ... until another recipe, also one with the same ISO */
    CHECK(iso == 1792);
    see("Plain", 0);
    CHECK(iso == 2048);

    /* C1..C4: the camera puts each one's own ISO on, and its own back outside */
    see("Tri-X", 1792);
    mode = 1; iso = 3072;                   /* C1's own */
    see("Night", 2816);
    CHECK(iso == 2816 && h.m[0].held && h.m[0].user == 2048 && h.m[1].user == 3072);
    mode = 2; iso = 0;
    see("", 0);
    CHECK(iso == 0);
    mode = 0; iso = 1792;                   /* back outside, the camera's own recall */
    writes = 0;
    see("Tri-X", 1792);
    CHECK(!writes);
    mode = 1; iso = 2816;                   /* the camera kept the change in C1 */
    see("Night", 2816);
    CHECK(!writes && h.m[1].user == 3072);
    see("", 0);
    CHECK(iso == 3072);
    see("Night", 2816);
    mode = 0; iso = 1792; see("Tri-X", 1792);
    mode = 1; iso = 1536;                   /* C1 saved anew with another ISO: that is the photographer's now */
    see("Night", 2816);
    CHECK(iso == 2816 && h.m[1].user == 1536);
    mode = 0; iso = 1792; see("Tri-X", 1792);

    /* over a power-off */
    ih_write(&h, f);
    memset(&h, 0x55, sizeof(h));
    CHECK(ih_read(f, sizeof(f), &h) && h.last == -1);
    ih_write(&h, g);
    CHECK(!memcmp(f, g, sizeof(f)));
    writes = 0;
    see("Tri-X", 1792);
    CHECK(!writes);
    see("Plain", 0);
    CHECK(iso == 2048 && writes == 1);
    CHECK(ih_read(f, sizeof(f), &h));       /* off again between the camera's ISO and the file: written once more, the same */
    see("Plain", 0);
    CHECK(iso == 2048);
    f[0] = 'X';
    CHECK(!ih_read(f, sizeof(f), &h) && !h.m[0].held);
    puts("ok");
    return 0;
}
