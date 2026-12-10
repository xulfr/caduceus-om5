#ifndef SHELF_VISIT_H
#define SHELF_VISIT_H
#include "bank.h"
#include "shelf.h"
#include <stdint.h>

/* Host mirror of patch 0004's public key values. */
enum pm_key { OMK_KEY_OTHER, OMK_KEY_OK, OMK_KEY_OK_UP, OMK_KEY_OK_HOLD,
    OMK_KEY_MENU, OMK_KEY_MENU_UP, OMK_KEY_INFO, OMK_KEY_LEFT, OMK_KEY_RIGHT,
    OMK_KEY_UP, OMK_KEY_DOWN, OMK_KEY_DIAL_FRONT, OMK_KEY_DIAL_REAR };
enum visit_end { VISIT_S1, VISIT_SCREEN_LEAVE, VISIT_SLEEP, VISIT_MODULE_STOP };
enum { OMK_PM_ITEM_STRIP=111, PROFILE_WRITE_MAX=32 };
struct profile_batch {
    uint16_t setting[PROFILE_WRITE_MAX];
    int16_t value[PROFILE_WRITE_MAX];
    unsigned count;
};
int look_batch(struct profile_batch *,const struct shelf_record *,unsigned slot,int wb_mode);
struct pm_controller {
    struct shelf_session session;
    unsigned tail_visit;
    enum pm_key tail;
};
/* generation 0 is a native strip event. Positive generations belong to a visit.
 * Return 1 to take this event, 0 to pass it on to the camera. */
int pm_event(struct pm_controller *,const struct shelf_services *,unsigned generation,
             int item,int slot,unsigned bank,int count,int applied,enum pm_key,int steps);
void pm_end(struct pm_controller *,unsigned generation,enum visit_end);
#endif
