/* The recipe file: see recfile.h */
#include "recfile.h"
#include "photonote.h"
#include "lookbank.h"
#include "film.h"
#include "photocol.h"

#define RF_LINE (10 + 3 + PN_LINE + 2)      /* the save, the mark, the line, CR LF */
#define RF_MIX (2 + PN_Z85(MIX_BYTES + 2) + 2)
#define FILM_TAG "# Film "
#define CAME_TAG "# As it came "
#define RF_FILMS (FILM_CARRY * (7 + LOOK_NAME + 2 + 2 + 8) + FILM_POOL / 4 * 5)
#define RF_MAX (128 + STUDIO_COPIES * (RF_LINE + RF_MIX) + MONO_COPIES * RF_LINE + RF_FILMS + GR_LINE + \
                (GR_SETS + 2) * (16 + LOOK_NAME) + FILM_CARRY * (16 + RF_LINE))
#define RF_LENT (PC_NODES * (sizeof(struct pc_node) + sizeof(struct pc_lut)) + 8192)      /* a photo's (photoshow.h), and a film's file */
static u32 rec_buf32[((RF_MAX > RF_LENT ? RF_MAX : RF_LENT) + 3) / 4];
u8 *const rec_buf = (u8 *)rec_buf32;
const u32 REC_BUF_SIZE = sizeof(rec_buf32);
u32 rec_uses;
static u32 rec_lent;                        /* bytes at the end, in whole cache lines */

void *rec_spare(u32 n)
{
    rec_lent = (n + 63) & ~63u;
    if (rec_lent + 64 > sizeof(rec_buf32))
        rec_lent = 0;
    return rec_lent ? (void *)(((uptr)rec_buf + sizeof(rec_buf32) - rec_lent) & ~(uptr)63) : 0;
}

void rec_used(u32 n)
{
    if (rec_lent && n + rec_lent + 64 > sizeof(rec_buf32))
        rec_uses++;
}

int (*rec_absent)(const char *path);

/* What the card had when the libraries were read or last written */
static struct {
    u32 save, top;                          /* the file's save number; that of a later safety copy whose recipes came back */
    u32 sum, len;                           /* RECIPES.TXT's bytes; 0, 0 no such file */
    u8 bak_first;                           /* RECIPES.BAK is the older or damaged one: write it first (else it is the only whole) */
    u8 ours;                                /* what is in RECIPES.TXT now is what a write that failed left of it */
    u8 replaced;                            /* the file is a computer's: RECIPES.BAK may have newer recipes */
    u8 hurt;                                /* recipes_damaged */
    u8 kept;                                /* 1 - the copy of it is on the card; 2 - there is no name for one */
    u8 owed, answer;                        /* it has: they are asked about (D331). This save carries the answer */
} rf;

int rec_load(const omk_api *api, omk_mod *m, const char *path, u8 *buf, u32 cap)
{
    omk_file *f;
    u8 extra;

    if (rec_absent && rec_absent(path))
        return 0;
    f = api->file_open(m, path, "r");
    if (!f)
        return 0;
    u32 n = api->file_read(f, buf, cap), tail = n == cap ? api->file_read(f, &extra, 1) : 0;
    if (buf == rec_buf)
        rec_used(n);
    api->file_close(f);
    return tail ? -1 : (int)n;
}

static u32 back32[1024];                    /* 4 KB at a time (D190); only the core task saves */

int rec_store(const omk_api *api, omk_mod *m, const char *path, const u8 *buf, u32 n)
{
    omk_file *f = api->file_open(m, path, "w");
    const u8 *back = (const u8 *)back32;

    if (!f)
        return 0;
    u32 w = api->file_write(f, buf, n);
    api->file_close(f);
    if (w != n || !(f = api->file_open(m, path, "r")))
        return 0;
    u32 at = 0, got;
    while ((got = api->file_read(f, back32, sizeof(back32))) > 0) {
        for (u32 i = 0; i < got; i++)
            if (at + i >= n || back[i] != buf[at + i]) {
                api->file_close(f);
                return 0;
            }
        at += got;
    }
    api->file_close(f);
    return at == n;
}

static u32 rf_sum(u32 h, const u8 *p, u32 n)    /* FNV-1a: only says whether a file is the one read before */
{
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}
#define RF_SUM0 2166136261u

/* 1 - RECIPES.TXT is still what was read or written last */
static int rf_same(const omk_api *api, omk_mod *m)
{
    omk_file *f = rf.ours ? 0 : api->file_open(m, RF_FILE, "r");
    u32 h = RF_SUM0, len = 0, got;

    if (rf.ours)
        return 1;
    if (!f)
        return !rf.len;
    while ((got = api->file_read(f, back32, sizeof(back32))) > 0) {
        h = rf_sum(h, (const u8 *)back32, got);
        len += got;
    }
    api->file_close(f);
    return len == rf.len && (!len || h == rf.sum);
}

/* ---- a file that cannot be read in full ---- */
static char kept_txt[] = "DAMAGED1.TXT";
#define KEPT_DIGIT 7
#define KEPT_MAX 9

int recipes_damaged(void)
{
    return rf.hurt;
}

const char *recipes_kept_name(void)
{
    return kept_txt;
}

/* The name for the copy of RECIPES.TXT (rf.sum, rf.len): the file that is one already, else the first free. 0 - none */
static int kept_find(const omk_api *api, omk_mod *m)
{
    for (int i = 1; i <= KEPT_MAX; i++) {
        omk_file *f;
        u32 h = RF_SUM0, len = 0, got;

        kept_txt[KEPT_DIGIT] = (char)('0' + i);
        f = rec_absent && rec_absent(kept_txt) ? 0 : api->file_open(m, kept_txt, "r");
        if (!f)
            return 1;
        while ((got = api->file_read(f, back32, sizeof(back32))) > 0) {
            h = rf_sum(h, (const u8 *)back32, got);
            len += got;
        }
        api->file_close(f);
        if (len == rf.len && h == rf.sum) {
            rf.kept = 1;
            return 1;
        }
        /* what a save cut short left of this very copy is a file of its own: the next name */
    }
    rf.kept = 2;
    if (api->log)
        api->log(m, OMK_LOG_WARN, "recipes: %s is damaged and nine others are kept already: read only", RF_FILE);
    return 0;
}

/* The copy, before anything is written over the file. Uses rec_buf */
static int kept_store(const omk_api *api, omk_mod *m)
{
    int n;

    if (!rf.hurt || rf.kept)
        return rf.kept != 2;
    n = rec_load(api, m, RF_FILE, rec_buf, REC_BUF);
    if (n <= 0 || (u32)n != rf.len || rf_sum(RF_SUM0, rec_buf, (u32)n) != rf.sum ||
        !rec_store(api, m, kept_txt, rec_buf, (u32)n))
        return 0;
    rf.kept = 1;
    if (api->log)
        api->log(m, OMK_LOG_WARN, "recipes: %s, not read in full, kept as %s", RF_FILE, kept_txt);
    return 1;
}

/* ---- names ---- */
static int name_same(const char *a, const char *b)
{
    int i = 0;

    while (i < LOOK_NAME && a[i] && a[i] == b[i])
        i++;
    return i == LOOK_NAME || a[i] == b[i];
}

void recipe_name(char out[LOOK_NAME + 1], const char *from, int (*used)(const char *name, void *ctx), void *ctx)
{
    int len = 0, cut, i;

    while (len < LOOK_NAME && from[len])
        len++;
    while (len && from[len - 1] == ' ')
        len--;
    for (i = 0; i <= LOOK_NAME; i++)
        out[i] = i < len ? from[i] : 0;
    if (len && !used(out, ctx))
        return;
    for (int n = 2; n < 1000; n++) {
        int digits = n < 10 ? 1 : n < 100 ? 2 : 3, v = n;

        cut = len > LOOK_NAME - 1 - digits ? LOOK_NAME - 1 - digits : len;
        while (cut && from[cut - 1] == ' ')
            cut--;
        for (i = 0; i <= LOOK_NAME; i++)
            out[i] = i < cut ? from[i] : 0;
        out[cut] = ' ';
        for (i = digits; i; i--, v /= 10)
            out[cut + i] = (char)('0' + v % 10);
        if (!used(out, ctx))
            return;
    }
}

static int colour_used(const char *n, void *ctx)
{
    const struct studio_archive *a = ctx;

    for (u32 i = 0; i < a->count; i++)
        if (name_same(a->copies[i].look.name, n))
            return 1;
    return 0;
}

static int mono_used(const char *n, void *ctx)
{
    const struct mono_archive *a = ctx;

    for (u32 i = 0; i < a->count; i++)
        if (name_same(a->copies[i].name, n))
            return 1;
    return 0;
}

/* ---- reading ---- */
struct rf_item {
    int kind;                               /* 0 none, 1 colour, 2 black and white */
    int fav;
    struct studio_copy c;
    struct studio_blend b;
    struct mono_look l;
};
struct rf_scan {
    const u8 *b;
    u32 n, at;
    int head, format, end;                  /* the first line is ours; its format; the last line's number, -1 none */
    u32 save;
    int good, bad, bare;                    /* bare: recipes whose + line could not be read */
    struct studio_archive *to;              /* the groups and the recipes as they came go in there; 0 passed over */
    int films, over;                        /* 1 - the films in it are taken over; those that found no room */
};

static int rf_word(const u8 **p, const u8 *e, const char *w)
{
    const u8 *q = *p;

    while (*w && q < e && *q == (u8)*w)
        q++, w++;
    if (*w)
        return 0;
    *p = q;
    return 1;
}

static int rf_num(const u8 **p, const u8 *e, u32 *v)
{
    const u8 *q = *p;

    for (*v = 0; *p < e && **p >= '0' && **p <= '9' && *p - q < 9; (*p)++)
        *v = 10 * *v + (u32)(**p - '0');
    return *p > q;
}

/* "Caduceus-BW Name: code": the ten camera settings and the effects, a byte each */
#define BW_TAG "Caduceus-BW "
static int bw_read(const u8 *p, const u8 *e, struct mono_look *l)
{
    u8 code[2 + 64];
    const u8 *name, *c;
    u32 len, size;

    for (u32 i = 0; i < sizeof(*l); i++)
        ((u8 *)l)[i] = 0;
    if (!rf_word(&p, e, BW_TAG))
        return 0;
    for (name = p, c = e; c > p && c[-1] != ' '; c--)
        ;
    if (c < p + 2 || c[-2] != ':' || (len = (u32)(c - 2 - p)) > LOOK_NAME)
        return 0;
    size = pn_unz85((const char *)c, (u32)(e - c), code, sizeof(code));
    if (size < 2 + MONO_CELLS || pn_sum((const char *)name, len, code, size) != ((u32)code[0] << 8 | code[1]))
        return 0;
    for (u32 i = 0; i < len; i++)
        l->name[i] = name[i] == '@' ? '?' : (char)name[i];
    for (u32 i = 0; i < MC_COUNT && i + 2 < size; i++)
        l->v[i] = (signed char)code[2 + i];
    return mono_valid(l);
}

/* "Name: code" of a film (after FILM_TAG): film_carry's answer */
static int film_read(const u8 *p, const u8 *e)
{
    static u8 code[2 + FILM_PACKED];
    const u8 *c = e;
    u32 len, size;

    while (c > p && c[-1] != ' ')
        c--;
    if (c < p + 3 || c[-2] != ':' || (len = (u32)(c - 2 - p)) > LOOK_NAME)
        return 0;
    size = pn_unz85((const char *)c, (u32)(e - c), code, sizeof(code));
    if (size < 3 || pn_sum((const char *)p, len, code, size) != ((u32)code[0] << 8 | code[1]))
        return 0;
    return film_carry((const char *)p, len, code + 2, size - 2);
}

/* "Caduceus Name: code" into c: 1, 0 - not one */
static int colour_read(const u8 *p, const u8 *e, struct studio_copy *c)
{
    static struct pn_note note;             /* static: the core task's stack */
    static struct recipe r;

    if (e - p <= 9 || !pn_ours(p) || !pn_read((const char *)p, (u32)(e - p), &note) || !note.name[0])
        return 0;
    pn_recipe(&note, &r);
    for (u32 i = 0; i < LOOK_NAME; i++)
        if (r.look.name[i] == '@')          /* a display command on the camera */
            r.look.name[i] = '?';
    copy_of(c, &r);
    return copy_valid(c);
}

/* The next recipe, with its + line: 1; 0 - the end */
static int rf_next(struct rf_scan *s, struct rf_item *t)
{
    static u8 mix[MIX_BYTES + 2 + 64];      /* static: the core task's stack */

    t->kind = 0;
    for (;;) {
        u32 from = s->at, v;
        const u8 *p = s->b + from, *e;

        while (s->at < s->n && s->b[s->at] != '\n' && s->b[s->at] != '\r')
            s->at++;
        e = s->b + s->at;
        while (e > p && e[-1] == ' ')
            e--;
        if (e > p && *p != '+' && *p != '#' && t->kind) {   /* the next one's line: read again */
            s->at = from;
            return 1;
        }
        if (s->at >= s->n && e == p)
            return t->kind != 0;
        while (s->at < s->n && (s->b[s->at] == '\n' || s->b[s->at] == '\r'))
            s->at++;
        if (from == 0)
            rf_word(&p, e, "\xef\xbb\xbf");
        if (e == p)
            continue;
        if (*p == '#') {
            if (rf_word(&p, e, "# Caduceus recipes ") && rf_num(&p, e, &v)) {
                s->head = 1;
                s->format = (int)v;
                if (rf_word(&p, e, ", save "))
                    rf_num(&p, e, &s->save);
            } else if (rf_word(&p, e, "# End: ") && rf_num(&p, e, &v))
                s->end = (int)v;
            else if (s->films && rf_word(&p, e, FILM_TAG)) {
                int got = film_read(p, e);

                s->bad += !got;
                s->over += got < 0;
            } else if (s->to && rf_word(&p, e, CAME_TAG)) {
                if (s->to->came_n < FILM_CARRY) {
                    int got = colour_read(p, e, &s->to->came[s->to->came_n]);

                    s->to->came_n += got;
                    s->bad += !got;
                }
            } else if (s->to)
                gr_read(&s->to->gr, p, e);
            continue;
        }
        if (*p == '+') {
            u32 size;

            p++;
            while (p < e && *p == ' ')
                p++;
            size = t->kind == 1 ? pn_unz85((const char *)p, (u32)(e - p), mix, sizeof(mix)) : 0;
            /* a damaged or unknown one: the recipe is whole without it, and opens as its values */
            if (size > 2 && pn_sum("", 0, mix, size) == ((u32)mix[0] << 8 | mix[1]))
                blend_get(mix + 2, size - 2, &t->b);
            s->bare += t->kind == 1 && !t->b.on;
            continue;
        }
        rf_num(&p, e, &v);
        t->fav = rf_word(&p, e, "*");
        while (p < e && *p == ' ')
            p++;
        for (u32 i = 0; i < sizeof(t->b); i++)
            ((u8 *)&t->b)[i] = 0;
        if (bw_read(p, e, &t->l)) {
            t->l.saved = v;
            t->kind = 2;
        } else if (colour_read(p, e, &t->c)) {
            t->c.saved = v;
            t->kind = 1;
        }
        if (t->kind)
            s->good++;
        else
            s->bad++;
        if (s->good + s->bad > 9999)        /* no file of ours */
            return 0;
    }
}

static void rf_scan_of(struct rf_scan *s, const u8 *b, u32 n)
{
    for (u32 i = 0; i < sizeof(*s); i++)
        ((u8 *)s)[i] = 0;
    s->b = b;
    s->n = n;
    s->end = -1;
}

/* A file cut short has no last line; lines added by hand make more than it says. A list of lines alone (photos' recipes in
 * a text file) has neither the first nor the last */
static int rf_whole(const struct rf_scan *s)
{
    return !s->bad && (s->head ? s->end >= 0 && s->good >= s->end : s->good > 0);
}

static void rf_clear(struct studio_archive *colour, struct mono_archive *mono)
{
    for (u32 i = 0; i < sizeof(*colour); i++)
        ((u8 *)colour)[i] = 0;
    for (u32 i = 0; i < sizeof(*mono); i++)
        ((u8 *)mono)[i] = 0;
    gr_clear(&colour->gr);
}

/* The * of a recipe's line says whether it is a favourite, the line of Favourites where in the order; what has no * of its own, a film
 * or a mode, is in that line alone. Names of recipes that are gone go from the groups here */
static void rf_groups(struct studio_archive *a, const struct mono_archive *mono)
{
    struct groups *g = &a->gr;

    for (u32 k = a->came_n; k-- > 0;)       /* of a recipe that a computer has taken out or named anew */
        if (!colour_used(a->came[k].look.name, a)) {
            a->came_n--;
            for (u32 i = k; i < a->came_n; i++)
                a->came[i] = a->came[i + 1];
        }
    for (int i = 0; i < g->n;)
        if (g->at[i].set < GR_SETS && ((g->at[i].kind == GK_RECIPE && !colour_used(g->at[i].name, a)) ||
                                       (g->at[i].kind == GK_MONO && !mono_used(g->at[i].name, (void *)mono))))
            gr_forget(g, g->at[i].kind, g->at[i].name);
        else
            i++;
    for (u32 i = 0; i < a->count; i++) {
        const char *n = a->copies[i].look.name;

        if (!a->fav[i]) {
            gr_out(g, 0, GK_RECIPE, n);
            if (gr_find(g, GR_EDITED, GK_FILM, n) >= 0)
                gr_out(g, 0, GK_FILM, n);
        } else if (gr_find(g, 0, GK_FILM, n) < 0)
            gr_put(g, 0, GK_RECIPE, n);
    }
    for (u32 i = 0; i < mono->count; i++)
        if (!mono->fav[MONO_PRESETS + i])
            gr_out(g, 0, GK_MONO, mono->copies[i].name);
        else
            gr_put(g, 0, GK_MONO, mono->copies[i].name);
}

/* t behind the libraries' recipes, a name in use with a number. 0 - no room */
static int rf_add(const struct rf_item *t, struct studio_archive *colour, struct mono_archive *mono)
{
    char name[LOOK_NAME + 1];

    if (t->kind == 1) {
        u32 i = colour->count;

        if (i >= STUDIO_COPIES)
            return 0;
        recipe_name(name, t->c.look.name, colour_used, colour);
        colour->copies[i] = t->c;
        colour->blends[i] = t->b;
        colour->fav[i] = (u8)t->fav;
        for (int j = 0; j <= LOOK_NAME; j++)
            colour->copies[i].look.name[j] = name[j];
        colour->count++;
    } else {
        u32 i = mono->count;

        if (i >= MONO_COPIES)
            return 0;
        recipe_name(name, t->l.name, mono_used, mono);
        mono->copies[i] = t->l;
        mono->fav[MONO_PRESETS + i] = (u8)t->fav;
        for (int j = 0; j <= LOOK_NAME; j++)
            mono->copies[i].name[j] = name[j];
        mono->count++;
    }
    return 1;
}

static struct rf_item item;

/* n bytes of rec_buf into the libraries: the scan says how they are; the number that found no room */
static int rf_take(struct rf_scan *s, u32 n, struct studio_archive *colour, struct mono_archive *mono)
{
    int over = 0;

    rf_clear(colour, mono);
    film_carry_none();
    rf_scan_of(s, rec_buf, n);
    s->films = 1;
    s->to = colour;
    while (rf_next(s, &item))
        over += !rf_add(&item, colour, mono);
    rf_groups(colour, mono);
    return over + s->over;
}

static void rf_starters(struct studio_archive *colour, struct mono_archive *mono)
{
    static struct recipe r;

    rf_clear(colour, mono);
    film_carry_none();
    for (int i = 0; i < BANK_STARTERS && i < STUDIO_COPIES; i++) {
        bank_starter(i, &r);
        copy_of(&colour->copies[colour->count++], &r);
    }
    for (int i = 0; i < MONO_PRESETS && i < MONO_COPIES; i++)
        mono->copies[mono->count++] = mono_presets[i];
}

/* RECIPES.BAK's bytes are the ones in rec_buf */
static int rf_bak_same(const omk_api *api, omk_mod *m, u32 n)
{
    omk_file *f = rec_absent && rec_absent(RF_BAK) ? 0 : api->file_open(m, RF_BAK, "r");
    const u8 *b = (const u8 *)back32;
    u32 at = 0, got, i;
    int same = f != 0;

    if (!f)
        return 0;
    while (same && (got = api->file_read(f, back32, sizeof(back32))) > 0) {
        for (i = 0; i < got && at + i < n && b[i] == rec_buf[at + i]; i++)
            ;
        same = i == got;
        at += got;
    }
    api->file_close(f);
    return same && at == n;
}

static void rf_say(const omk_api *api, omk_mod *m, int warn, const char *what, const struct rf_scan *s)
{
    if (api->log)
        api->log(m, warn ? OMK_LOG_WARN : OMK_LOG_INFO, "recipes: %s: %d recipes, %d lines not read, save %u", what,
                 s->good, s->bad, s->save);
}

int recipes_read(const omk_api *api, omk_mod *m, struct studio_archive *colour, struct mono_archive *mono)
{
    static struct rf_scan s, bak;
    int n = rec_load(api, m, RF_FILE, rec_buf, REC_BUF), over, there = n, got;

    for (u32 i = 0; i < sizeof(rf); i++)
        ((u8 *)&rf)[i] = 0;
    rf.bak_first = 1;
    if (n > 0) {
        rf.len = (u32)n;
        rf.sum = rf_sum(RF_SUM0, rec_buf, (u32)n);
        over = rf_take(&s, (u32)n, colour, mono);
        rf.save = s.save;
        if (rf_whole(&s) || s.format > RF_FORMAT) {
            if (!rf_bak_same(api, m, (u32)n))
                rf.replaced = !(rec_absent && rec_absent(RF_BAK));
            rf_say(api, m, over || s.format > RF_FORMAT, over ? RF_FILE " (too many: read only)" :
                   s.format > RF_FORMAT ? RF_FILE " (a later version's: read only)" : RF_FILE, &s);
            if (!s.bare || over || s.format > RF_FORMAT)
                return !over && s.format <= RF_FORMAT;
            rf.hurt = 2;
            return kept_find(api, m);
        }
    } else if (n < 0)                       /* longer than any of ours: nobody's to write over */
        s.good = s.bad = 0;
    got = rec_load(api, m, RF_BAK, rec_buf, REC_BUF);
    if (got > 0) {
        over = rf_take(&bak, (u32)got, colour, mono);
        if (rf_whole(&bak) && !over && bak.format <= RF_FORMAT) {
            rf_say(api, m, 1, there ? RF_BAK ", " RF_FILE " is damaged" : RF_BAK ", there is no " RF_FILE, &bak);
            rf.save = bak.save;
            rf.bak_first = 0;               /* the only whole one is not touched before the other is */
            if (n > 0 && ((u32)n > (u32)got || rf_sum(RF_SUM0, rec_buf, (u32)n) != rf.sum)) {   /* else a save of ours cut short */
                rf.hurt = 1;
                return kept_find(api, m);
            }
            return n >= 0;
        }
    }
    if (n > 0 && rec_load(api, m, RF_FILE, rec_buf, REC_BUF) == n) {   /* what can be read of it */
        rf_take(&s, (u32)n, colour, mono);
        rf_say(api, m, 1, RF_FILE " is damaged, and no safety copy: read only", &s);
        if (s.good)
            return 0;
    }
    rf_starters(colour, mono);
    return !there && !got;
}

/* ---- writing ---- */
static void rf_put(u32 *at, const char *t)
{
    while (*t)
        rec_buf[(*at)++] = (u8)*t++;
}

static void rf_putn(u32 *at, u32 v)
{
    char d[10];
    int n = 0;

    do
        d[n++] = (char)('0' + v % 10);
    while (v /= 10);
    while (n)
        rec_buf[(*at)++] = (u8)d[--n];
}

static void rf_mark(u32 *at, u32 saved, int fav)
{
    if (saved)
        rf_putn(at, saved);
    if (fav)
        rec_buf[(*at)++] = '*';
    if (saved || fav)
        rec_buf[(*at)++] = ' ';
}

/* Both libraries as the file's text in rec_buf: its length; 0 - a value out of its range */
static u32 rf_text(const struct studio_archive *colour, const struct mono_archive *mono, u32 save)
{
    static struct pn_note note;
    static struct recipe r;
    static u8 mix[MIX_BYTES + 2 + 4];
    char t[PN_LINE + 1];
    const u8 *bytes;
    const struct film *f;
    u32 at = 0, len;

    rec_used(REC_BUF);
    rf_put(&at, "# Caduceus recipes ");
    rf_putn(&at, film_carried(0, &bytes, &len) ? RF_FORMAT : 1);
    rf_put(&at, ", save ");
    rf_putn(&at, save);
    rf_put(&at, "\r\n");
    for (u32 i = 0; (f = film_carried(i, &bytes, &len)) != 0; i++) {     /* all of them: the recipe in use may be no longer listed */
        static u8 code[2 + FILM_PACKED + 4];
        u32 name = 0, sum;

        while (name < LOOK_NAME && f->name[name])
            name++;
        for (u32 k = 0; k < sizeof(code); k++)
            code[k] = k >= 2 && k < 2 + len ? bytes[k - 2] : 0;
        sum = pn_sum(f->name, name, code, 2 + len);
        code[0] = (u8)(sum >> 8);
        code[1] = (u8)sum;
        rf_put(&at, FILM_TAG);
        rf_put(&at, f->name);
        rf_put(&at, ": ");
        at += pn_z85(code, 2 + len, (char *)rec_buf + at);
        rf_put(&at, "\r\n");
    }
    for (int i = 0; i <= GR_EDITED; i++) {
        u32 n = gr_line(&colour->gr, i, (char *)rec_buf + at);

        at += n;
        if (n)
            rf_put(&at, "\r\n");
    }
    for (u32 i = 0; i < colour->came_n; i++) {
        recipe_of(&r, &colour->came[i]);
        pn_of(&r, &note);
        if (!pn_line(&note, t))
            return 0;
        rf_put(&at, CAME_TAG);
        rf_put(&at, t);
        rf_put(&at, "\r\n");
    }
    for (u32 i = 0; i < colour->count; i++) {
        const struct studio_copy *c = &colour->copies[i];

        rf_mark(&at, c->saved, colour->fav[i]);
        recipe_of(&r, c);
        pn_of(&r, &note);
        if (!copy_valid(c) || !pn_line(&note, t))
            return 0;
        rf_put(&at, t);
        rf_put(&at, "\r\n");
        if (colour->blends[i].on) {
            u32 n = 2 + blend_put(&colour->blends[i], mix + 2), sum;

            for (u32 k = n; k < n + 4 && k < sizeof(mix); k++)
                mix[k] = 0;
            sum = pn_sum("", 0, mix, n);
            mix[0] = (u8)(sum >> 8);
            mix[1] = (u8)sum;
            rf_put(&at, "+ ");
            at += pn_z85(mix, n, (char *)rec_buf + at);
            rf_put(&at, "\r\n");
        }
    }
    for (u32 i = 0; i < mono->count; i++) {
        const struct mono_look *l = &mono->copies[i];
        u8 code[2 + MC_COUNT + 4];
        u32 len = 0, sum;

        if (!mono_valid(l))
            return 0;
        while (len < LOOK_NAME && l->name[len])
            len++;
        for (u32 k = 0; k < sizeof(code); k++)
            code[k] = k >= 2 && k < 2 + MC_COUNT ? (u8)l->v[k - 2] : 0;
        sum = pn_sum(l->name, len, code, 2 + MC_COUNT);
        code[0] = (u8)(sum >> 8);
        code[1] = (u8)sum;
        rf_mark(&at, l->saved, mono->fav[MONO_PRESETS + i]);
        rf_put(&at, BW_TAG);
        rf_put(&at, l->name);
        rf_put(&at, ": ");
        at += pn_z85(code, 2 + MC_COUNT, (char *)rec_buf + at);
        rf_put(&at, "\r\n");
    }
    rf_put(&at, "# End: ");
    rf_putn(&at, colour->count + mono->count);
    rf_put(&at, " recipes\r\n");
    return at;
}

u32 recipes_next(void)
{
    return (rf.top > rf.save ? rf.top : rf.save) + 1;
}

int recipes_write(const omk_api *api, omk_mod *m, const struct studio_archive *colour, const struct mono_archive *mono)
{
    int owed = rf.owed && !rf.answer;
    u32 save = owed ? rf.save : recipes_next(), n;

    rf.answer = 0;                          /* of a save that fails: asked again */
    if (api->card_busy() != 0 || colour->count > STUDIO_COPIES || mono->count > MONO_COPIES || !rf_same(api, m))
        return 0;
    if (!kept_store(api, m))
        return 0;
    n = rf_text(colour, mono, save);
    if (!n || (rf.bak_first && !owed && !rec_store(api, m, RF_BAK, rec_buf, n)))
        return 0;
    if (!rec_store(api, m, RF_FILE, rec_buf, n)) {
        rf.bak_first = 0;                   /* the safety copy is the whole one now: the file first, next time */
        rf.ours = 1;
        return 0;
    }
    rf.ours = rf.hurt = 0;
    rf.len = n;
    rf.sum = rf_sum(RF_SUM0, rec_buf, n);
    if (owed)                               /* the safety copy has the only ones, and they are newer than the file's number */
        return 1;
    rf.save = save;
    if (!rf.bak_first && !rec_store(api, m, RF_BAK, rec_buf, n) && api->log)
        api->log(m, OMK_LOG_WARN, "recipes: %s not written", RF_BAK);      /* the next save starts with it */
    rf.bak_first = 1;
    rf.replaced = rf.owed = 0;
    return 1;
}

/* Recipe t is in the libraries, by its name and values (not the save it was changed in) */
static int rf_there(const struct rf_item *t, const struct studio_archive *colour, const struct mono_archive *mono)
{
    if (t->kind == 1) {
        for (u32 i = 0; i < colour->count; i++)
            if (name_same(colour->copies[i].look.name, t->c.look.name) && copy_same(&colour->copies[i], &t->c))
                return 1;
        return 0;
    }
    for (u32 i = 0; i < mono->count; i++) {
        int k = 0;

        while (k < MC_COUNT && mono->copies[i].v[k] == t->l.v[k])
            k++;
        if (k == MC_COUNT && name_same(mono->copies[i].name, t->l.name))
            return 1;
    }
    return 0;
}

int recipes_newer(const omk_api *api, omk_mod *m, struct studio_archive *colour, struct mono_archive *mono, int answer)
{
    static struct rf_scan s;
    int n, found = 0;

    if (answer < 0) {
        rf.answer = 1;
        return 0;
    }
    if (!rf.replaced || (n = rec_load(api, m, RF_BAK, rec_buf, REC_BUF)) <= 0)
        return rf.owed ? -2 : 0;
    rf_scan_of(&s, rec_buf, (u32)n);
    s.films = answer;                       /* what they are made on comes with them */
    while (rf_next(&s, &item)) {
        u32 saved = item.kind == 1 ? item.c.saved : item.l.saved;

        if (saved <= rf.save || rf_there(&item, colour, mono))
            continue;
        if (answer && !rf_add(&item, colour, mono))
            return -1;
        found++;
    }
    if (s.over)
        return -1;
    if (answer) {
        rf_groups(colour, mono);            /* their stars */
        rf.top = s.save;                    /* the numbers go on from the later of the two */
        rf.answer = 1;
    } else
        rf.owed = found != 0;
    if (found)
        rf.bak_first = 0;                   /* they are nowhere else until the file has them, or is to do without */
    return found;
}
