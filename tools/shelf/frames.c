#include "frames.h"
#include "draw.h"
/* Measurement/host storage, independent of the eventual core double buffer. */
static unsigned char storage[64*1024];
struct display_list frame;
void frame_begin(void) { display_begin(&frame,storage,sizeof storage); }
unsigned char *frame_data(void) { return storage; }
unsigned frame_bytes(void) { return display_finish(&frame); }
const struct editor_canvas outline_canvas={&frame,display_path,display_label};

#ifdef __wasm__
#define HOST(name) __attribute__((import_module("env"),import_name(#name)))
HOST(shelf_box) void full_box(void *,int,int,int,int,int,unsigned);
HOST(shelf_oval) void full_oval(void *,int,int,int,int,unsigned);
HOST(shelf_fade) void full_fade(void *,int,int,int,int,unsigned,unsigned);
HOST(shelf_type) void full_type(void *,int,int,int,int,enum shelf_font,int,unsigned,const char *);
#define FULL(call) if (!ctx) { call; return; }
#else
#define FULL(call) if (!ctx) return
#endif
void shelf_box(void *ctx,int x,int y,int w,int h,int r,unsigned rgb)
{
    FULL(full_box(ctx,x,y,w,h,r,rgb));
    if (w<=0 || h<=0) return;
    int a=4*x,b=1024-4*y,c=a+4*w,d=b-4*h;
    r*=4;
    if (r>2*w) r=2*w;
    if (r>2*h) r=2*h;
    if (!r) {
        const unsigned char ops[]={2,4,4,4,0};
        short xy[]={a,b,c,b,c,d,a,d};
        display_path(ctx,ops,xy,5,4,rgb<<8|255,0);
    } else {
        const unsigned char ops[]={2,4,10,4,10,4,10,4,10,0};
        short xy[]={a+r,b,c-r,b,c,b,c,b-r,c,d+r,c,d,c-r,d,a+r,d,a,d,a,d+r,a,b-r,a,b,a+r,b};
        display_path(ctx,ops,xy,10,13,rgb<<8|255,0);
    }
}
void shelf_oval(void *ctx,int x,int y,int w,int h,unsigned rgb)
{
    FULL(full_oval(ctx,x,y,w,h,rgb));
    if (w<=0 || h<=0) return;
    int rx=w*2,ry=h*2,cx=4*x+rx,cy=1024-4*y-ry;
    int u=(rx*552+500)/1000,v=(ry*552+500)/1000;
    const unsigned char ops[]={2,12,12,12,12,0};
    short xy[]={cx+rx,cy,cx+rx,cy+v,cx+u,cy+ry,cx,cy+ry,cx-u,cy+ry,cx-rx,cy+v,cx-rx,cy,
                cx-rx,cy-v,cx-u,cy-ry,cx,cy-ry,cx+u,cy-ry,cx+rx,cy-v,cx+rx,cy};
    display_path(ctx,ops,xy,6,13,rgb<<8|255,0);
}
void shelf_fade(void *ctx,int x,int y,int w,int h,unsigned left,unsigned right)
{
    FULL(full_fade(ctx,x,y,w,h,left,right));
    int bands=w<4?w:4;
    for (int i=0;i<bands;i++) {
        unsigned rgb=0;
        for (int shift=0;shift<=16;shift+=8) {
            unsigned a=(left>>shift)&255,b=(right>>shift)&255;
            rgb|=((a*(2*bands-2*i-1)+b*(2*i+1))/(2*bands))<<shift;
        }
        int start=w*i/bands;
        shelf_box(ctx,x+start,y,w*(i+1)/bands-start,h,0,rgb);
    }
}
void shelf_type(void *ctx,int x,int y,int size,int width,enum shelf_font font,int centre,unsigned rgb,const char *s)
{
    FULL(full_type(ctx,x,y,size,width,font,centre,rgb,s));
    (void)font;
    display_type(ctx,x,y,size*3/4,width,centre,rgb<<8|255,s);
}
