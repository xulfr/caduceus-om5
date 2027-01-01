/* D111, film looks in Studio: the key events the camera delivers, on a card with three film presets in
 * OMKIT\FILMLOOK and no recipe yet. Checks: the Film list (D290), one over Live View and applied (the preset's own
 * tables, byte for byte), the recipe an edit of it is, a black and white one's in Mono, the film kept by RECIPES.TXT, by CURRENT.DAT's state and by a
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
#define FILM(i) (bank_n+(i))                /* what the Film list has, by name */

static void film(int i){tab(LT_FILM);side(lib_find(&lib,FILM(i))-lib_find(&lib,sk_item()));EQ(sk_item(),FILM(i));}

static void tabs_flow(void){
    static const int order[]={LT_COLOUR,LT_FILM,LT_MONO,LT_CAMERA,LT_ART};
    CHECK(bank_n==BANK_STARTERS && film_looks==3 && imported==FILM(3) && nlooks==imported);
    EQ(place_of("MYSTOCK"),FILM(0));EQ(place_of("Tri-X 400"),FILM(2));CHECK(!strcmp(shelf_names[FILM(1)],"Portra 400"));
    for(int i=0;i<BANK_STARTERS;i++)for(int k=0;k<3;k++)CHECK(strcmp(shelf_names[i],films[k].name));     /* one Portra 400 (D291) */
    open_visit();
    CHECK(film_opens==0);                                 /* no file read before a film is looked at */
    EQ(lib.tab,LT_FILM);                                  /* no recipe yet: on what there is to pick from */
    tab(LT_COLOUR);EQ(lib.n,1);                           /* New recipe alone */
    for(int i=1;i<5;i++){rear(1);EQ(lib.tab,order[i]);}
    rear(1);EQ(lib.tab,LT_ART);tab(LT_ADD);EQ(lib.n,BANK_STARTERS+MONO_PRESETS);snapshot("add_list");
    for(int r=0;r<lib.n;r++)CHECK(lib_src_cb(lib.row[r])==LS_STARTER);
    tab(LT_FILM);EQ(lib.n,3);
    for(int r=0;r<3;r++){EQ(lib.row[r],FILM(r));CHECK(lib_src_cb(FILM(r))==LS_FILM);}
    film(0);CHECK(!mono_visit);snapshot("films");
    CHECK(!(SK.can>>SI_FAV&1) && (SK.can>>SI_NEW&1) && !(SK.can>>SI_DELETE&1) && !(SK.can>>SI_RENAME&1));
    K(OMK_KEY_INFO);CHECK(SK.sub==SB_CARD);snapshot("film_card");K(OMK_KEY_INFO);
    front(2);CHECK(SK.sub==SB_OPTIONS);snapshot("film_options");K(OMK_KEY_MENU);
    K(OMK_KEY_DELETE);CHECK(!SK.sub && !strcmp(style.message,"Films stay as they are"));
    CHECK(tap(HIT_VIEW,2,-1));EQ(lib.tab,LT_MONO);CHECK(tap(HIT_VIEW,1,-1));EQ(lib.tab,LT_FILM);
}
static void apply_flow(void){
    open_visit();film(1);steps(2);
    CHECK(as_film(0) && film_opens>0 && film_on==films[1].id);      /* over Live View as FILMLOOK gives it */
    int n=film_opens;steps(3);EQ(film_opens,n);
    side(1);steps(2);CHECK(as_film(1));side(-1);steps(2);CHECK(as_film(0));
    /* OK: shot with as it is, no recipe made, nothing written to the recipe file (D290) */
    K(OMK_KEY_OK);CHECK(!visit);rest();steps(3);
    EQ(library.count,0);EQ(nlooks,imported);CHECK(held[0].index==FILM(1)+1 && stepped[0]==FILM(1)+1);
    CHECK(as_film(0) && prof[0].film==films[1].id && !shown_partial && !dirty);
    CHECK(wb_mode==rx_wb_camera(RXW_DAYLIGHT));
    open_visit();EQ(lib.tab,LT_FILM);EQ(style.lib_item,FILM(1));EQ(style.applied_item,FILM(1));K(OMK_KEY_MENU);
    /* opened for editing and left as it is: the same */
    open_visit();K(OMK_KEY_DOWN);CHECK(!sk_lib());K(OMK_KEY_OK);CHECK(!visit);rest();steps(3);EQ(library.count,0);CHECK(as_film(0) && held[0].index==FILM(1)+1);
    /* a C1-C4 recall or a power-off: the state gives the film back, at another place of the list too */
    struct cm_state s;state_get(0,&s);
    for(int k=0;k<2;k++){
        memset(&prof[0],0,sizeof(prof[0]));memset(own_x[0],0,sizeof(own_x[0]));held[0].index=0;own[0].on=0;
        dirty=1;steps(2);CHECK(!as_film(0));
        if(k)s.index=(u8)(FILM(0)+1);
        state_put(&s);steps(2);CHECK(as_film(0) && held[0].index==FILM(1)+1);
    }
}
/* D341: parts of the film given up: those are the camera's own with the sliders, the others stay the film's to the byte */
static int part_is(int f,int at,int n){return !memcmp(last_block+at,film_isp(f)+at,(size_t)n);}
static void parts_to(struct cm_state *s,int parts,int sat){
    signed char x[RX_COUNT];cm_x_get(s,x);x[RX_PARTS]=(signed char)parts;x[RX_SAT]=(signed char)sat;cm_x_set(s,x);state_put(s);steps(2);
}
static void parts_flow(void){
    struct cm_state s,was;
    u32 all=OMK_ISPB_P_MATRIX|OMK_ISPB_P_GAMMA|OMK_ISPB_P_TONE|OMK_ISPB_P_GAINS|OMK_ISPB_P_SECTORS;
    int cb=(int)omk_ispb_u16(film_isp(0),OMK_ISPB_CB);
    state_get(0,&s);was=s;mode_known=0;
    parts_to(&s,0,-4);                      /* Saturation over the film's own gains: nothing else changes */
    EQ(block_parts(),all);EQ(block16(OMK_ISPB_CB),(cb*16+10)/20);
    CHECK(part_is(0,OMK_ISPB_MATRIX,18) && part_is(0,OMK_ISPB_GAMMA,OMK_ISPB_SIZE-OMK_ISPB_GAMMA));
    parts_to(&s,FILM_P_SAT,0);              /* given up, at 0: the camera's */
    EQ(block_parts(),all&~(u32)OMK_ISPB_P_GAINS);CHECK(!shown_partial && part_is(0,OMK_ISPB_MATRIX,18) && part_is(0,OMK_ISPB_GAMMA,OMK_ISPB_SIZE-OMK_ISPB_GAMMA));
    parts_to(&s,FILM_P_SAT,4);              /* over the camera's gains: once they are known */
    EQ(block_parts(),all&~(u32)OMK_ISPB_P_GAINS);CHECK(shown_partial);
    mode_known=1;steps(2);EQ(block_parts(),all);EQ(block16(OMK_ISPB_CB),360);CHECK(!shown_partial);
    s.v[EV_HUE+2]=3;s.v[EV_MIX+1]=2;
    parts_to(&s,FILM_P_SHIFTS|FILM_P_COLOUR,0);
    EQ(block_parts(),OMK_ISPB_P_MATRIX|OMK_ISPB_P_GAMMA|OMK_ISPB_P_TONE|OMK_ISPB_P_GAINS|OMK_ISPB_P_SHIFTS);
    CHECK(part_is(0,OMK_ISPB_CB,4) && part_is(0,OMK_ISPB_GAMMA,OMK_ISPB_SECTOR_MASK-OMK_ISPB_GAMMA) && !part_is(0,OMK_ISPB_MATRIX,18));
    {u8 want[OMK_ISPB_SIZE]={0};signed char h[12]={0},l[12]={0};h[2]=3;col_put_hsl(want,h,l);col_put_mix_wb_k(want,(const signed char *)s.v+EV_MIX,0,0,128,128);
     CHECK(!memcmp(want+OMK_ISPB_SECTORS,last_block+OMK_ISPB_SECTORS,12*OMK_ISPB_REC_SIZE) && !memcmp(want+OMK_ISPB_MATRIX,last_block+OMK_ISPB_MATRIX,18));}
    tone_known=1;s.curve=(struct rx_curve){2,{0,20,255,255}};
    parts_to(&s,FILM_P_TONE,0);             /* the curve over the camera's tone, not the film's */
    EQ(block_parts(),all&~(u32)OMK_ISPB_P_GAMMA);CHECK(!part_is(0,OMK_ISPB_TONE,512) && part_is(0,OMK_ISPB_CB,4));
    {u16 cam[256],want[256];u32 id;camera_tone_fake(0,0,cam,&id);rc_nodes(&s.curve,cam,want);EQ(block16(OMK_ISPB_TONE+2*100),want[100]);}
    parts_to(&s,FILM_P_ALL,0);              /* nothing of it left */
    EQ(block_parts(),OMK_ISPB_P_MATRIX|OMK_ISPB_P_TONE|OMK_ISPB_P_SHIFTS);
    state_put(&was);steps(2);CHECK(as_film(0));tone_known=mode_known=0;
}
static void edit_flow(void){
    int id=(int)films[1].id;
    open_visit();to_lists();film(1);
    K(OMK_KEY_DOWN);CHECK(!sk_lib());steps(2);CHECK(as_film(0));      /* opened, nothing changed: still the film */
    tool(WT_COLOUR);snapshot("film_hsl");front(3);steps(3);
    CHECK(last_block_on && !as_film(0) && !memcmp(last_block+OMK_ISPB_GAMMA,film_isp(0)+OMK_ISPB_GAMMA,3*512));
    CHECK(memcmp(last_block+OMK_ISPB_SECTORS,film_isp(0)+OMK_ISPB_SECTORS,OMK_ISPB_SIZE-OMK_ISPB_SECTORS));
    tool(WT_TONE);rear(-9);rear(2);front(2);steps(3);snapshot("film_tone");
    CHECK(memcmp(last_block+OMK_ISPB_TONE,film_isp(0)+OMK_ISPB_TONE,512));
    static u8 kept[OMK_ISPB_SIZE];memcpy(kept,last_block,sizeof(kept));
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();
    /* a recipe with the next number of the film's name; the film is as it was */
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,C(0));CHECK(library.count==1 && !strcmp(shelf_names[C(0)],"Portra 400 2"));disk_matches();
    CHECK((int)film_id_get(library.copies[0].x+RX_FILM)==id);
    CHECK(lib_src_cb(C(0))==LS_YOURS && (SK.can>>SI_FAV&1));snapshot("film_edited");
    K(OMK_KEY_OK);rest();steps(3);CHECK(!visit && !memcmp(kept,last_block,sizeof(kept)));
    open_visit();film(1);steps(3);CHECK(as_film(0));K(OMK_KEY_MENU);
    reboot();                               /* the file read again: the same recipe, the same tables */
    CHECK(library.count==1 && nlooks==C(1));
    open_visit();look(C(0));steps(3);
    CHECK(!memcmp(kept,last_block,sizeof(kept)));
    /* a copy holds the film too */
    front(1);K(OMK_KEY_OK);rest();tool(WT_COLOUR);front(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();
    CHECK(library.count==2 && (int)film_id_get(library.copies[1].x+RX_FILM)==id);
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,C(1));CHECK(!strcmp(shelf_names[C(1)],"Portra 400 3"));
    K(OMK_KEY_MENU);
}
/* A black and white film: its recipes are in Mono, among the Monochrome Profiles' own */
static void mono_film_flow(void){
    int m;
    open_visit();to_lists();film(2);steps(2);CHECK(as_film(1));K(OMK_KEY_OK);CHECK(!visit);rest();EQ(library.count,2);
    open_visit();EQ(lib.tab,LT_FILM);front(1);K(OMK_KEY_OK);rest();CHECK(!sk_lib());tool(WT_TONE);front(1);to_lists();rest();
    EQ(library.count,3);EQ(lib.tab,LT_MONO);EQ(style.lib_item,C(2));CHECK(!mono_visit && !strcmp(shelf_names[C(2)],"Tri-X 400 2"));snapshot("film_mono");
    tab(LT_COLOUR);EQ(lib.n,3);CHECK(lib_find(&lib,C(2))<0);
    tab(LT_MONO);EQ(style.lib_item,C(2));EQ(lib.row[lib.n-1],C(2));
    m=lib.n;side(-1);CHECK(m==2?mono_visit:1);side(1);EQ(style.lib_item,C(2));                      /* from one kind to the other */
    K(OMK_KEY_DOWN);CHECK(!sk_lib() && wsd.src==C(2));tool(WT_COLOUR);K(OMK_KEY_MENU);to_lists();EQ(lib.tab,LT_MONO);EQ(style.lib_item,C(2));
    /* in use, over the power-off too */
    K(OMK_KEY_OK);CHECK(!visit);rest();EQ(held[0].index,C(2)+1);open_visit();EQ(lib.tab,LT_MONO);EQ(style.lib_item,C(2));K(OMK_KEY_MENU);
    reboot();open_visit();tab(LT_COLOUR);tab(LT_MONO);CHECK(lib_find(&lib,C(2))>0);
    side(lib_find(&lib,C(2))-lib_find(&lib,sk_item()));
    /* a favourite of its list; deleted: still on Mono, the colour recipes stay */
    front(2);K(OMK_KEY_OK);rest();K(OMK_KEY_MENU);EQ(lib.row[1],C(2));EQ(sk_item(),C(2));
    K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,2);EQ(lib.tab,LT_MONO);CHECK(mono_visit && !SK.sub);snapshot("film_mono_gone");
    disk_matches();K(OMK_KEY_MENU);rest();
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
    film_there[0]=1;no_service=1;reboot();CHECK(!film_looks && lib_film_at<0 && nlooks==bank_n+(int)library.count);
    open_visit();tab(LT_COLOUR);rear(1);EQ(lib.tab,LT_MONO);rear(-1);   /* no Film list */
    tab(LT_ADD);EQ(lib.n,BANK_STARTERS+MONO_PRESETS);tab(LT_COLOUR);EQ(lib.n,1+(int)library.count);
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
    tabs_flow();apply_flow();parts_flow();edit_flow();mono_film_flow();film_base_flow();card_flow();absent_flow();
    free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
