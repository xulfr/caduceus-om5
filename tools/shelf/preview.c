/* Host adapter. The fixture is generated from a released OM5F bank by build.py.
 * Slot assignments live only in this preview's memory. */
#include "draw.h"
#include "bank.h"
#include "fixture.h"
#include "frames.h"
#include "visit.h"

static struct pm_controller pm;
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

/* Fake synchronous OMKit services. Validate the complete list before mutation. */
static short cells[1606];
static int taking_ok;
static int prof_write(const struct profile_batch *b)
{
    if (!taking_ok || !held || !b->count || b->count>PROFILE_WRITE_MAX) return 0;
    for (unsigned i=0;i<b->count;i++) {
        unsigned id=b->setting[i];
        int limit;
        if (id>=928 && id<964) limit=5;
        else if ((id>=908 && id<911) || (id>=904 && id<907)) limit=2;
        else if ((id>=976 && id<985) || (id>=1580 && id<=1605)) limit=7;
        else return 0;
        if (b->value[i]<-limit || b->value[i]>limit) return 0;
    }
    if (reject_next) { reject_next=0; return 0; }
    for (unsigned i=0;i<b->count;i++) cells[b->setting[i]]=b->value[i];
    return 1;
}

static int apply(void *ctx, unsigned target, unsigned bank, int index)
{
    (void)ctx;
    if (!held || target >= 3 || bank != FIXTURE_BANK)
        return 0;
    struct profile_batch batch;
    if (!look_batch(&batch,&records[index],target,cells[1578]) || !prof_write(&batch)) return 0;
    modified[target] = 0;
    shelf_capture(&assigned[target], &records[index]);
    return 1;
}

static void release(void *ctx) { (void)ctx; held = 0; }
static const struct shelf_services services = {0, acquire, apply, release};

void fail_next_apply(void) { reject_next = 1; }
unsigned visit_token(void) { return pm.session.view.open ? pm.session.visit : 0; }
void end_visit(unsigned token,enum visit_end reason)
{
    if (!shelf_current(&pm.session,token)) return;
    pm_end(&pm,token,reason);
    if (reason==VISIT_S1) shooting=1;
}
void leave(unsigned token) { end_visit(token,VISIT_SCREEN_LEAVE); }
int apply_failed(void) { return pm.session.view.open && pm.session.view.apply_failed; }

int screen(void) { return shooting ? 2 : pm.session.view.open; }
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
const char *selected_name(void) { return pm.session.view.open ? library[pm.session.view.cursor].name : ""; }
int paint(unsigned token, int compact, int direction, int progress)
{
    if (!shelf_current(&pm.session, token))
        return 0;
    if (compact) {
        frame_begin();
        shelf_draw_panel(&frame, &pm.session.view, library, active_name());
    } else
        shelf_draw(0, &pm.session.view, library, active_name(), direction, progress);
    return !compact || frame_bytes()!=0;
}

int pm_input(unsigned token,int item,int key,int steps)
{
    int slot=mode-1, count=sizeof(records)/sizeof(records[0]), applied=-1;
    if (!token && key==OMK_KEY_INFO && slot>=0 && slot<3) {
        if (!modified[slot]) applied=shelf_find(&assigned[slot],records,count);
        for (int i=0;i<count;i++) library[i].colour=shelf_jacket(library[i].name);
    }
    taking_ok=key==OMK_KEY_OK && shelf_current(&pm.session,token);
    int taken=pm_event(&pm,&services,token,item,slot,FIXTURE_BANK,count,applied,key,steps);
    taking_ok=0;
    return taken;
}

void input(unsigned token,int key)
{
    static const enum pm_key keys[]={OMK_KEY_LEFT,OMK_KEY_RIGHT,OMK_KEY_OK,OMK_KEY_MENU,OMK_KEY_OTHER,OMK_KEY_INFO};
    if (key<0 || key>5 || (token && !shelf_current(&pm.session,token))) return;
    if (shooting) {
        if (key==SHELF_MENU) shooting=0;
    } else if (key==SHELF_SHUTTER) {
        pm_end(&pm,token,VISIT_S1);
        shooting=1;
    } else if (!pm_input(token,OMK_PM_ITEM_STRIP,keys[key],0) && !token && !pm.session.view.open) {
        if (key==SHELF_PREVIOUS && mode>0) mode--;
        if (key==SHELF_NEXT && mode<7) mode++;
    }
}
