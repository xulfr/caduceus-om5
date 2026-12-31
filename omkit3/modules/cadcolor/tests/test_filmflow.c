/* D111, film looks in Studio: the key events the camera delivers, on a card with three film presets in
 * OMKIT\FILMLOOK and no recipe yet. Checks: the films under Add (D271), one over Live View and applied (the preset's own
 * tables, byte for byte), the recipe it becomes, edited, the film kept by RECIPES.TXT, by CURRENT.DAT's state and by a
 * copy; a film missing from the card, a busy card, a still that waits for the film; and
 * nothing of it with ui = classic or without core's folder service. STUDIO_FRAME_DIR keeps the frames. The harness is
 * test_studioflow.c's, the strip's helpers test_stripflow.c's */
#define STRIP_MAIN strip_main
#include "test_stripflow.c"
#include "film_fixture.h"
#ifndef FILM_MAIN
#define FILM_MAIN main                      /* test_bankfilm.c and others take the harness and have their own */
#endif

#define FILMS 3
static const char *const film_names[FILMS]={"PORTRA400.ISP","TRIX.ISP","MYSTOCK.ISP"};
static struct omk_file film_files[FILMS];
static int film_there[FILMS]={1,1,1},film_opens,no_service;
static u32 folder_list(omk_mod *m,const char *dir,const char *pattern,char (*names)[OMK_NAME_MAX],u32 max){
    (void)m;CHECK(!strcmp(dir,"FILMLOOK") && !strcmp(pattern,"*.ISP"));
    u32 n=0;
    for(int i=0;i<FILMS && n<max;i++)if(film_there[i])strcpy(names[n++],film_names[i]);
    return n;
}
static omk_file *folder_open(omk_mod *m,const char *dir,const char *name){
    (void)m;CHECK(!strcmp(dir,"FILMLOOK"));film_opens++;
    for(int i=0;i<FILMS;i++)if(film_there[i] && !strcmp(name,film_names[i])){film_files[i].pos=0;return &film_files[i];}
    return NULL;
}
static const omk_folder folder_fake={OMK_FOLDER_VERSION,sizeof(omk_folder),folder_list,folder_open};
static int find_fake(omk_mod *m,const char *name,u32 v,const void **t,u32 *size){
    (void)m;
    if(no_service || strcmp(name,OMK_FOLDER_SVC) || v>OMK_FOLDER_VERSION)return -1;
    *t=&folder_fake;*size=sizeof(folder_fake);return 0;
}
static const u8 *film_isp(int f){return film_files[f].data+80;}
static int as_film(int f){return last_block_on && !memcmp(last_block,film_isp(f),OMK_ISPB_SIZE);}
static void steps(int n){while(n--)step(NULL);}
static int place_of(const char *name){for(int i=0;i<nlooks;i++)if(!strcmp(shelf_names[i],name))return i;return -1;}
static void reboot(void){                    /* the module loaded again on the card as it is */
    bank_n=imported=nlooks=films_n=film_looks=0;film_have=film_bad=0;visit=0;view.open=0;
    memset(held,0,sizeof(held));memset(own,0,sizeof(own));memset(own_x,0,sizeof(own_x));memset(own_cells,0,sizeof(own_cells));
    memset(prof,0,sizeof(prof));memset((void *)stepped,0,sizeof(stepped));memset(tab_item,-100,sizeof(tab_item));
    for(int i=0;i<LIB_TABS_ALL;i++)tab_item[i]=-100;
    load_looks();late_state=2;ws_autosave_on=1;
}
/* The library as RECIPES.TXT holds it: none, one kind or the other */
static void empty_card(void){file_text(F_TXT,NO_RECIPES);files[F_BAK].len=0;reboot();CHECK(archive_writable && !library.count && !mono_lib.count);}
#define FILM(i) (bank_n+(i))                /* what Add lists: the starters, then the films by name */

static void tabs_flow(void){
    static const int order[LIB_TABS_ALL]={LT_COLOUR,LT_MONO,LT_CAMERA,LT_ART,LT_ADD};
    CHECK(bank_n==BANK_STARTERS && film_looks==3 && imported==FILM(3) && nlooks==imported);
    EQ(place_of("MYSTOCK"),FILM(0));EQ(place_of("Tri-X 400"),FILM(2));CHECK(!strcmp(shelf_names[FILM(1)],"Portra 400"));
    open_visit();
    CHECK(film_opens==0);                                 /* no file read before a film is looked at */
    tab(LT_COLOUR);EQ(lib.n,1);                           /* no recipe yet: New recipe alone */
    for(int i=1;i<LIB_TABS_ALL;i++){rear(1);EQ(lib.tab,order[i]);}
    rear(1);EQ(lib.tab,LT_ADD);EQ(lib.n,BANK_STARTERS+MONO_PRESETS+3);
    for(int r=0;r<3;r++){EQ(lib.row[BANK_STARTERS+MONO_PRESETS+r],FILM(r));CHECK(lib_src_cb(FILM(r))==LS_FILM);}
    add_to(FILM(0));CHECK(!mono_visit);snapshot("films");
    CHECK(!(SK.can>>SI_FAV&1) && (SK.can>>SI_NEW&1) && !(SK.can>>SI_DELETE&1) && !(SK.can>>SI_RENAME&1));
    K(OMK_KEY_INFO);CHECK(SK.sub==SB_CARD);snapshot("film_card");K(OMK_KEY_INFO);
    K(OMK_KEY_UP);CHECK(SK.sub==SB_OPTIONS);rear(1);snapshot("film_options");K(OMK_KEY_MENU);
    CHECK(tap(HIT_VIEW,1,-1));EQ(lib.tab,LT_MONO);tap(HIT_VIEW,LIB_TABS_ALL-1,-1);EQ(lib.tab,LT_ADD);
}
static void apply_flow(void){
    open_visit();add_to(FILM(1));steps(2);
    CHECK(as_film(0) && film_opens>0 && film_on==films[1].id);      /* over Live View as FILMLOOK gives it */
    int n=film_opens;steps(3);EQ(film_opens,n);
    front(1);steps(2);CHECK(as_film(1));front(-1);steps(2);CHECK(as_film(0));
    /* OK: a recipe of that name, the film's tables as they are, and in use at once (D271) */
    K(OMK_KEY_OK);CHECK(!visit);rest();steps(3);open_visit();rest();steps(2);
    EQ(library.count,1);EQ(nlooks,C(1));CHECK(!strcmp(shelf_names[C(0)],"Portra 400"));disk_matches();
    CHECK(as_film(0) && held[0].index==C(0)+1 && prof[0].film==films[1].id && !shown_partial && !dirty);
    CHECK(wb_mode==rx_wb_camera(RXW_DAYLIGHT));
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,C(0));K(OMK_KEY_MENU);
    /* a C1-C4 recall or a power-off: the state gives the film back */
    struct cm_state s;state_get(0,&s);
    memset(&prof[0],0,sizeof(prof[0]));memset(own_x[0],0,sizeof(own_x[0]));held[0].index=0;own[0].on=0;
    dirty=1;steps(2);CHECK(!as_film(0));
    state_put(&s);steps(2);CHECK(as_film(0) && held[0].index==C(0)+1);
}
static void edit_flow(void){
    int id=(int)films[1].id;
    open_visit();to_lists();look(C(0));
    K(OMK_KEY_DOWN);CHECK(!sk_lib());steps(2);CHECK(as_film(0));      /* opened, nothing changed: still the film */
    tool(WT_COLOUR);snapshot("film_hsl");front(3);steps(3);
    CHECK(last_block_on && !as_film(0) && !memcmp(last_block+OMK_ISPB_GAMMA,film_isp(0)+OMK_ISPB_GAMMA,3*512));
    CHECK(memcmp(last_block+OMK_ISPB_SECTORS,film_isp(0)+OMK_ISPB_SECTORS,OMK_ISPB_SIZE-OMK_ISPB_SECTORS));
    tool(WT_TONE);rear(-9);rear(2);front(2);steps(3);snapshot("film_tone");
    CHECK(memcmp(last_block+OMK_ISPB_TONE,film_isp(0)+OMK_ISPB_TONE,512));
    static u8 kept[OMK_ISPB_SIZE];memcpy(kept,last_block,sizeof(kept));
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();
    CHECK(library.count==1 && !strcmp(shelf_names[C(0)],"Portra 400"));disk_matches();     /* in its place, under its name */
    CHECK((int)film_id_get(library.copies[0].x+RX_FILM)==id);
    CHECK(lib_src_cb(C(0))==LS_YOURS && (SK.can>>SI_FAV&1));snapshot("film_edited");
    K(OMK_KEY_OK);rest();steps(3);CHECK(!visit && !memcmp(kept,last_block,sizeof(kept)));
    reboot();                               /* the file read again: the same recipe, the same tables */
    CHECK(library.count==1 && nlooks==C(1));
    open_visit();look(C(0));steps(3);
    CHECK(!memcmp(kept,last_block,sizeof(kept)));
    /* a copy holds the film too */
    K(OMK_KEY_UP);K(OMK_KEY_OK);rest();tool(WT_COLOUR);front(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();
    CHECK(library.count==2 && (int)film_id_get(library.copies[1].x+RX_FILM)==id);
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,C(1));
    /* the changed one deleted, the film under Add as it is: it can be added again */
    look(C(0));K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE);rear(1);K(OMK_KEY_OK);rest();
    EQ(library.count,1);add_to(FILM(1));steps(3);CHECK(as_film(0));
    K(OMK_KEY_OK);CHECK(!visit);rest();open_visit();rest();EQ(library.count,2);CHECK(!strcmp(shelf_names[C(1)],"Portra 400"));
    K(OMK_KEY_MENU);
}
static void film_base_flow(void){                /* Start from a film, blend with one: the larger share's film */
    open_visit();to_lists();add_to(1);K(OMK_KEY_DOWN);tool(WT_BASE);row_top();
    rear(-20);while(wsd.base_src!=FILM(1) && SK.on){int b=wsd.base_src;rear(1);if(wsd.base_src==b)break;}EQ(wsd.base_src,FILM(1));snapshot("film_base");steps(3);
    CHECK(film_id_get(live_now.x+RX_FILM)==films[1].id && last_block_on);
    row_at(1);for(int i=0;i<40 && wsd.blend!=FILM(2);i++)rear(1);EQ(wsd.blend,FILM(2));
    struct recipe v;
    wsd.share=40;ws_value(&wsd,&v);CHECK(film_id_get(v.x+RX_FILM)==films[1].id);
    wsd.share=60;ws_value(&wsd,&v);CHECK(film_id_get(v.x+RX_FILM)==films[2].id);
    ws_discard();K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();EQ(library.count,2);
}
static int waits;
static u32 state_fake(omk_stillready_state *s){s->waiting=(u32)waits;return 0;}
static void card_flow(void){
    static const omk_stillready fake_sr={OMK_STILLREADY_VERSION,sizeof(omk_stillready),0,sr_hold_fake,state_fake};
    if(visit)shelf_over(visit,0,0);
    rest();preview_k=-1;
    prof[0].film=films[1].id;film_have=0;last_block_on=0;dirty=1;busy=1;sready=&fake_sr;sready_keys=~0u;waits=0;
    publish(OMK_PROF_COLOR(1));CHECK(!last_block_on && dirty && sr_k==1u<<KEY_CP);   /* a picture being written: later */
    waits=1;publish(OMK_PROF_COLOR(1));CHECK(last_block_on && !dirty && sr_k==0);    /* a still waits for the film: now */
    busy=0;sready=0;
    /* gone from the card, then damaged: the camera's colours with the recipe's settings, asked for once, nothing waits */
    for(int k=0;k<2;k++){
        film_there[0]=k;film_files[0].data[200]^=1;film_have=film_bad=0;dirty=1;prof[0].hue[0]=3;
        int n=film_opens;
        publish(OMK_PROF_COLOR(1));CHECK(!dirty && !shown_partial && last_block_on && film_opens==n+1);
        CHECK(last_block[OMK_ISPB_PRESENT]==OMK_ISPB_P_SHIFTS);
        dirty=1;publish(OMK_PROF_COLOR(1));EQ(film_opens,n+1);
        struct recipe r;neutral(&r);film_id_put(r.x+RX_FILM,films[1].id);
        CHECK(!strcmp(lib_film_cb(&r)->name,"Not on card"));
        film_files[0].data[200]^=1;
    }
    film_there[0]=1;film_bad=0;
}
static void absent_flow(void){              /* the folder without a file a recipe names; no service; the old panels */
    film_there[0]=0;reboot();
    CHECK(film_looks==2 && imported==FILM(2) && library.count==2);
    open_visit();look(C(1));snapshot("film_gone");K(OMK_KEY_INFO);snapshot("film_gone_card");K(OMK_KEY_INFO);
    K(OMK_KEY_MENU);rest();
    film_there[0]=1;no_service=1;reboot();CHECK(!film_looks && nlooks==bank_n+(int)library.count);
    open_visit();tab(LT_ADD);EQ(lib.n,BANK_STARTERS+MONO_PRESETS);tab(LT_COLOUR);EQ(lib.n,1+(int)library.count);
    K(OMK_KEY_MENU);rest();no_service=0;
    ui_ini="classic";reboot();CHECK(!film_looks && films_n==3 && imported==bank_n);ui_ini="strip";
}
int FILM_MAIN(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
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
    (void)studio_main;(void)strip_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;
    empty_card();CHECK(studio_on && SK.on && archive_writable);
    block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    tabs_flow();apply_flow();edit_flow();film_base_flow();card_flow();absent_flow();
    free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
