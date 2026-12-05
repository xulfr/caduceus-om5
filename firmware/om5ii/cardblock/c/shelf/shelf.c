#include "shelf.h"

int shelf_open(struct shelf *s, int slot, int count, int applied)
{
    if (s->open || slot < 0 || slot > 2 || count < 1 || count > 10)
        return 0;
    s->slot = slot;
    s->count = count;
    s->applied = applied >= 0 && applied < count ? applied : -1;
    s->cursor = s->applied >= 0 ? s->applied : 0;
    s->open = 1;
    return 1;
}

enum shelf_result shelf_key(struct shelf *s, enum shelf_key key)
{
    if (!s->open)
        return SHELF_PASS;
    switch (key) {
    case SHELF_PREVIOUS:
        s->cursor = s->cursor ? s->cursor - 1 : s->count - 1;
        return SHELF_REDRAW;
    case SHELF_NEXT:
        s->cursor = s->cursor + 1 == s->count ? 0 : s->cursor + 1;
        return SHELF_REDRAW;
    case SHELF_OK:
        return SHELF_APPLY;
    case SHELF_MENU:
        s->open = 0;
        return SHELF_BACK;
    case SHELF_SHUTTER:
        s->open = 0;
        return SHELF_SHOOT;
    }
    return SHELF_PASS;
}

void shelf_applied(struct shelf *s)
{
    if (s->open) {
        s->applied = s->cursor;
        s->open = 0;
    }
}
