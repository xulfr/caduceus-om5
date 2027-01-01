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
#include "../lookbank.c"
#include "../studioarchive.c"
/* mono.c's Effects tab (D70) steps workspace.c's effect list: its three lookups here */
int ws_art_we(int rx) { return rx; }
int ws_we_art(int e) { return e; }
int ws_effect_count(void) { return WE_COUNT; }
#include "../mono.c"

static int failed;
#define CHECK(x) do{if(!(x)){failed=1;printf("%s:%d: %s\n",__FILE__,__LINE__,#x);}}while(0)

struct omk_file { u8 data[131072]; u32 len, pos; int there; };
static const char *const names[]={RF_FILE,RF_BAK,"DAMAGED1.TXT","DAMAGED2.TXT","DAMAGED3.TXT","DAMAGED4.TXT","DAMAGED5.TXT","DAMAGED6.TXT","DAMAGED7.TXT","DAMAGED8.TXT","DAMAGED9.TXT"};
enum { TXT, BAK, KEPT, F_COUNT=KEPT+9 };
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

static void first(void)
{
    none();again(1);
    CHECK(back.count==BANK_STARTERS && mback.count==MONO_PRESETS && !files[TXT].there && !files[BAK].there);
    CHECK(!strncmp(back.copies[0].look.name,"Soft Warm",9));
    for(u32 i=0;i<back.count;i++)CHECK(copy_valid(&back.copies[i]) && !back.fav[i]);
    CHECK(recipes_next()==1 && !recipes_newer(&api,NULL,&back,&mback,0));
    lib=back;mlib=mback;
    lib.fav[2]=1;mlib.fav[MONO_PRESETS+1]=1;lib.copies[3].saved=recipes_next();
    CHECK(recipes_write(&api,NULL,&lib,&mlib) && recipes_next()==2);
    CHECK(files[TXT].len==files[BAK].len && !memcmp(files[TXT].data,files[BAK].data,files[TXT].len));
    CHECK(!memcmp(files[TXT].data,"# Caduceus recipes 1, save 1\r\n",30));
    again(1);CHECK(same(&lib,&mlib,&back,&mback) && recipes_next()==2);
    /* every recipe deleted is an empty list, not a new card */
    lib.count=mlib.count=0;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    again(1);CHECK(!back.count && !mback.count);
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
    lib=back;mlib=mback;lib.count=3;mlib.count=2;
    CHECK(recipes_write(&api,NULL,&lib,&mlib));
    memcpy(start,files,sizeof(files));
    kept=lib;mkept=mlib;
    kept.count=2;kept.fav[1]=1;any_copy(&kept.copies[0],"Changed");
    for(int at=0;at<2*(int)files[TXT].len+100;at+=at%50<3?1:7){
        memcpy(files,start,sizeof(files));again(1);
        CHECK(same(&lib,&mlib,&back,&mback));
        room=at;
        int ok=recipes_write(&api,NULL,&kept,&mkept);
        memcpy(mid,files,sizeof(files));
        again(1);
        int o=same(&lib,&mlib,&back,&mback),n=same(&kept,&mkept,&back,&mback);
        CHECK(o||n);CHECK(!ok||n);
        olds+=o;news+=n;
        CHECK(!recipes_newer(&api,NULL,&back,&mback,0)||o);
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
    snprintf(o,160,"%s",starters[i]);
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
    /* empty, or no text of ours: the starters, not over it */
    none();text(TXT,"hello\n");again(0);CHECK(back.count==BANK_STARTERS);
    /* more than there is room for: read only */
    int n=0;none();
    static char big[STUDIO_COPIES*160];
    for(int i=0;i<=STUDIO_COPIES;i++)n+=snprintf(big+n,sizeof(big)-(size_t)n,"%s\n",colour_line(4));
    text(TXT,big);again(0);CHECK(back.count==STUDIO_COPIES);
    /* the file changed under the camera: not written over */
    none();again(1);lib=back;mlib=mback;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    snprintf(t,sizeof(t),"%s\n",colour_line(4));text(TXT,t);
    CHECK(!recipes_write(&api,NULL,&lib,&mlib));
}

/* A file made from save 2 comes back after the camera has saved more */
static void computer(void)
{
    static struct omk_file pc;
    for(int answer=0;answer<4;answer++){
        none();again(1);lib=back;mlib=mback;lib.count=2;mlib.count=1;
        CHECK(recipes_write(&api,NULL,&lib,&mlib) && recipes_write(&api,NULL,&lib,&mlib));
        pc=files[TXT];
        any_copy(&lib.copies[2],"New one");lib.copies[2].saved=recipes_next();lib.count=3;
        CHECK(recipes_write(&api,NULL,&lib,&mlib));
        any_copy(&lib.copies[0],"Portra 400");lib.copies[0].saved=recipes_next();   /* changed in the camera */
        any_mono(&mlib.copies[1],"New mono");mlib.copies[1].saved=recipes_next();mlib.count=2;
        CHECK(recipes_write(&api,NULL,&lib,&mlib));
        files[TXT]=pc;
        again(1);
        CHECK(back.count==2 && mback.count==1 && recipes_newer(&api,NULL,&back,&mback,0)==3 && back.count==2);
        kept=back;mkept=mback;
        if(answer==3){                      /* no answer: asked again */
            again(1);CHECK(recipes_newer(&api,NULL,&back,&mback,0)==3);
            continue;
        }
        if(answer)CHECK(recipes_newer(&api,NULL,&back,&mback,1)==3 && back.count==4 && mback.count==2);
        else CHECK(!recipes_newer(&api,NULL,&back,&mback,-1) && back.count==2 && mback.count==1);
        if(answer==2){                      /* the power goes in the save: the recipes are still there, one way or the other */
            struct omk_file s[F_COUNT];
            struct studio_archive a=back;struct mono_archive b=mback;
            memcpy(s,files,sizeof(s));
            for(int at=0;at<2*(int)files[BAK].len+60;at+=13){
                memcpy(files,s,sizeof(s));again(1);recipes_newer(&api,NULL,&back,&mback,0);
                a=back;b=mback;recipes_newer(&api,NULL,&a,&b,1);
                room=at;recipes_write(&api,NULL,&a,&b);
                again(1);
                int left=recipes_newer(&api,NULL,&back,&mback,0);
                CHECK((back.count==4 && mback.count==2) || (left==3 && back.count==2) || same(&lib,&mlib,&back,&mback));
            }
            continue;
        }
        CHECK(recipes_write(&api,NULL,&back,&mback));
        again(1);
        CHECK(!recipes_newer(&api,NULL,&back,&mback,0));
        CHECK(back.count==(answer?4u:2u) && mback.count==(answer?2u:1u) && recipes_next()==(answer?6u:4u));
        if(answer)CHECK(!strcmp(back.copies[3].look.name,"New one")||!strcmp(back.copies[2].look.name,"Portra 400 2"));
    }
    /* the same file put back untouched: no question */
    none();again(1);lib=back;mlib=mback;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    again(1);CHECK(!recipes_newer(&api,NULL,&back,&mback,0));
}

/* D333: a RECIPES.TXT that cannot be read in full (a line spoilt by hand, one deleted) is kept under another name before
 * anything is written over it */
static int is_file(int f,const struct omk_file *w){return files[f].there && files[f].len==w->len && !memcmp(files[f].data,w->data,w->len);}
static void damaged(void)
{
    static struct omk_file good,hurt,start[F_COUNT];
    static char t[600];
    for(int how=0;how<3;how++){
        none();again(1);lib=back;mlib=mback;lib.count=4;mlib.count=2;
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
    none();again(1);CHECK(recipes_write(&api,NULL,&back,&mback));files[TXT].len-=100;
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

/* D331: "Add N newer recipes?" stands while something else is saved, and after a restart: they are lost by an answer only */
static void unanswered(void)
{
    static struct omk_file pc,mid[F_COUNT];
    for(int answer=-1;answer<2;answer+=2){
        none();again(1);lib=back;mlib=mback;lib.count=2;mlib.count=1;
        CHECK(recipes_write(&api,NULL,&lib,&mlib));
        pc=files[TXT];
        any_copy(&lib.copies[2],"New one");lib.copies[2].saved=recipes_next();lib.count=3;
        CHECK(recipes_write(&api,NULL,&lib,&mlib));
        files[TXT]=pc;again(1);
        CHECK(recipes_newer(&api,NULL,&back,&mback,0)==1);
        lib=back;mlib=mback;
        for(int k=0;k<3;k++){               /* saves before the answer, the camera off and on after the second */
            any_mono(&mlib.copies[1+k],k?k>1?"Third":"Second":"First");mlib.copies[1+k].saved=recipes_next();mlib.count=(u32)(2+k);
            if(k==1){flip=100;CHECK(!recipes_write(&api,NULL,&lib,&mlib));flip=-1;}
            CHECK(recipes_write(&api,NULL,&lib,&mlib));
            if(k!=1)continue;
            memcpy(mid,files,sizeof(mid));
            again(1);CHECK(same(&lib,&mlib,&back,&mback));CHECK(recipes_newer(&api,NULL,&back,&mback,0)==1);
        }
        kept=lib;mkept=mlib;
        CHECK(recipes_newer(&api,NULL,&kept,&mkept,answer)==(answer>0) && kept.count==(answer>0?3u:2u) && mkept.count==4);
        CHECK(recipes_write(&api,NULL,&kept,&mkept));
        CHECK(files[TXT].len==files[BAK].len && !memcmp(files[TXT].data,files[BAK].data,files[TXT].len));
        again(1);CHECK(same(&kept,&mkept,&back,&mback) && !recipes_newer(&api,NULL,&back,&mback,0));
        /* an answer whose save failed is none: the next save keeps them */
        memcpy(files,mid,sizeof(mid));again(1);CHECK(recipes_newer(&api,NULL,&back,&mback,0)==1);
        kept=back;mkept=mback;recipes_newer(&api,NULL,&kept,&mkept,answer);
        busy=1;CHECK(!recipes_write(&api,NULL,&kept,&mkept));busy=0;
        CHECK(recipes_write(&api,NULL,&back,&mback));
        again(1);CHECK(recipes_newer(&api,NULL,&back,&mback,0)==1);
    }
    /* not room for all of them: nothing is added, and they stay */
    none();again(1);lib=back;mlib=mback;lib.count=1;
    CHECK(recipes_write(&api,NULL,&lib,&mlib));
    for(int i=1;i<STUDIO_COPIES;i++){char n[LOOK_NAME+1];snprintf(n,sizeof(n),"Lab %d",i%1000);lib.copies[i]=lib.copies[0];snprintf(lib.copies[i].look.name,LOOK_NAME+1,"%s",n);}
    lib.count=STUDIO_COPIES-1;CHECK(recipes_write(&api,NULL,&lib,&mlib));pc=files[TXT];
    lib.count=1;
    for(int i=1;i<3;i++){any_copy(&lib.copies[i],i>1?"New two":"New one");lib.copies[i].saved=recipes_next();lib.count++;}
    CHECK(recipes_write(&api,NULL,&lib,&mlib));
    files[TXT]=pc;again(1);CHECK(recipes_newer(&api,NULL,&back,&mback,0)==2);
    kept=back;mkept=mback;CHECK(recipes_newer(&api,NULL,&kept,&mkept,1)==-1);
    back.count--;CHECK(recipes_write(&api,NULL,&back,&mback));        /* one deleted: room for both */
    again(1);CHECK(recipes_newer(&api,NULL,&back,&mback,0)==2);
    CHECK(recipes_newer(&api,NULL,&back,&mback,1)==2 && back.count==STUDIO_COPIES && recipes_write(&api,NULL,&back,&mback));
    again(1);CHECK(back.count==STUDIO_COPIES && !recipes_newer(&api,NULL,&back,&mback,0));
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
    lib.came[lib.came_n++]=lib.copies[0];lib.came[0].look.contrast=-2;lib.came[0].saved=0;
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

static void new_card(void)                  /* "test_archive starters": the file that Studio's own recipes make */
{
    none();again(1);lib=back;mlib=mback;
    CHECK(recipes_write(&api,0,&lib,&mlib));fwrite(files[TXT].data,1,files[TXT].len,stdout);
}
/* Films in the file (D410): kept with every save, whole or not at all; a file without them stays one that older cards take */
#include "film_lines.h"
static u32 carried_count(void){const u8 *b;u32 n,k=0;while(film_carried(k,&b,&n))k++;return k;}
static void films_in_it(void)
{
    static char t[140000];
    char more[4000];
    none();again(1);lib=back;mlib=mback;lib.count=2;mlib.count=1;
    CHECK(recipes_write(&api,NULL,&lib,&mlib) && !carried_count() && !memcmp(files[TXT].data,"# Caduceus recipes 1,",21));
    snprintf(t,sizeof(t),"# Caduceus recipes 2, save 1\r\n%s\r\n%s\r\n%s\r\n# End: 1 recipes\r\n",film_line,stock_line,film_recipes[0].line);
    text(TXT,t);again(1);CHECK(back.count==1 && carried_count()==2);
    u32 id=film_id_get(back.copies[0].x+RX_FILM);CHECK(id && film_carried_find(id) && !strcmp(film_carried_find(id)->name,"Made up"));
    lib=back;mlib=mback;CHECK(recipes_write(&api,NULL,&lib,&mlib));
    CHECK(!memcmp(files[TXT].data,"# Caduceus recipes 2, save 2\r\n",30) && strstr((char *)files[TXT].data,film_line) && strstr((char *)files[TXT].data,stock_line));
    CHECK(files[TXT].len==files[BAK].len && !memcmp(files[TXT].data,files[BAK].data,files[TXT].len));
    film_carry_none();again(1);CHECK(same(&lib,&mlib,&back,&mback) && carried_count()==2);
    /* a later save without films from a computer: the camera's newer recipe brings its film back with it */
    any_copy(&lib.copies[1],"On it");film_id_put(lib.copies[1].x+RX_FILM,id);lib.copies[1].saved=recipes_next();lib.count=2;
    CHECK(recipes_write(&api,NULL,&lib,&mlib));
    snprintf(t,sizeof(t),"# Caduceus recipes 1, save 2\r\n%s\r\n# End: 1 recipes\r\n",film_recipes[1].line);text(TXT,t);
    again(1);CHECK(!carried_count());
    CHECK(recipes_newer(&api,NULL,&back,&mback,0)==1 && !carried_count());
    CHECK(recipes_newer(&api,NULL,&back,&mback,1)==1 && film_carried_find(id));
    CHECK(recipes_write(&api,NULL,&back,&mback));lib=back;mlib=mback;again(1);CHECK(same(&lib,&mlib,&back,&mback) && film_carried_find(id));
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
    srand(7);
    if(argc>1 && !strcmp(argv[1],"sample")){sample();return failed;}
    if(argc>1 && !strcmp(argv[1],"starters")){new_card();return failed;}
    recipe_name(n,"New",taken,t);CHECK(!strcmp(n,"New"));
    recipe_name(n,"Gold  ",taken,t);CHECK(!strcmp(n,"Gold 3"));
    recipe_name(n,"Kodachrome64",taken,t);CHECK(!strcmp(n,"Kodachrome 3"));
    first();full();cut();foreign();computer();far_mix();damaged();unanswered();lab();films_in_it();
    if(!failed)puts("ok");
    return failed;
}
