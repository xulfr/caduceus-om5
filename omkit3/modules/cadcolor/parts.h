/* A recipe's parts on the strip (omkit3/DECISIONS.md D434): what each is from, and taking one from another film or recipe; part of cadcolor.c.
 * Base's first page shows them. A part taken from a film whose part is the recipe's too stays the film's own tables, else it comes as
 * sliders (ff_take); one that no slider can give is not taken and passed over (Solarised's) */
static const signed char np_tools[NP_COUNT][2]={{-1,-1},{WT_WB,-1},{WT_TONE,-1},{WT_COLOUR,WT_MIX},{WT_SPLIT,-1},{WT_DETAIL,WT_FX}};
static const u8 np_film[NP_COUNT]={FILM_P_ALL,0,FILM_P_TONE,FILM_P_COLOUR|FILM_P_SAT|FILM_P_SHIFTS,0,0};
static struct {
    int n;
    short src[1+FILM_MAX+STUDIO_COPIES];    /* what a part can be from: 0 nothing (-1), then items: films and imports from A to Z, your recipes */
    int from[NP_COUNT];                     /* by part, its place in src; -1 none of them */
    short took[NP_COUNT];                   /* the source taken last, + 1, and the recipe as it was then: while it still is that */
    struct recipe as[NP_COUNT];
} np;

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
    for(int i=imported;id && i<nlooks;i++)if(nav_state(i)&IT_IMPORT && film_id_get(copy_x[i-imported]+RX_FILM)==id)return i;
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
static void np_sync(void)                   /* before a frame of the page, and before a step */
{
    static struct recipe v;
    np.n=1;np.src[0]=-1;
    for(int i=bank_n;i<nlooks && np.n<(int)(sizeof(np.src)/sizeof(np.src[0]));i++)if(colour_film[i]==LF_FILM){
        np.src[np.n++]=(short)i;
        for(int k=np.n-1;k>1 && lib_order_of(np.src[k-1],np.src[k])>0;k--){short t=np.src[k];np.src[k]=np.src[k-1];np.src[k-1]=t;}
    }
    for(int i=imported;i<nlooks && np.n<(int)(sizeof(np.src)/sizeof(np.src[0]));i++)if(colour_film[i]==LF_NONE)np.src[np.n++]=(short)i;
    ws_value(&wsd,&v);
    for(int p=0;p<NP_COUNT;p++)np.from[p]=np_find(p,&v);
    for(int p=1,all=np.from[1];np.from[0]<0 && np.from[p]==all;)if(++p==NP_COUNT){np.from[0]=all;break;}    /* each of them from one */
}
static const char *np_name(int s){return s<1 || s>=np.n?"None":shelf_names[np.src[s]];}
static int nav_take(int part,int s)         /* s -1: as the recipe was opened. 0 - no slider gives it */
{
    static struct recipe r;
    static struct ws_draft was;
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
static void nav_step(int part,int steps)
{
    static struct recipe v;
    int at,to,dir=steps<0?-1:1;
    np_sync();
    at=np.from[part];
    if(at<0){                               /* edited: first to what it starts from */
        ws_value(&wsd,&v);
        at=np_place(np_film_item(film_id_get(v.x+RX_FILM)));
        if(at<0)at=0;
        to=at;
    }else to=sk_clamp(at+steps,0,np.n-1);
    for(;to>=0 && to<np.n;to+=dir){
        if(to==at && np.from[part]>=0)return;
        if(nav_take(part,to)){
            if(to!=at+steps && np.from[part]>=0 && to!=0 && to!=np.n-1)sk_say("Passed over: a film that only goes whole");
            return;
        }
    }
    sk_say("This film only goes whole");
}
static void nav_fresh(void){for(int i=0;i<NP_COUNT;i++)np.took[i]=0;}
