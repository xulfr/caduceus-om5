/* Studio's library list: see liblist.h */
#include "liblist.h"

const unsigned char *lib_stock_mode, *lib_stock_hidden;
int lib_no_art;
int lib_split, lib_raw;
const unsigned char *lib_film_row, *lib_mono_gone;
const char *(*lib_name_of)(int item);
const short *lib_group;
int lib_group_n = -1;

int lib_film_at = -1;
const unsigned char *lib_bw;

/* The dial's lists from left to right: their number. Without the strip Camera holds the ART filters too, and Add is one of them */
static int dial_lists(signed char t[LIB_TABS_ALL])
{
    int n = 0;

    t[n++] = LT_COLOUR;
    if (lib_film_at >= 0 && !lib_film_row)
        t[n++] = LT_FILM;
    t[n++] = LT_MONO;
    if (lib_raw)
        return n;
    t[n++] = LT_CAMERA;
    if (lib_split && !lib_no_art)
        t[n++] = LT_ART;
    if (!lib_split)
        t[n++] = LT_ADD;
    return n;
}

int lib_tab_count(void)
{
    signed char t[LIB_TABS_ALL];

    return dial_lists(t);
}

int lib_tab_at(int place)
{
    signed char t[LIB_TABS_ALL];
    int n = dial_lists(t);

    return t[place < 0 ? 0 : place >= n ? n - 1 : place];
}

int lib_tab_place(int t)
{
    for (int i = 0; i < lib_tab_count(); i++)
        if (lib_tab_at(i) == t)
            return i;
    return 0;
}

int lib_tab_next(int t, int dir)
{
    int n = lib_tab_count();
    return lib_tab_at((lib_tab_place(t) + (dir > 0 ? 1 : -1) + n) % n);
}

static void lib_put(struct lib_list *l, int item)
{
    if (l->n < LIB_ROWS)
        l->row[l->n++] = (short)item;
}

static int lib_stock_art(int k)
{
    return lib_stock_mode && lib_mode_art(lib_stock_mode[k]);
}

int lib_tab_of(int item, int adds, int colours)
{
    if (lib_split && LR_IS_MODE(item) && lib_stock_art(LR_MODE_INDEX(item)))
        return LT_ART;
    if (item == LR_STOCK || LR_IS_MODE(item))
        return LT_STOCK;
    if (item == LR_NEW_MONO)
        return LT_MONO;
    if (item < 0)
        return LT_COLOUR;
    if (item < colours && lib_film_row && lib_film_row[item])
        return lib_film_row[item] != LF_FILM ? LT_ADD : lib_bw && lib_bw[item] ? LT_MONO : LT_COLOUR;
    if (item < adds)
        return lib_film_at >= 0 && item >= lib_film_at ? LT_FILM : LT_ADD;
    if (item >= colours && (item < colours + MONO_PRESETS || (lib_mono_gone && lib_mono_gone[item - colours - MONO_PRESETS])))
        return LT_ADD;
    return item < colours && !(lib_bw && lib_bw[item]) ? LT_COLOUR : LT_MONO;
}

int lib_line_place(int index, int adds, int n)
{
    return index < 0 ? index : index >= adds ? index - adds : index + n - adds;
}

int lib_line_at(int place, int adds, int n)
{
    return lib_line_place(place, n - adds, n);
}

/* One kind's recipes, those with this mark as a favourite. film: of the colour ones, those on a black and white film (1) or the others */
static void lib_kind_rows(struct lib_list *l, const struct lib_kind *k, int first, int fav, int film)
{
    for (int i = k->looks; i < k->n; i++)
        if ((lib_film_row ? fav : (k->fav[i] != 0) == fav) && (film < 0 || !lib_film_row || !lib_film_row[i]) &&
            (film >= 0 ? (lib_bw && lib_bw[i]) == film : !(lib_mono_gone && lib_mono_gone[i - k->looks])))
            lib_put(l, first + i);
}

/* -1, 0, 1 as strcmp, capitals as small letters */
static int lib_order(const char *a, const char *b)
{
    for (;; a++, b++) {
        int p = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, q = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;

        if (p != q)
            return p < q ? -1 : 1;
        if (!p)
            return 0;
    }
}

int lib_order_of(int a, int b)
{
    return lib_order(lib_name_of(a), lib_name_of(b));
}

/* The films and the recipes with a film of their own of one kind, from A to Z */
static void lib_films(struct lib_list *l, int n, int bw)
{
    int from = l->n;

    for (int i = 0; i < n; i++) {
        if (lib_film_row[i] != LF_FILM || (lib_bw && lib_bw[i]) != bw)
            continue;
        lib_put(l, i);
        for (int k = l->n - 1; k > from && lib_order_of(l->row[k - 1], l->row[k]) > 0; k--) {
            short t = l->row[k];

            l->row[k] = l->row[k - 1];
            l->row[k - 1] = t;
        }
    }
}

void lib_build(struct lib_list *l, int tab, const struct lib_kind *colour, const struct lib_kind *mono, int stocks)
{
    l->n = 0;
    l->tab = tab < 0 || tab >= LIB_TABS_ALL || (tab == LT_ART && !lib_split) ? LT_COLOUR : tab;
    if (l->tab == LT_FILM) {
        for (int i = lib_film_at; i >= 0 && i < colour->looks; i++)
            lib_put(l, i);
        return;
    }
    if (lib_group_n >= 0 && l->tab != LT_ADD) {
        for (int i = 0; i < lib_group_n; i++)
            lib_put(l, lib_group[i]);
        return;
    }
    if (l->tab == LT_ADD) {                 /* what was taken off the lists, then another camera's looks */
        for (int i = 0; lib_film_row && i < colour->n; i++)
            if (lib_film_row[i] == LF_GONE)
                lib_put(l, i);
        for (int i = mono->looks; lib_mono_gone && i < mono->n; i++)
            if (lib_mono_gone[i - mono->looks])
                lib_put(l, colour->n + i);
        for (int i = 0; !lib_split && i < mono->looks; i++)     /* the panels before the strip alone */
            lib_put(l, colour->n + i);
        for (int i = 0; i < (lib_film_at >= 0 ? lib_film_at : colour->looks); i++)
            lib_put(l, i);
        return;
    }
    if (l->tab >= LT_STOCK) {
        for (int art = 0; art <= 1; art++)  /* the picture modes, then the ART filters */
            for (int k = 0; k < stocks && k < LIB_STOCK_MAX; k++)
                if (lib_stock_art(k) == art && !(lib_split && art != (l->tab == LT_ART)) && lib_stock_mode && lib_mode_named(lib_stock_mode[k]) &&
                    !(lib_stock_hidden && lib_stock_hidden[k]))
                    lib_put(l, LR_MODE(k));
        if (!lib_split)
            lib_put(l, LR_STOCK);
        return;
    }
    if (l->tab == LT_COLOUR) {
        if (!lib_raw)
            lib_put(l, LR_NEW);
        for (int fav = 1; fav >= 0; fav--)      /* favourites first */
            lib_kind_rows(l, colour, 0, fav, 0);
    } else {
        if (!lib_raw)
            lib_put(l, LR_NEW_MONO);
        for (int fav = 1; fav >= 0; fav--) {
            lib_kind_rows(l, mono, colour->n, fav, -1);
            lib_kind_rows(l, colour, 0, fav, 1);
        }
    }
    if (lib_film_row)
        lib_films(l, colour->n, l->tab == LT_MONO);
    if (!lib_split)
        lib_put(l, LR_SETTINGS);              /* Studio's own settings (R4-6): the last frame */
}

int lib_selectable(int item)
{
    return item >= 0 || item == LR_NEW || item == LR_NEW_MONO || item == LR_STOCK || item == LR_SETTINGS || LR_IS_MODE(item);
}

/* The camera's picture modes by their UI number (OM-5 Mark II 1.1: the stock list of setting 111, the names its UI
 * strings give them in English; omkit core docs, imaging.md). Variants of an ART filter share a colour */
static const struct {
    unsigned char mode;
    const char *name;
    unsigned rgb;
} lib_modes[] = {
    {7, "i-Enhance", 0x3f8fd0}, {0, "Vivid", 0xd8503a}, {1, "Natural", 0x8fae6a}, {2, "Muted", 0x8f9590},
    {5, "Portrait", 0xd9a07f}, {3, "Monotone", 0xb8b8b2}, {6, "Custom", 0x6f7f9a}, {20, "e-Portrait", 0xe3b394},
    {28, "Underwater", 0x2f8f9f}, {21, "Color Creator", 0xc06fb0},
    {29, "Pop Art I", 0xe8483f}, {30, "Pop Art II", 0xe8483f}, {9, "Soft Focus", 0xe8c9d2},
    {31, "Pale & Light Color I", 0xc9d9e8}, {32, "Pale & Light Color II", 0xc9d9e8}, {11, "Light Tone", 0xd8d2b8},
    {33, "Grainy Film I", 0x6a6a66}, {34, "Grainy Film II", 0x6a6a66}, {35, "Pin Hole I", 0x7a6248},
    {36, "Pin Hole II", 0x7a6248}, {37, "Pin Hole III", 0x7a6248}, {38, "Diorama I", 0x5fb05a},
    {39, "Diorama II", 0x5fb05a}, {40, "Cross Process I", 0x9fc24a}, {41, "Cross Process II", 0x9fc24a},
    {16, "Gentle Sepia", 0xb08a5c}, {42, "Dramatic Tone I", 0x5a4f6a}, {43, "Dramatic Tone II", 0x5a4f6a},
    {44, "Key Line I", 0x2f2f2f}, {45, "Key Line II", 0x2f2f2f}, {46, "Watercolor I", 0x8fc0d8},
    {47, "Watercolor II", 0x8fc0d8}, {48, "Vintage I", 0xb89a6a}, {49, "Vintage II", 0xb89a6a},
    {50, "Vintage III", 0xb89a6a}, {51, "Partial Color I", 0xd04a4a}, {52, "Partial Color II", 0xd04a4a},
    {53, "Partial Color III", 0xd04a4a}, {61, "Bleach Bypass I", 0x7f8a86}, {62, "Bleach Bypass II", 0x7f8a86},
    {63, "Instant Film", 0xd8c08a},
};
#define LIB_MODES (int)(sizeof(lib_modes) / sizeof(lib_modes[0]))
#define LIB_FIRST_ART 10                    /* lib_modes: Pop Art I onwards */

static int lib_mode_at(unsigned m)
{
    for (int i = 0; i < LIB_MODES; i++)
        if (lib_modes[i].mode == m)
            return i;
    return -1;
}

const char *lib_mode_name(unsigned m)
{
    int i = lib_mode_at(m);
    return i < 0 ? 0 : lib_modes[i].name;
}

int lib_mode_art(unsigned m)
{
    return lib_mode_at(m) >= LIB_FIRST_ART;
}

int lib_mode_named(unsigned m)
{
    return lib_mode_at(m) >= 0;
}

int lib_family(unsigned m, char *out, int cap)
{
    const char *name = lib_mode_name(m);
    int n = 0, v = 0;
    if (!name)
        name = "";
    while (name[n])
        n++;
    if (lib_mode_art(m)) {                  /* a trailing " I", " II" or " III" */
        int e = n;
        while (e > 0 && name[e - 1] == 'I')
            e--;
        if (e < n && e > 0 && name[e - 1] == ' ' && n - e <= 3) {
            v = n - e;
            n = e - 1;
        }
    }
    int i = 0;
    for (; i < n && i < cap - 1; i++)
        out[i] = name[i];
    if (cap > 0)
        out[i] = 0;
    return v;
}

unsigned lib_mode_rgb(unsigned m)
{
    int i = lib_mode_at(m);
    return i < 0 ? 0x8f9590u : lib_modes[i].rgb;
}

int lib_find(const struct lib_list *l, int item)
{
    for (int r = 0; r < l->n; r++)
        if (l->row[r] == item)
            return r;
    return -1;
}

int lib_step(const struct lib_list *l, int row, int delta)
{
    int n=l->n, selectable=0;
    if(n==0)return 0;
    if(row<0 || row>=n)row=0;
    if(!delta)return row;
    for(int r=0;r<n;r++)selectable+=lib_selectable(l->row[r]);
    if(!selectable)return row;

    /* Start at the nearest selectable row in the direction of travel. Reducing the
     * remainder after this first step also handles a heading as the initial cursor. */
    int dir=delta<0?-1:1;
    do{row=(row+n+dir)%n;}while(!lib_selectable(l->row[row]));
    delta=(delta-dir)%selectable;
    while(delta){
        row=(row+n+dir)%n;
        if(lib_selectable(l->row[row]))delta-=dir;
    }
    return row;
}
