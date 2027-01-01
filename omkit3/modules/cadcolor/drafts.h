/* Changes that a failed card write left unsaved (omkit3/DECISIONS.md D188): part of cadcolor.c, the strip's alone. A recipe opened
 * over such a draft puts it aside here; opened again, its own recipe is the draft as it was left, and leaving it saves it.
 * By list index, which a delete moves. The UI task's (keys, and collect_job and mono_collect, which keys and wakes call) */
#define DRAFTS 8                            /* past that the oldest goes, with a line in the log */
static struct {
    int n;                                  /* the oldest first */
    struct aside{
        unsigned id,gen;                    /* ws_id, ws_gen as it was put aside: its save may still be under way (D164) */
        int to;                             /* ws_dest (D450) */
        char name[LOOK_NAME+1];             /* ws_named */
        struct ws_draft d;
    } at[DRAFTS];
} aside;
static struct {int n;struct mono_ui at[DRAFTS];} mono_aside;
static char ws_named[LOOK_NAME+1];          /* the name the draft not saved yet is to have (a copy: name_after), "" its own */

static int named_as(const char *a,const char *b)        /* a, padded or not, is b */
{
    int j=0,k;
    for(;j<LOOK_NAME&&a[j]&&a[j]==b[j];j++)
        ;
    for(k=j;k<LOOK_NAME&&a[k]==' ';k++)
        ;
    for(;j<LOOK_NAME&&b[j]==' ';j++)
        ;
    return (k==LOOK_NAME||!a[k])&&(j==LOOK_NAME||!b[j]);
}
static void aside_drop(int i)
{
    aside.n--;
    for(;i<aside.n;i++)aside.at[i]=aside.at[i+1];
}
/* The workspace's draft, about to be replaced: put aside if it has changes */
static void ws_aside(void)
{
    struct aside *a;
    if(!style.strip.on||!wsd.dirty||rs_on)return;
    for(int i=aside.n-1;i>=0;i--)if(wsd.src>=0&&aside.at[i].d.src==wsd.src)aside_drop(i);
    if(aside.n==DRAFTS){api->log(self,OMK_LOG_WARN,"studio: %u recipes not saved: the oldest is dropped",DRAFTS);aside_drop(0);}
    a=&aside.at[aside.n++];
    a->id=ws_id;a->gen=ws_gen;a->to=ws_dest;a->d=wsd;
    for(int j=0;j<=LOOK_NAME;j++)a->name[j]=ws_named[j];
    wsd.dirty=0;ws_commit_due=0;
}
/* The draft put aside of list index src (-1 a new recipe), over the recipe just opened: 1 - there was one */
static int ws_again(int src)
{
    int i=aside.n-1;
    while(i>=0&&aside.at[i].d.src!=src)i--;
    if(i<0||rs_on)return 0;
    wsd=aside.at[i].d;ws_id=ws_seen_id=aside.at[i].id;ws_dest=aside.at[i].to;ws_gen++;    /* seen: shown, not changed, here */
    for(int j=0;j<=LOOK_NAME;j++)ws_named[j]=aside.at[i].name[j];
    aside_drop(i);
    for(i=imported;src<0&&i<nlooks;i++)if(named_as(ws_named,shelf_names[i]))ws_named[0]=0;     /* taken since: an automatic one */
    style.message="Not saved";
    return 1;
}
/* A save has ended well: of a draft put aside since it was queued. at: the new recipe's index, -1 the save was in place */
static void aside_saved(unsigned id,unsigned gen,int at)
{
    for(int i=0;i<aside.n;i++)if(aside.at[i].id==id){
        if(at>=0)aside.at[i].d.src=at;
        if(aside.at[i].gen==gen)aside_drop(i);
        return;
    }
}
static int index_after(int i,int gone,int none){return i==gone?none:i>gone?i-1:i;}
static void aside_deleted(int gone)
{
    for(int i=aside.n-1;i>=0;i--){
        struct ws_draft *d=&aside.at[i].d;
        if(d->src==gone){aside_drop(i);continue;}
        d->src=index_after(d->src,gone,-1);
        d->base_src=index_after(d->base_src,gone,WS_KEPT);      /* the values are the draft's own */
        d->blend=index_after(d->blend,gone,WS_KEPT);
    }
}

/* ---- black and white: mono_resume is the last one left, which the next visit opens by itself ---- */
static void mono_aside_drop(int i)
{
    mono_aside.n--;
    for(;i<mono_aside.n;i++)mono_aside.at[i]=mono_aside.at[i+1];
}
/* ui is the one to go on with (keep: mono_keep's values); the one before it is put aside if it was not saved */
static void mono_leave_for(const struct mono_ui *ui,int keep)
{
    if(style.strip.on&&mono_keep&&mono_resume.dirty&&(mono_resume.source<0||mono_resume.source!=ui->source)){
        for(int i=mono_aside.n-1;i>=0;i--)if(mono_resume.source>=0&&mono_aside.at[i].source==mono_resume.source)mono_aside_drop(i);
        if(mono_aside.n==DRAFTS){api->log(self,OMK_LOG_WARN,"studio: %u mono recipes not saved: the oldest is dropped",DRAFTS);mono_aside_drop(0);}
        mono_aside.at[mono_aside.n++]=mono_resume;
    }
    mono_resume=*ui;mono_keep=keep;
}
/* The mono editor just opened on list index i (-1 new): on what was left of it unsaved. 1 - there was something */
static int mono_again(int i)
{
    int slot=mono.slot,k=mono_aside.n-1;
    if(rs_on)return 0;
    if(mono_keep&&mono_resume.dirty&&mono_resume.source==i){mono=mono_resume;mono_keep=0;}
    else{
        while(k>=0&&mono_aside.at[k].source!=i)k--;
        if(k<0)return 0;
        mono=mono_aside.at[k];mono_aside_drop(k);
    }
    mono.slot=slot;mono.page=MP_EDITOR;mono.renaming=0;mono.count=MONO_PRESETS+(int)mono_lib.count;
    for(k=MONO_PRESETS;i<0&&k<mono.count;k++)if(named_as(mono.name,mono_names[k])){mono_new_name(&mono,&mono_lib);break;}     /* taken since */
    mono.message="Not saved";
    return 1;
}
static void mono_ui_deleted(struct mono_ui *u,int gone)
{
    u->source=index_after(u->source,gone,-1);u->editing=index_after(u->editing,gone,-1);
    u->base=index_after(u->base,gone,0);u->mixb=index_after(u->mixb,gone,-1);
    u->cursor=index_after(u->cursor,gone,0);u->count=MONO_PRESETS+(int)mono_lib.count;
}
static void mono_aside_deleted(int gone)
{
    for(int i=mono_aside.n-1;i>=0;i--){
        if(mono_aside.at[i].source==gone)mono_aside_drop(i);else mono_ui_deleted(&mono_aside.at[i],gone);
    }
    if(!mono_keep)return;
    if(mono_resume.source==gone)mono_keep=0;else mono_ui_deleted(&mono_resume,gone);
}
