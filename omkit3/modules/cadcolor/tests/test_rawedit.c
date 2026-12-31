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
    /* the films, each to develop with as it is */
    rrear(1);EQ(raw_tab,1);EQ(raw_n,3);EQ(raw_row[1],0);rfront(1);CHECK(!strcmp(got_title,"Film: Portra 400"));steps(4);EQ(ready_gen,gen_now);CHECK(as_film(0));
    /* Mono: the camera's own tables, every monochrome setting */
    rrear(1);EQ(raw_tab,2);CHECK(got_look && OMK_PROF_IS_MONO(got.prof) && !strncmp(got_title,"Mono: ",6));
    CHECK(got.wb==-1);steps(3);EQ(ready_gen,gen_now);CHECK(!last_block_on);CHECK(!raw_text[0]&&!comment[0]);
    /* and a recipe on a black and white film, which is a colour recipe */
    rfront(-2);CHECK(!strcmp(got_title,"Mono: Tri-X 400") && got_look && !OMK_PROF_IS_MONO(got.prof));steps(4);EQ(ready_gen,gen_now);CHECK(as_film(1));
    rfront(2);steps(3);CHECK(OMK_PROF_IS_MONO(got.prof));
    rrear(1);EQ(raw_tab,0);EQ(raw_row[0],raw_n-1);             /* round; a list is where it was left */
    rrear(-1);EQ(raw_tab,2);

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
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake,
        .raw_look=raw_look_fake,.raw_ready=raw_ready_fake,.raw_note=raw_note_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)studio_main;(void)strip_main;(void)film_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;
    files[F_TXT].len=0;reboot();CHECK(library.count==STUDIO_COPIES && mono_lib.count==MONO_PRESETS);      /* a first card: the starters */
    {struct studio_copy *c=&library.copies[library.count-1];*c=(struct studio_copy){0};c->look=looks[FILM(1)];film_id_put(c->x+RX_FILM,films[1].id);
     c[-1]=c[0];c[-1].look=looks[FILM(2)];film_id_put(c[-1].x+RX_FILM,films[2].id);sync_copies();}      /* and one of a colour film, one of a black and white one */
    CHECK(studio_on && archive_writable);
    ws_autosave_on=1;block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    note_on=1;
    raw_flow();
    free(frame);free(looks);free(film_tables);
    if(failed)return 1;
    puts("ok");return 0;
}
