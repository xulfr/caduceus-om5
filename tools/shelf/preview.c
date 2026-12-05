/* Host adapter. The fixture is generated from a released OM5F bank by build.py.
 * Slot assignments live only in this preview's memory. */
#include "draw.h"
#include "fixture.h"

static struct shelf visit;
static int assigned[] = {-1, -1, -1};
static int mode = 1; /* Natural, Colour 1–3, Art */
static int shooting;

int screen(void) { return shooting ? 2 : visit.open; }
int picture_mode(void) { return mode; }
const char *active_name(void)
{
    int idx = mode >= 1 && mode <= 3 ? assigned[mode-1] : -1;
    return idx < 0 ? "None" : library[idx].name;
}
const char *selected_name(void) { return visit.open ? library[visit.cursor].name : ""; }
void paint(int compact)
{
    if (compact)
        shelf_draw_panel(&visit, library);
    else
        shelf_draw(&visit, library);
}

void input(int key)
{
    if (visit.open) {
        switch (shelf_key(&visit, key)) {
        case SHELF_APPLY:
            assigned[visit.slot] = visit.cursor;
            shelf_applied(&visit);
            break;
        case SHELF_SHOOT: shooting = 1; break;
        default: break;
        }
    } else if (shooting) {
        if (key == SHELF_MENU) shooting = 0;
    } else if (key == 5 && mode >= 1 && mode <= 3) {
        shelf_open(&visit, mode-1, sizeof(library)/sizeof(library[0]), assigned[mode-1]);
    } else if (key == SHELF_PREVIOUS && mode > 0) {
        mode--;
    } else if (key == SHELF_NEXT && mode < 4) {
        mode++;
    } else if (key == SHELF_SHUTTER) {
        shooting = 1;
    }
}
