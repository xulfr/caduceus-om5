/* Studio's library list: see liblist.h */
#include "liblist.h"

static void lib_put(struct lib_list *l, int item)
{
    if (l->n < LIB_ROWS)
        l->row[l->n++] = (signed char)item;
}

static int starred(u32 stars, int i)
{
    return i < 32 && (stars >> i) & 1u;
}

void lib_build(struct lib_list *l, int colours, u32 colour_stars, int monos, u32 mono_stars)
{
    l->n = 0;
    for (int section = 0; section < 3; section++) {
        int start = l->n;
        for (int i = 0; i < colours + monos; i++) {
            int mono = i >= colours;
            int fav = mono ? starred(mono_stars, i - colours) : starred(colour_stars, i);
            if (section != (fav ? 0 : mono ? 2 : 1))
                continue;
            if (l->n == start)
                lib_put(l, section == 0 ? LR_FAVS : mono ? LR_MONO : LR_COLOUR);
            lib_put(l, i);
        }
    }
    lib_put(l, LR_SEP);
    lib_put(l, LR_NEW);
    lib_put(l, LR_STOCK);
}

int lib_selectable(int item)
{
    return item >= 0 || item == LR_NEW || item == LR_STOCK;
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

int lib_jump(const struct lib_list *l, int row, int dir)
{
    int wrap=-1;
    if(dir>0){
        for(int r=1;r<l->n;r++){
            if(lib_selectable(l->row[r-1]) || !lib_selectable(l->row[r]))continue;
            if(wrap<0)wrap=r;
            if(r>row)return r;
        }
    }else{
        for(int r=l->n-1;r>0;r--){
            if(lib_selectable(l->row[r-1]) || !lib_selectable(l->row[r]))continue;
            if(wrap<0)wrap=r;
            if(r<row)return r;
        }
    }
    return wrap<0?row:wrap;
}

int lib_height(int item)
{
    return item == LR_SEP ? 10 : lib_selectable(item) ? 38 : 26;
}
