/* Host test of CADWB's records (../wbrec.c), built by omkit/build.py --test: the INI text, the shifts' places, the
 * settings a record writes. Prints "ok" */
#include <stdio.h>

#include "../wbrec.c"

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
    wb_rec r = {0}, z = {0};
    u16 c[4];
    s16 v[4];

    CHECK(wb_place(0) == 0 && wb_place(18) == 1 && wb_place(9) == 12 && wb_place(2) == -1 && wb_place(19) == -1);
    CHECK(wb_parse("9,5400,-3,2", &r) == 0 && r.valid && r.mode == 9 && r.kelvin == 5400 && r.ab == -3 && r.gm == 2);
    CHECK(wb_cells(&r, c, v) == 4);
    CHECK(c[0] == 1578 && v[0] == 9 && c[1] == 1632 && v[1] == 5400 && c[2] == 1592 && v[2] == -3 && c[3] == 1605 &&
          v[3] == 2);
    CHECK(wb_parse(" 0, 2000 , 7,-7", &r) == 0 && wb_cells(&r, c, v) == 4 && c[2] == 1580 && c[3] == 1593 && v[3] == -7);
    CHECK(wb_parse("6,14000,0,0", &r) == 0 && wb_cells(&r, c, v) == 4 && c[2] == 1584);   /* the table: 6 -> 1584 */
    CHECK(wb_parse("8,3000,0,0", &r) == 0 && wb_cells(&r, c, v) == 4 && c[2] == 1587);    /* 8 -> 1587 */
    CHECK(wb_kelvin_step(5300) == 5200 || wb_kelvin_step(5300) == 5400);
    CHECK(wb_kelvin_step(5310) == 5400 && wb_kelvin_step(2049) == 2050 && wb_kelvin_step(13600) == 14000);
    CHECK(wb_parse("0,7200,0,0", &r) == 0 && (r.kelvin == 7000 || r.kelvin == 7400) && wb_parse("0,7250,0,0", &r) == 0 &&
          r.kelvin == 7400);
    CHECK(wb_parse("2,5400,0,0", &z) == -1 && !z.valid);                    /* not a WB mode */
    CHECK(wb_parse("0,1900,0,0", &z) == -1 && wb_parse("0,14100,0,0", &z) == -1);
    CHECK(wb_parse("0,5400,8,0", &z) == -1 && wb_parse("0,5400,0,-8", &z) == -1);
    CHECK(wb_parse("0,5400,0", &z) == -1 && wb_parse("0,5400,0,0,1", &z) == -1 && wb_parse("", &z) == -1);
    CHECK(wb_parse("a,5400,0,0", &z) == -1 && wb_parse("0;5400,0,0", &z) == -1 && wb_parse(0, &z) == -1);
    CHECK(!z.valid && wb_cells(&z, c, v) == 0);
    if (failed)
        fprintf(stderr, "%d checks failed\n", failed);
    else
        puts("ok");
    return failed != 0;
}
