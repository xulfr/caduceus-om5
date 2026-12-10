/* Studio's library list: see liblist.h */
#include "liblist.h"

const unsigned char *lib_stock_mode;

int lib_tab_next(int t, int dir)
{
    return (t + (dir > 0 ? 1 : -1) + LIB_TABS) % LIB_TABS;
}

int lib_page_next(int t, int dir)
{
    int lo = t < LT_RECIPES ? 0 : LT_RECIPES, n = t < LT_RECIPES ? LT_RECIPES : LIB_TABS - LT_RECIPES;

    return lo + (t - lo + (dir > 0 ? 1 : -1) + n) % n;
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

int lib_tab_of(int item, int colours, int colour_looks, int mono_looks)
{
    if (item == LR_STOCK)
        return LT_CAMERA;
    if (LR_IS_MODE(item))
        return lib_stock_art(LR_MODE_INDEX(item)) ? LT_ART : LT_CAMERA;
    if (item == LR_NEW_MONO)
        return LT_MONO;
    if (item < 0)
        return LT_COLOUR;
    if (item < colours)
        return item < colour_looks ? LT_LOOKS : LT_COLOUR;
    return item - colours < mono_looks ? LT_MONO_LOOKS : LT_MONO;
}

void lib_build(struct lib_list *l, int tab, int colours, int colour_looks, const u8 *colour_fav, int monos,
               int mono_looks, const u8 *mono_fav, int stocks)
{
    l->n = 0;
    l->tab = tab < 0 || tab >= LIB_TABS ? LT_COLOUR : tab;
    if (l->tab == LT_CAMERA || l->tab == LT_ART) {
        for (int k = 0; k < stocks && k < LIB_STOCK_MAX; k++)
            if (lib_stock_art(k) == (l->tab == LT_ART))
                lib_put(l, LR_MODE(k));
        if (l->tab == LT_CAMERA)
            lib_put(l, LR_STOCK);
        return;
    }
    if (l->tab == LT_COLOUR)
        lib_put(l, LR_NEW);
    if (l->tab == LT_MONO)
        lib_put(l, LR_NEW_MONO);
    for (int fav = 1; fav >= 0; fav--)
        for (int i = 0; i < colours + monos; i++) {
            int mono = i >= colours, local = mono ? i - colours : i;
            if (lib_tab_of(i, colours, colour_looks, mono_looks) == l->tab &&
                ((mono ? mono_fav[local] : colour_fav[local]) != 0) == fav)
                lib_put(l, i);
        }
    if (l->tab < LT_RECIPES)
        lib_put(l, LR_SETTINGS);             /* Studio's own settings (R4-6): not on an item's More */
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
