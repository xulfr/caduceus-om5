/* D120, recipes on a RAW in Play (rawedit.h): the event "caddrv.raw_edit" as CADDRV raises it. Checks: the lists and rows the
 * dials go through and their names, "the profile in use" before the first; what the look carries for a colour recipe, a
 * film and a monochrome one; its tables in force before raw_ready says so, not before; all as it was after CLOSE; no
 * settings, library or profile written. Then Studio over its Yes / No (D390): what opens it, that only the record button and
 * OK have anything developed, the tools on a draft no recipe sees, and Studio over Live View as it was left. The harness is test_filmflow.c's */
#define FILM_MAIN film_main
#include "test_filmflow.c"
#include "starters_file.h"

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
static char comment[200],raw_text[200];
static int comments;
static int comment_fake(omk_mod *m,const char *t){(void)m;comments++;CHECK(!t||strlen(t)<=PN_MAX);strcpy(comment,t?t:"");return 0;}
static void raw_note_fake(omk_mod *m,const char *t){(void)m;strcpy(raw_text,t);}
/* The note of the look on a photo: undone with the very tables that are in force now */
static int noted(const char *name,int film){
    static struct ph_mem mem;
    prof_t p;
    ph.info.has=PJ_HAS_MODE|PJ_HAS_COMMENT;ph.info.mode=(u16)(PJ_M_CP1+raw_slot(0));
    memset(ph.info.comment,' ',PJ_COMMENT);memcpy(ph.info.comment,raw_text,strlen(raw_text));
    if(!ph_noted(&p)||strcmp(ph.note.name,name)||!!p.film!=film)return 0;
    ph_m=&mem;                              /* core.photo's, once a photo is opened */
    if(film)return ph_recipe(&p,1)==1&&!memcmp(ph_m->block,last_block,sizeof(ph_m->block));
    return 1;
}
static void not_taken(omk_ev *ev){(void)ev;not_mine++;}
static void ev_raw(u32 what,u32 key,int n){omk_ev_raw_edit d={.what=what,.key=key,.steps=n};on_raw(0,&d,0);}
static void rfront(int n){ev_raw(OMK_RAW_DIAL,OMK_KEY_DIAL_FRONT,n);}
static void rrear(int n){ev_raw(OMK_RAW_DIAL,OMK_KEY_DIAL_REAR,n);}

static void rkey(u32 key){ev_raw(OMK_RAW_KEY,key,0);}

/* ---- Studio over the preview ---- */
static int over_refuse,busy_now,over_up;
static omk_visit_fn over_fn;
static u32 over_begin(omk_mod *m,u32 screen,omk_visit_fn end,void *ctx){
    if(screen!=OMK_UI_RAWEDIT)return begin(m,screen,end,ctx);
    CHECK(raw_on&&!ctx&&!over_up);if(over_refuse)return 0;
    over_fn=end;over_up=1;return ++generation;
}
static int over_end(omk_mod *m,u32 g){if(over_up)over_up=0;return end_visit(m,g);}
static void sk(u32 key,int n){omk_ev_raw_edit d={.what=OMK_RAW_KEY,.key=key,.steps=n,.busy=(u32)busy_now};on_raw(0,&d,0);}
#define RED sk(OMK_KEY_REC,0)
static struct studio_copy lib_was[STUDIO_COPIES+4];
static prof_t prof_was[PROFILES];
static struct ws_draft wsd_was;
static int cursor_was,nlib;
static int writes_now(void){return writes+mono_writes+se_writes+cp_writes+selects;}
static void keep_all(void){
    nlib=(int)library.count;memcpy(lib_was,library.copies,sizeof(*lib_was)*(size_t)nlib);memcpy(prof_was,prof,sizeof(prof_was));
    wsd_was=wsd;cursor_was=view.cursor;
}
static void all_kept(void){
    CHECK((int)library.count==nlib&&!memcmp(lib_was,library.copies,sizeof(*lib_was)*(size_t)nlib)&&!memcmp(prof_was,prof,sizeof(prof_was)));
    CHECK(!memcmp(&wsd_was,&wsd,sizeof(wsd))&&view.cursor==cursor_was);
}
static int as_film_item(int it){return film_at(it)>=0;}
/* the list's entry: once for each change, the camera's word back with Studio's strip off; refused: not asked again */
static char entry_is[24];
static int entry_calls,entry_refuse;
static int entry_fake(omk_mod *m,u32 prof,const char *t){
    if(prof!=OMK_NAME_RAW_CURRENT)return name_fake(m,prof,t);
    entry_calls++;if(entry_refuse)return -3;
    snprintf(entry_is,sizeof(entry_is),"%s",t?t:"");return 0;
}
static void entry_name_flow(void){
    steps(3);CHECK(!strcmp(entry_is,"Studio"));EQ(entry_calls,1);
    rs_studio=0;steps(3);CHECK(!entry_is[0]);EQ(entry_calls,2);
    entry_refuse=1;rs_studio=1;steps(3);EQ(entry_calls,3);CHECK(!entry_is[0]);
}
static void studio_over(void){
    int n,hue,saved=writes_now();
    static prof_t first;

    if(visit)shelf_over(visit,0,0);
    rest();steps(3);not_mine=0;keep_all();
    /* what opens it: the preview made and seen (D395), a dial, INFO, the record button; it shows the strip, develops nothing, and that event is used up */
    static const u32 by[5][2]={{OMK_RAW_SHOWN,0},{OMK_RAW_DIAL,OMK_KEY_DIAL_FRONT},{OMK_RAW_DIAL,OMK_KEY_DIAL_REAR},{OMK_RAW_KEY,OMK_KEY_INFO},{OMK_RAW_KEY,OMK_KEY_REC}};
    for(int i=0;i<5;i++){
        ev_raw(OMK_RAW_OPEN,0,0);n=gives;int f=draws;
        ev_raw(by[i][0],by[i][1],by[i][0]==OMK_RAW_DIAL);
        CHECK(rs_on&&over_up&&visit==generation&&draws>f&&!not_mine);EQ(gives,n);EQ(sk_item(),raw_list.row[0]);EQ(lib.tab,LT_COLOUR);
        CHECK(!strcmp(rs_said,"Preview: profile in use")&&style.photo_sign==2);
        sk(OMK_KEY_MENU,0);CHECK(!rs_on&&!over_up&&!visit&&raw_on);EQ(gives,n);
        ev_raw(OMK_RAW_CLOSE,0,0);all_kept();rs_item=-1;
    }
    /* the lists: nothing developed by a dial or an arrow; the record button once, then not again for the same */
    ev_raw(OMK_RAW_OPEN,0,0);rkey(OMK_KEY_INFO);n=gives;
    sk(OMK_KEY_DIAL_FRONT,1);EQ(sk_item(),raw_list.row[1]);sk(OMK_KEY_RIGHT,0);EQ(sk_item(),raw_list.row[2]);sk(OMK_KEY_LEFT,0);EQ(sk_item(),raw_list.row[1]);
    EQ(gives,n);RED;EQ(gives,n+1);CHECK(SK.fold&&!strcmp(got_title+8,looks[raw_list.row[1]].name)&&style.photo_sign==1);
    CHECK(!strncmp(rs_said,"Preview: ",9)&&!strcmp(rs_said+9,got_title+8));
    steps(4);EQ(ready_gen,gen_now);CHECK(last_block_on);
    RED;EQ(gives,n+1);CHECK(!SK.fold);
    sk(OMK_KEY_DELETE,0);CHECK(!SK.sub);                       /* no recipe is deleted here */
    /* the Play button hides it (D460); a recipe is not seen here before the red button, so every key but Play brings it back first */
    {int h,at=sk_item();
     sk(OMK_KEY_PLAY,0);sk(OMK_KEY_PLAY_UP,0);studio_hits(&h);CHECK(rs_on&&SK.hide&&!h);
     sk(OMK_KEY_DIAL_FRONT,1);CHECK(!SK.hide);EQ(sk_item(),at);
     sk(OMK_KEY_PLAY,0);CHECK(SK.hide);RED;CHECK(!SK.hide);EQ(gives,n+1);sk(OMK_KEY_PLAY_UP,0);CHECK(!SK.hide);
     sk(OMK_KEY_PLAY,0);clock_ms+=900;sk(OMK_KEY_PLAY_UP,0);studio_hits(&h);CHECK(!SK.hide&&h);
     sk(OMK_KEY_PLAY,0);sk(OMK_KEY_PLAY_UP,0);sk(OMK_KEY_MENU,0);CHECK(rs_on&&!SK.hide);}
    /* one is still being made: said, not given */
    sk(OMK_KEY_DIAL_FRONT,1);CHECK(style.photo_sign==2);busy_now=1;RED;EQ(gives,n+1);CHECK(style.message&&strstr(style.message,"Still"));
    sk(OMK_KEY_OK,0);CHECK(rs_on);EQ(gives,n+1);busy_now=0;
    sk(OMK_KEY_DIAL_FRONT,-1);CHECK(style.photo_sign==1);      /* back on what is seen: nothing to do */
    /* the tools, on a draft: seen, changed on, the recipe and every profile as they were */
    sk(OMK_KEY_DOWN,0);while(style.ws_tool!=WT_COLOUR)sk(OMK_KEY_RIGHT,0);
    if(SK.rail)sk(OMK_KEY_OK,0);
    if(!rs_on||SK.rail)fprintf(stderr,"place %d rail %d\n",sk_place(),SK.rail);
    hue=sk_colour_get(WP_HUE);sk(OMK_KEY_DIAL_FRONT,2);EQ(sk_colour_get(WP_HUE),hue+2);CHECK(wsd.dirty&&style.photo_sign==2);
    n=gives;RED;EQ(gives,n+1);CHECK(strstr(got_title,", edited")&&rs_want.p.hue[0]==preview.hue[0]);first=preview;
    for(int i=0;i<6;i++)steps(10);
    CHECK((int)library.count==nlib&&!memcmp(lib_was,library.copies,sizeof(*lib_was)*(size_t)nlib)&&!memcmp(prof_was,prof,sizeof(prof_was)));
    EQ(writes_now(),saved);
    /* out to the lists and in again: the draft is there; the unedited recipe is seen from the list */
    while(!sk_lib())sk(OMK_KEY_MENU,0);
    CHECK(rs_on&&wsd.dirty);sk(OMK_KEY_DOWN,0);CHECK(!sk_lib());EQ(sk_colour_get(WP_HUE),hue+2);
    /* OK takes it: nothing new to develop; the Yes / No; opened again it is where it was */
    n=gives;sk(OMK_KEY_OK,0);if(rs_on)sk(OMK_KEY_OK,0);
    CHECK(!rs_on&&!visit&&raw_on);EQ(gives,n);CHECK(raw_gen&&!memcmp(&first,&preview,sizeof(first)));
    CHECK(!memcmp(&wsd_was,&wsd,sizeof(wsd)));
    rfront(1);CHECK(rs_on&&!sk_lib());EQ(sk_colour_get(WP_HUE),hue+2);CHECK(style.photo_sign==1);
    /* the edit ends under it (a half-press): all back */
    {u32 g=visit;over_up=0;over_fn(g,OMK_VISIT_END_LEAVE,0);CHECK(!rs_on&&!visit&&raw_on);over_fn(g,OMK_VISIT_END_LEAVE,0);}
    ev_raw(OMK_RAW_CLOSE,0,0);all_kept();steps(3);CHECK(!raw_gen&&preview_k<0);EQ(writes_now(),saved);
    /* the next photo: on the recipe of the last, no draft */
    n=raw_list.row[1];ev_raw(OMK_RAW_OPEN,0,0);rfront(1);CHECK(rs_on&&sk_lib()&&!wsd.dirty);EQ(sk_item(),n);
    /* a film, and a monochrome recipe: the camera's own tables */
    for(int i=0;i<99&&!as_film_item(sk_item());i++)sk(OMK_KEY_RIGHT,0);
    EQ(lib.tab,LT_COLOUR);CHECK(as_film_item(sk_item()));RED;CHECK(!strcmp(got_title,"Colour: MYSTOCK"));
    CHECK(!(SK.can&(1u<<SI_FAV|1u<<SI_DELETE)));sk(OMK_KEY_DELETE,0);CHECK(!SK.sub);     /* no group, no Remove from here */
    sk(OMK_KEY_DIAL_REAR,1);EQ(lib.tab,LT_MONO);RED;CHECK(!strncmp(got_title,"Mono: ",6)&&OMK_PROF_IS_MONO(got.prof));steps(3);CHECK(!last_block_on);
    sk(OMK_KEY_DIAL_REAR,1);EQ(lib.tab,LT_COLOUR);      /* round: no camera's modes, no Art */
    /* a finger: a tap is the recipe, the list, the sign, the tool; a slider follows it; Use this look is OK */
#define FN(X,Y,G) {omk_ev_raw_edit d={.what=OMK_RAW_KEY,.key=OMK_KEY_TOUCH,.steps=G,.x=X,.y=Y};on_raw(0,&d,0);}
#define TAPHIT(K,I) {int z=0;while(z<st_nhits&&!(st_hits[z].a.kind==(K)&&st_hits[z].a.idx==(I)))z++;CHECK(z<st_nhits);int hx=st_hits[z].x+st_hits[z].w/2,hy=st_hits[z].y+st_hits[z].h/2;TAP(hx,hy)}
#define TAP(X,Y) {FN(X,Y,OMK_TOUCH_PRESS)FN(X,Y,OMK_TOUCH_TAP)}
    if(SK.fold)TAP(300,150);
    CHECK(!SK.fold);n=gives;{int to=lib.row[lib_find(&lib,sk_item())+1];TAP(560,320);EQ(sk_item(),to);}TAPHIT(HIT_VIEW,stop_of(LT_MONO));EQ(lib.tab,LT_MONO);TAPHIT(HIT_VIEW,stop_of(LT_COLOUR));EQ(lib.tab,LT_COLOUR);EQ(gives,n);
    TAP(580,24);EQ(gives,n+1);CHECK(SK.fold);TAP(300,150);CHECK(!SK.fold);
    TAPHIT(HIT_RAIL,1+sg_of(0,WT_COLOUR));CHECK(!sk_lib()&&sk_tool()==WT_COLOUR&&!wsd.dirty);FN(385,334,OMK_TOUCH_PRESS)FN(450,334,OMK_TOUCH_SLIDE)FN(520,334,OMK_TOUCH_SLIDE)
    CHECK(wsd.dirty&&style.photo_sign==2);EQ(gives,n+1);
    while(!sk_lib())sk(OMK_KEY_MENU,0);
    TAP(630,240);CHECK(!rs_on&&raw_on&&!over_up);FN(0,0,OMK_TOUCH_TAP)CHECK(rs_on);       /* on the photo: Studio again */
    while(!sk_lib())sk(OMK_KEY_MENU,0);
    sk(OMK_KEY_DIAL_FRONT,1);
    sk(OMK_KEY_DIAL_FRONT,lib_find(&lib,sk_item())+1<(int)lib.n?1:-1);
    refuse=1;RED;CHECK(rs_on&&style.photo_sign==2&&!raw_gen);refuse=0;
    sk(OMK_KEY_MENU,0);if(rs_on)sk(OMK_KEY_MENU,0);CHECK(!rs_on);
    /* closed with Studio up */
    rfront(1);CHECK(rs_on);over_up=0;ev_raw(OMK_RAW_CLOSE,0,0);CHECK(!rs_on&&!raw_on&&!visit);all_kept();
    /* opened by itself but refused, or a recipe being saved: the Yes / No, nothing developed, the camera told */
    ev_raw(OMK_RAW_OPEN,0,0);n=gives;over_refuse=1;ev_raw(OMK_RAW_SHOWN,0,0);over_refuse=0;draw_fail=1;ev_raw(OMK_RAW_SHOWN,0,0);draw_fail=0;
    ws_commit_due=1;ev_raw(OMK_RAW_SHOWN,0,0);ws_commit_due=0;CHECK(!rs_on&&!visit&&!over_up);EQ(gives,n);EQ(not_mine,3);not_mine=0;ev_raw(OMK_RAW_CLOSE,0,0);
    /* the visit refused, its drawing refused: today's dials */
    ev_raw(OMK_RAW_OPEN,0,0);over_refuse=1;n=gives;rfront(1);CHECK(!rs_on&&!visit);EQ(gives,n+1);over_refuse=0;
    draw_fail=1;n=gives;rfront(1);CHECK(!rs_on&&!visit&&!over_up);EQ(gives,n+1);draw_fail=0;
    ev_raw(OMK_RAW_CLOSE,0,0);all_kept();CHECK(!not_mine);steps(3);
}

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
    CHECK(noted(looks[raw_list.row[0]].name,0) && !strcmp(comment,raw_text));
    CHECK(!memcmp(ph.note.hue,preview.hue,12)&&!memcmp(ph.note.light,preview.light,12)&&!memcmp(ph.note.mix,preview.mix,6)&&
          !memcmp(ph.note.tints,preview.tints,6));
    {int c=comments;steps(5);EQ(comments,c);}                  /* given once */
    /* one whose tone waits for the camera's gamma, which only a development tells: it does not hold the development */
    library.copies[1].values[EV_BLACKS]=3;sync_copies();
    rfront(1);CHECK(got_look);steps(3);CHECK(shown_partial);EQ(ready_gen,gen_now);CHECK(!raw_text[0]);
    library.copies[1].values[EV_BLACKS]=0;sync_copies();
    rfront(-1);steps(3);CHECK(!memcmp(colour,last_block,sizeof(colour)));
    rfront(-1);CHECK(!got_look && !got_title[0]);steps(3);    /* the profile in use: its own tables */
    CHECK(last_block_on==was_on && !memcmp(before,last_block,was_on?sizeof(before):0));
    rfront(-1);CHECK(got_look);EQ(raw_row[0],raw_n-1);
    for(int i=0;i<raw_n;i++)rfront(-1);
    CHECK(!got_look);

    /* a recipe on a film: the preset's own tables, byte for byte */
    rfront(-1);CHECK(!strcmp(got_title,"Colour: Portra 400"));EQ(raw_row[0],raw_n-1);steps(4);
    EQ(ready_gen,gen_now);CHECK(as_film(0) && film_on);CHECK(noted(raw_name,1));
    /* the films are among them (D431), each to develop with as it is; the one a recipe stands for is not there twice */
    rfront(-1);CHECK(!strcmp(got_title,"Colour: MYSTOCK"));EQ(raw_row[0],raw_n-2);rfront(1);
    /* Mono: the camera's own tables, every monochrome setting */
    rrear(1);EQ(raw_tab,1);CHECK(got_look && OMK_PROF_IS_MONO(got.prof) && !strncmp(got_title,"Mono: ",6));
    CHECK(got.wb==-1);steps(3);EQ(ready_gen,gen_now);CHECK(!last_block_on);CHECK(!raw_text[0]&&!comment[0]);
    /* and a recipe on a black and white film, which is a colour recipe */
    for(int i=0;i<raw_n && strcmp(got_title,"Mono: Tri-X 400");i++)rfront(-1);
    CHECK(!strcmp(got_title,"Mono: Tri-X 400") && got_look && !OMK_PROF_IS_MONO(got.prof));steps(4);EQ(ready_gen,gen_now);CHECK(as_film(1));
    for(int i=0;i<raw_n && !OMK_PROF_IS_MONO(got.prof);i++)rfront(1);
    steps(3);CHECK(OMK_PROF_IS_MONO(got.prof));
    rrear(1);EQ(raw_tab,0);EQ(raw_row[0],raw_n-1);             /* round; a list is where it was left */
    rrear(-1);EQ(raw_tab,1);

    /* refused by CADDRV: the camera's dial, no look under way */
    refuse=1;rfront(1);EQ(not_mine,1);CHECK(!raw_gen);refuse=0;not_mine=0;

    rrear(1);steps(3);CHECK(last_block_on);
    ev_raw(OMK_RAW_CLOSE,0,0);CHECK(!raw_on);steps(3);
    CHECK(preview_k<0 && last_block_on==was_on && !memcmp(before,last_block,was_on?sizeof(before):0));
    CHECK((int)library.count==copies && held[0].index==index);
    int n=gives;rfront(1);EQ(gives,n);EQ(not_mine,1);
    /* photos: every look as OK applies it, its name, number, settings and white balance shift */
    for(int i=0;i<nlooks;i++){
        static struct pn_note q;static struct recipe r;
        u32 k=slot_of(profile());
        look_done((void *)(uptr)(k|(u32)i<<8));steps(2);resolve(i,&r);
        if(!pn_read(comment,(u32)strlen(comment),&q))fprintf(stderr,"%d %s: \"%s\" slot %u film %x\n",i,looks[i].name,comment,k,(unsigned)prof[k].film);
        CHECK(pn_read(comment,(u32)strlen(comment),&q)&&!strncmp(q.name,looks[i].name,LOOK_NAME)&&q.slot==k+1);
        CHECK(!memcmp(q.hue,r.v+EV_HUE,12)&&!memcmp(q.light,r.v+EV_LIGHT,12)&&!memcmp(q.mix,r.v+EV_MIX,6)&&!memcmp(q.tints,r.v+EV_TINTS,6));
        EQ(q.film,film_find(films,films_n,film_id_get(r.x+RX_FILM))>=0?film_id_get(r.x+RX_FILM):0);
        {   /* D240: the note is the whole recipe */
            static struct recipe w;
            if(q.film!=film_id_get(r.x+RX_FILM))film_id_put(r.x+RX_FILM,0);
            for(int j=RX_BASE;j<=RX_BASE_MIX;j++)r.x[j]=0;     /* not offered: not in the tables, not in the note */
            pn_recipe(&q,&w);EQ(q.whole,PN_ALL);
            CHECK(!memcmp(w.v,r.v,EV_COUNT)&&!memcmp(w.x,r.x,RX_COUNT)&&!memcmp(&w.curve,&r.curve,sizeof(r.curve)));
            CHECK(!memcmp(w.look.sat,r.look.sat,12)&&w.look.contrast==r.look.contrast&&w.look.shadows==r.look.shadows&&
                  w.look.midtones==r.look.midtones&&w.look.highlights==r.look.highlights);
        }
        EQ(q.ab,r.look.wb_on?r.look.wb_ab:0);EQ(q.gm,r.look.wb_on?r.look.wb_gm:0);
    }
    current_profile=OMK_PROF_NONE;steps(2);CHECK(!comment[0]&&!raw_text[0]);     /* the camera's own mode */
}

int main(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_fake,
        .isp_override=override,.defer=defer_job,.next=not_taken,.exif_comment=comment_fake,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=over_begin,.visit_now=now,.visit_end=over_end,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=entry_fake,.visit_wake=wake_fake,.pm_listed=listed_fake,
        .raw_look=raw_look_fake,.raw_ready=raw_ready_fake,.raw_note=raw_note_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)studio_main;(void)strip_main;(void)film_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;
    files[F_TXT].len=0;file_text(F_LOADED,LOADED_TXT);reboot();CHECK(library.count==STUDIO_COPIES && mono_lib.count==6);      /* a first card: the release's recipes */
    {struct studio_copy *c=&library.copies[library.count-1];*c=(struct studio_copy){0};c->look=looks[FILM(1)];film_id_put(c->x+RX_FILM,films[1].id);
     c[-1]=c[0];c[-1].look=looks[FILM(2)];film_id_put(c[-1].x+RX_FILM,films[2].id);sync_copies();}      /* and one of a colour film, one of a black and white one */
    CHECK(studio_on && archive_writable);
    ws_autosave_on=1;block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    note_on=1;
    rs_studio=0;steps(2);EQ(entry_calls,0);raw_flow();                 /* the dials alone: raw_studio = off */
    EQ(entry_calls,0);rs_studio=1;studio_over();entry_name_flow();
    free(frame);free(looks);free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
