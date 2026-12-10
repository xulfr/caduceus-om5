/* Exercise the same fake services and controller as the WASM preview. No camera SDK. */
#include <assert.h>
#include <limits.h>
#include <string.h>
#include "../tools/shelf/preview.c"

static unsigned enter(void)
{
    assert(pm_input(0,111,OMK_KEY_INFO,0));
    unsigned gen=visit_token();
    assert(gen && held);
    return gen;
}

int main(void)
{
    uint8_t buffer[120];
    struct display_list d;
    const unsigned char seg[]={2,4,4,0};
    const short xy[]={0,0,1024,0,1024,1024};
    display_begin(&d,buffer,sizeof buffer);
    display_path(&d,seg,xy,4,3,0xffffffff,0);
    assert(display_finish(&d)==96);
    display_path(&d,seg,xy,4,3,0,0); /* second record would overrun */
    assert(!display_finish(&d));
    display_begin(&d,buffer,sizeof buffer);
    display_path(&d,seg,xy,4,2,0,0);
    assert(!display_finish(&d));
    const int modes[]={0,18,3,1,6,17,7,8,13,14,15,16,9};
    struct shelf_record r={0};
    struct profile_batch b;
    for (int i=0;i<12;i++) r.recipe[24+i]=i%11-5;
    r.recipe[41]=-1; r.recipe[42]=2;
    r.recipe[44]=3; r.recipe[45]=0; r.recipe[46]=-4;
    r.recipe[37]=-7; r.recipe[38]=6;
    for (int k=0;k<3;k++) {
        for (int m=0;m<13;m++) {
            r.recipe[36]=1;
            assert(look_batch(&b,&r,k,modes[m]) && b.count==19);
            for (int i=0;i<12;i++)
                assert(b.setting[i]==928+12*k+i && b.value[i]==i%11-5);
            assert(b.setting[12]==908+k && b.value[12]==-1);
            assert(b.setting[13]==904+k && b.value[13]==2);
            for (int i=0;i<3;i++) assert(b.setting[14+i]==976+3*k+i);
            assert(b.value[14]==-4 && b.value[15]==0 && b.value[16]==3);
            assert(b.setting[17]==1580+m && b.value[17]==-7);
            assert(b.setting[18]==1593+m && b.value[18]==6);
        }
        assert(!look_batch(&b,&r,k,99) && !b.count);
        r.recipe[36]=0;
        assert(look_batch(&b,&r,k,99) && b.count==17);
    }

    assert(!pm_input(0,110,OMK_KEY_INFO,0));
    mode=4;
    assert(!pm_input(0,111,OMK_KEY_INFO,0)); /* monochrome */
    mode=1;
    unsigned gen=enter();
    unsigned count=pm.session.view.count;
    pm_input(gen,111,OMK_KEY_DIAL_FRONT,4);
    pm_input(gen,111,OMK_KEY_DIAL_REAR,-3);
    assert(pm.session.view.cursor==(int)(1%count));
    pm_input(gen,111,OMK_KEY_LEFT,0);
    pm_input(gen,111,OMK_KEY_DIAL_REAR,INT_MIN);
    int cursor=pm.session.view.cursor;
    assert(cursor>=0 && cursor<(int)count);
    assert(pm_input(gen,111,OMK_KEY_INFO,0) && pm.session.view.cursor==cursor);
    assert(pm_input(gen,111,OMK_KEY_OK_HOLD,0) && !assigned[0].valid);
    assert(!prof_write(&b)); /* outside taken OK */
    short before[1606];
    memcpy(before,cells,sizeof cells);
    taking_ok=1; b.value[b.count-1]=100;
    assert(!prof_write(&b) && !memcmp(before,cells,sizeof cells));
    b.count=33;
    assert(!prof_write(&b));
    taking_ok=0;
    fail_next_apply();
    assert(pm_input(gen,111,OMK_KEY_OK,0) && apply_failed());
    assert(!assigned[0].valid && !memcmp(before,cells,sizeof cells));
    assert(pm_input(gen,111,OMK_KEY_OK_UP,0));
    assert(pm_input(gen,111,OMK_KEY_OK,0) && !visit_token() && assigned[0].valid);
    assert(pm_input(gen,111,OMK_KEY_OK_HOLD,0));
    assert(pm_input(0,111,OMK_KEY_OK_UP,0));
    assert(!pm_input(gen,111,OMK_KEY_OK,0));
    assert(look_batch(&b,&records[cursor],0,cells[1578]));
    for (unsigned i=0;i<b.count;i++) assert(cells[b.setting[i]]==b.value[i]);
    for (int reason=VISIT_S1;reason<=VISIT_MODULE_STOP;reason++) {
        unsigned fresh=enter();
        assert(!pm_input(gen,111,OMK_KEY_RIGHT,0) && !paint(gen,1,0,100));
        end_visit(gen,reason);
        assert(held && visit_token()==fresh);
        end_visit(fresh,reason);
        assert(!held && !visit_token());
        if (reason==VISIT_S1) { assert(shooting); input(0,SHELF_MENU); }
        gen=fresh;
    }
    gen=enter();
    assert(pm_input(gen,111,OMK_KEY_MENU,0) && !held);
    assert(pm_input(gen,111,OMK_KEY_MENU_UP,0));
}
