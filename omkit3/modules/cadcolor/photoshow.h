/* A saved photo under Studio in place of Live View (omkit3/DECISIONS.md D118): part of cadcolor.c, included before
 * stripkeys.h. The photo is a JPEG of the card made small (photojpg.c). What is on the strip - a recipe of the lists, the draft
 * in the tools, a camera mode - is made into the camera's own tables (core.photo's, with the recipe's parts over them as
 * publish_tables puts them) and the photo coloured with them (photocol.c); nothing of the camera changes, nothing is
 * written on the card.
 *
 * Two tasks: the UI task says what is wanted (ph.steps, ph_want) and draws; the core task does the work in turns of
 * PH_TURN_MS, one for every wake of the screen's timer (visit_wake), so a turn never holds up the core loop. Each side writes
 * its own words only.
 *
 * A photo comes as in Play (D380): its EXIF's thumbnail at once, in the recipe's colours, the picture itself as soon as it is
 * decoded. A change of the look too (D381): first the photo at half its size with an eighth of the table reckoned, within a turn
 * or two, then the whole, which is dropped for the next change.
 *
 * In the tools a change waits for the red record button (D382): only then is it given to the core task (ph_follow).
 *
 * With a RAW beside the JPEG, that is what stays on the screen once the dial rests (photoraw.h). */
#define PH_W 512                            /* the texture, a size the firmware uses itself: 4:3 as Live View */
#define PH_H 384
#define PH_BYTES (PH_W * PH_H * 4)
#define PH_HW (PH_W/2)                       /* the quick picture's */
#define PH_HH (PH_H/2)
#define PH_HALF_AT PC_PACKED(PH_W*PH_H)     /* in ph_photo: behind the photo, which is packed */
#define PH_TW 160                           /* a thumbnail's, in the quick one's place until the photo is decoded */
#define PH_TH 120
#define PH_X 40                             /* on the screen: 640 x 480, where Live View's 4:3 is */
#define PH_SCALE 320
#define PH_TURN_MS 30
#define PH_NEWEST (-0x7fff)                 /* ph_choose: the newest photo of the card */
enum { PH_IDLE, PH_FIND, PH_THUMB, PH_DECODE, PH_HALF, PH_WAS, PH_LEARN };      /* the photo's way in */
enum { PHC_NONE, PHC_TABLE, PHC_PAINT };    /* ... and its colours' */
enum { PHS_NONE, PHS_QUICK, PHS_WHOLE };    /* loaded: what there is of it */
enum { PHF_NONE, PHF_CARD, PHF_READ, PHF_MEMORY, PHF_HERE };     /* why there is no photo */
enum { PHL_SAME, PHL_RECIPE, PHL_MODE };
enum { PHN_NONE, PHN_OFF, PHN_NO_FILM };     /* no recipe noted; its look is taken off; its film is not here: it stays */
/* What the photo is coloured with */
struct ph_look {
    int kind;
    u32 mode;                               /* PHL_MODE: OMK_BASE_* */
    prof_t p;                               /* PHL_RECIPE: as the tables take it; its cells (FILM_CELLS) too */
    caddrv_raw raw;                         /* the same for a development of the RAW */
};
static void raw_of(const struct recipe *r,caddrv_raw *o),raw_of_mono(const struct mono_look *l,caddrv_raw *o);     /* rawedit.h */
static const omk_photo *photo;              /* core.photo, 0 without it */
static struct {
    /* the UI task's */
    int on;                                 /* a photo is wanted, not Live View */
    volatile int steps;                     /* photos asked for, summed up: + older, - newer. The core task has gone `went` of them */
    volatile u32 newest;                    /* counts the times the newest was asked for; the last one done is `newest_done` */
    volatile int base;                      /* `steps` when Live View was last chosen: those before are void */
    volatile u32 era;                       /* counts those times; written after base */
    volatile u32 look_seq;                  /* odd while ph_want is written */
    int take, stale;                        /* D382: the look is to be given whatever the strip is on; it waits for the red button */
    volatile u32 press;                     /* the look_seq the red button gave: nothing more is to be waited for */
    int about;                              /* INFO: the line about the photo is up */
    u32 drawn;                              /* `news` at the last drawing */
    volatile int job;                       /* a turn is queued */
    /* the core task's */
    volatile int state, fail;
    volatile int went;
    volatile u32 newest_done,era_done,fail_era;     /* fail is of that era: none in a later one */
    volatile u32 news;                      /* counts what the screen shows of this: the name, a failure, another picture */
    volatile int shown;                     /* a photo is on the screen: the texture, + 1 */
    char folder[9], name[13];
    u32 num, bytes;                         /* the file's number (its last four digits) */
    int have;                               /* folder and name are a photo's */
    volatile int loaded;                    /* PHS_*: what ph_photo and ph_node have of that photo */
    int redo;                               /* PH_LEARN makes all the nodes again (ph_lost) */
    int thumb;                              /* the quick picture is the thumbnail */
    struct pj_info info;
    struct pn_note note;                    /* the recipe it was taken with, as the photo has it (D130) */
    int noted;                              /* PHN_* */
    int main;                               /* the picture itself is decoded, not the preview */
    u32 at;                                 /* the way in's place */
    int same;                               /* the look asked for leaves the photo as it is */
    int paint, whole;                       /* PHC_*: a picture being coloured, the whole one or the quick one */
    u32 c_at, c_seq;                        /* ... its place, and the look_seq it is of */
    u32 look_done, fine;                    /* the look the picture on the screen has, and the one it has in its whole size */
    int face;                               /* the texture being painted */
    omk_file *f;
    u32 t0, t_first, t_read, t_paint, t_quick;      /* for the log */
    volatile u32 t_want;                    /* when the look was last changed (the UI task's) */
    u32 t_rest;                             /* the quick preview has been on the screen since */
    int logged;
} ph;
static struct ph_look ph_want, ph_now;
static u32 *ph_face[2], *ph_photo;          /* the textures, and the photo as it is, packed, with the quick one behind it (their layout) */
static struct pc_node *ph_node;             /* at the end of the recipe file's buffer, with the table (D461): gone when that is used (ph_lost) */
static struct pc_lut *ph_lut;
static u32 ph_uses;                         /* rec_uses when they were made */
static const cadfind_subject *ph_lender;      /* the bird detector, 0 without: ph_photo is lent by it for a visit, both do not fit */
static int ph_lent;
/* What the core task reckons with: core.photo's work memory (through the cache), there from the first photo on (D186) */
static struct ph_mem {
    struct pj_dec dec;
    struct pc_look own, tables;             /* what the photo was made with; what it is to be shown with */
    u32 some[256];                          /* unpacked pixels */
    u8 block[OMK_ISPB_SIZE];
    u32 row[1024];                          /* photoraw.h: a row of the camera's picture, 2048 pixels */
    u32 sum[PH_W][3];
    u8 rgb[PH_W*3];
} *ph_m;

static u32 ph_since(u32 t){return api->ms()-t;}
static int ph_go(void){return ph.steps-(ph.era==ph.era_done?ph.went:ph.base);}     /* photos on from the one held, still to go */
static int ph_asked(void){return ph.newest!=ph.newest_done||ph_go();}
static int ph_why(void){return ph.fail_era==ph.era?ph.fail:PHF_NONE;}

/* ---- the card: DCIM's folders and numbers by masks alone, no list (a folder may hold 9999) ---- */
/* The first entry whose number has digits d[0..k-1] and then anything: folder 0 a folder of `n` = 3 digits, else a JPEG of
 * 4. 1 - there, its name in name */
static int ph_probe(const char *folder,const char *d,int k,int n,char name[13],u32 *size)
{
    char mask[13];
    int m=0;
    if(folder)for(int i=0;i<4;i++)mask[m++]='?';
    for(int i=0;i<n;i++)mask[m++]=i<k?d[i]:'?';
    if(folder){mask[m++]='.';mask[m++]='J';mask[m++]='P';mask[m++]='G';}
    else for(int i=0;i<5;i++)mask[m++]='?';
    mask[m]=0;
    return photo->find(self,folder,mask,name,size);
}
/* The largest number below d (dir 1), the smallest above (dir -1); d is `n` digits, or with whole 0 any number will do: the
 * largest or smallest of all. 1 - found, in d with its name */
static int ph_next(const char *folder,char d[5],int n,int dir,int whole,char name[13],u32 *size)
{
    char at[5],got[13];
    int k=whole?n-1:0,found=0;
    for(int i=0;i<n;i++)at[i]=whole?d[i]:0;
    for(;k>=0&&!found;k--){                 /* the last digit that can change, then the ones before it */
        int from=whole?d[k]-dir:dir>0?'9':'0';
        for(int c=from;c>='0'&&c<='9'&&!found;c-=dir){at[k]=(char)c;found=ph_probe(folder,at,k+1,n,got,size);}
        if(!whole)break;
    }
    if(!found)return 0;
    for(k=whole?k+2:1;k<n;k++){             /* the digits after it, from their far end */
        int c=dir>0?'9':'0';
        for(;c>='0'&&c<='9';c-=dir){at[k]=(char)c;if(ph_probe(folder,at,k+1,n,got,size))break;}
        if(c<'0'||c>'9')return 0;           /* the card changed under the search */
    }
    for(int i=0;i<n;i++)d[i]=at[i];
    for(int i=0;i<13;i++)name[i]=got[i];
    return 1;
}
/* The photo `dir` on from the one held, into other folders too; whole 0: the newest. 1 - ph has it, 0 - there is none */
static int ph_move(int dir,int whole)
{
    char fd[5]={0},d[5]={0},folder[13],name[13];
    u32 size=0;
    int in=whole;                           /* still in the folder of the photo held */
    if(whole){
        for(int i=0;i<3;i++)fd[i]=ph.folder[i];
        for(int i=0;i<4;i++)d[i]=(char)('0'+ph.num/(i==0?1000u:i==1?100u:i==2?10u:1u)%10u);
        for(int i=0;i<9;i++)folder[i]=ph.folder[i];
        folder[9]=0;
    }
    for(int k=0;k<32;k++){                  /* folders without a JPEG are passed over */
        if(!in&&!ph_next(0,fd,3,dir,whole||k,folder,0))return 0;
        if(ph_next(folder,d,4,dir,in,name,&size)){
            for(int i=0;i<9;i++)ph.folder[i]=i<8?folder[i]:0;
            for(int i=0;i<13;i++)ph.name[i]=name[i];
            ph.num=0;
            for(int i=0;i<4;i++)ph.num=10*ph.num+(u32)(d[i]-'0');
            ph.bytes=size;ph.have=1;
            return 1;
        }
        in=0;
    }
    return 0;
}

/* ---- the file ---- */
static int ph_read(void *ctx,u32 at,u8 *buf,u32 n)
{
    (void)ctx;
    return !ph.f||photo->seek(self,ph.f,at)?0:(int)api->file_read(ph.f,buf,n);
}
static void ph_close(void){if(ph.f){api->file_close(ph.f);ph.f=0;}}
/* Line y of a picture ow x oh into a texture of tw x th, or the packed photo, turned upright, in the middle */
static void ph_put(u32 *to,u32 tw,u32 th,int packed,u32 ow,u32 oh,u32 y,const u8 *rgb,u32 n)
{
    u32 w=ph.info.turn&1?oh:ow,h=ph.info.turn&1?ow:oh,x0=(tw-w)/2,y0=(th-h)/2;
    for(u32 i=0;i<n;i++,rgb+=3){
        u32 x,v;
        switch(ph.info.turn){
        case 1:x=w-1-y;v=i;break;
        case 2:x=w-1-i;v=h-1-y;break;
        case 3:x=y;v=h-1-i;break;
        default:x=i;v=y;
        }
        x+=x0;v+=y0;
        if(x>=tw||v>=th)continue;
        v=omk_photo_at(x,th-1-v,tw);
        if(packed)pc_put(to,v,rgb[0],rgb[1],rgb[2]);else to[v]=PC_PIXEL(rgb[0],rgb[1],rgb[2]);
    }
}
static void ph_line(void *ctx,u32 y,const u8 *rgb,u32 n){(void)ctx;ph_put(ph_photo,PH_W,PH_H,1,ph_m->dec.ow,ph_m->dec.oh,y,rgb,n);}
static void ph_line_thumb(void *ctx,u32 y,const u8 *rgb,u32 n){(void)ctx;ph_put(ph_photo+PH_HALF_AT,PH_TW,PH_TH,0,ph_m->dec.ow,ph_m->dec.oh,y,rgb,n);}
static int ph_memory(void)                  /* 1; 0 none; -1 later */
{
    if(!ph_photo&&ph_lender){
        void *p=0;
        int rc=ph_lender->lend(&p);
        if(rc>0)return -1;
        if(!rc){ph_photo=p;ph_lent=1;}
    }
    if(ph_node&&ph_photo)return 1;
    for(int i=0;i<2;i++)if(!ph_face[i])ph_face[i]=photo->alloc(self,PH_BYTES);
    if(!ph_photo)ph_photo=photo->alloc(self,PH_BYTES);
    if(!ph_m)ph_m=photo->work(self,sizeof(*ph_m));
    if(!ph_face[0]||!ph_face[1]||!ph_photo||!ph_m)return 0;
    ph_node=rec_spare(PC_NODES*(sizeof(struct pc_node)+sizeof(struct pc_lut)));
    if(!ph_node)return 0;
    ph_lut=(struct pc_lut *)(ph_node+PC_NODES);ph_uses=rec_uses;
    return 1;
}
/* The recipes were read or saved meanwhile: the nodes and the table are made again. The photo itself is still there, and the
 * picture on the screen stays; a way in that was under way begins again */
static void ph_lost(void)
{
    if(!ph_node||ph_uses==rec_uses)return;
    ph_uses=rec_uses;
    if(ph.loaded==PHS_WHOLE||(ph.loaded&&ph.state==PH_LEARN)){ph.at=0;ph.redo=1;ph.state=PH_LEARN;}
    else if(ph.state!=PH_IDLE){ph_close();ph.loaded=PHS_NONE;ph.state=PH_FIND;}
    if(ph.fine!=ph.look_done)ph.look_done=ph.look_seq-2;      /* the whole picture builds on the quick one's table */
    ph.paint=PHC_NONE;
}
/* The file's head, and its thumbnail made ready to decode where it has one (ph.thumb): 0, or why not */
static int ph_open(void)
{
    struct pj_src src={ph_read,0,ph.bytes};
    int side;
    ph_close();
    ph.f=photo->open(self,ph.folder,ph.name);
    if(!ph.f)return PHF_CARD;
    if(pj_scan(&ph_m->dec,&src,&ph.info))return PHF_READ;
    side=ph.info.turn&1;
    ph.thumb=ph.info.thumb_at&&!pj_open(&ph_m->dec,&src,ph.info.thumb_at,ph.info.thumb_len,side?PH_TH:PH_TW,side?PH_TW:PH_TH,0,0);
    if(!ph.thumb)return 0;
    ph_m->dec.out=ph_line_thumb;ph_m->dec.out_ctx=0;
    for(u32 i=0;i<PH_TW*PH_TH;i++)ph_photo[PH_HALF_AT+i]=0;      /* the bars beside the photo */
    return 0;
}
/* Its preview, or the picture itself, made ready: 0, or why not */
static int ph_open_photo(void)
{
    struct pj_src src={ph_read,0,ph.bytes};
    int rc=-1,side=ph.info.turn&1;
    ph.main=0;
    if(ph.info.preview_at)
        rc=pj_open(&ph_m->dec,&src,ph.info.preview_at,ph.info.preview_len,side?PH_H:PH_W,side?PH_W:PH_H,ph.info.w,ph.info.h);
    if(rc){ph.main=1;rc=pj_open(&ph_m->dec,&src,0,ph.bytes,side?PH_H:PH_W,side?PH_W:PH_H,0,0);}
    if(rc)return PHF_READ;
    ph_m->dec.out=ph_line;ph_m->dec.out_ctx=0;
    if(side||ph_m->dec.ow!=PH_W||ph_m->dec.oh!=PH_H)for(u32 i=0;i<PH_HALF_AT;i++)ph_photo[i]=0;
    return 0;
}

/* ---- the colours ---- */
static u32 ph_mode(void)                    /* the picture mode the photo was made in, where its tables are known */
{
    int m=ph.info.has&PJ_HAS_MODE?ph.info.mode:PJ_M_NATURAL;
    return m==PJ_M_VIVID?OMK_BASE_VIVID:m==PJ_M_MUTED?OMK_BASE_MUTED:m==PJ_M_PORTRAIT||m==PJ_M_EPORTRAIT?OMK_BASE_PORTRAIT:
           m>=PJ_M_CP1&&m<=PJ_M_CP3?11u:OMK_BASE_NATURAL;
}
static int ph_ask(omk_photo_look *k,u8 *to){return !photo->tables(self,k,to);}
static int ph_recipe(const prof_t *p,int was);
/* The recipe in the photo's comment (photonote.h) as the tables take it, where it is this photo's: the note goes into every
 * photo taken while it is in force, also one in another picture mode. 1 - there */
static int ph_noted(prof_t *p)
{
    const struct pn_note *n=&ph.note;
    u32 i;
    for(i=0;i<sizeof(*p);i++)((u8 *)p)[i]=0;
    if(!(ph.info.has&PJ_HAS_COMMENT)||!(ph.info.has&PJ_HAS_MODE)||!pn_read(ph.info.comment,PN_MAX,&ph.note)||
       ph.info.mode!=(n->slot?PJ_M_CP1-1+n->slot:PJ_M_CC))return 0;
    for(i=0;i<12;i++){p->hue[i]=n->hue[i];p->light[i]=n->light[i];}
    for(i=0;i<COL_MIX;i++)p->mix[i]=n->mix[i];
    for(i=0;i<COL_TINTS;i++)p->tints[i]=n->tints[i];
    p->balance=n->balance;p->blacks=n->blacks;p->whites=n->whites;
    p->wb_ab=n->ab;p->wb_gm=n->gm;          /* the light is then as without the recipe's shift */
    for(i=0;i<3;i++)p->base[i]=n->base[i];
    for(i=0;i<RX_RGB_N;i++)p->rgb[i]=n->rgb[i];
    for(i=0;i<RX_GRADE_N;i++)p->grade[i]=n->grade[i];
    p->csat=n->sat;p->parts=n->parts;
    p->film=n->film;p->curve=n->curve;
    if(n->film||!n->slot)for(i=0;i<FILM_CELLS;i++)p->cells[i]=n->cells[i];
    else{                                   /* the camera's settings at the shot: the maker's own words */
        for(i=0;i<12;i++)p->cells[i]=ph.info.sat[i];
        p->cells[FILM_CONTRAST]=ph.info.contrast;p->cells[FILM_HIGHLIGHTS]=ph.info.highlights;
        p->cells[FILM_MIDTONES]=ph.info.midtones;p->cells[FILM_SHADOWS]=ph.info.shadows;
    }
    return 1;
}
/* The tables that made the photo: those of the recipe it was taken with, where it says so; else its picture mode at its
 * settings - what a recipe of ours did before D130 stays in the photo, and the recipe of now goes over it. 1; 0 not here; -1
 * later (the film's file) */
static int ph_was(void)
{
    static prof_t was;                      /* static: the core task's stack */
    omk_photo_look k={0};
    int film;
    ph.noted=PHN_NONE;
    if(ph_noted(&was)){
        film=was.film?film_get(was.film):1;
        if(film<0)return -1;
        if(film){
            if(ph_recipe(&was,1)!=1)return 0;
            pc_load(&ph_m->own,ph_m->block);
            ph.noted=PHN_OFF;
            return 1;
        }
        ph.noted=PHN_NO_FILM;
    }
    k.mode=ph_mode();k.iso=ph.info.iso;k.contrast=ph.info.contrast;
    k.highlights=ph.info.highlights;k.midtones=ph.info.midtones;k.shadows=ph.info.shadows;
    if(k.mode==11)for(int i=0;i<12;i++)k.sat[i]=ph.info.sat[i];
    if(!ph_ask(&k,ph_m->block))return 0;
    pc_load(&ph_m->own,ph_m->block);
    return 1;
}
static signed char ph_lim(int v,int m){return (signed char)(v<-m?-m:v>m?m:v);}
/* A recipe's block as publish_tables makes it, from the camera's tables for a Colour Profile with its cells: 1 made, 0 not here,
 * -1 later (its film's file). was: the recipe a photo was taken with, its camera base also where none is offered now */
static int ph_recipe(const prof_t *p,int was)
{
    static u16 t[3][256];                   /* static: the core task's stack */
    omk_photo_look k={0};
    u32 g[3][2];
    int film=p->film&&!p->mono_on?film_get(p->film):0,base=!film&&(was?base_set(p):base_on(p));
    if(film<0)return -1;
    if(film&&!p->parts){
        film_put(p);
        for(u32 i=0;i<OMK_ISPB_SIZE;i++)ph_m->block[i]=block[i];
        return 1;
    }
    k.mode=11;k.iso=ph.info.iso;
    k.contrast=ph_lim(p->cells[FILM_CONTRAST],2);
    k.highlights=ph_lim(p->cells[FILM_HIGHLIGHTS],7);k.midtones=ph_lim(p->cells[FILM_MIDTONES],7);k.shadows=ph_lim(p->cells[FILM_SHADOWS],7);
    if(base){                               /* the camera bases' tones and gains, as camera_base takes them */
        omk_photo_look b=k;
        for(int i=0;i<3;i++){
            b.mode=i?base_mode[(u8)p->base[i-1]%RXB_COUNT]:OMK_BASE_NATURAL;
            if(!ph_ask(&b,ph_m->block))return 0;
            film_tone_get(ph_m->block,t[i]);
            g[i][0]=omk_ispb_u16(ph_m->block,OMK_ISPB_CB);g[i][1]=omk_ispb_u16(ph_m->block,OMK_ISPB_CR);
        }
    }
    for(int i=0;i<12;i++)k.sat[i]=ph_lim(p->cells[i],5);
    if(!ph_ask(&k,ph_m->block))return 0;
    film_tone_get(ph_m->block,tone);
    if(base&&g[0][0]&&g[0][1]){
        int m=p->base[2]<0?0:p->base[2]>RX_BASE_MIX_MAX?RX_BASE_MIX_MAX:p->base[2];
        u32 v[2];
        for(u32 i=0;i<256;i++){
            s32 d=(RX_BASE_MIX_MAX-m)*((s32)t[1][i]-t[0][i])+m*((s32)t[2][i]-t[0][i]);
            d=(s32)tone[i]+(d>=0?(d+5)/10:-((-d+5)/10));
            tone[i]=(u16)(d<0?0:d>1023?1023:d);
        }
        for(u32 i=0;i<2;i++){
            u32 own=(u32)(RX_BASE_MIX_MAX-m)*g[1][i]+(u32)m*g[2][i];
            v[i]=(omk_ispb_u16(ph_m->block,i?OMK_ISPB_CR:OMK_ISPB_CB)*own+5u*g[0][i])/(10u*g[0][i]);
            v[i]=v[i]<64?64:v[i]>1023?1023:v[i];
        }
        col_put_tone(ph_m->block,tone);
        col_put_gains(ph_m->block,(u16)v[0],(u16)v[1]);
    }
    if(p->curve.n&&!rc_check(&p->curve)){rc_nodes(&p->curve,tone,t[0]);col_put_tone(ph_m->block,t[0]);}
    if(hsl_set(p))col_put_hsl(ph_m->block,p->hue,p->light);
    if(p->mono_on)col_put_mono(ph_m->block,p->mono_filter,p->mono_level);
    else col_put_mix_wb_k(ph_m->block,p->mix,p->wb_ab,p->wb_gm,128,128);
    if(gains_set(p))
        col_put_gains(ph_m->block,sat_gain(p,omk_ispb_u16(ph_m->block,OMK_ISPB_CB)),sat_gain(p,omk_ispb_u16(ph_m->block,OMK_ISPB_CR)));
    if(tone_set(p)){
        film_gamma_get(ph_m->block,camera);
        col_put_gamma(ph_m->block,camera,(const s16 (*)[256])deltas);
    }
    if(film){film_put(p);film_keep(ph_m->block,block,p->parts);}     /* the parts that are still the film's */
    return 1;
}
/* ph_now's tables into ph_m->tables: 1, 0 none (the photo stays as it is), -1 later */
static int ph_make(void)
{
    omk_photo_look k={0};
    int rc;
    if(ph_now.kind==PHL_SAME)return 0;
    if(ph_now.kind==PHL_MODE){k.mode=ph_now.mode;k.iso=ph.info.iso;rc=ph_ask(&k,ph_m->block);}
    else rc=ph_recipe(&ph_now.p,0);
    if(rc==1)pc_load(&ph_m->tables,ph_m->block);
    return rc;
}

/* ---- the core task's turns ---- */
static void ph_failed(int why){ph_close();ph.state=PH_IDLE;ph.paint=PHC_NONE;ph.fail_era=ph.era_done;ph.fail=why;ph.look_done=ph.look_seq;ph.news++;}
static void ph_layer(int face,u32 w,u32 h)  /* + 1, its texture's size; 0 none */
{
    omk_photo_layer l={0};
    int rc;
    if(face){
        l.pixels=ph_face[face-1];l.w=l.sw=(u16)w;l.h=l.sh=(u16)h;l.x=PH_X;l.y=0;l.scale=(u16)(PH_SCALE*PH_W/w);
    }
    rc=photo->show(self,face?&l:0);
    if(rc&&face){ph_failed(PHF_HERE);face=0;}
    if(face||ph.shown)ph.news++;            /* the renderer takes another picture at the strip's next drawing alone */
    ph.shown=face;
}
#include "photoraw.h"
static int ph_quick(void)                   /* the JPEG's part has something left to do */
{
    return ph.on&&(ph_asked()||ph.state||(!ph_why()&&(ph.loaded!=PHS_WHOLE||ph.paint||ph.fine!=ph.look_seq)));
}
static int ph_waits(void)                   /* anything left to do */
{
    return ph_quick()||(ph.on&&ph.loaded&&ph_uses!=rec_uses)||(ph.on&&!ph_why()?pr_waits():pr.open);
}
/* The photos asked for are taken over: how many on. Only this task writes `went` and the *_done, only the UI task what it is
 * asked, so nothing asked meanwhile is lost: it is there at the next turn */
static int ph_take(int *newest)
{
    u32 n=ph.newest;
    int s=ph.steps,go=s-ph.went;
    *newest=n!=ph.newest_done;
    ph.newest_done=n;ph.went=s;
    return go;
}
/* A step of the photo's way in, state by state: 1, or -1 the next turn */
static int ph_in(void)
{
    int rc;
    switch(ph.state){
    case PH_FIND:
        rc=ph_memory();
        if(rc<0)return -1;
        rc=rc?ph_open():PHF_MEMORY;
        if(rc){ph_failed(rc);return -1;}
        ph.state=ph.thumb?PH_THUMB:PH_WAS;break;
    case PH_THUMB:
        if(pj_step(&ph_m->dec))ph.state=PH_WAS;
        break;
    case PH_WAS:
        rc=ph_was();
        if(rc<0)return -1;                  /* the card is busy: the next turn */
        if(!rc){ph_failed(PHF_HERE);return -1;}
        ph.at=0;ph.state=PH_LEARN;break;
    case PH_LEARN:                          /* coarse for the thumbnail, the rest once the photo is there */
        pc_photo(ph_node,&ph_m->own,ph.at,ph.at+PC_SIDE,ph.redo?PC_ALL:ph.loaded?PC_REST:PC_COARSE);
        ph.at+=PC_SIDE;
        if(ph.at<PC_NODES)break;
        if(!ph.loaded){
            ph.look_done=ph.fine=ph.look_seq-2;ph.logged=0;
            if(ph.thumb){ph.loaded=PHS_QUICK;ph.news++;}
            rc=ph_open_photo();
            if(rc){ph_failed(rc);return -1;}
            ph.state=PH_DECODE;
        }else{ph.redo=0;ph.loaded=PHS_WHOLE;ph.state=PH_IDLE;ph.news++;}
        break;
    case PH_DECODE:
        if(!pj_step(&ph_m->dec))break;
        ph_close();
        ph.t_read=ph_since(ph.t0);
        ph.at=0;ph.state=PH_HALF;break;
    case PH_HALF:                           /* the thumbnail's place is taken: from here on the photo itself is the quick one's */
        ph.thumb=0;
        pc_half(ph_photo+PH_HALF_AT,ph_photo,PH_W,ph.at,ph.at+8);
        ph.at+=8;
        if(ph.at<PH_HW*PH_HH/64)break;
        if(!ph.loaded)ph.loaded=PHS_QUICK;
        ph.at=0;ph.state=PH_LEARN;break;
    default:ph.state=PH_IDLE;
    }
    return 1;
}
/* A step of its colours: 1, 0 nothing to do, -1 the next turn. A change of the look comes before anything else; the whole
 * picture, and what is left of the way in, wait for it */
static int ph_colour(void)
{
    u32 seq=ph.look_seq,w=PH_W,h=PH_H;
    int rc;
    if(!ph.loaded||ph_why()||ph.state==PH_HALF||ph.redo)return 0;
    if(!ph.paint||(ph.whole&&seq!=ph.c_seq)){
        int whole=seq==ph.look_done;
        if(whole&&(ph.loaded!=PHS_WHOLE||seq==ph.fine))return 0;
        if(seq&1)return -1;
        if(!whole){
            ph_now=ph_want;
            if(seq!=ph.look_seq)return 1;   /* written meanwhile: again */
            ph.t_paint=ph.t_want;
            rc=ph_make();
            if(rc<0)return -1;
            ph.same=!rc;
        }
        ph.whole=whole;ph.c_seq=seq;ph.c_at=0;ph.face=ph.shown==1;
        ph.paint=ph.same?PHC_PAINT:PHC_TABLE;
        if(ph.same)pc_same(ph_lut);
        return 1;
    }
    if(ph.paint==PHC_TABLE){
        pc_table(ph_lut,ph_node,&ph_m->tables,ph.c_at,ph.c_at+4*PC_SIDE,ph.whole?PC_REST:PC_COARSE);
        ph.c_at+=4*PC_SIDE;
        if(ph.c_at>=PC_NODES){ph.c_at=0;ph.paint=PHC_PAINT;if(!ph.whole)pc_fill(ph_lut);}
        return 1;
    }
    if(!ph.c_at&&photo->busy(ph_face[ph.face]))return -1;     /* the renderer still has it: the next turn */
    if(ph.whole){
        for(u32 i=0;i<PH_W*8;i+=256){
            pc_unpack(ph_m->some,ph_photo,ph.c_at+i,256);
            pc_paint(ph_face[ph.face]+ph.c_at+i,ph_m->some,256,ph_lut);
        }
    }else{
        w=ph.thumb?PH_TW:PH_HW;h=ph.thumb?PH_TH:PH_HH;
        pc_paint(ph_face[ph.face]+ph.c_at,ph_photo+PH_HALF_AT+ph.c_at,w*8,ph_lut);
    }
    ph.c_at+=w*8;
    if(ph.c_at<w*h)return 1;
    ph.paint=PHC_NONE;
    if(ph.whole)ph.fine=ph.c_seq;else{pr.shown=0;ph.look_done=ph.c_seq;ph.t_rest=api->ms();ph.t_quick=ph_since(ph.t_paint);if(!ph.logged){ph.logged=1;ph.t_first=ph_since(ph.t0);}}
    ph_layer(ph.face+1,w,h);
    if(ph.whole&&ph.shown){
        if(ph.logged<2){
            ph.logged=2;
            api->log(self,OMK_LOG_INFO,"photo: %s\\%s shown, mode %u, %s%s; first seen after %u ms, read in %u ms, whole after %u ms",ph.folder,ph.name,
                     ph.info.has&PJ_HAS_MODE?ph.info.mode:0,ph.main?"the picture itself":"its preview",
                     ph.noted==PHN_OFF?", its recipe taken off":ph.noted?", its recipe's film not here":"",ph.t_first,ph.t_read,ph_since(ph.t0));
        }else api->log(self,OMK_LOG_DEBUG,"photo: a change seen after %u ms, whole after %u ms",ph.t_quick,ph_since(ph.t_paint));
    }
    return 1;
}
static void ph_work(void)
{
    u32 t0=api->ms(),era=ph.era;
    int go,newest;
    if(era!=ph.era_done){ph.went=ph.base;ph.era_done=era;}
    if(!ph.on||!visit){                     /* Live View again, or the visit over */
        pr_drop();
        if(ph.shown)ph_layer(0,0,0);
        ph_close();ph.state=PH_IDLE;ph.paint=PHC_NONE;ph.look_done=ph.fine=0;
        if(ph.loaded!=PHS_WHOLE||ph.redo)ph.loaded=PHS_NONE;
        ph.redo=0;
        if(!visit&&ph_lent){ph_lent=0;ph_photo=0;ph.loaded=0;ph_lender->give_back();}
        return;                             /* what is loaded stays: the same photo again is there at once */
    }
    if(ph_asked()){                         /* another photo: whatever is under way is dropped */
        int m=ph_memory();
        if(m<0)return;
        if(!m){(void)ph_take(&newest);ph_failed(PHF_MEMORY);return;}
        if(api->card_busy())return;         /* a picture is being written: the next turn */
        go=ph_take(&newest);
        pr_drop();
        ph.fail=PHF_NONE;ph.t0=t0;
        if(newest){
            if(!ph_move(1,0)){ph.have=0;ph_failed(PHF_CARD);return;}
        }else{
            int moved=0;
            for(;go&&ph.have&&ph_move(go>0?1:-1,1);go+=go>0?-1:1)moved=1;
            if(!moved&&ph.have&&(ph.loaded||ph.state)){ph.news++;return;}    /* the last one either way */
            if(!ph.have){ph_failed(PHF_CARD);return;}
        }
        ph.news++;ph.loaded=PHS_NONE;ph.paint=PHC_NONE;ph.redo=0;ph.state=PH_FIND;
        return;
    }
    while(ph_since(t0)<PH_TURN_MS){
        int rc;
        ph_lost();
        rc=ph_colour();
        if(!rc&&ph.state!=PH_IDLE)rc=ph_in();
        else if(!rc){
            if(ph_why()){if(pr.open)pr_drop();return;}
            if(ph.loaded){pr_turn(t0);return;}
            if(!ph.have)return;
            ph.t0=t0;ph.state=PH_FIND;rc=1;
        }
        if(rc<0)return;
    }
}
static void ph_turn(void *arg){(void)arg;ph.job=0;ph_work();}

/* ---- the UI task's side ---- */
static int sk_kind(void),sk_lib(void),sk_item(void);     /* stripkeys.h */
static int ph_edits(void){return !sk_lib()&&sk_kind()!=SK_STOCK;}
static void ph_kick(void)                   /* a turn now, and the screen's timer for the next */
{
    if(!ph_waits()&&!(ph.shown&&!ph.on))return;
    if(!ph.job){ph.job=1;if(api->defer(self,ph_turn,0))ph.job=0;}
    if(visit&&cad->visit_wake)cad->visit_wake(self,visit,ph_quick()||pr.state==PR_PAINT?1:PR_WAKE_MS);
}
/* What the strip is on, as the photo's colours; changed: given to the core task, in the tools when the red button asks for it */
static void ph_follow(void)
{
    static struct ph_look n;                /* static: the UI task's stack is small */
    static struct recipe r;
    const u8 *a=(const u8 *)&n,*b=(const u8 *)&ph_want;
    u32 i;
    int it=sk_item();
    if(!photo||!ph.on)return;
    for(i=0;i<sizeof(n);i++)((u8 *)&n)[i]=0;
    if(sk_kind()==SK_STOCK){
        static const signed char ui[4]={0,1,2,5};      /* the UI's numbers of Vivid, Natural, Muted, Portrait */
        static const u8 code[4]={OMK_BASE_VIVID,OMK_BASE_NATURAL,OMK_BASE_MUTED,OMK_BASE_PORTRAIT};
        for(i=0;i<4;i++)if(stock_mode[LR_MODE_INDEX(it)]==ui[i]){n.kind=PHL_MODE;n.mode=code[i];n.raw.stock=code[i];n.raw.wb=-1;n.raw.fx.tile=-1;}
    }else if(mono_visit){
        const struct mono_look *l=!sk_lib()?&mono.draft:mono_item>=0&&mono_item<MONO_PRESETS+(int)mono_lib.count?mono_at(&mono_lib,mono_item):0;
        if(l){
            look_t k;
            int t=l->v[MC_TONING];
            mono_look_of(l,&k);
            film_cells(&k,n.p.cells);
            n.p.mono_on=1;n.p.mono_filter=l->v[MC_FILTER];n.p.mono_level=l->v[MC_LEVEL];
            if(t>0&&t<5)for(i=0;i<3;i++){n.p.tints[2*i]=tone_colour[t];n.p.tints[2*i+1]=3;}
            raw_of_mono(l,&n.raw);
            n.kind=PHL_RECIPE;
        }
    }else if(!sk_lib()||(it>=0&&it<nlooks)){
        if(sk_lib())resolve(it,&r);else ws_value(&wsd,&r);
        unpack(r.v,&n.p);
        n.p.curve=r.curve;
        base_from(&n.p,r.x);
        film_cells(&r.look,n.p.cells);
        raw_of(&r,&n.raw);
        if(r.look.wb_on){n.p.wb_ab=r.look.wb_ab;n.p.wb_gm=r.look.wb_gm;}   /* over the photo's own white balance */
        n.kind=PHL_RECIPE;
    }
    for(i=0;i<sizeof(n)&&a[i]==b[i];i++)
        ;
    ph.stale=i<sizeof(n)&&ph.look_seq;
    if(ph.stale&&!ph.take&&ph_edits())return;
    if(ph.stale||!ph.look_seq){ph.look_seq++;ph_want=n;ph.t_want=api->ms();ph.look_seq++;}
    ph.stale=ph.take=0;
}
/* Live View (0), or a photo: go on from the one held (PH_NEWEST the newest) */
static void ph_choose(int on,int go)
{
    if(on&&photo){
        ph.on=ph.take=1;ph.press=1;         /* no look's: on the way along the card a RAW waits for the dial to rest */
        if(!ph.have||go==PH_NEWEST)ph.newest++;else ph.steps+=go;
    }else{ph.on=0;ph.base=ph.steps;ph.era++;pr.close=0;}     /* what was asked for and not done is void, and so is a failure */
}
/* Live View, the photo, its middle at full size: from one to the next */
static int ph_view(void){return !ph.on?0:pr.close?2:1;}
static void ph_look_at(int v)
{
    v=v<0?0:v>2?2:v;
    if(v==2&&!pr_can())v=1;                 /* on the photo first */
    if((v!=0)!=ph.on)ph_choose(v!=0,0);
    pr.close=v==2;
}
/* The red button: the photo with what the strip is on now */
static void ph_update(void){ph.take=1;ph_follow();ph.press=ph.look_seq;}
/* One on along the card, as in Play: 1 the next, newer; from Live View the photo held first */
static void ph_browse(int dir){if(dir)ph_choose(1,ph.on?-dir:0);}
static int ph_there(void){return photo&&ph.on;}
/* The photo's name and what there is to know of it, for the screen */
static const char *ph_words(void)
{
    static const char *const m[12]={0,"Vivid","Natural","Muted","Portrait","i-Enhance","e-Portrait","Color Creator","Underwater",
                                    "Colour Profile 1","Colour Profile 2","Colour Profile 3"};
    static char b[80];
    u32 n=0;
    int k=ph.info.mode,why=ph_why();
    if(why)return why==PHF_CARD?"No JPEG found on the card.":why==PHF_READ?"This file cannot be read here.":
                  why==PHF_MEMORY?"Not enough memory.":"Not possible on this camera firmware.";
    if(ph_asked()||!ph.shown||!ph.loaded)return "Reading the photo";
    if(pr_words())return pr_words();
    if(!(ph.info.has&PJ_HAS_MODE))return "Its picture mode is not known: taken as Natural.";
    if((k>=PJ_M_MP1&&k<=PJ_M_MP3)||k==PJ_M_MP4||k==PJ_M_MONOTONE||k==PJ_M_SEPIA)return "A black and white photo: only its tones can change.";
    if(k==PJ_M_ART)return "Taken with an Art filter, which stays under your changes.";
    if(k<1||k>PJ_M_CP3)return "Its picture mode is not known: taken as Natural.";
    b[0]=0;
    if(ph.noted){
        put_text(b,sizeof(b),&n,"Taken with ");put_text(b,sizeof(b),&n,ph.note.name[0]?ph.note.name:"a recipe");
        put_text(b,sizeof(b),&n,ph.noted==PHN_OFF?". Its look is taken off first.":". Its film is not on this card: the look stays.");
        return b;
    }
    put_text(b,sizeof(b),&n,"Taken in ");put_text(b,sizeof(b),&n,m[k]);
    put_text(b,sizeof(b),&n,k==PJ_M_IENHANCE||k==PJ_M_CC||k==PJ_M_UNDERWATER||k>=PJ_M_CP1?". Colours it already has stay.":".");
    return b;
}
static void ph_style(void)                  /* before a frame */
{
    style.photo_can=photo!=0;
    style.photo_on=ph_there();
    style.photo_cover=ph.on&&ph.shown;
    style.photo_name=ph.on?ph.have&&ph_why()!=PHF_CARD?ph.name:"Photo":"Live View";
    style.photo_say=ph.on&&(ph.about||ph_why()||!ph.shown||pr.state==PR_FAILED)?ph_words():0;
    style.photo_sign=!ph.on||!ph.shown||!ph_edits()||style.strip.sub?0:1+ph.stale;
    style.photo_view=ph_view();style.photo_close=ph.on&&pr_can();
    style.photo_note=ph.on&&ph.shown?pr_note():0;
}
static void ph_find_service(void)
{
    const void *t=0;
    u32 size=0;
    if(!api->svc_find||!api->cfg_bool(self,"photo",1))return;
    if(api->svc_find(self,OMK_PHOTO_SVC,OMK_PHOTO_VERSION,&t,&size)||size<sizeof(omk_photo)){
        api->log(self,OMK_LOG_WARN,"no core.photo service: recipes show on Live View only");
        return;
    }
    photo=t;
    t=0;
    if(!api->svc_find(self,CADFIND_SVC,CADFIND_SVC_VERSION,&t,&size)&&size>=sizeof(cadfind_subject)&&CADFIND_LEND>=PH_BYTES)ph_lender=t;
    pr_start();
}
