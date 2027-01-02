/* The recipe file (recfile.c, studioarchive.c, mono.c): a card without one, every value there and back, a save cut short at
 * any byte, damaged, foreign and later files, and a file from a computer that lacks recipes the camera has. Host only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../shelf_state.c"
#include "../shelf_list.c"
#include "../shelfui.c"
#include "../editui.c"
#define le32 read_little32
#include "../looks.c"
#include "../recipemix.c"
#include "../groups.c"
#include "../recfile.c"
#include "../colmap.c"
#include "../film.c"
#include "../photonote.c"
#include "../studioarchive.c"
/* mono.c's Effects tab (D70) steps workspace.c's effect list: its three lookups here */
int ws_art_we(int rx) { return rx; }
int ws_we_art(int e) { return e; }
int ws_effect_count(void) { return WE_COUNT; }
#include "../mono.c"

static int failed;
#define CHECK(x) do{if(!(x)){failed=1;printf("%s:%d: %s\n",__FILE__,__LINE__,#x);}}while(0)

struct omk_file { u8 data[131072]; u32 len, pos; int there; };
#define K(n) RF_FOLDER "/DAMAGED" #n ".TXT"
static const char *const names[]={RF_FILE,RF_BAK,K(1),K(2),K(3),K(4),K(5),K(6),K(7),K(8),K(9),RF_NEW,RF_LOADED,RF_OLD,RF_OLD_BAK};
#undef K
enum { TXT, BAK, KEPT, NEW=KEPT+9, LOADED, OLD, OLDBAK, F_COUNT };
#include "starters_file.h"
static struct omk_file files[F_COUNT];
static int busy, warnings, room=-1, dead, flip=-1;  /* room: the bytes written before the power goes, -1 no end */
static omk_file *open_file(omk_mod *m,const char *name,const char *mode)
{
    (void)m;
    if(dead)return NULL;
    for(int i=0;i<F_COUNT;i++)if(!strcmp(names[i],name)){
        omk_file *f=files+i;
        if(*mode=='r' && !f->there)return NULL;
        if(*mode=='w'){
            if(!room){dead=1;return NULL;}  /* before the file is made */
            if(room>0)room--;
            f->len=0;f->there=1;
        }
        f->pos=0;return f;
    }
    return NULL;
}
static omk_file *in_open(omk_mod *m,const char *dir,const char *name){char p[64];snprintf(p,sizeof(p),"%s/%s",dir,name);return open_file(m,p,"r");}
static omk_file *in_create(omk_mod *m,const char *dir,const char *name){char p[64];snprintf(p,sizeof(p),"%s/%s",dir,name);return open_file(m,p,"w");}
static int in_remove(omk_mod *m,const char *dir,const char *name)
{
    (void)m;(void)dir;CHECK(!strcmp(name,"CAMERA.NEW"));
    if(dead||!room){dead=1;return -1;}
    if(room>0)room--;
    files[NEW].there=0;return 0;
}
static const omk_folder folder={OMK_FOLDER_VERSION,sizeof(omk_folder),0,in_open,in_create,in_remove};
static u32 read_file(omk_file *f,void *out,u32 n){
    if(n>f->len-f->pos)n=f->len-f->pos;
    memcpy(out,f->data+f->pos,n);
    if(flip>=0 && f->pos<=(u32)flip && (u32)flip<f->pos+n)((u8 *)out)[(u32)flip-f->pos]^=1;   /* one byte read back wrong */
    f->pos+=n;return n;
}
static u32 write_file(omk_file *f,const void *in,u32 n){
    if(n>sizeof(f->data)-f->pos)return 0;
    if(room>=0 && n>=(u32)room){n=(u32)room;dead=1;}
    if(room>=0)room-=(int)n;
    memcpy(f->data+f->pos,in,n);f->pos+=n;f->len=f->pos;return n;
}
static void close_file(omk_file *f){(void)f;}
static int card(void){return busy;}
static void logger(omk_mod *m,int level,const char *fmt,...){(void)m;(void)fmt;if(level==OMK_LOG_WARN)warnings++;}
static omk_api api;

static struct studio_archive lib, back, kept;
static struct mono_archive mlib, mback, mkept;

static int rnd(int lo,int hi){return lo+rand()%(hi-lo+1);}
/* Every value somewhere in its range */
static void any_copy(struct studio_copy *c,const char *name)
{
    signed char *f[2]={c->values,c->x};
    int n[2]={EV_COUNT,RX_COUNT};
    static struct recipe r;
    memset(c,0,sizeof(*c));
    snprintf(c->look.name,sizeof(c->look.name),"%s",name);
    for(int t=0;t<200;t++){
        struct studio_copy was=*c;
        int k=rnd(0,3);
        if(k==0)c->look.sat[rnd(0,11)]=(signed char)rnd(-5,5);
        else if(k==1){
            c->look.wb_on=(signed char)rnd(0,1);c->look.wb_ab=(signed char)rnd(-7,7);c->look.wb_gm=(signed char)rnd(-7,7);
            c->look.contrast=(signed char)rnd(-2,2);c->look.highlights=(signed char)rnd(-7,7);
            c->look.midtones=(signed char)rnd(-7,7);c->look.shadows=(signed char)rnd(-7,7);
        }else{
            int i=rnd(0,n[k-2]-1);
            f[k-2][i]=(signed char)rnd(-128,127);
        }
        for(int j=0;j<12;j++){c->look.hue[j]=c->values[EV_HUE+j];c->look.light[j]=c->values[EV_LIGHT+j];}
        c->look.sharpness=c->values[EV_SHARP]<-2?-2:c->values[EV_SHARP];
        if(!copy_valid(c))*c=was;
    }
    recipe_of(&r,c);copy_of(c,&r);
    CHECK(copy_valid(c));
}
static void any_mono(struct mono_look *l,const char *name)
{
    memset(l,0,sizeof(*l));
    snprintf(l->name,sizeof(l->name),"%s",name);
    for(int c=0;c<MC_COUNT;c++)l->v[c]=(signed char)rnd(mono_lo[c],mono_hi[c]);
    if(!mono_valid(l))any_mono(l,name);
}
static int same(const struct studio_archive *a,const struct mono_archive *b,const struct studio_archive *c,const struct mono_archive *d)
{
    if(a->count!=c->count||b->count!=d->count)return 0;
    for(u32 i=0;i<a->count;i++)
        if(!copy_same(&a->copies[i],&c->copies[i])||strcmp(a->copies[i].look.name,c->copies[i].look.name)||a->fav[i]!=c->fav[i]||
           a->copies[i].saved!=c->copies[i].saved||a->blends[i].on!=c->blends[i].on)return 0;
    for(u32 i=0;i<b->count;i++)
        if(memcmp(b->copies[i].v,d->copies[i].v,MC_COUNT)||strcmp(b->copies[i].name,d->copies[i].name)||
           b->copies[i].saved!=d->copies[i].saved||b->fav[MONO_PRESETS+i]!=d->fav[MONO_PRESETS+i])return 0;
    return 1;
}
static void again(int want)                 /* the camera started again */
{
    dead=0;room=-1;
    int got=recipes_read(&api,NULL,&back,&mback);
    CHECK(got==want);
}
static void text(int f,const char *t){files[f].there=1;files[f].len=(u32)strlen(t);memcpy(files[f].data,t,files[f].len);}
static void none(void){memset(files,0,sizeof(files));}

static int is_same(int f,int g){return files[f].there && files[g].there && files[f].len==files[g].len && !memcmp(files[f].data,files[g].data,files[f].len);}
static int has(int f,const char *t){files[f].data[files[f].len]=0;return files[f].there && strstr((char *)files[f].data,t)!=0;}
static int at_of(const char *name){for(u32 i=0;i<back.count;i++)if(!strcmp(back.copies[i].look.name,name))return (int)i;return -1;}
static void first(void)
{
    /* nothing on the card: no recipes, and they can be made */
    none();again(1);CHECK(!back.count && !mback.count && recipes_next()==1);
    /* a release's file: its recipes, in its order; nothing is written for that */
    text(LOADED,LOADED_TXT);again(1);
    CHECK(back.count==10 && mback.count==6 && !files[TXT].there && !files[BAK].there);
    CHECK(!strcmp(back.copies[0].look.name,"Soft Warm") && !strcmp(mback.copies[5].name,"Hard Mono"));
    for(u32 i=0;i<back.count;i++)CHECK(copy_valid(&back.copies[i]) && !back.fav[i] && back.copies[i].loaded==i+1 && !back.copies[i].changed);
    lib=back;mlib=mback;
    lib.fav[2]=1;gr_put(&lib.gr,0,GK_RECIPE,"Golden Hour");mlib.fav[MONO_PRESETS+1]=1;gr_put(&lib.gr,0,GK_MONO,"Red Filter");
    lib.copies[3].saved=recipes_next();lib.copies[3].changed=1;lib.copies[3].look.contrast=-2;
    CHECK(recipes_write(&api,NULL,&lib,&mlib) && recipes_next()==2);
    CHECK(is_same(TXT,BAK) && !files[NEW].there && !strcmp((char *)files[LOADED].data,LOADED_TXT));
    CHECK(!memcmp(files[TXT].data,"# Caduceus recipes 1, save 1\r\n",30));
    CHECK(has(TXT,"1 Caduceus Bold Colour: ") && !has(TXT,"Soft Warm: ") && has(TXT,"# End: 1 recipes"));
    again(1);CHECK(same(&lib,&mlib,&back,&mback) && recipes_next()==2 && back.copies[3].changed && back.copies[3].loaded==4);
    /* every recipe deleted is an empty list, not a new card */
    none();again(1);lib.count=mlib.count=0;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    again(1);CHECK(!back.count && !mback.count);
}
/* D463: what each file does without the other, and a loaded file put there anew */
static void two_files(void)
{
    static char t[9000];
    static struct omk_file mine;
    int i;
    none();text(LOADED,LOADED_TXT);again(1);lib=back;mlib=mback;
    any_copy(&lib.copies[2],"Golden Hour");lib.copies[2].loaded=3;lib.copies[2].changed=1;lib.copies[2].saved=1;
    any_mono(&mlib.copies[1],"Red Filter");mlib.copies[1].loaded=12;mlib.copies[1].changed=1;
    any_copy(&lib.copies[10],"My own");lib.copies[10].saved=1;lib.count=11;
    i=gr_new(&lib.gr,"Street");gr_put(&lib.gr,i,GK_RECIPE,"Golden Hour");gr_put(&lib.gr,i,GK_RECIPE,"Velvia 50");gr_put(&lib.gr,i,GK_MONO,"Hard Mono");
    gr_put(&lib.gr,GR_GONE,GK_RECIPE,"Soft Warm");gr_put(&lib.gr,GR_GONE,GK_MONO,"Neutral");
    CHECK(recipes_write(&api,NULL,&lib,&mlib));mine=files[TXT];
    again(1);CHECK(same(&lib,&mlib,&back,&mback) && back.gr.n==5 && !back.copies[10].loaded);
    /* the loaded file deleted: what was made and changed here stays, whole; the names of the others wait for it */
    files[LOADED].there=0;again(1);
    CHECK(back.count==2 && mback.count==1 && copy_same(&back.copies[0],&lib.copies[2]) && !back.copies[0].loaded && !back.copies[0].changed);
    CHECK(back.gr.n==5 && recipes_write(&api,NULL,&back,&mback));text(LOADED,LOADED_TXT);
    again(1);CHECK(same(&lib,&mlib,&back,&mback) && back.copies[2].changed && back.gr.n==5);
    /* another list in its place: what it has not, is gone from the groups; a recipe of a name the camera has stands under the camera's */
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 0\r\nCaduceus My own: %s\r\n","x");
    {static struct omk_file was;static struct studio_archive w;static struct mono_archive bw={0};
     w=(struct studio_archive){0};gr_clear(&w.gr);any_copy(&w.copies[0],"Lab one");any_copy(&w.copies[1],"My own");w.count=2;
     was=files[TXT];none();CHECK(recipes_read(&api,NULL,&back,&mback) && recipes_write(&api,NULL,&w,&bw));files[LOADED]=files[TXT];files[TXT]=was;files[BAK].there=0;
     again(1);CHECK(back.count==3 && !strcmp(back.copies[0].look.name,"Lab one") && at_of("My own")==1 && at_of("Golden Hour")==2);
     CHECK(back.copies[1].changed && copy_same(&back.copies[1],&lib.copies[10]) && !back.copies[2].loaded && back.gr.n==1);
     /* Restore: the loaded one; not when the file is another one than was read */
     files[LOADED].data[60]^=1;CHECK(!recipes_restore(&api,NULL,&back,&mback,0,1) && back.copies[1].changed);files[LOADED].data[60]^=1;
     CHECK(recipes_restore(&api,NULL,&back,&mback,0,1) && copy_same(&back.copies[1],&w.copies[1]) && !back.copies[1].changed && back.copies[1].loaded==2);
     CHECK(recipes_write(&api,NULL,&back,&mback) && !has(TXT,"My own: ") && has(TXT,"Golden Hour: "));}
    /* one name twice in the loaded file: each keeps its own, with an edit of the second */
    snprintf(t,sizeof(t),"Caduceus Soft Warm: ?o.HzCzp<bD+qCDYGn9>3m-6PSXU&zLbN<I\r\nCaduceus Soft Warm: ?o.HzCzp<bD+qCDYGn9>3m-6PSXU&zLbN<I\r\n");
    none();text(LOADED,t);again(1);CHECK(back.count==2 && !strcmp(back.copies[1].look.name,"Soft Warm 2"));
    lib=back;mlib=mback;lib.copies[1].changed=1;lib.copies[1].look.contrast=2;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    again(1);CHECK(back.count==2 && back.copies[1].changed && back.copies[1].look.contrast==2 && !back.copies[0].changed);
    CHECK(recipes_restore(&api,NULL,&back,&mback,0,1) && !strcmp(back.copies[1].look.name,"Soft Warm 2"));
    /* the camera's file deleted: as loaded, and the safety copy has no say; a save that was cut short is none of that */
    none();text(LOADED,LOADED_TXT);files[TXT]=mine;again(1);CHECK(recipes_write(&api,NULL,&back,&mback));
    files[TXT].there=0;again(1);CHECK(back.count==10 && back.gr.n==0 && !back.copies[2].changed);
    text(NEW,"x");again(1);CHECK(back.count==11 && back.copies[2].changed);
    CHECK(recipes_write(&api,NULL,&back,&mback) && !files[NEW].there && is_same(TXT,BAK));
    /* a loaded file with a line spoilt: what can be read, and the camera's can be saved */
    files[LOADED].data[60]^=1;warnings=0;again(1);CHECK(back.count==10 && warnings && back.gr.n==5);
    /* more loaded than there is room for beside the camera's: the camera's come first, and nothing of the file is touched */
    none();again(1);lib=back;mlib=mback;any_copy(&lib.copies[0],"My own");lib.count=1;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    {static char big[(STUDIO_COPIES+2)*100];int n=0;
     for(int k=0;k<STUDIO_COPIES+1;k++)n+=snprintf(big+n,sizeof(big)-(size_t)n,"Caduceus Soft Warm: ?o.HzCzp<bD+qCDYGn9>3m-6PSXU&zLbN<I\n");
     text(LOADED,big);again(1);CHECK(back.count==STUDIO_COPIES && at_of("My own")==STUDIO_COPIES-1 && recipes_write(&api,NULL,&back,&mback));}
    /* favourites and groups that come with a loaded file: taken while the camera has none of its own */
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 0\r\n# Favourites\tRecipe: Soft Warm\r\n* Caduceus Soft Warm: ?o.HzCzp<bD+qCDYGn9>3m-6PSXU&zLbN<I\r\n# End: 1 recipes\r\n");
    none();text(LOADED,t);again(1);CHECK(back.count==1 && back.fav[0] && back.gr.n==1);
    back.fav[0]=0;gr_clear(&back.gr);CHECK(recipes_write(&api,NULL,&back,&mback));again(1);CHECK(!back.fav[0] && !back.gr.n);
}
/* A card from before D463: one RECIPES.TXT in the module's folder, its safety copy beside it */
static void moving(void)
{
    static struct omk_file start[F_COUNT],old;
    none();again(1);lib=(struct studio_archive){0};gr_clear(&lib.gr);mlib=(struct mono_archive){0};
    any_copy(&lib.copies[0],"My own");any_copy(&lib.copies[1],"Golden Hour");lib.count=2;lib.copies[0].saved=3;any_mono(&mlib.copies[0],"Bw");mlib.count=1;
    lib.fav[0]=1;gr_put(&lib.gr,0,GK_RECIPE,"My own");gr_put(&lib.gr,GR_GONE,GK_FILM,"Solarised");
    CHECK(recipes_write(&api,NULL,&lib,&mlib));old=files[TXT];
    none();files[OLD]=files[OLDBAK]=old;text(LOADED,LOADED_TXT);
    /* before a save: as they were, one the release has too is the camera's version of it. Nothing is touched */
    for(int k=0;k<2;k++){again(1);CHECK(back.count==11 && mback.count==7 && at_of("Golden Hour")==2 && back.copies[2].changed && at_of("My own")==10 && back.fav[10] && back.gr.n==2);}
    CHECK(is_same(OLD,OLDBAK) && !files[TXT].there);
    lib=back;mlib=mback;memcpy(start,files,sizeof(files));
    CHECK(recipes_write(&api,NULL,&back,&mback) && is_same(TXT,BAK) && has(OLD,RF_MOVED) && has(TXT,"My own: ") && has(TXT,"Golden Hour: ") && !has(TXT,"Soft Warm: "));
    again(1);CHECK(same(&lib,&mlib,&back,&mback));
    /* after it CAMERA.TXT deleted does not bring them back */
    files[TXT].there=0;again(1);CHECK(back.count==10 && at_of("My own")<0);
    /* the power goes anywhere in that save: all of them are still there, or there again */
    for(int at=0;at<3*(int)old.len+400;at+=at%50<3?1:5){
        memcpy(files,start,sizeof(files));again(1);room=at;recipes_write(&api,NULL,&back,&mback);
        again(1);CHECK(same(&lib,&mlib,&back,&mback));
        CHECK(recipes_write(&api,NULL,&back,&mback));again(1);CHECK(same(&lib,&mlib,&back,&mback));
    }
    /* one that is as the release has it is the release's: not in the camera's file */
    none();text(LOADED,LOADED_TXT);text(OLD,LOADED_TXT);again(1);CHECK(back.count==10 && mback.count==6);for(u32 i=0;i<back.count;i++)CHECK(!back.copies[i].changed);
    CHECK(recipes_write(&api,NULL,&back,&mback) && has(TXT,"# End: 0 recipes"));
    /* only the old safety copy; a damaged file beside it, which is kept */
    none();files[OLDBAK]=old;again(1);CHECK(back.count==2 && mback.count==1);
    files[OLD]=old;files[OLD].data[old.len/2]^=1;files[OLD].len+=3;memcpy(files[OLD].data+old.len,"# x",3);again(1);CHECK(back.count==2 && recipes_damaged()==1);
    CHECK(recipes_write(&api,NULL,&back,&mback) && files[KEPT].there && has(OLD,RF_MOVED));again(1);CHECK(back.count==2 && !recipes_damaged());
    /* the file came from a computer, and the safety copy has a later recipe of the camera's: it comes along (D272) */
    none();again(1);CHECK(recipes_read(&api,NULL,&lib,&mlib));any_copy(&lib.copies[0],"Old");lib.count=1;CHECK(recipes_write(&api,NULL,&lib,&mlib));old=files[TXT];
    any_copy(&lib.copies[1],"Later");lib.copies[1].saved=recipes_next();lib.count=2;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    {struct omk_file b=files[BAK];none();files[OLD]=old;files[OLDBAK]=b;}
    again(1);CHECK(back.count==2 && at_of("Later")==1 && recipes_next()==3 && recipes_write(&api,NULL,&back,&mback));again(1);CHECK(back.count==2);
}

static void full(void)
{
    static struct studio_blend b;
    char n[LOOK_NAME+1];
    for(int round=0;round<8;round++){
        none();again(1);
        memset(&lib,0,sizeof(lib));memset(&mlib,0,sizeof(mlib));
        for(int i=0;i<STUDIO_COPIES;i++){
            snprintf(n,sizeof(n),i%2?"Study %d":"WWWWWWWWW%03d",i%1000);
            any_copy(&lib.copies[i],n);lib.copies[i].saved=(u32)(i%3?rnd(0,99999):0);lib.fav[i]=(u8)(i%7==0);
            if(i%2==0){
                any_copy(&lib.blends[i].base,"Base");any_copy(&lib.blends[i].b,"B");lib.blends[i].b.look.name[0]=0;lib.blends[i].on=1;
                lib.blends[i].share=(u8)rnd(0,100);lib.blends[i].curve_own=(u8)rnd(0,1);
                for(int j=0;j<STUDIO_ADJ;j++)lib.blends[i].adj[j]=(signed char)rnd(-10,10);
            }
        }
        for(int i=0;i<MONO_COPIES;i++){
            snprintf(n,sizeof(n),"Mo: %d",i%1000);
            any_mono(&mlib.copies[i],n);mlib.copies[i].saved=(u32)rnd(0,500);mlib.fav[MONO_PRESETS+i]=(u8)(i%5==0);
        }
        lib.count=STUDIO_COPIES;mlib.count=MONO_COPIES;
        CHECK(recipes_write(&api,NULL,&lib,&mlib));
        again(1);CHECK(same(&lib,&mlib,&back,&mback));
        for(int i=0;i<STUDIO_COPIES;i+=2){
            b=back.blends[i];
            CHECK(copy_same(&b.base,&lib.blends[i].base) && copy_same(&b.b,&lib.blends[i].b) && b.share==lib.blends[i].share);
            CHECK(!memcmp(b.adj,lib.blends[i].adj,STUDIO_ADJ) && b.curve_own==lib.blends[i].curve_own && !strcmp(b.base.look.name,"Base"));
        }
    }
    CHECK(files[TXT].len<REC_BUF);
    printf(getenv("SHOW")?"a full card: %u bytes of %u\n":"",files[TXT].len,REC_BUF);
}

/* The power goes at every byte of a save: what is read after it is the library before or after, never less, and it can be
 * saved again. Twice in a row too: the second save cut starts from what the first left */
static void cut(void)
{
    struct omk_file start[F_COUNT],mid[F_COUNT];
    int olds=0,news=0;
    none();again(1);
    lib=back;mlib=mback;for(int i=0;i<3;i++){any_copy(&lib.copies[i],i?i>1?"C":"B":"A");}any_mono(&mlib.copies[0],"D");any_mono(&mlib.copies[1],"E");lib.count=3;mlib.count=2;
    CHECK(recipes_write(&api,NULL,&lib,&mlib));
    memcpy(start,files,sizeof(files));
    kept=lib;mkept=mlib;
    kept.count=2;kept.fav[1]=1;any_copy(&kept.copies[0],"Changed");
    for(int at=0;at<2*(int)files[TXT].len+300;at+=at%50<3?1:7){
        memcpy(files,start,sizeof(files));again(1);
        CHECK(same(&lib,&mlib,&back,&mback));
        room=at;
        int ok=recipes_write(&api,NULL,&kept,&mkept);
        memcpy(mid,files,sizeof(files));
        again(1);
        int o=same(&lib,&mlib,&back,&mback),n=same(&kept,&mkept,&back,&mback);
        CHECK(o||n);CHECK(!ok||n);
        olds+=o;news+=n;
        for(int two=0;two<(int)files[TXT].len+200;two+=211){    /* the save after it, cut as well */
            memcpy(files,mid,sizeof(files));again(1);
            room=two;recipes_write(&api,NULL,&kept,&mkept);
            again(1);
            CHECK(same(&lib,&mlib,&back,&mback)||same(&kept,&mkept,&back,&mback));
        }
        memcpy(files,mid,sizeof(files));again(1);
        CHECK(recipes_write(&api,NULL,&kept,&mkept));again(1);CHECK(same(&kept,&mkept,&back,&mback));
    }
    CHECK(olds>10 && news>10);
    /* the camera goes on after a write that failed: the next save is whole */
    memcpy(files,start,sizeof(files));again(1);
    flip=100;CHECK(!recipes_write(&api,NULL,&kept,&mkept));flip=-1;
    CHECK(recipes_write(&api,NULL,&kept,&mkept));again(1);CHECK(same(&kept,&mkept,&back,&mback));
    for(int at=1;at<2*(int)files[TXT].len;at+=97){
        memcpy(files,start,sizeof(files));again(1);
        room=at;CHECK(!recipes_write(&api,NULL,&kept,&mkept) || at>(int)files[TXT].len);dead=0;room=-1;
        CHECK(recipes_write(&api,NULL,&kept,&mkept));again(1);CHECK(same(&kept,&mkept,&back,&mback));
    }
    busy=1;CHECK(!recipes_write(&api,NULL,&kept,&mkept));busy=0;
}

static const char *colour_line(int i)       /* starter i as the file has it */
{
    static char t[4][160];
    static int at;
    char *o=t[at++&3];
    const char *p=LOADED_TXT;
    for(i++;i--;)p=strchr(p,'\n')+1;
    snprintf(o,160,"%.*s",(int)strcspn(p,"\r"),p);
    return o;
}
static void foreign(void)
{
    static char t[8000];
    /* photos' recipes in a text file, no first or last line */
    none();snprintf(t,sizeof(t),"\xef\xbb\xbf%s\n\n   \n%s\n%s",colour_line(0),colour_line(1),colour_line(0));text(TXT,t);
    again(1);
    CHECK(back.count==3 && !mback.count && !strcmp(back.copies[2].look.name,"Soft War 2")==0);
    CHECK(!strcmp(back.copies[2].look.name,"Soft Warm 2") && recipes_next()==1);
    /* a line of it damaged: nothing else on the card to go by - read only, what there is */
    t[45]^=1;text(TXT,t);again(0);CHECK(back.count==2);
    /* ... with a safety copy that is whole: that */
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 7\r\n%s\r\n# End: 1 recipes\r\n",colour_line(4));text(BAK,t);
    again(1);CHECK(back.count==1 && recipes_next()==8);
    CHECK(recipes_write(&api,NULL,&back,&mback));again(1);CHECK(back.count==1 && recipes_next()==9);
    /* cut short: no last line */
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 7\r\n%s\r\n",colour_line(4));none();text(TXT,t);again(0);
    /* fewer than it says, more than it says (a line added by hand) */
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 7\r\n%s\r\n# End: 2 recipes\r\n",colour_line(4));text(TXT,t);again(0);
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 7\r\n%s\r\n%s\r\n# End: 1 recipes\r\n",colour_line(4),colour_line(5));text(TXT,t);
    again(1);CHECK(back.count==2);
    /* a later version's: read, never written */
    snprintf(t,sizeof(t),"# Caduceus recipes 2, save 7\r\n%s\r\nSomething new\r\n# End: 2 recipes\r\n",colour_line(4));none();text(TXT,t);
    again(0);CHECK(back.count==1);
    /* no text of ours: nothing, and not over it */
    none();text(TXT,"hello\n");again(0);CHECK(!back.count && !mback.count);
    /* more than there is room for: read only */
    int n=0;none();
    static char big[STUDIO_COPIES*160];
    for(int i=0;i<=STUDIO_COPIES;i++)n+=snprintf(big+n,sizeof(big)-(size_t)n,"%s\n",colour_line(4));
    text(TXT,big);again(0);CHECK(back.count==STUDIO_COPIES);
    /* the file changed under the camera: not written over */
    none();text(TXT,LOADED_TXT);again(1);lib=back;mlib=mback;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    snprintf(t,sizeof(t),"%s\n",colour_line(4));text(TXT,t);
    CHECK(!recipes_write(&api,NULL,&lib,&mlib));
}

/* D333: a CAMERA.TXT that cannot be read in full (a line spoilt by hand, one deleted) is kept under another name before
 * anything is written over it */
static int is_file(int f,const struct omk_file *w){return files[f].there && files[f].len==w->len && !memcmp(files[f].data,w->data,w->len);}
static void damaged(void)
{
    static struct omk_file good,hurt,start[F_COUNT];
    static char t[600];
    for(int how=0;how<3;how++){
        none();text(TXT,LOADED_TXT);again(1);lib=back;mlib=mback;lib.count=4;mlib.count=2;
        any_copy(&lib.blends[1].base,"Base");any_copy(&lib.blends[1].b,"B");lib.blends[1].on=1;lib.blends[1].share=50;
        CHECK(recipes_write(&api,NULL,&lib,&mlib) && recipes_damaged()==0);good=files[TXT];
        lib.blends[1].on=0;
        if(how==2){                         /* the line of what a recipe was mixed from */
            u8 *p=files[TXT].data;while(p[0]!='\n'||p[1]!='+')p++;
            p[8]^=1;
        }else{                              /* the owner's own edits: a recipe more, and a line spoilt or gone */
            u8 *p=(u8 *)memchr(files[TXT].data,'\n',files[TXT].len)+1,*e=(u8 *)memchr(p,'\n',200)+1;
            snprintf(t,sizeof(t),"%s\r\n",colour_line(6));
            if(how)p[30]^=1;
            else{memmove(p,e,files[TXT].len-(size_t)(e-files[TXT].data));files[TXT].len-=(u32)(e-p);}
            memmove(p+strlen(t),p,files[TXT].len-(size_t)(p-files[TXT].data));memcpy(p,t,strlen(t));files[TXT].len+=(u32)strlen(t);
            if(!how){files[TXT].len-=20;}   /* its end too */
        }
        hurt=files[TXT];
        again(1);CHECK(back.count==4 && mback.count==2 && !files[KEPT].there);
        CHECK(recipes_damaged()==(how==2?2:1) && !strcmp(recipes_kept_name(),"DAMAGED1.TXT"));
        memcpy(start,files,sizeof(start));
        for(int at=0;at<(int)hurt.len+3000;at+=97){     /* the power goes in that save: the file is there, or its copy */
            memcpy(files,start,sizeof(files));again(1);room=at;recipes_write(&api,NULL,&back,&mback);
            CHECK(is_file(TXT,&hurt)||is_file(KEPT,&hurt));
            again(1);CHECK(back.count==4 && mback.count==2);
            if(recipes_damaged() && is_file(KEPT,&hurt) && is_file(TXT,&hurt))CHECK(!strcmp(recipes_kept_name(),"DAMAGED1.TXT"));
        }
        memcpy(files,start,sizeof(files));again(1);
        CHECK(recipes_write(&api,NULL,&back,&mback));
        CHECK(is_file(KEPT,&hurt) && !files[KEPT+1].there && !recipes_damaged());
        again(1);CHECK(!recipes_damaged() && back.count==4);
        CHECK(recipes_write(&api,NULL,&back,&mback) && !files[KEPT+1].there);
        /* another one: beside the first. The first put back: it is kept already */
        files[TXT]=hurt;files[TXT].data[40]^=1;good=files[TXT];again(1);CHECK(!strcmp(recipes_kept_name(),"DAMAGED2.TXT"));
        CHECK(recipes_write(&api,NULL,&back,&mback) && is_file(KEPT,&hurt) && is_file(KEPT+1,&good));
        files[TXT]=hurt;again(1);CHECK(recipes_write(&api,NULL,&back,&mback) && !files[KEPT+2].there);
        /* no name left: read only */
        for(int i=0;i<9;i++){files[KEPT+i]=good;files[KEPT+i].data[60]^=(u8)(i+1);}
        files[TXT]=hurt;again(0);CHECK(back.count==4 && !recipes_write(&api,NULL,&back,&mback) && is_file(TXT,&hurt));
    }
    /* a save of ours cut short, the safety copy whole: nothing is lost, nothing to say */
    none();text(TXT,LOADED_TXT);again(1);CHECK(recipes_write(&api,NULL,&back,&mback));files[TXT].len-=100;
    again(1);CHECK(!recipes_damaged() && recipes_write(&api,NULL,&back,&mback) && !files[KEPT].there);
}

/* D330: a mode chosen is kept as its number + 1 and a Kelvin step can go right across the scale: such a mix comes back too */
static void far_mix(void)
{
    static struct studio_blend b,c;
    static u8 t[MIX_BYTES];
    any_copy(&b.base,"Base");any_copy(&b.b,"B");b.on=1;b.share=50;
    for(int p=0;p<WP_COUNT;p++)for(int way=0;way<2;way++){
        b.adj[p]=(signed char)(p==WP_ISO?RX_ISO_MAX+1:p==WP_KELVIN?(way?-1:1)*(RX_KELVIN_HI-RX_KELVIN_LO):way?-20:20);
        CHECK(blend_get(t,blend_put(&b,t),&c) && !memcmp(b.adj,c.adj,STUDIO_ADJ));
        b.adj[p]=0;
    }
}

/* A file of the camera's and what LookLab makes of it (recipe_file.h, tests/bank_test.cjs reads and writes the same two):
 * the camera's comes back as it was but for the save's number, LookLab's has its changes and the rest untouched */
#include "recipe_file.h"
static void put_lines(const char *const *l,u32 n)
{
    none();files[TXT].there=1;
    for(u32 i=0;i<n;i++)files[TXT].len+=(u32)sprintf((char *)files[TXT].data+files[TXT].len,"%s\r\n",l[i]);
}
static void sample(void)                    /* "test_archive sample": the lines of camera_file */
{
    static const char *const of[]={"Portra 400","Night @ 9","Gold","A"};
    none();lib=(struct studio_archive){0};mlib=(struct mono_archive){0};again(1);
    lib.count=mlib.count=0;memset(lib.fav,0,sizeof(lib.fav));
    for(int i=0;i<4;i++){any_copy(&lib.copies[lib.count++],i==1?"Night 9":of[i]);lib.copies[i].saved=(u32)(i==3?0:3+i);}
    lib.fav[2]=1;lib.copies[0].look.contrast=0;
    any_copy(&lib.blends[1].base,"Portra 400");any_copy(&lib.blends[1].b,"Gold");lib.blends[1].share=30;lib.blends[1].on=1;
    any_mono(&mlib.copies[mlib.count++],"Red Filter");any_mono(&mlib.copies[mlib.count++],"Bw 2");mlib.copies[1].saved=4;mlib.fav[MONO_PRESETS+1]=1;
    gr_clear(&lib.gr);                      /* D430: groups, a film off the lists, a film's recipe, an import as it came */
    gr_put(&lib.gr,0,GK_MODE,"Dramatic Tone II");gr_put(&lib.gr,0,GK_RECIPE,"Gold");gr_put(&lib.gr,0,GK_MONO,"Bw 2");
    int g=gr_new(&lib.gr,"Street");gr_put(&lib.gr,g,GK_RECIPE,"Portra 400");gr_put(&lib.gr,g,GK_FILM,"Tri-X 400");gr_new(&lib.gr,"Empty");
    gr_put(&lib.gr,GR_GONE,GK_FILM,"Solarised");gr_put(&lib.gr,GR_EDITED,GK_FILM,"Ektar 100");
    CHECK(recipes_write(&api,0,&lib,&mlib));fwrite(files[TXT].data,1,files[TXT].len,stdout);
}
#define N(a) (sizeof(a)/sizeof(a[0]))
static void lab(void)
{
    u32 a,b;
    put_lines(camera_file,N(camera_file));kept=lib;
    CHECK(recipes_read(&api,0,&lib,&mlib) && lib.count==4 && mlib.count==2 && lib.fav[2] && lib.blends[1].on && mlib.fav[MONO_PRESETS+1]);
    static struct omk_file was;was=files[TXT];
    CHECK(recipes_write(&api,0,&lib,&mlib));
    a=(u32)((u8 *)memchr(was.data,'\n',was.len)-was.data);b=(u32)((u8 *)memchr(files[TXT].data,'\n',files[TXT].len)-files[TXT].data);
    CHECK(was.len-a==files[TXT].len-b && !memcmp(was.data+a,files[TXT].data+b,was.len-a));
    back=lib;mback=mlib;
    put_lines(lab_file,N(lab_file));
    CHECK(recipes_read(&api,0,&lib,&mlib) && lib.count==4 && mlib.count==1);
    /* Portra 400 has contrast 1 and is new to the camera; Night 9 is as it was, with its mix; Gold gone; "A" as it was; one more */
    CHECK(lib.copies[0].look.contrast==1 && !lib.copies[0].saved);
    lib.copies[0].look.contrast=back.copies[0].look.contrast;CHECK(copy_same(&lib.copies[0],&back.copies[0]));
    CHECK(copy_same(&lib.copies[1],&back.copies[1]) && lib.copies[1].saved==4 && lib.blends[1].on && lib.blends[1].share==30);
    CHECK(copy_same(&lib.copies[2],&back.copies[3]) && !strcmp(lib.copies[3].look.name,"Lab"));
    CHECK(!strcmp(mlib.copies[0].name,"Bw 2") && mlib.copies[0].saved==4 && mlib.fav[MONO_PRESETS]);
}

/* Films in the file (D410): kept with every save, whole or not at all; a file without them stays one that older cards take */
#include "film_lines.h"
static u32 carried_count(void){const u8 *b;u32 n,k=0;while(film_carried(k,&b,&n))k++;return k;}
static void films_in_it(void)
{
    static char t[140000];
    char more[4000];
    none();text(TXT,LOADED_TXT);again(1);lib=back;mlib=mback;lib.count=2;mlib.count=1;
    CHECK(recipes_write(&api,NULL,&lib,&mlib) && !carried_count() && !memcmp(files[TXT].data,"# Caduceus recipes 1,",21));
    snprintf(t,sizeof(t),"# Caduceus recipes 2, save 1\r\n%s\r\n%s\r\n%s\r\n# End: 1 recipes\r\n",film_line,stock_line,film_recipes[0].line);
    text(TXT,t);again(1);CHECK(back.count==1 && carried_count()==2);
    u32 id=film_id_get(back.copies[0].x+RX_FILM);CHECK(id && film_carried_find(id) && !strcmp(film_carried_find(id)->name,"Made up"));
    lib=back;mlib=mback;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    CHECK(!memcmp(files[TXT].data,"# Caduceus recipes 2, save 2\r\n",30) && has(TXT,film_line) && !has(TXT,stock_line));     /* what a recipe is made on */
    CHECK(files[TXT].len==files[BAK].len && !memcmp(files[TXT].data,files[BAK].data,files[TXT].len));
    film_carry_none();again(1);CHECK(same(&lib,&mlib,&back,&mback) && carried_count()==1);
    lib=back;mlib=mback;
    /* a damaged film is a damaged file: the safety copy, films and all */
    char *at=strstr((char *)files[TXT].data,"# Film ");CHECK(at!=NULL);if(at)at[300]=at[300]=='a'?'b':'a';
    again(1);CHECK(recipes_damaged()==1 && same(&lib,&mlib,&back,&mback) && film_carried_find(id));
    /* more than the camera has room for: read only, as with too many recipes */
    for(char *c=t+sprintf(t,"# Caduceus recipes 2, save 1\r\n"),k=0;;k++){
        u8 code[2+FILM_PACKED+4]={0};const char *z=strrchr(film_line,' ')+1;u32 n=pn_unz85(z,(u32)strlen(z),code,sizeof(code)),sum;
        code[7]=(u8)k;sum=pn_sum("F",1,code,n);code[0]=(u8)(sum>>8);code[1]=(u8)sum;more[pn_z85(code,n,more)]=0;
        c+=sprintf(c,"# Film F: %s\r\n",more);
        if(k==FILM_CARRY){sprintf(c,"%s\r\n# End: 1 recipes\r\n",film_recipes[1].line);break;}
    }
    none();text(TXT,t);again(0);
    /* the largest file there can be still has its place in memory */
    CHECK(strlen(t)<sizeof(files[0].data));
}

static int taken(const char *n,void *ctx){for(const char **t=ctx;*t;t++)if(!strcmp(*t,n))return 1;return 0;}
int main(int argc,char **argv)
{
    char n[LOOK_NAME+1];
    const char *t[]={"Gold","Gold 2","Kodachrome64","Kodachrome 2",0};
    api.file_open=open_file;api.file_read=read_file;api.file_write=write_file;api.file_close=close_file;
    api.card_busy=card;api.log=logger;
    srand(7);rec_folder=&folder;
    if(argc>1 && !strcmp(argv[1],"sample")){sample();return failed;}
    recipe_name(n,"New",taken,t);CHECK(!strcmp(n,"New"));
    recipe_name(n,"Gold  ",taken,t);CHECK(!strcmp(n,"Gold 3"));
    recipe_name(n,"Kodachrome64",taken,t);CHECK(!strcmp(n,"Kodachrome 3"));
    static void (*const all[])(void)={first,two_files,moving,full,cut,foreign,far_mix,damaged,lab,films_in_it};
    for(int i=0;i<(int)(sizeof(all)/sizeof(*all));i++)if(argc<2 || atoi(argv[1])==i)all[i]();     /* or one of them, by its number */
    if(!failed)puts("ok");
    return failed;
}
