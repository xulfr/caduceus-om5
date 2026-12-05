/* Host test of CADCOLOR's shelf frame (../shelfui.c over Codex's portable panel and display list builder), built by
 * omkit/build.py --test: frames for 1, 2, 3 and 10 looks, every cursor, the stress names of 12 characters, applied or not,
 * a failed apply; each a CANI drawing core takes (API 28 limits: 320 records, 64 KiB; every record as core's check).
 * Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../shelf_state.c"
#include "../shelf_panel.c"
#include "../shelf_list.c"
#include "../shelfui.c"
#include "../fullscreen.c"

#include "cani_check.h"

static u8 buf[SHELF_FRAME_MAX];
static char names[10][SHELF_NAME + 1];

static void frames(int count, int stress)
{
    static const char *film[10] = {"Portra 400", "Velvia 50", "Gold 200", "Ektar 100", "Kodachrome64", "CineStill800",
                                   "Provia 100F", "Pro 400H", "Superia 400", "Portra 160"};
    struct shelf s;
    int i, applied, fail;
    u32 n;
    const char *why;

    memset(names, 0, sizeof(names));
    for (i = 0; i < count; i++)
        strncpy(names[i], stress ? "WWWWWWWWWWWW" : film[i], SHELF_NAME);
    for (applied = -1; applied < count; applied += count > 2 ? count / 2 + 1 : 1)
        for (fail = 0; fail < 2; fail++) {
            memset(&s, 0, sizeof(s));
            CHECK(shelf_open(&s, 1, count, applied));
            for (i = 0; i < count; i++) {
                s.cursor = i;
                s.apply_failed = fail;
                n = shelfui_frame(buf, sizeof(buf), &s, names, applied >= 0 ? names[applied] : "None");
                why = n ? cani(buf, n) : "no frame";
                if (why)
                    fprintf(stderr, "%d looks, cursor %d, applied %d: %s\n", count, i, applied, why);
                CHECK(!why);
                if (n && rd16(buf + 8) > max_records)
                    max_records = rd16(buf + 8);
                if (n > max_bytes)
                    max_bytes = n;
                n = n ? full_frame(buf, n, sizeof(buf)) : 0;
                CHECK(n && !cani(buf, n));          /* on the whole screen */
            }
        }
}

int main(void)
{
    struct shelf closed;

    frames(1, 0);
    frames(2, 0);
    frames(3, 0);
    frames(10, 0);
    frames(10, 1);
    memset(&closed, 0, sizeof(closed));
    CHECK(shelfui_frame(buf, sizeof(buf), &closed, names, "") == 0);   /* no visit: no frame */
    CHECK(max_records <= 320 && max_bytes <= SHELF_FRAME_MAX);
    if (failed)
        return 1;
    printf("ok\n");
    return 0;
}
