/* D114: another camera's look file and OM Kit's film presets on one card. The bank's looks come first, then the films, then the
 * recipes; each keeps its own values, an edit of either stands in for its own, and a profile that holds a film finds it
 * again when a look of the same name comes on the card, or goes. The harness is test_filmflow.c's */
#define FILM_MAIN film_main
#include "test_filmflow.c"

static struct omk_file foreign;             /* the card's LOOKS.BIN */
static omk_file *open_both(omk_mod *m,const char *name,const char *mode)
{
    if(strcmp(name,"LOOKS.BIN"))return open_file(m,name,mode);
    if(!foreign.len)return NULL;
    foreign.pos=0;return &foreign;
}
static void little(u8 *p,u32 v){for(int i=0;i<4;i++)p[i]=(u8)(v>>(8*i));}
/* An E-P7 version 3 file of 32 looks, "Portra 400", then "Film 2".. : clarity 2, blacks -3 */
static void ep7_card(void)
{
    u8 *b=foreign.data;
    foreign.len=64+64*32;memset(b,0,foreign.len);memcpy(b,"EP7B",4);
    b[4]=3;b[6]=64;little(b+12,64*32);b[24]=32;b[26]=64;
    for(int i=0;i<32;i++){
        u8 *r=b+64+64*i;
        r[0]=(u8)(i%7);r[28]=3;r[29]=2;r[32]=1;r[33]=(u8)-3;r[46]=1;
        if(i)sprintf((char *)r+48,"Film %d",i+1);else strcpy((char *)r+48,"Portra 400");
    }
    little(b+16,lb_crc2(b,16,b+20,foreign.len-20));
}
static void again(void){free(bank_recipes);bank_recipes=0;reboot();}
static void film_to(int i){open_visit();to_lists();look(0);rear(1);EQ(lib.tab,LT_FILM);front(-9);while(style.lib_item!=i){int w=style.lib_item;front(1);if(style.lib_item==w)break;}EQ(style.lib_item,i);}

static void both_flow(void)
{
    static u8 kept[OMK_ISPB_SIZE];
    struct recipe r;
    struct cm_state s;
    u32 id;

    /* our own bank: the film Portra 400 in force on profile 1 */
    int f=place_of("Portra 400")>=bank_n?place_of("Portra 400"):place_of("Portra 400 2");
    film_to(f);K(OMK_KEY_OK);rest();steps(3);CHECK(as_film(0));EQ(held[0].index,f+1);
    id=prof[0].film;CHECK(id!=0);state_get(0,&s);s.used=1;s.k=0;

    ep7_card();again();
    EQ(bank_n,32);EQ(film_looks,3);EQ(imported,35);EQ(nlooks,35);CHECK(bank_recipes && archive_writable);
    EQ(place_of("Portra 400"),0);EQ(place_of("Portra 400 2"),33);
    state_put(&s);EQ(held[0].index,34);EQ(stepped[0],34);CHECK(prof[0].film==id);   /* the film, not the look of its name */
    CHECK(!strncmp(held[0].name,"Portra 400 2",LOOK_NAME));

    /* each kind's own values */
    resolve(31,&r);EQ(r.v[EV_BLACKS],-3);EQ(r.x[RX_CLARITY],2);CHECK(!film_id_get(r.x+RX_FILM));
    resolve(33,&r);EQ(r.v[EV_BLACKS],0);EQ(r.x[RX_CLARITY],0);CHECK(film_id_get(r.x+RX_FILM)==id);
    open_visit();to_lists();look(31);K(OMK_KEY_OK);rest();steps(3);
    EQ(held[0].index,32);CHECK(!prof[0].film && prof[0].blacks==-3 && !film_on);
    film_to(33);steps(2);CHECK(as_film(0));K(OMK_KEY_OK);rest();steps(3);
    CHECK(as_film(0) && prof[0].film==id && !prof[0].blacks && !own_x[0][RX_CLARITY]);

    /* an edit of the last look and one of a film: each in its own place, and again after a restart */
    open_visit();to_lists();look(31);tool(WT_COLOUR);front(1);CHECK(wsd.dirty);to_lists();rest();
    EQ(library.count,1);EQ(library.copies[0].origin,32);EQ(origin_of(35),32);
    film_to(33);tool(WT_COLOUR);front(2);steps(3);memcpy(kept,last_block,sizeof(kept));to_lists();rest();
    EQ(library.count,2);EQ(library.copies[1].origin,ORIGIN_FILM);EQ(origin_of(36),34);EQ(lib.tab,LT_FILM);EQ(lib.n,3);
    K(OMK_KEY_OK);rest();steps(3);EQ(held[0].index,37);state_get(0,&s);s.used=1;s.k=0;
    again();
    EQ(library.count,2);EQ(library.copies[0].origin,32);EQ(library.copies[1].origin,ORIGIN_FILM);EQ(origin_of(35),32);EQ(origin_of(36),34);
    state_put(&s);EQ(held[0].index,37);dirty=1;steps(3);CHECK(!memcmp(kept,last_block,sizeof(kept)));

    /* the other camera's file off again: the film's edit still stands in for it, the look's is a recipe of its own */
    foreign.len=0;again();
    EQ(bank_n,4);EQ(nlooks,9);CHECK(!bank_recipes && library.count==2);EQ(origin_of(7),0);EQ(origin_of(8)-1,f);
    state_put(&s);EQ(held[0].index,9);dirty=1;steps(3);CHECK(!memcmp(kept,last_block,sizeof(kept)));
}
int main(void)
{
    omk_api fake={.file_open=open_both,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_fake,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)studio_main;(void)strip_main;(void)film_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    load_looks();mono_writable=mono_read(api,NULL,&mono_lib);mono_sync();
    ws_autosave_on=1;ws_base_on=ws_effects_on=mono_effects_on=1;ws_art_on=1;
    block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    both_flow();
    free(frame);free(looks);free(film_tables);free(bank_recipes);
    if(failed)return 1;
    puts("ok");return 0;
}
