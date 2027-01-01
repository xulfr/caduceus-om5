/* The recipes in memory: studioarchive.h. Their file: recfile.c */
#include "studioarchive.h"
#include "workspace.h"

typedef char studio_rgb_follows_base[WP_RGB == WP_BASE + RX_RGB - RX_BASE ? 1 : -1];
typedef char studio_adj_is_ws[STUDIO_ADJ == WP_COUNT ? 1 : -1];
typedef char studio_copy_is_packed[COPY_BYTES == 98 ? 1 : -1];

static int bounded(int value, int limit) { return value >= -limit && value <= limit; }
static void zero(void *p, u32 n) { for (u32 i = 0; i < n; i++) ((u8 *)p)[i] = 0; }
static void bytes(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; i++) ((u8 *)to)[i] = ((const u8 *)from)[i]; }

int copy_valid(const struct studio_copy *c)
{
    const look_t *l = &c->look;

    if (edit_check(c->values) || rx_check(c->x) || rc_check(&c->curve) || !l->name[0] || l->name[LOOK_NAME])
        return 0;
    for (int i = 0; i < LOOK_NAME && l->name[i]; i++)
        if (l->name[i] < 32 || l->name[i] > 126 || l->name[i] == '@')
            return 0;
    for (int i = 0; i < 12; i++)
        if (!bounded(l->sat[i], 5) || !bounded(l->hue[i], 7) || !bounded(l->light[i], 7))
            return 0;
    return (l->wb_on == 0 || l->wb_on == 1) && bounded(l->wb_ab, 7) && bounded(l->wb_gm, 7)
        && bounded(l->contrast, 2) && bounded(l->sharpness, 2) && bounded(l->shading, 5)
        && bounded(l->shadows, 7) && bounded(l->midtones, 7) && bounded(l->highlights, 7);
}

void copy_of(struct studio_copy *c, const struct recipe *r)
{
    zero(c, sizeof(*c));
    c->look = r->look;
    bytes(c->values, r->v, EV_COUNT);
    bytes(c->x, r->x, RX_COUNT);
    c->curve = r->curve;
}

void recipe_of(struct recipe *r, const struct studio_copy *c)
{
    zero(r, sizeof(*r));
    r->look = c->look;
    bytes(r->v, c->values, EV_COUNT);
    bytes(r->x, c->x, RX_COUNT);
    r->curve = c->curve;
}

static int bytes_same(const void *a, const void *b, u32 n)
{
    for (u32 i = 0; i < n; i++)
        if (((const u8 *)a)[i] != ((const u8 *)b)[i])
            return 0;
    return 1;
}

int copy_same(const struct studio_copy *a, const struct studio_copy *b)
{
    const look_t *p = &a->look, *q = &b->look;
    int shift = p->wb_on == q->wb_on && (!p->wb_on || (p->wb_ab == q->wb_ab && p->wb_gm == q->wb_gm));

    return shift && bytes_same(p->sat, q->sat, 12) && p->contrast == q->contrast && p->shadows == q->shadows &&
           p->midtones == q->midtones && p->highlights == q->highlights && bytes_same(a->values, b->values, EV_COUNT) &&
           bytes_same(a->x, b->x, RX_COUNT) && a->curve.n == b->curve.n &&
           bytes_same(a->curve.pt, b->curve.pt, 2u * a->curve.n);
}

int came_find(const struct studio_archive *a, const char *name)
{
    for (u32 i = 0; i < a->came_n; i++) {
        const char *n = a->came[i].look.name;
        int k = 0;

        while (k < LOOK_NAME && n[k] && n[k] == name[k])
            k++;
        if (k == LOOK_NAME || n[k] == name[k])
            return (int)i;
    }
    return -1;
}

static u32 curve_put(u8 *out, const struct rx_curve *c)
{
    u32 n = c->n <= RC_POINTS ? c->n : 0;

    out[0] = (u8)n;
    bytes(out + 1, c->pt, 2 * n);
    return 1 + 2 * n;
}

u32 blend_put(const struct studio_blend *b, u8 *out)
{
    u32 at = 0;

    out[at++] = 1;
    bytes(out + at, &b->base, COPY_BYTES);
    at += COPY_BYTES;
    bytes(out + at, &b->b, COPY_BYTES);
    at += COPY_BYTES;
    out[at++] = b->share;
    out[at++] = b->curve_own != 0;
    out[at++] = STUDIO_ADJ;
    bytes(out + at, b->adj, STUDIO_ADJ);
    at += STUDIO_ADJ;
    out[at++] = RX_COUNT;
    bytes(out + at, b->base.x, RX_COUNT);
    bytes(out + at + RX_COUNT, b->b.x, RX_COUNT);
    at += 2 * RX_COUNT;
    at += curve_put(out + at, &b->base.curve);
    at += curve_put(out + at, &b->b.curve);
    return at;
}

static int part_ok(const struct studio_copy *c)
{
    struct studio_copy t = *c;

    if (!t.look.name[0])                    /* a blend's base may have no name (Neutral) */
        t.look.name[0] = '-';
    return copy_valid(&t);
}

static int blend_parse(const u8 *p, u32 n, struct studio_blend *b)
{
    struct studio_copy *part[2] = {&b->base, &b->b};
    u32 at = 1, k, i;

    if (n < 6 + 2 * COPY_BYTES || p[0] != 1)
        return 0;
    for (k = 0; k < 2; k++, at += COPY_BYTES)
        bytes(part[k], p + at, COPY_BYTES);
    b->share = p[at++];
    b->curve_own = p[at++] & 1;
    k = p[at++];
    if (b->share > 100 || k >= n - at)
        return 0;
    for (i = 0; i < k && i < STUDIO_ADJ; i++)
        b->adj[i] = (signed char)p[at + i]; /* any: a mode chosen, a long way in Kelvin; ws_value keeps each in its range */
    at += k;
    k = p[at++];
    if (2 * k > n - at)
        return 0;
    for (i = 0; i < k && i < RX_COUNT; i++) {
        b->base.x[i] = (signed char)p[at + i];
        b->b.x[i] = (signed char)p[at + k + i];
    }
    at += 2 * k;
    for (k = 0; k < 2; k++) {
        u32 c = at < n ? p[at] : RC_POINTS + 1;

        if (c > RC_POINTS || at + 1 + 2 * c > n)
            return 0;
        part[k]->curve.n = (u8)c;
        bytes(part[k]->curve.pt, p + at + 1, 2 * c);
        at += 1 + 2 * c;
    }
    b->on = 1;
    return part_ok(&b->base) && part_ok(&b->b);
}

int blend_get(const u8 *p, u32 n, struct studio_blend *b)
{
    zero(b, sizeof(*b));
    if (blend_parse(p, n, b))
        return 1;
    zero(b, sizeof(*b));
    return 0;
}
