/* OMKit events: semantic ids and data. The driver installs the hook, a module sees only these structures.
 * The driver decides which events and phases exist on this firmware: registering
 * an unsupported one returns an error, and the module decides by itself whether to work without it. */
#ifndef OMK_EVENTS_H
#define OMK_EVENTS_H

#include "omk_types.h"

/* Handler phases. Call order: NOTIFY_BEFORE, FILTER_BEFORE, REPLACE (chain, next()), FILTER_AFTER, NOTIFY_AFTER */
#define OMK_PH_NOTIFY_BEFORE 0x01           /* read the data before the original function (a copy: changing it is useless) */
#define OMK_PH_FILTER_BEFORE 0x02           /* modify the input data */
#define OMK_PH_REPLACE 0x04                 /* do it yourself or call api->next(ev): on down the chain, the original at the end */
#define OMK_PH_FILTER_AFTER 0x08            /* modify the result */
#define OMK_PH_NOTIFY_AFTER 0x10            /* read the outcome (a copy) */

/* The firmware checks whether a picture mode is allowed: when building the list of the direct selection screen (once per
 * mode in the list, 41 on OM-5 Mark II 1.1) and when the dial steps over the picture mode cell in the SCP.
 * Phases: NOTIFY_BEFORE, REPLACE, FILTER_AFTER, NOTIFY_AFTER. */
#define OMK_EV_PICTMODE_CHECK 1
typedef struct {
    u32 mode;                               /* picture mode number */
    u32 allowed;                            /* outcome: 1 - allowed as is, 0 - the firmware will replace it (hidden, restricted) */
} omk_ev_pictmode_check;

/* PRELIMINARY: a call that accompanies an S1 press (firmware API 0x80001 on OM-5 Mark II 1.1). On the camera there are two
 * calls per press, one in the emulator. Meaning not understood: an event for experiments, not for module logic. No data.
 * Phases: NOTIFY_BEFORE. */
#define OMK_EV_S1_API 2

/* A key or dial on the picture mode screen (the direct selection screen of the picture mode, OM-5 Mark II 1.1: its
 * state's action), in the GUI task. NOTIFY_BEFORE sees every one; a REPLACE handler that does not call next takes the
 * key: the firmware never sees it, and `leave` is what the screen does (0 - it stays). NOTIFY_AFTER sees the outcome:
 * `leave` not 0 - the screen is closing (to another screen, back, or its timeout).
 * `key` is one of OMK_KEY_*, `code` the firmware's own event number (for logs). Phases: NOTIFY_BEFORE, REPLACE,
 * NOTIFY_AFTER. API 24 */
#define OMK_EV_PM_KEY 3
#define OMK_KEY_OTHER 0                     /* anything else: timers, the shutter, keys of no meaning here */
#define OMK_KEY_OK 1
#define OMK_KEY_OK_UP 2
#define OMK_KEY_OK_HOLD 3
#define OMK_KEY_MENU 4
#define OMK_KEY_MENU_UP 5
#define OMK_KEY_INFO 6
#define OMK_KEY_LEFT 7
#define OMK_KEY_RIGHT 8
#define OMK_KEY_UP 9
#define OMK_KEY_DOWN 10
#define OMK_KEY_DIAL_FRONT 11               /* `steps`: + one way, - the other, as the firmware counts them */
#define OMK_KEY_DIAL_REAR 12
/* API 44 */
#define OMK_KEY_DELETE 13                   /* the trash (delete) button's press; a hold repeats it */
#define OMK_KEY_DELETE_UP 14                /* its release */
/* API 44: a touch over a module's whole-screen visit (only then: elsewhere every touch is the camera's). The camera never
 * sees it ([core] touch = hold). It comes in the GUI task like a key, at most TOUCH_POLL_MS (40 ms) after the gesture:
 * `steps` the gesture (OMK_TOUCH_*), `x`, `y` the point on the 720 x 480 screen (the vari-angle screen's turns already
 * undone). A REPLACE handler takes it; nobody's, it is dropped (the firmware never sees it). `leave` is not read */
#define OMK_KEY_TOUCH 15
#define OMK_TOUCH_LIFT 0x1                  /* the finger up after a slide */
#define OMK_TOUCH_PRESS 0x10                /* the finger down */
#define OMK_TOUCH_TAP 0x20                  /* up again where it went down */
#define OMK_TOUCH_DOUBLE 0x40               /* a second tap */
#define OMK_TOUCH_SLIDE 0x100               /* moved: its point now, about every 16 ms (some may be merged) */
typedef struct {
    u32 key;                                /* OMK_KEY_* */
    u32 code;                               /* the firmware's event number */
    s32 steps;                              /* dials only, else 0 */
    u32 leave;                              /* outcome: 0 - the screen stays; else it closes */
    u32 item;                               /* the item under the cursor as the firmware records it: OMK_PM_ITEM_STRIP - the
                                               picture mode strip; else the column's row (a firmware item number) */
    u32 x, y;                               /* API 44: OMK_KEY_TOUCH only, else 0 */
} omk_ev_pm_key;
#define OMK_PM_ITEM_STRIP 111
/* API 33: a `leave` a REPLACE handler may give besides 0: the screen closes back to shooting, as the camera's own OK on
 * the strip does. The screen stays for that key (a full drawing goes down, the screen draws itself again) and its own
 * timeout then closes it about 0.3 s later, the camera's way to shooting; the visit ends at once */
#define OMK_PM_LEAVE_SHOOTING 0x80000001u

/* The picture profile changed by a write of the picture mode (the picture mode screen's strip, the super control panel,
 * the menu), in the GUI task on CPU 0, after the firmware's own setter returned and the picture mode was rebuilt. `from`
 * and `to` are OMK_PROF_* (OMK_PROF_NONE: a stock picture mode or the film look). A change the driver finds only on a
 * read (a reset, a custom mode recalled) is not an event. Nothing to replace: NOTIFY_BEFORE and NOTIFY_AFTER come in turn;
 * during both, prof_read and prof_write (white balance included) may be called. API 26 */
#define OMK_EV_PROF_CHANGE 4
typedef struct {
    u32 from;                               /* the profile before the write */
    u32 to;                                 /* the profile now */
} omk_ev_prof_change;

/* API 33. The picture mode screen was opened from the super control panel's Picture Mode cell (OM-5 Mark II 1.1: the
 * panel's item 111, with OK or a touch), in the GUI task once the screen is built and drawn, before its first key.
 * A REPLACE handler that does not call next takes the screen: during that call it may begin a visit (visit_begin) and
 * draw (ui_draw); the screen is drawn again after the handlers. No profile write (prof_write) during it. The OK that
 * opened the screen still has its release (and perhaps its hold) to come: OMK_KEY_OK_UP / OMK_KEY_OK_HOLD. Every
 * other way into the screen (the menu, a custom mode, the screen's own return) is no event. `taken`: outcome, 1 - a
 * REPLACE handler took it (NOTIFY_AFTER). Phases: NOTIFY_BEFORE, REPLACE, NOTIFY_AFTER */
#define OMK_EV_PM_ENTRY 5
#define OMK_PM_FROM_SCP 1
typedef struct {
    u32 from;                               /* OMK_PM_FROM_SCP */
    u32 item;                               /* the item under the cursor as the screen opened (as omk_ev_pm_key) */
    u32 taken;                              /* outcome */
} omk_ev_pm_entry;

#define OMK_EV_COUNT 6                      /* ids 1..OMK_EV_COUNT-1 */

#endif
