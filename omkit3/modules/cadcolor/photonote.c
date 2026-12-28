/* A photo's recipe as text: photonote.h */
#include "photonote.h"

#define PN_VERSION 1                        /* a bit: 0 would be another layout */
#define PN_BYTES 68                         /* 85 characters: the largest note takes every bit */

static const char pn_digit[86] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-:+=^!/*?&<>()[]{}@%$#";

/* The parts, in the order of the bits: where n fields of a note are, their range, the bits of one. One present bit for each
 * group (fields with the same number), in front of the group */
#define AT(f) (u16)__builtin_offsetof(struct pn_note, f)
static const struct { u16 at; u8 n, step; signed char lo, hi; u8 bits, group; } pn_part[] = {
    {AT(hue), 12, 1, -7, 7, 4, 1},
    {AT(light), 12, 1, -7, 7, 4, 2},
    {AT(mix), 6, 1, -7, 7, 4, 3},
    {AT(tints), 3, 2, 0, 11, 4, 4}, {AT(tints) + 1, 3, 2, 0, 10, 4, 4}, {AT(balance), 1, 1, -5, 5, 4, 4},
    {AT(blacks), 2, 1, -7, 7, 4, 5},        /* whites with it */
    {AT(ab), 2, 1, -7, 7, 4, 6},            /* gm with it */
    {AT(base), 2, 1, 0, RXB_COUNT - 1, 2, 7}, {AT(base) + 2, 1, 1, 0, RX_BASE_MIX_MAX, 4, 7},
    {AT(rgb), RX_RGB_N, 1, -RX_RGB_MAX, RX_RGB_MAX, 5, 8},
    {AT(grade), 3, 1, -1, 1, 2, 9}, {AT(grade) + 3, 3, 1, -RX_GR_LUM_MAX, RX_GR_LUM_MAX, 5, 9},
    {AT(grade) + 6, 1, 1, -RX_GR_BLEND_MAX, RX_GR_BLEND_MAX, 4, 9}, {AT(grade) + 7, 1, 1, 0, 35, 6, 9},
    {AT(grade) + 8, 1, 1, 0, 10, 4, 9}, {AT(grade) + 9, 1, 1, -RX_GR_LUM_MAX, RX_GR_LUM_MAX, 5, 9},
    {AT(cells), 12, 1, -5, 5, 4, 10}, {AT(cells) + FILM_CONTRAST, 1, 1, -2, 2, 3, 10},
    {AT(cells) + FILM_HIGHLIGHTS, 3, 1, -7, 7, 4, 10},
};
#define PN_PARTS (sizeof(pn_part) / sizeof(pn_part[0]))

struct pn_bits { u8 *b; u32 at, end; };     /* in bits; past the end nothing is written and 0 read, at goes on */

static void bits_put(struct pn_bits *w, u32 v, u32 n)
{
    for (; n--; w->at++)
        if (w->at < w->end && (v >> n & 1))
            w->b[w->at >> 3] |= (u8)(0x80 >> (w->at & 7));
}

static u32 bits_get(struct pn_bits *r, u32 n)
{
    u32 v = 0;

    for (; n--; r->at++)
        v = v << 1 | (r->at < r->end ? r->b[r->at >> 3] >> (7 - (r->at & 7)) & 1u : 0);
    return v;
}


/* Of the name as the text has it and the packed bytes after their sum */
static u32 pn_sum(const char *name, u32 len, const u8 *b, u32 n)
{
    u32 c = looks_crc32((const u8 *)name, len) * 31u + looks_crc32(b + 2, n - 2);

    return (c ^ c >> 16) & 0xffff;
}

int pn_write(const struct pn_note *n, char out[PN_MAX + 1])
{
    const signed char *f = (const signed char *)n;
    u8 b[PN_BYTES + 4];
    struct pn_bits w = {b, 16, 8 * PN_BYTES};
    char name[LOOK_NAME];
    u32 i, k, j, any, size, len = 0, at = 0, sum;

    out[0] = 0;
    if (n->slot > 3 || rc_check(&n->curve))
        return 0;
    for (i = 0; i < sizeof(b); i++)
        b[i] = 0;
    bits_put(&w, PN_VERSION, 1);
    bits_put(&w, n->slot, 2);
    for (i = 0; i < PN_PARTS; i = j) {
        for (any = 0, j = i; j < PN_PARTS && pn_part[j].group == pn_part[i].group; j++)
            for (k = 0; k < pn_part[j].n; k++) {
                int v = f[pn_part[j].at + k * pn_part[j].step];

                if (v < pn_part[j].lo || v > pn_part[j].hi)
                    return 0;
                any |= v != 0;
            }
        if (pn_part[i].at == AT(cells) && !n->film && n->slot)
            any = 0;
        bits_put(&w, any, 1);
        for (j = i; j < PN_PARTS && pn_part[j].group == pn_part[i].group; j++)
            for (k = 0; any && k < pn_part[j].n; k++)
                bits_put(&w, (u32)(f[pn_part[j].at + k * pn_part[j].step] - pn_part[j].lo), pn_part[j].bits);
    }
    bits_put(&w, n->film != 0, 1);
    if (n->film)
        bits_put(&w, n->film, 32);
    bits_put(&w, n->curve.n != 0, 1);
    if (n->curve.n) {
        bits_put(&w, n->curve.n - 1u, 3);
        for (i = 0; i < 2u * n->curve.n; i++)
            bits_put(&w, n->curve.pt[i], 8);
    }
    if (w.at > w.end)
        return 0;
    size = (w.at + 7) / 8;
    for (i = 0; i < LOOK_NAME && n->name[i]; i++)
        name[len++] = n->name[i] >= 32 && n->name[i] < 127 ? n->name[i] : '?';
    while (len && name[len - 1] == ' ')
        len--;
    sum = pn_sum(name, len, b, size);
    b[0] = (u8)(sum >> 8);
    b[1] = (u8)sum;
    for (i = 0; PN_TAG[i]; i++)
        out[at++] = PN_TAG[i];
    if (len)
        out[at++] = ' ';
    for (i = 0; i < len; i++)
        out[at++] = name[i];
    out[at++] = ':';
    out[at++] = ' ';
    for (i = 0; i < size; i += 4) {         /* m bytes are m + 1 characters: the last group's first ones */
        u32 v = (u32)b[i] << 24 | (u32)b[i + 1] << 16 | (u32)b[i + 2] << 8 | b[i + 3], m = size - i < 4 ? size - i : 4;
        char c[5];

        for (k = 5; k--; v /= 85)
            c[k] = pn_digit[v % 85];
        for (k = 0; k <= m; k++)
            out[at++] = c[k];
    }
    out[at] = 0;
    return (int)at;
}

int pn_ours(const u8 *t)
{
    u32 i;

    for (i = 0; PN_TAG[i]; i++)
        if (t[i] != (u8)PN_TAG[i])
            return 0;
    return t[i] == ' ' || t[i] == ':';
}

static int pn_parse(const char *t, u32 len, struct pn_note *n)
{
    signed char *f = (signed char *)n;
    u8 b[PN_BYTES + 4];
    struct pn_bits r = {b, 16, 0};
    u32 i, k, j, from, size = 0, any, m;

    if (len > PN_MAX)
        len = PN_MAX;                       /* core's flag may be behind it */
    for (i = 0; i < len && t[i]; i++)
        ;
    for (len = i; len && t[len - 1] == ' '; len--)
        ;
    if (len < sizeof(PN_TAG) + 1 || !pn_ours((const u8 *)t))
        return 0;
    for (from = len; from && t[from - 1] != ' '; from--)
        ;
    if (from < sizeof(PN_TAG) + 1 || t[from - 2] != ':')
        return 0;
    m = from - 2 > sizeof(PN_TAG) ? from - 2 - sizeof(PN_TAG) : 0;     /* the name's characters, after "Caduceus " */
    if (m > LOOK_NAME)
        return 0;
    for (i = 0; i < m; i++)
        n->name[i] = t[sizeof(PN_TAG) + i];
    for (i = 0; i < sizeof(b); i++)
        b[i] = 0;
    for (; from < len; from += 5) {
        u32 v = 0, c = len - from < 5 ? len - from : 5;

        if (c < 2 || size + c - 1 > PN_BYTES)
            return 0;
        for (k = 0; k < 5; k++) {
            for (j = k < c ? 0 : 84; j < 85 && k < c && pn_digit[j] != t[from + k]; j++)
                ;
            if (j == 85 || v > (0xffffffffu - j) / 85)
                return 0;
            v = v * 85 + j;
        }
        for (k = 0; k + 1 < c; k++)
            b[size++] = (u8)(v >> (24 - 8 * k));
    }
    if (size < 3 || pn_sum(n->name, m, b, size) != ((u32)b[0] << 8 | b[1]))
        return 0;
    r.end = 8 * size;
    if (bits_get(&r, 1) != PN_VERSION)
        return 0;
    n->slot = (u8)bits_get(&r, 2);
    for (i = 0; i < PN_PARTS; i = j) {
        any = bits_get(&r, 1);
        for (j = i; j < PN_PARTS && pn_part[j].group == pn_part[i].group; j++)
            for (k = 0; any && k < pn_part[j].n; k++) {
                int v = (int)bits_get(&r, pn_part[j].bits) + pn_part[j].lo;

                if (v > pn_part[j].hi)
                    return 0;
                f[pn_part[j].at + k * pn_part[j].step] = (signed char)v;
            }
    }
    if (bits_get(&r, 1))
        n->film = bits_get(&r, 32);
    if (bits_get(&r, 1)) {
        n->curve.n = (u8)(bits_get(&r, 3) + 1);
        for (i = 0; i < 2u * n->curve.n; i++)
            n->curve.pt[i] = (u8)bits_get(&r, 8);
    }
    return r.at <= r.end && !rc_check(&n->curve);
}

static void pn_clear(struct pn_note *n)
{
    for (u32 i = 0; i < sizeof(*n); i++)
        ((u8 *)n)[i] = 0;
}

int pn_read(const char *t, u32 len, struct pn_note *n)
{
    pn_clear(n);
    if (pn_parse(t, len, n))
        return 1;
    pn_clear(n);
    return 0;
}
