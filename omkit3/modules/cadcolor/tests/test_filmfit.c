/* Host test of a film taken apart (../filmfit.c, the draft's side in ../workspace.c, the block's in ../film.c): what the
 * sliders show, what an edit changes and what it leaves, swaps between films and recipes, and the way back. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../colmap.c"
#include "../looks.c"
#include "../film.c"
#include "../recipemix.c"
#include "../filmfit.c"
#include "../workspace.c"

static int failed;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)
static u32 id(const char *stem) { return looks_crc32((const u8 *)stem, (u32)strlen(stem)); }
static struct recipe film(const char *stem)
{
    struct recipe r;
    memset(&r, 0, sizeof(r));
    film_id_put(r.x + RX_FILM, id(stem));
    return r;
}
static int same(const struct recipe *a, const struct recipe *b) { return !memcmp(a, b, sizeof(*a)); }

static void table(void)
{
    for (u32 k = 0; k < FF_ROWS; k++) {
        struct recipe r = film(ff_rows[k].stem), s;
        u32 from;
        int known = 0;

        for (u32 j = 0; j < KNOWN_FILMS; j++)
            known |= !strcmp(known_films[j].stem, ff_rows[k].stem);
        CHECK(known);
        ff_shown(&r, &s);
        CHECK(!recipe_check(&s) && !rx_check(s.x) && !rc_check(&s.curve));
        CHECK(s.x[RX_PARTS] == ff_rows[k].v.parts && !r.x[RX_PARTS]);
        for (int p = 1; p <= FILM_P_SHIFTS; p <<= 1) {
            CHECK(ff_source(&r, p, &from) == FF_FILM && from == id(ff_rows[k].stem));
            if (ff_rows[k].v.parts & p) {     /* as sliders it still has the film's name on it, the first of two alike */
                int src = ff_source(&s, p, &from);
                CHECK(src == FF_FILM || (src == FF_CAMERA && ff_part_same(&s, 0, p)));
            }
        }
    }
    CHECK(!ff_has(id("PSYSOLAR")) && !ff_has(id("MYLUT")) && !ff_has(0));
    CHECK(ff_has(id("PORTRA400")) == FILM_P_ALL && ff_has(id("TRIX")) == (FILM_P_ALL & ~FILM_P_SHIFTS));
}

static void opening(void)
{
    struct recipe r = film("PORTRA400"), s = r;

    CHECK(ff_open(&s, FILM_P_SAT) == FILM_P_SAT && s.x[RX_PARTS] == FILM_P_SAT && s.x[RX_SAT] > 0);
    CHECK(!ff_open(&s, FILM_P_SAT));        /* once */
    s.x[RX_SAT] = 0;
    s.x[RX_PARTS] = 0;
    CHECK(same(&r, &s));                    /* nothing else was touched */
    r.v[EV_HUE + 3] = 2;                    /* what was set over the film stays over it */
    s = r;
    ff_open(&s, FILM_P_SHIFTS);
    CHECK(s.v[EV_HUE + 3] == ff_held(ff_row_of(id("PORTRA400"))->hue[3] + 2, 7) && s.look.hue[3] == s.v[EV_HUE + 3]);
    r = film("TRIX");                       /* grey is made by either: both */
    CHECK(ff_open(&r, FILM_P_COLOUR) == (FILM_P_COLOUR | FILM_P_SAT) && r.x[RX_SAT] == RX_SAT_MIN);
    r = film("PSYSOLAR");
    CHECK(!ff_open(&r, FILM_P_ALL) && !r.x[RX_PARTS]);
    r = film("GOLD");                       /* a curve over the film's: dark stays as the film has it, light comes down */
    r.curve = (struct rx_curve){3, {0, 0, 128, 128, 255, 200}};
    ff_open(&r, FILM_P_TONE);
    CHECK(r.curve.n == RC_POINTS && r.curve.pt[15] < 205 && r.curve.pt[15] > 180);
}

static void swaps(void)
{
    struct recipe r, a = film("PORTRA400"), b = film("TRIX"), mine, unknown = film("MYLUT");
    u32 from;

    memset(&mine, 0, sizeof(mine));
    mine.v[EV_MIX + 1] = 4;
    mine.v[EV_BLACKS] = 3;
    r = mine;                               /* a film's tone in a recipe without a film: to the byte */
    CHECK(ff_take(&r, &a, FILM_P_TONE) && film_id_get(r.x + RX_FILM) == id("PORTRA400"));
    CHECK(r.x[RX_PARTS] == (FILM_P_ALL & ~FILM_P_TONE) && r.v[EV_MIX + 1] == 4 && !r.v[EV_BLACKS]);
    CHECK(ff_source(&r, FILM_P_TONE, &from) == FF_FILM && ff_source(&r, FILM_P_COLOUR, &from) == FF_OWN &&
          ff_source(&r, FILM_P_SAT, &from) == FF_CAMERA);
    CHECK(ff_take(&r, &b, FILM_P_SAT) && r.x[RX_SAT] == RX_SAT_MIN);      /* another film's: as sliders; grey: the mix with it */
    CHECK(r.v[EV_MIX + 1] == ff_row_of(id("TRIX"))->mix[1] && film_id_get(r.x + RX_FILM) == id("PORTRA400"));
    CHECK(ff_take(&r, &mine, FILM_P_TONE));  /* the last of the film goes: no film */
    CHECK(!film_id_get(r.x + RX_FILM) && !r.x[RX_PARTS] && r.v[EV_BLACKS] == 3);
    r = mine;
    CHECK(ff_take(&r, &unknown, FILM_P_SHIFTS) && film_id_get(r.x + RX_FILM) == id("MYLUT"));
    r = a;
    CHECK(!ff_take(&r, &unknown, FILM_P_SHIFTS) && same(&r, &a));        /* one's own film in another: not possible */
    mine.v[EV_TINTS + 1] = 5;
    CHECK(ff_take(&r, &mine, FF_GRADING) && r.v[EV_TINTS + 1] == 5 && !r.x[RX_PARTS]);
    r = a;                                  /* back to the film's own */
    ff_open(&r, FILM_P_ALL);
    for (int p = 1; p <= FILM_P_SHIFTS; p <<= 1)
        CHECK(ff_take(&r, &a, p));
    CHECK(same(&r, &a));
}

static void draft(void)
{
    struct ws_draft d;
    struct recipe v, s, was;

    memset(&d, 0, sizeof(d));
    d.blend = WS_OFF;
    d.base = film("PORTRA400");
    ws_value(&d, &was);
    ws_shown(&d, &s);
    CHECK(!d.dirty && ws_get(&s, WP_CSAT) == ff_row_of(id("PORTRA400"))->sat);
    ws_edit(&d, WP_CSAT, -2);               /* a step from what was shown */
    ws_value(&d, &v);
    CHECK(ws_get(&v, WP_CSAT) == ws_get(&s, WP_CSAT) - 2 && v.x[RX_PARTS] == FILM_P_SAT && !v.v[EV_MIX] && !v.curve.n);
    ws_reset(&d, WP_CSAT);                  /* the film's value, not 0 */
    ws_value(&d, &v);
    CHECK(ws_get(&v, WP_CSAT) == ws_get(&s, WP_CSAT));
    ws_edit(&d, WP_RGB + 7, 1);
    ws_value(&d, &v);
    CHECK(v.x[RX_PARTS] == (FILM_P_SAT | FILM_P_TONE) && v.curve.n == RC_POINTS && !memcmp(&v.curve, &s.curve, sizeof(v.curve)));
    ws_part_close(&d, FILM_P_ALL);
    ws_value(&d, &v);
    CHECK(same(&v, &was));
    ws_edit(&d, WP_CONTRAST, 1);            /* over the film's tables as they are */
    ws_value(&d, &v);
    CHECK(!v.x[RX_PARTS] && v.look.contrast == 1);
    for (int p = 0; p < WP_COUNT; p++)
        CHECK(ws_part(p) == 0 || (p != WP_PARTS && p != WP_CONTRAST && p != WP_AB && p != WP_TINT));
    memset(&d, 0, sizeof(d));               /* a part into a recipe of sliders, through the draft */
    d.blend = WS_OFF;
    d.base.v[EV_MIX + 1] = 4;
    was = film("GOLD");
    CHECK(ws_part_take(&d, &was, FILM_P_TONE));
    ws_value(&d, &v);
    CHECK(film_id_get(v.x + RX_FILM) == id("GOLD") && v.x[RX_PARTS] == (FILM_P_ALL & ~FILM_P_TONE) && v.v[EV_MIX + 1] == 4);
    char t[16];
    v.x[RX_SAT] = -20;
    CHECK(!strcmp(ws_text(&v, WP_CSAT, t), "-100 %"));
}

static void blocks(void)
{
    static u8 f[OMK_ISPB_SIZE], c[OMK_ISPB_SIZE], b[OMK_ISPB_SIZE];
    u32 n = 0;

    memset(f, 0xf1, sizeof(f));
    memset(c, 0x22, sizeof(c));
    f[OMK_ISPB_PRESENT] = ISP_PARTS & 255;
    f[OMK_ISPB_PRESENT + 1] = ISP_PARTS >> 8;
    memcpy(b, f, sizeof(b));
    film_drop(b, 0);
    CHECK(!memcmp(b, f, sizeof(b)));
    film_drop(b, FILM_P_TONE | FILM_P_SAT);
    CHECK(omk_ispb_u16(b, OMK_ISPB_PRESENT) == (OMK_ISPB_P_MATRIX | OMK_ISPB_P_SECTORS) && b[OMK_ISPB_MATRIX] == 0xf1 && !b[OMK_ISPB_TONE]);
    memcpy(b, c, sizeof(b));
    film_keep(b, f, FILM_P_ALL);
    CHECK(!memcmp(b, c, sizeof(b)));
    film_keep(b, f, 0);                     /* every byte of the five parts: the head alone is left */
    for (u32 i = OMK_ISPB_MATRIX; i < OMK_ISPB_SIZE; i++)
        n += b[i] != 0xf1;
    CHECK(n <= 2);
}

int main(void)
{
    table();
    opening();
    swaps();
    draft();
    blocks();
    if (failed)
        return 1;
    puts("ok");
    return 0;
}
