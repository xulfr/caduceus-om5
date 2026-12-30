/* The recipe archive (recfile.c, studioarchive.c, mono.c): first saves, a long library, the RAM ceiling,
 * torn and refused writes, records from a later version. Host only */
#define STUDIO_COPIES 300                   /* the format holds more than the module's ceiling: 300 round-trip here */
#define MONO_COPIES 300
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "../shelf_state.c"
#include "../shelf_list.c"
#include "../shelfui.c"
#include "../editui.c"
#define le32 read_little32
#include "../looks.c"
#include "../recipemix.c"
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
#include "mix_vectors.h"

static int failed;
#define CHECK(x) do{if(!(x)){failed=1;printf("%s:%d: %s\n",__FILE__,__LINE__,#x);}}while(0)

struct omk_file { u8 data[40000]; u32 len, pos; };
static const char *const names[]={"STUDIO.BIN","STUDY2A.DAT","STUDY2B.DAT","MONO2A.DAT","MONO2B.DAT"};
enum { F_BANK, F_V2A, F_V2B, F_M2A, F_M2B, F_COUNT };
static struct omk_file files[F_COUNT];
static int busy, short_write, warnings, opens, reads, flip;
static omk_file *open_file(omk_mod *m,const char *name,const char *mode)
{
    (void)m;
    for(int i=0;i<F_COUNT;i++)if(!strcmp(names[i],name)){
        omk_file *f=files+i;
        if(*mode=='r' && !f->len)return NULL;
        if(*mode=='w')f->len=0;
        f->pos=0;opens++;return f;
    }
    return NULL;
}
static u32 read_file(omk_file *f,void *out,u32 n){
    if(n>f->len-f->pos)n=f->len-f->pos;
    memcpy(out,f->data+f->pos,n);
    if(flip && f->pos<=(u32)flip && (u32)flip<f->pos+n)((u8 *)out)[(u32)flip-f->pos]^=1;   /* one byte read back wrong */
    f->pos+=n;reads++;return n;
}
static u32 write_file(omk_file *f,const void *in,u32 n){
    if(n>sizeof(f->data)-f->pos)return 0;
    if(short_write)n/=2;                    /* the card full, or power lost mid-write */
    memcpy(f->data+f->pos,in,n);f->pos+=n;f->len=f->pos;return n;
}
static void close_file(omk_file *f){(void)f;}
static int card(void){return busy;}
static void logger(omk_mod *m,int level,const char *fmt,...){(void)m;(void)fmt;if(level==OMK_LOG_WARN)warnings++;}

static struct studio_copy copy_named(const char *name,int seed)
{
    struct studio_copy c;
    memset(&c,0,sizeof(c));
    snprintf(c.look.name,sizeof(c.look.name),"%s",name);
    for(int i=0;i<12;i++){c.look.sat[i]=(signed char)((seed+i)%11-5);c.look.hue[i]=c.values[EV_HUE+i]=(signed char)((seed*3+i)%15-7);}
    c.look.wb_ab=(signed char)(seed%15-7);c.values[EV_SHARP]=c.look.sharpness=(signed char)(seed%5-2);
    for(int i=0;i<12;i++)c.look.light[i]=c.values[EV_LIGHT+i]=0;
    return c;
}
static struct studio_archive lib, back;
static struct mono_archive mlib, mback;

static void first_save(const omk_api *api,u32 bank)
{
    /* Nothing on the card: an empty library, writable. The first save is generation 1 (STUDY2B.DAT), the next 2 (A) */
    CHECK(studio_read(api,NULL,bank,&lib)==1 && lib.generation==0 && lib.count==0 && lib.home==-1);
    lib.copies[0]=copy_named("Portra 01",1);lib.copies[1]=copy_named("Portra 02",2);lib.count=2;
    lib.fav[0]=1;lib.fav[LOOK_MAX+1]=1;lib.home=1;
    CHECK(studio_write(api,NULL,&lib) && lib.generation==1 && files[F_V2B].len && !files[F_V2A].len);
    CHECK(studio_write(api,NULL,&lib) && lib.generation==2 && files[F_V2A].len);
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==2 && back.home==1 && back.crc==lib.crc);
    CHECK(back.count==2 && back.fav[0] && back.fav[LOOK_MAX+1] && !back.fav[LOOK_MAX]);
    CHECK(!memcmp(back.copies,lib.copies,2*sizeof(lib.copies[0])));
    /* Another bank: the built-in favourites are cleared, the copies stay */
    CHECK(studio_read(api,NULL,bank^1,&back)==1 && !back.fav[0] && back.fav[LOOK_MAX+1] && back.bank==(bank^1));
    /* Mono: the same */
    CHECK(mono_read(api,NULL,&mlib)==1 && mlib.count==0 && mlib.home==-1);
    snprintf(mlib.copies[0].name,sizeof(mlib.copies[0].name),"Mono 01");mlib.copies[0].v[MC_FILTER]=4;
    mlib.count=1;mlib.fav[MONO_PRESETS]=1;mlib.home=2;
    CHECK(mono_write(api,NULL,&mlib) && mlib.generation==1 && files[F_M2B].len);
    CHECK(mono_write(api,NULL,&mlib) && mlib.generation==2 && files[F_M2A].len);
    CHECK(mono_read(api,NULL,&mback)==1 && mback.home==2 && mback.fav[MONO_PRESETS] && mback.copies[0].v[MC_FILTER]==4);
}

static void long_library(const omk_api *api,u32 bank)
{
    /* 300 copies round-trip, favourites on every seventh */
    for(u32 i=0;i<300;i++){
        char name[LOOK_NAME+1];snprintf(name,sizeof(name),"Study %02u",i+1);    /* automatic names count on past 99 */
        lib.copies[i]=copy_named(name,(int)i);lib.fav[LOOK_MAX+i]=(u8)(i%7==0);
    }
    lib.count=300;
    CHECK(studio_write(api,NULL,&lib) && lib.generation==3 && files[F_V2B].len==REC_SIZE(300,COPY_BYTES));
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.count==300 && back.generation==3);
    CHECK(!memcmp(back.copies,lib.copies,300*sizeof(lib.copies[0])) && !memcmp(back.fav,lib.fav,sizeof(lib.fav)));
    CHECK(!strcmp(back.copies[299].look.name,"Study 300"));
    for(u32 i=0;i<300;i++){
        char name[LOOK_NAME+1];snprintf(name,sizeof(name),"Mono %02u",i+1);
        memset(&mlib.copies[i],0,sizeof(mlib.copies[i]));
        snprintf(mlib.copies[i].name,sizeof(mlib.copies[i].name),"%s",name);
        mlib.copies[i].v[MC_GRAIN]=(signed char)(i%4);mlib.fav[MONO_PRESETS+i]=(u8)(i%5==0);
    }
    mlib.count=300;
    {   /* the next automatic mono name past 99: Mono 99 and Mono 100 are taken, Mono 101 is free */
        struct mono_ui ui;memset(&ui,0,sizeof(ui));
        struct mono_archive *a=&mback;*a=mlib;a->count=100;
        mono_edit_from(&ui,a,-1);CHECK(!strncmp(ui.name,"Mono 101    ",LOOK_NAME));
    }
    CHECK(mono_write(api,NULL,&mlib) && mono_read(api,NULL,&mback)==1 && mback.count==300);
    CHECK(!memcmp(mback.copies,mlib.copies,300*sizeof(mlib.copies[0])) && !memcmp(mback.fav,mlib.fav,sizeof(mlib.fav)));
}

/* D190: a library read opens each of its two files once, whichever is the newer; a save is read back 4 KB at a time, and a
 * byte that comes back wrong anywhere refuses it */
static void card_reads(const omk_api *api)
{
    struct omk_file kept[F_COUNT];
    u32 at[]={1,255,256,4095,4096,4097,0};
    memcpy(kept,files,sizeof(files));
    for(int i=0;i<2;i++){                   /* the newer in B, then in A */
        CHECK(mono_write(api,NULL,&mlib));
        opens=0;CHECK(mono_read(api,NULL,&mback)==1 && opens==2 && mback.generation==mlib.generation && mback.crc==mlib.crc);
        CHECK(!memcmp(mback.copies,mlib.copies,300*sizeof(mlib.copies[0])));
    }
    int newer=mlib.generation&1?F_M2B:F_M2A;
    files[newer].data[100]^=1;              /* the newer torn: the older one, still in two opens */
    opens=0;CHECK(mono_read(api,NULL,&mback)==1 && opens==2 && mback.generation==mlib.generation-1);
    files[F_M2A+F_M2B-newer].data[100]^=1;
    CHECK(!mono_read(api,NULL,&mback) && !mback.count && !mback.generation && mback.home==-1);
    memcpy(files,kept,sizeof(files));
    u32 n=files[newer].len;
    static u8 file[sizeof(files[0].data)];memcpy(file,files[newer].data,n);
    CHECK(n>4097);
    reads=0;CHECK(rec_store(api,NULL,"MONO2A.DAT",file,n) && reads==(int)(n+4095)/4096+1);
    at[6]=n-1;
    for(int i=0;i<7;i++){flip=(int)at[i];CHECK(!rec_store(api,NULL,"MONO2A.DAT",file,n));flip=0;}
    CHECK(rec_store(api,NULL,"MONO2A.DAT",file,n));
    memcpy(files,kept,sizeof(files));CHECK(mono_read(api,NULL,&mlib)==1);
}
static void refusals(const omk_api *api,u32 bank)
{
    struct omk_file kept[F_COUNT];
    memcpy(kept,files,sizeof(files));
    /* The card full or power lost while writing generation 4: refused; generation 3 still reads */
    lib.count=10;
    short_write=1;CHECK(!studio_write(api,NULL,&lib));short_write=0;
    CHECK(lib.generation==3 && studio_read(api,NULL,bank,&back)==1 && back.generation==3 && back.count==300);
    memcpy(files,kept,sizeof(files));
    /* A card busy, or one written elsewhere meanwhile (generation differs): nothing is written */
    busy=1;CHECK(!studio_write(api,NULL,&lib));busy=0;
    lib.generation=2;CHECK(!studio_write(api,NULL,&lib) && !memcmp(files,kept,sizeof(files)));lib.generation=3;
    /* A record from a later version: longer payload (a field appended) reads; an unknown flag or kind does not */
    struct rec_head h={7,bank,1,0,0,-1,REC_COLOUR,REC_VERSION_MIN};
    u8 *b=files[F_V2B].data;u32 at=rec_open(b,&h),crc;
    u8 longer[COPY_BYTES+6];  /* a section this reader does not know: tag 9, two bytes */
    struct studio_copy c=copy_named("Later",9);
    memcpy(longer,&c,COPY_BYTES);memcpy(longer+COPY_BYTES,"\x09\x00\x02\x00\x5a\x5a",6);
    CHECK(rec_put(b,sizeof(files[0].data),&at,longer,sizeof(longer),REC_FAV,REC_COLOUR));
    files[F_V2B].len=rec_close(b,at,&crc);
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==7 && back.count==1 && back.fav[LOOK_MAX]);
    CHECK(!strcmp(back.copies[0].look.name,"Later"));
    b[REC_HEAD+3]=0x80;rf_put32(b+files[F_V2B].len-4,looks_crc32(b,files[F_V2B].len-4));
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==2);  /* B unreadable: A (generation 2) */
    /* Both slots unreadable: read only, an empty library shown, nothing written */
    files[F_V2A].data[40]^=1;warnings=0;
    CHECK(studio_read(api,NULL,bank,&back)==0 && back.count==0 && warnings==1);
    memcpy(kept,files,sizeof(files));
    CHECK(!studio_write(api,NULL,&back) && !memcmp(files,kept,sizeof(files)));
}

static void blends(const omk_api *api,u32 bank)
{
    /* A recipe saved from a blend keeps its base (unnamed: Neutral), B, amount and adjustments; a plain one has none */
    memset(files,0,sizeof(files));
    memcpy(files[F_BANK].data,"bank",4);files[F_BANK].len=4;
    memset(&lib,0,sizeof(lib));lib.home=-1;lib.bank=bank;
    lib.copies[0]=copy_named("Mix 01",4);lib.copies[1]=copy_named("Plain",5);lib.count=2;
    struct studio_blend *b=&lib.blends[0];
    b->on=1;b->share=30;b->base=copy_named("x",1);b->base.look.name[0]=0;b->b=copy_named("Portra 01",2);
    b->adj[0]=3;b->adj[STUDIO_ADJ_V1-1]=-2;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].len==REC_SIZE(2,COPY_BYTES)+4+BLEND_BYTES);
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.blends[0].on && !back.blends[1].on);
    CHECK(!memcmp(&back.blends[0],b,sizeof(*b)) && !strcmp(back.blends[0].b.look.name,"Portra 01"));
    /* Malformed blends: the generation is unreadable (read only), never half read */
    u8 *p=files[F_V2B].data+REC_HEAD+REC_ENTRY+COPY_BYTES;
    struct omk_file good=files[F_V2B];
    const u32 at[]={2*COPY_BYTES+4,3,1};  /* the amount over 100; a section past the record; byte 1 set */
    const u8 bad[]={101,0xff,1};
    for(int i=0;i<3;i++){
        files[F_V2B]=good;p[at[i]]=bad[i];
        rf_put32(files[F_V2B].data+good.len-4,looks_crc32(files[F_V2B].data,good.len-4));
        warnings=0;CHECK(studio_read(api,NULL,bank,&back)==0 && back.count==0 && warnings==1);
    }
    files[F_V2B]=good;
}

/* Recipe format v2: the fields round-trip (a plain recipe and a blend's four parts), the file is version 3 only while a
 * recipe has one, a later format's extra fields are skipped, a malformed section or value is refused */
static void format_v2(const omk_api *api,u32 bank)
{
    memset(files,0,sizeof(files));
    memcpy(files[F_BANK].data,"bank",4);files[F_BANK].len=4;
    memset(&lib,0,sizeof(lib));lib.home=-1;lib.bank=bank;
    lib.copies[0]=copy_named("Plain",1);lib.copies[1]=copy_named("Mix",2);lib.count=2;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].data[4]==2);   /* no v2 fields: version 2, as before */
    const signed char x[RX_COUNT]={RXW_KELVIN,-12,3,-1,2,5,0,-2};
    memcpy(lib.copies[0].x,x,RX_COUNT);
    struct studio_blend *b=&lib.blends[1];
    b->on=1;b->share=60;b->base=copy_named("A",3);b->b=copy_named("B",4);
    b->b.x[RX_GLOW]=4;b->adj[WP_WBMODE]=RXW_DAYLIGHT+1;b->adj[WP_HALATION+2]=-2;b->adj[3]=1;
    b->b.x[RX_GRAIN]=1;b->b.x[RX_GRAIN_TYPE]=9;b->adj[WP_GRAIN_TYPE]=5+1;   /* round 21: the tile, kept */
    lib.copies[0].x[RX_RGB+4]=-7;b->b.x[RX_RGB+13]=5;b->adj[WP_RGB+1]=2;   /* the R G B curves, kept */
    lib.copies[0].x[RX_BORDER]=-3;b->b.x[RX_BORDER]=5;b->adj[WP_BORDER]=-2;   /* the border, kept */
    CHECK(studio_write(api,NULL,&lib) && files[F_V2A].data[4]==3);
    u32 plain=REC_HEAD+REC_ENTRY+COPY_BYTES+4+2+RX_COUNT;
    CHECK(files[F_V2A].len==plain+REC_ENTRY+COPY_BYTES+4+BLEND_BYTES+4+2+4*RX_COUNT+4);
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==2);
    CHECK(!memcmp(back.copies,lib.copies,2*sizeof(lib.copies[0])) && !memcmp(&back.blends[1],b,sizeof(*b)));
    CHECK(back.copies[0].x[RX_RGB+4]==-7 && back.blends[1].b.x[RX_RGB+13]==5 && back.blends[1].adj[WP_RGB+1]==2);
    CHECK(back.copies[0].x[RX_BORDER]==-3 && back.blends[1].b.x[RX_BORDER]==5 && back.blends[1].adj[WP_BORDER]==-2);
    /* a later format: two fields a part more than this reader knows, skipped */
    struct rec_head h={9,bank,1,0,0,-1,REC_COLOUR,REC_VERSION};
    u8 *f=files[F_V2B].data,rec[COPY_BYTES+4+2+RX_COUNT+2];u32 at=rec_open(f,&h),crc;
    struct studio_copy c=copy_named("Later",5);
    memcpy(rec,&c,COPY_BYTES);memcpy(rec+COPY_BYTES,"\x02\x00\x00\x00\x03\x00",6);
    rec[COPY_BYTES+2]=(u8)(2+RX_COUNT+2);rec[COPY_BYTES+5]=(u8)(RX_COUNT+2);
    memcpy(rec+COPY_BYTES+6,x,RX_COUNT);rec[COPY_BYTES+6+RX_COUNT]=0x77;rec[COPY_BYTES+6+RX_COUNT+1]=0x77;
    CHECK(rec_put(f,sizeof(files[0].data),&at,rec,sizeof(rec),0,REC_COLOUR));
    files[F_V2B].len=rec_close(f,at,&crc);
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==9 && !memcmp(back.copies[0].x,x,RX_COUNT));
    {   /* round 21: a record from before the grain type (16 fields) reads, its type 0 */
        u8 old[COPY_BYTES+4+2+RX_COUNT-1];u32 at2;   /* B holds the odd generations */
        struct rec_head h2={11,bank,1,0,0,-1,REC_COLOUR,REC_VERSION};at2=rec_open(f,&h2);
        memcpy(old,&c,COPY_BYTES);memcpy(old+COPY_BYTES,"\x02\x00\x00\x00\x03\x00",6);
        old[COPY_BYTES+2]=(u8)(2+RX_COUNT-1);old[COPY_BYTES+5]=(u8)(RX_COUNT-1);
        memcpy(old+COPY_BYTES+6,x,RX_COUNT-1);old[COPY_BYTES+6+RX_GRAIN]=2;
        CHECK(rec_put(f,sizeof(files[0].data),&at2,old,sizeof(old),0,REC_COLOUR));
        files[F_V2B].len=rec_close(f,at2,&crc);
        CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==11 && back.copies[0].x[RX_GRAIN]==2 &&
              back.copies[0].x[RX_GRAIN_TYPE]==0);
    }
    /* refused: a bad value, a part count that is not 1 or 4, format 1, a version 7 file: generation 2 (A) is read */
    struct omk_file good=files[F_V2B];
    const u32 r0=REC_HEAD+REC_ENTRY,off[]={r0+COPY_BYTES+6,r0+COPY_BYTES+5,r0+COPY_BYTES+4,4};
    const u8 bad[]={7,3,1,7};
    for(int i=0;i<4;i++){
        files[F_V2B]=good;files[F_V2B].data[off[i]]=bad[i];
        rf_put32(files[F_V2B].data+good.len-4,looks_crc32(files[F_V2B].data,good.len-4));
        CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==2);
    }
    files[F_V2B]=good;
    /* a mono archive without our effects stays version 2 with 23-byte records; D47: with them version 3 and the longer
       records, read back; version 4 refused (the generation before is read) */
    memset(&mlib,0,sizeof(mlib));mlib.home=-1;snprintf(mlib.copies[0].name,sizeof(mlib.copies[0].name),"M");mlib.count=1;
    {
        struct omk_file *m;
        CHECK(mono_write(api,NULL,&mlib));
        m=&files[F_M2A+(mlib.generation&1)];
        CHECK(m->data[4]==2 && rf_get16(m->data+REC_HEAD)==MONO_PAYLOAD_V2);
        CHECK(mono_read(api,NULL,&mback)==1 && mback.count==1 && !mono_has_fx(&mback.copies[0]));
        mlib=mback;mlib.copies[0].v[MC_PINHOLE]=3;mlib.copies[0].v[MC_GLOW]=2;
        CHECK(mono_write(api,NULL,&mlib));
        m=&files[F_M2A+(mlib.generation&1)];
        CHECK(m->data[4]==3 && rf_get16(m->data+REC_HEAD)==MONO_PAYLOAD_V3);
        CHECK(mono_read(api,NULL,&mback)==1);mlib=mback;mlib.copies[0].v[MC_BORDER]=-3;     /* a border and no ISO: still version 3, longer */
        CHECK(mono_write(api,NULL,&mlib));m=&files[F_M2A+(mlib.generation&1)];
        CHECK(m->data[4]==3 && rf_get16(m->data+REC_HEAD)==sizeof(struct mono_look));
        CHECK(mono_read(api,NULL,&mback)==1 && mback.copies[0].v[MC_BORDER]==-3);
        CHECK(mono_read(api,NULL,&mback)==1);mlib=mback;mlib.copies[0].v[MC_ISO]=9;     /* D231: an ISO */
        CHECK(mono_write(api,NULL,&mlib));m=&files[F_M2A+(mlib.generation&1)];
        CHECK(m->data[4]==6 && rf_get16(m->data+REC_HEAD)==sizeof(struct mono_look));
        CHECK(mono_read(api,NULL,&mback)==1 && mback.copies[0].v[MC_ISO]==9 && mback.copies[0].v[MC_PINHOLE]==3);
        mlib=mback;mlib.copies[0].v[MC_ISO]=0;      /* without it again */
        CHECK(mono_write(api,NULL,&mlib));m=&files[F_M2A+(mlib.generation&1)];CHECK(m->data[4]==3);
        CHECK(mono_read(api,NULL,&mback)==1 && mback.copies[0].v[MC_PINHOLE]==3 && mback.copies[0].v[MC_GLOW]==2);
        m->data[4]=4;rf_put32(m->data+m->len-4,looks_crc32(m->data,m->len-4));
        warnings=0;
        CHECK(mono_read(api,NULL,&mback)==1 && mback.generation==mlib.generation-1 && mback.copies[0].v[MC_ISO]==9);
    }
}

/* The freeform tone curve (tag 3): a plain recipe's and a blend's three parts with the edited flag round-trip, the file
 * is version 4 only while a recipe has one, a malformed part is refused */
static void curves(const omk_api *api,u32 bank)
{
    memset(files,0,sizeof(files));
    memcpy(files[F_BANK].data,"bank",4);files[F_BANK].len=4;
    memset(&lib,0,sizeof(lib));lib.home=-1;lib.bank=bank;
    lib.copies[0]=copy_named("Plain",1);lib.copies[1]=copy_named("Mix",2);lib.count=2;
    lib.copies[0].x[RX_HALATION]=2;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].data[4]==3);   /* format v2 fields, no curve: version 3 */
    const struct rx_curve s3={3,{0,10,128,150,255,245}},s2={2,{20,0,230,255}};
    lib.copies[0].curve=s3;
    struct studio_blend *b=&lib.blends[1];
    b->on=1;b->share=40;b->base=copy_named("A",3);b->b=copy_named("B",4);b->b.curve=s2;b->curve_own=1;
    lib.copies[1].curve=s2;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2A].data[4]==4);
    u32 plain=REC_HEAD+REC_ENTRY+COPY_BYTES+4+2+RX_COUNT+4+2+1+6;
    CHECK(files[F_V2A].len==plain+REC_ENTRY+COPY_BYTES+4+BLEND_BYTES+4+2+(1+4)+1+(1+4)+4);
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==2);
    CHECK(!memcmp(back.copies,lib.copies,2*sizeof(lib.copies[0])) && !memcmp(&back.blends[1],b,sizeof(*b)));
    CHECK(back.copies[0].curve.n==3 && back.blends[1].curve_own==1 && back.blends[1].b.curve.pt[1]==0);
    /* refused, generation 1 (B) read instead: a point count of 1 or 9, inputs not rising, 2 parts, an unknown flag */
    struct omk_file good=files[F_V2A];
    const u32 r0=REC_HEAD+REC_ENTRY+COPY_BYTES+4+2+RX_COUNT,off[]={r0+6,r0+6,r0+9,r0+4,r0+5};
    const u8 bad[]={1,9,0,2,2};
    for(int i=0;i<5;i++){
        files[F_V2A]=good;files[F_V2A].data[off[i]]=bad[i];
        rf_put32(files[F_V2A].data+good.len-4,looks_crc32(files[F_V2A].data,good.len-4));
        CHECK(studio_read(api,NULL,bank,&back)==1 && back.generation==1 && !back.copies[0].curve.n);
    }
    files[F_V2A]=good;
    /* no curve again: back to version 3 */
    lib.copies[0].curve.n=lib.copies[1].curve.n=0;b->on=0;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].data[4]==3);
}

static void ceiling(const omk_api *api,u32 bank)
{
    /* More records than the module's ceiling: reported (read only), never read past the arrays */
    memset(files,0,sizeof(files));
    memcpy(files[F_BANK].data,"bank",4);files[F_BANK].len=4;
    struct rec_head h={1,bank,STUDIO_COPIES+1,0,0,-1,REC_COLOUR,REC_VERSION_MIN};
    u8 *b=files[F_V2B].data;u32 at=rec_open(b,&h),crc;
    struct studio_copy c=copy_named("Many",3);
    for(int i=0;i<STUDIO_COPIES+1 && rec_put(b,sizeof(files[0].data),&at,&c,sizeof(c),0,REC_COLOUR);i++);
    files[F_V2B].len=rec_close(b,at,&crc);
    warnings=0;
    CHECK(studio_read(api,NULL,bank,&back)==0 && back.count==0 && warnings==1);
}

/* Mixing mono recipes: the shared vectors (the browser's mixMono checks the same); the colour ones are test_recipemix's */
static void mono_mixing(void)
{
    CHECK(sizeof(mix_value_vectors) && sizeof(mix_tint_vectors) && sizeof(mix_effect_vectors) && sizeof(mix_wb_vectors));
    for(u32 i=0;i<sizeof(mix_mono_vectors)/sizeof(mix_mono_vectors[0]);i++){
        const int *v=mix_mono_vectors[i];
        struct mono_look a={"A",{0}},b={"B",{0}},r;
        for(int c=0;c<MONO_CELLS;c++){a.v[c]=(signed char)v[c];b.v[c]=(signed char)v[10+c];}   /* the shared vectors:
                                                                                                 the ten stock values */
        mono_mix(&a,&b,v[20],&r);
        for(int c=0;c<MONO_CELLS;c++)CHECK(r.v[c]==v[21+c]);
        for(int c=MONO_CELLS;c<MC_COUNT;c++)CHECK(r.v[c]==0);
        CHECK(!strcmp(r.name,"A") && mono_valid(&r));
    }
}

/* R5-16: a copy standing in for a card look keeps that look's index and name; a copy of its own has none */
static void origins(const omk_api *api,u32 bank)
{
    files[F_V2A].len=files[F_V2B].len=0;short_write=0;busy=0;
    CHECK(studio_read(api,NULL,bank,&lib)==1);
    memset(lib.blends,0,sizeof(lib.blends));
    lib.count=2;lib.copies[0]=copy_named("Portra 400",2);lib.copies[1]=copy_named("Own",3);
    lib.copies[0].origin=4;snprintf(lib.copies[0].origin_name,sizeof(lib.copies[0].origin_name),"Portra 400");
    CHECK(studio_write(api,NULL,&lib));
    CHECK(studio_read(api,NULL,bank,&back)==1 && back.count==2);
    CHECK(back.copies[0].origin==4 && !strcmp(back.copies[0].origin_name,"Portra 400"));
    CHECK(back.copies[1].origin==0 && !back.copies[1].origin_name[0]);
    CHECK(!memcmp(&back.copies[0],&lib.copies[0],sizeof(lib.copies[0])));
    CHECK(files[F_V2B].data[4]==2);
    /* D111: a film in a record, or a copy standing in for one: version 5, which a Studio without films leaves alone */
    const signed char film[RX_FILM_N]={-1,2,-128,127};
    memcpy(lib.copies[1].x+RX_FILM,film,RX_FILM_N);
    CHECK(studio_write(api,NULL,&lib) && files[F_V2A].data[4]==5 && studio_read(api,NULL,bank,&back)==1);
    CHECK(!memcmp(&back.copies[1],&lib.copies[1],sizeof(lib.copies[1])));
    memset(lib.copies[1].x,0,RX_COUNT);
    lib.copies[1].origin=ORIGIN_FILM;snprintf(lib.copies[1].origin_name,sizeof(lib.copies[1].origin_name),"PORTRA400");
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].data[4]==5 && studio_read(api,NULL,bank,&back)==1);
    CHECK(back.copies[1].origin==ORIGIN_FILM && !strcmp(back.copies[1].origin_name,"PORTRA400"));
    /* a blend of two films: its own, the base's and B's, no adjustment taken for one */
    lib.copies[1].origin=0;memset(lib.copies[1].origin_name,0,sizeof(lib.copies[1].origin_name));
    struct studio_blend *b=&lib.blends[0];
    b->on=1;b->share=30;b->base=copy_named("A",3);b->b=copy_named("B",4);
    memcpy(b->b.x+RX_FILM,film,RX_FILM_N);
    for(int p=0;p<STUDIO_ADJ;p++)b->adj[p]=(signed char)(p==WP_ISO?0:p%3);
    CHECK(studio_write(api,NULL,&lib) && files[F_V2A].data[4]==5 && studio_read(api,NULL,bank,&back)==1);
    CHECK(!memcmp(&back.blends[0],b,sizeof(*b)));
    /* D231: an ISO in the recipe, a part or an adjustment: version 6, which a Studio without it leaves alone */
    b->adj[WP_ISO]=7+1;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].data[4]==6 && studio_read(api,NULL,bank,&back)==1);
    CHECK(!memcmp(&back.blends[0],b,sizeof(*b)));
    b->on=0;lib.copies[0].x[RX_ISO]=RX_ISO_MAX;
    CHECK(studio_write(api,NULL,&lib) && files[F_V2A].data[4]==6 && studio_read(api,NULL,bank,&back)==1);
    CHECK(back.copies[0].x[RX_ISO]==RX_ISO_MAX && !back.copies[1].x[RX_ISO]);
    lib.copies[0].x[RX_ISO]=0;              /* none again: back to version 2 */
    CHECK(studio_write(api,NULL,&lib) && files[F_V2B].data[4]==2);
}
int main(void)
{
    mono_mixing();
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,.file_close=close_file,
                  .card_busy=card,.log=logger};
    memcpy(files[F_BANK].data,"bank",4);files[F_BANK].len=4;   /* STUDIO.BIN: studio_write checks its CRC */
    u32 bank=looks_crc32(files[F_BANK].data,4);
    first_save(&fake,bank);
    long_library(&fake,bank);
    card_reads(&fake);
    refusals(&fake,bank);
    blends(&fake,bank);
    format_v2(&fake,bank);
    curves(&fake,bank);
    ceiling(&fake,bank);
    origins(&fake,bank);
    if(failed)return 1;
    puts("ok");
    return 0;
}
