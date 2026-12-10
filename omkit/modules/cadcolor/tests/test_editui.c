/* Host test of CADCOLOR's settings ranges (../editui.c, edit_check), built by omkit/build.py --test. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../editui.c"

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
    signed char v[EV_COUNT], low[EV_COUNT], high[EV_COUNT];
    int i;

    memset(v, 0, sizeof(v));
    for (i = 0; i < EV_COUNT; i++) {
        low[i] = -100;
        high[i] = 100;
    }
    CHECK(edit_check(v) == 0);
    CHECK(edit_check(low) == 1);
    CHECK(edit_check(high) == 1);
    v[EV_TINTS] = 11;                       /* a tint's colour 0..11, strength 0..10 */
    v[EV_TINTS + 1] = 10;
    v[EV_BALANCE] = -5;
    v[EV_SHARP] = -5;
    CHECK(edit_check(v) == 0);
    v[EV_TINTS + 1] = 11;
    CHECK(edit_check(v) == EV_TINTS + 2);
    v[EV_TINTS + 1] = 0;
    v[EV_SHARP] = 3;                        /* Sharpness -5..2 */
    CHECK(edit_check(v) == EV_SHARP + 1);
    v[EV_SHARP] = 0;
    v[EV_TINTS] = -1;
    CHECK(edit_check(v) == EV_TINTS + 1);
    if (failed)
        fprintf(stderr, "%d checks failed\n", failed);
    else
        printf("ok\n");
    return failed != 0;
}
