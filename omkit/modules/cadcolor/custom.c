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

static const u8 magic[8] = {'C', 'D', 'C', 'M', 1, 0, 0, 0};

u32 cm_pack(const struct cm_state links[CM_SLOTS], u8 *buf)
{
    u32 n = 0, i;

    for (i = 0; i < sizeof(magic); i++)
        buf[n++] = magic[i];
    for (i = 0; i < CM_SLOTS; i++) {
        const u8 *p = (const u8 *)&links[i];

        for (u32 j = 0; j < sizeof(links[i]); j++)
            buf[n++] = links[i].used ? p[j] : 0;
    }
    return n;
}

int cm_parse(const u8 *buf, u32 n, u32 max_k, struct cm_state links[CM_SLOTS])
{
    u32 i, j;

    for (i = 0; i < CM_SLOTS; i++)
        for (j = 0; j < sizeof(links[i]); j++)
            ((u8 *)&links[i])[j] = 0;
    if (n != CM_FILE_MAX)
        return -1;
    for (i = 0; i < sizeof(magic); i++)
        if (buf[i] != magic[i])
            return -1;
    for (i = 0; i < CM_SLOTS; i++) {
        struct cm_state *s = &links[i];
        u8 *p = (u8 *)s;

        for (j = 0; j < sizeof(*s); j++)
            p[j] = buf[8 + i * sizeof(*s) + j];
        if (s->used != 1 || s->k >= max_k || s->on > 1 || s->curve.n > RC_POINTS)
            for (j = 0; j < sizeof(*s); j++)
                p[j] = 0;
    }
    return 0;
}
