/* Host test of CADCOLOR's LOOKS.BIN reader (../looks.c), built by omkit/build.py --test. The file is the legacy writer's
 * (card/mklooks.py on tools/dev/films-test.json, looks_fixture.h): every look's fields, the cells of each profile, and
 * every way the legacy camera code refused a file. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../looks.c"
#include "looks_fixture.h"

static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);             \
            failed++;                                                           \
        }                                                                       \
    } while (0)

static u8 f[LOOK_FILE_MAX + 80];

static void put32(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

/* the fixture with byte `at` set to v and the CRC made right again: refused by the range checks alone */
static int with(u32 at, u8 v)
{
    look_t l[LOOK_MAX];

    memcpy(f, looks_fixture, sizeof(looks_fixture));
    f[at] = v;
    put32(f + 8, looks_crc32(f + 12, sizeof(looks_fixture) - 12));
    return looks_parse(f, sizeof(looks_fixture), l);
}

int main(void)
{
    look_t l[LOOK_MAX];
    u16 cells[LOOK_CELLS];
    s16 v[LOOK_CELLS];
    u32 i;

    CHECK(looks_crc32((const u8 *)"123456789", 9) == 0xcbf43926u);     /* the CRC-32 check value */
    CHECK(looks_parse(looks_fixture, sizeof(looks_fixture), l) == 4);
    CHECK(!strcmp(l[0].name, "Portra 400") && !strcmp(l[1].name, "Velvia 50") && !strcmp(l[2].name, "CineStill 8T") &&
          !strcmp(l[3].name, "Gold 200"));
    /* Portra 400: every field, as films-test.json gives it */
    CHECK(l[0].hue[0] == 1 && l[0].hue[11] == -6 && l[0].light[10] == 7 && l[0].light[11] == -7);
    CHECK(l[0].sat[4] == 5 && l[0].sat[9] == -5 && l[0].sat[11] == 1);
    CHECK(l[0].wb_on == 1 && l[0].wb_ab == 3 && l[0].wb_gm == -2);
    CHECK(l[0].contrast == -1 && l[0].sharpness == 1 && l[0].shading == 2);
    CHECK(l[0].shadows == 3 && l[0].midtones == -2 && l[0].highlights == -4);
    CHECK(l[1].wb_on == 0 && l[1].contrast == 2 && l[1].hue[3] == 0 && l[2].hue[7] == -2 && l[2].wb_ab == -4);
    /* the cells: Color Profile 2 (k = 1) */
    look_cells(&l[0], 1, cells, v);
    CHECK(cells[0] == 940 && v[0] == 1 && cells[11] == 951 && v[11] == 1 && cells[4] == 944 && v[4] == 5);
    CHECK(cells[12] == 909 && v[12] == -1 && cells[13] == 905 && v[13] == 1);
    CHECK(cells[14] == 979 && v[14] == -4 && cells[15] == 980 && v[15] == -2 && cells[16] == 981 && v[16] == 3);
    look_cells(&l[1], 2, cells, v);
    CHECK(cells[0] == 952 && cells[11] == 963 && cells[12] == 910 && cells[13] == 906 && cells[16] == 984);
    for (i = 0; i < LOOK_CELLS; i++)        /* no Shading (912..914 has no stock setting on a Color Profile) */
        CHECK(cells[i] < 912 || cells[i] > 914);

    /* refusals: the whole file */
    CHECK(looks_parse(looks_fixture, sizeof(looks_fixture) - 1, l) == -1);      /* length */
    CHECK(looks_parse(0, 0, l) == -1);
    memcpy(f, looks_fixture, sizeof(looks_fixture));
    f[100] ^= 1;
    CHECK(looks_parse(f, sizeof(looks_fixture), l) == -1);                      /* CRC */
    CHECK(with(0, 'X') == -1 && with(12, 2) == -1 && with(14, 0) == -1 && with(14, 5) == -1);   /* magic, version, count */
    CHECK(with(4, 0x61) == -1);                                                 /* the length field */
    /* every range, in look 2 (record at 32 + 80) */
    CHECK(with(112 + 0, 8) == -1 && with(112 + 0, 7) == 4 && with(112 + 12, (u8)-8) == -1);   /* hue, lightness */
    CHECK(with(112 + 24, 6) == -1 && with(112 + 24, (u8)-5) == 4);              /* saturation */
    CHECK(with(112 + 36, 2) == -1 && with(112 + 37, 8) == -1);                  /* WB */
    CHECK(with(112 + 41, 3) == -1 && with(112 + 42, (u8)-3) == -1 && with(112 + 43, 6) == -1);
    CHECK(with(112 + 44, 8) == -1 && with(112 + 46, (u8)-8) == -1 && with(112 + 46, 7) == 4);
    CHECK(with(112 + 39, 99) == 4 && with(112 + 63, 99) == 4);                  /* bytes not range-checked */
    {   /* R5-3: bytes 39 and 40 as each look's WB mode + 1 and Kelvin step */
        signed char wb[LOOK_MAX][2];
        CHECK(with(112 + 39, 6) == 4);
        f[112 + 40] = (u8)-15;
        looks_wb(f, 4, wb);
        CHECK(wb[0][0] == 0 && wb[0][1] == 0 && wb[1][0] == 6 && wb[1][1] == -15);
    }
    /* names */
    CHECK(with(112 + 64, 0) == -1 && with(112 + 64, '@') == -1 && with(112 + 65, 7) == -1 && with(112 + 65, 200) == -1);
    CHECK(with(112 + 64 + 11, 'x') == -1);                                       /* a character after the end */
    CHECK(with(112 + 64 + 13, 'x') == 4);                                        /* bytes 12..15 are not read */
    if (failed)
        fprintf(stderr, "%d checks failed\n", failed);
    else
        printf("ok\n");
    return failed != 0;
}
