#include <assert.h>
#include "../firmware/om5ii/cardblock/c/shelf/bank.h"
#include "../firmware/om5ii/cardblock/c/shelf/shelf.h"

struct fixture {
    unsigned target, bank;
    int busy, held, reject, saved, attempts, releases;
};

static int acquire(void *context, unsigned target, unsigned bank)
{
    struct fixture *f = context;
    assert(!f->held);
    if (f->busy || target != f->target || bank != f->bank)
        return 0;
    f->held = 1;
    return 1;
}

static int apply(void *context, unsigned target, unsigned bank, int index)
{
    struct fixture *f = context;
    assert(f->held && target == f->target && bank == f->bank);
    f->attempts++;
    if (f->reject)
        return 0;
    f->saved = index;
    return 1;
}

static void release(void *context)
{
    struct fixture *f = context;
    assert(f->held);
    f->held = 0;
    f->releases++;
}

static void test_visit(unsigned target)
{
    struct fixture f = {.target = target, .bank = 5, .busy = 1, .saved = 0};
    struct shelf_session s = {0};
    const struct shelf_services services = {&f, acquire, apply, release};
    assert(!shelf_enter(&s, &services, target, 5, 1, 3, f.saved));
    f.busy = 0;
    unsigned first = shelf_enter(&s, &services, target, 5, 1, 3, f.saved);
    assert(first && f.held);
    assert(shelf_dispatch(&s, first, SHELF_NEXT) == SHELF_REDRAW);
    f.reject = 1;
    assert(shelf_dispatch(&s, first, SHELF_OK) == SHELF_REDRAW);
    assert(s.view.apply_failed && s.view.cursor == 1 && f.saved == 0 && f.held);
    f.reject = 0;
    assert(shelf_dispatch(&s, first, SHELF_OK) == SHELF_BACK);
    assert(f.saved == 1 && f.attempts == 2 && f.releases == 1);
    assert(shelf_dispatch(&s, first, SHELF_OK) == SHELF_PASS);

    unsigned second = shelf_enter(&s, &services, target, 5, 1, 3, f.saved);
    assert(second && second != first && !s.view.apply_failed);
    assert(shelf_dispatch(&s, first, SHELF_NEXT) == SHELF_PASS);
    shelf_leave(&s, first);
    assert(shelf_current(&s, second) && s.view.cursor == 1);
    shelf_leave(&s, second); /* bank replacement or display revocation */
    f.bank++;
    assert(!shelf_current(&s, second));
    assert(!shelf_enter(&s, &services, target, 5, 1, 3, f.saved));
    enum shelf_key exits[] = {SHELF_MENU, SHELF_SHUTTER};
    for (int i = 0; i < 2; i++) {
        unsigned visit = shelf_enter(&s, &services, target, f.bank, 1, 3, f.saved);
        assert(visit);
        shelf_dispatch(&s, visit, SHELF_NEXT);
        assert(shelf_dispatch(&s, visit, exits[i]) == (i ? SHELF_SHOOT : SHELF_BACK));
        shelf_leave(&s, visit);
    }
    assert(f.saved == 1 && f.attempts == 2 && f.releases == 4 && !f.held);
}

int main(void)
{
    test_visit(0);
    test_visit(43); /* opaque handle independent of displayed slot */
    struct shelf_snapshot slot = {0};
    struct shelf_record records[3] = {{{0}, "Same"}, {{1}, "Same"}, {{2}, "Other"}};
    assert(shelf_find(&slot, records, 3) == -1);
    shelf_capture(&slot, &records[1]);
    assert(shelf_find(&slot, records, 3) == 1);
    records[1].recipe[0] = 4;
    assert(shelf_find(&slot, records, 3) == -1);
    records[0] = slot.record;
    assert(shelf_find(&slot, records, 3) == 0);
    records[2] = slot.record;
    assert(shelf_find(&slot, records, 3) == -1);

    struct shelf s = {0};
    assert(shelf_key(&s, SHELF_NEXT) == SHELF_PASS);
    assert(!shelf_open(&s, -1, 10, 0));
    assert(!shelf_open(&s, 0, 0, -1));
    for (int count = 1; count <= 10; count++) {
        for (int active = -1; active < count; active++) {
            assert(shelf_open(&s, 2, count, active));
            int start = s.cursor;
            assert(start == (active < 0 ? 0 : active));
            for (int i = 0; i < count; i++) {
                assert(shelf_key(&s, SHELF_PREVIOUS) == SHELF_REDRAW);
                assert(s.cursor == (start + count - i - 1) % count);
                assert(s.applied == active);
            }
            assert(!shelf_open(&s, 1, count, 0));
            assert(shelf_key(&s, SHELF_NEXT) == SHELF_REDRAW);
            assert(shelf_key(&s, SHELF_OK) == SHELF_APPLY && s.open);
            assert(s.applied == active);
            assert(shelf_key(&s, SHELF_MENU) == SHELF_BACK && !s.open);
            assert(s.applied == active);
        }
    }
    assert(shelf_open(&s, 1, 2, 99) && s.applied == -1);
    shelf_key(&s, SHELF_NEXT);
    shelf_applied(&s);
    assert(!s.open && s.applied == 1);
    assert(shelf_open(&s, 1, 2, 1));
    shelf_key(&s, SHELF_NEXT);
    assert(shelf_key(&s, SHELF_SHUTTER) == SHELF_SHOOT && s.applied == 1);
}
