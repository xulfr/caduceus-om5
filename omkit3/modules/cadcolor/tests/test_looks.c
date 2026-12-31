/* Host test of ../looks.c: the CRC and the camera settings of each Color Profile a recipe's values go to. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../looks.c"

static int failed;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);             \
            failed++;                                                           \
        }                                                                       \
    } while (0)

int main(void)
{
    static look_t l;
    u16 cells[LOOK_CELLS];
    s16 v[LOOK_CELLS];
    u32 i;

    CHECK(looks_crc32((const u8 *)"123456789", 9) == 0xcbf43926u);     /* the CRC-32 check value */
    l.sat[0] = 1, l.sat[4] = 5, l.sat[11] = -5;
    l.contrast = -1, l.sharpness = 1, l.highlights = -4, l.midtones = -2, l.shadows = 3;
    look_cells(&l, 1, cells, v);            /* Color Profile 2 */
    CHECK(cells[0] == 940 && v[0] == 1 && cells[11] == 951 && v[11] == -5 && cells[4] == 944 && v[4] == 5);
    CHECK(cells[12] == 909 && v[12] == -1 && cells[13] == 905 && v[13] == 1);
    CHECK(cells[14] == 979 && v[14] == -4 && cells[15] == 980 && v[15] == -2 && cells[16] == 981 && v[16] == 3);
    look_cells(&l, 2, cells, v);
    CHECK(cells[0] == 952 && cells[11] == 963 && cells[12] == 910 && cells[13] == 906 && cells[16] == 984);
    for (i = 0; i < LOOK_CELLS; i++)        /* no Shading (912..914 has no stock setting on a Color Profile) */
        CHECK(cells[i] < 912 || cells[i] > 914);
    if (!failed)
        printf("ok\n");
    return failed != 0;
}
