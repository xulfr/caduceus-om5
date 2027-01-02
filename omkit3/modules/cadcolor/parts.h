/* A recipe's parts on the strip (omkit3/DECISIONS.md D434): what each is from, and taking one from another film or recipe; part of cadcolor.c.
 * Base's first page shows them. A part taken from a film whose part is the recipe's too stays the film's own tables, else it comes as
 * sliders (ff_take); one that no slider can give is not taken (Solarised's).
 * Base is a tile a part (D462): OK, the front dial or a finger on one opens the recipes it can come from (SB_PART), each on the picture as it is
 * passed; OK keeps it, MENU puts back what was there. The ISO is a number, not a recipe's: there the same screen has the numbers */
static const signed char np_tools[NP_COUNT][2]={{-1,-1},{WT_WB,-1},{WT_TONE,-1},{WT_COLOUR,WT_MIX},{WT_SPLIT,-1},{WT_DETAIL,WT_FX},{WT_ISO,-1}};
static const u8 np_film[NP_COUNT]={FILM_P_ALL,0,FILM_P_TONE,FILM_P_COLOUR|FILM_P_SAT|FILM_P_SHIFTS,0,0,0};
static const u8 np_mono[MC_COUNT]={NP_COLOUR,NP_COLOUR,NP_COLOUR,NP_FINISH,NP_TONE,NP_FINISH,NP_FINISH,NP_TONE,NP_TONE,NP_TONE,
    NP_FINISH,NP_FINISH,NP_FINISH,NP_FINISH,NP_FINISH,NP_FINISH,NP_FINISH,NP_ISO};       /* by enum mono_control */
#define NP_SRC (1+FILM_MAX+(STUDIO_COPIES>MONO_COPIES?STUDIO_COPIES:MONO_COPIES))
static struct {
    int n;
    short src[NP_SRC];                      /* what a part can be from: 0 nothing (-1), then items: your recipes, films and imports from A to Z */
    int from[NP_COUNT];                     /* by part, its place in src; -1 none of them */
    short took[NP_COUNT];                   /* the source taken last, + 1, and the recipe as it was then: while it still is that */
    struct recipe as[NP_COUNT];
    /* SB_PART */
    int part,stop,bad;                      /* the part; the group the list is of, library.gr.sets all; 1 - the film shown only goes whole */
    unsigned any;                           /* the groups with something in them */
    int item,at,vis_n;                      /* what the keys are on: an item, NP_KEPT, NP_NOTHING; its place in vis */
    short vis[1+NP_SRC];                    /* NP_KEPT as it was, 0 nothing, places in src */
    struct ws_draft was;                    /* the recipe as it was */
    struct mono_look mono_was;
    int mono_dirty;
} np;
#define NP_KEPT (-1)
#define NP_NOTHING (-2)
static void sk_mono_set(int c,int v);
static int sk_at(void);

static int np_part_same(int part,const struct recipe *a,const struct recipe *b)
{
    int mask=np_film[part],pa=film_id_get(a->x+RX_FILM)?a->x[RX_PARTS]&mask:mask,pb=film_id_get(b->x+RX_FILM)?b->x[RX_PARTS]&mask:mask;
    if(!part){
        for(int p=1;p<NP_COUNT;p++)if(!np_part_same(p,a,b))return 0;
        return 1;
    }
    if(pa!=pb || (pa!=mask && film_id_get(a->x+RX_FILM)!=film_id_get(b->x+RX_FILM)))return 0;
    for(int i=0;i<2;i++)if(np_tools[part][i]>=0 && !ws_same(np_tools[part][i],a,b))return 0;
    return 1;
}
static void np_recipe(int s,struct recipe *r){if(s<1)neutral(r);else resolve(np.src[s],r);}
static int np_place(int item){for(int s=1;s<np.n;s++)if(np.src[s]==item)return s;return -1;}
static int np_film_item(u32 id)             /* the film or the import with this id, -1 */
{
    for(int k=0;id && k<film_looks;k++)if(films[k].id==id)return nav_find(GK_FILM,films[k].name,0);
    for(int i=imported;id && i<nlooks;i++)if(colour_film[i]==LF_FILM && copy_film[i-imported]<0 && film_id_get(copy_x[i-imported]+RX_FILM)==id)return i;
    return -1;
}
static int np_find(int part,const struct recipe *v)
{
    static struct recipe r;
    int c[4],id=0,all=-1;
    u32 film=film_id_get(v->x+RX_FILM),one;
    if(np.took[part] && np.took[part]<=np.n && np_part_same(part,v,&np.as[part]))return np.took[part]-1;
    c[0]=np_place(np_film_item(film));c[1]=0;c[2]=wsd.src>=0?np_place(wsd.src):-1;c[3]=wsd.base_src>=0?np_place(wsd.base_src):-1;
    for(int i=0;i<4;i++)if(c[i]>=0){np_recipe(c[i],&r);if(np_part_same(part,v,&r))return c[i];}
    if(!part || !np_film[part])return -1;
    for(int p=1;p<=FILM_P_SHIFTS;p<<=1)if(np_film[part]&p){     /* another film's, as sliders */
        int k=ff_source(v,p,&one)==FF_FILM?(int)one:0;
        if(!k || (all>=0 && k!=id))return -1;
        id=k;all=1;
    }
    return np_place(np_film_item((u32)id));
}
/* A mono recipe's part from source s: its controls */
static int np_mono_of(int s,int c){return s<1?mono_neutral_of(c):mono_at(&mono_lib,np.src[s]-nlooks)->v[c];}
static int np_mono_find(int part)
{
    int c[3];
    c[0]=np.took[part]-1;c[1]=mono.source>=0?np_place(nlooks+mono.source):-1;c[2]=0;
    for(int i=0;i<3;i++)if(c[i]>=0 && c[i]<np.n){
        int same=1;
        for(int k=0;k<MC_COUNT;k++)if((!part || np_mono[k]==part) && mono.draft.v[k]!=np_mono_of(c[i],k))same=0;
        if(same)return c[i];
    }
    return -1;
}
static void np_sync(void)                   /* before a frame of the page, and before a step */
{
    static struct recipe v;
    int from;
    np.n=1;np.src[0]=-1;
    if(mono_visit){
        for(int i=MONO_PRESETS;i<mono.count;i++)if(!nav_gone(nlooks+i))np.src[np.n++]=(short)(nlooks+i);
        for(int p=0;p<NP_COUNT;p++)np.from[p]=np_mono_find(p);
        return;
    }
    for(int i=imported;i<nlooks && np.n<NP_SRC;i++)if(colour_film[i]==LF_NONE)np.src[np.n++]=(short)i;
    from=np.n;
    for(int i=bank_n;i<nlooks && np.n<NP_SRC;i++)if(colour_film[i]==LF_FILM){
        np.src[np.n++]=(short)i;
        for(int k=np.n-1;k>from && lib_order_of(np.src[k-1],np.src[k])>0;k--){short t=np.src[k];np.src[k]=np.src[k-1];np.src[k-1]=t;}
    }
    ws_value(&wsd,&v);
    for(int p=0;p<NP_COUNT;p++)np.from[p]=np_find(p,&v);
    for(int p=1,all=np.from[1];np.from[0]<0 && np.from[p]==all;)if(++p==NP_COUNT){np.from[0]=all;break;}    /* each of them from one */
}
static int np_item(int s){return s<1 || s>=np.n?-1:np.src[s];}
static const char *np_name(int s){int it=np_item(s);return it<0?"None":it<nlooks?shelf_names[it]:mono_names[it-nlooks];}
static int nav_take(int part,int s)         /* s -1: as the recipe was opened. 0 - no slider gives it */
{
    static struct recipe r;
    static struct ws_draft was;
    if(mono_visit){
        for(int k=0;k<MC_COUNT;k++)if(!part || np_mono[k]==part)sk_mono_set(k,s<0?sk_mfirst.draft.v[k]:np_mono_of(s,k));
        np.took[part]=(short)(s+1);
        return 1;
    }
    was=wsd;
    if(s<0)ws_value(&sk_first,&r);else np_recipe(s,&r);
    if(!part){
        int src=wsd.src;
        if(s<0)wsd=sk_first;
        else{
            wsd.base=r;wsd.base_src=s?np.src[s]:WS_NEUTRAL;wsd.blend=WS_OFF;wsd.curve_own=0;
            for(int p=0;p<WP_COUNT;p++)wsd.adj[p]=0;
        }
        wsd.src=src;
    }
    for(int p=1;part && p<=FILM_P_SHIFTS;p<<=1)if(np_film[part]&p && !ws_part_take(&wsd,&r,p)){wsd=was;return 0;}
    if(part==NP_GRADE)ws_part_take(&wsd,&r,FF_GRADING);
    else if(part && !np_film[part])for(int i=0;i<2;i++)if(np_tools[part][i]>=0)ws_paste(&wsd,np_tools[part][i],&r);
    wsd.dirty=1;
    ws_value(&wsd,&r);
    for(int p=part?part:0;p<(part?part+1:NP_COUNT);p++){np.took[p]=(short)(s+1);np.as[p]=r;}
    np.took[0]=(short)(part?0:s+1);
    return 1;
}
/* ---- SB_PART: the recipes a part can come from ---- */
static int np_part(void){return np_row[mono_visit][sk_at()];}
static void np_list(void)                   /* the sources of the group, or all of them, and the place the keys are on */
{
    np_sync();
    if(np.stop>library.gr.sets)np.stop=library.gr.sets;
    np.vis_n=np.at=0;
    np.vis[np.vis_n++]=NP_KEPT;np.vis[np.vis_n++]=0;
    for(int s=1;s<np.n;s++)if(np.stop==library.gr.sets || nav_in(np.src[s],np.stop))np.vis[np.vis_n++]=(short)s;
    if(np.item==NP_NOTHING)np.at=1;
    for(int i=2;i<np.vis_n && np.item>=0;i++)if(np.src[np.vis[i]]==np.item)np.at=i;
}
static void np_back(void)                   /* the recipe as it was; what a save has made of it since stays */
{
    if(mono_visit){mono.draft=np.mono_was;mono.dirty=np.mono_dirty;return;}
    int src=wsd.src;
    wsd=np.was;wsd.src=src;
}
static void np_open(void)
{
    int from;
    if(!mono_visit)ws_commit(1);
    np_sync();
    np.part=np_part();np.was=wsd;np.mono_was=mono.draft;np.mono_dirty=mono.dirty;
    np.stop=library.gr.sets;np.any=0;np.bad=0;
    for(int g=0;g<library.gr.sets;g++)for(int s=1;s<np.n && !(np.any>>g&1);s++)np.any|=(unsigned)nav_in(np.src[s],g)<<g;
    from=np.from[np.part];
    np.item=from<0?NP_KEPT:from?np.src[from]:NP_NOTHING;
    SK.sub=SB_PART;SK.rail=SK.fold=0;
    np_list();
}
static void np_to(int at)                   /* to a place of the list: seen at once */
{
    at=sk_clamp(at,0,np.vis_n-1);
    int s=np.vis[at];
    np_back();
    np.at=at;np.bad=0;
    np.item=s<0?NP_KEPT:s?np.src[s]:NP_NOTHING;
    if(s>=0 && !nav_take(np.part,s)){np.bad=1;sk_say("This film only goes whole");}
}
static void np_turn(int steps)              /* Left, Right, the front dial */
{
    if(!steps)return;
    if(np.part==NP_ISO){if(mono_visit)sk_mono_set(MC_ISO,mono.draft.v[MC_ISO]+steps);else ws_edit(&wsd,WP_ISO,steps);return;}
    np_list();
    if(sk_clamp(np.at+steps,0,np.vis_n-1)!=np.at)np_to(np.at+steps);
}
static void np_group(int to)                /* another list: it opens on what is picked, if it has that, else on its first */
{
    if(np.part==NP_ISO || to==np.stop)return;
    np.stop=to;np_list();
    if(!np.at && np.item>=0 && np.vis_n>2)np_to(2);
}
static void np_stops(int steps)             /* the rear dial: round the groups and all */
{
    int n=library.gr.sets+1,at=np.stop,dir=steps<0?-1:1;
    if(np.part==NP_ISO){np_turn(steps);return;}
    for(;steps;steps-=dir)do at=(at+n+dir)%n;while(at<n-1 && !(np.any>>at&1));
    np_group(at);
}
static void np_done(int keep)               /* back to Base */
{
    if(keep && np.bad){sk_say("This film only goes whole");return;}
    if(!keep)np_back();
    SK.sub=SB_NONE;np.bad=0;
    if(!mono_visit){preview_follow();ws_commit(1);}
}
static void nav_fresh(void){for(int i=0;i<NP_COUNT;i++)np.took[i]=0;}
