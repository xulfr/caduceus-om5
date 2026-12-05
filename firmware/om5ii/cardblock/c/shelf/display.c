#include "display.h"
typedef uint8_t u8;
typedef uint16_t u16;
#include "../roll_font.h"

static void le16(u8 *p, unsigned v) { p[0]=v; p[1]=v>>8; }
static void le32(u8 *p, unsigned v) { le16(p,v); le16(p+2,v>>16); }

/* q / 4 as IEEE-754 single bits, q 0..64: no floating point, so the camera
 * code links without a soft-float runtime. */
static uint32_t quarter_bits(unsigned q)
{
    unsigned e=0;
    if (!q) return 0;
    while (q>>(e+1)) e++;
    return (uint32_t)(125+e)<<23 | ((q<<(23-e))&0x7fffffu);
}

void display_begin(struct display_list *d, u8 *buffer, unsigned capacity)
{
    *d=(struct display_list){buffer,capacity,64,0,capacity<64,256,256};
    if (d->failed) return;
    for (unsigned i=0;i<64;i++) buffer[i]=0;
    le16(buffer,1); le16(buffer+2,1); le16(buffer+4,256); le16(buffer+6,256);
}

void display_begin_full(struct display_list *d,u8 *buffer,unsigned capacity)
{
    display_begin(d,buffer,capacity);
    if (d->failed) return;
    d->width=720; d->height=480;
    le16(buffer+4,d->width); le16(buffer+6,d->height);
}

unsigned display_finish(struct display_list *d)
{
    if (d->failed || !d->records) return 0;
    le16(d->data+8,d->records);
    le32(d->data+12,d->used-64);
    return d->used;
}

void display_path(void *ctx,const u8 *ops,const short *xy,unsigned ns,unsigned np,
                  unsigned rgba,unsigned quarter_width)
{
    struct display_list *d=ctx;
    if (d->failed) return;
    if (!ns || ns>352 || np>320 || ops[0]!=2 || quarter_width>64 || d->records==65535)
        goto invalid;
    unsigned points=0;
    for (unsigned i=0;i<ns;i++) {
        switch (ops[i]) {
        case 0: break;
        case 2: case 4: points++; break;
        case 10: points+=2; break;
        case 12: points+=3; break;
        default: goto invalid;
        }
    }
    if (points!=np) goto invalid;
    unsigned aligned=(ns+3)&~3u, size=16+aligned+4*np;
    if (size>d->capacity-d->used) goto invalid;
    for (unsigned i=0;i<np;i++) {
        if ((unsigned)xy[2*i]>4*d->width || (unsigned)xy[2*i+1]>4*d->height) goto invalid;
    }
    u8 *p=d->data+d->used;
    p[0]=quarter_width?3:1; p[1]=0; le16(p+2,0); le32(p+4,rgba);
    le32(p+8,quarter_bits(quarter_width)); le16(p+12,ns); le16(p+14,np);
    for (unsigned i=0;i<aligned;i++) p[16+i]=i<ns?ops[i]:0;
    for (unsigned i=0;i<2*np;i++) le16(p+16+aligned+2*i,xy[i]);
    d->used+=size; d->records++;
    return;
invalid:
    d->failed=1;
}

static int glyph(unsigned char c) { return c>=32 && c<=126 ? c-32 : '?'-32; }

void display_type(struct display_list *d,int x,int baseline,int cap,int width,int centre,
                  unsigned rgba,const char *str)
{
    int advance=0;
    for (const char *s=str;*s;s++) advance+=rf_adv[glyph(*s)];
    if (!advance || cap<=0 || width<=0) return;
    /* Fixed-point run scale; squeeze only horizontally when constrained. */
    int sy=4*cap*256/RF_CAP, sx=sy;
    if (advance*sx>width*1024) sx=width*1024/advance;
    int origin=x*1024-(centre?advance*sx/2:0);
    for (;*str;str++) {
        int g=glyph(*str);
        const u8 *p=rf_data+rf_off[g];
        static u8 ops[352]; static short xy[640];   /* 1.6 KB off the GUI task's stack (one drawer) */
        unsigned ns=0,np=0, contours=*p++;
        for (unsigned c=0;c<contours;c++) {
            unsigned n=*p++;
            if (np+n>320 || ns+n+1>352) { d->failed=1; return; }
            for (unsigned i=0;i<n;i++) {
                ops[ns++]=i?4:2;
                xy[2*np]=(origin+(int8_t)*p++*sx)/256;
                xy[2*np+1]=((int)d->height-baseline)*4+(int8_t)*p++*sy/256;
                np++;
            }
            ops[ns++]=0;
        }
        if (ns) display_path(d,ops,xy,ns,np,rgba,0);
        origin+=rf_adv[g]*sx;
    }
}

void display_label(void *ctx,int x,int y,int size,unsigned rgba,const char *s)
{
    display_type(ctx,x,y,size,256-x,0,rgba,s);
}
