/* Host test of the film looks (../film.c): the folder's list (order, names, ids, what is left out), the file's checks,
 * and Studio's settings over a film's block - nothing set changes no byte, Colour Mix after the film's matrix, the tone
 * edits, and each colour's saturation, hue and lightness landing on that colour's sector with a Colour Profile's
 * weights. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../colmap.c"
#include "../looks.c"
#include "../film.c"
#include "film_fixture.h"

static int failed;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static u8 file[FILM_FILE_SIZE], b[OMK_ISPB_SIZE], was[OMK_ISPB_SIZE];
static struct film films[FILM_MAX];

static void listing(void)
{
    static const char names[7][FILM_FILE_NAME] = {"TRIX.ISP", "My own film stock.isp", "PORTRA400.ISP", "NOTES.TXT",
                                                  ".ISP", "a@b.isp", "OLDORTHOUXP.ISP"};
    static char many[FILM_MAX + 6][FILM_FILE_NAME];
    signed char x[4];
    int n = film_list(names, 7, films);

    CHECK(n == 5);
    CHECK(!strcmp(films[0].file, "a@b.isp") && !strcmp(films[0].name, "a_b") && !strcmp(films[0].stem, "A_B"));
    CHECK(!strcmp(films[1].name, "My_own_film_") && !strcmp(films[1].stem, "MY_OWN_FILM_") && !films[1].mono);
    CHECK(!strcmp(films[2].name, "Ortho Under") && films[2].mono);
    CHECK(!strcmp(films[3].name, "Portra 400") && !films[3].mono && films[3].id == looks_crc32((const u8 *)"PORTRA400", 9));
    CHECK(!strcmp(films[4].name, "Tri-X 400") && films[4].mono);
    CHECK(film_find(films, n, films[3].id) == 3 && film_find(films, n, 0) == -1 && film_find(films, n, 7) == -1);
    film_id_put(x, films[3].id);
    CHECK(film_id_get(x) == films[3].id);
    for (u32 i = 0; i < KNOWN_FILMS; i++) {       /* every bundled name fits, once, and is a look's name */
        CHECK(strlen(known_films[i].name) <= LOOK_NAME && strlen(known_films[i].stem) <= LOOK_NAME && !strchr(known_films[i].name, '@'));
        for (u32 j = 0; j < i; j++)
            CHECK(strcmp(known_films[i].name, known_films[j].name) && strcmp(known_films[i].stem, known_films[j].stem));
    }
    for (int i = 0; i < FILM_MAX + 6; i++)
        snprintf(many[i], FILM_FILE_NAME, "F%02d.ISP", FILM_MAX + 5 - i);
    CHECK(film_list((const char (*)[FILM_FILE_NAME])many, FILM_MAX + 6, films) == FILM_MAX);
    CHECK(!strcmp(films[0].name, "F06"));
}

static void checks(void)
{
    const char *why;

    film_make(file, 100);
    CHECK(film_block(file, FILM_FILE_SIZE, &why) == file + 80 && !why);
    CHECK(!film_block(file, FILM_FILE_SIZE - 1, &why) && why);
    CHECK(!film_block(file, 10, &why) && why);
    for (u32 i = 0; i < FILM_FILE_SIZE; i += i < 80 ? 1 : 97) {   /* any byte changed is found */
        file[i] ^= 0x10;
        CHECK(!film_block(file, FILM_FILE_SIZE, &why) && why);
        file[i] ^= 0x10;
    }
    file[80 + 2] = 15;                      /* a block without its sectors, its CRCs right */
    film_crc(file);
    CHECK(!film_block(file, FILM_FILE_SIZE, &why) && why);
}

static int s_at(int at) { return (s16)(b[at] | b[at + 1] << 8); }

static void fresh(int chroma)
{
    film_make(file, chroma);
    memcpy(b, file + 80, sizeof(b));
    memcpy(was, b, sizeof(b));
}

static void edits(void)
{
    signed char zero[12] = {0}, v[12] = {0}, cells[FILM_CELLS] = {0}, mix[COL_MIX] = {0};
    s16 m[9];
    look_t l;

    fresh(100);
    col_mix_matrix(mix, m);
    film_matrix(b, m);
    film_tone(b, cells);
    film_sectors(b, zero, zero, zero);
    CHECK(!memcmp(b, was, sizeof(b)));      /* nothing set: the film exactly */

    mix[0] = 3; mix[3] = -5;
    col_mix_matrix(mix, m);
    film_matrix(b, m);                      /* over the identity: Colour Mix itself */
    for (int i = 0; i < 9; i++)
        CHECK(s_at(OMK_ISPB_MATRIX + 2 * i) == m[i]);
    film_matrix(b, m);
    for (int r = 0; r < 3; r++)             /* white stays white */
        CHECK(s_at(8 + 6 * r) + s_at(10 + 6 * r) + s_at(12 + 6 * r) == 128);

    for (int c = 0; c < FILM_CELLS; c++) {  /* the tone never falls and stays in range, each setting on its part */
        if (c < 12)
            continue;
        for (int q = -7; q <= 7; q++) {
            int up = 0, down = 0;
            fresh(100);
            memset(cells, 0, sizeof(cells));
            cells[c] = (signed char)(c == FILM_CONTRAST && (q > 2 || q < -2) ? 0 : q);
            film_tone(b, cells);
            for (int i = 0; i < 256; i++) {
                int d = s_at(OMK_ISPB_TONE + 2 * i) - (s16)(was[OMK_ISPB_TONE + 2 * i] | was[OMK_ISPB_TONE + 2 * i + 1] << 8);
                CHECK(s_at(OMK_ISPB_TONE + 2 * i) >= 0 && s_at(OMK_ISPB_TONE + 2 * i) <= 1023);
                CHECK(!i || s_at(OMK_ISPB_TONE + 2 * i) >= s_at(OMK_ISPB_TONE + 2 * i - 2));
                up |= d > 0;
                down |= d < 0;
            }
            if (c == FILM_CONTRAST)
                CHECK(cells[c] ? up && down : !up && !down);
            else
                CHECK(q > 0 ? up && !down : q < 0 ? down && !up : !up && !down);
        }
    }

    for (int c = 0; c < 12; c++) {          /* a colour's step on its own sector: record r takes colour 2 (r % 6) + r / 6 */
        fresh(100);
        memset(v, 0, sizeof(v));
        v[c] = 5;
        film_sectors(b, zero, zero, v);
        for (int r = 0; r < 12; r++) {
            int near = (int)col_record_colour((u32)r) == c, a = s_at(2088 + 24 * r + 20);
            for (int n = 0; n < 16; n++) {
                int got = a * s_at(2376 + 224 * r + 32 + 2 * n) / 16384, want = 50 + (near ? 255 * n / 16 : 0);
                CHECK(got - want <= 6 && want - got <= 6);
            }
            CHECK(!memcmp(b + 2376 + 224 * r, was + 2376 + 224 * r, 32));   /* its hue window as the film has it */
            CHECK(!s_at(2088 + 24 * r + 18) && !s_at(2088 + 24 * r + 22));
        }
    }
    fresh(0);                               /* no addition of the film's: a Colour Profile's own */
    for (int i = 0; i < 12; i++)
        v[i] = -7;
    film_sectors(b, v, v, zero);
    for (int r = 0; r < 12; r++) {
        CHECK(!s_at(2088 + 24 * r + 20));
        int turn = s_at(2088 + 24 * r + 18) * s_at(2376 + 224 * r + 96 + 30) / 16384;
        CHECK(turn > 6550 && turn < 6570);   /* 7000 x 15 / 16 at the last node */
        turn = s_at(2088 + 24 * r + 22) * s_at(2376 + 224 * r + 160 + 30) / 16384;
        CHECK(turn > -287 && turn < -275);
    }
    fresh(1023);                            /* the limits hold */
    for (int i = 0; i < 12; i++)
        v[i] = 5;
    film_sectors(b, zero, zero, v);
    for (int r = 0; r < 12; r++) {
        CHECK(s_at(2088 + 24 * r + 20) <= 1023);
        for (int n = 0; n < 16; n++)
            CHECK(s_at(2376 + 224 * r + 32 + 2 * n) <= 16383 && s_at(2376 + 224 * r + 32 + 2 * n) >= -16384);
    }
    memset(&l, 0, sizeof(l));
    l.sat[3] = 4; l.contrast = 1; l.highlights = 2; l.midtones = 3; l.shadows = -4;
    film_cells(&l, cells);
    CHECK(cells[3] == 4 && cells[12] == 1 && cells[13] == 2 && cells[14] == 3 && cells[15] == -4);
}

int main(void)
{
    listing();
    checks();
    edits();
    if (!failed)
        puts("ok");
    return failed != 0;
}
