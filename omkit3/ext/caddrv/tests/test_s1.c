/* pmk_s1_leaves (pmkey.h): which "s1_api" calls end a visit. The keys are a camera log's: 16 nothing pressed, 14 the
 * shutter half-pressed, 06 another key's bit */
#include <stdio.h>
#include "pmkey.h"

int main(void)
{
    int bad = 0;

    bad |= pmk_s1_leaves(1, 0, 0x16) << 0;      /* the screen up, nothing pressed: the camera's own call */
    bad |= pmk_s1_leaves(1, 0, 0x06) << 1;
    bad |= !pmk_s1_leaves(1, 0, 0x14) << 2;     /* a half-press */
    bad |= !pmk_s1_leaves(1, 1, 0x14) << 3;
    bad |= !pmk_s1_leaves(0, 0, 0x16) << 4;     /* the screen gone: over, whoever called */
    bad |= !pmk_s1_leaves(1, -1, 0) << 5;       /* not readable: as a half-press */
    if (bad)
        printf("wrong: %x\n", bad);
    else
        puts("ok");
    return bad != 0;
}
