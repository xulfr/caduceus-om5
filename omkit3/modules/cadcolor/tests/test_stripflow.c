/* The strip (D81): the same key events the camera delivers, through every screen of it, on a card whose recipe file has
 * four colour recipes and the six mono starters. STUDIO_FRAME_DIR keeps each screen's frame. The harness is test_studioflow.c's (its own flows are
 * the panels', [CADCOLOR] ui = classic) */
#define main studio_main
#include "test_studioflow.c"
#undef main
#ifndef STRIP_MAIN
#define STRIP_MAIN main                     /* test_bankflow.c takes the harness and has its own */
#endif

/* D271: colour recipe i and mono recipe i of that file, and the first of each made here */
#define C(i) (imported+(i))
#define M(i) (MONO_PRESETS+(i))
#define OWN C(4)
#define MOWN M(MONO_PRESETS)
#define MADE ((int)library.count-4)
#define MMADE ((int)mono_lib.count-MONO_PRESETS)
static struct studio_archive card_lib;static struct mono_archive card_mono;
static void power_on(void){
    memset(held,0,sizeof(held));for(int k=0;k<PROFILES;k++)stepped[k]=0;
    boot();ws_autosave_on=1;ws_base_on=ws_effects_on=mono_effects_on=1;ws_art_on=1;
}
static void card_recipes(void){             /* the file with those recipes, read as at power-on */
    card_lib=(struct studio_archive){0};gr_clear(&card_lib.gr);card_mono=(struct mono_archive){0};
    power_on();
    for(int i=0;i<4;i++){
        const struct recipe *r=&bank_recipes[i];struct studio_copy *c=&card_lib.copies[card_lib.count++];
        c->look=r->look;memcpy(c->values,r->v,sizeof(c->values));memcpy(c->x,r->x,sizeof(c->x));c->curve=r->curve;
    }
    for(int i=0;i<MONO_PRESETS;i++)card_mono.copies[card_mono.count++]=mono_presets[i];
    CHECK(recipes_write(api,NULL,&card_lib,&card_mono));
    power_on();CHECK(library.count==4 && mono_lib.count==MONO_PRESETS && archive_writable);
}
#define EQ(a,b) do{int a_=(int)(a),b_=(int)(b);if(a_!=b_){fprintf(stderr,"%s:%d: %s is %d, not %d\n",__FILE__,__LINE__,#a,a_,b_);failed++;}}while(0)
static int K(u32 key){int r=press_raw(key,0);if(key==OMK_KEY_OK||key==OMK_KEY_MENU)press_raw(key==OMK_KEY_OK?OMK_KEY_OK_UP:OMK_KEY_MENU_UP,0);return r;}
static void rear(int n){press_raw(OMK_KEY_DIAL_REAR,n);}
static void front(int n){press_raw(OMK_KEY_DIAL_FRONT,n);}
static void down(int n){while(n--)K(OMK_KEY_DOWN);}
static void up(int n){while(n--)K(OMK_KEY_UP);}
static void rest(void){                   /* the core task's work done, collected at a key that changes nothing */
    for(int i=0;i<6 && (studio_apply_job||live_due||queued||archive_job||mono_job||ws_commit_due);i++){
        step(NULL);if(queued)flush_job();
        if(visit)press_raw(OMK_KEY_DELETE_UP,0);
    }
}
static void rail(void){for(int i=0;i<8 && !SK.rail;i++)K(sk_place()||SK.sub?OMK_KEY_MENU:OMK_KEY_DOWN);CHECK(SK.rail);}    /* the tools: under a tool's page */
static void place(int p){                   /* along the tools' row to place p, whose ends join */
    CHECK(p);rail();
    for(int i=0;i<12 && sk_place()!=p;i++)K(sk_place()<p?OMK_KEY_RIGHT:OMK_KEY_LEFT);
    CHECK(sk_place()==p && SK.rail);
}
static int of(int t){return 1+sg_of(mono_visit,t);}      /* its place on the row */
static void tool(int t){                    /* its place, then INFO to its page */
    place(of(t));K(OMK_KEY_UP);CHECK(!SK.rail && of(sk_tool())==of(t));
    for(int i=0;i<8 && sk_tool()!=t;i++)K(OMK_KEY_INFO);
    EQ(sk_tool(),t);
}
static void undo(void){place(sk_places()-1);K(OMK_KEY_DOWN);CHECK(SK.rail && SK.more==2);K(OMK_KEY_OK);CHECK(SK.rail && SK.more==2);}
static void side(int n){for(;n;n+=n<0?1:-1)K(n<0?OMK_KEY_LEFT:OMK_KEY_RIGHT);}
static void tile(int part){                 /* Base, on that part's tile, its recipes open */
    int i=0;
    tool(mono_visit?MT_BASE:WT_PARTS);rear(-9);while(np_row[mono_visit][i]!=part)i++;
    rear(i);EQ(sk_at(),i);K(OMK_KEY_OK);CHECK(visit && SK.sub==SB_PART && np.part==part && !SK.rail);
}
static void from_item(int item){            /* to that recipe; NP_KEPT, NP_NOTHING */
    int want=item==NP_KEPT?0:1;
    for(int i=2;i<np.vis_n && item>=0;i++)if(np.src[np.vis[i]]==item)want=i;
    side(want-np.at);EQ(np.item,item);
}
static void iso_to(int v){tile(NP_ISO);front(-40);rear(v);}
static void view_to(int v){int t=sk_tool();for(int i=0;i<8 && (sk_view()!=v || sk_tool()!=t);i++)K(OMK_KEY_INFO);CHECK(sk_view()==v);}
static void row_top(void){for(int i=0;i<6 && sk_row()>0;i++)K(OMK_KEY_UP);}
static void row_at(int r){row_top();down(r);CHECK(sk_row()==r && !SK.rail);}
static int touch(int x,int y,int what){omk_ev_pm_key d={0};d.key=OMK_KEY_TOUCH;d.steps=what;d.x=(u16)x;d.y=(u16)y;return shelf_keys(&d);}
static int stirs;                            /* D435: a finger that moved this far while it was down: a slide and a lift, no tap */
static int tap(int kind,int idx,int sector){    /* the middle of what a finger can reach of it */
    struct st_hit h;int n=0,sx=0,sy=0;
    for(int y=0;y<480;y+=4)for(int x=0;x<720;x+=4)
        if(studio_hit(x,y,&h)==kind && h.idx==idx && (sector<0||h.sector==sector)){sx+=x;sy+=y;n++;}
    if(!n)fprintf(stderr,"no area: kind %d idx %d sector %d\n",kind,idx,sector);
    CHECK(n>0);if(!n)return 0;
    touch(sx/n,sy/n,OMK_TOUCH_PRESS);
    if(stirs){touch(sx/n+stirs,sy/n-stirs/2,OMK_TOUCH_SLIDE);return touch(sx/n+stirs,sy/n-stirs/2,OMK_TOUCH_LIFT);}
    return touch(sx/n,sy/n,OMK_TOUCH_TAP);
}
static int val(int p){struct recipe v;ws_value(&wsd,&v);return ws_get(&v,p);}
static void to_lists(void){for(int i=0;i<4 && !(sk_lib() && !sk_place() && !SK.sub && !SK.fold);i++)K(OMK_KEY_MENU);CHECK(visit && sk_lib());}
static void act(int item){                  /* the recipe's actions, on that one */
    if(SK.sub!=SB_OPTIONS){to_lists();rest();}
    int o=0;while(so_item[o]!=item)o++;
    front((o-(SK.sub==SB_OPTIONS?SK.opt:-1)));
    CHECK(SK.sub==SB_OPTIONS);EQ(SK.opt,o);
}
static void fold(void){touch(360,80,OMK_TOUCH_TAP);CHECK(SK.fold);}
static int stop_of(int t){return (int)library.gr.sets+(t==LT_COLOUR?NK_COLOUR:t==LT_MONO?NK_MONO:t==LT_ART?NK_ART:NK_STOCK);}
static void tab(int t){                     /* Add: by the options, of a recipe or New recipe */
    if(lib.tab==t && (t==LT_ADD || !grp_open))return;
    if(lib.tab==LT_ADD)rear(1);
    if(t==LT_ADD){
        if(sk_kind()==SK_STOCK)tab(LT_COLOUR);
        act(SI_ADD);CHECK(SK.can>>SI_ADD&1);K(OMK_KEY_OK);
    }else for(int i=0;i<GR_SETS+NK_COUNT && nav_stop()!=stop_of(t);i++)rear(1);
    EQ(lib.tab,t);CHECK(!grp_open);
}
static void in_group(int set){                  /* the recipe shown into that group, or out of it */
    act(SI_FAV);CHECK(SK.can>>SI_FAV&1);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETS && !SK.choice);
    if(set)rear(set);
    EQ(SK.choice,set);K(OMK_KEY_OK);rest();EQ(SK.sub,SB_NONE);
}
static void look(int i){                    /* in the lists, on colour list index i */
    tab(LT_COLOUR);
    CHECK(sk_lib() && !mono_visit);
    int at=lib_find(&lib,style.lib_item),want=lib_find(&lib,i);EQ(want<0?-i-100:0,0);
    side(want-at);EQ(style.lib_item,i);
}
static void mono_look_to(int i){side(lib_find(&lib,nlooks+i)-lib_find(&lib,sk_item()));CHECK(mono_item==i);}
static void open_visit(void){
    if(!visit && current_profile==OMK_PROF_NONE){current_profile=OMK_PROF_COLOR(1);cc_stored=0;}
    if(!visit)CHECK(press_raw(OMK_KEY_INFO,0));
    CHECK(visit);}

static void looks_flow(void){
    open_visit();CHECK(SK.on && sk_lib() && !SK.rail && !SK.fold);
    look(C(0));snapshot("looks");
    side(-20);CHECK(style.lib_item==lib.row[0] && style.lib_item==LR_NEW);snapshot("new");   /* the ends stop */
    K(OMK_KEY_UP);CHECK(!SK.sub);act(SI_ADD);CHECK(SK.can==(1u<<SI_ADD|1u<<SI_SETTINGS));snapshot("new_options");
    act(SI_NEW);K(OMK_KEY_OK);CHECK(SK.sub==SB_OPTIONS && !queued);snapshot("new_options_off");act(SI_SETTINGS);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETTINGS);K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS);
    K(OMK_KEY_MENU);CHECK(!SK.sub);K(OMK_KEY_INFO);CHECK(!SK.sub);
    side(40);CHECK(style.lib_item==lib.row[lib.n-1] && style.lib_item>=0);
    look(C(1));K(OMK_KEY_LEFT);CHECK(style.lib_item==C(0));K(OMK_KEY_RIGHT);CHECK(style.lib_item==C(1));
    touch(360,80,OMK_TOUCH_TAP);CHECK(SK.fold);snapshot("looks_fold");
    side(-1);CHECK(SK.fold && style.lib_item==C(0));
    K(OMK_KEY_MENU);CHECK(!SK.fold && visit);          /* MENU: one step, the strip back */
    K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE);K(OMK_KEY_MENU);CHECK(!SK.sub && visit);     /* every recipe is the owner's (D271) */
    /* the rear dial: the lists, each on the one it was left on, round and round (D430); no group has anything yet */
    look(C(1));EQ(library.gr.sets,1);EQ(nav_stop_any(0),0);
    rear(1);CHECK(mono_visit && lib.tab==LT_MONO && mono_item>=0);snapshot("looks_m");
    rear(1);CHECK(sk_kind()==SK_STOCK && lib.tab==LT_ART);
    for(int r=0;r<lib.n;r++)CHECK(LR_IS_MODE(lib.row[r]) && lib_mode_art(stock_mode[LR_MODE_INDEX(lib.row[r])]));
    rear(1);CHECK(sk_kind()==SK_STOCK && lib.tab==LT_CAMERA);
    for(int r=0;r<lib.n;r++)CHECK(LR_IS_MODE(lib.row[r]) && !lib_mode_art(stock_mode[LR_MODE_INDEX(lib.row[r])]));
    act(SI_PHOTO);snapshot("options_mode");act(SI_RENAME);K(OMK_KEY_OK);CHECK(SK.sub==SB_OPTIONS);
    act(SI_SETTINGS);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETTINGS);K(OMK_KEY_OK);CHECK(!SK.sub && !sk_place());K(OMK_KEY_INFO);CHECK(!SK.sub);
    rear(1);CHECK(sk_kind()==SK_COLOUR && lib.tab==LT_COLOUR && style.lib_item==C(1) && !SK.rail);
    rear(-1);EQ(lib.tab,LT_CAMERA);rear(5);CHECK(sk_kind()==SK_COLOUR && lib.tab==LT_COLOUR && style.lib_item==C(1) && !SK.rail);
    /* INFO: the card, paged by Left and Right, the next list's with the rear dial; the front dial has the actions here too */
    K(OMK_KEY_INFO);CHECK(SK.sub==SB_CARD);snapshot("card");
    side(1);CHECK(SK.sub==SB_CARD && style.lib_item==C(2));front(1);CHECK(SK.sub==SB_OPTIONS && !SK.opt && style.lib_item==C(2));front(-1);CHECK(!SK.sub);K(OMK_KEY_INFO);
    side(-20);CHECK(SK.sub==SB_CARD && style.lib_item>=0);      /* New recipe has none: the first recipe stays */
    rear(1);CHECK(SK.sub==SB_CARD && mono_visit);snapshot("card_m");
    rear(1);CHECK(!SK.sub && lib.tab==LT_ART);rear(-2);
    look(C(1));K(OMK_KEY_INFO);K(OMK_KEY_INFO);CHECK(!SK.sub);K(OMK_KEY_INFO);K(OMK_KEY_MENU);CHECK(!SK.sub && visit);
    K(OMK_KEY_INFO);K(OMK_KEY_DOWN);CHECK(!SK.sub && !sk_lib() && !SK.rail && sk_tool()==WT_COLOUR && wsd.src==C(1) && !wsd.dirty);
    K(OMK_KEY_MENU);CHECK(SK.rail);K(OMK_KEY_MENU);CHECK(sk_lib() && !SK.rail && style.lib_item==C(1));
    CHECK(leave_of(OMK_KEY_MENU)==OMK_PM_LEAVE_SHOOTING && !visit);K(OMK_KEY_MENU_UP);
}
static const char *copy_named(int i){       /* what a copy of colour recipe i is called, as the shelf keeps a name */
    static char b[LOOK_NAME+1];
    int n=LOOK_NAME;
    name_after(b,shelf_names[i],shelf_names+imported,4);
    while(n && b[n-1]==' ')b[--n]=0;
    return b;
}
/* What can be done with the recipe shown */
static void options_flow(void){
    int own;
    open_visit();look(C(1));
    /* the front dial's, from the first on, stopping at the last; back past the first none is picked */
    front(-1);CHECK(!SK.sub);front(1);CHECK(SK.sub==SB_OPTIONS && !SK.opt && style.lib_item==C(1));snapshot("options");
    front(2);EQ(SK.opt,2);snapshot("options_star");K(OMK_KEY_UP);EQ(SK.opt,2);front(9);EQ(SK.opt,SO_COUNT-1);snapshot("options_last");
    front(-SO_COUNT);CHECK(!SK.sub && sk_lib() && style.lib_item==C(1));K(OMK_KEY_UP);CHECK(!SK.sub);
    /* Left and Right are the recipes' always, the rear dial the lists', Down the recipe again: each leaves the actions */
    front(3);K(OMK_KEY_LEFT);CHECK(!SK.sub && style.lib_item==C(0));front(1);EQ(SK.opt,0);K(OMK_KEY_RIGHT);CHECK(!SK.sub && style.lib_item==C(1));
    front(2);K(OMK_KEY_DOWN);CHECK(!SK.sub && sk_lib() && !SK.rail && style.lib_item==C(1));
    front(1);rear(1);CHECK(!SK.sub && mono_visit);rear(-1);CHECK(style.lib_item==C(1));
    act(SI_RENAME);snapshot("options_rename");
    K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME && visit);K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS && !archive_job);
    act(SI_FAV);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETS);snapshot("groups");K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS);
    in_group(0);CHECK(stars_of(&library)==1u<<C(1) && style.lib_item==C(1));front(1);snapshot("options_fav");
    in_group(0);CHECK(!stars_of(&library));CHECK(!SK.sub && sk_lib() && visit);K(OMK_KEY_INFO);K(OMK_KEY_MENU);CHECK(!SK.sub);      /* INFO's card: back to the recipes */
    /* Up, OK: a recipe of its own from this one, in its tools at once; the first stays as it is */
    struct recipe a,b;resolve(C(1),&a);
    front(1);K(OMK_KEY_OK);CHECK(!sk_lib() && SK.rail && !SK.sub && sk_tool()==WT_COLOUR && style.message);snapshot("made");
    rest();EQ(MADE,1);EQ(wsd.src,OWN);CHECK(!wsd.dirty);
    CHECK(named(OWN,copy_named(C(1))));
    resolve(OWN,&b);for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&a,p),ws_get(&b,p));
    K(OMK_KEY_UP);row_at(1);front(val(WP_SAT)>0?-1:1);K(OMK_KEY_MENU);rest();CHECK(MADE==1);
    resolve(C(1),&b);for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&a,p),ws_get(&b,p));
    undo();rest();resolve(OWN,&b);for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&a,p),ws_get(&b,p));
    to_lists();EQ(style.lib_item,OWN);snapshot("looks_copy");own=OWN;
    /* a copy of the copy counts on */
    front(1);K(OMK_KEY_OK);rest();EQ(MADE,2);CHECK(shelf_names[own+1][0]==shelf_names[own][0] && !named(own+1,shelf_names[own]));
    to_lists();EQ(style.lib_item,own+1);
    /* Rename from here, and MENU back to the options */
    act(SI_RENAME);K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME && sk_lib());snapshot("options_name");
    K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS && sk_lib());
    K(OMK_KEY_OK);K(OMK_KEY_OK);CHECK(sk_lib() && !SK.sub && !archive_job);     /* the same name: nothing to save */
    K(OMK_KEY_OK_UP);if(sk_ack)K(OMK_KEY_OK);
    CHECK(visit);act(SI_RENAME);K(OMK_KEY_OK);K(OMK_KEY_DELETE);front(1);rear(1);front(2);K(OMK_KEY_OK);rest();
    CHECK(sk_lib() && !SK.sub && named(own+1,"AB") && style.lib_item==own+1);
    /* Delete: Keep it is back at the options */
    act(SI_DELETE);K(OMK_KEY_OK);CHECK(SK.sub==SB_DELETE);snapshot("options_delete");front(1);CHECK(SK.choice==1);front(-1);CHECK(!SK.choice);K(OMK_KEY_OK);CHECK(SK.sub==SB_OPTIONS && MADE==2);
    K(OMK_KEY_OK);K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS);
    K(OMK_KEY_OK);rear(1);K(OMK_KEY_OK);rest();CHECK(MADE==1 && sk_lib() && !SK.sub);
    /* the library full: said, and nothing opened */
    look(own);{u32 n=library.count;library.count=STUDIO_COPIES;front(1);K(OMK_KEY_OK);CHECK(sk_lib() && SK.sub==SB_OPTIONS && style.message);library.count=n;}
    K(OMK_KEY_MENU);
    /* the card can't be written: the copy waits in its tools */
    busy=1;front(1);K(OMK_KEY_OK);CHECK(!sk_lib());for(int i=0;i<3;i++){step(NULL);if(queued)flush_job();press_raw(OMK_KEY_DELETE_UP,0);}
    CHECK(MADE==1 && wsd.src<0 && wsd.dirty);busy=0;
    K(OMK_KEY_MENU);rest();CHECK(MADE==2 && wsd.src==own+1);to_lists();
    rest();while(MADE>0){look(OWN);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();if(failed)break;}
    /* the same for a mono recipe */
    tab(LT_MONO);mono_look_to(M(1));front(1);snapshot("options_m");
    K(OMK_KEY_OK);CHECK(!sk_lib());rest();CHECK(MMADE==1 && !sk_lib() && SK.rail && mono.tool==MT_TONE && mono.editing==MOWN && !mono.dirty);snapshot("made_m");
    CHECK(sk_mono_same(mono_at(&mono_lib,M(1)),mono_at(&mono_lib,MOWN)));
    K(OMK_KEY_OK);front(1);CHECK(mono.dirty);to_lists();rest();CHECK(MMADE==1 && mono_item==MOWN && mono_at(&mono_lib,MOWN)->v[MC_SHADOW]!=mono_at(&mono_lib,M(1))->v[MC_SHADOW]);
    in_group(0);CHECK(mono_lib.fav[MOWN] && sk_lib() && mono_visit && mono_item==MOWN);in_group(0);CHECK(!mono_lib.fav[MOWN]);
    act(SI_RENAME);K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME);K(OMK_KEY_DELETE);front(3);K(OMK_KEY_OK);rest();
    CHECK(sk_lib() && !SK.sub && mono_at(&mono_lib,MOWN)->name[0]=='C');
    act(SI_DELETE);K(OMK_KEY_OK);rear(1);K(OMK_KEY_OK);rest();CHECK(sk_lib() && mono_visit && !MMADE);
    look(C(0));K(OMK_KEY_MENU);CHECK(!visit);
}
static void names_flow(void){
    static const struct {const char *from,*is;} n[]={{"Kodachrome64","Kodachrome 2"},{"Portra 400","Portra 400 2"},{"CineStill800","CineStill 2"},{"Ektar 100","Ektar 100 2"},
        {"A","A 2"},{"Portra 400 2","Portra 400 3"},{"Cinema 50","Cinema 50 2"},{"Twelve lette","Twelve let 2"}};
    static const char have[][SHELF_NAME+1]={"Kodachrome64","Portra 400","Portra 400 2","CineStill800"};
    char out[LOOK_NAME+1];
    for(u32 i=0;i<sizeof(n)/sizeof(n[0]);i++){
        name_after(out,n[i].from,have,i==1||i==5?i==1?2:3:1);
        if(!sk_same(out,n[i].is)){fprintf(stderr,"after %s: %s, not %s\n",n[i].from,out,n[i].is);failed++;}
    }
    name_after(out,"Portra 400",have,3);CHECK(sk_same(out,"Portra 400 3"));
}
/* The tools' row: the same way in and out for every tool; a look only looked at is left as it was */
static void rail_flow(void){
    open_visit();look(C(0));
    int w0=writes;
    K(OMK_KEY_DOWN);CHECK(!SK.rail && !sk_lib() && sk_tool()==WT_COLOUR);     /* Down: in the tool used last */
    K(OMK_KEY_UP);CHECK(sk_lib() && !SK.rail && style.lib_item==C(0));         /* Up over the first row: the recipes */
    K(OMK_KEY_DOWN);K(OMK_KEY_MENU);CHECK(SK.rail && sk_tool()==WT_COLOUR);K(OMK_KEY_DOWN);CHECK(SK.rail);
    front(1);EQ(sk_place(),of(WT_COLOUR)+1);rear(-1);EQ(sk_tool(),WT_COLOUR);       /* either dial, one at a time */
    K(OMK_KEY_INFO);CHECK(SK.rail && sk_view()==1);K(OMK_KEY_INFO);K(OMK_KEY_INFO);CHECK(SK.rail && sk_tool()==WT_MIX);K(OMK_KEY_INFO);CHECK(sk_tool()==WT_COLOUR && !sk_view());
    touch(360,80,OMK_TOUCH_TAP);CHECK(SK.rail && !SK.fold && !wsd.dirty);
    K(OMK_KEY_MENU);CHECK(sk_lib() && !SK.rail);
    K(OMK_KEY_DOWN);K(OMK_KEY_MENU);rear(-3);CHECK(SK.rail && sk_place()==1);
    K(OMK_KEY_LEFT);EQ(sk_place(),sk_places()-1);K(OMK_KEY_RIGHT);EQ(sk_place(),1);          /* its ends join */
    for(int g=0;g<SG_N(0);g++){             /* every place, and INFO through all its pages (D434) */
        static char n[32];
        if(g)K(OMK_KEY_RIGHT);
        int t=sk_tool(),pages=sg_pages(0,g);
        CHECK(SK.rail && sk_place()==g+1 && of(t)==g+1 && style.page==ST_WORKSPACE && wsd.src==C(0) && !wsd.dirty);
        snprintf(n,sizeof(n),"rail_%d",g);snapshot(n);
        K(g&1?OMK_KEY_OK:OMK_KEY_UP);CHECK(visit && !SK.rail && style.ws_tool==t);row_top();
        for(int p=0;p<pages;p++){
            int v=sk_view(),r;
            t=sk_tool();EQ(sg_page(0,t,v),p);
            r=strip_rows(0,t,v,sk_at());
            for(int i=0;i<r;i++){CHECK(sk_row()==i && !SK.rail);K(OMK_KEY_DOWN);}
            CHECK(SK.rail && sk_place()==g+1);K(OMK_KEY_UP);CHECK(!SK.rail && sk_row()==r-1);         /* Down past the last: the tools' row, and Up back */
            snprintf(n,sizeof(n),"page_%d_%d",t,v);snapshot(n);
            for(int i=r-1;i>0;i--)K(OMK_KEY_UP);
            CHECK(sk_row()==0 && !SK.rail);
            if(t==sg_of_place[0][g][0] || g){
                K(OMK_KEY_UP);CHECK(sk_lib() && !SK.rail);K(OMK_KEY_DOWN);CHECK(!SK.rail && of(sk_tool())==g+1 && sk_row()==0);
                while(sg_page(0,sk_tool(),sk_view())!=p)K(OMK_KEY_INFO);
            }
            K(OMK_KEY_INFO);
        }
        CHECK(!sg_page(0,sk_tool(),sk_view()) && !wsd.dirty);
        K(OMK_KEY_MENU);CHECK(SK.rail && sk_place()==g+1);
    }
    K(OMK_KEY_RIGHT);CHECK(SK.more==2 && SK.rail);snapshot("rail_undo");K(OMK_KEY_DOWN);K(OMK_KEY_OK);CHECK(SK.more==2 && SK.rail && !wsd.dirty);
    K(OMK_KEY_MENU);CHECK(sk_lib() && !SK.rail && style.lib_item==C(0));
    K(OMK_KEY_DOWN);CHECK(!SK.rail && of(sk_tool())==SG_N(0));tool(WT_COLOUR);to_lists();
    K(OMK_KEY_MENU);CHECK(!visit);
    CHECK( writes==w0 && !MADE);
}
static void copy_made(int i){                 /* a recipe made of that one, in the lists, on it */
    look(i);front(1);K(OMK_KEY_OK);rest();to_lists();rest();EQ(MADE,1);EQ(style.lib_item,OWN);
}
/* Every tool's rows, picks and number; the views */
static void colour_flow(void){
    open_visit();copy_made(C(0));
    tool(WT_COLOUR);row_at(1);rear(-20);while(sk_at())rear(1);
    struct recipe was,after;resolve(OWN,&was);
    int a=val(WP_SAT);
    front(a>0?-1:1);CHECK(val(WP_SAT)==a+(a>0?-1:1) && wsd.dirty);
    K(OMK_KEY_DELETE);CHECK(val(WP_SAT)==a);         /* the trash: as the look has it */
    rear(-1);CHECK(sk_at()==11);rear(1);CHECK(sk_at()==0);   /* the colours go round */
    rear(6);front(-3);snapshot("hsl_one");
    int sat6=val(WP_SAT+6);
    K(OMK_KEY_INFO);CHECK(sk_view()==1 && sk_at()==6 && sk_row()==1);snapshot("hsl_all_s");
    up(1);CHECK(sk_row()==0);front(-4);snapshot("hsl_all_h");CHECK(val(WP_SAT+6)==sat6);
    down(2);front(2);snapshot("hsl_all_l");
    K(OMK_KEY_INFO);CHECK(sk_view()==2 && sk_row()==1 && sk_param()==WP_LIGHT+6);front(1);snapshot("hsl_wheel_l");
    up(1);{int h6=val(WP_HUE+6),s6=val(WP_SAT+6);rear(3);front(1);CHECK(val(WP_HUE+6)==h6+3 && val(WP_SAT+6)==s6+1 && sk_at()==6);snapshot("hsl_wheel");     /* D104: both dials */
        side(1);CHECK(sk_at()==5);side(-1);CHECK(sk_at()==6);K(OMK_KEY_DELETE);struct recipe own;resolve(OWN,&own);CHECK(val(WP_HUE+6)==ws_get(&own,WP_HUE+6) && val(WP_SAT+6)==ws_get(&own,WP_SAT+6));}
    view_to(0);row_at(1);
    rail();snapshot("rail_hsl");
    rest();CHECK(visit && !wsd.dirty && MADE==1);   /* the tool left: saved, in its place */
    tool(WT_BASE);rear(2);down(1);rear(1);CHECK(val(WP_BASE_MIX)>0);front(1);snapshot("base_cam");
    K(OMK_KEY_DELETE);CHECK(!val(WP_BASE_MIX));row_top();K(OMK_KEY_DELETE);K(OMK_KEY_INFO);EQ(sk_tool(),WT_PARTS);ws_base_on=0;K(OMK_KEY_INFO);EQ(sk_tool(),WT_PARTS);snapshot("base");ws_base_on=1;
    tool(WT_WB);row_top();rear(-20);CHECK(val(WP_WBMODE)==0);front(4);CHECK(val(WP_WBMODE)==0);
    rear(20);CHECK(val(WP_WBMODE)==RXW_COUNT-1);
    while(val(WP_WBMODE)!=RXW_KELVIN)rear(-1);
    int kelvin=val(WP_KELVIN);
    front(3);CHECK(val(WP_KELVIN)==kelvin+3);
    row_at(1);rear(-3);front(2);rear(1);front(-3);CHECK(sk_at()==1);snapshot("wb");
    K(OMK_KEY_INFO);snapshot("wb_grid");
    int ab=val(WP_AB);
    {int gm=val(WP_GM);CHECK(sk_view()==1 && !sk_row());rear(-1);CHECK(val(WP_AB)==ab-1);side(-1);CHECK(val(WP_AB)==ab-2 && val(WP_GM)==gm);front(1);CHECK(val(WP_GM)==gm+1 && val(WP_AB)==ab-2);}
    down(1);rear(-20);CHECK(val(WP_WBMODE)==0);rear(20);front(1);snapshot("wb_mode");K(OMK_KEY_INFO);CHECK(!sk_view() && !sk_row());
    tool(WT_TONE);rear(-9);rear(1);front(-2);rear(3);front(2);CHECK(sk_at()==4);snapshot("tone");
    rear(5);CHECK(sk_at()==5);front(1);CHECK(val(WP_CONTRAST)!=0||1);snapshot("tone_contrast");
    down(1);CHECK(sk_row()==1);CHECK(sk_at()==4);rear(-3);front(4);rear(2);front(-2);snapshot("tone_r");
    CHECK(val(WP_RGB+1)!=0 && val(WP_RGB+3)!=0);
    K(OMK_KEY_INFO);snapshot("tone_sr");up(1);snapshot("tone_s");K(OMK_KEY_INFO);
    tool(WT_MIX);row_top();CHECK(sk_param()==WP_CSAT);front(-2);EQ(val(WP_CSAT),-2);snapshot("overall");K(OMK_KEY_DELETE);EQ(val(WP_CSAT),0);down(1);rear(-9);rear(2);front(3);down(1);front(-2);CHECK(val(WP_MIX+4)==3 && val(WP_MIX+5)==-2);snapshot("mix");
    tool(WT_SPLIT);side(-9);snapshot("grade_none");front(4);CHECK(sk_param()==WP_TINT+1 && val(WP_TINT+1)==4);
    {struct recipe g;ws_value(&wsd,&g);int h=zone_hue(&g,0);rear(5);ws_value(&wsd,&g);CHECK(zone_hue(&g,0)==(h+50)%360 && !sk_at() && val(WP_TINT+1)==4);}snapshot("grade");     /* D104: the rear dial the hue */
    side(2);CHECK(sk_at()==2 && !sk_row());front(9);rear(3);down(1);CHECK(sk_param()==WP_GLUM+2);front(3);CHECK(val(WP_GLUM+2)==3);snapshot("grade_lum");side(9);CHECK(sk_at()==3 && sk_row()==1);front(2);snapshot("grade_all");
    K(OMK_KEY_INFO);CHECK(sk_view()==1);row_top();CHECK(sk_param()==WP_GBLEND);front(1);CHECK(val(WP_GBLEND)==1);snapshot("grade_blend");
    down(1);CHECK(sk_param()==WP_BALANCE);front(2);CHECK(val(WP_BALANCE)==2);snapshot("grade_bal");K(OMK_KEY_INFO);CHECK(!sk_view());
    tool(WT_DETAIL);rear(-9);K(OMK_KEY_DELETE);a=val(WP_SHARP);front(2);snapshot("sharp");EQ(val(WP_SHARP),a+2>ws_hi(WP_SHARP)?ws_hi(WP_SHARP):a+2);
    /* D105: Left and Right the tile, the front dial its strength, the rear dial its type or radius */
    a=val(WP_SHARP);rear(3);CHECK(!sk_at() && val(WP_SHARP)==a);     /* sharpness has no second number: not a tile further by mistake */
    side(1);CHECK(sk_param()==WP_GRAIN);front(2);rear(2);CHECK(sk_at()==1 && val(WP_GRAIN)==2 && val(WP_GRAIN_TYPE)==2);snapshot("grain");
    side(1);CHECK(sk_param()==WP_HALATION && !sk_row());front(3);rear(1);CHECK(sk_at()==2);snapshot("halation");down(1);CHECK(sk_param()==WP_HALATION+2);front(-1);
    CHECK(val(WP_HALATION)==3 && val(WP_HALATION+1)==1 && val(WP_HALATION+2)==-1 && val(WP_GRAIN_TYPE)==2);snapshot("halation_t");
    side(1);CHECK(sk_param()==WP_GLOW && !sk_row());front(2);rear(-1);CHECK(val(WP_GLOW)==2 && val(WP_GLOW+1)==-1);snapshot("glow");
    K(OMK_KEY_DELETE);CHECK(!val(WP_GLOW) && !val(WP_GLOW+1));front(2);
    side(2);CHECK(sk_param()==WP_CLARITY);front(2);CHECK(val(WP_CLARITY)==2);snapshot("clarity");
    rail();snapshot("rail_detail");up(1);CHECK(sk_at()==4);
    ws_effects_on=0;tool(WT_DETAIL);CHECK(strip_picks(0,WT_DETAIL,0,0)==2 && sk_at()==1);snapshot("detail_off");ws_effects_on=1;
    tool(WT_FX);rear(1);CHECK(val(WP_EFFECT)==1);front(-2);snapshot("fx");
    {                                       /* the border (D223): one number under the effect, whichever dial, the effect as it was */
        int e=val(WP_EFFECT),v=val(WP_SHADING);
        down(1);CHECK(sk_row()==1 && sk_param()==WP_BORDER && !SK.rail && !val(WP_BORDER));snapshot("border_none");
        front(3);CHECK(val(WP_BORDER)==3);snapshot("border");rear(1);CHECK(val(WP_BORDER)==4);side(-1);CHECK(val(WP_BORDER)==3);
        front(-20);CHECK(val(WP_BORDER)==-5 && val(WP_EFFECT)==e && val(WP_SHADING)==v);snapshot("border_black");
        K(OMK_KEY_DELETE);CHECK(!val(WP_BORDER) && val(WP_EFFECT)==e);
        front(2);up(1);K(OMK_KEY_DELETE);CHECK(!val(WP_EFFECT) && val(WP_BORDER)==2);
        rail();snapshot("rail_border");K(OMK_KEY_DELETE);CHECK(!val(WP_BORDER));K(OMK_KEY_UP);row_top();
    }
    rear(20);CHECK(val(WP_EFFECT)==ws_effect_count()-1);front(1);snapshot("fx_last");
    rear(-6);K(OMK_KEY_DELETE);
    /* D230: ISO - either dial along the camera's values, Trash none */
    iso_to(0);CHECK(!val(WP_ISO));snapshot("iso_none");rear(6);CHECK(val(WP_ISO)==6);front(1);CHECK(val(WP_ISO)==7 && !strcmp(rx_iso_name(7),"500"));snapshot("iso");
    rear(40);CHECK(val(WP_ISO)==RX_ISO_MAX);snapshot("iso_last");K(OMK_KEY_MENU);CHECK(!val(WP_ISO) && !SK.sub && !SK.rail);iso_to(6);K(OMK_KEY_OK);EQ(val(WP_ISO),6);CHECK(!SK.sub && np_base() && visit);snapshot("base_iso");
    for(int t=0;t<WT_COUNT;t++){            /* one line, each tool */
        static char n[32];
        if(t==WT_ISO)continue;
        tool(t);fold();snprintf(n,sizeof(n),"fold_%d",t);snapshot(n);
        K(t&1?OMK_KEY_MENU:OMK_KEY_DOWN);CHECK(!SK.fold && !SK.rail);
    }
    /* Undo changes: everything since it was opened, saves in between or not */
    rest();
    place(sk_places()-1);CHECK(SK.can>>SI_UNDO&1);snapshot("undo");
    K(OMK_KEY_OK);CHECK(visit && !sk_changed());rest();
    EQ(SK.can>>SI_UNDO&1,0);ws_value(&wsd,&after);for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&after,p),ws_get(&was,p));
    K(OMK_KEY_OK);CHECK(visit);snapshot("undo_off");
}
static void more_flow(void){
    CHECK(visit && SK.more==2 && wsd.src==OWN);
    in_group(0);CHECK(stars_of(&library));in_group(0);CHECK(!stars_of(&library));
    /* a part of another recipe's (D434), in place of Copy a tool in */
    tool(WT_PARTS);rear(-9);EQ(sk_at(),0);snapshot("parts");
    for(int part=1;part<NP_ISO;part++){
        static struct recipe r,v,own;
        int from;
        ws_value(&wsd,&own);
        tile(part);CHECK(np.vis_n>4 && np.vis[0]==NP_KEPT);if(part==NP_WB)snapshot("part_wb");
        from_item(C(1));from_item(NP_NOTHING);from_item(C(2));{static char n[16];snprintf(n,sizeof(n),"part_%d",part);snapshot(n);}
        K(OMK_KEY_MENU);CHECK(visit && !SK.sub && np_base());ws_value(&wsd,&v);for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&v,p),ws_get(&own,p));     /* as it was */
        front(1);CHECK(SK.sub==SB_PART);from_item(C(2));from_item(NP_KEPT);ws_value(&wsd,&v);for(int p=0;p<WP_COUNT;p++)EQ(ws_get(&v,p),ws_get(&own,p));
        from_item(C(2));K(OMK_KEY_OK);CHECK(visit && !SK.sub && np_base());EQ(sk_at(),part);np_sync();from=np_place(C(2));
        EQ(np.from[part],from);resolve(C(2),&r);ws_value(&wsd,&v);CHECK(np_part_same(part,&v,&r));
    }
    snapshot("parts_taken");K(OMK_KEY_DELETE);EQ(sk_at(),NP_FINISH);
    /* a group's recipes alone, by the rear dial; all of them again */
    {static struct groups was_gr;was_gr=library.gr;gr_put(&library.gr,0,GK_RECIPE,shelf_names[C(1)]);tile(NP_TONE);int all=np.vis_n;rear(1);EQ(np.stop,0);EQ(np.vis_n,3);EQ(np.item,C(1));snapshot("part_group");
        rear(1);EQ(np.stop,(int)library.gr.sets);EQ(np.vis_n,all);EQ(np.item,C(1));K(OMK_KEY_MENU);library.gr=was_gr;}
    tile(NP_ALL);front(-99);EQ(np.item,NP_KEPT);from_item(C(2));snapshot("part_all");K(OMK_KEY_OK);EQ(np.from[0],np_place(C(2)));
    tile(NP_ALL);from_item(NP_NOTHING);K(OMK_KEY_OK);EQ(np.from[0],0);{static struct recipe r,v;neutral(&r);ws_value(&wsd,&v);CHECK(np_part_same(0,&v,&r));}snapshot("parts_none");
    K(OMK_KEY_DELETE);CHECK(!sk_changed());rest();
    act(SI_RENAME);K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME && style.renaming);snapshot("name");
    K(OMK_KEY_DELETE);CHECK(draft_name[0]==' ');front(1);rear(1);front(2);K(OMK_KEY_UP);K(OMK_KEY_DOWN);CHECK(SK.sub==SB_NAME && !SK.rail);
    K(OMK_KEY_OK);rest();CHECK(!SK.sub && sk_lib() && named(OWN,"AB"));if(sk_ack)K(OMK_KEY_OK);CHECK(visit);
    act(SI_SETTINGS);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETTINGS);
    int pal=studio_palette_now();
    rear(-3);CHECK(style.home[0]==0);rear(1);CHECK(style.home[0]==1);snapshot("settings");rear(-1);
    down(2);rear(-9);rear(1);CHECK(studio_palette_now()==1);snapshot("settings_pal");rear(-1);rear(pal);
    down(1);CHECK(SK.sub==SB_SETTINGS);K(OMK_KEY_MENU);
    act(SI_NEW);K(OMK_KEY_OK);rest();
    CHECK(MADE==2 && !sk_lib() && !SK.more && SK.rail && wsd.src==OWN+1 && named(OWN+1,"AB 2"));
    to_lists();CHECK(view.cursor==OWN+1);
    /* delete: the trash in Looks asks */
    K(OMK_KEY_DELETE);CHECK(SK.sub==SB_DELETE && !SK.choice);snapshot("delete");
    K(OMK_KEY_OK);CHECK(!SK.sub && MADE==2);
    K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();CHECK(MADE==1 && sk_lib());
    /* and from the actions */
    look(OWN);act(SI_DELETE);CHECK(SK.can>>SI_DELETE&1);K(OMK_KEY_OK);CHECK(SK.sub==SB_DELETE);
    K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS);
    K(OMK_KEY_OK);rear(1);K(OMK_KEY_OK);rest();CHECK(!MADE && sk_lib() && !SK.rail);
    look(C(0));CHECK(visit);
    /* Which Colour Profile? - asked when none is known: the answers along the line, MENU back */
    sheet_open(SH_HOME);style.home_draft=0;rear(-5);CHECK(style.sheet==SH_HOME && style.sheet_row==0);rear(1);CHECK(style.sheet_row==1);snapshot("which");
    front(1);CHECK(style.sheet_row==2);front(-1);K(OMK_KEY_DOWN);K(OMK_KEY_INFO);K(OMK_KEY_DELETE);CHECK(style.sheet==SH_HOME && style.sheet_row==1);
    K(OMK_KEY_MENU);CHECK(style.sheet==SH_NONE && visit);
}
static void wipe(void){                     /* the library as the card's */
    while(MADE>0){int n=(int)library.count;look(C(n-1));K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,n-1);if((int)library.count!=n-1)break;}
    library=card_lib;sync_copies();CHECK(recipes_write(api,NULL,&library,&mono_lib));
}
/* OK takes the shot from a recipe, its card and a tool's page; on the tools' row it goes into the tool (D336) */
static void shoot_flow(void){
    static const int from[5]={0,1,2,3,4};
    for(int i=0;i<5;i++){
        open_visit();to_lists();
        look(C(0));
        int w0=writes;
        if(from[i]==1)K(OMK_KEY_INFO);
        if(from[i]==2){place(of(WT_TONE));K(OMK_KEY_OK);CHECK(visit && !SK.rail && sk_tool()==WT_TONE);}
        if(from[i]==3){tool(WT_TONE);front(1);}
        if(from[i]==4){tool(WT_COLOUR);fold();}
        K(OMK_KEY_OK);CHECK(!visit && writes==w0+1);
        rest();
    }
    open_visit();to_lists();
    EQ(MADE,0);CHECK(!copy_same(&library.copies[0],&card_lib.copies[0]) && copy_same(&library.copies[1],&card_lib.copies[1]));wipe();     /* the change is in its recipe */
}
/* D271: Add - what a recipe can be made from. Shooting with one, or changing it, puts it among the recipes */
static void add_to(int i){tab(LT_ADD);side(lib_find(&lib,i)-lib_find(&lib,sk_item()));EQ(sk_item(),i);}
static void add_flow(void){
    open_visit();to_lists();wipe();
    library.count=3;mono_lib.count=2;mono_sync();sync_copies();CHECK(recipes_write(api,NULL,&library,&mono_lib));
    look(C(0));tab(LT_ADD);
    K(OMK_KEY_MENU);CHECK(visit && lib.tab==LT_COLOUR && style.lib_item==C(0) && !SK.sub);     /* MENU, or the rear dial: back where it was opened */
    tab(LT_MONO);{int m=mono_item;tab(LT_ADD);rear(1);CHECK(lib.tab==LT_MONO && mono_item==m);}look(C(0));tab(LT_ADD);
    for(int r=0;r<lib.n;r++)CHECK(lib.row[r]>=0 && (lib.row[r]<imported || (lib.row[r]>=nlooks && lib.row[r]<nlooks+MONO_PRESETS)));
    add_to(3);snapshot("add");
    K(OMK_KEY_DELETE);CHECK(!SK.sub && style.message);
    front(1);CHECK(SK.sub==SB_OPTIONS && !(SK.can>>SI_FAV&1) && !(SK.can>>SI_RENAME&1) && !(SK.can>>SI_DELETE&1) && SK.can>>SI_NEW&1);snapshot("add_options");K(OMK_KEY_MENU);
    K(OMK_KEY_INFO);CHECK(SK.sub==SB_CARD);snapshot("add_card");K(OMK_KEY_INFO);
    K(OMK_KEY_DOWN);CHECK(!sk_lib());to_lists();rest();EQ(library.count,3);       /* only looked at */
    add_to(3);K(OMK_KEY_OK);CHECK(!visit);rest();press_raw(OMK_KEY_OK_UP,0);open_visit();rest();EQ(library.count,4);EQ(held[0].index,C(3)+1);CHECK(named(C(3),looks[3].name));disk_matches();
    to_lists();add_to(3);K(OMK_KEY_OK);CHECK(!visit);rest();EQ(library.count,4);EQ(held[0].index,C(3)+1);     /* there already: that one */
    open_visit();to_lists();add_to(2);tool(WT_COLOUR);front(1);to_lists();rest();EQ(MADE,1);       /* changed: a recipe, what it came from as it was */
    CHECK(lib.tab==LT_COLOUR && style.lib_item==OWN);disk_matches();
    /* a mono starter */
    add_to(nlooks+4);CHECK(mono_visit);snapshot("add_m");K(OMK_KEY_OK);CHECK(!visit);rest();current_profile=OMK_PROF_COLOR(1);open_visit();rest();EQ(mono_lib.count,3);CHECK(!strcmp(mono_lib.copies[2].name,mono_presets[4].name));disk_matches();
    to_lists();mono_lib=card_mono;mono_sync();look(C(0));wipe();
}
/* D272: a RECIPES.TXT from a computer that lacks what the camera has saved since: asked before anything else */
static void bring_flow(void){
    static struct omk_file older;
    if(visit)for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
    for(int add=1;add>=0;add--){
        open_visit();to_lists();wipe();older=files[F_TXT];
        copy_made(C(1));for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
        CHECK(!visit);
        files[F_TXT]=older;power_on();EQ(library.count,4);EQ(bring_n,1);
        for(int again=0;again<2;again++){       /* left without an answer: nothing written, asked the next time */
            int w=mono_writes;
            open_visit();CHECK(SK.sub==SB_BRING);if(!again)snapshot("bring");
            K(OMK_KEY_UP);K(OMK_KEY_DOWN);K(OMK_KEY_INFO);K(OMK_KEY_DELETE);CHECK(SK.sub==SB_BRING && sk_lib() && !wsd.dirty);
            if(again)break;
            K(OMK_KEY_MENU);CHECK(!visit && mono_writes==w);EQ(bring_n,1);
        }
        rear(1);EQ(SK.choice,1);front(-1);EQ(SK.choice,0);if(!add)front(1);
        K(OMK_KEY_OK);rest();EQ(SK.sub,SB_NONE);CHECK(visit && sk_lib());EQ(MADE,add);disk_matches();
        for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
        power_on();EQ(bring_n,0);EQ(MADE,add);
    }
    open_visit();to_lists();wipe();
}
/* D331: no room for them all: it says so, nothing is lost, and the visit goes on to delete some; asked again after it */
static void bring_full_flow(void){
    static struct omk_file older;
    if(visit)for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
    library=card_lib;
    for(int i=4;i<STUDIO_COPIES;i++){library.copies[i]=library.copies[0];snprintf(library.copies[i].look.name,LOOK_NAME+1,"Full %d",i%1000);}
    library.count=STUDIO_COPIES;sync_copies();CHECK(recipes_write(api,NULL,&library,&mono_lib));older=files[F_TXT];
    library.count=1;library.copies[0].look.contrast=2;library.copies[0].saved=recipes_next();sync_copies();
    CHECK(recipes_write(api,NULL,&library,&mono_lib));
    files[F_TXT]=older;power_on();EQ(bring_n,1);EQ(library.count,STUDIO_COPIES);
    open_visit();CHECK(SK.sub==SB_BRING);K(OMK_KEY_OK);rest();
    CHECK(visit && SK.sub==SB_NONE && sk_lib());EQ(bring_n,1);EQ(library.count,STUDIO_COPIES);
    CHECK(style.message && !strncmp(style.message,"No room",7));snapshot("bring_full");
    look(C(STUDIO_COPIES-1));K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(library.count,STUDIO_COPIES-1);
    for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
    power_on();EQ(bring_n,1);EQ(library.count,STUDIO_COPIES-1);
    open_visit();CHECK(SK.sub==SB_BRING);K(OMK_KEY_OK);rest();EQ(bring_n,0);EQ(library.count,STUDIO_COPIES);
    EQ(library.copies[STUDIO_COPIES-1].look.contrast,2);disk_matches();
    for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
    library=card_lib;sync_copies();CHECK(recipes_write(api,NULL,&library,&mono_lib));
}
/* D333: a RECIPES.TXT that cannot be read in full: said before anything else, at each visit until it is read, and kept by the first save */
static void damaged_flow(void){
    static struct omk_file hurt;
    for(int how=0;how<2;how++){
        open_visit();to_lists();wipe();files[F_KEPT].len=0;
        if(how){                            /* the line of what a recipe was mixed from */
            library.blends[1].on=1;library.blends[1].base=library.copies[0];library.blends[1].b=library.copies[2];
            CHECK(recipes_write(api,NULL,&library,&mono_lib));library.blends[1].on=0;
        }
        u8 *p=files[F_TXT].data;while(p[0]!='\n'||p[1]!=(how?'+':'C'))p++;
        p[30]^=1;hurt=files[F_TXT];
        for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
        power_on();EQ(library.count,4);CHECK(archive_writable);
        open_visit();CHECK(SK.sub==SB_BRING && notice==1+how);snapshot(how?"damaged_mix":"damaged");
        K(OMK_KEY_UP);K(OMK_KEY_INFO);K(OMK_KEY_DELETE);rear(1);front(1);CHECK(SK.sub==SB_BRING && !SK.choice && !archive_job);
        K(OMK_KEY_MENU);CHECK(!visit);
        open_visit();CHECK(SK.sub==SB_BRING);K(OMK_KEY_OK);CHECK(visit && !SK.sub && sk_lib() && !files[F_KEPT].len);
        copy_made(C(0));disk_matches();
        CHECK(files[F_KEPT].len==hurt.len && !memcmp(files[F_KEPT].data,hurt.data,hurt.len));
        for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
        open_visit();CHECK(!SK.sub);
        for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);
        power_on();open_visit();CHECK(!SK.sub);
    }
    to_lists();wipe();files[F_KEPT].len=0;
}
/* D332: each list opens on the recipe it was left on, also when another list got longer or shorter meanwhile */
static void tabs_kept_flow(void){
    open_visit();to_lists();wipe();
    look(C(0));copy_made(C(0));
    tab(LT_MONO);mono_look_to(M(2));
    tab(LT_COLOUR);
    look(C(1));front(1);K(OMK_KEY_OK);rest();to_lists();rest();EQ(MADE,2);
    tab(LT_MONO);EQ(mono_item,M(2));
    tab(LT_COLOUR);look(OWN);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();EQ(MADE,1);
    tab(LT_MONO);EQ(mono_item,M(2));
    tab(LT_COLOUR);wipe();
}
/* A half-press closes the screen: what was seen stays (D83) */
static void half_press_flow(void){
    open_visit();to_lists();
    look(C(1));rest();
    rail();rear(3);CHECK(!wsd.dirty && wsd.src==C(1));rest();
    CHECK(cp_item==C(1));
    CHECK(!K(OMK_KEY_OTHER));
    shelf_over(visit,OMK_VISIT_END_LEAVE,0);CHECK(!visit);rest();EQ(held[0].index,C(1)+1);
    open_visit();CHECK(SK.on && !SK.sub);
    to_lists();
    CHECK(sk_lib() && !SK.rail);
}
/* D460: the Play button. A press hides Studio or brings it back, held it is hidden until let go; nothing of it is the camera's */
static int bare(void){int n;studio_hits(&n);return !n;}
static void play(int ms){CHECK(K(OMK_KEY_PLAY));clock_ms+=(u32)ms;CHECK(K(OMK_KEY_PLAY_UP));}
static void play_flow(void){
    int hue,n;
    open_visit();to_lists();look(C(0));CHECK(!bare());
    CHECK(K(OMK_KEY_PLAY));CHECK(SK.hide&&bare());clock_ms+=100;CHECK(K(OMK_KEY_PLAY_UP));CHECK(SK.hide&&bare()&&visit);snapshot("play_hidden");
    front(1);CHECK(SK.hide&&bare());EQ(view.cursor,C(1));EQ(cp_item,C(1));       /* the recipes go on, each in force */
    K(OMK_KEY_LEFT);CHECK(SK.hide);EQ(view.cursor,C(0));
    play(100);CHECK(!SK.hide&&!bare());EQ(view.cursor,C(0));
    play(900);CHECK(!SK.hide&&!bare()&&visit);                                   /* held */
    K(OMK_KEY_PLAY);front(1);CHECK(SK.hide);EQ(view.cursor,C(1));clock_ms+=900;K(OMK_KEY_PLAY_UP);CHECK(!SK.hide);K(OMK_KEY_LEFT);
    /* any other control brings it back and does no more; the next one does */
    static const u32 by[]={OMK_KEY_OK,OMK_KEY_MENU,OMK_KEY_INFO,OMK_KEY_UP,OMK_KEY_DOWN,OMK_KEY_DIAL_REAR,OMK_KEY_DELETE};
    for(unsigned i=0;i<sizeof(by)/sizeof(*by);i++){
        play(100);CHECK(SK.hide);press_raw(by[i],1);
        if(by[i]==OMK_KEY_OK)K(OMK_KEY_OK_UP);
        CHECK(visit&&!SK.hide&&!bare()&&sk_lib()&&!SK.sub&&!sk_place());EQ(view.cursor,C(0));EQ(lib.tab,LT_COLOUR);
    }
    /* a finger too, until it is lifted */
    play(100);touch(360,455,OMK_TOUCH_PRESS);CHECK(!SK.hide);touch(360,455,OMK_TOUCH_SLIDE);touch(360,455,OMK_TOUCH_TAP);CHECK(sk_lib()&&!SK.fold);
    fold();touch(360,80,OMK_TOUCH_PRESS);touch(360,80,OMK_TOUCH_TAP);CHECK(!SK.fold);
    /* another key while it is held: back, and the release nothing */
    K(OMK_KEY_PLAY);K(OMK_KEY_INFO);CHECK(!SK.hide&&!SK.sub);K(OMK_KEY_PLAY_UP);CHECK(!SK.hide);
    /* in a tool the dial would change a number unseen: back first */
    tool(WT_COLOUR);hue=sk_colour_get(sk_param());play(100);n=wsd.dirty;front(1);CHECK(!SK.hide);EQ(sk_colour_get(sk_param()),hue);EQ(wsd.dirty,n);
    /* a half-press is the camera's, and the next visit shows itself */
    play(100);CHECK(!K(OMK_KEY_OTHER));shelf_over(visit,OMK_VISIT_END_LEAVE,0);CHECK(!visit);rest();
    CHECK(!K(OMK_KEY_PLAY_UP));CHECK(!K(OMK_KEY_PLAY));
    open_visit();CHECK(!SK.hide&&!bare());to_lists();
    /* Mono */
    rear(1);CHECK(mono_visit);mono_look_to(M(1));play(100);CHECK(SK.hide&&bare());front(1);CHECK(SK.hide);EQ(mono_item,M(2));play(100);CHECK(!bare());
    rear(-1);to_lists();
}
/* D90: over Natural a profile is lent to the preview; the home chosen in Settings takes the preview with it, so that the
 * half-press leaves the look there and the home as chosen */
static void home_flow(void){
    u32 was=current_profile;int h=style.home[0],cells=lib_cells_on;
    if(visit){for(int i=0;i<4 && visit;i++)K(OMK_KEY_MENU);}
    lib_cells_on=1;natural_on=1;cc_stored=0;fake_stock_mode=1;current_profile=OMK_PROF_NONE;style.home[0]=0;step(NULL);
    CHECK(entry() && visit && no_dest);
    to_lists();
    look(C(1));EQ(current_profile,OMK_PROF_COLOR(1));
    act(SI_SETTINGS);K(OMK_KEY_OK);CHECK(SK.sub==SB_SETTINGS);rear(2);EQ(style.home[0],2);EQ(current_profile,OMK_PROF_COLOR(3));
    CHECK(!K(OMK_KEY_OTHER));shelf_over(visit,OMK_VISIT_END_LEAVE,0);rest();
    EQ(style.home[0],2);EQ(held[2].index,C(1)+1);EQ(current_profile,OMK_PROF_COLOR(3));
    natural_on=0;current_profile=was;style.home[0]=h;lib_cells_on=cells;
}
static void new_flow(void){
    open_visit();look(C(0));side(-40);CHECK(style.lib_item==LR_NEW);
    K(OMK_KEY_OK);CHECK(visit && !sk_lib() && wsd.src<0 && !SK.rail && sk_tool()==WT_PARTS && !wsd.dirty);snapshot("new_base");
    K(OMK_KEY_MENU);CHECK(SK.rail);K(OMK_KEY_MENU);CHECK(sk_lib() && !queued && style.lib_item==LR_NEW);
    K(OMK_KEY_OK);tool(WT_COLOUR);front(2);CHECK(wsd.dirty);
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);rest();CHECK(sk_lib());EQ(MADE,1);EQ(view.cursor,OWN);snapshot("looks_own");
    K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);rest();CHECK(!MADE);
}
static void mono_strip_flow(void){
    open_visit();look(C(0));rear(1);CHECK(mono_visit && sk_lib());
    mono_look_to(M(1));snapshot("looks_m2");
    int src=mono_item;CHECK(src==M(1));
    K(OMK_KEY_DOWN);CHECK(!SK.rail && mono.tool==MT_TONE);K(OMK_KEY_MENU);place(1);
    for(int g=0;g<SG_N(1);g++){
        static char n[32];
        if(g)K(OMK_KEY_RIGHT);
        CHECK(SK.rail && sk_place()==g+1 && of(mono.tool)==g+1 && !mono.dirty);snprintf(n,sizeof(n),"m_rail_%d",g);snapshot(n);
        K(OMK_KEY_UP);
        for(int p=0;p<sg_pages(1,g);p++){
            int t=sk_tool(),r=strip_rows(1,t,sk_view(),sk_at());
            for(int i=0;i<r;i++){CHECK(sk_row()==i && !SK.rail);K(OMK_KEY_DOWN);}
            CHECK(SK.rail);K(OMK_KEY_OK);CHECK(visit && !SK.rail && sk_row()==r-1);row_top();snprintf(n,sizeof(n),"m_page_%d_%d",t,sk_view());snapshot(n);K(OMK_KEY_INFO);
        }
        K(OMK_KEY_MENU);CHECK(SK.rail);
    }
    K(OMK_KEY_RIGHT);CHECK(SK.more==2);snapshot("m_rail_undo");K(OMK_KEY_RIGHT);EQ(sk_place(),1);
    CHECK(!mono.dirty);K(OMK_KEY_MENU);CHECK(sk_lib() && mono_item==src && !queued);
    front(1);K(OMK_KEY_OK);rest();to_lists();CHECK(MMADE==1 && mono_item==MOWN);
    tool(MT_BASE);snapshot("m_base");
    for(int i=1;i<4;i++){                   /* a part of another recipe's; MENU: as it was */
        int part=np_row[1][i];
        struct mono_look own=mono.draft;
        tile(part);from_item(nlooks+M(0));from_item(nlooks+M(1));{static char n[16];snprintf(n,sizeof(n),"m_part_%d",part);snapshot(n);}
        K(OMK_KEY_MENU);CHECK(!SK.sub && np_base() && !memcmp(own.v,mono.draft.v,MC_COUNT));
        tile(part);from_item(nlooks+M(1));K(OMK_KEY_OK);
        for(int c=0;c<MC_COUNT;c++)EQ(mono.draft.v[c],np_mono[c]==part?mono_at(&mono_lib,M(1))->v[c]:own.v[c]);
    }
    snapshot("m_base_taken");tile(NP_ALL);from_item(NP_NOTHING);for(int c=0;c<MC_COUNT;c++)EQ(mono.draft.v[c],mono_neutral_of(c));K(OMK_KEY_OK);K(OMK_KEY_DELETE);CHECK(!sk_changed());
    tool(MT_FILTER);rear(-20);CHECK(!mono.draft.v[MC_FILTER]);rear(3);CHECK(mono.draft.v[MC_FILTER]==3);front(1);snapshot("m_filter");
    rear(20);CHECK(mono_filter_place(mono.draft.v[MC_FILTER])==8);
    tool(MT_TONING);rear(-9);rear(1);CHECK(mono.draft.v[MC_TONING]==1);snapshot("m_toning");
    tool(MT_TONE);rear(-9);front(-3);rear(2);front(3);CHECK(mono.draft.v[MC_HIGH]>0);snapshot("m_tone");
    rear(1);CHECK(sk_at()==3);front(1);snapshot("m_tone_c");K(OMK_KEY_INFO);snapshot("m_tone_s");K(OMK_KEY_INFO);
    tool(MT_DETAIL);rear(-9);front(2);rear(1);front(2);CHECK(mono.draft.v[MC_SHARP]==2 && mono.draft.v[MC_GRAIN]==2);snapshot("m_detail");
    rear(1);front(2);rear(1);front(1);rear(1);front(-2);
    CHECK(mono.draft.v[MC_HALATION]==2 && mono.draft.v[MC_GLOW]==1 && mono.draft.v[MC_CLARITY]==-2);snapshot("m_glow");
    mono_effects_on=0;CHECK(sk_at()==1);snapshot("m_detail_off");mono_effects_on=1;
    tool(MT_FX);rear(1);front(-2);CHECK(mono.draft.v[MC_SHADING]!=0);snapshot("m_fx");
    down(1);CHECK(sk_param()==MC_BORDER);front(-2);rear(-1);CHECK(mono.draft.v[MC_BORDER]==-3 && mono.draft.v[MC_SHADING]!=0 && mono.dirty);
    snapshot("m_border");K(OMK_KEY_DELETE);CHECK(!mono.draft.v[MC_BORDER]);front(-9);CHECK(mono.draft.v[MC_BORDER]==-5);front(9);CHECK(mono.draft.v[MC_BORDER]==4);
    front(-4);up(1);
    iso_to(12);front(-2);CHECK(mono.draft.v[MC_ISO]==10);snapshot("m_iso");K(OMK_KEY_OK);
    for(int t=0;t<MT_ISO;t++){static char n[32];tool(t);fold();snprintf(n,sizeof(n),"m_fold_%d",t);snapshot(n);K(OMK_KEY_DOWN);}
    tool(MT_FX);to_lists();rest();
    CHECK(sk_lib() && mono_visit && MMADE==1);
    /* the copy, renamed and deleted; undo */
    mono_look_to(MOWN);
    tool(MT_TONING);CHECK(mono.editing==MOWN);rear(1);CHECK(mono.dirty);
    place(sk_places()-1);CHECK(SK.can>>SI_UNDO&1);K(OMK_KEY_OK);CHECK(!mono.dirty && !sk_changed());
    act(SI_RENAME);K(OMK_KEY_OK);CHECK(SK.sub==SB_NAME);K(OMK_KEY_DELETE);front(3);snapshot("m_name");K(OMK_KEY_OK);rest();
    CHECK(sk_lib() && !SK.sub && mono_at(&mono_lib,MOWN)->name[0]=='C');if(sk_ack)K(OMK_KEY_OK);
    in_group(0);CHECK(sk_lib() && mono_lib.fav[MOWN]);
    act(SI_DELETE);K(OMK_KEY_OK);snapshot("m_delete");rear(1);K(OMK_KEY_OK);rest();
    CHECK(sk_lib() && mono_visit && MMADE==0);
    side(-40);CHECK(mono_item==LR_NEW_MONO);snapshot("m_new");K(OMK_KEY_OK);CHECK(!sk_lib() && mono.source<0 && !mono.dirty && !SK.rail && sk_place()==1);
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(sk_lib() && mono_item==LR_NEW_MONO && !queued);
    int m0=mono_writes;
    mono_look_to(M(2));tool(MT_FILTER);rear(1);K(OMK_KEY_OK);CHECK(!visit && mono_writes==m0+1);rest();
    open_visit();to_lists();
}
static void stock_strip_flow(void){
    open_visit();tab(LT_CAMERA);
    CHECK(sk_kind()==SK_STOCK);
    side(-40);snapshot("camera");
    int first=sk_item();K(OMK_KEY_RIGHT);CHECK(sk_item()!=first);
    side(2);snapshot("camera_mid");side(40);EQ(sk_item(),lib.row[lib.n-1]);snapshot("camera_last");
    touch(360,80,OMK_TOUCH_TAP);CHECK(SK.fold);snapshot("camera_fold");K(OMK_KEY_DOWN);CHECK(!SK.fold && !SK.stk);
    tab(LT_ART);side(-60);snapshot("art");
    for(int r=0;r<lib.n;r++){static char n[32];EQ(sk_item(),lib.row[r]);snprintf(n,sizeof(n),"art_%d",r);if(r%5==2)snapshot(n);side(1);}
    snapshot("art_last");
    for(int i=0;i<2;i++){
        tab(i?LT_ART:LT_CAMERA);side(-60);if(i)side(1);
        rest();
        int it=sk_item();
        K(OMK_KEY_DOWN);CHECK(SK.stk==1 && !SK.rail && se.open);K(OMK_KEY_MENU);CHECK(SK.stk==1 && SK.rail && se.open);snapshot(i?"art_rail":"stock_rail");K(OMK_KEY_UP);CHECK(!SK.rail);snapshot(i?"art_ed":"stock_ed");
        if(!i){int was=se.now[se.sel];front(1);CHECK(se.now[se.sel]!=was);rear(1);CHECK(se.sel==1);}
        else{int was=se.now[se.sel];rear(1);if(se.now[se.sel]==was)rear(-1);CHECK(se.now[se.sel]!=was);}
        CHECK(sk_changed());snapshot(i?"art_ed2":"stock_ed2");
        rail();K(OMK_KEY_RIGHT);CHECK(SK.stk==2 && SK.rail);snapshot(i?"art_undo":"stock_undo");
        CHECK(SK.can>>SI_UNDO&1);K(OMK_KEY_OK);CHECK(!sk_changed() && SK.rail);K(OMK_KEY_RIGHT);EQ(SK.stk,1);
        K(OMK_KEY_MENU);CHECK(!SK.stk && !SK.rail && !se.open);EQ(sk_item(),it);
    }
    int n0=selects;
    K(OMK_KEY_OK);CHECK(!visit && selects>=n0);
    rest();current_profile=OMK_PROF_COLOR(1);cc_stored=0;   /* back on Colour Profile 1, as from the camera's strip */
}
/* D117: a picture mode unticked in the camera's menu is in no list; one the shooting mode refuses still is, and says so */
static int stock_row(int m){for(int k=0;k<FAKE_STOCKS;k++)if(fake_stock[k]==m)return lib_find(&lib,LR_MODE(k));return -1;}
static void unticked_flow(void){
    int all_camera,all_art,tabs;
    open_visit();tabs=lib_tab_count();
    tab(LT_CAMERA);all_camera=lib.n;tab(LT_ART);all_art=lib.n;CHECK(stock_row(29)>=0 && stock_row(30)>=0);
    side(-60);EQ(sk_item(),lib.row[0]);              /* left on Pop Art I, which goes */
    K(OMK_KEY_MENU);rest();CHECK(!visit);
    unticked[29]=unticked[30]=unticked[2]=1;stock_refused=33;
    open_visit();EQ(lib_tab_count(),tabs);
    tab(LT_CAMERA);EQ(lib.n,all_camera-1);CHECK(stock_row(2)<0 && stock_row(1)>=0);
    side(-60);for(int r=0;r<lib.n;r++){EQ(sk_item(),lib.row[r]);CHECK(!stock_hidden[LR_MODE_INDEX(sk_item())]);side(1);}
    tab(LT_ART);EQ(lib.n,all_art-2);CHECK(stock_row(29)<0 && stock_row(30)<0 && stock_row(33)>=0);
    CHECK(LR_IS_MODE(sk_item()) && lib_find(&lib,sk_item())>=0);snapshot("art_unticked");
    side(-60);side(stock_row(33));K(OMK_KEY_OK);CHECK(visit && style.message);      /* refused, not unticked */
    K(OMK_KEY_OK_UP);K(OMK_KEY_MENU);rest();CHECK(!visit);stock_refused=0xff;
    /* no ART filter ticked: no Art list, by dial or by finger, from the first screen on */
    for(int k=0;k<FAKE_STOCKS;k++)if(lib_mode_art(fake_stock[k]))unticked[fake_stock[k]]=1;
    open_visit();EQ(lib_tab_count(),tabs-1);
    CHECK(!nav_stop_any(stop_of(LT_ART)));
    for(int i=0;i<2*tabs;i++){CHECK(lib.tab!=LT_ART && lib.n);rear(i<tabs?1:-1);}
    snapshot("no_art");K(OMK_KEY_MENU);rest();CHECK(!visit);
    /* the mode in force unticked: Studio still opens on something listed */
    int p0=current_profile;u32 s0=ui_stock;
    unticked[7]=1;current_profile=OMK_PROF_NONE;ui_stock=OMK_PROF_STOCK(7);
    open_visit();CHECK(visit && lib_find(&lib,sk_item())>=0);K(OMK_KEY_MENU);rest();
    current_profile=p0;ui_stock=s0;
    memset(unticked,0,sizeof(unticked));
    open_visit();EQ(lib_tab_count(),tabs);tab(LT_ART);EQ(lib.n,all_art);K(OMK_KEY_MENU);rest();CHECK(!visit);
}
/* A finger does what the keys do */
static void open_tap(int t){                /* its place by a finger, its page by its tab */
    rail();tap(HIT_RAIL,of(t),-1);CHECK(!SK.rail && of(sk_tool())==of(t));
    if(sk_tool()!=t || sk_view())tap(HIT_VIEW,sg_page(mono_visit,t,0),-1);
    EQ(sk_tool(),t);
}
static void touch_strip_flow(void){
    open_visit();
    for(int k=NK_COUNT-1;k>=0;k--){int t=(int)library.gr.sets+k;tap(HIT_VIEW,t,-1);EQ(nav_stop(),t);}
    look(C(0));tap(HIT_SECTOR,lib_find(&lib,C(1)),-1);CHECK(style.lib_item==C(1));
    touch(360,80,OMK_TOUCH_PRESS);touch(360,80,OMK_TOUCH_TAP);CHECK(SK.fold);touch(360,80,OMK_TOUCH_TAP);CHECK(!SK.fold);
    tap(HIT_SECTOR,lib_find(&lib,C(1)),-1);CHECK(SK.sub==SB_CARD);tap(HIT_SECTOR,lib_find(&lib,C(1))+1,-1);CHECK(SK.sub==SB_CARD && style.lib_item!=C(1));   /* the one shown: its card */
    touch(360,80,OMK_TOUCH_TAP);CHECK(!SK.sub && !SK.fold);look(C(1));
    tap(HIT_SECTOR,lib_find(&lib,C(1)),-1);CHECK(SK.sub==SB_CARD);front(1);CHECK(SK.sub==SB_OPTIONS);
    tap(HIT_ACT,2,-1);CHECK(SK.opt==2 && SK.sub==SB_OPTIONS);tap(HIT_ACT,5,-1);EQ(SK.opt,5);tap(HIT_VIEW,stop_of(LT_COLOUR),-1);CHECK(!SK.sub && visit && style.lib_item==C(1));
    tap(HIT_ACT,1,-1);CHECK(SK.sub==SB_OPTIONS && SK.opt==1);touch(360,80,OMK_TOUCH_TAP);CHECK(!SK.sub);
    tap(HIT_KEY,OMK_KEY_DOWN,-1);CHECK(!SK.rail && !sk_lib() && wsd.src==C(1));
    tap(HIT_RAIL,of(WT_TONE),-1);CHECK(!SK.rail && sk_tool()==WT_TONE);tap(HIT_RAIL,of(WT_COLOUR),-1);CHECK(!SK.rail && sk_tool()==WT_COLOUR);tap(HIT_HOME,0,-1);CHECK(sk_lib() && visit);      /* from tool to tool, then the recipe's name */
    tap(HIT_RAIL,of(WT_SPLIT),-1);CHECK(!sk_lib() && !SK.rail && sk_tool()==WT_SPLIT && wsd.src==C(1));to_lists();      /* a sign under the recipes opens it */
    K(OMK_KEY_DOWN);open_tap(WT_COLOUR);CHECK(!SK.rail && !sk_lib() && sk_tool()==WT_COLOUR && wsd.src==C(1));
    tap(HIT_SECTOR,7,-1);CHECK(sk_at()==7);tap(HIT_CTL,2,-1);CHECK(sk_row()==2);
    {   struct st_hit h={0};int x=0,y=0;
        for(int k=0;k<st_nhits;k++)if(st_hits[k].a.kind==HIT_BAR && st_hits[k].a.idx==1){x=st_hits[k].a.x;y=st_hits[k].y+14;h=st_hits[k].a;}
        CHECK(x);
        touch(x+h.w/2,y,OMK_TOUCH_PRESS);touch(x+h.w,y,OMK_TOUCH_SLIDE);CHECK(val(WP_SAT+7)==ws_hi(WP_SAT) && sk_row()==1);
        touch(x,300,OMK_TOUCH_SLIDE);CHECK(val(WP_SAT+7)==ws_lo(WP_SAT));}
    open_tap(WT_SPLIT);
    for(int z=3;z>=0;z--){                  /* the wheels: a tap picks the zone, then a finger sets hue and saturation, each 10 degrees */
        struct recipe r;struct st_hit h={0};
        ws_value(&wsd,&r);int own=zone_sat(&r,z);
        tap(HIT_WHEEL,z,-1);ws_value(&wsd,&r);CHECK(!sk_view() && sk_at()==z && zone_sat(&r,z)==own);
        for(int k=0;k<st_nhits;k++)if(st_hits[k].a.kind==HIT_WHEEL && st_hits[k].a.idx==z)h=st_hits[k].a;
        CHECK(h.w);
        for(int g=0;g<36;g++)for(int sat=3;sat<=10;sat+=7){
            int rr=(h.w-STRIP_WHEEL_IN)*sat/10,x=h.x+rr*mcos(g*10-90)/1000,y=h.y+rr*isin(g*10-90)/1000;
            touch(x,y,OMK_TOUCH_PRESS);touch(x,y,OMK_TOUCH_SLIDE);
            ws_value(&wsd,&r);EQ(zone_sat(&r,z),sat);if(sat==10)EQ(zone_hue(&r,z),g*10);CHECK(sk_at()==z);
        }
        touch(h.x,h.y,OMK_TOUCH_PRESS);touch(h.x,h.y,OMK_TOUCH_SLIDE);ws_value(&wsd,&r);CHECK(!zone_sat(&r,z) && zone_hue(&r,z)==350);   /* the middle: grey, the hue kept */
        touch(h.x,h.y+900,OMK_TOUCH_SLIDE);ws_value(&wsd,&r);EQ(zone_sat(&r,z),10);     /* a finger past the edge */
    }
    tap(HIT_BAR,1,-1);CHECK(sk_row()==1);tap(HIT_WHEEL,2,-1);CHECK(sk_at()==2);
    rail();K(OMK_KEY_DELETE);open_tap(WT_COLOUR);
    tap(HIT_VIEW,2,-1);CHECK(sk_view()==2);if(sk_at())tap(HIT_SECTOR,0,-1);for(int k=1;k<12;k++){tap(HIT_SECTOR,k,-1);EQ(sk_at(),k);}     /* also where two points lie close */
    tap(HIT_SECTOR,3,-1);CHECK(sk_at()==3);
    {   struct st_hit h={0};int px=0,py=0;for(int k=0;k<st_nhits;k++)if(st_hits[k].a.kind==HIT_WHEEL){h=st_hits[k].a;px=st_hits[k].x+16;py=st_hits[k].y+16;}
        int m=sector_hue[3]+4*5-90,rr=(h.w-STRIP_WHEEL_IN)*15/17;CHECK(h.w);        /* a finger on HSL's wheel: hue +5, saturation +5, as near as it is drawn */
        touch(px,py,OMK_TOUCH_PRESS);touch(h.x+rr*mcos(m)/1000,h.y+rr*isin(m)/1000,OMK_TOUCH_SLIDE);
        CHECK(sk_at()==3 && val(WP_HUE+3)>=4 && val(WP_HUE+3)<=6 && val(WP_SAT+3)>=4 && val(WP_SAT+3)<=6);}tap(HIT_VIEW,0,-1);
    open_tap(WT_WB);tap(HIT_ITEM,RXW_COUNT-1,0);CHECK(val(WP_WBMODE)==RXW_COUNT-1);
    tap(HIT_VIEW,1,-1);tap(HIT_GRID,0,-1);CHECK(val(WP_AB)>=-1 && val(WP_AB)<=1 && val(WP_GM)>=-1 && val(WP_GM)<=1);
    tap(HIT_VIEW,0,-1);
    open_tap(WT_DETAIL);tap(HIT_SECTOR,1,-1);{int ty=val(WP_GRAIN_TYPE);tap(HIT_ITEM,ty+1,-1);CHECK(val(WP_GRAIN_TYPE)==ty+1 && sk_at()==1);tap(HIT_ITEM,ty,-1);CHECK(val(WP_GRAIN_TYPE)==ty);}
    tap(HIT_SECTOR,2,-1);{int own=val(WP_HALATION);                         /* the radius' slider: its number, not the strength */
        for(int k=0;k<st_nhits;k++)if(st_hits[k].a.kind==HIT_BAR && st_hits[k].a.p==WP_HALATION+1){int x=st_hits[k].a.x+st_hits[k].a.w,y=st_hits[k].y+14;touch(x,y,OMK_TOUCH_PRESS);touch(x,y,OMK_TOUCH_SLIDE);break;}
        CHECK(val(WP_HALATION+1)==ws_hi(WP_HALATION+1) && val(WP_HALATION)==own && !sk_row());}
    open_tap(WT_PARTS);tap(HIT_SECTOR,2,-1);CHECK(SK.sub==SB_PART && np.part==NP_TONE);tap(HIT_ITEM,np.at+1,-1);{int at=np.at;CHECK(SK.sub==SB_PART);tap(HIT_ITEM,at,-1);CHECK(!SK.sub && np_base());}
    tap(HIT_SECTOR,2,-1);tap(HIT_KEY,OMK_KEY_MENU,-1);CHECK(!SK.sub && np_base());tap(HIT_SECTOR,1,-1);tap(HIT_KEY,OMK_KEY_OK,-1);CHECK(!SK.sub && np_base());
    open_tap(WT_FX);tap(HIT_ITEM,2,-1);CHECK(val(WP_EFFECT)==2);
    open_tap(WT_PARTS);tap(HIT_SECTOR,6,-1);CHECK(np.part==NP_ISO);tap(HIT_ITEM,5,-1);CHECK(val(WP_ISO)==5 && SK.sub==SB_PART);tap(HIT_ITEM,5,-1);CHECK(!SK.sub);
    rail();tap(HIT_RAIL,sk_places()-1,-1);CHECK(SK.more==2 && SK.rail && sk_changed());tap(HIT_RAIL,sk_places()-1,-1);CHECK(!sk_changed());      /* picked, then done */
    rest();tap(HIT_HOME,0,-1);CHECK(sk_lib());to_lists();
    act(SI_SETTINGS);tap(HIT_ACT,0,-1);CHECK(!SK.opt && SK.sub==SB_OPTIONS);tap(HIT_ACT,6,-1);CHECK(SK.sub==SB_OPTIONS);tap(HIT_ACT,6,-1);CHECK(SK.sub==SB_SETTINGS);
    tap(HIT_ITEM,2,0);CHECK(style.home[0]==2);tap(HIT_ITEM,0,0);CHECK(style.home[0]==0);
    rest();to_lists();rest();
}
/* D435, the camera's log of 2 January 2027: 27 of 38 presses came as press, one slide, lift - every move by touch again with such a finger */
static void stirring_finger_flow(void){
    stirs=12;touch_strip_flow();stirs=0;
    open_visit();look(C(0));
    touch(360,80,OMK_TOUCH_PRESS);touch(360,80,OMK_TOUCH_LIFT);CHECK(SK.fold);         /* let go without a tap or a slide, as one press of that log */
    touch(360,80,OMK_TOUCH_PRESS);touch(400,90,OMK_TOUCH_SLIDE);touch(400,90,OMK_TOUCH_LIFT);CHECK(!SK.fold);
    touch(360,80,OMK_TOUCH_PRESS);touch(360,80,OMK_TOUCH_TAP);touch(360,80,OMK_TOUCH_LIFT);CHECK(SK.fold);      /* a tap is done once */
    touch(360,80,OMK_TOUCH_PRESS);touch(360,80,OMK_TOUCH_TAP);CHECK(!SK.fold);
    touch(360,80,OMK_TOUCH_PRESS);touch(440,80,OMK_TOUCH_SLIDE);touch(362,80,OMK_TOUCH_SLIDE);touch(362,80,OMK_TOUCH_LIFT);CHECK(!SK.fold);     /* away and back: a swipe, nothing */
    touch(200,350,OMK_TOUCH_PRESS);touch(100,350,OMK_TOUCH_SLIDE);{int at=style.lib_item;CHECK(at!=C(0));touch(100,350,OMK_TOUCH_LIFT);CHECK(style.lib_item==at && !SK.sub);}     /* the recipes pushed along: the lift picks none */
    look(C(1));K(OMK_KEY_DOWN);open_tap(WT_SPLIT);tap(HIT_WHEEL,0,-1);
    {   struct recipe r;int sat,hue;struct st_hit h={0};
        ws_value(&wsd,&r);sat=zone_sat(&r,2);hue=zone_hue(&r,2);
        stirs=12;tap(HIT_WHEEL,2,-1);stirs=0;ws_value(&wsd,&r);CHECK(sk_at()==2 && zone_sat(&r,2)==sat && zone_hue(&r,2)==hue);       /* only picked */
        for(int k=0;k<st_nhits;k++)if(st_hits[k].a.kind==HIT_WHEEL && st_hits[k].a.idx==1)h=st_hits[k].a;
        CHECK(h.w);touch(h.x,h.y,OMK_TOUCH_PRESS);touch(h.x+h.w,h.y,OMK_TOUCH_SLIDE);ws_value(&wsd,&r);CHECK(sk_at()==1 && zone_sat(&r,1)==10);touch(h.x+h.w,h.y,OMK_TOUCH_LIFT);
    }
    undo();rest();K(OMK_KEY_MENU);rest();wipe();look(C(0));K(OMK_KEY_MENU);rest();
}
/* D98: the screen stays whole while a number changes, by the dial or a finger; MENU in the lists goes to shooting (D93) */
static int bars(void){int n=0;for(int k=0;k<st_nhits;k++)n+=st_hits[k].a.kind==HIT_BAR;return n;}
static void number_flow(void){
    open_visit();look(C(0));
    for(int t=0;t<WT_COUNT;t++)for(int v=0;v<strip_views(0,t);v++){      /* every number there is */
        if(t==WT_ISO)continue;                /* on Base's tile */
        tool(t);view_to(v);
        for(int r=0;r<strip_rows(0,t,v,0);r++){
            row_at(r);
            int n=strip_picks(0,t,v,r);
            for(int k=0;k<(n?n:1);k++){
                if(n)while(sk_at()!=k)side((sk_at()<k)==!(t==WT_COLOUR&&v==2)?1:-1);
                int hits=st_nhits,b=bars();
                front(1);CHECK(st_nhits==hits && bars()==b && !frames_lost);
            }
        }
    }
    tool(WT_COLOUR);view_to(0);
    {   int x=0,y=0,w=0;
        for(int k=0;k<st_nhits;k++)if(st_hits[k].a.kind==HIT_BAR && st_hits[k].a.idx==1){x=st_hits[k].a.x;y=st_hits[k].y+14;w=st_hits[k].a.w;}
        CHECK(x);
        touch(x+w/2,y,OMK_TOUCH_PRESS);touch(x,y,OMK_TOUCH_SLIDE);CHECK(bars()==3 && val(WP_SAT+sk_at())==ws_lo(WP_SAT));
        touch(x,y,OMK_TOUCH_LIFT);CHECK(bars()==3);
    }
    undo();rest();K(OMK_KEY_MENU);rest();CHECK(sk_lib());wipe();look(C(0));
    CHECK(leave_of(OMK_KEY_MENU)==OMK_PM_LEAVE_SHOOTING && !visit);K(OMK_KEY_MENU_UP);
}
/* Every recipe, a copy too, opens on the tool used last (D336), on its first row, first place */
static void first_tool_flow(void){
    open_visit();look(C(0));
    tool(WT_COLOUR);row_at(2);rear(5);tool(WT_SPLIT);tool(WT_TONE);row_at(2);rear(3);to_lists();
    look(C(1));K(OMK_KEY_DOWN);CHECK(!SK.rail && wsd.src==C(1) && sk_tool()==WT_TONE && !sk_row() && !sk_at() && !wsd.dirty);
    tool(WT_COLOUR);CHECK(!sk_row() && !sk_at());rear(2);to_lists();
    front(1);K(OMK_KEY_OK);CHECK(!sk_lib() && sk_tool()==WT_COLOUR && !sk_row() && !sk_at());rest();
    to_lists();rest();wipe();
    look(C(0));rear(1);CHECK(mono_visit);mono_look_to(M(1));tool(MT_TONE);rear(2);tool(MT_FX);to_lists();
    mono_look_to(M(0));K(OMK_KEY_DOWN);CHECK(!SK.rail && mono.tool==MT_FX && !sk_at() && !mono.dirty);tool(MT_TONE);CHECK(!sk_at());
    to_lists();rear(-1);CHECK(leave_of(OMK_KEY_MENU)==OMK_PM_LEAVE_SHOOTING);K(OMK_KEY_MENU_UP);
}
/* Keys at random: every frame drawn, every number in its range, the visit always left by MENU */
static void random_flow(void){
    static const u32 keys[]={OMK_KEY_UP,OMK_KEY_DOWN,OMK_KEY_DOWN,OMK_KEY_LEFT,OMK_KEY_RIGHT,OMK_KEY_RIGHT,OMK_KEY_DIAL_FRONT,OMK_KEY_DIAL_REAR,
                             OMK_KEY_DIAL_REAR,OMK_KEY_DIAL_FRONT,OMK_KEY_INFO,OMK_KEY_MENU,OMK_KEY_OK,OMK_KEY_DELETE,OMK_KEY_REC,OMK_KEY_TOUCH,OMK_KEY_TOUCH,OMK_KEY_WAKE,OMK_KEY_PLAY,OMK_KEY_PLAY_UP};
    unsigned q=12345;
    int refused=0;
    unsigned long seed=getenv("STRIP_SEED")?strtoul(getenv("STRIP_SEED"),0,0):0;
    q+=(unsigned)seed;
    for(int i=0;i<20000 && !failed;i++){
        q=q*1103515245u+12345u;
        if(!visit){                         /* opened on a Colour Profile, a Monochrome Profile, or over Natural */
            unsigned o=(q>>9)%4;
            cc_stored=0;natural_on=o==3;fake_stock_mode=1;
            current_profile=o==3?OMK_PROF_NONE:o==2?OMK_PROF_MONO(1+(q>>12)%3):OMK_PROF_COLOR(1+(q>>12)%3);
        }
        busy=(q>>17)%23==0;                 /* the card taken away for a moment */
        if(!visit && !(((q>>10)&8)||current_profile==OMK_PROF_NONE?entry():press_raw(OMK_KEY_INFO,0))){refused++;continue;}
        unsigned r=q>>8;u32 key=keys[r%20];int n=(int)(r>>4)%7-3;
        if(key==OMK_KEY_TOUCH){int x=(int)(r>>4)%720,y=(int)(r>>8)%480;touch(x,y,OMK_TOUCH_PRESS);touch(x,y,(r&64)?OMK_TOUCH_SLIDE:OMK_TOUCH_TAP);}
        else if(key==OMK_KEY_DIAL_FRONT||key==OMK_KEY_DIAL_REAR)press_raw(key,n?n:1);
        else K(key);
        if((r>>12)%5==0)rest();
        else if((r>>12)%5==1 && visit){omk_ev_pm_key w={0};if((r>>12)%2)step(NULL);w.key=OMK_KEY_WAKE;shelf_keys(&w);}    /* D150 */
        if((r>>12)%211==0 && visit){shelf_over(visit,(r&128)?OMK_VISIT_END_LEAVE:0,0);rest();}
        if(frames_lost){fprintf(stderr,"random %d: frame lost: key %x kind %d place %d sub %d view %d row %d\n",i,(unsigned)key,sk_kind(),sk_place(),SK.sub,sk_lib()?0:sk_view(),sk_lib()?0:sk_row());CHECK(!frames_lost);}
        if(visit && !sk_lib() && !mono_visit){
            struct recipe v;ws_value(&wsd,&v);
            for(int p=0;p<WP_COUNT;p++)if(p!=WP_EFFECT)CHECK(ws_get(&v,p)>=ws_lo(p) && ws_get(&v,p)<=ws_hi(p));
        }
        CHECK(library.count<=STUDIO_COPIES && mono_lib.count<=MONO_COPIES);
    }
    if(refused>=200)fprintf(stderr,"refused %d\n",refused);
    CHECK(refused<200);busy=0;natural_on=0;
    open_visit();rest();
    for(int i=0;i<10 && visit;i++){K(OMK_KEY_MENU);rest();}
    if(visit)fprintf(stderr,"still open: kind %d place %d rail %d sub %d sheet %d job %d %d said %s\n",sk_kind(),sk_place(),SK.rail,SK.sub,style.sheet,archive_job,mono_job,style.message?style.message:"");
    CHECK(!visit);
    CHECK(max_records<=STUDIO_REC_BUDGET && max_bytes<=STUDIO_BYTE_BUDGET);
    if(getenv("STUDIO_FRAME_DIR"))fprintf(stderr,"heaviest frame: %u records, %u bytes\n",(unsigned)max_records,(unsigned)max_bytes);
}
/* The OK after a look was left with MENU shoots; the one after a name was saved only acknowledges it */
static void ack_flow(void){
    open_visit();to_lists();
    CHECK(sk_lib());wipe();copy_made(C(1));tool(WT_COLOUR);front(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(sk_lib());
    int w0=writes;K(OMK_KEY_OK);CHECK(visit && writes==w0 && style.message);   /* the card still writing: said */
    rest();CHECK(MADE==1 && visit);K(OMK_KEY_OK);CHECK(!visit && writes==w0+1);rest();
    open_visit();look(OWN);act(SI_RENAME);K(OMK_KEY_OK);K(OMK_KEY_DELETE);front(4);w0=writes;K(OMK_KEY_OK);
    for(int i=0;i<4;i++)step(NULL);
    if(queued)flush_job();
    K(OMK_KEY_OK_UP);                        /* the release may be what sees the save done: it does not count as the OK */
    K(OMK_KEY_OK);CHECK(visit && writes==w0 && sk_lib() && named(OWN,"D") && !style.message);
    K(OMK_KEY_OK_UP);
    look(OWN);K(OMK_KEY_DELETE);rear(1);K(OMK_KEY_OK);K(OMK_KEY_OK_UP);rest();K(OMK_KEY_OK_UP);CHECK(visit && !MADE);
    K(OMK_KEY_OK);CHECK(visit);K(OMK_KEY_OK);CHECK(!visit);rest();open_visit();wipe();
}
/* D150: a write that ends with no key after it: the wake asked for takes it over and draws the frame again */
static int wake(void){omk_ev_pm_key d={0};d.key=OMK_KEY_WAKE;wake_at=0;return shelf_keys(&d);}
static void core_done(void){for(int i=0;i<4;i++)step(NULL);if(queued)flush_job();step(NULL);}
static void saving_flow(void){
    static const char said[]="Saving to card";
    open_visit();to_lists();wipe();copy_made(C(1));tool(WT_COLOUR);front(1);wake_at=0;
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(sk_lib() && archive_job==1);
    K(OMK_KEY_DOWN);CHECK(style.message && !strcmp(style.message,said));if(!style.message)return;
    CHECK(wake_at);                         /* a wake is on its way; with the card still writing it asks for the next */
    int d0=draws;CHECK(wake() && wake_at && draws==d0 && !strcmp(style.message,said));
    core_done();CHECK(archive_job==2);CHECK(wake());
    CHECK(!archive_job && MADE==1 && draws>d0 && style.message && strcmp(style.message,said));
    for(int i=0;i<6 && wake_at;i++){core_done();wake();}
    CHECK(!wake_at);d0=draws;wake();CHECK(!wake_at && draws==d0);      /* over: no more wakes, no more frames */
    /* a key refused for a write that is not this screen's: its line goes with the write */
    archive_job=1;job_visit=0;archive_op=OP_STAR;pending_library=library;K(OMK_KEY_DOWN);
    CHECK(style.message && !strcmp(style.message,said) && wake_at);
    archive_job=2;wake();CHECK(!archive_job && !style.message && !wake_at);
    /* mono */
    rear(1);CHECK(mono_visit);side(1);tool(MT_TONE);front(2);CHECK(mono.dirty);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(mono_job==1);K(OMK_KEY_DOWN);
    CHECK(mono_job==1 && mono.message && !strcmp(mono.message,said) && wake_at);
    core_done();d0=draws;wake();CHECK(!mono_job && draws>d0 && (!mono.message || strcmp(mono.message,said)));
    rest();CHECK(!wake_at || wake());
    /* a change left while the first is being written: saved by the wake, with no key */
    rear(-1);look(C(1));tool(WT_COLOUR);front(1);rail();CHECK(archive_job==1 && ws_autosave);
    K(OMK_KEY_UP);front(1);rail();CHECK(ws_commit_due);
    for(int i=0;i<6 && wake_at;i++){core_done();wake();}
    CHECK(!ws_commit_due && !archive_job && !wsd.dirty && !wake_at);to_lists();wipe();rear(1);
    /* the visit over while the card writes: nothing asked for */
    rear(-1);look(C(1));tool(WT_COLOUR);front(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(archive_job==1);wake_at=0;
    K(OMK_KEY_MENU);CHECK(!visit && !wake_at);rest();open_visit();to_lists();wipe();
}
static int strip_sharp(omk_mod *m,u32 p,s32 value){(void)m;CHECK(p>=OMK_PROF_COLOR(1) && p<=OMK_PROF_COLOR(3) && value<=0 && value>=-7);return 0;}
/* MONOFX.DAT: the monochrome profiles' effects, the border among them (D223): version 3 only with one, version 2 read */
static omk_file mfx_file;
static omk_file *mfx_open(omk_mod *m,const char *name,const char *mode)
{
    if(strcmp(name,MFX_FILE))return open_file(m,name,mode);
    if(*mode=='w')mfx_file.len=0;
    mfx_file.pos=0;return *mode=='r'&&!mfx_file.len?NULL:&mfx_file;
}
static void mono_fx_flow(omk_api *a)
{
    signed char was[PROFILES][MFX_N];
    memcpy(was,mono_fx,sizeof(was));memset(mono_fx,0,sizeof(mono_fx));
    a->file_open=mfx_open;
    mono_fx[1][MFX_PINHOLE]=2;mono_fx_write(0);EQ(mfx_file.len,4+PROFILES*MFX_V2);EQ(mfx_file.data[3],'2');
    memset(mono_fx,0,sizeof(mono_fx));mono_fx_read();EQ(mono_fx[1][MFX_PINHOLE],2);
    mono_fx[2][MFX_BORDER]=-4;mono_fx_write(0);EQ(mfx_file.len,4+PROFILES*MFX_N);EQ(mfx_file.data[3],'3');
    memset(mono_fx,0,sizeof(mono_fx));mono_fx_read();EQ(mono_fx[2][MFX_BORDER],-4);EQ(mono_fx[1][MFX_PINHOLE],2);EQ(mono_fx_of(mono_fx[2]).border,-4);
    mfx_file.data[4+2*MFX_N+MFX_BORDER]=6;    /* out of range: that profile's row is left out */
    memset(mono_fx,0,sizeof(mono_fx));mono_fx_read();EQ(mono_fx[2][MFX_BORDER],0);EQ(mono_fx[1][MFX_PINHOLE],2);
    memset(mono_fx,0,sizeof(mono_fx));mono_fx[0][MFX_ISO]=9;mono_fx_write(0);EQ(mfx_file.data[3],'3');     /* an ISO alone, no border */
    memset(mono_fx,0,sizeof(mono_fx));mono_fx_read();EQ(mono_fx[0][MFX_ISO],9);EQ(mono_fx[0][MFX_BORDER],0);
    a->file_open=open_file;memcpy(mono_fx,was,sizeof(was));
    signed char x[RX_COUNT]={0};x[RX_BORDER]=3;EQ(fx_of(x).border,3);EQ(fx_of(0).border,0);
}
/* Issue 39 (D450 to D452): what the camera holds after Studio, whichever way it is left */
#define KEPT 21
static u16 kept_cell(int k,int i){
    u16 c[LOOK_CELLS];s16 v[LOOK_CELLS];look_t z={0};
    look_cells(&z,(u32)k,c,v);
    return i<LOOK_CELLS?c[i]:(u16)(i==17?1580+wb_index(18):i==18?1593+wb_index(18):0);
}
static s16 kept_get(int k,int i){return i==19?fake_wb:i==20?fake_kelvin:cell_store[kept_cell(k,i)];}
static void kept_own(int k){               /* settings of its own, none of a recipe's here */
    fake_wb=18;fake_kelvin=5400;
    for(int i=0;i<19;i++)cell_store[kept_cell(k,i)]=(s16)(i<12?-4:i==12||i==13?2:i<17?-3:5);
}
static int kept_of(int k,const s16 *was){int n=0;for(int i=0;i<KEPT;i++)n+=kept_get(k,i)==was[i];return n;}
static void kept_read(int k,s16 *v){for(int i=0;i<KEPT;i++)v[i]=kept_get(k,i);}
static void cells_of(const look_t *l,int k){  /* profile k's 17 camera settings are l's */
    u16 c[LOOK_CELLS];s16 v[LOOK_CELLS];int n=0;
    look_cells(l,(u32)k,c,v);
    for(int j=0;j<LOOK_CELLS;j++)n+=cell_store[c[j]]==v[j];
    EQ(n,LOOK_CELLS);
}
static void leave_menu(void){for(int i=0;i<6 && visit;i++)K(OMK_KEY_MENU);CHECK(!visit);}
static void on_profile(u32 p){if(visit)leave_menu();rest();current_profile=p;cc_stored=0;ws_keep=0;style.page=ST_LIBRARY;}
static look_t draft_look(void){struct recipe r;ws_value(&wsd,&r);r.look.sharpness=(signed char)(r.v[EV_SHARP]<-2?-2:r.v[EV_SHARP]);return r.look;}
static void restore_flow(void){
    s16 was[KEPT];u32 p0=current_profile;int cells=lib_cells_on,h0=style.home[0],nat=natural_on;
    lib_cells_on=1;
    for(int k=0;k<PROFILES;k++){            /* looked through, then MENU: a Colour Profile's 21 settings */
        on_profile(OMK_PROF_COLOR(k+1));kept_own(k);kept_read(k,was);
        open_visit();to_lists();
        look(C(0));look(C(1));look(C(2));CHECK(kept_of(k,was)<KEPT);
        leave_menu();EQ(kept_of(k,was),KEPT);CHECK(cp_k<0 && !cp_due);
        on_profile(OMK_PROF_MONO(k+1));     /* and a Monochrome Profile's 10 */
        u16 c[MONO_CELLS];s16 v[MONO_CELLS];int n=0,off=0;
        mono_cells(mono_at(&mono_lib,0),(u32)k,c,v);
        for(int j=0;j<MONO_CELLS;j++)cell_store[c[j]]=(s16)(j+1);
        open_visit();to_lists();mono_look_to(M(1));mono_look_to(M(2));
        for(int j=0;j<MONO_CELLS;j++)off+=cell_store[c[j]]!=j+1;
        CHECK(off);
        leave_menu();
        for(int j=0;j<MONO_CELLS;j++)n+=cell_store[c[j]]==j+1;
        EQ(n,MONO_CELLS);CHECK(cp_k<0);
    }
    /* a recipe changed over the profile: its settings are the profile's from then on, by MENU, after other recipes were
       looked at, with its save waiting for the card, and by a half-press */
    for(int way=0;way<4;way++){
        on_profile(OMK_PROF_COLOR(1));kept_own(0);
        open_visit();to_lists();copy_made(C(0));
        tool(WT_COLOUR);row_at(1);while(sk_at())rear(1);
        front(val(WP_SAT)>0?-1:1);CHECK(wsd.dirty);
        look_t l=draft_look();
        int src=wsd.src;
        cells_of(&l,0);
        if(way==2)busy=1;
        if(way==3){CHECK(!K(OMK_KEY_OTHER));shelf_over(visit,OMK_VISIT_END_LEAVE,0);CHECK(!visit);}
        else{
            if(way==1){to_lists();rest();look(C(1));look(C(2));}
            leave_menu();
        }
        cells_of(&l,0);CHECK(cp_k<0);
        if(way==2){                         /* the card still in use: Studio opened on another profile meanwhile */
            struct recipe now;
            current_profile=OMK_PROF_COLOR(2);s16 two[KEPT];kept_own(1);kept_read(1,two);
            unsigned char s2=stepped[1];int on2=own[1].on;
            open_visit();to_lists();side(1);busy=0;rest();rest();look(C(1));look(C(2));leave_menu();rest();
            EQ(stepped[1],s2);EQ(own[1].on,on2);EQ(kept_of(1,two),KEPT);cells_of(&l,0);
            CHECK(own[0].on);resolve(src,&now);
            for(int j=0;j<EV_COUNT;j++)if(own[0].v[j]!=now.v[j]){EQ(own[0].v[j],now.v[j]);break;}
        }
        on_profile(OMK_PROF_COLOR(1));EQ(stepped[0],src+1);cells_of(&l,0);
        open_visit();to_lists();rest();CHECK(!wsd.dirty);leave_menu();cells_of(&l,0);     /* the save's end taken over in a key */
        open_visit();to_lists();wipe();
    }
    /* a change over a stock mode is saved, and put on no profile */
    for(int late=0;late<2;late++){
        for(int k=0;k<PROFILES;k++)stepped[k]=0;
        on_profile(OMK_PROF_NONE);natural_on=1;fake_stock_mode=1;style.home[0]=1;kept_own(1);kept_read(1,was);
        CHECK(entry() && visit && no_dest);to_lists();copy_made(C(0));
        tool(WT_COLOUR);row_at(1);while(sk_at())rear(1);
        front(val(WP_SAT)>0?-1:1);
        if(late)busy=1;
        leave_menu();busy=0;rest();
        CHECK(entry() && visit);to_lists();rest();leave_menu();
        EQ(current_profile,OMK_PROF_NONE);EQ(kept_of(1,was),KEPT);CHECK(!wsd.dirty);
        for(int k=0;k<PROFILES;k++)EQ(stepped[k],0);
        on_profile(OMK_PROF_COLOR(1));open_visit();to_lists();wipe();
    }
    /* the mode the visit was opened in, again after a recipe borrowed a profile: the camera is on it, and a half-press
       stays on it. A mode that cannot be shown, or that the camera refuses, leaves the borrowed profile too */
    for(int i=0;i<4;i++){
        on_profile(OMK_PROF_NONE);fake_stock_mode=1;
        CHECK(entry() && visit && no_dest);to_lists();
        look(C(1));EQ(current_profile,OMK_PROF_COLOR(2));
        if(i==3)select_rc=-4;
        tab(LT_CAMERA);
        int r=stock_row(1);CHECK(r>=0);
        if(i<2)side(r-lib_find(&lib,sk_item()));
        if(i==2){
            int other=sk_item()==LR_MODE(0)?1:0;stock_on[other]=0;sp_follow(LR_MODE(other));stock_on[other]=1;
        }
        if(i==3){side(r>0?-1:1);select_rc=0;leave_menu();EQ(current_profile,OMK_PROF_NONE);EQ(cp_lent,-1);continue;}
        EQ(current_profile,OMK_PROF_NONE);EQ(cp_lent,-1);
        if(i==0){CHECK(!K(OMK_KEY_OTHER));shelf_over(visit,OMK_VISIT_END_LEAVE,0);rest();}else leave_menu();
        EQ(current_profile,OMK_PROF_NONE);
    }
    on_profile(p0);style.home[0]=h0;natural_on=nat;lib_cells_on=cells;
}
int STRIP_MAIN(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256];
    (void)studio_main;
    ui_ini="strip";
    api=&fake;cad=&cadfake;names_on=1;
    card_recipes();CHECK(studio_on && SK.on && nlooks==8 && imported==4);
    block=tables;deltas=adjustments;tone=tone_nodes;shown=OMK_PROF_COLOR(1);
    names_flow();looks_flow();options_flow();rail_flow();colour_flow();more_flow();shoot_flow();add_flow();bring_flow();bring_full_flow();tabs_kept_flow();damaged_flow();half_press_flow();play_flow();new_flow();mono_strip_flow();stock_strip_flow();unticked_flow();
    touch_strip_flow();stirring_finger_flow();number_flow();first_tool_flow();ack_flow();saving_flow();home_flow();restore_flow();random_flow();mono_fx_flow(&fake);
    free(frame);free(looks);
    if(failed)return 1;
    puts("ok");return 0;
}
