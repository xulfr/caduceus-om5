/* Studio's library list: see liblist.h */
#include "liblist.h"

const unsigned char *lib_stock_mode, *lib_stock_hidden;
int lib_no_art;
int lib_split;
const u8 *lib_films;
int lib_films_n;

static int film_tab(void)
{
    return lib_split && lib_films;
}

int lib_tab_count(void)
{
    return !lib_split ? LIB_TABS : LIB_TABS_ALL - !film_tab() - !!lib_no_art;     /* Art is the last */
}

int lib_tab_at(int place)
{
    static const signed char with[LIB_TABS_ALL] = {LT_COLOUR, LT_FILM, LT_MONO, LT_CAMERA, LT_ART};

    return film_tab() ? with[place < 0 ? 0 : place >= LIB_TABS_ALL ? LIB_TABS_ALL - 1 : place] : place;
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

static int film_item(int item)
{
    return film_tab() && item >= 0 && item < lib_films_n && lib_films[item];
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

int lib_tab_of(int item, int colours)
{
    if (lib_split && LR_IS_MODE(item) && lib_stock_art(LR_MODE_INDEX(item)))
        return LT_ART;
    if (item == LR_STOCK || LR_IS_MODE(item))
        return LT_STOCK;
    if (item == LR_NEW_MONO)
        return LT_MONO;
    if (item < 0)
        return LT_COLOUR;
    if (film_item(item))
        return LT_FILM;
    return item < colours ? LT_COLOUR : LT_MONO;
}

/* One kind's rows: each look, or the recipe standing in for it, then the recipes of their own; favourites first */
static void lib_kind_rows(struct lib_list *l, const struct lib_kind *k, int first, int film)
{
    short in[LIB_ROWS];                     /* in[look]: the recipe standing in for it, -1 none */
    int looks = k->looks < 0 ? 0 : k->looks > k->n ? k->n : k->looks;
    for (int i = 0; i < looks && i < LIB_ROWS; i++)
        in[i] = -1;
    for (int i = looks; i < k->n; i++) {
        int o = k->origin ? k->origin[i] : 0;
        if (o > 0 && o <= looks && in[o - 1] < 0)
            in[o - 1] = (short)i;
    }
    for (int fav = 1; fav >= 0; fav--) {
        for (int i = 0; i < looks; i++) {
            int j = in[i] >= 0 ? in[i] : i;
            if ((k->fav[j] != 0) == fav && film_item(first + j) == film)
                lib_put(l, first + j);
        }
        for (int i = looks; i < k->n; i++) {
            int o = k->origin ? k->origin[i] : 0;
            if (o > 0 && o <= looks && in[o - 1] == i)
                continue;                   /* drawn in its look's place */
            if ((k->fav[i] != 0) == fav && film_item(first + i) == film)
                lib_put(l, first + i);
        }
    }
}

void lib_build(struct lib_list *l, int tab, const struct lib_kind *colour, const struct lib_kind *mono, int stocks)
{
    l->n = 0;
    l->tab = tab < 0 || tab >= (lib_split ? LIB_TABS_ALL : LIB_TABS) || (tab == LT_FILM && !film_tab()) ? LT_COLOUR : tab;
    if (l->tab == LT_FILM) {
        lib_kind_rows(l, colour, 0, 1);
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
        lib_put(l, LR_NEW);
        lib_kind_rows(l, colour, 0, 0);
    } else {
        lib_put(l, LR_NEW_MONO);
        lib_kind_rows(l, mono, colour->n, 0);
    }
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

int lib_height(int item)
{
    return item == LR_SEP ? 10 : lib_selectable(item) ? LIB_ROW_H : 26;
}

int lib_stock_layout(const struct lib_list *l, short *rowof, short *colof)
{
    int line = -1, col = 0, kind = -1;     /* kind: 0 chips, 1 a filter, 2 the screen */
    char fam[24], prev[24];
    prev[0] = 0;
    for (int r = 0; r < l->n; r++) {
        int it = l->row[r], k, same = 0;
        unsigned m = LR_IS_MODE(it) && lib_stock_mode ? lib_stock_mode[LR_MODE_INDEX(it)] : 255u;
        k = !LR_IS_MODE(it) ? 2 : lib_mode_art(m) ? 1 : 0;
        if (k == 1) {
            lib_family(m, fam, sizeof(fam));
            same = kind == 1;
            for (int i = 0; same && (fam[i] || prev[i]); i++)
                same = fam[i] == prev[i];
            for (int i = 0; i < (int)sizeof(prev); i++)
                prev[i] = fam[i];
        } else if (k == 0)
            same = kind == 0 && col < LIB_CHIPS - 1;
        if (same)
            col++;
        else {
            line++;
            col = 0;
        }
        kind = k;
        rowof[r] = (short)line;
        colof[r] = (short)col;
    }
    return line + 1;
}

int lib_stock_at(const struct lib_list *l, const short *rowof, const short *colof, int line, int col)
{
    int best = -1;
    for (int r = 0; r < l->n; r++)
        if (rowof[r] == line && (best < 0 || colof[r] <= col))
            best = r;
    return best;
}
