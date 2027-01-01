/* Studio's groups, films and imports in the lists (omkit3/DECISIONS.md D430 to D433): part of cadcolor.c, the strip's alone. The groups
 * are names (groups.h) in library.gr, saved with the recipes; here a name is an item of the lists and back.
 *
 * A film is listed with the recipes. Edited, a recipe of the film's own name is made, as an edit of a film always was (D290), but it stands
 * in the film's place (GR_EDITED): one entry, with Restore, which takes that recipe away again. A recipe that brought its film (an
 * import) is changed itself; as it came is kept beside it (studio_archive.came) the first time. A film can be taken off the lists (GR_GONE) */
enum { IT_OWN, IT_CAME, IT_CHANGED, IT_IMPORT = 4 };    /* nav_state: a recipe of the photographer's, as it came, changed since; + 4 an import */
enum { NK_COLOUR, NK_MONO, NK_ART, NK_STOCK, NK_COUNT };    /* the dial's stops after the groups */
#define NAV_NONE 0x7fff                     /* no item */
#define NAV_MODE 0x7ffe                     /* a mode of the camera's, not looked up */
static int grp_naming;                      /* a name is being written for: 1 + the group; 1 + library.gr.sets a new one */
static int grp_last[GR_SETS+NK_COUNT];      /* by group, then by list: 1 + the item it was left on (below 0 as it is), 0 none */
static int grp_from;                        /* Add was opened from it */
static struct groups grp_was;               /* before the save under way: back to it when the card refuses */
static const char *grp_said;                /* what is said when it is over */
static int del_to=NAV_NONE;                 /* where the lists go once the recipe being deleted is gone; -100 its group is empty then */
static const char *del_said;
static u8 colour_film[LOOK_MAX+FILM_MAX+STUDIO_COPIES];     /* lib_film_row */
static short copy_film[STUDIO_COPIES];      /* the film whose place a recipe stands in, -1 none */

static int film_named(const char *name)
{
    for(int k=0;k<film_looks;k++)if(same_name(films[k].name,name))return k;
    return -1;
}
/* The film a recipe stands for, -1 none: its name, and made on it or known as an edit of it (which may have another's parts by now) */
static int film_of(const struct studio_archive *a,const struct studio_copy *c)
{
    int k=style.strip.on?film_named(c->look.name):-1;
    return k>=0 && (film_id_get(c->x+RX_FILM)==films[k].id || gr_find(&a->gr,GR_EDITED,GK_FILM,films[k].name)>=0)?k:-1;
}
static int copy_brought(const struct studio_copy *c){return film_carried_find(film_id_get(c->x+RX_FILM))!=0;}
static int nav_state(int it)
{
    if(film_at(it)>=0)return IT_CAME;
    if(it<imported || it>=nlooks)return IT_OWN;
    const struct studio_copy *c=&library.copies[it-imported];
    if(copy_film[it-imported]>=0)return IT_CHANGED;
    int at=came_find(&library,c->look.name);
    if(at>=0)return (copy_same(c,&library.came[at])?IT_CAME:IT_CHANGED)|IT_IMPORT;
    return !c->saved && copy_brought(c)?IT_CAME|IT_IMPORT:IT_OWN;
}
/* The favourites' marks follow the first group: RECIPES.TXT has them on the recipe's line */
static void fav_sync(struct studio_archive *a)
{
    if(!style.strip.on)return;
    for(u32 i=0;i<a->count;i++){
        const char *n=a->copies[i].look.name;
        a->fav[i]=(u8)(gr_find(&a->gr,0,GK_RECIPE,n)>=0 || (film_of(a,&a->copies[i])>=0 && gr_find(&a->gr,0,GK_FILM,n)>=0));
    }
}
static void mono_fav_sync(struct mono_archive *m,const struct groups *g)
{
    if(!style.strip.on)return;
    for(u32 i=0;i<m->count;i++)m->fav[MONO_PRESETS+i]=(u8)(gr_find(g,0,GK_MONO,m->copies[i].name)>=0);
}
/* An item as a group holds it: its kind and name; -1 - nothing for a group */
static int nav_kind(int it,const char **name)
{
    *name="";
    if(LR_IS_MODE(it)){
        const char *n=LR_MODE_INDEX(it)<stocks?lib_mode_name(stock_mode[LR_MODE_INDEX(it)]):0;
        if(n)*name=n;
        return n?GK_MODE:-1;
    }
    if(it<bank_n || it>=nlooks+MONO_PRESETS+(int)mono_lib.count || (it>=nlooks && it<nlooks+MONO_PRESETS))return -1;
    *name=it<nlooks?shelf_names[it]:mono_names[it-nlooks];
    return it>=nlooks?GK_MONO:it<imported || copy_film[it-imported]>=0?GK_FILM:GK_RECIPE;
}
static const char *nav_name(int it){const char *n;if(nav_kind(it,&n)<0 && it>=0 && it<nlooks)n=shelf_names[it];return n;}
static int nav_find(int kind,const char *name,int look)     /* look 0: a mode is not looked for (the firmware is asked about them, R4-12) */
{
    int k;
    switch(kind){
    case GK_FILM:
        if((k=film_named(name))<0 || colour_film[bank_n+k]==LF_GONE)return NAV_NONE;
        for(u32 i=0;i<library.count;i++)if(copy_film[i]==k)return imported+(int)i;
        return bank_n+k;
    case GK_RECIPE:for(u32 i=0;i<library.count;i++)if(same_name(library.copies[i].look.name,name))return imported+(int)i;return NAV_NONE;
    case GK_MONO:for(u32 i=0;i<mono_lib.count;i++)if(same_name(mono_lib.copies[i].name,name))return nlooks+MONO_PRESETS+(int)i;return NAV_NONE;
    default:
        if(rs_on || lib_raw)return NAV_NONE;
        if(!look)return NAV_MODE;
        stock_scan();
        for(k=0;k<stocks;k++){
            const char *n=lib_mode_name(stock_mode[k]);
            int j=0;
            while(n && n[j] && n[j]==name[j])j++;
            if(n && n[j]==name[j] && !stock_hidden[k])return LR_MODE(k);
        }
        return NAV_NONE;
    }
}
static int grp_items(int set,short *out)
{
    int n=0;
    for(int i=0;i<library.gr.n;i++)if(library.gr.at[i].set==set){
        int it=nav_find(library.gr.at[i].kind,library.gr.at[i].name,1);
        if(it!=NAV_NONE)out[n++]=(short)it;
    }
    return n;
}
static int nav_in(int it,int set)           /* 1 - it is in the group; set -1: in any */
{
    const char *name;
    int kind=nav_kind(it,&name);
    for(int s=set<0?0:set;kind>=0 && s<(set<0?library.gr.sets:set+1);s++)
        if(gr_find(&library.gr,s,kind,name)>=0 || (kind==GK_FILM && it>=imported && gr_find(&library.gr,s,GK_RECIPE,name)>=0))return 1;
    return 0;
}
/* The dial's stops: the groups, then Colour, Mono, Art, Stock */
static int nav_stop(void)
{
    int it=mono_visit?(mono_item>=0?nlooks+mono_item:mono_item):style.lib_item,t=lib_tab_of(it,imported,nlooks);
    return grp_open?grp_open-1:library.gr.sets+(t==LT_ART?NK_ART:t==LT_STOCK?NK_STOCK:t==LT_MONO?NK_MONO:NK_COLOUR);
}
static int nav_stop_any(int to)             /* 1 - there is something at it: an empty group is no stop */
{
    int k=to-library.gr.sets;
    if(k>=0)return k==NK_ART?!lib_no_art && !lib_raw:k==NK_STOCK?!lib_raw:k<NK_COUNT;
    for(int i=0;i<library.gr.n;i++)
        if(library.gr.at[i].set==to && nav_find(library.gr.at[i].kind,library.gr.at[i].name,0)!=NAV_NONE)return 1;
    return 0;
}
/* After the library or the films have changed: what each colour item is, for the lists */
static void nav_sync(void)
{
    for(int i=0;i<imported;i++){
        int k=film_at(i);
        colour_film[i]=(u8)(k<0?LF_NONE:gr_find(&library.gr,GR_GONE,GK_FILM,films[k].name)>=0?LF_GONE:LF_FILM);
        colour_bw[i]=(u8)(k>=0 && films[k].mono);
    }
    for(u32 i=0;i<library.count;i++){
        int k=film_of(&library,&library.copies[i]);
        copy_film[i]=(short)k;
        if(k>=0)colour_film[bank_n+k]=LF_EDITED;
    }
    for(u32 i=0;i<library.count;i++)colour_film[imported+i]=nav_state(imported+(int)i)?LF_FILM:LF_NONE;
    lib_film_row=style.strip.on?colour_film:0;
    lib_name_of=nav_name;
    if(grp_open>library.gr.sets)grp_open=0;
}
/* What a save of the library changes beside the recipe itself (queue_library) */
static void nav_came(struct studio_archive *a,int c)        /* recipe c is about to be changed: as it came, if it is an import that never was */
{
    const struct studio_copy *o=&library.copies[c];
    if(style.strip.on && !o->saved && copy_brought(o) && came_find(a,o->look.name)<0 && a->came_n<FILM_CARRY)a->came[a->came_n++]=*o;
}
static void nav_deleted(struct studio_archive *a,int c)
{
    const char *name=library.copies[c].look.name;
    int at=came_find(a,name);
    if(film_of(a,&library.copies[c])>=0){gr_out(&a->gr,GR_EDITED,GK_FILM,name);return;}     /* the film is back, in its groups too */
    gr_forget(&a->gr,GK_RECIPE,name);
    for(u32 i=(u32)at;at>=0 && i+1<a->came_n;i++)a->came[i]=a->came[i+1];
    a->came_n-=at>=0;
}
static void nav_renamed(struct studio_archive *a,const char *was,const char *now)
{
    int at=came_find(a,was);
    if(at>=0)for(int j=0;j<=LOOK_NAME;j++)a->came[at].look.name[j]=now[j];
    gr_rename(&a->gr,GK_RECIPE,was,now);
}
static void queue_library(int op);
static void sync_copies(void);
/* The groups as in g, on the card. 1 - under way, and the lists have them already; 0 - refused (a message says why) */
static int grp_save(const struct groups *g,const char *said)
{
    const char **m=mono_visit?&mono.message:&style.message;
    if(rs_on)return 0;
    style.message=0;
    if(!archive_writable)*m="Recipes read only";
    else if(!save_free())*m="Saving to card - try again";
    else{
        grp_was=library.gr;library.gr=*g;fav_sync(&library);mono_fav_sync(&mono_lib,&library.gr);
        grp_said=said;
        queue_library(OP_GROUPS);
        if(mono_visit)mono.message=style.message;
        if(archive_job==1){sync_copies();return 1;}
        library.gr=grp_was;fav_sync(&library);mono_fav_sync(&mono_lib,&library.gr);
    }
    return 0;
}
