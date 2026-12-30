/* A photo's recipe as text: photonote.h */
#include "photonote.h"

#define PN_VERSION 1                        /* a bit: 0 would be another layout */
#define PN_BYTES 68                         /* 85 characters: the largest note for the tables takes every bit */
#define PN_READ 84                          /* 105 characters: a line of RECIPES.TXT */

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
    /* behind the film and the curve, where the note is whole */
#define PN_TABLE_PARTS 20
    {AT(wb), 1, 1, 0, RXW_COUNT - 1, 3, 11}, {AT(kelvin), 1, 1, RX_KELVIN_LO, RX_KELVIN_HI, 6, 11},
    {AT(sharp), 1, 1, -5, 2, 3, 12},
    {AT(optics), 2, 3, 0, RX_FX_MAX, 3, 13}, {AT(optics) + 1, 2, 1, -RX_SHAPE, RX_SHAPE, 3, 13},
    {AT(optics) + 4, 2, 1, -RX_SHAPE, RX_SHAPE, 3, 13},
    {AT(grain), 2, 1, 0, RX_GRAIN_MAX, 2, 14}, {AT(grain) + 2, 1, 1, 0, RX_GRAIN_TYPES - 1, 4, 14},
    {AT(clarity), 2, 1, -RX_CLARITY_MAX, RX_CLARITY_MAX, 4, 15},    /* shading with it */
    {AT(gnd), 1, 1, -RX_GND_MAX, RX_GND_MAX, 3, 16}, {AT(gnd) + 1, 1, 1, -RX_GND_LINE_MAX, RX_GND_LINE_MAX, 5, 16},
    {AT(gnd) + 2, 1, 1, 0, RX_GND_EDGE_MAX, 2, 16}, {AT(gnd) + 3, 1, 1, -RX_GND_TILT_MAX, RX_GND_TILT_MAX, 5, 16},
    {AT(art), 2, 1, 0, RX_ART_MAX, 3, 17}, {AT(art) + 2, 1, 1, 0, RX_ART_EFFECTS, 3, 17},
    {AT(border), 1, 1, -RX_BORDER_MAX, RX_BORDER_MAX, 4, 18}, {AT(iso), 1, 1, 0, RX_ISO_MAX, 5, 19},
};
#define PN_PARTS (sizeof(pn_part) / sizeof(pn_part[0]))
typedef char pn_split_ok[PN_PARTS == PN_TABLE_PARTS + 17 ? 1 : -1];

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

/* Parts from..to-1 of n, group by group; cells 0: as if it had no camera settings. 0 - a value out of its range */
static int parts_put(struct pn_bits *w, const struct pn_note *n, u32 from, u32 to, int cells)
{
    const signed char *f = (const signed char *)n;
    u32 i, j, k, any;

    for (i = from; i < to; i = j) {
        for (any = 0, j = i; j < to && pn_part[j].group == pn_part[i].group; j++)
            for (k = 0; k < pn_part[j].n; k++) {
                int v = f[pn_part[j].at + k * pn_part[j].step];

                if (v < pn_part[j].lo || v > pn_part[j].hi)
                    return 0;
                any |= v != 0;
            }
        if (pn_part[i].at == AT(cells) && !cells)
            any = 0;
        bits_put(w, any, 1);
        for (j = i; j < to && pn_part[j].group == pn_part[i].group; j++)
            for (k = 0; any && k < pn_part[j].n; k++)
                bits_put(w, (u32)(f[pn_part[j].at + k * pn_part[j].step] - pn_part[j].lo), pn_part[j].bits);
    }
    return 1;
}

static int parts_get(struct pn_bits *r, struct pn_note *n, u32 from, u32 to)
{
    signed char *f = (signed char *)n;
    u32 i, j, k, any;

    for (i = from; i < to; i = j) {
        any = bits_get(r, 1);
        for (j = i; j < to && pn_part[j].group == pn_part[i].group; j++)
            for (k = 0; any && k < pn_part[j].n; k++) {
                int v = (int)bits_get(r, pn_part[j].bits) + pn_part[j].lo;

                if (v > pn_part[j].hi)
                    return 0;
                f[pn_part[j].at + k * pn_part[j].step] = (signed char)v;
            }
    }
    return 1;
}

/* n's bits into b with `whole` of the recipe: 1; 0 - no room; -1 - a value out of its range */
static int pn_pack(const struct pn_note *n, u32 whole, u8 b[PN_BYTES + 4], struct pn_bits *w)
{
    /* the tables need the camera's settings with a film and in Color Creator; else a photo's maker's notes have them */
    int cells = whole == PN_ALL || n->film || !n->slot;
    u32 i;

    for (i = 0; i < PN_BYTES + 4; i++)
        b[i] = 0;
    w->b = b;
    w->at = 16;
    w->end = 8 * PN_BYTES;
    bits_put(w, PN_VERSION, 1);
    bits_put(w, n->slot, 2);
    if (!parts_put(w, n, 0, PN_TABLE_PARTS, cells))
        return -1;
    bits_put(w, n->film != 0, 1);
    if (n->film)
        bits_put(w, n->film, 32);
    bits_put(w, n->curve.n != 0, 1);
    if (n->curve.n) {
        bits_put(w, n->curve.n - 1u, 3);
        for (i = 0; i < 2u * n->curve.n; i++)
            bits_put(w, n->curve.pt[i], 8);
    }
    if (whole != PN_TABLES) {
        bits_put(w, 1, 1);
        bits_put(w, !cells, 1);
        if (!parts_put(w, n, PN_TABLE_PARTS, PN_PARTS, 1))
            return -1;
    }
    return w->at <= w->end;
}

int pn_write(const struct pn_note *n, char out[PN_MAX + 1])
{
    u8 b[PN_BYTES + 4];
    struct pn_bits w;
    char name[LOOK_NAME];
    u32 i, k, size, len = 0, at = 0, sum;
    int ok;

    out[0] = 0;
    if (n->slot > 3 || rc_check(&n->curve))
        return 0;
    ok = pn_pack(n, n->whole ? PN_ALL : PN_TABLES, b, &w);
    if (!ok)
        ok = pn_pack(n, PN_NO_CELLS, b, &w);
    if (!ok)
        ok = pn_pack(n, PN_TABLES, b, &w);
    if (ok <= 0)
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
    u8 b[PN_READ + 4];
    struct pn_bits r = {b, 16, 0};
    u32 i, k, j, from, size = 0, m;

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

        if (c < 2 || size + c - 1 > PN_READ)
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
    if (!parts_get(&r, n, 0, PN_TABLE_PARTS))
        return 0;
    if (bits_get(&r, 1))
        n->film = bits_get(&r, 32);
    if (bits_get(&r, 1)) {
        n->curve.n = (u8)(bits_get(&r, 3) + 1);
        for (i = 0; i < 2u * n->curve.n; i++)
            n->curve.pt[i] = (u8)bits_get(&r, 8);
    }
    if (r.at > r.end || rc_check(&n->curve))
        return 0;
    if (bits_get(&r, 1)) {                  /* a note from before D240 ends here: 0 */
        n->whole = bits_get(&r, 1) ? PN_NO_CELLS : PN_ALL;
        if (!parts_get(&r, n, PN_TABLE_PARTS, PN_PARTS))
            return 0;
    }
    return 1;                               /* groups after these are a later version's */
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

void pn_x_get(const signed char *x, struct pn_note *n)
{
    u32 i;

    n->wb = x[RX_WB];
    n->kelvin = x[RX_KELVIN];
    for (i = 0; i < 6; i++)
        n->optics[i] = x[RX_HALATION + i];
    n->grain[0] = x[RX_GRAIN];
    n->grain[1] = x[RX_GRAIN_COLOUR];
    n->grain[2] = x[RX_GRAIN_TYPE];
    n->clarity = x[RX_CLARITY];
    n->shading = x[RX_SHADING];
    for (i = 0; i < 4; i++)
        n->gnd[i] = x[RX_GND + i];
    n->art[0] = x[RX_PINHOLE];
    n->art[1] = x[RX_WHITE_EDGE];
    n->art[2] = x[RX_ART];
    n->border = x[RX_BORDER];
    n->iso = x[RX_ISO];
}

void pn_recipe(const struct pn_note *n, struct recipe *r)
{
    u32 i;

    for (i = 0; i < sizeof(*r); i++)
        ((u8 *)r)[i] = 0;
    for (i = 0; i < LOOK_NAME; i++)
        r->look.name[i] = n->name[i];
    for (i = 0; i < 12; i++) {
        r->look.hue[i] = r->v[EV_HUE + i] = n->hue[i];
        r->look.light[i] = r->v[EV_LIGHT + i] = n->light[i];
        r->look.sat[i] = n->cells[i];
    }
    r->look.contrast = n->cells[FILM_CONTRAST];
    r->look.highlights = n->cells[FILM_HIGHLIGHTS];
    r->look.midtones = n->cells[FILM_MIDTONES];
    r->look.shadows = n->cells[FILM_SHADOWS];
    r->look.wb_on = n->ab || n->gm;
    r->look.wb_ab = n->ab;
    r->look.wb_gm = n->gm;
    r->look.shading = n->shading;
    r->look.sharpness = (signed char)(n->sharp < -2 ? -2 : n->sharp);
    for (i = 0; i < 6; i++) {
        r->v[EV_MIX + i] = n->mix[i];
        r->v[EV_TINTS + i] = n->tints[i];
    }
    r->v[EV_BALANCE] = n->balance;
    r->v[EV_BLACKS] = n->blacks;
    r->v[EV_WHITES] = n->whites;
    r->v[EV_SHARP] = n->sharp;
    r->x[RX_WB] = n->wb;
    r->x[RX_KELVIN] = n->kelvin;
    for (i = 0; i < 6; i++)
        r->x[RX_HALATION + i] = n->optics[i];
    r->x[RX_GRAIN] = n->grain[0];
    r->x[RX_GRAIN_COLOUR] = n->grain[1];
    r->x[RX_GRAIN_TYPE] = n->grain[2];
    r->x[RX_CLARITY] = n->clarity;
    r->x[RX_SHADING] = n->shading;
    for (i = 0; i < 4; i++)
        r->x[RX_GND + i] = n->gnd[i];
    r->x[RX_PINHOLE] = n->art[0];
    r->x[RX_WHITE_EDGE] = n->art[1];
    r->x[RX_ART] = n->art[2];
    r->x[RX_BORDER] = n->border;
    r->x[RX_ISO] = n->iso;
    for (i = 0; i < 3; i++)
        r->x[RX_BASE + i] = n->base[i];
    for (i = 0; i < RX_RGB_N; i++)
        r->x[RX_RGB + i] = n->rgb[i];
    for (i = 0; i < RX_GRADE_N; i++)
        r->x[RX_GRADE + i] = n->grade[i];
    film_id_put(r->x + RX_FILM, n->film);
    r->curve = n->curve;
}
