/* Host adapter. The fixture is generated from a released OM5F bank by build.py.
 * Slot assignments live only in this preview's memory. */
#include "draw.h"
#include "bank.h"
#include "fixture.h"

static struct shelf visit;
static struct shelf_snapshot assigned[3];
static int mode = 1; /* Natural, Colour 1–3, Art */
static int shooting;

int screen(void) { return shooting ? 2 : visit.open; }
int picture_mode(void) { return mode; }
const char *active_name(void)
{
    if (mode < 1 || mode > 3 || !assigned[mode-1].valid)
        return "None";
    return assigned[mode-1].record.name;
}
const char *selected_name(void) { return visit.open ? library[visit.cursor].name : ""; }
void paint(int compact, int direction, int progress)
{
    if (compact)
        shelf_draw_panel(0, &visit, library, active_name());
    else
        shelf_draw(0, &visit, library, active_name(), direction, progress);
}

void input(int key)
{
    if (visit.open) {
        switch (shelf_key(&visit, key)) {
        case SHELF_APPLY:
            shelf_capture(&assigned[visit.slot], &records[visit.cursor]);
            shelf_applied(&visit);
            break;
        case SHELF_SHOOT: shooting = 1; break;
        default: break;
        }
    } else if (shooting) {
        if (key == SHELF_MENU) shooting = 0;
    } else if (key == 5 && mode >= 1 && mode <= 3) {
        int count = sizeof(library)/sizeof(library[0]);
        for (int i=0;i<count;i++) library[i].colour = shelf_jacket(library[i].name);
        shelf_open(&visit, mode-1, count, shelf_find(&assigned[mode-1], records, count));
    } else if (key == SHELF_PREVIOUS && mode > 0) {
        mode--;
    } else if (key == SHELF_NEXT && mode < 4) {
        mode++;
    } else if (key == SHELF_SHUTTER) {
        shooting = 1;
    }
}
