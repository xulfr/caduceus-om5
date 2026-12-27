/* D120, recipes on a RAW in Play (rawedit.h): the event "caddrv.raw_edit" as CADDRV raises it. Checks: the lists and rows the
 * dials go through and their names, "the profile in use" before the first; what the look carries for a colour recipe, a
 * film and a monochrome one; its tables in force before raw_ready says so, not before; all as it was after CLOSE; no
 * settings, library or profile written. The harness is test_filmflow.c's */
#define FILM_MAIN film_main
#include "test_filmflow.c"

static caddrv_raw got;
static char got_title[40];
static int got_look,gives,refuse,not_mine;
static u32 gen_now,ready_gen;
static u32 raw_look_fake(omk_mod *m,const caddrv_raw *r,const char *title){
    (void)m;gives++;got_look=r!=0;got_title[0]=0;
    if(r){if(refuse)return 0;got=*r;}
    if(title){CHECK(strlen(title)<sizeof(got_title));strcpy(got_title,title);}
    return r?++gen_now:0;
}
static void raw_ready_fake(omk_mod *m,u32 gen){(void)m;ready_gen=gen;}
static void not_taken(omk_ev *ev){(void)ev;not_mine++;}
static void ev_raw(u32 what,u32 key,int n){omk_ev_raw_edit d={.what=what,.key=key,.steps=n};on_raw(0,&d,0);}
static void rfront(int n){ev_raw(OMK_RAW_DIAL,OMK_KEY_DIAL_FRONT,n);}
static void rrear(int n){ev_raw(OMK_RAW_DIAL,OMK_KEY_DIAL_REAR,n);}

static void raw_flow(void){
    static u8 before[OMK_ISPB_SIZE],colour[OMK_ISPB_SIZE];
    int was_on;

    if(visit)shelf_over(visit,0,0);
    rest();dirty=1;steps(3);
    was_on=last_block_on;memcpy(before,last_block,sizeof(before));
    int copies=(int)library.count,index=held[0].index;
    rfront(1);CHECK(!gives && not_mine==1);not_mine=0;        /* no edit under way: the camera's dial */
    ev_raw(OMK_RAW_OPEN,0,0);CHECK(raw_on && raw_tab==0 && !gives);
    steps(3);CHECK(last_block_on==was_on && !ready_gen);      /* opening it changes nothing */
    ev_raw(OMK_RAW_DIAL,OMK_KEY_DIAL_FRONT,0);EQ(not_mine,1);not_mine=0;

    /* Colour: the bank's looks in Studio's order, round by "the profile in use" */
    rfront(1);CHECK(got_look && !strncmp(got_title,"Colour: ",8) && !not_mine);
    CHECK(got.prof==OMK_PROF_COLOR(raw_slot(0)+1) && OMK_PROF_IS_MONO(got.prof)==0);
    CHECK(ready_gen!=gen_now);steps(3);EQ(ready_gen,gen_now);CHECK(last_block_on && !shown_partial);
    {
        struct recipe r;u16 cells[LOOK_CELLS];s16 v[LOOK_CELLS];
        resolve(raw_list.row[0],&r);look_cells(&r.look,raw_slot(0),cells,v);
        for(int i=0;i<12;i++)EQ(got.sat[i],v[i]);
        EQ(got.contrast,v[12]);EQ(got.sharp,r.v[EV_SHARP]);EQ(got.high,v[14]);EQ(got.mid,v[15]);EQ(got.shadow,v[16]);
        EQ(got.wb,rx_wb_camera(r.x[RX_WB]));
        CHECK(!strcmp(got_title+8,looks[raw_list.row[0]].name));
    }
    memcpy(colour,last_block,sizeof(colour));
    /* one whose tone waits for the camera's gamma, which only a development tells: it does not hold the development */
    ini[view.slot].blacks=3;
    rfront(1);CHECK(got_look);steps(3);CHECK(shown_partial);EQ(ready_gen,gen_now);
    ini[view.slot].blacks=0;
    rfront(-1);steps(3);CHECK(!memcmp(colour,last_block,sizeof(colour)));
    rfront(-1);CHECK(!got_look && !got_title[0]);steps(3);    /* the profile in use: its own tables */
    CHECK(last_block_on==was_on && !memcmp(before,last_block,was_on?sizeof(before):0));
    rfront(-1);CHECK(got_look);EQ(raw_row[0],raw_n-1);
    for(int i=0;i<raw_n;i++)rfront(-1);
    CHECK(!got_look);

    /* Film: the preset's own tables, byte for byte; the card's file missing: the camera's, still ready */
    rrear(1);CHECK(got_look && !strncmp(got_title,"Film: ",6));EQ(raw_tab,1);steps(4);
    EQ(ready_gen,gen_now);CHECK(film_on && last_block_on);
    rfront(1);CHECK(!strcmp(got_title,"Film: Portra 400") || !strncmp(got_title,"Film: ",6));steps(4);EQ(ready_gen,gen_now);
    /* Mono: the camera's own tables, every monochrome setting */
    rrear(1);EQ(raw_tab,2);CHECK(got_look && OMK_PROF_IS_MONO(got.prof) && !strncmp(got_title,"Mono: ",6));
    CHECK(got.wb==-1);steps(3);EQ(ready_gen,gen_now);CHECK(!last_block_on);
    rrear(1);EQ(raw_tab,0);EQ(raw_row[0],0);                   /* round; a list opens at its first recipe */
    rrear(-1);EQ(raw_tab,2);

    /* refused by CADDRV: the camera's dial, no look under way */
    refuse=1;rfront(1);EQ(not_mine,1);CHECK(!raw_gen);refuse=0;not_mine=0;

    rrear(1);steps(3);CHECK(last_block_on);
    ev_raw(OMK_RAW_CLOSE,0,0);CHECK(!raw_on);steps(3);
    CHECK(preview_k<0 && last_block_on==was_on && !memcmp(before,last_block,was_on?sizeof(before):0));
    CHECK((int)library.count==copies && held[0].index==index);
    int n=gives;rfront(1);EQ(gives,n);EQ(not_mine,1);
}

int main(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_fake,
        .isp_override=override,.defer=defer_job,.next=not_taken,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake,
        .raw_look=raw_look_fake,.raw_ready=raw_ready_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)studio_main;(void)strip_main;(void)film_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    load_looks();mono_writable=mono_read(api,NULL,&mono_lib);mono_sync();CHECK(studio_on && archive_writable);
    ws_autosave_on=1;block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    raw_flow();
    free(frame);free(looks);free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
