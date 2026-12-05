#include "studioarchive.h"

static struct studio_archive scratch;
static u8 bank_buf[LOOK_FILE_MAX+1];
static const char *const paths[]={"STUDYA.DAT","STUDYB.DAT"};

static int bounded(int value,int limit){return value>=-limit && value<=limit;}
static int valid_copy(const struct studio_copy *c)
{
    const look_t *l=&c->look;
    if(edit_check(c->values) || !l->name[0] || l->name[LOOK_NAME])return 0;
    for(int i=0;i<LOOK_NAME && l->name[i];i++)
        if(l->name[i]<32 || l->name[i]>126 || l->name[i]=='@')return 0;
    for(int i=0;i<12;i++)
        if(!bounded(l->sat[i],5)||!bounded(l->hue[i],7)||!bounded(l->light[i],7))return 0;
    return (l->wb_on==0||l->wb_on==1) && bounded(l->wb_ab,7) && bounded(l->wb_gm,7)
        && bounded(l->contrast,2) && bounded(l->sharpness,2) && bounded(l->shading,5)
        && bounded(l->shadows,7) && bounded(l->midtones,7) && bounded(l->highlights,7);
}
static u32 checksum(const struct studio_archive *a)
{
    return looks_crc32((const u8 *)a,sizeof(*a)-sizeof(a->crc));
}
static int read_slot(const omk_api *api,omk_mod *m,int slot,struct studio_archive *a)
{
    omk_file *f=api->file_open(m,paths[slot],"r");
    if(!f)return 0;
    u8 extra;
    u32 size=api->file_read(f,a,sizeof(*a)), tail=api->file_read(f,&extra,1);
    api->file_close(f);
    if(size!=sizeof(*a) || tail || a->version!=1 || !a->generation ||
       (int)(a->generation&1)!=slot || a->count>STUDIO_COPIES || a->crc!=checksum(a))return -1;
    for(u32 i=0;i<a->count;i++)if(!valid_copy(&a->copies[i]))return -1;
    return 1;
}
int studio_read(const omk_api *api,omk_mod *m,u32 bank,struct studio_archive *out)
{
    int first=read_slot(api,m,0,out),second=read_slot(api,m,1,&scratch);
    if(second==1 && (first!=1 || scratch.generation>out->generation))*out=scratch;
    if(first==1 || second==1){
        if(out->bank!=bank){out->bank=bank;out->stars=0;}
        return 1;
    }
    for(u32 i=0;i<sizeof(*out);i++)((u8 *)out)[i]=0;
    out->version=1;out->bank=bank;
    return !first && !second;
}
int studio_write(const omk_api *api,omk_mod *m,struct studio_archive *next)
{
    static struct studio_archive disk;
    if(api->card_busy()!=0 || next->generation==0xffffffffu)return 0;
    /* Read back the mounted bank and generation before touching either slot. */
    omk_file *f=api->file_open(m,"STUDIO.BIN","r");
    if(!f)return 0;
    u32 n=api->file_read(f,bank_buf,sizeof(bank_buf));api->file_close(f);
    if(looks_crc32(bank_buf,n)!=next->bank || !studio_read(api,m,next->bank,&disk) ||
       disk.generation!=next->generation || disk.crc!=next->crc)return 0;
    next->generation++;
    next->crc=checksum(next);
    int slot=(int)(next->generation&1);
    f=api->file_open(m,paths[slot],"w");
    if(!f)return 0;
    n=api->file_write(f,next,sizeof(*next));api->file_close(f);
    return n==sizeof(*next) && read_slot(api,m,slot,&disk)==1 &&
           disk.generation==next->generation && disk.crc==next->crc;
}
