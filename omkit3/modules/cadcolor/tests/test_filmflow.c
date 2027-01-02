/* D111, film looks in Studio: the key events the camera delivers, on a card with three film presets in
 * OMKIT\FILMLOOK and no recipe yet. Checks: the Film list (D290), one over Live View and applied (the preset's own
 * tables, byte for byte), the recipe an edit of it is, a black and white one's in Mono, the film kept by RECIPES.TXT, by CURRENT.DAT's state and by a
 * copy; a film missing from the card, a busy card, a still that waits for the film; and
 * nothing of it with ui = classic or without core's folder service. STUDIO_FRAME_DIR keeps the frames. The harness is
 * test_studioflow.c's, the strip's helpers test_stripflow.c's */
#define STRIP_MAIN strip_main
#include "test_stripflow.c"
#include "film_fixture.h"
#include "film_lines.h"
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
static const omk_folder folder_fake={OMK_FOLDER_VERSION,sizeof(omk_folder),folder_list,folder_open,0,0};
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
    memset(grp_last,0,sizeof(grp_last));grp_open=SK.adding=0;
    folder=no_service?0:&folder_fake;rec_folder=&rf_fake;load_looks();late_state=2;ws_autosave_on=1;
}
/* The library as RECIPES.TXT holds it: none, one kind or the other */
static void empty_card(void){file_text(F_TXT,NO_RECIPES);files[F_BAK].len=0;reboot();CHECK(archive_writable && !library.count && !mono_lib.count);}
#define FILM(i) (bank_n+(i))                /* what the Film list has, by name */

static void film(int i){tab(films[i].mono?LT_MONO:LT_COLOUR);side(lib_find(&lib,FILM(i))-lib_find(&lib,sk_item()));EQ(sk_item(),FILM(i));}

static void tabs_flow(void){                 /* D431: a film is in Colour or Mono, from A to Z with the other recipes */
    static const int order[]={LT_COLOUR,LT_MONO,LT_ART,LT_CAMERA};
    CHECK(!bank_n && film_looks==3 && imported==FILM(3) && nlooks==imported);
    EQ(place_of("MYSTOCK"),FILM(0));EQ(place_of("Tri-X 400"),FILM(2));CHECK(!strcmp(shelf_names[FILM(1)],"Portra 400"));
    open_visit();
    CHECK(film_opens==0);                                 /* no file read before a film is looked at */
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,FILM(0));     /* no recipe yet: on what there is to pick from */
    EQ(lib.n,3);EQ(lib.row[0],LR_NEW);EQ(lib.row[1],FILM(0));EQ(lib.row[2],FILM(1));
    for(int i=1;i<4;i++){rear(1);EQ(lib.tab,order[i]);}
    tab(LT_MONO);EQ(lib.n,2);EQ(lib.row[1],FILM(2));
    CHECK(!(SK.can>>SI_ADD&1));              /* nothing to add */
    for(int r=0;r<3;r++){EQ(nav_state(FILM(r)),IT_CAME);CHECK(lib_src_cb(FILM(r))==LS_FILM);}
    film(0);CHECK(!mono_visit);snapshot("films");
    CHECK((SK.can>>SI_FAV&1) && (SK.can>>SI_NEW&1) && (SK.can>>SI_DELETE&1) && !(SK.can>>SI_RENAME&1));
    K(OMK_KEY_INFO);CHECK(SK.sub==SB_CARD);snapshot("film_card");K(OMK_KEY_INFO);
    front(2);CHECK(SK.sub==SB_OPTIONS);snapshot("film_options");K(OMK_KEY_MENU);
    K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE);snapshot("film_remove");K(OMK_KEY_OK);CHECK(!SK.sub && !archive_job);      /* Keep it */
    CHECK(tap(HIT_VIEW,stop_of(LT_MONO),-1));EQ(lib.tab,LT_MONO);CHECK(tap(HIT_VIEW,stop_of(LT_COLOUR),-1));EQ(lib.tab,LT_COLOUR);
}
/* A film off the lists and back (Remove, D431): its place in a group too */
static void remove_flow(void){
    open_visit();to_lists();film(1);in_group(0);
    film(1);act(SI_DELETE);K(OMK_KEY_OK);CHECK(SK.sub==SB_DELETE);rear(1);K(OMK_KEY_OK);rest();
    EQ(colour_film[FILM(1)],LF_GONE);EQ(lib.n,2);EQ(sk_item(),FILM(0));EQ(nav_stop_any(0),0);CHECK(!SK.sub && visit);snapshot("film_removed");
    K(OMK_KEY_MENU);CHECK(!visit);reboot();EQ(colour_film[FILM(1)],LF_GONE);      /* and after the power was off */
    open_visit();to_lists();tab(LT_ADD);EQ(lib.row[0],FILM(1));side(-99);EQ(sk_item(),FILM(1));snapshot("film_add_back");
    K(OMK_KEY_OK);rest();CHECK(visit);EQ(colour_film[FILM(1)],LF_FILM);EQ(lib.tab,LT_COLOUR);EQ(sk_item(),FILM(1));EQ(nav_in(FILM(1),0),1);EQ(library.count,0);
    K(OMK_KEY_OK_UP);in_group(0);EQ(library.gr.n,0);
    /* the card refuses: as it was, and said */
    film(0);busy=1;act(SI_DELETE);K(OMK_KEY_OK);rear(1);K(OMK_KEY_OK);busy=0;rest();to_lists();
    if(colour_film[FILM(0)]==LF_GONE){tab(LT_ADD);side(-99);K(OMK_KEY_OK);rest();}
    EQ(colour_film[FILM(0)],LF_FILM);K(OMK_KEY_OK_UP);K(OMK_KEY_MENU);if(visit)K(OMK_KEY_MENU);CHECK(!visit);
}
static void apply_flow(void){
    open_visit();film(1);steps(2);
    CHECK(as_film(0) && film_opens>0 && film_on==films[1].id);      /* over Live View as FILMLOOK gives it */
    int n=film_opens;steps(3);EQ(film_opens,n);
    film(2);steps(2);CHECK(as_film(1));film(1);steps(2);CHECK(as_film(0));
    /* OK: shot with as it is, no recipe made, nothing written to the recipe file (D290) */
    K(OMK_KEY_OK);CHECK(!visit);rest();steps(3);
    EQ(library.count,0);EQ(nlooks,imported);CHECK(held[0].index==FILM(1)+1 && stepped[0]==FILM(1)+1);
    CHECK(as_film(0) && prof[0].film==films[1].id && !shown_partial && !dirty);
    CHECK(wb_mode==rx_wb_camera(RXW_DAYLIGHT));
    open_visit();EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,FILM(1));EQ(style.applied_item,FILM(1));K(OMK_KEY_MENU);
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
    /* a recipe of the film's own name, in the film's place (D432) */
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,C(0));CHECK(library.count==1 && !strcmp(shelf_names[C(0)],"Portra 400"));disk_matches();
    EQ(nav_state(C(0)),IT_CHANGED);EQ(colour_film[FILM(1)],LF_EDITED);EQ(lib.n,3);CHECK(lib_find(&lib,FILM(1))<0);
    CHECK((int)film_id_get(library.copies[0].x+RX_FILM)==id);
    CHECK(lib_src_cb(C(0))==LS_YOURS && (SK.can>>SI_FAV&1));snapshot("film_edited");
    K(OMK_KEY_OK);rest();steps(3);CHECK(!visit && !memcmp(kept,last_block,sizeof(kept)));
    reboot();                               /* the file read again: the same recipe, the same tables */
    CHECK(library.count==1 && nlooks==C(1));
    open_visit();look(C(0));steps(3);
    CHECK(!memcmp(kept,last_block,sizeof(kept)));
    /* a copy holds the film too */
    front(1);K(OMK_KEY_OK);rest();tool(WT_COLOUR);front(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();
    CHECK(library.count==2 && (int)film_id_get(library.copies[1].x+RX_FILM)==id);
    EQ(lib.tab,LT_COLOUR);EQ(style.lib_item,C(1));CHECK(!strcmp(shelf_names[C(1)],"Portra 400 2"));EQ(nav_state(C(1)),IT_OWN);
    /* Restore: the recipe in the film's place goes, and the film is there again, in its groups */
    look(C(0));in_group(0);EQ(nav_in(C(0),0),1);
    act(SI_DELETE);snapshot("film_restore");K(OMK_KEY_OK);CHECK(SK.sub==SB_DELETE);snapshot("film_restore_ask");rear(1);K(OMK_KEY_OK);rest();
    EQ(library.count,1);EQ(style.lib_item,FILM(1));EQ(nav_state(FILM(1)),IT_CAME);EQ(nav_in(FILM(1),0),1);CHECK(!strcmp(style.message,"Restored"));steps(3);K(OMK_KEY_LEFT);K(OMK_KEY_RIGHT);steps(3);CHECK(as_film(0));
    CHECK(gr_find(&library.gr,GR_EDITED,GK_FILM,"Portra 400")<0);disk_matches();K(OMK_KEY_OK_UP);in_group(0);
    K(OMK_KEY_MENU);
}
/* A black and white film: its recipes are in Mono, among the Monochrome Profiles' own */
static void mono_film_flow(void){
    open_visit();to_lists();film(2);steps(2);CHECK(as_film(1));K(OMK_KEY_OK);CHECK(!visit);rest();EQ(library.count,1);
    open_visit();EQ(lib.tab,LT_MONO);front(1);K(OMK_KEY_OK);rest();CHECK(!sk_lib());tool(WT_TONE);front(1);to_lists();rest();
    EQ(library.count,2);EQ(lib.tab,LT_MONO);EQ(style.lib_item,C(1));CHECK(!mono_visit && !strcmp(shelf_names[C(1)],"Tri-X 400 2"));snapshot("film_mono");
    tab(LT_COLOUR);EQ(lib.n,4);CHECK(lib_find(&lib,C(1))<0);
    tab(LT_MONO);EQ(style.lib_item,C(1));EQ(lib.row[1],C(1));EQ(lib.row[2],FILM(2));      /* theirs first, then the films */
    side(1);EQ(sk_item(),FILM(2));side(-1);EQ(style.lib_item,C(1));                      /* from one kind to the other */
    K(OMK_KEY_DOWN);CHECK(!sk_lib() && wsd.src==C(1));tool(WT_COLOUR);K(OMK_KEY_MENU);to_lists();EQ(lib.tab,LT_MONO);EQ(style.lib_item,C(1));
    /* in use, over the power-off too */
    K(OMK_KEY_OK);CHECK(!visit);rest();EQ(held[0].index,C(1)+1);open_visit();EQ(lib.tab,LT_MONO);EQ(style.lib_item,C(1));K(OMK_KEY_MENU);
    reboot();open_visit();tab(LT_COLOUR);tab(LT_MONO);CHECK(lib_find(&lib,C(1))>0);
    side(lib_find(&lib,C(1))-lib_find(&lib,sk_item()));
    /* a favourite of its list; deleted: still on Mono, the colour recipes stay */
    in_group(0);EQ(lib.row[1],C(1));EQ(sk_item(),C(1));
    K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,1);EQ(lib.tab,LT_MONO);EQ(sk_item(),FILM(2));CHECK(!SK.sub);EQ(nav_stop_any(0),0);snapshot("film_mono_gone");
    disk_matches();K(OMK_KEY_MENU);rest();
}
static void film_base_flow(void){                /* Start from a film, blend with one: the larger share's film */
    open_visit();to_lists();tab(LT_COLOUR);side(-99);EQ(sk_item(),LR_NEW);K(OMK_KEY_DOWN);tile(NP_ALL);from_item(FILM(1));EQ(wsd.base_src,FILM(1));snapshot("film_base");steps(3);
    CHECK(film_id_get(live_now.x+RX_FILM)==films[1].id && last_block_on);
    resolve(FILM(2),&wsd.b);wsd.blend=FILM(2);      /* as a recipe saved with a blend has it: Studio makes none any more (D462) */
    struct recipe v;
    wsd.share=40;ws_value(&wsd,&v);CHECK(film_id_get(v.x+RX_FILM)==films[1].id);
    wsd.share=60;ws_value(&wsd,&v);CHECK(film_id_get(v.x+RX_FILM)==films[2].id);
    K(OMK_KEY_MENU);CHECK(np_base());ws_discard();K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();to_lists();EQ(library.count,1);
}
/* A recipe from an older card with a film's name, not made on it: an edit of the film is saved all the same, under the next number */
static void same_name_flow(void){
    struct studio_archive was=library;
    if(visit)leave_menu();
    library.count=0;library.copies[library.count++]=was.copies[0];
    struct studio_copy *c=&library.copies[0];strcpy(c->look.name,"Portra 400");film_id_put(c->x+RX_FILM,0);sync_copies();CHECK(recipes_write(api,NULL,&library,&mono_lib));
    open_visit();to_lists();EQ(nav_state(C(0)),IT_OWN);EQ(nav_state(FILM(1)),IT_CAME);
    film(1);K(OMK_KEY_DOWN);tool(WT_COLOUR);front(2);to_lists();rest();EQ(library.count,2);EQ(sk_item(),C(1));CHECK(!strcmp(shelf_names[C(1)],"Portra 400 2"));
    EQ(nav_state(C(1)),IT_OWN);EQ(colour_film[FILM(1)],LF_FILM);EQ(colour_film[C(0)],LF_NONE);disk_matches();
    K(OMK_KEY_MENU);CHECK(!visit);library=was;CHECK(recipes_write(api,NULL,&library,&mono_lib));reboot();
}
/* The groups (D430): made, named, filled with things of every kind, renamed, deleted; on the card and back */
static void group_make(const char *name){    /* the recipe shown into a new group of that name */
    act(SI_FAV);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETS);rear(99);EQ(SK.choice,library.gr.sets);snapshot("group_new");K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME && grp_naming);snapshot("group_name");
    char *to=mono_visit?mono.name:draft_name;sk_name_from(to,name);K(OMK_KEY_OK);rest();EQ(SK.sub,SB_NONE);EQ(grp_naming,0);
}
static void groups_flow(void){
    short row[GR_ITEMS];
    open_visit();to_lists();film(1);group_make("Street");EQ(library.gr.sets,2);CHECK(!strcmp(library.gr.name[1],"Street"));EQ(nav_in(FILM(1),1),1);
    int mine=-1;look(C(0));in_group(1);mine=C(0);
    film(2);in_group(1);tab(LT_ART);side(-99);int art=sk_item();in_group(1);
    EQ(grp_items(1,row),4);EQ(row[0],FILM(1));EQ(row[1],mine);EQ(row[2],FILM(2));EQ(row[3],art);
    /* its list: on the dial before Colour, every kind in the order it was put in; no New recipe */
    sk_to_stop(1);sk_draw();EQ(nav_stop(),1);EQ(lib.n,4);side(-99);EQ(sk_item(),FILM(1));snapshot("group");
    side(1);EQ(sk_item(),mine);side(1);EQ(sk_item(),FILM(2));EQ(nav_stop(),1);side(1);EQ(sk_item(),art);EQ(nav_stop(),1);CHECK(sk_kind()==SK_STOCK);snapshot("group_mode");
    rear(1);EQ(lib.tab,LT_COLOUR);rear(-1);EQ(nav_stop(),1);EQ(sk_item(),art);       /* left on that */
    K(OMK_KEY_INFO);side(-1);EQ(sk_item(),FILM(2));K(OMK_KEY_INFO);EQ(SK.sub,SB_CARD);snapshot("group_card");K(OMK_KEY_MENU);
    /* an edit of a film keeps it there */
    side(-9);EQ(sk_item(),FILM(1));K(OMK_KEY_DOWN);tool(WT_COLOUR);front(2);to_lists();rest();EQ(library.count,2);EQ(nav_stop(),1);EQ(sk_item(),C(1));EQ(lib.n,4);
    act(SI_DELETE);K(OMK_KEY_OK);rear(1);K(OMK_KEY_OK);rest();EQ(sk_item(),FILM(1));EQ(nav_stop(),1);EQ(library.count,1);K(OMK_KEY_OK_UP);
    /* out of it while its list is up: on to the next */
    in_group(1);EQ(sk_item(),mine);EQ(lib.n,3);EQ(nav_stop(),1);
    /* INFO: another name, the same taken is refused */
    group_make("Travel");EQ(library.gr.sets,3);CHECK(!strcmp(library.gr.name[2],"Travel"));
    act(SI_FAV);K(OMK_KEY_OK);rear(1);K(OMK_KEY_INFO);CHECK(SK.sub==SB_NAME);sk_name_from(draft_name,"Travel");K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME && style.message);
    sk_name_from(draft_name,"Town 9");K(OMK_KEY_OK);rest();CHECK(SK.sub==SB_SETS && !strcmp(library.gr.name[1],"Town 9"));K(OMK_KEY_MENU);K(OMK_KEY_MENU);
    disk_matches();
    /* after the power was off: the same */
    struct groups was=library.gr;if(visit)for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
    reboot();EQ(library.gr.n,was.n);
    for(int k=0;k<=GR_EDITED;k++){static char a[GR_LINE],b[GR_LINE];gr_line(&was,k,a);gr_line(&library.gr,k,b);if(strcmp(a,b)){fprintf(stderr,"%s\n%s\n",a,b);failed++;}}
    /* the trash: asked first; Keep it, then Delete - what is in it stays */
    open_visit();to_lists();look(C(0));int n=library.gr.n;
    act(SI_FAV);K(OMK_KEY_OK);K(OMK_KEY_DELETE);CHECK(SK.sub==SB_SETS);      /* Favourites stays */
    rear(1);K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DROP && !SK.choice);snapshot("group_delete");K(OMK_KEY_OK);CHECK(SK.sub==SB_SETS && SK.choice==1);EQ(library.gr.sets,3);
    K(OMK_KEY_DELETE);K(OMK_KEY_MENU);CHECK(SK.sub==SB_SETS);EQ(library.gr.sets,3);
    K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.gr.sets,2);CHECK(!strcmp(library.gr.name[1],"Travel"));EQ(library.gr.n,n-3);EQ(library.count,1);CHECK(SK.sub==SB_SETS);snapshot("group_deleted");
    /* deleted while its own list is up */
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);sk_to_stop(1);sk_draw();EQ(nav_stop(),1);EQ(lib.n,1);
    act(SI_FAV);K(OMK_KEY_OK);rear(1);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.gr.sets,1);EQ(grp_open,0);EQ(library.gr.n,0);K(OMK_KEY_MENU);K(OMK_KEY_MENU);
    CHECK(visit);EQ(sk_item(),C(0));EQ(lib.tab,LT_COLOUR);disk_matches();
    /* six of them is all: no New group then */
    for(int i=1;i<GR_SETS;i++){char t[]="Group 0";t[6]=(char)('0'+i);group_make(t);}
    EQ(library.gr.sets,GR_SETS);act(SI_FAV);K(OMK_KEY_OK);rear(99);EQ(SK.choice,GR_SETS-1);snapshot("groups_full");
    while(library.gr.sets>1 && !failed){K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();}
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);EQ(library.gr.n,0);
    for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
}
static void mono_gone_flow(void)             /* a black and white recipe deleted: said, and the next one shown */
{
    int n=(int)mono_lib.count;
    mono_lib.copies[n]=mono_presets[4];mono_lib.count++;mono_sync();CHECK(recipes_write(api,NULL,&library,&mono_lib));
    open_visit();to_lists();tab(LT_MONO);EQ((int)mono_lib.count,n+1);mono_look_to(MONO_PRESETS+n);K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE);rear(1);K(OMK_KEY_OK);rest();
    EQ((int)mono_lib.count,n);CHECK(!SK.sub&&!strcmp(mono_visit?mono.message:style.message,"Deleted"));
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
    CHECK(film_looks==2 && imported==FILM(2) && library.count==1);
    open_visit();look(C(0));snapshot("film_gone");K(OMK_KEY_INFO);snapshot("film_gone_card");K(OMK_KEY_INFO);
    K(OMK_KEY_MENU);rest();
    film_there[0]=1;no_service=1;reboot();CHECK(!film_looks && lib_film_at<0 && nlooks==bank_n+(int)library.count);
    open_visit();tab(LT_COLOUR);rear(1);EQ(lib.tab,LT_MONO);rear(-1);   /* no Film list */
    tab(LT_COLOUR);EQ(lib.n,1+(int)library.count);
    K(OMK_KEY_MENU);rest();no_service=0;
    ui_ini="classic";reboot();CHECK(!film_looks && films_n==3 && imported==bank_n);ui_ini="strip";
}
/* The loaded file (D463): its recipes in the lists with the camera's own. Changed, the camera's version stands in the place and the name of
 * the loaded one, in a file of its own, whole; Restore, Remove and Add recipes as with a film; each file goes without the other */
static void yes(void){K(OMK_KEY_OK);CHECK(SK.sub==SB_DELETE);rear(1);K(OMK_KEY_OK);rest();K(OMK_KEY_OK_UP);}
static int mine(const char *name){char t[40];snprintf(t,sizeof(t)," %s: ",name);files[F_TXT].data[files[F_TXT].len]=0;return strstr((char *)files[F_TXT].data,t)!=0;}
static int copy_at(const char *name){for(u32 i=0;i<library.count;i++)if(!strcmp(library.copies[i].look.name,name))return C((int)i);return -1;}
static void loaded_flow(void){
    static char t[8192];static struct studio_copy came;static struct omk_file loaded;
    struct mono_look bw;int film_at_place;
    if(visit)leave_menu();
    snprintf(t,sizeof(t),"# Caduceus recipes 2, save 0\r\n%s\r\n%s\r\n%s\r\n%s\r\n%s\r\n# End: 4 recipes\r\n",film_line,"Caduceus Golden Hour: Yt6UQCv>GiI:Ug--5/V<3O0RY5&8m!QnWLY",
             film_recipes[0].line,"Caduceus Soft Warm: ?o.HzCzp<bD+qCDYGn9>3m-6PSXU&zLbN<I","Caduceus-BW Red Filter: oeV>N00031000000000000000");
    for(int i=0;i<F_COUNT;i++)files[i].len=0;
    file_text(F_LOADED,t);loaded=files[F_LOADED];reboot();
    EQ(library.count,3);EQ(mono_lib.count,1);CHECK(archive_writable && !files[F_TXT].len);
    film_at_place=C(1);came=library.copies[1];bw=mono_lib.copies[0];
    for(int i=0;i<3;i++)EQ(nav_state(C(i)),IT_CAME|IT_LOADED);
    EQ(nav_state(nlooks+MONO_PRESETS),IT_CAME|IT_LOADED);EQ(colour_film[C(0)],LF_NONE);EQ(colour_film[C(1)],LF_FILM);
    /* a favourite: the camera's file has its name, and no recipe */
    open_visit();to_lists();look(C(1));in_group(0);snapshot("loaded");
    CHECK(!(SK.can>>SI_RENAME&1) && (SK.can>>SI_DELETE&1) && !(SK.can>>SI_ADD&1));K(OMK_KEY_INFO);snapshot("loaded_card");K(OMK_KEY_MENU);
    CHECK(files[F_TXT].len && !mine("Golden Hour") && strstr((char *)files[F_TXT].data,"# End: 0 recipes"));
    /* changed: in its place, under its name, whole in the camera's file, its film too */
    K(OMK_KEY_DOWN);tool(WT_COLOUR);front(2);to_lists();rest();EQ(library.count,3);EQ(nav_state(C(1)),IT_CHANGED|IT_LOADED);
    CHECK(named(C(1),came.look.name) && mine(came.look.name) && strstr((char *)files[F_TXT].data,"# Film ") && !copy_same(&library.copies[1],&came));disk_matches();
    leave_menu();reboot();EQ(film_at_place,C(1));EQ(nav_state(C(1)),IT_CHANGED|IT_LOADED);EQ(nav_in(C(1),0),1);
    /* one of the photographer's own, after them */
    open_visit();to_lists();look(C(0));front(1);K(OMK_KEY_OK);rest();to_lists();rest();EQ(library.count,4);EQ(nav_state(C(3)),IT_OWN);CHECK(SK.can>>SI_RENAME&1);
    /* the loaded file gone: what was changed stays as a recipe, the rest goes; back: the same again */
    leave_menu();files[F_LOADED].len=0;reboot();EQ(library.count,2);EQ(mono_lib.count,0);EQ(nav_state(C(0)),IT_OWN);CHECK(named(C(0),came.look.name));EQ(nav_in(C(0),0),1);
    CHECK(film_carried_find(film_id_get(copy_x[0]+RX_FILM))!=0);
    files[F_LOADED]=loaded;reboot();EQ(library.count,4);EQ(nav_state(C(1)),IT_CHANGED|IT_LOADED);
    /* Restore */
    open_visit();to_lists();look(C(1));act(SI_DELETE);snapshot("loaded_restore");yes();CHECK(!strcmp(style.message,"Restored"));
    EQ(library.count,4);EQ(sk_item(),C(1));CHECK(copy_same(&library.copies[1],&came) && named(C(1),came.look.name));EQ(nav_state(C(1)),IT_CAME|IT_LOADED);EQ(nav_in(C(1),0),1);
    CHECK(!mine(came.look.name));disk_matches();
    /* Remove, and back by Add recipes; after a restart too */
    look(C(0));act(SI_DELETE);snapshot("loaded_remove");yes();EQ(library.count,4);EQ(colour_film[C(0)],LF_GONE);CHECK(lib_find(&lib,C(0))<0 && sk_item()!=C(0) && (SK.can>>SI_ADD&1));
    leave_menu();reboot();EQ(colour_film[C(0)],LF_GONE);open_visit();to_lists();tab(LT_ADD);EQ(lib.n,1);EQ(sk_item(),C(0));CHECK(!(SK.can>>SI_DELETE&1));snapshot("loaded_add");
    K(OMK_KEY_OK);rest();K(OMK_KEY_OK_UP);CHECK(visit);EQ(colour_film[C(0)],LF_NONE);EQ(sk_item(),C(0));CHECK(!(SK.can>>SI_ADD&1));
    /* black and white */
    tab(LT_MONO);EQ(mono_item,MONO_PRESETS);CHECK(!(SK.can>>SI_RENAME&1));
    K(OMK_KEY_DOWN);tool(MT_TONE);front(1);to_lists();rest();EQ(mono_lib.count,1);EQ(nav_state(nlooks+MONO_PRESETS),IT_CHANGED|IT_LOADED);CHECK(mine("Red Filter"));
    leave_menu();reboot();EQ(nav_state(nlooks+MONO_PRESETS),IT_CHANGED|IT_LOADED);CHECK(memcmp(mono_lib.copies[0].v,bw.v,MC_COUNT));
    open_visit();to_lists();tab(LT_MONO);act(SI_DELETE);yes();CHECK(!strcmp(mono.message,"Restored"));CHECK(!memcmp(mono_lib.copies[0].v,bw.v,MC_COUNT) && !mine("Red Filter"));EQ(nav_state(nlooks+MONO_PRESETS),IT_CAME|IT_LOADED);
    act(SI_DELETE);yes();CHECK(nav_gone(nlooks+MONO_PRESETS) && lib_find(&lib,nlooks+MONO_PRESETS)<0);snapshot("loaded_mono_gone");
    leave_menu();reboot();open_visit();to_lists();tab(LT_ADD);EQ(sk_item(),nlooks+MONO_PRESETS);K(OMK_KEY_OK);rest();K(OMK_KEY_OK_UP);
    CHECK(!nav_gone(nlooks+MONO_PRESETS) && mono_visit && mono_item==MONO_PRESETS);
    /* the loaded file put there anew while it is open: Restore does not take a recipe from another one */
    tab(LT_COLOUR);look(C(2));K(OMK_KEY_DOWN);tool(WT_COLOUR);front(2);to_lists();rest();files[F_LOADED].data[40]^=1;
    act(SI_DELETE);K(OMK_KEY_OK);rear(1);K(OMK_KEY_OK);rest();K(OMK_KEY_OK_UP);EQ(nav_state(C(2)),IT_CHANGED|IT_LOADED);files[F_LOADED]=loaded;
    leave_menu();
    /* the camera's file deleted: back to the loaded one alone, its safety copy has no say */
    CHECK(files[F_TXT].len && files[F_BAK].len);files[F_TXT].len=0;reboot();EQ(library.count,3);EQ(library.gr.n,0);for(int i=0;i<3;i++)EQ(nav_state(C(i)),IT_CAME|IT_LOADED);
    EQ(copy_at("Soft Warm"),C(2));
    for(int i=0;i<F_COUNT;i++)files[i].len=0;
}
/* Neither file, no film and no other camera's look: Studio opens on New recipe, goes round, and one can be made */
static void nothing_flow(void){
    if(visit)leave_menu();
    for(int i=0;i<F_COUNT;i++)files[i].len=0;
    no_service=1;reboot();EQ(nlooks,0);EQ(mono_lib.count,0);CHECK(archive_writable);
    for(int k=0;k<2;k++){
        open_visit();CHECK(visit);to_lists();tab(LT_COLOUR);EQ(sk_item(),LR_NEW);snapshot("nothing");
        front(1);K(OMK_KEY_MENU);K(OMK_KEY_INFO);K(OMK_KEY_MENU);front(-1);side(1);side(-1);EQ(sk_item(),LR_NEW);
        for(int i=0;i<5;i++){rear(1);K(OMK_KEY_INFO);K(OMK_KEY_MENU);}
        if(!visit)open_visit();
        to_lists();
        if(!k){leave_menu();continue;}
        tab(LT_COLOUR);K(OMK_KEY_OK);tool(WT_COLOUR);front(2);to_lists();rest();EQ(library.count,1);EQ(sk_item(),C(0));disk_matches();
        K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,0);CHECK(visit);EQ(sk_item(),LR_NEW);snapshot("nothing_again");leave_menu();
    }
    unsigned seed=5;open_visit();
    for(int i=0;i<1500;i++){
        static const u32 keys[]={OMK_KEY_OK,OMK_KEY_MENU,OMK_KEY_INFO,OMK_KEY_UP,OMK_KEY_DOWN,OMK_KEY_LEFT,OMK_KEY_RIGHT,OMK_KEY_DELETE};
        seed=seed*1103515245u+12345u;int r=(int)(seed>>16&15);
        if(!visit)open_visit();
        if(r<8)K(keys[r]);else if(r<12)rear(r&1?1:-1);else front(r&1?1:-1);
        if(!(i&15))rest();
    }
    if(visit)rest();
    no_service=0;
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
    tabs_flow();remove_flow();apply_flow();parts_flow();edit_flow();mono_film_flow();film_base_flow();same_name_flow();groups_flow();mono_gone_flow();card_flow();absent_flow();loaded_flow();
    for(int i=0;i<2;i++){open_visit();to_lists();film(i);group_make(i?"Two":"One");}
    random_flow();                          /* keys at random over films and groups */
    nothing_flow();
    free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
