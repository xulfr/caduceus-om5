/* Host test of CADCOLOR's profile editor (../editui.c over Codex's editor.c and display list builder), built by
 * omkit/build.py --test: the keys on every page (ranges, wrap, reset, lanes, OK / MENU), and frames for every page and
 * lane with neutral, lowest and highest values; each a CANI drawing core takes (API 28 limits). Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../shelf_state.c"
#include "../shelf_panel.c"
#include "../shelf_list.c"
#include "../shelfui.c"
#include "../shelf_editor.c"
#include "../editui.c"
#include "../fullscreen.c"

#include "cani_check.h"

static u8 buf[SHELF_FRAME_MAX];

static void frames(const signed char *v, const signed char *tone)
{
    struct edit e;
    const char *why;
    int page, lane;
    u32 n;

    edit_open(&e, v, tone);
    for (page = 0; page < EP_COUNT; page++) {
        for (lane = 0; lane < 12; lane++) {
            n = edit_frame(buf, sizeof(buf), &e);
            why = n ? cani(buf, n) : "no frame";
            if (why)
                fprintf(stderr, "page %d lane %d: %s\n", e.page, e.lane, why);
            CHECK(!why);
            if (n && rd16(buf + 8) > max_records)
                max_records = rd16(buf + 8);
            if (n > max_bytes)
                max_bytes = n;
            n = n ? full_frame(buf, n, sizeof(buf)) : 0;     /* the same page on the whole screen */
            why = n ? cani(buf, n) : "no full frame";
            if (why)
                fprintf(stderr, "page %d lane %d full: %s\n", e.page, e.lane, why);
            CHECK(!why && rd16(buf + 4) == 720 && rd16(buf + 6) == 480);
            if (edit_key(&e, EK_RIGHT, 0) == ER_NONE)
                break;
        }
        CHECK(edit_key(&e, EK_DOWN, 0) == ER_REDRAW);
    }
    CHECK(e.page == EP_HUE);
}

int main(void)
{
    static const signed char tone0[3], toneA[3] = {-2, 2, -2}, toneB[3] = {2, -2, 2};
    signed char v[EV_COUNT], low[EV_COUNT], high[EV_COUNT];
    struct edit e;
    int i;

    memset(v, 0, sizeof(v));
    for (i = 0; i < EV_COUNT; i++) {
        low[i] = -100;
        high[i] = 100;
    }
    CHECK(edit_check(v) == 0);
    CHECK(edit_check(low) == 1);
    edit_open(&e, low, tone0);              /* clamped into range */
    CHECK(edit_check(e.v) == 0 && e.v[EV_HUE] == -7 && e.v[EV_TINTS] == 0 && e.v[EV_BALANCE] == -5 && e.v[EV_SHARP] == -5);
    memcpy(low, e.v, sizeof(low));
    edit_open(&e, high, tone0);
    CHECK(edit_check(e.v) == 0 && e.v[EV_TINTS] == 11 && e.v[EV_TINTS + 1] == 10 && e.v[EV_BALANCE] == 5);
    memcpy(high, e.v, sizeof(high));

    /* keys */
    edit_open(&e, v, tone0);
    CHECK(edit_key(&e, EK_LEFT, 0) == ER_REDRAW && e.lane == 11);
    CHECK(edit_key(&e, EK_FRONT, 3) == ER_REDRAW && e.v[EV_HUE + 11] == 3);
    CHECK(edit_key(&e, EK_REAR, 20) == ER_REDRAW && e.v[EV_HUE + 11] == 7);
    CHECK(edit_key(&e, EK_REAR, 1) == ER_NONE);
    CHECK(edit_key(&e, EK_INFO, 0) == ER_REDRAW && e.v[EV_HUE + 11] == 0);
    CHECK(edit_key(&e, EK_DOWN, 0) == ER_REDRAW && e.page == EP_LIGHT && e.lane == 0);
    CHECK(edit_key(&e, EK_FRONT, -2) == ER_REDRAW && e.v[EV_LIGHT] == -2);
    edit_key(&e, EK_DOWN, 0);               /* mix: front hue, rear strength */
    edit_key(&e, EK_RIGHT, 0);
    edit_key(&e, EK_FRONT, 1);
    edit_key(&e, EK_REAR, -1);
    CHECK(e.v[EV_MIX + 2] == 1 && e.v[EV_MIX + 3] == -1);
    edit_key(&e, EK_DOWN, 0);               /* shadows: the colour wraps, the strength stops at 0 and 10 */
    CHECK(edit_key(&e, EK_LEFT, 0) == ER_REDRAW && e.v[EV_TINTS] == 11);
    CHECK(edit_key(&e, EK_FRONT, 2) == ER_REDRAW && e.v[EV_TINTS] == 1);
    CHECK(edit_key(&e, EK_REAR, -1) == ER_NONE && e.v[EV_TINTS + 1] == 0);
    edit_key(&e, EK_REAR, 15);
    CHECK(e.v[EV_TINTS + 1] == 10);
    CHECK(edit_key(&e, EK_INFO, 0) == ER_REDRAW && e.v[EV_TINTS + 1] == 0 && e.v[EV_TINTS] == 1);
    CHECK(edit_key(&e, EK_DOWN, 0) == ER_REDRAW && e.page == EP_MIDTONES);   /* midtones: the same, its own pair */
    CHECK(edit_key(&e, EK_LEFT, 0) == ER_REDRAW && e.v[EV_TINTS + 2] == 11 && e.v[EV_TINTS] == 1);
    edit_key(&e, EK_FRONT, 3);
    edit_key(&e, EK_REAR, 4);
    CHECK(e.v[EV_TINTS + 2] == 2 && e.v[EV_TINTS + 3] == 4 && e.v[EV_TINTS + 1] == 0);
    CHECK(edit_frame(buf, sizeof(buf), &e) > 0);
    CHECK(edit_key(&e, EK_INFO, 0) == ER_REDRAW && e.v[EV_TINTS + 3] == 0 && e.v[EV_TINTS + 2] == 2);
    edit_key(&e, EK_REAR, 4);
    edit_key(&e, EK_DOWN, 0);               /* highlights */
    edit_key(&e, EK_FRONT, 5);
    CHECK(e.v[EV_TINTS + 4] == 5 && e.v[EV_TINTS + 2] == 2 && e.v[EV_TINTS + 3] == 4);
    CHECK(e.v[EV_TINTS] == 1 && !e.v[EV_TINTS + 1]);   /* all three tints held together */
    edit_key(&e, EK_DOWN, 0);               /* balance */
    CHECK(edit_key(&e, EK_RIGHT, 0) == ER_NONE);
    edit_key(&e, EK_REAR, -9);
    CHECK(e.v[EV_BALANCE] == -5);
    edit_key(&e, EK_DOWN, 0);               /* blacks, whites */
    edit_key(&e, EK_FRONT, -1);
    edit_key(&e, EK_REAR, 2);
    CHECK(e.v[EV_BLACKS] == -1 && e.v[EV_WHITES] == 2);
    CHECK(edit_key(&e, EK_DOWN, 0) == ER_REDRAW && e.page == EP_SHARP);  /* sharpness -5..2 */
    edit_key(&e, EK_REAR, -9);
    CHECK(e.v[EV_SHARP] == -5);
    edit_key(&e, EK_FRONT, 9);
    CHECK(e.v[EV_SHARP] == 2);
    CHECK(edit_key(&e, EK_INFO, 0) == ER_REDRAW && e.v[EV_SHARP] == 0);
    CHECK(edit_key(&e, EK_DOWN, 0) == ER_REDRAW && e.page == EP_HUE);
    CHECK(edit_key(&e, EK_UP, 0) == ER_REDRAW && e.page == EP_SHARP);
    CHECK(edit_check(e.v) == 0);
    CHECK(edit_key(&e, EK_OK, 0) == ER_SAVE && !e.open);
    CHECK(edit_key(&e, EK_FRONT, 1) == ER_NONE);
    CHECK(edit_frame(buf, sizeof(buf), &e) == 0);   /* closed: no frame */
    edit_open(&e, v, tone0);
    CHECK(edit_key(&e, EK_MENU, 0) == ER_CANCEL && !e.open);

    /* frames */
    frames(v, tone0);
    frames(low, toneA);
    frames(high, toneB);
    CHECK(max_records <= 320 && max_bytes <= SHELF_FRAME_MAX);
    if (failed)
        return 1;
    printf("ok\n");
    return 0;
}
