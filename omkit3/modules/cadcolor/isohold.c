/* A recipe's own ISO: isohold.h */
#include "isohold.h"

u32 ih_key(u32 prof, const char *name, u32 n, int iso)
{
    u32 h = 2166136261u;                    /* FNV-1a */

    h = (h ^ (prof & 0xff)) * 16777619u;
    h = (h ^ (u32)(iso & 0xff)) * 16777619u;
    h = (h ^ (u32)(iso >> 8 & 0xff)) * 16777619u;
    for (u32 i = 0; name && i < n && name[i]; i++)
        h = (h ^ (u8)name[i]) * 16777619u;
    return h;
}

enum ih_act ih_see(struct iso_hold *h, u32 custom, int cur, int want, u32 key, int *value)
{
    struct iso_mode *m;

    if (custom >= IH_MODES)
        custom = 0;
    m = &h->m[custom];
    if ((int)custom != h->last) {
        /* Into C1..C4: the camera put on the ISO stored there. Still the recipe's (the camera keeps changes made in a custom
           mode, or this is the start): the account stands. Another: the photographer's own, a new account. Back out of
           them the camera puts its own back, and the account of outside stands as it was */
        if (custom && m->held && cur != m->wrote)
            m->held = 0;
        h->last = (int)custom;
    }
    if (!want) {
        if (!m->held)
            return IH_NONE;
        *value = m->user;
        return IH_BACK;
    }
    if (m->held && m->key == key)
        return IH_NONE;                     /* put on before: from here the dial is the photographer's */
    *value = want;
    return m->held ? IH_NEXT : IH_TAKE;
}

void ih_done(struct iso_hold *h, u32 custom, enum ih_act act, int cur, int want, u32 key)
{
    struct iso_mode *m = &h->m[custom < IH_MODES ? custom : 0];

    if (act == IH_NONE)
        return;
    if (act == IH_TAKE)
        m->user = (s16)cur;
    m->held = act != IH_BACK;
    m->wrote = (s16)want;
    m->key = key;
}

void ih_write(const struct iso_hold *h, u8 out[IH_BYTES])
{
    u32 at = 0;

    out[at++] = 'I';
    out[at++] = 'S';
    out[at++] = 'O';
    out[at++] = '1';
    for (u32 i = 0; i < IH_MODES; i++) {
        const struct iso_mode *m = &h->m[i];
        u32 key = m->held ? m->key : 0;
        int user = m->held ? m->user : 0, wrote = m->held ? m->wrote : 0;

        out[at++] = m->held;
        out[at++] = 0;
        out[at++] = (u8)user;
        out[at++] = (u8)(user >> 8);
        out[at++] = (u8)wrote;
        out[at++] = (u8)(wrote >> 8);
        for (u32 j = 0; j < 4; j++)
            out[at++] = (u8)(key >> 8 * j);
    }
}

int ih_read(const u8 *b, u32 n, struct iso_hold *h)
{
    int ok = n == IH_BYTES && b[0] == 'I' && b[1] == 'S' && b[2] == 'O' && b[3] == '1';

    for (u32 i = 0; i < sizeof(*h); i++)
        ((u8 *)h)[i] = 0;
    h->last = -1;
    for (u32 i = 0; ok && i < IH_MODES; i++) {
        const u8 *p = b + 4 + 10 * i;
        struct iso_mode *m = &h->m[i];

        if (p[0] != 1)
            continue;
        m->held = 1;
        m->user = (s16)(p[2] | p[3] << 8);
        m->wrote = (s16)(p[4] | p[5] << 8);
        m->key = (u32)p[6] | (u32)p[7] << 8 | (u32)p[8] << 16 | (u32)p[9] << 24;
    }
    return ok;
}
