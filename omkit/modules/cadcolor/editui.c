/* CADCOLOR's settings draft (editui.h): the ranges of its values. The compact shelf's editor (its keys and frames through
 * Codex's editor_draw) was removed on 2026-12-10 with the shelf; Studio edits through workspace.c */
#include "editui.h"

static const signed char lo[EV_COUNT] = {
    -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7,
    -7, -7, -7, -7, -7, -7, 0, 0, 0, 0, 0, 0, -5, -7, -7, -5,
};
static const signed char hi[EV_COUNT] = {
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 11, 10, 11, 10, 11, 10, 5, 7, 7, 2,
};

int edit_check(const signed char v[EV_COUNT])
{
    int i;

    for (i = 0; i < EV_COUNT; i++)
        if (v[i] < lo[i] || v[i] > hi[i])
            return i + 1;
    return 0;
}
