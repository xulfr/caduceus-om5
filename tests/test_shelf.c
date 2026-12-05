#include <assert.h>
#include "../firmware/om5ii/cardblock/c/shelf/bank.h"
#include "../firmware/om5ii/cardblock/c/shelf/shelf.h"

int main(void)
{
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
