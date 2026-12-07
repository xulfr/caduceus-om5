#include "studioarchive.h"
#include "recfile.h"
#include "workspace.h"

typedef char studio_adj_is_ws[STUDIO_ADJ==WP_COUNT && STUDIO_ADJ_V1==WP_V1_COUNT?1:-1];

static const char *const paths[]={"STUDY2A.DAT","STUDY2B.DAT"};
static u8 bank_buf[LOOK_FILE_MAX+1];

static int bounded(int value,int limit){return value>=-limit && value<=limit;}
static int valid_copy(const struct studio_copy *c)
{
    const look_t *l=&c->look;
    if(edit_check(c->values) || rx_check(c->x) || !l->name[0] || l->name[LOOK_NAME])return 0;
    for(int i=0;i<LOOK_NAME && l->name[i];i++)
        if(l->name[i]<32 || l->name[i]>126 || l->name[i]=='@')return 0;
    for(int i=0;i<12;i++)
        if(!bounded(l->sat[i],5)||!bounded(l->hue[i],7)||!bounded(l->light[i],7))return 0;
    return (l->wb_on==0||l->wb_on==1) && bounded(l->wb_ab,7) && bounded(l->wb_gm,7)
        && bounded(l->contrast,2) && bounded(l->sharpness,2) && bounded(l->shading,5)
        && bounded(l->shadows,7) && bounded(l->midtones,7) && bounded(l->highlights,7);
}
static void clear(struct studio_archive *a){for(u32 i=0;i<sizeof(*a);i++)((u8 *)a)[i]=0;a->home=-1;}

/* After a record's COPY_BYTES, sections: u8 tag, u8 0, u16 length, then length bytes. A tag this reader does not know is
 * skipped (a later version's field); a malformed one makes the generation unreadable.
 * SEC_BLEND: the base's and B's COPY_BYTES, the amount, the first STUDIO_ADJ_V1 adjustments.
 * SEC_V2, recipe format v2: u8 format (2), u8 n (fields per part), then one part (the recipe's own fields) or, with a
 * blend, four: its own, the base's, B's and the adjustments of those fields, each n bytes in recipemix.h's x[] order.
 * Fields past this reader's RX_COUNT are skipped (a later format appends them); fields an older writer did not have are
 * 0. Written only when a part is not all 0 */
#define SEC_BLEND 1
#define SEC_V2 2
#define V2_FORMAT 2
#define BLEND_BYTES (2*COPY_BYTES+1+STUDIO_ADJ_V1)
/* The workspace's adjustment of format v2 field i */
static int field_adj(int i){return i==RX_WB?WP_WBMODE:i==RX_KELVIN?WP_KELVIN:WP_HALATION+i-RX_HALATION;}
static int part_ok(const struct studio_copy *c)
{
    struct studio_copy t=*c;
    if(!t.look.name[0])t.look.name[0]='-';  /* a blend's base may have no name (Neutral) */
    return valid_copy(&t);
}
static void get_copy(struct studio_copy *c,const u8 *p){for(u32 j=0;j<COPY_BYTES;j++)((u8 *)c)[j]=p[j];}
/* The record's sections into *x (its own format v2 fields) and out (its blend, on 0 for none) */
static int read_sections(const u8 *p,u32 length,signed char x[RX_COUNT],struct studio_blend *out)
{
    u32 at=COPY_BYTES;
    for(u32 j=0;j<sizeof(*out);j++)((u8 *)out)[j]=0;
    for(int i=0;i<RX_COUNT;i++)x[i]=0;
    while(at<length){
        if(length-at<4 || p[at+1])return 0;
        u32 tag=p[at],n=(u32)p[at+2]|(u32)p[at+3]<<8;
        at+=4;
        if(n>length-at)return 0;
        if(tag==SEC_BLEND){
            if(n<BLEND_BYTES)return 0;
            get_copy(&out->base,p+at);
            get_copy(&out->b,p+at+COPY_BYTES);
            out->share=p[at+2*COPY_BYTES];
            for(u32 j=0;j<STUDIO_ADJ_V1;j++)out->adj[j]=(signed char)p[at+2*COPY_BYTES+1+j];
            if(out->share>100)return 0;
            out->on=1;
        }else if(tag==SEC_V2){
            u32 f=n>=2?p[at+1]:0,parts=f?(n-2)/f:0;
            if(n<2 || p[at]<V2_FORMAT || !f || (n-2)%f || (parts!=1 && parts!=4))return 0;
            for(u32 i=0;i<f && i<RX_COUNT;i++){
                const u8 *q=p+at+2+i;
                x[i]=(signed char)q[0];
                if(parts==4){
                    out->base.x[i]=(signed char)q[f];out->b.x[i]=(signed char)q[2*f];
                    out->adj[field_adj((int)i)]=(signed char)q[3*f];
                }
            }
            if(rx_check(x))return 0;
        }
        at+=n;
    }
    if(out->on){
        if(!part_ok(&out->base) || !part_ok(&out->b))return 0;
        for(u32 j=0;j<STUDIO_ADJ;j++)if(!bounded(out->adj[j],24))return 0;
    }
    return 1;
}
static int any(const signed char *v,u32 n){for(u32 i=0;i<n;i++)if(v[i])return 1;return 0;}
/* Copy c with its sections (a blend when on, format v2 fields when not all 0) into out: its length; *v2 set when the
 * format v2 section is there */
static u32 write_record(const struct studio_copy *c,const struct studio_blend *b,u8 *out,int *v2)
{
    u32 at=0;
    signed char adj[RX_COUNT];
    for(int i=0;i<RX_COUNT;i++)adj[i]=b->adj[field_adj(i)];
    for(u32 j=0;j<COPY_BYTES;j++)out[at++]=((const u8 *)c)[j];
    if(b->on){
        out[at++]=SEC_BLEND;out[at++]=0;out[at++]=(u8)BLEND_BYTES;out[at++]=(u8)(BLEND_BYTES>>8);
        for(u32 j=0;j<COPY_BYTES;j++)out[at++]=((const u8 *)&b->base)[j];
        for(u32 j=0;j<COPY_BYTES;j++)out[at++]=((const u8 *)&b->b)[j];
        out[at++]=b->share;
        for(u32 j=0;j<STUDIO_ADJ_V1;j++)out[at++]=(u8)b->adj[j];
    }
    *v2=any(c->x,RX_COUNT) || (b->on && (any(b->base.x,RX_COUNT) || any(b->b.x,RX_COUNT) || any(adj,RX_COUNT)));
    if(!*v2)return at;
    u32 parts=b->on?4:1,n=2+parts*RX_COUNT;
    out[at++]=SEC_V2;out[at++]=0;out[at++]=(u8)n;out[at++]=0;
    out[at++]=V2_FORMAT;out[at++]=RX_COUNT;
    const signed char *part[4]={c->x,b->base.x,b->b.x,adj};
    for(u32 k=0;k<parts;k++)
        for(int i=0;i<RX_COUNT;i++)out[at++]=(u8)part[k][i];
    return at;
}

/* One slot: 0 missing, -1 unreadable, 1 valid (decoded into out when out is given; its generation and CRC always into
 * *gen, *crc) */
static int read_slot(const omk_api *api,omk_mod *m,int slot,struct studio_archive *out,u32 *gen,u32 *crc)
{
    struct rec_head h;
    struct studio_copy c;
    int n=rec_load(api,m,paths[slot],rec_buf,REC_BUF);
    if(n<=0)return n;
    if(!rec_head_read(rec_buf,(u32)n,slot,&h) || h.kind!=REC_COLOUR || h.count>STUDIO_COPIES || (h.builtin_favs>>LOOK_MAX))
        return -1;
    if(out){clear(out);out->generation=h.generation;out->bank=h.bank;out->count=h.count;out->home=h.home;}
    u32 at=REC_HEAD,length,flags;
    const u8 *p;
    for(u32 i=0;i<h.count;i++){
        struct studio_blend b;
        if(!rec_next(rec_buf,&h,&at,&p,&length,&flags) || length<COPY_BYTES || (flags&~REC_FAV))return -1;
        get_copy(&c,p);
        if(!read_sections(p,length,c.x,&b) || !valid_copy(&c))return -1;
        if(out){out->copies[i]=c;out->blends[i]=b;out->fav[LOOK_MAX+i]=(u8)(flags&REC_FAV);}
    }
    if(at!=h.length-4)return -1;
    *gen=h.generation;*crc=looks_crc32(rec_buf,h.length-4);
    if(out){
        out->crc=*crc;
        for(u32 i=0;i<LOOK_MAX;i++)out->fav[i]=(u8)((h.builtin_favs>>i)&1);
    }
    return 1;
}
/* The newest valid slot: -1 none valid but a file there, 0 nothing, else 1 + slot */
static int newest(const omk_api *api,omk_mod *m,u32 *gen,u32 *crc)
{
    u32 g[2]={0,0},c[2]={0,0};
    int r[2];
    for(int s=0;s<2;s++)r[s]=read_slot(api,m,s,0,&g[s],&c[s]);
    int best=r[1]==1 && (r[0]!=1 || g[1]>g[0])?1:r[0]==1?0:-1;
    if(best<0)return r[0]||r[1]?-1:0;
    *gen=g[best];*crc=c[best];
    return 1+best;
}
int studio_read(const omk_api *api,omk_mod *m,u32 bank,struct studio_archive *out)
{
    u32 gen,crc;
    int at=newest(api,m,&gen,&crc);
    if(at>0){
        read_slot(api,m,at-1,out,&gen,&crc);
        if(out->bank!=bank){out->bank=bank;for(u32 i=0;i<LOOK_MAX;i++)out->fav[i]=0;}
        return 1;
    }
    clear(out);out->bank=bank;
    if(at<0){
        if(api->log)api->log(m,OMK_LOG_WARN,"studio: STUDY2A/B.DAT unreadable: kept as they are, library read only");
        return 0;
    }
    return 1;
}
int studio_write(const omk_api *api,omk_mod *m,struct studio_archive *next)
{
    u32 gen,crc;
    if(api->card_busy()!=0 || next->generation==0xffffffffu)return 0;
    /* Read back the mounted bank and the card's newest generation before touching either slot */
    omk_file *f=api->file_open(m,"STUDIO.BIN","r");
    if(!f)return 0;
    u32 n=api->file_read(f,bank_buf,sizeof(bank_buf));api->file_close(f);
    if(looks_crc32(bank_buf,n)!=next->bank)return 0;
    int at=newest(api,m,&gen,&crc);
    if(at<0)return 0;
    if(!at)gen=crc=0;
    if(gen!=next->generation || crc!=next->crc || next->count>STUDIO_COPIES)return 0;
    struct rec_head h={next->generation+1,next->bank,next->count,0,0,next->home,REC_COLOUR,REC_VERSION_MIN};
    for(u32 i=0;i<LOOK_MAX;i++)h.builtin_favs|=(u32)(next->fav[i]&1)<<i;
    u32 end=rec_open(rec_buf,&h);
    for(u32 i=0;i<next->count;i++){
        static u8 record[STUDIO_RECORD_MAX];   /* static: the core task's stack is not ours to size */
        int v2;
        u32 len=write_record(&next->copies[i],&next->blends[i],record,&v2);
        if(v2 && h.version!=REC_VERSION){h.version=REC_VERSION;rec_open(rec_buf,&h);}   /* the header again: v3 */
        if(!rec_put(rec_buf,REC_BUF,&end,record,len,next->fav[LOOK_MAX+i]?REC_FAV:0,REC_COLOUR))return 0;
    }
    u32 size=rec_close(rec_buf,end,&crc);
    if(!rec_store(api,m,paths[h.generation&1],rec_buf,size))return 0;
    next->generation=h.generation;next->crc=crc;
    return 1;
}
