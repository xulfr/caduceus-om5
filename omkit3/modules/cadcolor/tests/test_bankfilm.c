/* D114, D271: another camera's looks and OMKit's film presets on one card. Under Add the looks come first, then the films, each
 * with its own values; a recipe made from either is the photographer's, and a profile that holds one finds it again when
 * the other camera's folder comes on the card, or goes. The harness is test_filmflow.c's, the folder test_bankflow.c's */
#define FILM_MAIN film_main
#include "test_filmflow.c"
#define BANK_MAIN bank_main
#include "test_bankflow.c"

static int find_both(omk_mod *m,const char *name,u32 v,const void **t,u32 *size)
{
    return !strcmp(name,OMK_CARDREAD_SVC)?find_svc(m,name,v,t,size):find_fake(m,name,v,t,size);
}
static void again(void){root_lists=root_opens=0;watched_files[0]=0;reboot();}
static void take(int i){open_visit();to_lists();add_to(i);steps(2);K(OMK_KEY_OK);CHECK(!visit);rest();steps(3);open_visit();rest();steps(2);}

static void both_flow(void)
{
    static u8 kept[OMK_ISPB_SIZE];
    struct recipe r;
    struct cm_state s;
    u32 id;

    /* the film Portra 400 in force on profile 1, no recipe made */
    open_visit();to_lists();film(1);K(OMK_KEY_OK);rest();steps(3);open_visit();to_lists();
    CHECK(as_film(0));EQ(held[0].index,FILM(1)+1);EQ(library.count,0);
    id=prof[0].film;CHECK(id!=0);state_get(0,&s);s.used=1;s.k=0;K(OMK_KEY_MENU);

    ep7_card("Portra 400");again();
    EQ(bank_n,FIRST+32);EQ(film_looks,3);EQ(imported,FIRST+35);EQ(nlooks,C(0));CHECK(archive_writable);
    CHECK(!strcmp(shelf_names[FIRST],"Portra 400") && !strcmp(shelf_names[FILM(1)],"Portra 400"));
    state_put(&s);EQ(held[0].index,FILM(1)+1);EQ(stepped[0],FILM(1)+1);CHECK(prof[0].film==id);   /* the film, not a look of its name */

    /* each kind's own values */
    resolve(FIRST+31,&r);EQ(r.v[EV_BLACKS],-3);EQ(r.x[RX_CLARITY],2);CHECK(!film_id_get(r.x+RX_FILM));
    resolve(FILM(1),&r);EQ(r.v[EV_BLACKS],0);EQ(r.x[RX_CLARITY],0);CHECK(film_id_get(r.x+RX_FILM)==id);
    /* a recipe made from the film, and that look, whose name the film has: each with a name of its own */
    open_visit();to_lists();film(1);K(OMK_KEY_UP);K(OMK_KEY_OK);rest();to_lists();rest();EQ(library.count,1);CHECK(!strcmp(shelf_names[C(0)],"Portra 400 2"));
    take(FIRST);EQ(library.count,2);CHECK(!strcmp(shelf_names[C(1)],"Portra 400 3"));
    EQ(held[0].index,C(1)+1);CHECK(!prof[0].film && prof[0].blacks==-3 && !film_on);
    look(C(0));steps(2);CHECK(as_film(0));K(OMK_KEY_OK);rest();steps(3);
    CHECK(as_film(0) && prof[0].film==id && !prof[0].blacks && !own_x[0][RX_CLARITY]);

    /* both changed: each in its own place, and again after a restart without that folder */
    open_visit();to_lists();look(C(1));tool(WT_COLOUR);front(1);CHECK(wsd.dirty);to_lists();rest();
    look(C(0));tool(WT_COLOUR);front(2);steps(3);memcpy(kept,last_block,sizeof(kept));to_lists();rest();
    EQ(library.count,2);K(OMK_KEY_OK);rest();steps(3);EQ(held[0].index,C(0)+1);state_get(0,&s);s.used=1;s.k=0;
    for(int there=1;there>=0;there--){
        if(!there)root_files[R_EP7].f.len=0;
        again();
        EQ(library.count,2);EQ(imported,FIRST+3+32*there);disk_matches();
        state_put(&s);EQ(held[0].index,C(0)+1);dirty=1;steps(3);CHECK(!memcmp(kept,last_block,sizeof(kept)));
    }
}
int main(void)
{
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_both,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)studio_main;(void)strip_main;(void)film_main;(void)bank_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;
    empty_card();
    block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    both_flow();
    free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
