#include "shelf.h"

int shelf_open(struct shelf *s, int slot, int count, int applied)
{
    if (s->open || slot < 0 || slot > 2 || count < 1 || count > 10)
        return 0;
    s->slot = slot;
    s->count = count;
    s->applied = applied >= 0 && applied < count ? applied : -1;
    s->cursor = s->applied >= 0 ? s->applied : 0;
    s->apply_failed = 0;
    s->open = 1;
    return 1;
}

enum shelf_result shelf_key(struct shelf *s, enum shelf_key key)
{
    if (!s->open)
        return SHELF_PASS;
    switch (key) {
    case SHELF_PREVIOUS:
        s->apply_failed = 0;
        s->cursor = s->cursor ? s->cursor - 1 : s->count - 1;
        return SHELF_REDRAW;
    case SHELF_NEXT:
        s->apply_failed = 0;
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

unsigned shelf_enter(struct shelf_session *s, const struct shelf_services *services,
                     unsigned target, unsigned bank, int slot, int count, int applied)
{
    struct shelf view = {0};
    if (s->view.open || !shelf_open(&view, slot, count, applied))
        return 0;
    if (!services->acquire(services->context, target, bank))
        return 0;
    s->services = *services;
    s->view = view;
    s->target = target;
    s->bank = bank;
    if (++s->visit == 0)
        s->visit = 1;
    return s->visit;
}

int shelf_current(const struct shelf_session *s, unsigned visit)
{
    return s->view.open && visit == s->visit;
}

void shelf_leave(struct shelf_session *s, unsigned visit)
{
    if (shelf_current(s, visit)) {
        s->view.open = 0;
        s->services.release(s->services.context);
    }
}

enum shelf_result shelf_dispatch(struct shelf_session *s, unsigned visit, enum shelf_key key)
{
    if (!shelf_current(s, visit))
        return SHELF_PASS;
    enum shelf_result result = shelf_key(&s->view, key);
    if (result == SHELF_APPLY) {
        if (!s->services.apply(s->services.context, s->target, s->bank, s->view.cursor)) {
            s->view.apply_failed = 1;
            return SHELF_REDRAW;
        }
        shelf_applied(&s->view);
        result = SHELF_BACK;
    }
    if (result == SHELF_BACK || result == SHELF_SHOOT)
        s->services.release(s->services.context);
    return result;
}
