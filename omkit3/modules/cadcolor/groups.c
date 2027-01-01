/* The photographer's groups: see groups.h */
#include "groups.h"

static int gr_same(const char *a, const char *b)
{
    int i = 0;

    while (i < GR_NAME && a[i] && a[i] == b[i])
        i++;
    return i == GR_NAME || a[i] == b[i];
}

static void gr_copy(char *to, const char *from, int cap)   /* cap characters, then 0s */
{
    int i = 0;

    for (; i < cap && from[i]; i++)
        to[i] = from[i];
    for (; i <= cap; i++)
        to[i] = 0;
}

void gr_clear(struct groups *g)
{
    for (u32 i = 0; i < sizeof(*g); i++)
        ((u8 *)g)[i] = 0;
    g->sets = 1;
    gr_copy(g->name[0], "Favourites", LOOK_NAME);
}

int gr_find(const struct groups *g, int set, int kind, const char *name)
{
    for (int i = 0; i < g->n && name[0]; i++)
        if (g->at[i].set == set && g->at[i].kind == kind && gr_same(g->at[i].name, name))
            return i;
    return -1;
}

static void gr_cut(struct groups *g, int i)
{
    for (g->n--; i < g->n; i++)
        g->at[i] = g->at[i + 1];
}

int gr_put(struct groups *g, int set, int kind, const char *name)
{
    if (gr_find(g, set, kind, name) >= 0)
        return 1;
    if (g->n >= GR_ITEMS || !name[0])
        return 0;
    g->at[g->n].set = (u8)set;
    g->at[g->n].kind = (u8)kind;
    gr_copy(g->at[g->n++].name, name, GR_NAME);
    return 1;
}

void gr_out(struct groups *g, int set, int kind, const char *name)
{
    int i = gr_find(g, set, kind, name);

    if (i >= 0)
        gr_cut(g, i);
}

void gr_rename(struct groups *g, int kind, const char *was, const char *now)
{
    char from[GR_NAME + 1];

    gr_copy(from, was, GR_NAME);            /* may be one of g's own */
    for (int i = 0; i < g->n; i++)
        if (g->at[i].kind == kind && gr_same(g->at[i].name, from))
            gr_copy(g->at[i].name, now, GR_NAME);
}

void gr_forget(struct groups *g, int kind, const char *name)
{
    char gone[GR_NAME + 1];

    gr_copy(gone, name, GR_NAME);           /* may be one of g's own */
    for (int i = g->n - 1; i >= 0; i--)
        if (g->at[i].set < GR_SETS && g->at[i].kind == kind && gr_same(g->at[i].name, gone))
            gr_cut(g, i);
}

int gr_new(struct groups *g, const char *name)
{
    if (g->sets >= GR_SETS)
        return 0;
    gr_copy(g->name[g->sets], name, LOOK_NAME);
    return g->sets++;
}

void gr_drop(struct groups *g, int set)
{
    if (set < 1 || set >= g->sets)
        return;
    for (int i = g->n - 1; i >= 0; i--)
        if (g->at[i].set == set)
            gr_cut(g, i);
        else if (g->at[i].set > set && g->at[i].set < GR_SETS)
            g->at[i].set--;
    for (int i = set; i + 1 < g->sets; i++)
        gr_copy(g->name[i], g->name[i + 1], LOOK_NAME);
    gr_copy(g->name[--g->sets], "", LOOK_NAME);
}

/* ---- the lines ---- */
static const char *const gr_kinds[GK_COUNT] = {"Recipe: ", "Film: ", "Mono: ", "Mode: "};
#define GR_GROUP "# Group "

static const char *gr_tag(int set)
{
    return set == 0 ? "# Favourites" : set == GR_GONE ? "# Off the lists" : set == GR_EDITED ? "# Edited films" : GR_GROUP;
}

static void gr_add(char *out, u32 *at, const char *t)
{
    while (*t)
        out[(*at)++] = *t++;
}

u32 gr_line(const struct groups *g, int set, char *out)
{
    u32 at = 0;
    int some = set > 0 && set < g->sets;    /* a group of their own is kept empty too */

    gr_add(out, &at, gr_tag(set));
    if (some)
        gr_add(out, &at, g->name[set]);
    for (int i = 0; i < g->n; i++)
        if (g->at[i].set == set) {
            some = 1;
            out[at++] = '\t';
            gr_add(out, &at, gr_kinds[g->at[i].kind]);
            gr_add(out, &at, g->at[i].name);
        }
    out[at] = 0;
    return some ? at : 0;
}

static const u8 *gr_past(const u8 *p, const u8 *e, const char *w)   /* behind w, 0 - not there */
{
    while (*w)
        if (p >= e || *p++ != (u8)*w++)
            return 0;
    return p;
}

/* p .. e as a name a drawing can show: its length, 0 - none */
static int gr_word(const u8 *p, const u8 *e, char *out, int cap)
{
    int n = 0;

    for (; p < e && n < cap; p++)
        out[n++] = *p < 32 || *p > 126 || *p == '@' ? '?' : (char)*p;
    while (n && out[n - 1] == ' ')
        n--;
    for (int i = n; i <= cap; i++)
        out[i] = 0;
    return p == e ? n : 0;
}

int gr_read(struct groups *g, const u8 *p, const u8 *e)
{
    static const u8 fixed[3] = {0, GR_GONE, GR_EDITED};
    const u8 *q, *cell = p;
    char name[GR_NAME + 1];
    int set = -1;

    while (cell < e && *cell != '\t')
        cell++;
    for (int i = 0; i < 3; i++)
        if ((q = gr_past(p, cell, gr_tag(fixed[i]))) != 0 && q == cell)
            set = fixed[i];
    if (set < 0) {
        char own[LOOK_NAME + 1];

        q = gr_past(p, cell, GR_GROUP);
        if (!q)
            return 0;
        if (!gr_word(q, cell, own, LOOK_NAME) || !(set = gr_new(g, own)))
            return 1;                       /* ours, but no name, or one too many */
    }
    while (cell < e) {
        p = ++cell;
        while (cell < e && *cell != '\t')
            cell++;
        for (int k = 0; k < GK_COUNT; k++)
            if ((q = gr_past(p, cell, gr_kinds[k])) != 0 && gr_word(q, cell, name, GR_NAME))
                gr_put(g, set, k, name);
    }
    return 1;
}
