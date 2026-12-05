/* Host adapter. The fixture is generated from a released OM5F bank by build.py.
 * Slot assignments live only in this preview's memory. */
#include "draw.h"
#include "bank.h"
#include "fixture.h"

static struct shelf_session session;
static struct shelf_snapshot assigned[3];
static int mode = 1; /* Natural, Colour 1–3, Art */
static int shooting;
static int modified[6];

static int held, reject_next;
enum { FIXTURE_BANK = 1 };

static int acquire(void *ctx, unsigned target, unsigned bank)
{
    (void)ctx;
    if (held || target >= 3 || bank != FIXTURE_BANK)
        return 0;
    held = 1;
    return 1;
}

static int apply(void *ctx, unsigned target, unsigned bank, int index)
{
    (void)ctx;
    if (!held || target >= 3 || bank != FIXTURE_BANK)
        return 0;
    if (reject_next) {
        reject_next = 0;
        return 0;
    }
    modified[target] = 0;
    shelf_capture(&assigned[target], &records[index]);
    return 1;
}

static void release(void *ctx) { (void)ctx; held = 0; }
static const struct shelf_services services = {0, acquire, apply, release};

void fail_next_apply(void) { reject_next = 1; }
unsigned visit_token(void) { return session.view.open ? session.visit : 0; }
void leave(unsigned token) { shelf_leave(&session, token); }
int apply_failed(void) { return session.view.open && session.view.apply_failed; }

int screen(void) { return shooting ? 2 : session.view.open; }
int picture_mode(void) { return mode; }
const unsigned char *recipe(void)
{
    return mode >= 1 && mode <= 3 && assigned[mode-1].valid
        ? assigned[mode-1].record.recipe : 0;
}
void mark_modified(int changed)
{
    if (mode >= 1 && mode <= 6) modified[mode-1] = changed;
}
const char *active_name(void)
{
    if (mode >= 1 && mode <= 6 && modified[mode-1]) return "Custom";
    if (mode < 1 || mode > 3 || !assigned[mode-1].valid)
        return "None";
    return assigned[mode-1].record.name;
}
const char *selected_name(void) { return session.view.open ? library[session.view.cursor].name : ""; }
void paint(unsigned token, int compact, int direction, int progress)
{
    if (!shelf_current(&session, token))
        return;
    if (compact)
        shelf_draw_panel(0, &session.view, library, active_name());
    else
        shelf_draw(0, &session.view, library, active_name(), direction, progress);
}

void input(unsigned token, int key)
{
    if (token || session.view.open) {
        if (shelf_dispatch(&session, token, key) == SHELF_SHOOT)
            shooting = 1;
    } else if (shooting) {
        if (key == SHELF_MENU) shooting = 0;
    } else if (key == 5 && mode >= 1 && mode <= 3) {
        int count = sizeof(library)/sizeof(library[0]);
        for (int i=0;i<count;i++) library[i].colour = shelf_jacket(library[i].name);
        shelf_enter(&session, &services, mode-1, FIXTURE_BANK, mode-1, count, modified[mode-1] ? -1 : shelf_find(&assigned[mode-1], records, count));
    } else if (key == SHELF_PREVIOUS && mode > 0) {
        mode--;
    } else if (key == SHELF_NEXT && mode < 7) {
        mode++;
    } else if (key == SHELF_SHUTTER) {
        shooting = 1;
    }
}
