/* C1..C4 custom-mode recall: the poll's decisions and the links' file (custom.h) */
#include "custom.h"

unsigned cm_seen(struct cm_track *t, unsigned now, int linked)
{
    unsigned a = 0;

    if (now > CM_SLOTS)
        now = 0;
    if (now == t->last)
        return 0;
    if (!t->last) {                         /* into the custom modes: the state in force is the base */
        a |= CM_SAVE_BASE;
        t->touched = 0;
    }
    if (now && linked) {
        a |= CM_APPLY;
        t->touched = 1;
    } else if (t->touched) {                /* unlinked or none: back to the base, if a link changed it */
        a |= CM_RESTORE;
        t->touched = 0;
    }
    t->last = (u8)now;
    return a;
}

static const u8 magic[5] = {'C', 'D', 'C', 'M', 10};

static signed char *cm_x_at(struct cm_state *s, u32 i)
{
    return i < CM_X ? &s->x[i] : i < CM_X_END ? &s->x_more[i - CM_X] : &s->x_end[i - CM_X_END];
}

void cm_x_get(const struct cm_state *s, signed char x[RX_COUNT])
{
    for (u32 i = 0; i < RX_COUNT; i++)
        x[i] = *cm_x_at((struct cm_state *)s, i);
}

void cm_x_set(struct cm_state *s, const signed char x[RX_COUNT])
{
    for (u32 i = 0; i < RX_COUNT; i++)
        *cm_x_at(s, i) = x[i];
}

u32 cm_pack_n(const struct cm_state *s, u32 n, u8 kind, u8 *buf)
{
    u32 len = 0, i, j, size = CM_STATE_V9;

    for (i = 0; i < sizeof(magic); i++)
        buf[len++] = magic[i];
    for (i = 0; i < n; i++)
        for (j = 0; j < sizeof(s[i].x_end); j++)
            if (s[i].used && s[i].x_end[j] && size < sizeof(s[i]))
                size = j + CM_X_END < RX_SAT ? CM_STATE_V10 : sizeof(s[i]);
    buf[4] = size == CM_STATE_V9 ? 9 : size == CM_STATE_V10 ? 10 : 11;
    buf[len++] = kind;
    buf[len++] = 0;
    buf[len++] = 0;
    for (i = 0; i < n; i++) {
        const u8 *p = (const u8 *)&s[i];

        for (j = 0; j < size; j++)
            buf[len++] = s[i].used ? p[j] : 0;
    }
    return len;
}

int cm_parse_n(const u8 *buf, u32 len, u8 kind, u32 n, u32 max_k, struct cm_state *s)
{
    u32 i, j, size;

    for (i = 0; i < n; i++)
        for (j = 0; j < sizeof(s[i]); j++)
            ((u8 *)&s[i])[j] = 0;
    if (len < 8)
        return -1;
    for (i = 0; i < sizeof(magic) - 1; i++)
        if (buf[i] != magic[i])
            return -1;
    if (buf[4] == 11)
        size = sizeof(*s);
    else if (buf[4] == 10)                  /* before Saturation and a film's parts */
        size = CM_STATE_V10;
    else if (buf[4] == 9)                   /* before the border and the ISO */
        size = CM_STATE_V9;
    else if (buf[4] == 8)                   /* before the films */
        size = CM_STATE_V8;
    else if (buf[4] == 7)                   /* before the ART effect */
        size = CM_STATE_V7;
    else if (buf[4] == 6)                   /* before Pin Hole and White Edge */
        size = CM_STATE_V6;
    else if (buf[4] == 5)                   /* before the colour grade */
        size = CM_STATE_V5;
    else if (buf[4] == 4)                   /* before the R G B curves */
        size = CM_STATE_V4;
    else if (buf[4] == 3)                   /* before R5-25: no camera base */
        size = CM_STATE_V3;
    else if (buf[4] == 2)                   /* before round 21: no grain type */
        size = CM_STATE_V2;
    else if (buf[4] == 1)                   /* before R5-9: no mono */
        size = CM_STATE_V1;
    else
        return -1;
    if (len != 8 + n * size || buf[5] != kind)
        return -1;
    for (i = 0; i < n; i++) {
        u8 *p = (u8 *)&s[i];
        const struct cm_mono *m = &s[i].mono;

        for (j = 0; j < size; j++)
            p[j] = buf[8 + i * size + j];
        if (m->on > 1 || m->filter < 0 || m->filter > 8 || m->level < 0 || m->level > 3 || m->toning < 0 ||
            m->toning > 4 || !m->on) {
            u8 *q = (u8 *)&s[i].mono;
            for (j = 0; j < sizeof(s[i].mono); j++)
                q[j] = 0;
        }
        if (s[i].x_more[RX_GRAIN_TYPE - CM_X] < 0 || s[i].x_more[RX_GRAIN_TYPE - CM_X] >= RX_GRAIN_TYPES)
            s[i].x_more[RX_GRAIN_TYPE - CM_X] = 0;
        {   /* the grade: a field out of range, none of it */
            const signed char *g = &s[i].x_more[RX_GRADE - CM_X];
            int bad = g[6] < -RX_GR_BLEND_MAX || g[6] > RX_GR_BLEND_MAX || g[7] < 0 || g[7] > 35 || g[8] < 0 || g[8] > 10 ||
                      g[9] < -RX_GR_LUM_MAX || g[9] > RX_GR_LUM_MAX;
            for (j = 0; j < 3; j++)
                bad |= g[j] < -1 || g[j] > 1 || g[3 + j] < -RX_GR_LUM_MAX || g[3 + j] > RX_GR_LUM_MAX;
            if (bad)
                for (j = RX_GRADE; j < RX_GRADE + RX_GRADE_N; j++)
                    s[i].x_more[j - CM_X] = 0;
        }
        for (j = RX_PINHOLE; j <= RX_WHITE_EDGE; j++)  /* Pin Hole, White Edge: out of range, none */
            if (s[i].x_more[j - CM_X] < 0 || s[i].x_more[j - CM_X] > RX_ART_MAX)
                s[i].x_more[j - CM_X] = 0;
        if (s[i].x_more[RX_ART - CM_X] < 0 || s[i].x_more[RX_ART - CM_X] > RX_ART_EFFECTS)
            s[i].x_more[RX_ART - CM_X] = 0;     /* the ART effect: out of range, none */
        if (s[i].x_end[RX_BORDER - CM_X_END] < -RX_BORDER_MAX || s[i].x_end[RX_BORDER - CM_X_END] > RX_BORDER_MAX)
            s[i].x_end[RX_BORDER - CM_X_END] = 0;
        if (s[i].x_end[RX_ISO - CM_X_END] < 0 || s[i].x_end[RX_ISO - CM_X_END] > RX_ISO_MAX)
            s[i].x_end[RX_ISO - CM_X_END] = 0;
        if (s[i].x_end[RX_SAT - CM_X_END] < RX_SAT_MIN || s[i].x_end[RX_SAT - CM_X_END] > RX_SAT_MAX)
            s[i].x_end[RX_SAT - CM_X_END] = 0;
        if (s[i].x_end[RX_PARTS - CM_X_END] < 0 || s[i].x_end[RX_PARTS - CM_X_END] > FILM_P_ALL)
            s[i].x_end[RX_PARTS - CM_X_END] = 0;
        for (j = RX_RGB; j < RX_RGB + RX_RGB_N; j++)     /* the R G B curves: out of range, straight */
            if (s[i].x_more[j - CM_X] < -RX_RGB_MAX || s[i].x_more[j - CM_X] > RX_RGB_MAX)
                s[i].x_more[j - CM_X] = 0;
        {   /* the camera base: out of range, Natural */
            signed char *b = &s[i].x_more[RX_BASE - CM_X];
            if (b[0] < 0 || b[0] >= RXB_COUNT || b[1] < 0 || b[1] >= RXB_COUNT || b[2] < 0 || b[2] > RX_BASE_MIX_MAX)
                b[0] = b[1] = b[2] = 0;
        }
        if (s[i].used != 1 || s[i].k >= max_k || s[i].on > 1 || s[i].curve.n > RC_POINTS)
            for (j = 0; j < sizeof(s[i]); j++)
                p[j] = 0;
    }
    return 0;
}

u32 cm_pack(const struct cm_state links[CM_SLOTS], u8 *buf)
{
    return cm_pack_n(links, CM_SLOTS, CM_KIND_LINKS, buf);
}

int cm_parse(const u8 *buf, u32 n, u32 max_k, struct cm_state links[CM_SLOTS])
{
    return cm_parse_n(buf, n, CM_KIND_LINKS, CM_SLOTS, max_k, links);
}
