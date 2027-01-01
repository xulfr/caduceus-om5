/* CADFIND host test: our frames and the camera's own AF points on one layer (frames.h). Prints "ok" */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "omk_types.h"
#include "../find.h"
#define FRAMES (FIND_BOXES + 1u)
#include "../frames.h"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failed++; } } while (0)

static find_frame frame(int x, int y, int w, int h)
{
    find_frame f;

    f.x = (s16)x, f.y = (s16)y, f.w = (s16)w, f.h = (s16)h;
    return f;
}

static int same(find_frame a, find_frame b)
{
    return !memcmp(&a, &b, sizeof(a));
}

int main(void)
{
    static frames_shared s;
    find_frame bird[FRAMES], points[121], out[FRAMES + 1], old[FRAMES + 1];
    static const u8 colour[FRAMES] = {4, 4, 4, 3};
    u32 i, n, was;

    for (i = 0; i < 121; i++)
        points[i] = frame(60 + (int)(i % 11) * 52, 60 + (int)(i / 11) * 36, 30, 24);
    bird[0] = frame(300, 200, 90, 67), bird[1] = frame(300, 200, 104, 81), bird[2] = frame(325, 180, 16, 16), bird[3] = frame(100, 90, 80, 60);

    CHECK(!frames_points(&s, 9, points) && !frames_list(&s, out) && !frames_of(&s, points, 9));     /* no subject: the camera's */
    frames_put(&s, 4, bird, colour, 1, 1, 325, 180);
    n = frames_list(&s, out);
    CHECK(n == 4 && !memcmp(out, bird, sizeof(bird[0]) * 4) && frames_of(&s, out, n) == &s.set[s.on - 1]);
    CHECK(frames_points(&s, 121, points));                      /* in focus: the nearest of its points, last */
    n = frames_list(&s, out);
    CHECK(n == 5 && same(out[3], bird[3]) && same(out[4], points[3 * 11 + 5]));
    CHECK(frames_of(&s, out, n) && frames_of(&s, out, n)->n == 4 && frames_of(&s, out, n)->colour[3] == 3);
    CHECK(!frames_of(&s, points, 5) && !frames_of(&s, points, 4) && !frames_of(&s, out, 3));

    memcpy(old, out, sizeof(old)), was = n;                     /* the bird moves: the green one stays until the camera gives new points */
    for (i = 0; i < 4; i++)
        bird[i].x = (s16)(bird[i].x + 8);
    frames_put(&s, 3, bird, colour, 1, 1, 333, 180);
    n = frames_list(&s, out);
    CHECK(n == 4 && same(out[0], bird[0]) && same(out[3], points[3 * 11 + 5]));
    CHECK(frames_of(&s, out, n) == &s.set[s.on - 1] && frames_of(&s, old, was) == &s.set[2 - s.on]);    /* drawn late: still ours */
    CHECK(frames_points(&s, 1, points));                        /* wherever it is in focus, that is shown */
    CHECK(frames_list(&s, out) == 4 && same(out[3], points[0]));
    CHECK(frames_points(&s, 0, points) && frames_list(&s, out) == 3 && frames_of(&s, out, 3));      /* not in focus, or let go: ours alone */

    frames_points(&s, 1, points);
    frames_put(&s, 3, bird, colour, 0, 0, 0, 0);                   /* out of its reach: the camera focuses for itself */
    CHECK(frames_list(&s, out) == 3 && !frames_points(&s, 9, points));
    frames_put(&s, 3, bird, colour, 1, 1, 325, 180);
    CHECK(frames_list(&s, out) == 3);                           /* no green one from before */
    frames_points(&s, 5, points);
    s.on = 0;                                                   /* the bird is gone */
    CHECK(!frames_points(&s, 9, points) && !s.green && !frames_list(&s, out));
    for (i = 0; i < FRAMES; i++)
        bird[i] = points[i];
    frames_put(&s, FRAMES, bird, colour, 1, 1, 0, 0), frames_points(&s, 1, points + 50);
    CHECK(frames_list(&s, out) == FRAMES + 1 && same(out[FRAMES], points[50]));
    if (!failed)
        puts("ok");
    return failed != 0;
}
