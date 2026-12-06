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
    int dir = delta < 0 ? -1 : 1, n = l->n;

    if (n < 1)
        return 0;
    if (row < 0 || row >= n)
        row = 0;
    for (int moved = 0; moved < (delta < 0 ? -delta : delta);) {
        int r = row, k;
        for (k = 0; k < n; k++) {
            r = (r + dir + n) % n;
            if (lib_selectable(l->row[r]))
                break;
        }
        if (k == n)
            return row;
        row = r;
        moved++;
        if (moved >= n)                     /* a dial spun far: no need to go round again */
            break;
    }
    return row;
}

int lib_jump(const struct lib_list *l, int row, int dir)
{
    int starts[LIB_ROWS], ns = 0;

    for (int r = 0; r + 1 < l->n; r++)
        if (!lib_selectable(l->row[r]) && lib_selectable(l->row[r + 1]))
            starts[ns++] = r + 1;
    if (!ns)
        return row;
    if (dir > 0) {
        for (int i = 0; i < ns; i++)
            if (starts[i] > row)
                return starts[i];
        return starts[0];
    }
    for (int i = ns - 1; i >= 0; i--)
        if (starts[i] < row)
            return starts[i];
    return starts[ns - 1];
}

int lib_height(int item)
{
    return item == LR_SEP ? 10 : lib_selectable(item) ? 38 : 26;
}
