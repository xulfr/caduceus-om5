/* D160-D167: Studio's keys come in the UI task, which can stop the core task anywhere; what a key asks for while the core task
 * is at work must be done by its next step. The fakes below press a key in the middle of the work, as the camera can.
 * The harness is test_stripflow.c's */
#define STRIP_MAIN strip_main
static void (*claim_in)(void);              /* the same, as the core task is about to take a save's end over (D200) */
#define CLAIM_CUT() do{void (*f)(void)=claim_in;claim_in=0;if(f)f();}while(0)
#include "test_stripflow.c"

static void (*cut_in)(void);                /* a key, once, in the middle of what the core task does */
static int in_key;                          /* the UI task is at a key itself: none in the middle of it */
static void cut(void){void (*f)(void)=cut_in;if(!f||in_key)return;cut_in=0;f();}
static u8 given[OMK_ISPB_SIZE];static int given_n;
static omk_file current;                    /* CURRENT.DAT: what is back after a power-off */
static omk_file *open_all(omk_mod *m,const char *name,const char *mode){
    if(strcmp(name,CM_CURRENT))return open_file(m,name,mode);
    if(*mode=='w')current.len=0;
    current.pos=0;return &current;}
static int override_cut(omk_mod *m,const void *data,u32 size){
    (void)m;if(data)memcpy(given,data,size);else memset(given,0,sizeof(given));
    given_n++;cut();return 0;}
/* ... and wherever it asks for the card, reads or writes a file */
static int card_cut(void){cut();return card();}
static u32 read_cut(omk_file *f,void *out,u32 n){cut();return read_file(f,out,n);}
static u32 write_cut(omk_file *f,const void *in,u32 n){cut();return write_file(f,in,n);}
static int effects_none(omk_mod *m,u32 p,const omk_prof_fx *fx){(void)m;(void)p;(void)fx;return 0;}
static void one_more(void){front(1);}
static void one_less(void){front(-1);}
static void idle(void){                     /* steps until nothing is given any more; the tables are the draft's then */
    int n;
    do{n=given_n;step(0);}while(n!=given_n);
}

/* A dial's last step while the tables of the one before are being given: shown by the next step. In a tool ... */
/* D191: the tone's deltas are built once per change, by the values they come from: whatever order the recipes are asked in,
 * they are what a fresh build gives; asked again unchanged, they are not built again */
static void tone_flow(void){
    static prof_t p[3];static s16 want[3][256];
    unsigned r=7;
    for(int n=0;n<4000;n++){
        prof_t *q=&p[(r=r*1103515245u+12345u)>>16&1];
        signed char *field[]={q->tints,q->grade,q->rgb,&q->blacks,&q->whites,&q->balance};
        static const u8 many[]={COL_TINTS,RX_GRADE_N,RX_RGB_N,1,1,1};
        unsigned what=(r=r*1103515245u+12345u)>>16;
        if(what%4==0){unsigned at=(r=r*1103515245u+12345u)>>16;field[what/4%6][at%many[what/4%6]]=(signed char)((int)(at/64%9)-3);}
        if(what%64==1)memset(q,0,sizeof(*q));
        int any=col_tone_deltas(q->tints,q->grade,q->blacks,q->whites,q->balance,want);any|=col_rgb_deltas(q->rgb,want);
        CHECK(tone_set(q)==any && !memcmp(deltas,want,sizeof(want)));
    }
    p[2].tints[1]=5;tone_set(&p[2]);deltas[0][9]++;s16 mark=deltas[0][9];
    p[2].hue[3]=4;tone_set(&p[2]);EQ(deltas[0][9],mark);              /* a colour's change: kept as they are */
    p[2].tints[1]=6;tone_set(&p[2]);p[2].tints[1]=5;tone_set(&p[2]);EQ(deltas[0][9],mark-1);
}
static void tables_flow(void){
    static u8 one[OMK_ISPB_SIZE],want[OMK_ISPB_SIZE];
    open_visit();look(0);tool(WT_COLOUR);row_at(0);
    int v=val(WP_HUE),to=v>0?-1:1;
    front(to);idle();memcpy(one,given,sizeof(one));front(to);idle();memcpy(want,given,sizeof(want));
    CHECK(memcmp(one,want,sizeof(want)));front(-2*to);idle();EQ(val(WP_HUE),v);
    cut_in=to<0?one_less:one_more;front(to);step(0);CHECK(!cut_in);EQ(val(WP_HUE),v+2*to);
    CHECK(!memcmp(given,one,sizeof(one)));
    step(0);CHECK(!memcmp(given,want,sizeof(want)));
    more_at(SI_UNDO);K(OMK_KEY_OK);rest();to_lists();rest();wipe();
    /* ... and in a list, on the recipe after it */
    look(1);idle();memcpy(one,given,sizeof(one));look(2);idle();memcpy(want,given,sizeof(want));CHECK(memcmp(one,want,sizeof(want)));
    look(0);idle();cut_in=one_more;front(1);step(0);CHECK(!cut_in && style.lib_item==2 && !memcmp(given,one,sizeof(one)));
    step(0);CHECK(!memcmp(given,want,sizeof(want)));
}
/* D161: a key's tables are given as soon as the key is done, not at the next step; one job at a time */
static void soon_flow(void){
    static u8 want[OMK_ISPB_SIZE];
    look(2);idle();memcpy(want,given,sizeof(want));look(1);idle();CHECK(memcmp(given,want,sizeof(want)));
    show_at_once=1;
    int n=given_n;
    front(1);CHECK(queued==show_now && show_job);front(-1);front(1);CHECK(given_n==n);
    flush_job();EQ(given_n,n+1);CHECK(!show_job && !memcmp(given,want,sizeof(want)));
    n=given_n;step(0);EQ(given_n,n);        /* nothing left for the step */
    K(OMK_KEY_DELETE_UP);CHECK(given_n==n);if(queued)flush_job();
    /* asked for, and the visit left before the core task came to it: the camera's own tables, by the step */
    front(-1);CHECK(show_job);K(OMK_KEY_MENU);CHECK(!visit);if(queued)flush_job();
    CHECK(!show_job && preview_k<0);show_at_once=0;rest();idle();
}
/* D167: a save while photos are being written waits for the card, whatever is saved: it is not a failed write */
static void busy_flow(void){
    open_visit();look(0);tool(WT_COLOUR);row_at(0);front(val(WP_HUE)>0?-1:1);
    int v=val(WP_HUE),n=(int)library.count;
    busy=1;K(OMK_KEY_MENU);K(OMK_KEY_MENU);
    for(int i=0;i<5;i++){step(0);if(queued)flush_job();press_raw(OMK_KEY_DELETE_UP,0);}
    EQ(archive_job,1);EQ(library.count,n);
    K(OMK_KEY_RIGHT);CHECK(visit&&!strcmp(style.message,"Saving to card"));
    CHECK(leave_of(OMK_KEY_MENU)==OMK_PM_LEAVE_SHOOTING&&!visit);step(0);EQ(archive_job,1);    /* MENU leaves all the same */
    busy=0;step(0);rest();open_visit();rest();EQ(library.count,n+1);EQ(copy_values[n][EV_HUE],v);CHECK(!wsd.dirty&&!ws_keep);
    /* and a black and white one's */
    to_lists();rear(1);CHECK(mono_visit);mono_look_to(0);n=(int)mono_lib.count;
    busy=1;K(OMK_KEY_UP);K(OMK_KEY_OK);
    for(int i=0;i<3;i++){step(0);if(queued)flush_job();}
    EQ(mono_job,1);busy=0;step(0);rest();EQ(mono_lib.count,n+1);
    to_lists();rest();
}
/* D150 with D167 and D165: the wakes a write asks for go on while it waits for the photos, and take its end over with no key;
 * a colour change that waited is saved by them on a black and white page too */
static void waking_flow(void){
    open_visit();to_lists();wipe();look(0);tool(WT_COLOUR);row_at(0);front(val(WP_HUE)>0?-1:1);
    int n=(int)library.count,v=val(WP_HUE);
    busy=1;wake_at=0;K(OMK_KEY_MENU);K(OMK_KEY_MENU);K(OMK_KEY_DOWN);CHECK(style.message&&!strcmp(style.message,"Saving to card"));
    for(int i=0;i<20;i++){step(0);if(queued)flush_job();CHECK(wake_at);wake();}
    EQ(archive_job,1);EQ(library.count,n);CHECK(style.message&&!strcmp(style.message,"Saving to card"));
    busy=0;for(int i=0;i<8&&wake_at;i++){step(0);if(queued)flush_job();wake();}
    CHECK(!wake_at&&!archive_job);EQ(library.count,n+1);EQ(copy_values[n][EV_HUE],v);
    CHECK(!style.message||strcmp(style.message,"Saving to card"));
    to_lists();rest();
    /* the second change waits behind the first; the black and white list is open when the card is free */
    look(0);tool(WT_COLOUR);row_at(0);front(val(WP_HUE)>0?-1:1);rail();CHECK(archive_job==1);
    K(OMK_KEY_UP);front(1);v=val(WP_HUE);rail();CHECK(ws_commit_due);
    K(OMK_KEY_MENU);if(sk_lib())rear(1);
    for(int i=0;i<12&&(wake_at||queued);i++){step(0);if(queued)flush_job();if(wake_at)wake();}
    CHECK(!ws_commit_due&&!archive_job&&!wsd.dirty);
    {int at=0;while(at<(int)library.count&&copy_values[at][EV_HUE]!=v)at++;CHECK(at<(int)library.count);}
    to_lists();rest();
}
static int claims;
static void open_and_turn(void){int j=archive_job;in_key=1;open_visit();press_raw(OMK_KEY_DELETE_UP,0);claims+=archive_job==j;in_key=0;}
/* A second change made while the first one's save waits, and Studio left at once: saved by the core task alone, with no key and
 * no visit after it (the camera may be switched off next) */
static void left_flow(void){
    open_visit();to_lists();wipe();look(0);tool(WT_COLOUR);row_at(0);front(val(WP_HUE)>0?-1:1);
    int n=(int)library.count;static struct recipe want;
    busy=1;rail();CHECK(archive_job==1);K(OMK_KEY_UP);front(1);ws_value(&wsd,&want);CHECK(wsd.dirty && ws_gen!=commit_gen);
    shelf_over(visit,OMK_VISIT_END_LEAVE,0);CHECK(!visit);
    for(int i=0;i<3;i++){step(0);if(queued)flush_job();}
    busy=0;for(int i=0;i<12;i++){step(0);if(queued)flush_job();}
    {static struct studio_archive card;int at=0;
     studio_read(api,NULL,looks_crc32(files[0].data,files[0].len),&card);
     while(at<(int)card.count&&memcmp(card.copies[at].values,want.v,sizeof(want.v)))at++;
     CHECK(at<(int)card.count);EQ(card.count,n+1);CHECK(!ws_commit_due);}
    open_visit();CHECK(!wsd.dirty&&!archive_job);rest();to_lists();rest();
    /* Studio opened again just as the core task takes the first save's end over: taken over once, by one of them */
    look(0);tool(WT_COLOUR);row_at(0);front(val(WP_HUE)>0?-1:1);n=(int)library.count;
    busy=1;rail();CHECK(archive_job==1);K(OMK_KEY_UP);front(1);ws_value(&wsd,&want);
    shelf_over(visit,OMK_VISIT_END_LEAVE,0);busy=0;claim_in=open_and_turn;claims=0;
    for(int i=0;i<12;i++){step(0);if(queued)flush_job();}
    CHECK(!claim_in&&visit&&claims==1);rest();to_lists();rest();CHECK(!archive_job&&!wsd.dirty&&!ws_commit_due);
    EQ((int)library.count,n);CHECK(!memcmp(copy_values[0],want.v,sizeof(want.v)));     /* the recipe saved above, edited: still one */
}
/* D203: the recipe in use renamed, then off and on: still the one in use, by its new name; so are C1..C4's */
static void rename_flow(void){
    struct cm_state c[PROFILES];
    open_visit();to_lists();wipe();look(0);tool(WT_COLOUR);
    more_at(SI_NEW);K(OMK_KEY_OK);rest();           /* a recipe with a name of its own: not found by the look it began as */
    int at=wsd.src,k=0;CHECK(library.count==1&&at==imported);
    K(OMK_KEY_OK);rest();
    if(!visit)open_visit();
    while(k<PROFILES&&held[k].index!=at+1)k++;
    CHECK(k<PROFILES);if(k==PROFILES)return;
    for(int i=0;i<4;i++){step(0);if(queued)flush_job();}
    CHECK(!cm_parse_n(current.data,current.len,CM_KIND_CURRENT,PROFILES,PROFILES,c)&&c[k].index==at+1);
    char was[LOOK_NAME+1]={0};memcpy(was,held[k].name,LOOK_NAME);
    state_get((u32)k,&cm_links[2]);CHECK(same_name(cm_links[2].name,was));cm_links[2].used=1;
    if(sk_lib()){look(at);tool(WT_COLOUR);}
    more_at(SI_RENAME);K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME);K(OMK_KEY_DELETE);front(1);K(OMK_KEY_OK);rest();
    CHECK(!same_name(held[k].name,was)&&same_name(held[k].name,looks[at].name));
    for(int i=0;i<4;i++){step(0);if(queued)flush_job();}
    CHECK(!cm_parse_n(current.data,current.len,CM_KIND_CURRENT,PROFILES,PROFILES,c)&&same_name(c[k].name,looks[at].name));
    state_put(&c[k]);EQ(held[k].index,at+1);                /* the start after it */
    state_put(&cm_links[2]);EQ(held[k].index,at+1);         /* C3 on the dial */
    memset(cm_links,0,sizeof(cm_links));to_lists();rest();
}
/* D130 with D160, D161: once all is quiet the photos' note is of the settings the tables were made from, whatever came between */
static char photo_note[PN_MAX+1];
static int comment_put(omk_mod *m,const char *t){(void)m;strcpy(photo_note,t?t:"");return 0;}
static int note_right(void){
    static char t[PN_MAX+1];const prof_t *p;
    if(shown==OMK_PROF_NONE||tables_refused)return 1;
    p=settings(slot_of(shown)+1);
    {char name[LOOK_NAME+1];u32 k=slot_of(shown);for(u32 i=0;i<LOOK_NAME;i++)name[i]=p!=&preview?held[k].name[i]:0;name[LOOK_NAME]=0;note_make(shown,p,name,t);}
    return !strcmp(t,photo_note);
}
/* Keys at random, some of them in the middle of the core task's work, and a card that fails now and then: nothing of what
 * was changed is lost. Once all is quiet the tables given are those of what is shown, the profiles hold what their names
 * say, a recipe opened and not changed is as the library has it, and the card holds the library */
static unsigned rnd=1;
static unsigned roll(void){rnd=rnd*1103515245u+12345u;return rnd>>8;}
static int key_log;                         /* TASKS_LOG in the environment: every key, with what is open */
static void a_key_in(void){
    static const u32 keys[]={OMK_KEY_UP,OMK_KEY_DOWN,OMK_KEY_DOWN,OMK_KEY_LEFT,OMK_KEY_RIGHT,OMK_KEY_DIAL_FRONT,OMK_KEY_DIAL_REAR,OMK_KEY_DIAL_FRONT,
                             OMK_KEY_DIAL_REAR,OMK_KEY_INFO,OMK_KEY_MENU,OMK_KEY_OK,OMK_KEY_DELETE,OMK_KEY_TOUCH,OMK_KEY_OTHER};
    unsigned r=roll();u32 key=keys[r%15];int n=(int)(r>>5)%7-3;
    if(key_log)fprintf(stderr,"key %u n %d | page %d src %d dirty %d sub %d cur %d mono %d job %d apply %x sw %d\n",(unsigned)key,n,style.page,wsd.src,wsd.dirty,SK.sub,view.cursor,mono_visit,archive_job,studio_apply_job,short_write);
    if(!visit){if((r>>9)&1)entry();else press_raw(OMK_KEY_INFO,0);return;}
    if(key==OMK_KEY_TOUCH){int x=(int)(r>>4)%720,y=(int)(r>>7)%480;touch(x,y,OMK_TOUCH_PRESS);touch(x,y,(r&64)?OMK_TOUCH_SLIDE:OMK_TOUCH_TAP);}
    else if(key==OMK_KEY_DIAL_FRONT||key==OMK_KEY_DIAL_REAR)press_raw(key,n?n:1);
    else K(key);
}
static struct recipe pend;static int unsaved;   /* the colour draft as last seen changed: to be in the library in the end */
static void a_key(void){
    static u32 n;
    in_key=1;a_key_in();in_key=0;
    if(style.page==ST_WORKSPACE&&!mono_visit&&wsd.dirty){ws_value(&wsd,&pend);unsaved=1;}
    if(library.count<n||library.count>=STUDIO_COPIES||(archive_job&&archive_op==OP_DELETE))unsaved=0;     /* deleted, or no room for it */
    n=library.count;
}
static int kept_as(const struct recipe *a,int i){
    struct recipe b;resolve(i,&b);
    for(int p=0;p<WP_COUNT;p++)if(ws_get(a,p)!=ws_get(&b,p))return 0;
    return !memcmp(&a->curve,&b.curve,a->curve.n?sizeof(b.curve):sizeof(b.curve.n));
}
static int quiet(void){                     /* everything asked for done, the card well; 0 - it does not come to rest */
    cut_in=0;busy=0;short_write=0;
    for(int i=0;i<40;i++){
        if(!(studio_apply_job||live_due||lend_due||queued||(visit?archive_job!=0:archive_job==1)||mono_job||ws_commit_due||dirty)){
            if(!visit)collect_job();        /* nothing waits behind it: taken over as Studio opens */
            return 1;
        }
        step(0);if(queued)flush_job();if(visit)press_raw(OMK_KEY_DELETE_UP,0);else mono_collect();
    }
    return 0;
}
static int put_aside(const struct recipe *a){       /* it waits for its recipe to be opened again (D188) */
    struct recipe b;
    for(int i=0;i<aside.n;i++){
        int p=0;ws_value(&aside.at[i].d,&b);
        while(p<WP_COUNT&&ws_get(a,p)==ws_get(&b,p))p++;
        if(p==WP_COUNT)return 1;
    }
    return 0;
}
/* D188: a write fails as a recipe is left: its changes are there when it is opened again, whatever was opened, made or deleted
 * between, and leaving it saves them */
static int hue_now(int i){struct recipe r;resolve(i,&r);return r.v[EV_HUE];}
static void failed_leave(void){short_write=1;K(OMK_KEY_MENU);if(!sk_lib())K(OMK_KEY_MENU);rest();short_write=0;CHECK(sk_lib());}
static int change(int i){                   /* recipe i's first hue moved; the write fails */
    look(i);tool(WT_COLOUR);row_at(0);front(val(WP_HUE)>0?-1:1);
    int v=val(WP_HUE);failed_leave();CHECK(hue_now(i)!=v&&wsd.dirty);return v;
}
static void aside_flow(void){
    int a,b,c,v0,v1,v2;
    open_visit();to_lists();wipe();
    for(int i=0;i<3;i++){look(i);K(OMK_KEY_UP);K(OMK_KEY_OK);rest();to_lists();rest();}      /* three of the owner's own */
    EQ(library.count,3);a=imported;b=a+1;c=a+2;
    v0=change(a);v1=change(b);v2=change(c);EQ(aside.n,2);
    /* the last one, then the first: as they were left, and saved as they are left again */
    look(c);K(OMK_KEY_DOWN);EQ(val(WP_HUE),v2);CHECK(wsd.dirty&&style.message&&!strcmp(style.message,"Not saved"));EQ(aside.n,2);snapshot("aside");
    to_lists();rest();EQ(hue_now(c),v2);CHECK(!wsd.dirty);
    look(a);K(OMK_KEY_DOWN);EQ(val(WP_HUE),v0);EQ(aside.n,1);
    /* Undo is still the recipe as the library has it */
    int was=hue_now(a);more_at(SI_UNDO);K(OMK_KEY_OK);rest();to_lists();rest();EQ(hue_now(a),was);
    /* a delete before it moves it; its own takes it along */
    v0=change(a);look(a);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,2);EQ(aside.n,1);EQ(aside.at[0].d.src,a);
    look(a);K(OMK_KEY_DOWN);EQ(val(WP_HUE),v1);to_lists();rest();EQ(hue_now(a),v1);CHECK(!aside.n&&!wsd.dirty);
    v1=change(a);look(b);K(OMK_KEY_DOWN);EQ(aside.n,1);CHECK(!wsd.dirty);to_lists();look(a);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();CHECK(!aside.n);EQ(library.count,1);
    /* one deleted while another's changes are in the tools' draft: they stay */
    look(1);K(OMK_KEY_UP);K(OMK_KEY_OK);rest();to_lists();rest();EQ(library.count,2);
    v1=change(b);look(a);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,1);look(a);K(OMK_KEY_DOWN);EQ(val(WP_HUE),v1);to_lists();rest();EQ(hue_now(a),v1);
    /* a card's recipe changed, not saved, then another: the first still becomes a recipe of its own, in its place */
    v0=change(0);v1=change(1);EQ(library.count,1);
    CHECK(leave_of(OMK_KEY_MENU)==OMK_PM_LEAVE_SHOOTING&&!visit);open_visit();CHECK(!sk_lib());      /* the next visit is on the last one, as before */
    EQ(val(WP_HUE),v1);to_lists();rest();EQ(library.count,2);EQ(hue_now(a+1),v1);EQ(aside.n,1);
    look(0);K(OMK_KEY_DOWN);EQ(val(WP_HUE),v0);to_lists();rest();EQ(library.count,3);EQ(hue_now(a+2),v0);CHECK(!aside.n&&!wsd.dirty);
    /* a copy the card did not take, its name taken by the next one */
    short_write=1;look(a);K(OMK_KEY_UP);K(OMK_KEY_OK);rest();short_write=0;CHECK(!sk_lib()&&wsd.src<0&&wsd.dirty);
    failed_leave();to_lists();look(a);K(OMK_KEY_UP);K(OMK_KEY_OK);rest();to_lists();rest();
    int n=(int)library.count;EQ(n,4);EQ(aside.n,1);
    front(-20);EQ(style.lib_item,LR_NEW);K(OMK_KEY_DOWN);CHECK(!sk_lib()&&wsd.src<0&&wsd.dirty&&!ws_named[0]);
    to_lists();rest();EQ(library.count,5);CHECK(!wsd.dirty&&!aside.n);wipe();
    /* more than there is room for: the oldest goes */
    for(int i=0;i<DRAFTS+2;i++){look(0);short_write=1;K(OMK_KEY_UP);K(OMK_KEY_OK);rest();failed_leave();}
    look(1);K(OMK_KEY_DOWN);EQ(aside.n,DRAFTS);aside.n=0;to_lists();rest();wipe();
}
static void mono_wipe(void){
    while(mono_lib.count){u32 n=mono_lib.count;mono_look_to(MONO_PRESETS+(int)n-1);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(mono_lib.count,n-1);if(mono_lib.count!=n-1)break;}
}
static int mono_left_at(int i,int by){      /* mono recipe i's highlights moved by `by`; the write fails */
    mono_look_to(i);K(OMK_KEY_DOWN);CHECK(mono.tool==MT_TONE);
    front(by);CHECK(mono.dirty);int v=mono.draft.v[MC_SHADOW];failed_leave();CHECK(mono_at(&mono_lib,i)->v[MC_SHADOW]!=v);return v;
}
static void mono_aside_flow(void){
    int a=MONO_PRESETS,v0,v1,v2;
    open_visit();to_lists();tab(LT_MONO);mono_wipe();
    for(int i=0;i<3;i++){mono_look_to(i);K(OMK_KEY_UP);K(OMK_KEY_OK);rest();to_lists();rest();}
    EQ(mono_lib.count,3);
    v0=mono_left_at(a,1);v1=mono_left_at(a+1,1);v2=mono_left_at(a+2,1);EQ(mono_aside.n,2);CHECK(mono_keep==3);
    /* the last one in the same visit, not only in the next */
    mono_look_to(a+2);K(OMK_KEY_DOWN);EQ(mono.draft.v[MC_SHADOW],v2);CHECK(mono.dirty&&!mono_keep&&mono.message&&!strcmp(mono.message,"Not saved"));
    to_lists();rest();EQ(mono_at(&mono_lib,a+2)->v[MC_SHADOW],v2);
    /* the first is deleted: the second's changes go into the second, not into the one now at its old place */
    mono_look_to(a);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(mono_lib.count,2);EQ(mono_aside.n,1);
    mono_look_to(a);K(OMK_KEY_DOWN);EQ(mono.draft.v[MC_SHADOW],v1);to_lists();rest();
    EQ(mono_lib.count,2);EQ(mono_at(&mono_lib,a)->v[MC_SHADOW],v1);EQ(mono_at(&mono_lib,a+1)->v[MC_SHADOW],v2);CHECK(!mono_aside.n);
    /* the same for the one the next visit opens by itself */
    v2=mono_left_at(a+1,1);mono_look_to(a);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(mono_lib.count,1);CHECK(mono_keep&&mono_resume.source==a);
    K(OMK_KEY_MENU);CHECK(!visit);current_profile=OMK_PROF_MONO(1);entry();CHECK(visit&&mono_visit&&!sk_lib());EQ(mono.draft.v[MC_SHADOW],v2);
    to_lists();rest();EQ(mono_lib.count,1);EQ(mono_at(&mono_lib,a)->v[MC_SHADOW],v2);
    (void)v0;mono_wipe();K(OMK_KEY_MENU);current_profile=OMK_PROF_COLOR(1);
}
static void tasks_flow(unsigned seed,int fails){     /* fails: writes that do too */
    static u8 was[OMK_ISPB_SIZE];static struct studio_archive card;static struct mono_archive mcard;
    int last=-1;
    rnd=seed;show_at_once=1;key_log=getenv("TASKS_LOG")!=0;
    for(int i=0;i<4000 && !failed;i++){
        unsigned r=roll();
        if(!visit){cc_stored=0;natural_on=r%4==3;fake_stock_mode=1;current_profile=r%4==3?OMK_PROF_NONE:r%4==2?OMK_PROF_MONO(1+(r>>4)%3):OMK_PROF_COLOR(1+(r>>4)%3);}
        busy=(r>>7)%19==0;short_write=fails&&(r>>11)%29==0;
        if((r>>16)%3==0)cut_in=a_key;
        a_key();
        if((r>>13)%3)step(0);
        if(queued&&(r>>15)%3)flush_job();
        if((r>>5)%97==0&&visit){shelf_over(visit,(r&128)?OMK_VISIT_END_LEAVE:0,0);}
        if((r>>9)%7)continue;
        if(!quiet()){fprintf(stderr,"%u/%d: no rest: apply %x live %d lend %d job %d %d commit %d dirty %d page %d sub %d draft %d mono %d visit %u\n",seed,i,studio_apply_job,live_due,lend_due,archive_job,mono_job,ws_commit_due,dirty,style.page,SK.sub,wsd.dirty,mono_visit,visit);CHECK(0);break;}
        idle();memcpy(was,given,sizeof(was));dirty=1;step(0);CHECK(!memcmp(was,given,sizeof(was)));CHECK(note_right());
        for(u32 k=0;k<PROFILES;k++)if(held[k].index)CHECK(held[k].index<=nlooks&&same_name(held[k].name,looks[held[k].index-1].name));
        if(failed)for(u32 k=0;k<PROFILES;k++)fprintf(stderr,"cp%u index %d name %.12s look %s stepped %d\n",k+1,held[k].index,held[k].name,held[k].index?looks[held[k].index-1].name:"",stepped[k]);
        if(visit&&!mono_visit&&style.page==ST_WORKSPACE&&!wsd.dirty&&wsd.src>=0){
            struct recipe a,b;ws_value(&wsd,&a);resolve(wsd.src,&b);
            for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&a,p),ws_get(&b,p));}
        if(fails&&unsaved&&put_aside(&pend))unsaved=0;      /* D188 */
        if(unsaved&&!(wsd.dirty&&(visit||ws_keep))){       /* a write that failed: kept for the next visit */
            int at=0;while(at<nlooks&&!kept_as(&pend,at))at++;
            if(at==nlooks)fprintf(stderr,"a draft lost: page %d src %d dirty %d keep %d visit %u\n",style.page,wsd.src,wsd.dirty,ws_keep,visit);
            CHECK(at<nlooks);unsaved=0;}
        CHECK(archive_writable);
        if(last!=0){studio_read(api,NULL,looks_crc32(files[0].data,files[0].len),&card);CHECK(card.count==library.count&&!memcmp(card.copies,library.copies,card.count*sizeof(card.copies[0]))&&!memcmp(card.fav,library.fav,sizeof(card.fav)));
            mono_read(api,NULL,&mcard);CHECK(mcard.count==mono_lib.count&&!memcmp(mcard.fav,mono_lib.fav,sizeof(mcard.fav)));}
        if(failed)fprintf(stderr,"at %u/%d: page %d src %d count %u sub %d\n",seed,i,style.page,wsd.src,library.count,SK.sub);
    }
    show_at_once=0;natural_on=0;
}
int main(void){
    omk_api fake={.file_open=open_all,.file_read=read_cut,.file_write=write_cut,
        .file_close=close_file,.card_busy=card_cut,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,
        .isp_override=override_cut,.defer=defer_job,.next=next_call,.exif_comment=comment_put,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_none,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256];
    (void)studio_main;(void)strip_main;
    ui_ini="strip";
    api=&fake;cad=&cadfake;names_on=1;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    load_looks();mono_writable=mono_read(api,NULL,&mono_lib);mono_sync();CHECK(studio_on && SK.on && nlooks==4);
    ws_autosave_on=1;block=tables;deltas=adjustments;tone=tone_nodes;shown=OMK_PROF_COLOR(1);
    note_on=1;
    tone_flow();tables_flow();soon_flow();busy_flow();waking_flow();left_flow();rename_flow();aside_flow();mono_aside_flow();
    if(getenv("STRIP_SEED")){unsigned n=(unsigned)strtoul(getenv("STRIP_SEED"),0,0);tasks_flow(n,n&1);}
    else for(unsigned i=0;i<4;i++)tasks_flow(i,i&1);
    free(frame);free(looks);
    if(failed)return 1;
    puts("ok");return 0;
}
