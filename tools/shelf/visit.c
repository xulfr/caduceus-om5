#include "visit.h"

int look_batch(struct profile_batch *b,const struct shelf_record *r,unsigned slot,int wb_mode)
{
    static const int wb_order[]={0,18,3,1,6,17,7,8,13,14,15,16,9};
    const unsigned char *v=r->recipe;
    b->count=0;
    if (slot>=3 || v[36]>1) return 0;
    for (unsigned i=0;i<12;i++) {
        b->setting[i]=928+12*slot+i;
        b->value[i]=(int8_t)v[24+i];
    }
    b->setting[12]=908+slot; b->value[12]=(int8_t)v[41];
    b->setting[13]=904+slot; b->value[13]=(int8_t)v[42];
    for (unsigned i=0;i<3;i++) {
        b->setting[14+i]=976+3*slot+i;
        b->value[14+i]=(int8_t)v[46-i];
    }
    if (v[36]) {
        unsigned m=0;
        while (m<13 && wb_order[m]!=wb_mode) m++;
        if (m==13) return 0;
        b->setting[17]=1580+m; b->value[17]=(int8_t)v[37];
        b->setting[18]=1593+m; b->value[18]=(int8_t)v[38];
    }
    b->count=v[36]?19:17;
    return 1;
}

int pm_event(struct pm_controller *pm,const struct shelf_services *api,unsigned gen,
             int item,int slot,unsigned bank,int count,int applied,enum pm_key key,int steps)
{
    struct shelf_session *s=&pm->session;
    if (!s->view.open && pm->tail && (!gen || gen==pm->tail_visit)) {
        if (pm->tail==OMK_KEY_OK && key==OMK_KEY_OK_HOLD) return 1;
        if ((pm->tail==OMK_KEY_OK && key==OMK_KEY_OK_UP) ||
            (pm->tail==OMK_KEY_MENU && key==OMK_KEY_MENU_UP)) {
            pm->tail=OMK_KEY_OTHER;
            return 1;
        }
    }
    if (!gen) {
        if (key==OMK_KEY_OK || key==OMK_KEY_MENU) pm->tail=OMK_KEY_OTHER;
        if (s->view.open || item!=OMK_PM_ITEM_STRIP || key!=OMK_KEY_INFO) return 0;
        if (!shelf_enter(s,api,slot,bank,slot,count,applied)) return 0;
        pm->tail=OMK_KEY_OTHER;
        return 1;
    }
    if (!shelf_current(s,gen)) return 0;
    switch (key) {
    case OMK_KEY_DIAL_FRONT: case OMK_KEY_DIAL_REAR:
    case OMK_KEY_LEFT: case OMK_KEY_RIGHT: {
        int delta=key==OMK_KEY_LEFT?-1:key==OMK_KEY_RIGHT?1:steps%s->view.count;
        s->view.cursor=(s->view.cursor+s->view.count+delta)%s->view.count;
        if (delta) s->view.apply_failed=0;
        return 1;
    }
    case OMK_KEY_OK: case OMK_KEY_MENU:
        pm->tail_visit=gen; pm->tail=key;
        shelf_dispatch(s,gen,key==OMK_KEY_OK?SHELF_OK:SHELF_MENU);
        return 1;
    case OMK_KEY_OK_UP: case OMK_KEY_MENU_UP:
        pm->tail=OMK_KEY_OTHER;
        return 1;
    case OMK_KEY_OK_HOLD: case OMK_KEY_INFO: return 1;
    default: return 0;
    }
}

void pm_end(struct pm_controller *pm,unsigned gen,enum visit_end reason)
{
    (void)reason; /* All four core notifications have the same release contract. */
    if (shelf_current(&pm->session,gen)) shelf_leave(&pm->session,gen);
    if (pm->tail_visit==gen) pm->tail=OMK_KEY_OTHER;
}
