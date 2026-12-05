#ifndef CADUCEUS_SHELF_H
#define CADUCEUS_SHELF_H

/* The caller owns the validated, immutable bank for the lifetime of a visit.
 * Count and indexes refer to the visible list (already filtered by family).
 * -1 means the slot has no verified match in this library. */
enum shelf_key { SHELF_PREVIOUS, SHELF_NEXT, SHELF_OK, SHELF_MENU, SHELF_SHUTTER };
enum shelf_result { SHELF_PASS, SHELF_REDRAW, SHELF_APPLY, SHELF_BACK, SHELF_SHOOT };

struct shelf {
    int open, slot, count, applied, cursor, apply_failed;
};

int shelf_open(struct shelf *s, int slot, int count, int applied);
enum shelf_result shelf_key(struct shelf *s, enum shelf_key key);
/* OK requests an apply. Close only once the slot writer has succeeded. */
void shelf_applied(struct shelf *s);
/* Service callbacks run synchronously on the UI event thread. acquire pins
 * the target, bank and display as a unit. release drops that claim once.
 * apply returns zero on rejection, leaving the previous recipe intact. */
struct shelf_services {
    void *context;
    int (*acquire)(void *, unsigned target, unsigned bank);
    int (*apply)(void *, unsigned target, unsigned bank, int record);
    void (*release)(void *);
};
struct shelf_session {
    struct shelf view;
    struct shelf_services services;
    unsigned visit, target, bank;
};
/* Returns a nonzero visit token. Capture it when queuing input or redraws. */
unsigned shelf_enter(struct shelf_session *, const struct shelf_services *,
                     unsigned target, unsigned bank, int slot, int count, int applied);
enum shelf_result shelf_dispatch(struct shelf_session *, unsigned visit, enum shelf_key);
int shelf_current(const struct shelf_session *, unsigned visit);
void shelf_leave(struct shelf_session *, unsigned visit);
#endif
