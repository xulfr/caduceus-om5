/* The strip's keys (D81): part of cadcolor.c, included before shelf_keys. One set for every screen:
 *   rear dial, Left / Right   pick along the line (white)
 *   front dial                the number (the accent); a screen that has none: along the line too
 *   Up / Down                 what is over or under: a tool's rows, and past them the recipes or the tools' row
 *   INFO                      the next view; gives the camera the draft's WB (FW-4)
 *   OK                        shoots, from a recipe or a tool's page; everywhere else it does what it says
 *   MENU                      one section back: a screen, the tool, the tools, the recipes, shooting (D93)
 *   trash                     the selection as the look has it; on the tools' row the tool; in the lists deletes
 * The sections as they stand on the screen (D336): the lists and a recipe's actions on one line, the recipes or a tool's page,
 * the tools' row. Each of the lists' three lines has its own control (D337): the rear dial the lists, the front dial the actions,
 * Left / Right the recipes, always. INFO is the recipe card. Down from a recipe is in the tool used last. On the
 * tools' row either dial and Left / Right go one along, the page over it goes with them, the ends join; Up or OK goes in
 * The engine is the one the panels use: wsd and ws_* for a colour look, mono and mono_key for a mono one, se for a stock
 * mode's settings, the same saves. The strip keeps where it is (style.strip) and nothing of the recipe's */
#define SK (style.strip)
static void rs_style(void),rs_end(void),rs_update(void);       /* rawedit.h */
static int rs_use(void);
static struct ws_draft sk_first;            /* the look as it was opened: Undo changes */
static struct mono_ui sk_mfirst;
static s16 sk_own[SE_MAX];                  /* the same for a stock mode's settings, kept while its strip is up */
static u32 sk_own_mode=~0u,sk_own_visit;
static int notice;                          /* D333: SB_BRING says first that RECIPES.TXT could not be read in full (recipes_damaged) */
static int sk_ack;                          /* a save was asked for by its own screen (a name, Delete): the OK after it only
                                               acknowledges it. Left with MENU, the next OK shoots (D81) */
static int sk_clamp(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static int sk_lib(void){return mono_visit?mono.page!=MP_EDITOR:style.page!=ST_WORKSPACE;}
static int sk_item(void){return mono_visit?(mono_item>=0?nlooks+mono_item:mono_item):style.lib_item;}
static int sk_kind(void){return sk_lib()&&LR_IS_MODE(sk_item())?SK_STOCK:mono_visit?SK_MONO:SK_COLOUR;}
/* 0 the lists, then the row: the tools, Copy a tool in, Undo changes; a mode: its settings, Undo changes */
static void nav_style(void);
static int sk_places(void){return sk_kind()==SK_STOCK?3:mono_visit?SG_N(1)+3:SG_N(0)+2;}     /* colour has no Copy in: Parts does that (D434) */
static int sk_place(void)
{
    if(sk_kind()==SK_STOCK)return SK.stk;
    if(sk_lib())return 0;
    return SK.more?sk_places()-3+SK.more:1+sg_of(mono_visit,mono_visit?mono.tool:style.ws_tool);
}
static void sk_say(const char *m){if(mono_visit)mono.message=m;else style.message=m;}
static int sk_more(void){return SK.more||(sk_kind()==SK_STOCK&&SK.stk==2);}
static int sk_mono_same(const struct mono_look *a,const struct mono_look *b)
{
    for(int c=0;c<MC_COUNT;c++)if(a->v[c]!=b->v[c])return 0;
    return 1;
}
static int sk_changed(void)                 /* since the look, or the mode's settings, were opened */
{
    static struct recipe a,b;               /* static: the UI task's stack is small */
    if(sk_kind()==SK_STOCK){for(int i=0;se.open&&i<se.n;i++)if(se.now[i]!=se.own[i])return 1;return 0;}
    if(sk_lib())return 0;
    if(mono_visit)return !sk_mono_same(&mono.draft,&sk_mfirst.draft);
    ws_value(&wsd,&a);ws_value(&sk_first,&b);
    for(int i=0;i<EV_COUNT;i++)if(a.v[i]!=b.v[i])return 1;
    for(int i=0;i<RX_COUNT;i++)if(a.x[i]!=b.x[i])return 1;
    const u8 *p=(const u8 *)&a.look,*q=(const u8 *)&b.look;
    for(u32 i=0;i<sizeof(a.look);i++)if(i>=sizeof(a.look.name)&&p[i]!=q[i])return 1;
    return wsd.blend!=sk_first.blend||wsd.base_src!=sk_first.base_src;
}
static void sk_add_over(void){if(sk_lib()&&lib.tab!=LT_ADD)SK.adding=0;}    /* what was added is shown among the recipes */
/* Before a frame: what the drawing cannot see for itself */
static void strip_prepare(void)
{
    if(!SK.on)return;
    int kind=sk_kind(),lib=sk_lib();
    SK.raw=rs_on;
    SK.bring=notice?-notice:bring_n;SK.kept=recipes_kept_name();
    if(SK.sub==SB_BRING&&!notice&&(!bring_n||bring_full))SK.sub=SB_NONE;     /* answered, and on the card; or no room: to delete some, asked again the next time */
    if(lib&&SK.sub!=SB_BRING&&kind!=SK_STOCK){
        SK.more=0;SK.stk=0;
        if(SK.sub==SB_COPY||(sk_item()<0&&SK.sub!=SB_OPTIONS&&SK.sub!=SB_SETTINGS))SK.sub=SB_NONE;
    }else if(lib&&SK.sub==SB_CARD)SK.sub=SB_NONE;
    if(!lib&&!mono_visit&&wsd.src>=0&&wsd.src<nlooks)view.cursor=style.lib_item=wsd.src;
    SK.kind=kind;
    unsigned can=1u<<SI_SETTINGS|(unsigned)(photo!=0)<<SI_PHOTO;
    if(rs_on)rs_style();else ph_style();
    if(kind==SK_STOCK)can|=(unsigned)sk_changed()<<SI_UNDO|(unsigned)archive_writable<<SI_FAV;
    else if(mono_visit){
        int own=mono.cursor>=MONO_PRESETS&&(lib||mono.source>=0),is=lib?mono_item>=0:mono.source>=0;
        can|=1u<<SI_RECIPE|(unsigned)(archive_writable&&own)<<SI_FAV|(unsigned)(archive_writable&&is)<<SI_NEW;
        can|=(unsigned)(own&&archive_writable)<<SI_RENAME|(unsigned)(own&&archive_writable)<<SI_DELETE;
        if(!lib)can|=1u<<SI_COPY|(unsigned)sk_changed()<<SI_UNDO;
    }else{
        int at=lib?style.lib_item:wsd.src,own=(at>=imported&&at<nlooks)||(film_at(at)>=0&&colour_film[at]==LF_FILM);
        can|=1u<<SI_RECIPE|(unsigned)(archive_writable&&own)<<SI_FAV|(unsigned)(archive_writable&&at>=0)<<SI_NEW;
        int st=own?nav_state(at):0;         /* a film keeps its name; in Delete's place it has Remove, edited Restore */
        can|=(unsigned)(own&&archive_writable&&(!st||st&4))<<SI_RENAME|(unsigned)(own&&archive_writable)<<SI_DELETE;
        if(!lib)can|=(unsigned)(nlooks>0)<<SI_COPY|(unsigned)sk_changed()<<SI_UNDO;
    }
    sk_add_over();
    if(lib&&kind!=SK_STOCK){
        if(sk_item()<0)can=1u<<SI_SETTINGS;      /* New recipe */
        if(archive_writable&&!SK.adding)can|=1u<<SI_ADD;
    }
    if(rs_on)can&=1u<<SI_RECIPE|1u<<SI_COPY|1u<<SI_UNDO;
    SK.can=can;
    nav_style();
    if(se.open&&se.message)sk_say(se.message);
    se_fill();
}
/* A visit opens: on what it opened on (the looks, or the look left half done), not on a screen of theirs */
static void sk_probe(void);
/* D272: a file from a computer lacks recipes the camera has saved since: the answer, written to the card */
static void bring_answer(int add)
{
    if(!save_free()||studio_apply_job){sk_say("Saving to card - OK again");return;}
    pending_library=library;mono_pending=mono_lib;
    bring_add=add;archive_op=OP_BRING;op_index=view.cursor;job_visit=visit;archive_job=1;
    if(api->defer(self,persist_library,0)){archive_job=0;sk_say("Busy - try again");}
    else sk_say("Saving to card");
}
static void strip_open(void)
{
    ph_choose(0,0);                         /* a visit starts on Live View */
    SK.adding=0;
    SK.sub=SB_NONE;SK.hide=SK.fold=0;SK.stk=0;SK.choice=0;SK.opt=0;SK.opts=0;sk_ack=0;
    if(sk_lib()){SK.rail=0;SK.more=0;}
    else if(SK.more)SK.rail=1;
    bring_full=0;
    notice=archive_writable?recipes_damaged():0;
    if(!SK.on&&notice){sk_say("RECIPES.TXT is damaged");notice=0;}
    if((bring_n||notice)&&SK.on){SK.sub=SB_BRING;SK.rail=SK.more=0;}      /* first of all */
    else if(bring_n)bring_answer(1);        /* the old panels have no question */
    if(!sk_lib()&&!mono_visit&&wsd.src!=sk_first.src)sk_first=wsd;
    if(!sk_lib()&&mono_visit&&mono.source!=sk_mfirst.source)sk_mfirst=mono;
    sk_probe();
}
static void sk_draw(void)
{
    style.ws_focus=!sk_lib()&&!mono_visit&&!SK.rail;
    if(mono_visit&&!sk_lib()){mono.focus=!SK.rail;mono.live=1;mono.rail=SK.rail;}
    preview_follow();
    ph_follow();
    ph.drawn=ph.news;
    if(mono_visit)mono_draw();else shelf_draw();
    ph_kick();
}

/* ---- from section to section ---- */
static void sk_mono_open(int i)             /* the mono editor on list index i, -1 a new look */
{
    mono_edit_from(&mono,&mono_lib,i);
    mono.editing=archive_writable&&i>=MONO_PRESETS?i:-1;
    if(i<0)mono.dirty=0;                    /* looked at, not made: only a change (or OK) makes it a look */
    mono.message=archive_writable?0:"Recipes read only";
    mono_item=mono.cursor;
    if(i<0)SK.row[1][MT_BASE]=0;
    sk_mfirst=mono;
}
static void sk_new(void)                    /* a new look from what is seen: the profile's settings, else neutral */
{
    static struct recipe r;
    if(!no_dest&&!capture_recipe(&r))ws_open(-1,WS_CAPTURE,&r);
    else open_new();
    SK.row[0][WT_BASE]=SK.view[0][WT_BASE]=0;
    style.message=0;
    style.lib_item=view.cursor;
}
static int sk_drop;                         /* MENU was refused - the changes cannot be saved (the library is full): again drops them */
static void ws_discard(void);
/* From the look being edited back to Looks, saved as it is left: 0 - not yet (a message says why) */
static int sk_to_looks(void)
{
    if(rs_on){                              /* the draft stays: into the same recipe again, and it goes on (sk_go) */
        if(mono_visit){mono.page=MP_LIBRARY;mono_item=mono.cursor=mono.source;}
        else{style.page=ST_LIBRARY;view.cursor=style.lib_item=wsd.src;}
        SK.more=0;SK.sub=SB_NONE;
        return 1;
    }
    if(mono_visit){
        if(mono.dirty){
            mono.op=mono.editing>=0?MO_REPLACE:MO_COPY;
            mono.op_index=mono.editing>=0?mono.editing:mono.cursor;
            if(!archive_writable){mono_leave_for(&mono,3);mono.page=MP_LIBRARY;}
            else{
                mono.page=MP_LIBRARY;
                if(mono_queue_save())mono_left=1;
                else{mono.page=MP_EDITOR;if(save_free())sk_drop=2;return 0;}
            }
        }else{
            mono.page=MP_LIBRARY;
            mono_item=mono.source<0?LR_NEW_MONO:mono.cursor;
        }
    }else{
        int saving=archive_job==1&&ws_op&&ws_gen==commit_gen,new=wsd.src<0,rc;
        if(saving)ws_autosave=0;            /* that save holds every change: it ends in Looks */
        else if(wsd.dirty&&(!save_free()||studio_apply_job)){style.message="Saving to card";return 0;}
        rc=saving?1:ws_commit(0);
        if(rc<0&&archive_writable&&style.message){sk_drop=2;return 0;}
        ws_keep=0;
        style.page=ST_LIBRARY;style.editing=-1;
        if(wsd.src>=0)view.cursor=style.lib_item=wsd.src;
        else if(new)style.lib_item=rc>0?view.cursor:LR_NEW;
    }
    SK.more=0;SK.sub=SB_NONE;
    return 1;
}
/* A recipe opens on the tool used last (D336; here its place on the row), not one only passed on the way to Undo. Before there is one: HSL, for mono the Tone curve,
 * where the rear dial only picks (D98) */
static int sk_went[2];
#define SK_FIRST(m) ((m)?MT_TONE:WT_COLOUR)
static int sk_usual(void){return sk_went[mono_visit]?sk_went[mono_visit]-1:SK_FIRST(mono_visit);}
static int sk_colour_get(int p);
static int sk_go(int to)                    /* to a place (sk_places): 0 - refused */
{
    int from=sk_place(),n=sk_places();
    to=sk_clamp(to,0,n-1);
    if(to==from)return 1;
    SK.sub=SB_NONE;
    if(sk_kind()==SK_STOCK){
        if(!to)se_close();
        else if(!se.open){
            const char *m=0;
            if(se_open(sk_item(),&m)){
                if(sk_own_mode==se.mode&&sk_own_visit==visit)for(int i=0;i<se.n;i++)se.own[i]=sk_own[i];
                else{for(int i=0;i<se.n;i++)sk_own[i]=se.own[i];sk_own_mode=se.mode;sk_own_visit=visit;}
            }else if(m&&to==1)sk_say(m);
        }
        SK.stk=to;
        return 1;
    }
    if(!to)return sk_to_looks();
    if(!from&&rs_on&&(mono_visit?mono.dirty&&mono.source==mono_item:wsd.dirty&&wsd.src==view.cursor)){
        if(mono_visit)mono.page=MP_EDITOR;else style.page=ST_WORKSPACE;
    }else if(!from){
        /* on what a failed write left of it, if there is that (D188): Undo then goes back to the recipe itself */
        if(mono_visit){int i=mono_item>=0?mono_item:-1;sk_mono_open(i);mono_again(i);}
        else{
            int new=style.lib_item==LR_NEW;
            if(new)sk_new();else ws_open_entry(view.cursor);
            sk_first=wsd;
            ws_again(new?-1:view.cursor);
        }
    }else if(!mono_visit)ws_commit(1);
    SK.more=to>SG_N(mono_visit)?to-(n-3):0;
    if(!SK.more){int t=SK.last_of[mono_visit][to-1]?SK.last_of[mono_visit][to-1]-1:sg_of_place[mono_visit][to-1][0];if(to==1)t=sg_of_place[mono_visit][0][0];
        if(mono_visit)mono.tool=t;else style.ws_tool=t==WT_COLOUR&&sk_colour_get(WP_CSAT)<=RX_SAT_MIN?WT_MIX:t;}      /* without colour: its strength and the channels' weights */
    return 1;
}
static void sk_to_rail(void)
{
    SK.rail=1;SK.fold=0;SK.sub=SB_NONE;
    if(!sk_lib()&&!mono_visit)ws_commit(1); /* a tool left: saved as it is */
}
static void sk_do(int g);
/* What is picked on the row: its page; undo: by OK, as there is nothing under it */
static void sk_enter(int undo)
{
    if(sk_more()){
        if(sk_place()<sk_places()-1)sk_do(SI_COPY);else if(undo)sk_do(SI_UNDO);
        return;
    }
    if(sk_kind()==SK_STOCK){if(!se.open)return;}
    else{int t=SK.last[mono_visit]=mono_visit?mono.tool:style.ws_tool;sk_went[mono_visit]=1+t;SK.last_of[mono_visit][sg_of(mono_visit,t)]=1+t;}
    SK.rail=SK.fold=0;
}

/* A recipe opens with every tool on its first row and place; the views stay as INFO left them */
static void nav_fresh(void);
static void sk_fresh(void){for(int t=0;t<STRIP_TOOLS;t++)SK.row[mono_visit][t]=SK.pick[mono_visit][t]=0;nav_fresh();}
/* Into the recipe shown: the tool used last; a new one starts at Base; a mode has its settings */
static int sk_edit(int to)                  /* to: that place, 0 the usual one. 0 - refused */
{
    int mode=sk_kind()==SK_STOCK;
    if(!to)to=mode||sk_item()<0?1:1+sg_of(mono_visit,sk_usual());
    if(!mode)sk_fresh();
    SK.sub=SB_NONE;SK.fold=0;
    if(!sk_go(to))return 0;
    if(!mode)SK.can|=(unsigned)(mono_visit||nlooks>0)<<SI_COPY;     /* the last frame was the lists', which cannot copy: a tap on its sign there opens it */
    SK.rail=1;
    if(!sk_more())sk_enter(0);              /* a mode without settings stays on the row, which says so */
    return 1;
}
/* The keys are the lists' */
static int sk_listing(void){return !sk_place()&&!SK.rail&&!style.sheet&&(!SK.sub||SK.sub==SB_CARD);}
/* Add, from the actions: a list of its own, left by MENU or the rear dial for the one it was opened from */
static void sk_add(int open)
{
    int to=open?LT_ADD:SK.adding-1;
    if(open){tab_item[lib.tab]=sk_item();SK.adding=1+lib.tab;grp_from=grp_open;}
    grp_open=open?0:grp_from;
    SK.sub=SB_NONE;SK.opts=0;
    lib_tab_put(to);
    if(open)tab_item[LT_ADD]=-100;else SK.adding=0;
    library_focus(lib_tab_want());
}
static void lib_sync_any(void){if(mono_visit)mono_lib_sync();else lib_sync();}
static void sk_act(int steps)               /* a recipe's actions, the front dial's: back past the first none is picked */
{
    if(SK.sub!=SB_OPTIONS)SK.opt=-1;
    if(!steps||(SK.opt<0&&steps<0))return;
    SK.fold=0;
    SK.opt=sk_clamp(SK.opt+steps,-1,SO_COUNT-1);
    SK.sub=SK.opt<0?SB_NONE:SB_OPTIONS;
}
static void sk_recipes(int steps)           /* along the list, stopping at its ends; the card passes over New recipe */
{
    int at,to;
    if(mono_visit)mono_lib_sync();else lib_sync();
    at=lib_find(&lib,sk_item());
    if(at<0)at=lib_step(&lib,0,1);
    to=lib.row[lib_move(at,steps)];
    if(to!=sk_item()&&!(SK.sub==SB_CARD&&to<0))library_focus(to);
}

static void sk_name_from(char *to,const char *name);
#include "parts.h"
/* ---- the dial's lists (D430): the groups, then Colour, Mono, Art, Stock ---- */
static void sk_to_stop(int to)              /* a list, on the one it was left on */
{
    static const signed char tabs[NK_COUNT]={LT_COLOUR,LT_MONO,LT_ART,LT_CAMERA};
    int sets=library.gr.sets,now=nav_stop(),want=-100,it=sk_item();
    if(to<0||to>=sets+NK_COUNT||!nav_stop_any(to))return;
    grp_last[now<sets?now:GR_SETS+now-sets]=it<0?it:it+1;
    grp_open=to<sets?to+1:0;
    lib_tab_put(grp_open?LT_COLOUR:tabs[to-sets]);
    it=grp_last[to<sets?to:GR_SETS+to-sets];
    for(int i=0;i<lib.n;i++){               /* else the first, after New recipe if there is more */
        int q=lib.row[i];
        if(it&&q==(it<0?it:it-1)){want=q;break;}
        if(want==-100||want==LR_NEW||want==LR_NEW_MONO)want=q;
    }
    if(want!=-100)library_focus(want);else{grp_open=0;lib_sync_any();}
}
static void sk_stops(int steps)             /* round all of them */
{
    int n=library.gr.sets+NK_COUNT,at=nav_stop(),was=at,dir=steps<0?-1:1;
    for(;steps;steps-=dir)do at=(at+n+dir)%n;while(at!=was&&!nav_stop_any(at));
    if(at!=was)sk_to_stop(at);
}
/* The groups' screen: a tick each, then New group */
static struct groups grp_new;               /* what is to be saved */
static int nav_near(int it)                 /* the one to be on once this one leaves the list, -100 the list is empty then */
{
    lib_sync_any();
    int at=lib_find(&lib,it);
    return at<0?-100:at+1<lib.n?lib.row[at+1]:at>0?lib.row[at-1]:-100;
}
static const char *nav_say(const char *a,const char *b)
{
    static char t[32];u32 n=0;
    t[0]=0;put_text(t,sizeof(t),&n,a);put_text(t,sizeof(t),&n,b);return t;
}
static void nav_tick(int set)               /* the one shown into the group in grp_new, or out of it; saved */
{
    const char *name;
    int it=sk_item(),kind=nav_kind(it,&name),out=set<library.gr.sets&&nav_in(it,set),to=out&&grp_open==set+1?nav_near(it):it;
    if(kind<0)return;
    if(out){gr_out(&grp_new,set,kind,name);gr_out(&grp_new,set,kind==GK_FILM?GK_RECIPE:kind,name);}
    else if(!gr_put(&grp_new,set,kind,name)){sk_say("The groups are full: 200 things in all");return;}
    if(!grp_save(&grp_new,nav_say(out?"Out of ":"In ",grp_new.name[set])))return;
    SK.sub=SB_NONE;SK.opts=0;grp_naming=0;
    if(to==-100)grp_open=0;
    if(to!=it&&sk_lib())library_focus(to==-100?it:to);
    if(sk_lib())lib_sync_any();
    sk_say("Saving to card");
}
static void nav_toggle(int set){grp_new=library.gr;nav_tick(set);}
static void nav_name_it(int set)            /* its name, letter by letter; the number after the last: a new one */
{
    char n[LOOK_NAME+1],c[2]={(char)('0'+set),0};
    u32 k=0;
    n[0]=0;
    if(set<library.gr.sets)put_text(n,sizeof(n),&k,library.gr.name[set]);
    else{put_text(n,sizeof(n),&k,"Group ");put_text(n,sizeof(n),&k,c);}
    sk_name_from(mono_visit?mono.name:draft_name,n);
    mono.letter=style.letter=0;grp_naming=set+1;SK.sub=SB_NAME;
}
static void nav_named(void)
{
    const char *c=mono_visit?mono.name:draft_name;
    char name[LOOK_NAME+1];
    int set=grp_naming-1,n=LOOK_NAME;
    while(n&&c[n-1]==' ')n--;
    for(int i=0;i<=LOOK_NAME;i++)name[i]=i<n?c[i]:0;
    if(!n){sk_say("It needs a name");return;}
    for(int s=0;s<library.gr.sets;s++)if(s!=set&&same_name(library.gr.name[s],name)){sk_say("There is a group of that name");return;}
    grp_new=library.gr;
    if(set==library.gr.sets){if(gr_new(&grp_new,name))nav_tick(set);return;}
    for(int i=0;i<=LOOK_NAME;i++)grp_new.name[set][i]=name[i];
    if(grp_save(&grp_new,"Group renamed")){grp_naming=0;SK.sub=SB_SETS;sk_say("Saving to card");}
}
static void nav_drop(int set)               /* the group goes, what is in it stays where it was made */
{
    grp_new=library.gr;gr_drop(&grp_new,set);
    int open=grp_open==set+1?0:grp_open>set+1?grp_open-1:grp_open,was=grp_open;
    grp_open=open;
    if(!grp_save(&grp_new,"Group deleted. Its recipes stay.")){grp_open=was;return;}
    for(int i=set;i+1<GR_SETS;i++)grp_last[i]=grp_last[i+1];
    grp_last[GR_SETS-1]=0;
    SK.sub=SB_SETS;SK.choice=set<library.gr.sets?set:set-1;
    if(sk_lib())lib_sync_any();
    sk_say("Saving to card");
}
static void nav_hide(int off)               /* a film off the lists, or back */
{
    int it=sk_item(),to=off?nav_near(it):it,k=film_at(it);
    if(k<0)return;
    grp_new=library.gr;
    if(!off)gr_out(&grp_new,GR_GONE,GK_FILM,films[k].name);
    else if(!gr_put(&grp_new,GR_GONE,GK_FILM,films[k].name)){sk_say("Not removed: no room for its name");return;}
    if(!grp_save(&grp_new,off?"Removed. Add recipes brings it back.":"Back in the list"))return;
    SK.sub=SB_NONE;
    if(!off){SK.adding=0;grp_open=0;}
    if(to==-100){grp_open=0;to=colour_first();}
    library_focus(to);lib_sync_any();
    sk_say("Saving to card");
}
static void nav_style(void)                 /* for the drawing */
{
    static struct nav_view n;
    n.gr=&library.gr;n.stop=nav_stop();n.any=0;n.open=grp_open;n.naming=grp_naming;
    for(int i=0;i<library.gr.sets+NK_COUNT;i++)n.any|=(unsigned)nav_stop_any(i)<<i;
    n.name=nav_name;n.state=nav_state;n.in=nav_in;
    n.src_name=np_name;n.from=np.from;
    if(!sk_lib()&&!mono_visit&&style.ws_tool==WT_PARTS)np_sync();
    n.src_n=np.n;
    style.nav=&n;
}

/* ---- where in a tool ---- */
static int sk_tool(void){return mono_visit?mono.tool:style.ws_tool;}
static int sk_view(void){int t=sk_tool();return SK.view[mono_visit][t]%strip_views(mono_visit,t);}
static int sk_row(void){int t=sk_tool();return strip_at(SK.row[mono_visit][t],strip_rows(mono_visit,t,sk_view(),strip_at(SK.pick[mono_visit][t],strip_picks(mono_visit,t,sk_view(),0))));}
static int sk_at(void){int t=sk_tool();return strip_at(SK.pick[mono_visit][t],strip_picks(mono_visit,t,sk_view(),sk_row()));}
static int sk_param(void)
{
    struct recipe v;
    int t=sk_tool();
    if(mono_visit)return strip_mono_param(t,sk_view(),sk_row(),sk_at(),&mono.draft);
    ws_shown(&wsd,&v);
    return strip_colour_param(t,sk_view(),sk_row(),sk_at(),&v);
}
static void sk_mono_set(int c,int v)
{
    int lo,hi;
    mono_range(c,&lo,&hi);v=sk_clamp(v,lo,hi);
    if(mono.draft.v[c]!=v){mono.draft.v[c]=(signed char)v;mono.dirty=1;}
}
static void sk_mono_key(int control,int steps)      /* a control turned as the panels' front dial does */
{
    for(int r=0;r<mono_rows(mono.tool);r++)if(mono_control_at(mono.tool,r)==control){
        mono.focus=1;mono.rail=0;mono.live=1;mono.row[mono.tool]=r;
        mono_key(&mono,&mono_lib,archive_writable,OMK_KEY_DIAL_FRONT,steps);
        return;
    }
}
/* What the sliders show: a film's part at what the film does (D341), and the first step of a slider opens its part there */
static int sk_colour_get(int p){struct recipe v;ws_shown(&wsd,&v);return ws_get(&v,p);}
static void sk_colour_set(int p,int v){if(ws_part(p))ws_part_open(&wsd,ws_part(p));ws_set(&wsd,p,v);}
static int sk_line(int index){return mono_visit?lib_line_place(index,MONO_PRESETS,mono.count):lib_line_place(index,imported,nlooks);}
static int sk_line_at(int place){return mono_visit?lib_line_at(place,MONO_PRESETS,mono.count):lib_line_at(place,imported,nlooks);}
static void sk_cycle(int blend,int steps)   /* Base's looks along their line, stopping at its ends */
{
    int first=blend?-1:no_dest?-1:-2,cur=blend?wsd.blend:wsd.base_src,to;
    if(!blend&&cur==WS_CAPTURE&&no_dest)cur=WS_NEUTRAL;
    if(cur==WS_KEPT)cur=first;
    to=sk_line_at(sk_clamp(sk_line(cur)+steps,first,nlooks-1));
    if(to!=cur)ws_cycle(blend,to-cur);
}

/* ---- a mode's settings ---- */
static int sk_se_slider(void){for(int i=0;i<se.n;i++)if(se.c[i].kind==SE_SLIDER)return 1;return 0;}
static void sk_se_step(int i,int steps)
{
    s16 v[SE_MAX];
    for(int j=0;j<se.n;j++)v[j]=se.now[j];
    v[i]=(s16)se_step(&se.c[i],se.now[i],steps);
    if(v[i]!=se.now[i])se_write(i,i+1,v);
}

/* ---- the keys ---- */
static const char sk_letters[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
static void sk_pick(int steps)              /* along the line */
{
    int t,row,p;
    if(!steps)return;
    if(style.sheet==SH_HOME){style.sheet_row=sk_clamp(style.sheet_row+steps,0,style.sheet_n-1);return;}
    if(SK.rail){int n=sk_places()-1;sk_go(1+((sk_place()-1+steps)%n+n)%n);return;}
    if(SK.sub==SB_NAME){int *l=mono_visit?&mono.letter:&style.letter;*l=sk_clamp(*l+steps,0,LOOK_NAME-1);return;}
    if(SK.sub==SB_DELETE||SK.sub==SB_DROP||SK.sub==SB_BRING){SK.choice=sk_clamp(SK.choice+steps,0,!notice);return;}
    if(SK.sub==SB_OPTIONS)SK.sub=SB_NONE;   /* Left, Right: the recipes */
    if(SK.sub==SB_COPY){
        int m=mono_visit,*w=SK.copy_row?&SK.copy_src[m]:&SK.copy_tool[m];
        *w=SK.copy_row?sk_clamp(*w+steps,0,(m?mono.count:nlooks)-1):sk_clamp(*w+steps,1,(m?MT_COUNT:WT_COUNT)-1);
        return;
    }
    if(SK.sub==SB_SETTINGS){
        if(SK.set_row==2){studio_palette_set(sk_clamp(studio_palette_now()+steps,0,STUDIO_PALETTES-1));style_dirty=1;return;}
        int k=SK.set_row,to=sk_clamp((style.home[k]<0?HOME_DEFAULT:style.home[k])+steps,0,PROFILES-1);
        if(to!=style.home[k])api->log(self,OMK_LOG_INFO,"studio: %s Profile %d is home",k?"Monochrome":"Colour",to+1);
        style.home[k]=to;
        return;
    }
    if(SK.sub==SB_PHOTO){ph_look_at(ph_view()+(steps>0?1:-1));return;}
    if(SK.sub==SB_SETS){SK.choice=sk_clamp(SK.choice+steps,0,library.gr.sets-(library.gr.sets==GR_SETS));return;}
    if(!sk_place()){sk_recipes(steps);return;}
    if(sk_kind()==SK_STOCK){
        if(se.open){if(sk_se_slider())se.sel=sk_clamp(se.sel+steps,0,se.n-1);else sk_se_step(se.sel,steps);}
        return;
    }
    t=sk_tool();row=sk_row();
    p=strip_picks(mono_visit,t,sk_view(),row);
    if(!mono_visit&&t==WT_MIX&&!row){ws_edit(&wsd,WP_CSAT,steps);return;}      /* one number, as the border */
    if(row&&t==(mono_visit?MT_FX:WT_FX)){   /* the border is one number: either dial, Left and Right */
        if(mono_visit)sk_mono_set(MC_BORDER,mono.draft.v[MC_BORDER]+steps);else ws_edit(&wsd,WP_BORDER,steps);
        return;
    }
    if(p){                                  /* the twelve colours are a wheel; every other line stops at its ends */
        int to=sk_at()+steps;
        SK.pick[mono_visit][t]=!mono_visit&&t==WT_COLOUR?(to%12+12)%12:sk_clamp(to,0,p-1);
        if(!mono_visit&&t==WT_DETAIL)SK.row[0][t]=0;     /* another tile: from its strength */
        return;
    }
    if(mono_visit)switch(t){
    case MT_BASE:if(row)sk_mono_key(MC_MIXB,sk_line_at(sk_clamp(sk_line(mono.mixb)+steps,-1,mono.count-1))-mono.mixb);
        else sk_mono_key(MC_BASE,sk_line_at(sk_clamp(sk_line(mono.base)+steps,0,mono.count-1))-mono.base);
        return;
    case MT_FILTER:{
        static const signed char order[9]={0,1,2,3,6,7,8,4,5};
        sk_mono_set(MC_FILTER,order[sk_clamp(mono_filter_place(mono.draft.v[MC_FILTER])+steps,0,8)]);return;}
    case MT_TONING:sk_mono_set(MC_TONING,mono.draft.v[MC_TONING]+steps);return;
    case MT_ISO:sk_mono_set(MC_ISO,mono.draft.v[MC_ISO]+steps);return;
    case MT_FX:{
        struct mono_look was=mono.draft;
        mono_effect_set(&mono.draft,mono_effect(&mono.draft)+steps);
        if(!sk_mono_same(&was,&mono.draft))mono.dirty=1;
        return;}
    default:return;
    }
    switch(t){
    case WT_BASE:
        if(!sk_view()){sk_cycle(row,steps);return;}
        if(!row)ws_edit(&wsd,WP_BASE,steps);
        else{                               /* Off, then the camera's bases */
            int mix=sk_colour_get(WP_BASE_MIX),at=mix?1+sk_colour_get(WP_BASE2):0,to=sk_clamp(at+steps,0,RXB_COUNT);
            if(to==at)return;
            if(!to)sk_colour_set(WP_BASE_MIX,0);
            else{sk_colour_set(WP_BASE2,to-1);if(!mix)sk_colour_set(WP_BASE_MIX,3);}
        }
        return;
    case WT_WB:ws_edit(&wsd,WP_WBMODE,steps);return;
    case WT_FX:ws_edit(&wsd,WP_EFFECT,steps);return;
    case WT_ISO:ws_edit(&wsd,WP_ISO,steps);return;
    default:return;
    }
}
/* What the rear dial changes here: on the wheels, the WB grid (D104) and Detail (D105); -1: it picks, as everywhere else */
static int sk_rear_param(void)
{
    if(style.sheet||SK.rail||SK.sub||!sk_place()||mono_visit||sk_kind()==SK_STOCK||sk_lib())return -1;
    return strip_rear_param(sk_tool(),sk_view(),sk_row(),sk_at());
}
static void sk_rear(int steps)
{
    int p=sk_rear_param();
    if(p==-1)sk_pick(steps);else if(p>=0&&steps)ws_edit(&wsd,p,steps);
}
static void sk_side(int dir)                /* Left, Right: the item; round HSL's wheel as they point; across the grid, which has none */
{
    int p=sk_rear_param();
    if(SK.sub==SB_PHOTO)ph_browse(dir);
    else if(p==WP_AB)ws_edit(&wsd,p,dir);
    else sk_pick(p>=0&&sk_tool()==WT_COLOUR?-dir:dir);
}
/* Page `page` of the place on the row, a view or another tool */
static void sk_see(int to);
static void sk_page(int page)
{
    int m=mono_visit,view,t=sg_page_tool(m,sg_of(m,sk_tool()),page,&view);
    if(t!=sk_tool()){
        if(!m)ws_commit(1);
        if(m)mono.tool=t;else style.ws_tool=t;
        SK.view[m][t]=view;
        if(!SK.rail)sk_enter(0);
    }else sk_see(view);
}
/* Another view. The wheel and the grid have rows of their own: the place that means the same */
static void sk_see(int to)
{
    int t=sk_tool(),was=sk_view(),row=sk_row();
    SK.view[mono_visit][t]=to;
    if(mono_visit||to==was)return;
    if(t==WT_COLOUR){if(to==2)SK.row[0][t]=row==2;else if(was==2)SK.row[0][t]=row?2:1;}
    if(t==WT_WB)SK.row[0][t]=!to&&!row;       /* the grid opens on the grid */
}
static void sk_turn(int steps)              /* the number */
{
    if(!steps)return;
    if(style.sheet==SH_HOME||((SK.sub==SB_DELETE||SK.sub==SB_DROP||SK.sub==SB_BRING||SK.sub==SB_SETS)&&!SK.rail)){sk_pick(steps);return;}     /* a question: both dials go along its answers */
    if(style.sheet)return;
    if(SK.rail){sk_pick(steps);return;}
    if(SK.sub==SB_NAME){
        char *c=mono_visit?&mono.name[mono.letter]:&draft_name[style.letter];
        int n=sizeof(sk_letters)-1,j=0;
        while(j<n&&sk_letters[j]!=*c)j++;
        *c=sk_letters[((j+steps)%n+n)%n];
        return;
    }
    if(sk_listing()||SK.sub==SB_OPTIONS){if(rs_on)sk_recipes(steps);else sk_act(steps);return;}
    if(SK.sub==SB_PHOTO){ph_browse(steps);return;}
    if(SK.sub==SB_COPY||SK.sub==SB_SETTINGS){sk_pick(steps);return;}
    if(SK.sub)return;
    if(sk_kind()==SK_STOCK){
        if(se.open)sk_se_step(se.sel,steps);
        return;
    }
    if(sk_lib())return;
    if(!mono_visit&&sk_tool()==WT_PARTS){nav_step(sk_at(),steps);return;}
    int p=sk_param();
    if(p<0){if(mono_visit&&sk_tool()==MT_TONING)sk_pick(steps);return;}     /* a line without a number */
    if(mono_visit){
        if(p==SP_SHARE){if(mono.mixb>=0)sk_mono_key(MC_SHARE,steps);}
        else if(p==MC_BORDER)sk_mono_set(p,mono.draft.v[p]+steps);
        else sk_mono_key(mono.tool==MT_FX?MC_FX_STRENGTH:p,steps);
    }else if(p==SP_SHARE){
        if(wsd.blend!=WS_OFF){int w=sk_clamp(wsd.share+5*steps,0,MIX_MAX);if(w!=wsd.share){wsd.share=w;wsd.dirty=1;}}
    }else if(p!=WP_BASE_MIX||sk_colour_get(WP_BASE_MIX))ws_edit(&wsd,p,steps);
}
static void sk_back(void)                   /* from the tools to the lists */
{
    if(sk_drop){                            /* said already: Looks, without them */
        if(mono_visit)mono.dirty=0;
        else{ws_discard();preview_follow();}
    }
    if(sk_go(0))SK.rail=0;
    else if(sk_drop==2)sk_say("Library full: MENU again drops the changes");
}
static void sk_updown(int dir)
{
    int n,at;
    if(style.sheet)return;
    if(SK.rail){                            /* Up: the page over the row, where there is one */
        if(dir>0)return;
        if(!sk_more())sk_enter(0);
        if(SK.rail)sk_back();
        return;
    }
    if(SK.fold){SK.fold=0;return;}
    if(SK.sub==SB_COPY||SK.sub==SB_SETTINGS){
        int *r=SK.sub==SB_COPY?&SK.copy_row:&SK.set_row;
        at=*r+dir;
        if(at>=0&&at<(SK.sub==SB_COPY?2:3))*r=at;
        else if(SK.sub==SB_COPY){if(at<0)sk_back();else sk_to_rail();}
        return;
    }
    if(SK.sub==SB_OPTIONS&&dir>0){SK.sub=SB_NONE;return;}
    if(SK.sub&&SK.sub!=SB_CARD)return;
    if(!sk_place()){
        if(dir>0)sk_edit(0);
        return;
    }
    if(sk_kind()==SK_STOCK){n=sk_se_slider()?1:se.n;at=n>1?se.sel+dir:dir;}
    else{at=sk_row()+dir;n=strip_rows(mono_visit,sk_tool(),sk_view(),sk_at());}
    if(at<0)sk_back();
    else if(at>=n)sk_to_rail();
    else{if(sk_kind()==SK_STOCK)se.sel=at;else SK.row[mono_visit][sk_tool()]=at;}
}
static void sk_mono_reset(int c){sk_mono_set(c,mono_at(&mono_lib,mono.base)->v[c]);}   /* as the look has it */
static void sk_mono_reset_fx(void){sk_mono_reset(MC_SHADING);sk_mono_reset(MC_PINHOLE);sk_mono_reset(MC_WEDGE);sk_mono_reset(MC_ART);}
static void sk_trash(void)
{
    int t,row,p;
    if(style.sheet)return;
    if(SK.sub==SB_NAME){                    /* the name cleared, from its first letter */
        char *c=mono_visit?mono.name:draft_name;
        for(int i=0;i<LOOK_NAME;i++)c[i]=' ';
        if(mono_visit)mono.letter=0;else style.letter=0;
        return;
    }
    if(SK.sub==SB_SETS){if(SK.choice&&SK.choice<library.gr.sets){SK.drop=SK.choice;SK.sub=SB_DROP;SK.choice=0;}return;}
    if((SK.sub&&SK.sub!=SB_CARD&&SK.sub!=SB_OPTIONS)||sk_more())return;
    if(sk_kind()==SK_STOCK){
        if(!SK.stk||!se.open)return;
        s16 v[SE_MAX];
        for(int i=0;i<se.n;i++)v[i]=SK.rail||i==se.sel?(s16)se_default(&se.c[i]):se.now[i];
        se_write(0,se.n,v);
        return;
    }
    if(sk_lib()){
        if(sk_item()<0||SK.rail||rs_on)return;
        if(mono_visit?mono.cursor<MONO_PRESETS:view.cursor<imported&&(film_at(view.cursor)<0||lib.tab==LT_ADD))sk_say("Not one of your recipes yet");
        else if(!archive_writable)sk_say("Recipes read only");
        else{SK.opts=SK.sub==SB_OPTIONS;SK.sub=SB_DELETE;SK.choice=0;SK.fold=0;}
        return;
    }
    t=sk_tool();row=sk_row();
    if(SK.rail){
        if(mono_visit){
            if(t==MT_FX){sk_mono_reset_fx();sk_mono_reset(MC_BORDER);}
            else if(t==MT_BASE){if(mono.mixb>=0)sk_mono_key(MC_MIXB,-1-mono.mixb);}
            else for(int r=0;r<mono_rows(t);r++)sk_mono_reset(mono_control_at(t,r));
        }else for(int i=0;i<3;i++){         /* the whole place */
            int q=sg_of_place[0][sg_of(0,t)][i];
            if(q<0||q==WT_PARTS)continue;
            ws_reset_tool(q);if(q==WT_FX)ws_reset(&wsd,WP_BORDER);if(q==WT_MIX)ws_reset(&wsd,WP_CSAT);
        }
        sk_say("Reset");
        return;
    }
    p=sk_param();
    if(mono_visit){
        if(t==MT_BASE){
            if(row)sk_mono_key(MC_MIXB,-1-mono.mixb);
            else{int to=mono.source<0?0:mono.source;sk_mono_key(MC_BASE,to-mono.base);}
        }
        else if(t==MT_FILTER){sk_mono_reset(MC_FILTER);sk_mono_reset(MC_LEVEL);}
        else if(t==MT_TONING)sk_mono_reset(MC_TONING);
        else if(t==MT_FX&&!row)sk_mono_reset_fx();
        else sk_mono_reset(p);
        return;
    }
    struct ws_ctl c={0,0,(signed char)(row?CK_BLEND:CK_START),-1,-1};
    switch(t){
    case WT_PARTS:np_sync();nav_take(sk_at(),-1);break;       /* as it was opened */
    case WT_BASE:
        if(!sk_view())ws_reset_ctl(&c);
        else if(row){ws_reset(&wsd,WP_BASE2);ws_reset(&wsd,WP_BASE_MIX);}
        else ws_reset(&wsd,WP_BASE);
        break;
    case WT_WB:if(sk_view()&&!row){ws_reset(&wsd,WP_AB);ws_reset(&wsd,WP_GM);}else if(row&&!sk_view())ws_reset(&wsd,p);else{ws_reset(&wsd,WP_WBMODE);ws_reset(&wsd,WP_KELVIN);}break;
    case WT_FX:ws_reset(&wsd,row?WP_BORDER:WP_EFFECT);break;
    default:if(p>=0)ws_reset(&wsd,p);
        if(!row&&sk_rear_param()>=0)ws_reset(&wsd,sk_rear_param());     /* both dials' */
    }
}
static void sk_info(void)
{
    int t;
    if(SK.sub==SB_PHOTO){ph.about=!ph.about;return;}
    if(SK.sub==SB_SETS){if(SK.choice&&SK.choice<library.gr.sets)nav_name_it(SK.choice);return;}
    if(style.sheet||(SK.sub&&SK.sub!=SB_CARD))return;
    if(!sk_lib()&&!mono_visit&&wsd.dirty)ws_wb_flush();   /* FW-4: the camera takes a changed WB in this press */
    if(sk_more())return;
    if(!sk_place()){                        /* the recipe card, and away again */
        if(sk_item()>=0){SK.sub=SK.sub?SB_NONE:SB_CARD;SK.fold=SK.opts=0;}
        return;
    }
    if(sk_kind()==SK_STOCK)return;
    t=sk_tool();
    sk_page((sg_page(mono_visit,t,sk_view())+1)%sg_pages(mono_visit,sg_of(mono_visit,t)));
}

/* ---- what the actions and the row do ---- */
static void sk_name_from(char *to,const char *name)
{
    int end=0;
    for(int j=0;j<LOOK_NAME;j++){if(!end&&!name[j])end=1;to[j]=end?' ':name[j];}
    to[LOOK_NAME]=0;
}
static int sk_same(const char *a,const char *b)     /* a, padded with spaces, is b */
{
    int j=0;
    for(;j<LOOK_NAME&&b[j];j++)if(a[j]!=b[j])return 0;
    for(;j<LOOK_NAME;j++)if(a[j]!=' ')return 0;
    return 1;
}
/* A recipe of its own from the one shown, which stays as it is: its tools at once, saved as it is made under a name after
 * it (Rename changes that) */
static void sk_new_from(void)
{
    static char said[32];
    int m=mono_visit,lib_=sk_lib(),at=m?mono.cursor:lib_?view.cursor:wsd.src;
    char name[LOOK_NAME+1];
    u32 n=0;
    if(!save_free()||(!m&&studio_apply_job)){sk_say("Saving to card - try again");return;}
    sk_fresh();
    if(m){
        name_after(name,mono_names[at],(const char (*)[SHELF_NAME+1])mono_names+MONO_PRESETS,(int)mono_lib.count);
        if(lib_)mono_edit_from(&mono,&mono_lib,at);
        for(int j=0;j<=LOOK_NAME;j++)mono.name[j]=name[j];
        mono.editing=-1;mono.dirty=1;mono.op=MO_COPY;mono.op_index=at;mono.renaming=0;
        mono.tool=sk_usual();
        mono_stay=1;
        if(!mono_queue_save()){mono_stay=0;if(lib_)mono.page=MP_LIBRARY;return;}
        sk_mfirst=mono;
    }else{
        if(!copy_room())return;
        name_after(name,shelf_names[at],shelf_names+imported,nlooks-imported);
        if(lib_)ws_open_entry(at);
        for(int j=0;j<=LOOK_NAME;j++)ws_named[j]=name[j];
        wsd.src=-1;wsd.dirty=1;
        sk_first=wsd;
        style.ws_tool=sk_usual();
        preview_follow();
        if(ws_commit(1)<0)return;           /* the message says why; the copy is saved when the card takes it */
    }
    SK.more=0;SK.sub=SB_NONE;SK.rail=1;
    said[0]=0;put_text(said,sizeof(said),&n,"Your copy: ");put_text(said,sizeof(said),&n,name);
    while(n&&said[n-1]==' ')said[--n]=0;
    sk_say(said);
    mono_said=said;
}
static void sk_do(int g)                    /* an action of a recipe's, or of the tools' row */
{
    int m=mono_visit,at=sk_lib()?view.cursor:wsd.src;
    if(!(SK.can>>g&1))return;
    switch(g){
    case SI_RECIPE:SK.sub=SB_CARD;break;
    case SI_SETTINGS:SK.sub=SB_SETTINGS;SK.set_row=0;break;
    case SI_DELETE:SK.sub=SB_DELETE;SK.choice=0;break;
    case SI_PHOTO:SK.sub=SB_PHOTO;ph_choose(1,0);break;     /* chosen to see one: the last looked at, or the newest */
    case SI_COPY:
        SK.sub=SB_COPY;SK.copy_row=0;SK.rail=0;
        SK.copy_tool[m]=SK.last[m]>0?SK.last[m]:SK_FIRST(m);
        SK.copy_src[m]=sk_clamp(SK.copy_src[m],0,(m?mono.count:nlooks)-1);
        break;
    case SI_FAV:SK.sub=SB_SETS;SK.choice=0;break;      /* Favourites is the first of the groups */
    case SI_NEW:
        sk_new_from();break;
    case SI_ADD:sk_add(1);break;
    case SI_RENAME:
        if(m){sk_name_from(mono.name,mono_at(&mono_lib,mono.cursor)->name);mono.renaming=1;mono.letter=0;}
        else{view.cursor=at;sk_name_from(draft_name,shelf_names[at]);style.renaming=1;style.letter=0;style.name_back=style.page;}
        SK.sub=SB_NAME;break;
    case SI_UNDO:
        if(sk_kind()==SK_STOCK)se_write(0,se.n,se.own);
        else if(m){                         /* the draft as it was opened, saved over what was kept since */
            int editing=mono.editing,cursor=mono.cursor;
            mono.draft=sk_mfirst.draft;mono.base=sk_mfirst.base;mono.mixb=sk_mfirst.mixb;mono.share=sk_mfirst.share;
            mono.editing=editing;mono.cursor=cursor;mono.dirty=0;
        }else{
            int src=wsd.src;
            wsd=sk_first;wsd.src=src;wsd.dirty=1;
            preview_follow();ws_commit(1);
        }
        sk_say("As it was opened");break;
    default:break;
    }
}
static void sk_save_name(void)
{
    if(grp_naming){nav_named();return;}
    sk_ack=1;
    if(mono_visit){
        int page=mono.page;
        mono.op=MO_RENAME;mono.op_index=mono.cursor;
        mono.renaming=0;                    /* the save's copy of this state is what comes back */
        mono_stay=page==MP_EDITOR;
        if(mono_queue_save()||sk_same(mono.name,mono_names[mono.cursor])){mono.page=page;SK.sub=SB_NONE;}
        else mono.renaming=1;
        if(mono_job!=1)mono_stay=0;
        return;
    }
    int page=style.page;
    queue_library(OP_RENAME);
    if(archive_job==1||!style.renaming){style.page=page;SK.sub=SB_NONE;}    /* saving, or the name as it was */
}
static void sk_delete(void)
{
    sk_ack=1;
    SK.sub=SB_NONE;SK.more=0;SK.rail=0;
    if(mono_visit){
        mono.page=MP_LIBRARY;mono_item=mono.cursor;mono.dirty=0;
        mono.op=MO_DELETE;mono.op_index=mono.cursor;
        del_to=nav_near(sk_item());
        mono_queue_save();
        return;
    }
    if(!save_free()||studio_apply_job){style.message="Saving to card";return;}
    int st=nav_state(view.cursor);
    if(st==IT_CAME){nav_hide(1);return;}
    del_to=nav_near(view.cursor);
    if((st&3)==IT_CHANGED){                 /* Restore: of a film, its recipe goes and the film is there again; of an import, as it came */
        del_said="Restored";
        del_to=st&IT_IMPORT?NAV_NONE:bank_n+copy_film[view.cursor-imported];
    }
    if(wsd.src!=view.cursor)ws_aside();     /* another recipe's changes, not saved yet */
    ws_commit_due=0;wsd.dirty=0;ws_keep=0;  /* the draft goes with it */
    style.page=ST_LIBRARY;style.lib_item=view.cursor;
    queue_library(st==(IT_CHANGED|IT_IMPORT)?OP_RESTORE:OP_DELETE);
    if(archive_job!=1){del_to=NAV_NONE;del_said=0;}
}
static void sk_copy(void)
{
    int m=mono_visit,t=SK.copy_tool[m],n=0;
    if(m){
        const struct mono_look *l=mono_at(&mono_lib,sk_line_at(SK.copy_src[1]));
        struct mono_look was=mono.draft;
        static const signed char fx[5]={MC_SHADING,MC_PINHOLE,MC_WEDGE,MC_ART,MC_BORDER};
        if(t==MT_FX)for(int i=0;i<5;i++)sk_mono_set(fx[i],l->v[fx[i]]);
        else for(int r=0;r<mono_rows(t);r++)sk_mono_set(mono_control_at(t,r),l->v[mono_control_at(t,r)]);
        n=!sk_mono_same(&was,&mono.draft);
    }else{
        static struct recipe r;
        resolve(sk_line_at(SK.copy_src[0]),&r);
        n=ws_paste(&wsd,t,&r);
        if(n){preview_follow();ws_commit(1);}
    }
    sk_say(n?"Copied":"Already the same");
    if(n){SK.sub=SB_NONE;SK.rail=1;}
}

/* ---- OK and MENU ---- */
static int look_ok(omk_ev_pm_key *d);
static int sk_ok(omk_ev_pm_key *d)          /* 1 - the visit is over */
{
    tail=OMK_KEY_OK;
    if(style.sheet==SH_HOME)return sheet_key(d)&&!visit;
    if(SK.sub==SB_BRING&&notice){notice=0;SK.choice=0;return 0;}
    if(SK.sub==SB_BRING){bring_answer(!SK.choice);return 0;}
    if(SK.rail){sk_enter(1);return 0;}
    if(SK.sub==SB_NAME||(SK.sub==SB_DELETE&&SK.choice)){
        if(SK.sub==SB_NAME)sk_save_name();else sk_delete();
        if(archive_job!=1&&mono_job!=1)sk_ack=0;
        return 0;
    }
    if(SK.sub==SB_DELETE){SK.sub=SK.opts?SB_OPTIONS:SB_NONE;return 0;}
    if(SK.sub==SB_OPTIONS){SK.opts=1;sk_do(so_item[SK.opt]);return 0;}
    if(SK.sub==SB_COPY){sk_copy();return 0;}
    if(SK.sub==SB_SETS){if(SK.choice<library.gr.sets)nav_toggle(SK.choice);else nav_name_it(library.gr.sets);return 0;}
    if(SK.sub==SB_DROP){if(SK.choice)nav_drop(SK.drop);else{SK.sub=SB_SETS;SK.choice=SK.drop;}return 0;}
    if(SK.adding&&!mono_visit&&sk_item()>=0&&sk_item()<nlooks&&colour_film[sk_item()]==LF_GONE){nav_hide(0);return 0;}
    if(SK.sub==SB_SETTINGS||SK.sub==SB_PHOTO){SK.sub=SB_NONE;return 0;}
    if(rs_on)return rs_use();
    if(sk_kind()==SK_STOCK){
        const char *m=0;
        int it=sk_item();
        if(stock_choose(d,it,&m)){if(se.open)se_close();return 1;}
        if(m)sk_say(m);
        return 0;
    }
    if(mono_visit){
        if(sk_lib()&&mono_item<0){sk_edit(0);return 0;}     /* New recipe: into it */
        if(!sk_lib()&&mono.source<0)mono.dirty=1;    /* a new look is made by choosing it */
        if(mono_target()<0){sheet_open(SH_HOME);return 0;}
        return mono_apply(d,(u32)mono_target());
    }
    if(sk_lib()){
        if(style.lib_item==LR_NEW){sk_edit(0);return 0;}
        return look_ok(d);
    }
    return ws_save_apply(d);
}
/* Back to shooting, the mode the visit found in force (D93). Until then MENU ended the visit only, which left the camera's
 * own picture mode screen open under it: its carousel, one more MENU away from the picture */
static void sk_leave(omk_ev_pm_key *d)
{
    if(rs_on){rs_end();return;}
    if(se.open)se_close();
    cp_give_back();
    view.open=0;
    cad->visit_end(self,visit);
    visit=0;mono_visit=0;from_scp=0;no_dest=0;
    homes_persist();
    d->leave=OMK_PM_LEAVE_SHOOTING;
}
static int sk_menu(omk_ev_pm_key *d)                    /* one step back: 1 - the visit is over */
{
    tail=OMK_KEY_MENU;
    if(style.sheet){style.sheet=SH_NONE;return 0;}
    if(SK.fold){SK.fold=0;return 0;}
    if(SK.sub==SB_BRING){sk_leave(d);return 1;}         /* unanswered: asked again the next time */
    if(SK.sub){
        int was=SK.sub;
        if(was==SB_COPY){sk_to_rail();return 0;}
        SK.sub=SK.opts&&SK.sub!=SB_OPTIONS?SB_OPTIONS:SB_NONE;
        style.renaming=0;mono.renaming=0;
        if(grp_naming){grp_naming=0;SK.sub=SB_SETS;}
        else if(was==SB_DROP){SK.sub=SB_SETS;SK.choice=SK.drop;}
        return 0;
    }
    if(!sk_place()&&SK.adding){sk_add(0);return 0;}
    if(!sk_place()){sk_leave(d);return 1;}
    if(!SK.rail)sk_to_rail();
    else sk_back();
    return 0;
}
/* The keys that wait for the card: 1 - this one does (or left) */
static int sk_busy(omk_ev_pm_key *d)
{
    int mine=mono_visit?mono_job==1||(archive_job==1&&archive_op==OP_BRING):archive_job==3||(archive_job==1&&archive_op!=OP_GROUPS&&!(ws_autosave&&style.page==ST_WORKSPACE));   /* 3: D200, the lists move */
    if(!mine)return 0;
    if(d->key==OMK_KEY_MENU){tail=OMK_KEY_MENU;sk_leave(d);return 1;}
    sk_say("Saving to card");
    if(mono_visit)mono_draw();else shelf_draw();
    return 1;
}
static void sk_over(void)                   /* the visit over by a key: what waits for that */
{
    if(visit)return;
    homes_persist();
}
/* ---- the Play button hides all of Studio (D460): a press hides it or brings it back, held it is hidden until let go ---- */
enum sk_hide {SH_SHOWN,SH_HELD,SH_HIDDEN};  /* SH_HELD: since a press that is not let go yet */
#define SK_HOLD_MS 400                      /* let go later than this it was a hold */
static u32 sk_play_at;
static void sk_play(int up)
{
    if(!up){
        SK.hide=SK.hide?SH_SHOWN:SH_HELD;
        sk_play_at=api->ms();
    }else if(SK.hide==SH_HELD){
        SK.hide=api->ms()-sk_play_at<SK_HOLD_MS?SH_HIDDEN:SH_SHOWN;
        if(SK.hide)return;                  /* hidden already */
    }else return;
    sk_draw();
}
/* A key while hidden: 1 - it has brought Studio back and did nothing else. In the lists the front dial and Left, Right go on
 * through the recipes, each seen on the clear picture; not over a RAW in Play, whose picture a recipe changes at the red button only */
static int sk_hidden(omk_ev_pm_key *d)
{
    if(!SK.hide)return 0;
    if(sk_listing()&&!rs_on&&(d->key==OMK_KEY_LEFT||d->key==OMK_KEY_RIGHT||d->key==OMK_KEY_DIAL_FRONT))return 0;
    SK.hide=SH_SHOWN;
    sk_draw();
    return 1;
}
static int strip_keys_in(omk_ev_pm_key *d)
{
    int key=d->key,over=0;
    d->leave=0;
    if(key==OMK_KEY_OTHER)return 0;         /* the camera's: a half-press closes the screen */
    if(ws_commit_due&&save_free()&&!studio_apply_job)ws_commit(1);     /* on any page: the draft left before too (D165) */
    if(key==OMK_KEY_OK_UP||key==OMK_KEY_OK_HOLD||key==OMK_KEY_MENU_UP||key==OMK_KEY_DELETE_UP)return 1;
    if(key_trace)
        api->log(self,OMK_LOG_WARN,"trace: strip key %x steps %d: kind %d place %d rail %d sub %d fold %d",(u32)key,(int)d->steps,
                 sk_kind(),sk_place(),SK.rail,SK.sub,SK.fold);
    if(key==OMK_KEY_PLAY||key==OMK_KEY_PLAY_UP){sk_play(key==OMK_KEY_PLAY_UP);return 1;}
    if(sk_hidden(d))return 1;
    if(sk_busy(d)){sk_over();return 1;}
    if(sk_ack){                             /* what the screen saved is said: where OK would shoot it only clears that; any other key goes on */
        sk_ack=0;
        if(key==OMK_KEY_OK){tail=OMK_KEY_OK;style.message=0;mono.message=0;sk_draw();return 1;}
    }
    if(sk_drop)sk_drop=key==OMK_KEY_MENU&&sk_drop==2;     /* only the very next key */
    style.message=0;mono.message=0;se.message=0;view.apply_failed=0;
    strip_prepare();                        /* what can be done as it is now */
    switch(key){
    case OMK_KEY_LEFT:sk_side(-1);break;
    case OMK_KEY_RIGHT:sk_side(1);break;
    case OMK_KEY_DIAL_REAR:if(sk_listing()||SK.sub==SB_OPTIONS){if(SK.sub==SB_OPTIONS)SK.sub=SB_NONE;if(SK.adding)sk_add(0);else sk_stops((int)d->steps);}else sk_rear((int)d->steps);break;
    case OMK_KEY_DIAL_FRONT:if(SK.hide)sk_recipes((int)d->steps);else sk_turn((int)d->steps);break;
    case OMK_KEY_UP:if(SK.sub!=SB_BRING)sk_updown(-1);break;
    case OMK_KEY_DOWN:if(SK.sub!=SB_BRING)sk_updown(1);break;
    case OMK_KEY_INFO:if(SK.sub!=SB_BRING)sk_info();break;
    case OMK_KEY_REC:if(rs_on)rs_update();else ph_update();break;
    case OMK_KEY_DELETE:if(SK.sub!=SB_BRING)sk_trash();break;
    case OMK_KEY_MENU:over=sk_menu(d);break;
    case OMK_KEY_OK:over=sk_ok(d);break;
    default:return 0;
    }
    if(over||!visit){sk_over();return 1;}
    sk_draw();
    return 1;
}

/* ---- where the strip is, for the emulator's runs (omkit3/STRIP-TEST-PLAN.md): found in memory by its two magic words,
 * written after every key, touch and opening. Nothing here is read back */
enum { PB_MAGIC, PB_MAGIC2, PB_SEQ, PB_VISIT, PB_KIND, PB_PLACE, PB_RAIL, PB_FOLD, PB_SUB, PB_TOOL, PB_VIEW, PB_ROW, PB_PICK, PB_PARAM,
       PB_VALUE, PB_ITEM, PB_GRID, PB_CHOICE, PB_DIRTY, PB_SHEET, PB_LETTER, PB_CAN, PB_NOW, PB_COPIES, PB_MESSAGE, PB_FRAME, PB_BYTES,
       PB_HOME, PB_HOME_MONO, PB_PALETTE, PB_JOB, PB_HITS, PB_NHITS, PB_FILM, PB_PHOTO, PB_PHOTO_NUM,
       PB_PHOTO_SEEN, PB_ISO, PB_ISO_YOURS, PB_ADDS, PB_HIDE, PB_COUNT };
static volatile u32 strip_probe[PB_COUNT]={0x50525453u,0x31304955u};       /* "STRP" "UI01" */
static int sk_now(void);
/* The camera's ISO setting as the core task saw it last (-1 not a photo mode), and the photographer's own while a recipe's
 * is on (-1 none held) */
static void sk_iso(int now,int yours){strip_probe[PB_ISO]=(u32)now;strip_probe[PB_ISO_YOURS]=(u32)yours;}
static void sk_probe(void)
{
    volatile u32 *b=strip_probe;
    int lib_=sk_lib(),in=visit && !lib_ && !SK.more,p=in?sk_param():-1;
    const char *m=mono_visit?mono.message:style.message;
    int n;
    b[PB_VISIT]=visit;b[PB_KIND]=(u32)sk_kind();b[PB_PLACE]=(u32)sk_place();b[PB_RAIL]=(u32)SK.rail;b[PB_FOLD]=(u32)SK.fold;b[PB_SUB]=(u32)SK.sub;
    b[PB_TOOL]=(u32)sk_tool();b[PB_VIEW]=in?(u32)sk_view():0;b[PB_ROW]=in?(u32)sk_row():(u32)(sk_kind()==SK_STOCK?SK.stk?se.sel:0:SK.sub==SB_COPY?SK.copy_row:SK.set_row);
    b[PB_PICK]=in?(u32)sk_at():0;b[PB_PARAM]=(u32)p;
    b[PB_VALUE]=(u32)(sk_kind()==SK_STOCK?(SK.stk && se.open?se.now[se.sel]:0):p<0?0:p==SP_SHARE?(mono_visit?mono.share:wsd.share):mono_visit?mono.draft.v[p]:sk_colour_get(p));
    b[PB_ITEM]=(u32)sk_item();b[PB_GRID]=(u32)SK.opt;b[PB_CHOICE]=(u32)SK.choice;b[PB_DIRTY]=(u32)(mono_visit?mono.dirty:wsd.dirty);
    b[PB_SHEET]=(u32)style.sheet;b[PB_LETTER]=(u32)(mono_visit?mono.letter:style.letter);b[PB_CAN]=SK.can;b[PB_NOW]=visit && !(lib_ && sk_kind()!=SK_STOCK)?(u32)sk_now():0;
    b[PB_COPIES]=library.count|(u32)mono_lib.count<<16;b[PB_MESSAGE]=(u32)(unsigned long)m;b[PB_FRAME]=(u32)(unsigned long)frame;
    b[PB_BYTES]=frame?64+((u32)frame[12]|(u32)frame[13]<<8|(u32)frame[14]<<16|(u32)frame[15]<<24):0;
    b[PB_HOME]=(u32)style.home[0];b[PB_HOME_MONO]=(u32)style.home[1];b[PB_PALETTE]=(u32)studio_palette_now();
    b[PB_JOB]=(u32)(archive_job&0xff)|(u32)(mono_job&0xff)<<8;
    b[PB_HITS]=(u32)(unsigned long)studio_hits(&n);b[PB_NHITS]=(u32)n;b[PB_FILM]=film_on;     /* the areas a touch can land on, 52 bytes each */
    /* a photo: 1 chosen, 2 on the screen, 4 work under way, 8 a change waits for the red button, its failure from bit 8; its number; the look it is coloured with */
    b[PB_PHOTO]=(u32)ph.on|(u32)(ph.shown!=0)<<1|(u32)ph_waits()<<2|(u32)(ph.on&&ph.stale)<<3|(u32)ph_why()<<8;b[PB_PHOTO_NUM]=ph.have?ph.num:0;b[PB_PHOTO_SEEN]=ph.look_done;
    b[PB_ADDS]=(u32)imported;               /* the colour items that are Add's, before the recipes */
    b[PB_HIDE]=(u32)SK.hide;
    b[PB_SEQ]=b[PB_SEQ]+1;                  /* last: a new number, a whole record */
}

/* ---- touch: the same moves under a finger ---- */
static struct st_hit sk_held;
static int sk_near(const struct st_hit *h,int x,int y){struct recipe r;ws_shown(&wsd,&r);return strip_hsl_near(h,&r,x,y);}
enum {SH_UNDECIDED,SH_VALUE,SH_LOOSE,SH_DONE};   /* the finger: laid down; on a slider or a wheel; on neither; what it did is done */
static int sk_holding=SH_DONE,sk_x0,sk_y0,sk_far;
#define SK_SWIPE 60                         /* pixels: a finger that only trembles is no swipe */
#define SK_NUDGE 20                         /* a wheel that is not the one picked: only picked until the finger pulls this far */
static int sk_moved(int x,int y,int by){int a=x-sk_x0,b=y-sk_y0;return a>=by||a<=-by||b>=by||b<=-by;}
/* A wheel or a colour's dot under the press that is not the one picked: a tap there only picks it */
static int sk_other_wheel(const struct st_hit *h)
{
    return h->kind==HIT_WHEEL&&(SK.rail||sk_at()!=(sk_tool()==WT_COLOUR?sk_near(h,sk_x0,sk_y0):h->idx));
}
/* A grade's wheel under a finger: round its hue, by 10 degrees as the dial counts them, and out from the middle its saturation */
static void sk_wheel(const struct st_hit *h,int x,int y)
{
    struct recipe r;
    int z=h->idx,at=0,sat,by;
    if(sk_tool()==WT_COLOUR){
        sat=strip_hsl_at(h,x,y,z,&at);SK.row[0][WT_COLOUR]=0;
        if(sk_colour_get(WP_SAT+z)!=sat)sk_colour_set(WP_SAT+z,sat);
        if(sk_colour_get(WP_HUE+z)!=at)sk_colour_set(WP_HUE+z,at);
        return;
    }
    sat=strip_wheel_at(h,x,y,&at);
    SK.pick[0][WT_SPLIT]=z;SK.row[0][WT_SPLIT]=0;
    if(sk_colour_get(z>2?WP_GSAT:WP_TINT+2*z+1)!=sat)sk_colour_set(z>2?WP_GSAT:WP_TINT+2*z+1,sat);
    if(!sat)return;                         /* the middle has no direction: the hue stays */
    ws_value(&wsd,&r);
    by=at-ws_grade_deg(ws_grade_pos(&r,z))/10;
    if(by>18)by-=36;else if(by<-18)by+=36;
    if(by)ws_edit(&wsd,z>2?WP_GHUE:WP_TINT+2*z,by);
}
static void sk_value(const struct st_hit *h,int x,int y)     /* a slider or the WB grid at x, y */
{
    int t=sk_tool(),v;
    if(sk_lib()||SK.more)return;
    SK.rail=0;if(h->kind!=HIT_WHEEL)SK.row[mono_visit][t]=h->idx;
    if(h->kind==HIT_GRID){
        if(h->w<=0)return;
        int ab=(x-h->x)*(ws_hi(WP_AB)-ws_lo(WP_AB))/h->w+ws_lo(WP_AB),gm=(h->y+h->w*2/3-y)*(ws_hi(WP_GM)-ws_lo(WP_GM))/(h->w*2/3)+ws_lo(WP_GM);
        ab=sk_clamp(ab,ws_lo(WP_AB),ws_hi(WP_AB));gm=sk_clamp(gm,ws_lo(WP_GM),ws_hi(WP_GM));
        if(sk_colour_get(WP_AB)!=ab)sk_colour_set(WP_AB,ab);
        if(sk_colour_get(WP_GM)!=gm)sk_colour_set(WP_GM,gm);
        return;
    }
    if(h->kind==HIT_WHEEL){sk_wheel(h,x,y);return;}
    if(h->sector>=0)SK.pick[mono_visit][t]=h->sector;
    int p=h->p>=0&&!mono_visit?h->p:sk_param();
    if(p<0||p==SP_SHARE)return;
    v=studio_hit_value(h,x,y);
    if(mono_visit)sk_mono_set(p,v);
    else if(sk_colour_get(p)!=v)sk_colour_set(p,v);
}
/* Where the line stands, as HIT_ITEM counts its places */
static int sk_now(void)
{
    int t,row;
    if(style.sheet==SH_HOME)return style.sheet_row;
    if(SK.sub==SB_NAME)return mono_visit?mono.letter:style.letter;
    if(SK.sub==SB_DELETE||SK.sub==SB_DROP||SK.sub==SB_BRING||SK.sub==SB_SETS)return SK.choice;
    if(SK.sub==SB_COPY)return SK.copy_row?SK.copy_src[mono_visit]:SK.copy_tool[mono_visit];
    if(SK.sub==SB_SETTINGS)return SK.set_row==2?studio_palette_now():style.home[SK.set_row]<0?HOME_DEFAULT:style.home[SK.set_row];
    if(SK.sub==SB_PHOTO)return ph.on;
    if(SK.more)return 0;
    if(sk_kind()==SK_STOCK)return SK.stk==1&&se.open?se_place(&se.c[se.sel],se.now[se.sel]):lib_find(&lib,sk_item());
    t=sk_tool();row=sk_row();
    if(mono_visit)return t==MT_BASE?sk_line(row?mono.mixb:mono.base)+8:t==MT_FILTER?mono_filter_place(mono.draft.v[MC_FILTER]):
                         t==MT_TONING?mono.draft.v[MC_TONING]:t==MT_ISO?mono.draft.v[MC_ISO]:mono_effect(&mono.draft);
    switch(t){
    case WT_BASE:if(sk_view())return row?(sk_colour_get(WP_BASE_MIX)?1+sk_colour_get(WP_BASE2):0):sk_colour_get(WP_BASE);
        {int at=row?wsd.blend:wsd.base_src;if(at==WS_KEPT)at=row?-1:no_dest?-1:-2;return sk_line(at)+8;}
    case WT_WB:return row&&!sk_view()?sk_at():sk_colour_get(WP_WBMODE);
    case WT_DETAIL:return sk_colour_get(WP_GRAIN_TYPE);
    case WT_ISO:return sk_colour_get(WP_ISO);
    case WT_PARTS:return sk_at();
    default:return sk_colour_get(WP_EFFECT);
    }
}
static void sk_tap(omk_ev_pm_key *d,int x,int y)
{
    struct st_hit h;
    int t;
    if(studio_hit(x,y,&h)==HIT_NONE)return;
    if(h.kind==HIT_PICTURE){                /* the picture: the strip folded, or whole again; over the card or the actions, they go */
        if(SK.sub==SB_CARD||SK.sub==SB_OPTIONS){SK.sub=SB_NONE;return;}
        if(!SK.rail&&!SK.sub&&!style.sheet)SK.fold=!SK.fold;
        return;
    }
    if(style.sheet&&h.kind!=HIT_ITEM&&h.kind!=HIT_KEY)return;
    if((SK.sub==SB_NAME||SK.sub==SB_BRING)&&h.kind!=HIT_ITEM&&h.kind!=HIT_KEY)return;   /* a name half written, a question: OK or MENU */
    switch(h.kind){
    case HIT_RAIL:                          /* a tool: its page at once; Undo changes: picked, a second time it is done */
        t=SK.rail&&h.idx==sk_place();
        if(sk_place()?sk_go(h.idx):sk_edit(h.idx)){SK.rail=1;sk_enter(t);}
        return;
    case HIT_VIEW:
        if(!sk_place()){SK.rail=0;SK.sub=SB_NONE;if(SK.adding)sk_add(0); else sk_to_stop(h.idx);return;}
        if(!sk_lib()&&!SK.more)sk_page(h.idx);
        return;
    case HIT_SECTOR:
        SK.rail=0;
        if(sk_kind()==SK_STOCK&&SK.stk){if(se.open&&h.idx<se.n)se.sel=h.idx;}
        else if(sk_lib()){if(h.idx<lib.n){if(lib.row[h.idx]!=sk_item())library_focus(lib.row[h.idx]);else sk_info();}}   /* the one shown: its card */
        else{
            if(h.w>0&&!mono_visit&&sk_tool()==WT_COLOUR)h.idx=sk_near(&h,x,y);
            if(!mono_visit&&sk_tool()==WT_PARTS&&h.idx&&h.idx==sk_at()){int to=1+h.idx;if(sk_go(to)){SK.rail=1;sk_enter(0);}return;}     /* the one picked: its tool */
            SK.pick[mono_visit][sk_tool()]=h.idx;if(h.sector>=0)SK.row[mono_visit][sk_tool()]=h.sector;}   /* a tile or a part of it, on Detail */
        return;
    case HIT_CTL:
        SK.rail=0;
        if(SK.sub==SB_COPY)SK.copy_row=h.idx;
        else if(SK.sub==SB_SETTINGS)SK.set_row=h.idx;
        else if(sk_kind()==SK_STOCK){
            if(se.open&&h.idx<se.n)se.sel=h.idx;
        }else if(!sk_lib()&&!SK.more)SK.row[mono_visit][sk_tool()]=h.idx;
        return;
    case HIT_WHEEL:                         /* another zone's: only picked; the one picked: the colour there */
        if(sk_tool()==WT_COLOUR)h.idx=sk_near(&h,x,y);
        if(!SK.rail&&sk_at()==h.idx)sk_value(&h,x,y);else{SK.rail=0;SK.pick[0][sk_tool()]=h.idx;}
        return;
    case HIT_BAR:case HIT_GRID:sk_value(&h,x,y);return;
    case HIT_KEY:                           /* a key's sign at the foot: that key */
        if(h.idx==OMK_KEY_UP||h.idx==OMK_KEY_DOWN)sk_updown(h.idx==OMK_KEY_UP?-1:1);
        else if(h.idx==OMK_KEY_INFO)sk_info();
        else if(h.idx==OMK_KEY_REC){if(rs_on)rs_update();else ph_update();}
        else if(h.idx==OMK_KEY_OK&&rs_on)rs_use();
        else if(h.idx==OMK_KEY_DELETE)sk_trash();
        else if(h.idx==OMK_KEY_MENU&&SK.sub!=SB_BRING&&(SK.sub||style.sheet||sk_place())){u32 was=tail;sk_menu(d);tail=was;}     /* a step back, never out */
        return;
    case HIT_ACT:                           /* tapped once it is picked and named, again it is done */
        if(SK.sub==SB_OPTIONS&&SK.opt==h.idx){SK.opts=1;sk_do(so_item[h.idx]);}else{SK.sub=SB_OPTIONS;SK.opt=h.idx;}
        return;
    case HIT_HOME:if(sk_place())sk_back();return;
    case HIT_ITEM:
        t=sk_tool();
        if(style.sheet){sk_pick(h.idx-sk_now());return;}
        SK.rail=0;
        if(!SK.sub&&!mono_visit&&!sk_lib()&&!SK.more&&t==WT_PARTS){np_sync();if(h.idx<np.n&&!nav_take(sk_at(),h.idx))sk_say("This film only goes whole");return;}
        if(SK.sub==SB_PHOTO){
            ph_look_at(h.idx);
            return;
        }
        if(h.sector>=0){
            if(SK.sub==SB_COPY)SK.copy_row=h.sector;
            else if(SK.sub==SB_SETTINGS)SK.set_row=h.sector;
            else if(SK.sub==SB_NONE&&sk_kind()==SK_STOCK){
                if(!se.open||h.sector>=se.n)return;
                se.sel=h.sector;
            }else if(SK.sub==SB_NONE&&!sk_lib())SK.row[mono_visit][t]=h.sector;
        }
        if(!SK.sub&&!mono_visit&&sk_place()&&sk_kind()!=SK_STOCK&&t==WT_DETAIL)ws_edit(&wsd,WP_GRAIN_TYPE,h.idx-sk_now());     /* the arrows beside grain's type */
        else sk_pick(h.idx-sk_now());
        return;
    default:return;
    }
}
static int sk_woke;                         /* the finger that is down brought a hidden Studio back */
static int strip_touch_in(omk_ev_pm_key *d)    /* always taken: a touch here is never the camera's */
{
    int x=(int)d->x,y=(int)d->y;
    d->leave=0;
    if(!visit||cad->visit_now(self)!=visit)return 1;
    if(SK.hide){                            /* a finger brings Studio back: what it does until it is lifted is no more than that */
        SK.hide=SH_SHOWN;sk_woke=d->steps==OMK_TOUCH_PRESS;sk_holding=SH_DONE;sk_draw();return 1;
    }
    if(sk_woke&&d->steps!=OMK_TOUCH_PRESS){
        if(d->steps!=OMK_TOUCH_SLIDE)sk_woke=0;
        return 1;
    }
    sk_woke=0;
    switch((u32)d->steps){
    case OMK_TOUCH_PRESS:
        sk_x0=x;sk_y0=y;sk_far=0;sk_holding=SH_UNDECIDED;return 1;
    case OMK_TOUCH_TAP:case OMK_TOUCH_DOUBLE:
        sk_holding=SH_DONE;break;
    case OMK_TOUCH_SLIDE:
        if(sk_holding==SH_DONE)return 1;
        if(sk_moved(x,y,SK_SWIPE))sk_far=1;
        break;
    case OMK_TOUCH_LIFT:                    /* D435: the camera calls a touch a tap only when the finger never stirred; one
                                               that did, and was let go about where it went down, comes as a slide and this */
        if(sk_holding==SH_VALUE||sk_holding==SH_DONE||sk_far){sk_holding=SH_DONE;return 1;}
        sk_holding=SH_DONE;x=sk_x0;y=sk_y0;break;
    default:return 1;
    }
    if(mono_visit?mono_job==1||(archive_job==1&&archive_op==OP_BRING):archive_job==1&&archive_op!=OP_GROUPS&&!(ws_autosave&&style.page==ST_WORKSPACE))return 1;
    style.message=0;mono.message=0;sk_ack=0;
    strip_prepare();
    if((u32)d->steps==OMK_TOUCH_SLIDE){
        if(SK.sub==SB_PHOTO){               /* a photo pushed aside, as in Play: one for each finger laid down */
            if(sk_holding||(x-sk_x0<SK_SWIPE&&sk_x0-x<SK_SWIPE))return 1;
            sk_holding=SH_DONE;ph_browse(x<sk_x0?1:-1);sk_draw();return 1;
        }
        if(!sk_holding){                    /* the slider under the press is held; from anywhere else a slide is nothing */
            int k=studio_hit(sk_x0,sk_y0,&sk_held);
            int value=(k==HIT_BAR||k==HIT_GRID||k==HIT_WHEEL)&&!style.sheet&&!SK.sub;
            if(value&&!sk_moved(x,y,SK_NUDGE)&&sk_other_wheel(&sk_held))return 1;
            sk_holding=value?SH_VALUE:SH_LOOSE;
        }
        if(sk_holding==SH_LOOSE){                /* the recipes follow a finger along them */
            if(!sk_listing())return 1;
            int dx=x-sk_x0;
            if(sk_y0<290||sk_y0>430)return 1;
            if(dx>90||dx<-90){sk_recipes(dx>0?-1:1);sk_x0=x;sk_y0=y;}
            else return 1;
        }else sk_value(&sk_held,x,y);
    }else sk_tap(d,x,y);
    if(visit)sk_draw();
    return 1;
}
/* ---- a card write or an apply under way (D150): the core task ends it, the UI task takes that over (collect_job) in a key.
 * With no key after it "Saving to card" stayed on the screen, so the screen's timer is asked for a wake until it is over */
static u32 sk_waits;                        /* what was under way at the last key, touch or wake */
static u32 sk_jobs(void){return (u32)(archive_job!=0)|(u32)(mono_job!=0)<<1|(u32)(studio_apply_job!=0)<<2;}
static void sk_wait(void)
{
    sk_waits=visit?sk_jobs():0;
    if(sk_waits&&cad->visit_wake)cad->visit_wake(self,visit,1);
}
static int sk_is_saving(const char *m)      /* the line that says to wait, whoever's write it was */
{
    static const char w[]="Saving to card";
    int i=0;
    if(!m)return 0;
    while(w[i]&&m[i]==w[i])i++;
    return !w[i];
}
/* In a wake, after collect_job and mono_collect: 1 - one has ended, the frame is to be drawn again */
static int sk_ended(void)
{
    u32 now=sk_jobs();
    if(!(sk_waits&~now))return 0;
    if(!now){
        if(sk_is_saving(style.message))style.message=0;     /* a key refused for a write that gives no line of its own */
        if(sk_is_saving(mono.message))mono.message=0;
        if(ws_commit_due)ws_commit(1);      /* the save that waited for the card, on any page (D165), as a key would */
    }
    return 1;
}
/* The wake asked for while a photo is worked on or the card written: the next turn, and the frame again when what it says
 * has changed */
static int strip_wake_in(omk_ev_pm_key *d)
{
    d->leave=0;
    if(!visit||!style.strip.on)return 1;
    if(sk_ended()||ph.drawn!=ph.news)sk_draw();else ph_kick();
    return 1;
}
static int strip_key_end(int r){sk_wait();sk_probe();return r;}
static int strip_wake(omk_ev_pm_key *d){return strip_key_end(strip_wake_in(d));}
static int strip_keys(omk_ev_pm_key *d){return strip_key_end(strip_keys_in(d));}
static int strip_touch(omk_ev_pm_key *d){return strip_key_end(strip_touch_in(d));}
