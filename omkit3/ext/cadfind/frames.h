/* What the AF frames' layer shows while there is a subject: our frames in their colours and, while the camera focuses on the
 * subject, one green frame more, the one of the camera's own AF points that lies nearest to the place aimed at. The camera
 * gives its points in the focus task or a timer's, on any CPU: the shared part lies past the cache. Plain C, host-tested. The
 * includer has find.h and defines FRAMES */
#ifndef FRAMES_H
#define FRAMES_H

typedef struct {
    u32 n, holds;                           /* holds: the camera's points give way to these */
    u32 marks;                              /* the first one has marks at its corners */
    s32 aim_x, aim_y;                       /* the place the autofocus was given */
    find_frame at[FRAMES];
    u32 colour[FRAMES];
} frames_set;

typedef struct {
    u32 on;                                 /* 1 + the set shown; 0 none: the camera's points are its own */
    u32 last;                               /* 1 + the one filled last: the next goes into the other */
    u32 green;                              /* there is a point in focus: */
    find_frame point;
    frames_set set[2];
} frames_shared;

/* A new set, filled before it is shown */
static inline void frames_put(volatile frames_shared *s, u32 n, const find_frame *f, const u8 *colour, int marks, int holds,
                              s32 x, s32 y)
{
    u32 k = s->last == 1, i;
    volatile frames_set *t = &s->set[k];

    for (i = 0; i < n; i++) {
        t->at[i].x = f[i].x, t->at[i].y = f[i].y, t->at[i].w = f[i].w, t->at[i].h = f[i].h;
        t->colour[i] = colour[i];
    }
    t->n = n;
    t->marks = (u32)marks;
    t->holds = (u32)holds;
    t->aim_x = x, t->aim_y = y;
    if (!holds)
        s->green = 0;
    s->last = k + 1;
    s->on = k + 1;
}

/* The camera's own points, n of them. 1 - ours are shown in their place (frames_list), 0 - they are to be drawn as they are */
static inline int frames_points(volatile frames_shared *s, u32 n, const find_frame *f)
{
    u32 on = s->on, i, best = 0;
    s32 near = 0;

    if (!on || !s->set[on - 1].holds) {
        s->green = 0;
        return 0;
    }
    for (i = 0; i < n; i++) {
        s32 dx = f[i].x - s->set[on - 1].aim_x, dy = f[i].y - s->set[on - 1].aim_y, d = dx * dx + dy * dy;

        if (!i || d < near) {
            near = d;
            best = i;
        }
    }
    if (n)
        s->point.x = f[best].x, s->point.y = f[best].y, s->point.w = f[best].w, s->point.h = f[best].h;
    s->green = n != 0;
    return 1;
}

/* The list for the display's task, green last: over the others. out: FRAMES + 1. How many */
static inline u32 frames_list(const volatile frames_shared *s, find_frame *out)
{
    u32 on = s->on, n, i;
    const volatile frames_set *t;

    if (!on)
        return 0;
    t = &s->set[on - 1];
    n = t->n;
    for (i = 0; i < n; i++)
        out[i].x = t->at[i].x, out[i].y = t->at[i].y, out[i].w = t->at[i].w, out[i].h = t->at[i].h;
    if (t->holds && s->green) {
        out[n].x = s->point.x, out[n].y = s->point.y, out[n].w = s->point.w, out[n].h = s->point.h;
        n++;
    }
    return n;
}

/* The set a list in the display's memory was made from: the one shown, or the one before, whose drawing was still to come.
 * 0 - a list of the camera's own. One frame more than the set has is the green one */
static inline const volatile frames_set *frames_of(const volatile frames_shared *s, const volatile find_frame *list, u32 n)
{
    u32 on = s->on, k, i;

    for (k = 0; k < 2 && on && n; k++) {
        const volatile frames_set *t = &s->set[k ? 2 - on : on - 1];

        if (n != t->n && (n != t->n + 1 || !t->holds))
            continue;
        for (i = 0; i < t->n; i++)
            if (list[i].x != t->at[i].x || list[i].y != t->at[i].y || list[i].w != t->at[i].w || list[i].h != t->at[i].h)
                break;
        if (i == t->n && i)
            return t;
    }
    return 0;
}

#endif
