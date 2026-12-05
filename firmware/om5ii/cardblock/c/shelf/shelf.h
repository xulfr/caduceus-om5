#ifndef CADUCEUS_SHELF_H
#define CADUCEUS_SHELF_H

/* The caller owns the validated, immutable bank for the lifetime of a visit.
 * Count and indexes refer to the visible list (already filtered by family).
 * -1 means the slot has no verified match in this library. */
enum shelf_key { SHELF_PREVIOUS, SHELF_NEXT, SHELF_OK, SHELF_MENU, SHELF_SHUTTER };
enum shelf_result { SHELF_PASS, SHELF_REDRAW, SHELF_APPLY, SHELF_BACK, SHELF_SHOOT };

struct shelf {
    int open, slot, count, applied, cursor;
};

int shelf_open(struct shelf *s, int slot, int count, int applied);
enum shelf_result shelf_key(struct shelf *s, enum shelf_key key);
/* OK requests an apply. Close only once the slot writer has succeeded. */
void shelf_applied(struct shelf *s);
#endif
