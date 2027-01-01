/* A film taken apart: filmfit.h */
#include "filmfit.h"

struct ff_row {
    const char *stem;
    struct film_values v;
};
static const struct ff_row ff_rows[] = {
#include "filmfit_data.h"
};
#define FF_ROWS (sizeof(ff_rows) / sizeof(ff_rows[0]))
static const u8 ff_in[RC_POINTS] = {0, 16, 40, 72, 112, 160, 208, 255};

static u32 ff_row_id(u32 k)
{
    static u32 ids[FF_ROWS];
    u32 len = 0;

    if (!ids[k]) {
        while (ff_rows[k].stem[len])
            len++;
        ids[k] = looks_crc32((const u8 *)ff_rows[k].stem, len);
    }
    return ids[k];
}

/* A film's values: one that a recipe brought, else one of OMKit's */
static const struct film_values *ff_row_of(u32 id)
{
    const struct film_values *own = film_carried_values(id);

    if (own)
        return own;
    for (u32 k = 0; k < FF_ROWS && id; k++)
        if (ff_row_id(k) == id)
            return &ff_rows[k].v;
    return 0;
}

int ff_has(u32 id)
{
    const struct film_values *f = ff_row_of(id);

    return f ? f->parts : 0;
}

static signed char ff_held(int v, int m)
{
    return (signed char)(v < -m ? -m : v > m ? m : v);
}
static void ff_add(signed char *to, const signed char *v, u32 n, int m)
{
    for (u32 i = 0; i < n; i++)
        to[i] = ff_held(to[i] + v[i], m);
}

/* One part's values under r's own */
static void ff_part_add(struct recipe *r, const struct film_values *f, int part)
{
    struct rx_curve c = {RC_POINTS, {0}};
    int v;

    switch (part) {
    case FILM_P_COLOUR:
        ff_add(r->v + EV_MIX, f->mix, 6, 7);
        break;
    case FILM_P_SAT:                        /* two factors */
        v = (20 + f->sat) * (20 + r->x[RX_SAT]);
        v = (v + 10) / 20 - 20;
        r->x[RX_SAT] = (signed char)(v > RX_SAT_MAX ? RX_SAT_MAX : v);
        break;
    case FILM_P_TONE:
        r->v[EV_BLACKS] = ff_held(r->v[EV_BLACKS] + f->bw[0], 7);
        r->v[EV_WHITES] = ff_held(r->v[EV_WHITES] + f->bw[1], 7);
        ff_add(r->x + RX_RGB, f->rgb, RX_RGB_N, RX_RGB_MAX);
        for (int i = 0; i < RC_POINTS; i++) {   /* r's curve lies over the film's: at the film's points */
            c.pt[2 * i] = ff_in[i];
            c.pt[2 * i + 1] = r->curve.n && !rc_check(&r->curve) ?
                              (u8)((rc_eval(&r->curve, rc_lin(f->curve[i])) * 255 + 511) / 1023) : f->curve[i];
        }
        r->curve = c;
        break;
    case FILM_P_SHIFTS:
        ff_add(r->v + EV_HUE, f->hue, 12, 7);
        ff_add(r->v + EV_LIGHT, f->light, 12, 7);
        ff_add(r->look.sat, f->cell, 12, 5);
        for (int i = 0; i < 12; i++) {
            r->look.hue[i] = r->v[EV_HUE + i];
            r->look.light[i] = r->v[EV_LIGHT + i];
        }
        break;
    }
}

int ff_open(struct recipe *r, int parts)
{
    u32 id = film_id_get(r->x + RX_FILM);
    const struct film_values *f = ff_row_of(id);
    int all;

    if (!f)
        return 0;
    if (film_is_mono(id) && (parts & (FILM_P_COLOUR | FILM_P_SAT)))
        parts |= FILM_P_COLOUR | FILM_P_SAT;
    parts &= f->parts & ~r->x[RX_PARTS];
    all = parts;
    for (int p = 1; p <= FILM_P_SHIFTS; p <<= 1)
        if (parts & p)
            ff_part_add(r, f, p);
    r->x[RX_PARTS] = (signed char)(r->x[RX_PARTS] | all);
    return all;
}

void ff_shown(const struct recipe *r, struct recipe *out)
{
    *out = *r;
    ff_open(out, FILM_P_ALL);
}

/* The settings of one part: a's become b's; b 0: none set */
static void ff_part_copy(struct recipe *a, const struct recipe *b, int part)
{
    static const struct recipe none;
    int i;

    b = b ? b : &none;
    switch (part) {
    case FILM_P_COLOUR:
        for (i = 0; i < 6; i++)
            a->v[EV_MIX + i] = b->v[EV_MIX + i];
        break;
    case FILM_P_SAT:
        a->x[RX_SAT] = b->x[RX_SAT];
        break;
    case FILM_P_TONE:
        a->v[EV_BLACKS] = b->v[EV_BLACKS];
        a->v[EV_WHITES] = b->v[EV_WHITES];
        for (i = 0; i < RX_RGB_N; i++)
            a->x[RX_RGB + i] = b->x[RX_RGB + i];
        a->look.contrast = b->look.contrast;
        a->look.highlights = b->look.highlights;
        a->look.midtones = b->look.midtones;
        a->look.shadows = b->look.shadows;
        a->curve = b->curve;
        break;
    case FILM_P_SHIFTS:
        for (i = 0; i < 12; i++) {
            a->look.hue[i] = a->v[EV_HUE + i] = b->v[EV_HUE + i];
            a->look.light[i] = a->v[EV_LIGHT + i] = b->v[EV_LIGHT + i];
            a->look.sat[i] = b->look.sat[i];
        }
        break;
    case FF_GRADING:
        for (i = 0; i < 6; i++)
            a->v[EV_TINTS + i] = b->v[EV_TINTS + i];
        a->v[EV_BALANCE] = b->v[EV_BALANCE];
        for (i = 0; i < RX_GRADE_N; i++)
            a->x[RX_GRADE + i] = b->x[RX_GRADE + i];
        break;
    }
}

/* The part as r's own settings would show it */
static int ff_part_same(const struct recipe *a, const struct recipe *b, int part)
{
    struct recipe p, q;

    for (u32 i = 0; i < sizeof(p); i++)
        ((u8 *)&p)[i] = ((u8 *)&q)[i] = 0;
    ff_part_copy(&p, a, part);
    ff_part_copy(&q, b, part);
    for (u32 i = 0; i < sizeof(p.curve.pt); i++) {
        if (i >= 2u * p.curve.n)
            p.curve.pt[i] = 0;
        if (i >= 2u * q.curve.n)
            q.curve.pt[i] = 0;
    }
    for (u32 i = 0; i < sizeof(p); i++)
        if (((const u8 *)&p)[i] != ((const u8 *)&q)[i])
            return 0;
    return 1;
}

int ff_take(struct recipe *r, const struct recipe *from, int part)
{
    u32 id = film_id_get(r->x + RX_FILM), other = film_id_get(from->x + RX_FILM);
    struct recipe src = *from;
    int parts = part;

    if (part == FF_GRADING) {
        ff_part_copy(r, from, part);
        return 1;
    }
    if (other && !(from->x[RX_PARTS] & part)) {     /* a film's, as it is */
        if (film_is_mono(other) && (part & (FILM_P_COLOUR | FILM_P_SAT)))
            parts = (FILM_P_COLOUR | FILM_P_SAT) & ~from->x[RX_PARTS];     /* grey is made by either: both */
        if (!id || id == other) {
            if (!id) {
                film_id_put(r->x + RX_FILM, other);
                r->x[RX_PARTS] = FILM_P_ALL;
            }
            for (int p = 1; p <= FILM_P_SHIFTS; p <<= 1)
                if (parts & p)
                    ff_part_copy(r, from, p);
            r->x[RX_PARTS] = (signed char)(r->x[RX_PARTS] & ~parts);
            return 1;
        }
        if ((ff_has(other) & parts) != parts)
            return 0;
        ff_open(&src, parts);
    }
    for (int p = 1; p <= FILM_P_SHIFTS; p <<= 1)
        if (parts & p)
            ff_part_copy(r, &src, p);
    if (id) {
        r->x[RX_PARTS] = (signed char)(r->x[RX_PARTS] | parts);
        if (r->x[RX_PARTS] == FILM_P_ALL) {         /* nothing of the film is left */
            film_id_put(r->x + RX_FILM, 0);
            r->x[RX_PARTS] = 0;
        }
    }
    return 1;
}

int ff_source(const struct recipe *r, int part, u32 *id)
{
    u32 film = film_id_get(r->x + RX_FILM);
    int kept = part != FF_GRADING && film && !(r->x[RX_PARTS] & part), none = ff_part_same(r, 0, part);

    *id = 0;
    if (kept) {
        *id = film;
        return none ? FF_FILM : FF_OWN;
    }
    if (none)
        return FF_CAMERA;
    for (u32 k = 0; part != FF_GRADING; k++) {
        const struct film *own = 0;
        const struct film_values *v;
        struct recipe t;
        const u8 *bytes;
        u32 n, from;

        if (k >= FF_ROWS && !(own = film_carried(k - FF_ROWS, &bytes, &n)))
            break;
        from = own ? own->id : ff_row_id(k);
        v = ff_row_of(from);
        if (!v || !(v->parts & part))
            continue;
        for (u32 i = 0; i < sizeof(t); i++)
            ((u8 *)&t)[i] = 0;
        ff_part_add(&t, v, part);
        if (!ff_part_same(&t, 0, part) && ff_part_same(r, &t, part)) {
            *id = from;
            return FF_FILM;
        }
    }
    return FF_OWN;
}
