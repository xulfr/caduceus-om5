#include "studioui.h"
#include "effects.h"
#include "colmap.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/editor.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/draw.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/display.h"

/* Colour tokens (spec 8.1, tools/profile-studio/design/STUDIO-UX-SPEC.md). T_GOLD is the accent, whatever its hue:
 * it only means where the D-pad acts, what is applied or unsaved, the focused value and what OK does. The palette
 * (owner, 2026-12-07: "not sure about all this brown and yellow, something easier on the eyes"; navy and peach chosen,
 * the others a setting): [CADCOLOR] palette = navy (the default), slate (and teal), graphite (and blue) or warm (the
 * first brown and gold). Cool neutrals keep the chrome out of the way of the colours being judged */
/* The palettes, in token order: BG, SURFACE, RAISED, LINE, CREAM, MUTED, DIM, GOLD (the accent), INK, ALERT, FILL */
struct st_pal { unsigned bg, surface, raised, line, cream, muted, dim, gold, ink, alert, fill; };
static const struct st_pal st_pals[STUDIO_PALETTES]={
    {0x12100cu,0x1c1913u,0x2a251cu,0x3b352au,0xf3eddbu,0xa99f8bu,0x6f6757u,0xe2b866u,0x14110du,0xe8876au,0x3a3223u},
    {0x111418u,0x191d23u,0x242a32u,0x353d47u,0xedf0f4u,0x9da7b3u,0x66707cu,0x5fcabbu,0x0c0f12u,0xef8a76u,0x21323au},
    {0x121214u,0x1b1b1fu,0x27272cu,0x393940u,0xf2f2f4u,0xa6a6aeu,0x6c6c75u,0x74aaffu,0x0b0b0du,0xff8a7au,0x232b38u},
    {0x0f1522u,0x172033u,0x212c42u,0x303c55u,0xeef2fau,0x9ca8c0u,0x627089u,0xf4bc8cu,0x0b101au,0xff8f80u,0x24324au},
};
static const char *const st_pal_names[STUDIO_PALETTES]={"warm","slate","graphite","navy"};
static const struct st_pal *pal=&st_pals[STUDIO_PALETTE_DEFAULT];
int studio_palette(const char *name)
{
    for(int k=0;name&&k<STUDIO_PALETTES;k++){
        const char *a=name,*b=st_pal_names[k];
        while(*a&&*b&&(*a|32)==*b){a++;b++;}
        if(!*a&&!*b){pal=&st_pals[k];return k;}
    }
    pal=&st_pals[STUDIO_PALETTE_DEFAULT];
    return -1;
}
int studio_palette_set(int k)
{
    if(k<0||k>=STUDIO_PALETTES)return -1;
    pal=&st_pals[k];
    return k;
}
int studio_palette_now(void){return (int)(pal-st_pals);}
const char *studio_palette_label(int k)
{
    static const char *const l[STUDIO_PALETTES]={"Warm","Slate","Graphite","Navy"};
    return k>=0&&k<STUDIO_PALETTES?l[k]:"";
}
#define T_BG (pal->bg)
#define T_SURFACE (pal->surface)
#define T_RAISED (pal->raised)
#define T_LINE (pal->line)
#define T_CREAM (pal->cream)
#define T_MUTED (pal->muted)
#define T_DIM (pal->dim)
#define T_GOLD (pal->gold)
#define T_INK (pal->ink)
#define T_ALERT (pal->alert)
#define T_FILL (pal->fill)
#define rgba(c) ((c)<<8|255u)
int display_advance(int cap,const char *s);
static void label(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    display_type(d,x,y,cap,width,0,rgba(colour),s);
}
/* Right-aligned at x; squeezed into width like label. Returns the width drawn */
static int label_right(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    int w=display_advance(cap,s);
    if(w>width)w=width;
    display_type(d,x-w,y,cap,width,0,rgba(colour),s);
    return w;
}
/* Path signs: one filled record each, in screen pixels (y down) */
static void sign(struct display_list *d,const int *p,unsigned n,unsigned colour)
{
    unsigned char ops[12];short xy[22];
    if(n>10)n=10;
    for(unsigned i=0;i<n;i++){ops[i]=i?4:2;xy[2*i]=(short)(4*p[2*i]);xy[2*i+1]=(short)(4*((int)d->height-p[2*i+1]));}
    ops[n]=0;
    display_path(d,ops,xy,n+1,n,rgba(colour),0);
}
static void st_dot(struct display_list *d,int x,int y,int r,unsigned colour){shelf_oval(d,x-r,y-r,2*r,2*r,colour);}
/* A chevron (> or <) as a filled outline, centred on x, y */
static void st_chevron(struct display_list *d,int x,int y,int s,int left,unsigned colour)
{
    int k=left?-1:1,a=x-k*s/2,b=x+k*s/2,t=2*k;
    int p[]={a,y-s,b,y,a,y+s,a-t,y+s,b-t,y,a-t,y-s};
    if(left){for(int i=0;i<3;i++){int u=p[2*i],v=p[2*i+1];p[2*i]=p[10-2*i];p[2*i+1]=p[11-2*i];p[10-2*i]=u;p[11-2*i]=v;}}
    sign(d,p,6,colour);
}
/* A triangle pointing 0 up, 1 right, 2 down, 3 left */
static void st_tri(struct display_list *d,int x,int y,int s,int dir,unsigned colour)
{
    int h=s*7/10,p[6];
    if(dir==0){int q[]={x,y-s,x+s,y+h,x-s,y+h};for(int i=0;i<6;i++)p[i]=q[i];}
    else if(dir==2){int q[]={x,y+s,x-s,y-h,x+s,y-h};for(int i=0;i<6;i++)p[i]=q[i];}
    else if(dir==1){int q[]={x+s,y,x-h,y+s,x-h,y-s};for(int i=0;i<6;i++)p[i]=q[i];}
    else {int q[]={x-s,y,x+h,y-s,x+h,y+s};for(int i=0;i<6;i++)p[i]=q[i];}
    sign(d,p,3,colour);
}
/* A five-pointed star of radius r */
static void st_star(struct display_list *d,int x,int y,int r,unsigned colour)
{
    static const signed char unit[20]={0,-100,26,-36,95,-31,42,14,59,81,0,45,-59,81,-42,14,-95,-31,-26,-36};
    int p[20];
    for(int i=0;i<20;i++)p[i]=(i&1?y:x)+unit[i]*r/100;
    sign(d,p,10,colour);
}
/* A small film can, h high, in the look's jacket colour: the identity mark beside a name */
static void st_can(struct display_list *d,int x,int y,int h,unsigned jacket)
{
    int w=h*66/100;
    shelf_box(d,x+w/4,y,w/2,h*12/100,1,0x77705fu);
    shelf_box(d,x,y+h/10,w,h*9/10,3,0xd9d2bfu);
    shelf_box(d,x,y+h*18/100,w,h/5,0,jacket);
    shelf_box(d,x,y+h*74/100,w,h*18/100,0,jacket);
}
/* A section label (FAVOURITES, FRONT): muted, small */
static void st_section(struct display_list *d,int x,int y,const char *s){label(d,x,y,14,240,T_MUTED,s);}
/* A list row 38 px high from y: the raised fill when selected, the 3 px gold bar when it also has focus. The name at
 * cap 16 (15 for commands), the value right-aligned, and a chevron when the row opens something */
enum { ROW_SELECTED=1, ROW_FOCUS=2, ROW_OPENS=4, ROW_ALERT=8, ROW_OFF=16 };
static void st_row(struct display_list *d,int x,int y,int w,int flags,const char *name,const char *value)
{
    int on=flags&ROW_SELECTED;
    if(on)shelf_box(d,x,y+2,w,34,5,T_RAISED);
    if(on&&(flags&ROW_FOCUS))shelf_box(d,x,y+2,3,34,1,T_GOLD);
    unsigned c=flags&ROW_OFF?T_DIM:flags&ROW_ALERT?T_ALERT:on?T_CREAM:T_MUTED;
    int right=x+w-(flags&ROW_OPENS?30:14);
    if(flags&ROW_OPENS)st_chevron(d,x+w-16,y+20,5,0,on?T_CREAM:T_MUTED);
    int vw=value&&*value?label_right(d,right,y+25,14,w/2-14,flags&ROW_OFF?T_DIM:on&&(flags&ROW_FOCUS)?T_GOLD:T_CREAM,value)+12:0;
    label(d,x+16,y+26,15,right-vw-x-16,c,name);
}
/* A sheet: the frame centred on the screen with its title; returns the y of its first row (rows by st_row, 38 apart) */
static int st_sheet(struct display_list *d,int rows,int alert,const char *title,const char *body)
{
    int w=420,h=64+(body?28:0)+38*rows,x=360-w/2,y=240-h/2;
    if(y<60)y=60;
    shelf_box(d,x-2,y-2,w+4,h+4,11,alert?T_ALERT:T_LINE);
    shelf_box(d,x,y,w,h,10,T_SURFACE);
    label(d,x+22,y+36,17,w-44,alert?T_ALERT:T_CREAM,title);
    if(body)label(d,x+22,y+62,14,w-44,T_MUTED,body);
    return y+52+(body?28:0);
}
/* Key hints: at most four (three on the pages; the see-through's four), on one line at baseline 458, in the order OK, D-pad, INFO. A key is text, or one of the
 * D-pad signs; the first action (what OK does) is gold */
#define K_UD "\x01"
#define K_LR "\x02"
#define K_RIGHT "\x03"
#define K_LEFT "\x04"
struct st_hint { const char *key, *action; };
static void st_hints(struct display_list *d,const struct st_hint *h,int n)
{
    int x=28;
    if(n>5)n=5;
    for(int i=0;i<n;i++){
        const char *k=h[i].key;int w;
        if(k[0]>=1&&k[0]<=4&&!k[1]){
            w=k[0]<=2?40:26;
            shelf_box(d,x,439,w,24,4,T_LINE);
            if(k[0]==1){st_tri(d,x+12,451,5,0,T_CREAM);st_tri(d,x+28,451,5,2,T_CREAM);}
            else if(k[0]==2){st_tri(d,x+12,451,5,3,T_CREAM);st_tri(d,x+28,451,5,1,T_CREAM);}
            else st_tri(d,x+13,451,6,k[0]==3?1:3,T_CREAM);
        }else{
            w=display_advance(12,k)+14;
            shelf_box(d,x,439,w,24,4,T_LINE);
            display_type(d,x+w/2,456,12,w,1,rgba(T_CREAM),k);
        }
        x+=w+9;
        int aw=display_advance(16,h[i].action);
        label(d,x,457,16,200,i?T_MUTED:T_GOLD,h[i].action);
        x+=(aw>200?200:aw)+(n>4?14:24);   /* five keys (Live View): closer, to stay inside 720 */
    }
}
/* The header: CADUCEUS, the page on the right, the divider */
static void st_header(struct display_list *d,const char *right,unsigned colour)
{
    label(d,28,32,14,120,T_GOLD,"CADUCEUS");
    if(right)label_right(d,692,32,14,300,colour,right);
    shelf_box(d,28,46,664,1,0,T_LINE);
}
#define HINTS2(dl,...) do{const struct st_hint h_[]={__VA_ARGS__};st_hints(dl,h_,(int)(sizeof h_/sizeof h_[0]));}while(0)

/* The library's summary (spec 5.1): swatches, a small curve and up to four plain lines */
static const short sector_hue[12]={56,36,18,2,320,282,228,205,188,166,122,84};
static unsigned hsl(int h,int s,int l)
{
    h%=360;if(h<0)h+=360;
    s=s<0?0:s>100?100:s;l=l<0?0:l>100?100:l;
    int c=(100-(2*l-100<0?100-2*l:2*l-100))*s/100,hm=h%120-60,x=c*(60-(hm<0?-hm:hm))/60,m=l-c/2,r=0,g=0,b=0;
    if(h<60){r=c;g=x;}else if(h<120){r=x;g=c;}else if(h<180){g=c;b=x;}else if(h<240){g=x;b=c;}else if(h<300){r=x;b=c;}
    else{r=c;b=x;}
    return (unsigned)((r+m)*255/100)<<16|(unsigned)((g+m)*255/100)<<8|(unsigned)((b+m)*255/100);
}
/* Sine of whole degrees x 1000 (Bhaskara's approximation, within 0.2 %) */
static int isin(int a)
{
    a%=360;if(a<0)a+=360;
    int neg=a>=180;if(neg)a-=180;
    int v=4000*a*(180-a)/(40500-a*(180-a));
    return neg?-v:v;
}
/* The wheels' 12 colours 30 degrees apart (owner, round 12: the camera's hues are not, so the dots were bunched): Yellow
 * at the top, clockwise. A hue between two colours' hues sits between their places in proportion */
static int wrap360(int a){a%=360;return a<0?a+360:a;}
static int hue_angle(int h)
{
    h=wrap360(h);
    for(int k=0;k<12;k++){
        int hi=sector_hue[k],span=wrap360(hi-sector_hue[(k+1)%12]),off=wrap360(hi-h);
        if(off<=span)return wrap360(90-30*k-(span?30*off/span:0));
    }
    return h;
}
static int angle_hue(int a)
{
    a=wrap360(a);
    for(int k=0;k<12;k++){
        int off=wrap360(90-30*k-a);
        if(off<30)return wrap360(sector_hue[k]-wrap360(sector_hue[k]-sector_hue[(k+1)%12])*off/30);
    }
    return a;
}
/* A colour wheel's rim: segs pieces between radius R and R - ring, each the hue its place shows (hue_angle); the inside
 * filled with `inside` */
static void wheel_rim(struct display_list *d,int cx,int cy,int R,int ring,int segs,unsigned inside)
{
    for(int i=0;i<segs;i++){
        int a0=360*i/segs,a1=360*(i+1)/segs,r=R-ring;
        int p[]={cx+R*isin(a0+90)/1000,cy-R*isin(a0)/1000,cx+R*isin(a1+90)/1000,cy-R*isin(a1)/1000,
                 cx+r*isin(a1+90)/1000,cy-r*isin(a1)/1000,cx+r*isin(a0+90)/1000,cy-r*isin(a0)/1000};
        sign(d,p,4,hsl(angle_hue((a0+a1)/2),62,52));
    }
    st_dot(d,cx,cy,R-ring,inside);
}
/* The point at hue a and f (0..1000 of radius r) of a wheel */
static int wheel_x(int cx,int r,int a,int f){return cx+r*f/1000*isin(hue_angle(a)+90)/1000;}
static int wheel_y(int cy,int r,int a,int f){return cy-r*f/1000*isin(hue_angle(a))/1000;}
static void st_line(struct display_list *d,int x0,int y0,int x1,int y1,int quarter,unsigned colour)
{
    const unsigned char o[]={2,4};
    short p[]={(short)(4*x0),(short)(4*((int)d->height-y0)),(short)(4*x1),(short)(4*((int)d->height-y1))};
    display_path(d,o,p,2,2,rgba(colour),(unsigned)quarter);
}
/* The curve's height (0..1000) at x (0..1000): the five tone points joined by a monotone cubic (Fritsch-Carlson
 * tangents, so no flat step at a point and no overshoot between two), bent by contrast as a sine about the middle */
static int curve_at(const int t[6],int x)
{
    int p[5]={t[0]*20,250+t[1]*22,500+t[2]*22,750+t[3]*22,1000+t[4]*20},m[5],dl[4];
    int seg=x/250<4?x/250:3,f=(x-250*seg)*4;           /* f: 0..1000 within the segment */
    for(int i=0;i<4;i++)dl[i]=p[i+1]-p[i];
    m[0]=dl[0];m[4]=dl[3];
    for(int i=1;i<4;i++){
        if((dl[i-1]<0)!=(dl[i]<0) || !dl[i-1] || !dl[i])m[i]=0;
        else{
            int a=dl[i-1]<0?-dl[i-1]:dl[i-1],b=dl[i]<0?-dl[i]:dl[i],lim=3*(a<b?a:b);
            m[i]=(dl[i-1]+dl[i])/2;
            if(m[i]>lim)m[i]=lim;
            if(m[i]<-lim)m[i]=-lim;
        }
    }
    int f2=f*f/1000,f3=f2*f/1000;
    int h00=2*f3-3*f2+1000,h10=f3-2*f2+f,h01=3*f2-2*f3,h11=f3-f2;
    int y=(h00*p[seg]+h10*m[seg]+h01*p[seg+1]+h11*m[seg+1])/1000;
    int u=x%500*2,q=u*(1000-u)/1000,sine=16*q*1000/(5000-4*q);
    if(x>=500)sine=-sine;
    y-=t[5]*45*sine/1000;
    return y<0?0:y>1000?1000:y;
}
static int curve_y(const int t[6],int i){return curve_at(t,i*50);}
/* The tone curve in a w x h box: quarter grid, the straight line for reference, the curve filled beneath, its five
 * points. focus: the point a control moves (0..4) gold, 5 the whole curve (contrast), -1 none */
#define ST_CURVE_N 40
static void curve_box(struct display_list *d,int x,int y,int w,int h,const int t[6],int focus,const int *start)
{
    /* static: drawing runs only on the camera's UI task, whose stack is small and not ours to size */
    static unsigned char ops[ST_CURVE_N+4];static short xy[2*(ST_CURVE_N+3)],g[2*(ST_CURVE_N+1)];
    int H=(int)d->height,ix=x+6,iy=y+6,iw=w-12,ih=h-12;
    shelf_box(d,x,y,w,h,6,T_SURFACE);

    for(int k=1;k<4;k++){
        shelf_box(d,ix+iw*k/4,iy,1,ih,0,T_LINE);
        shelf_box(d,ix,iy+ih*k/4,iw,1,0,T_LINE);
    }
    {const unsigned char o[]={2,4};short p[]={(short)(4*ix),(short)(4*(H-iy-ih)),(short)(4*(ix+iw)),(short)(4*(H-iy))};
     display_path(d,o,p,2,2,rgba(T_DIM),4);}
    for(int i=0;i<=ST_CURVE_N;i++){
        ops[i]=i?4:2;
        xy[2*i]=(short)(4*ix+4*iw*i/ST_CURVE_N);
        xy[2*i+1]=(short)(4*(H-iy-ih)+4*ih*curve_at(t,i*1000/ST_CURVE_N)/1000);
    }
    /* the fill: the curve, then down the right side and back along the floor */
    ops[ST_CURVE_N+1]=4;ops[ST_CURVE_N+2]=4;ops[ST_CURVE_N+3]=0;
    xy[2*ST_CURVE_N+2]=(short)(4*(ix+iw));xy[2*ST_CURVE_N+3]=(short)(4*(H-iy-ih));
    xy[2*ST_CURVE_N+4]=(short)(4*ix);xy[2*ST_CURVE_N+5]=(short)(4*(H-iy-ih));
    display_path(d,ops,xy,ST_CURVE_N+4,ST_CURVE_N+3,rgba(T_FILL),0);
    if(focus>=0&&focus<5){                  /* the part of the curve the selected point moves: a gold floor under it */
        int a=focus?focus-1:0,b=focus<4?focus+1:4;
        shelf_box(d,ix+iw*a/4,iy,1,ih,0,T_DIM);shelf_box(d,ix+iw*b/4-1,iy,1,ih,0,T_DIM);
        shelf_box(d,ix+iw*a/4,iy+ih-3,iw*(b-a)/4,4,1,T_GOLD);
    }
    int moved=0;
    for(int k=0;start&&k<6;k++)moved|=start[k]!=t[k];
    if(moved){                              /* where it started: a dim line under the curve */
        for(int i=0;i<=ST_CURVE_N;i++){
            g[2*i]=xy[2*i];
            g[2*i+1]=(short)(4*(H-iy-ih)+4*ih*curve_at(start,i*1000/ST_CURVE_N)/1000);
        }
        display_path(d,ops,g,ST_CURVE_N+1,ST_CURVE_N+1,rgba(T_MUTED),4);
    }
    display_path(d,ops,xy,ST_CURVE_N+1,ST_CURVE_N+1,rgba(focus==5?T_GOLD:T_CREAM),10);
    for(int k=0;k<5;k++){
        int px=ix+iw*k/4,py=iy+ih-ih*curve_at(t,250*k)/1000;
        if(k==focus){st_dot(d,px,py,7,T_GOLD);st_dot(d,px,py,3,T_SURFACE);}
        else st_dot(d,px,py,4,T_CREAM);
    }
}
/* The freeform curve over the box curve_box drew (x, y, w, h as given it): a gold line through its points, the point
 * chosen in Points mode ringed (sel -1 none) */
static void points_box(struct display_list *d,int x,int y,int w,int h,const struct rx_curve *c,int sel)
{
    static unsigned char ops[ST_CURVE_N+1];static short xy[2*(ST_CURVE_N+1)];   /* static: the UI task's stack */
    int H=(int)d->height,ix=x+6,iy=y+6,iw=w-12,ih=h-12;
    if(!c->n||rc_check(c))return;
    for(int i=0;i<=ST_CURVE_N;i++){
        ops[i]=i?4:2;
        xy[2*i]=(short)(4*ix+4*iw*i/ST_CURVE_N);
        xy[2*i+1]=(short)(4*(H-iy-ih)+4*ih*rc_eval(c,rc_lin(255*i/ST_CURVE_N))/1023);
    }
    display_path(d,ops,xy,ST_CURVE_N+1,ST_CURVE_N+1,rgba(T_GOLD),6);
    for(int k=0;k<c->n;k++){
        int px=ix+iw*c->pt[2*k]/255,py=iy+ih-ih*c->pt[2*k+1]/255;
        if(k==sel){st_dot(d,px,py,7,T_GOLD);st_dot(d,px,py,3,T_SURFACE);}
        else st_dot(d,px,py,4,T_GOLD);
    }
}
static const char *curve_word(const int t[6])
{
    int any=0;
    for(int i=0;i<6;i++)any|=t[i];
    if(!any)return "Straight";
    if(t[5]>0||(t[1]<0&&t[3]>0))return "S-curve";
    if(t[5]<0||(t[1]>0&&t[3]<0))return "Soft";
    if(t[0]>0)return "Faded";
    return "Custom";
}
static void ln_put(char *b,int cap,int *n,const char *s){while(*s&&*n+1<cap)b[(*n)++]=*s++;b[*n]=0;}
static void ln_num(char *b,int cap,int *n,int v,int sign)
{
    char t[6];int m=0;
    if(v<0){t[m++]='-';v=-v;}else if(sign&&v)t[m++]='+';
    if(v>=10)t[m++]=(char)('0'+v/10%10);
    t[m++]=(char)('0'+v%10);t[m]=0;ln_put(b,cap,n,t);
}
/* Twelve swatches of the recipe's colours w wide, h high: the camera's on top, the recipe's below (one row: recipe only
 * when camera 0) */
static void swatches(struct display_list *d,int x,int y,int w,int h,const struct recipe *r,int camera)
{
    int sw=w/12,top=camera?h*45/100:0;
    for(int i=0;i<12;i++){
        if(camera)shelf_box(d,x+i*sw,y,sw-2,top,0,hsl(sector_hue[i],62,52));
        shelf_box(d,x+i*sw,y+top,sw-2,h-top,0,hsl(sector_hue[i]+4*r->v[EV_HUE+i],62+7*r->look.sat[i],52+3*r->v[EV_LIGHT+i]));
    }
}
/* The selected recipe's summary at X: swatches (or the mono ramp), the curve and its lines */
static void draw_summary(struct display_list *d,const struct studio_style *s,int X)
{
    char line[4][32];int nl=0,t[6];
    for(int i=0;i<4;i++)line[i][0]=0;
    if(s->mono){
        const struct mono_look *m=s->mono_sel;char num[8];int n;
        if(!m)return;
        static const short tint[5][2]={{0,0},{32,30},{215,22},{280,18},{120,16}};
        int k=m->v[MC_TONING]>=0&&m->v[MC_TONING]<=4?m->v[MC_TONING]:0;
        t[0]=0;t[1]=m->v[MC_SHADOW];t[2]=m->v[MC_MID];t[3]=m->v[MC_HIGH];t[4]=0;t[5]=m->v[MC_CONTRAST];
        for(int i=0;i<12;i++)shelf_box(d,X+i*28,136,26,34,0,hsl(tint[k][0],tint[k][1],6+curve_y(t,i*20/11)*88/1000));
        n=0;if(m->v[MC_FILTER]){ln_put(line[nl],32,&n,mono_text(MC_FILTER,m->v[MC_FILTER],num));ln_put(line[nl],32,&n," filter ");
            ln_put(line[nl],32,&n,mono_text(MC_LEVEL,m->v[MC_LEVEL],num));}else ln_put(line[nl],32,&n,"No filter");nl++;
        if(k){n=0;ln_put(line[nl],32,&n,mono_text(MC_TONING,k,num));ln_put(line[nl],32,&n," toning");nl++;}
        if(m->v[MC_GRAIN]){n=0;ln_put(line[nl],32,&n,"Grain ");ln_put(line[nl],32,&n,mono_text(MC_GRAIN,m->v[MC_GRAIN],num));nl++;}
        if(m->v[MC_SHADING]&&nl<3){n=0;ln_put(line[nl],32,&n,"Vignette ");ln_num(line[nl],32,&n,m->v[MC_SHADING],1);nl++;}
    }else{
        const struct recipe *r=&s->sel;int hues=0,bands=0,n;
        for(int i=0;i<12;i++)hues+=r->v[EV_HUE+i]||r->look.sat[i]||r->v[EV_LIGHT+i];
        swatches(d,X,136,336,34,r,1);
        for(int b=0;b<3;b++)bands+=r->v[EV_TINTS+2*b+1]!=0;
        t[0]=r->v[EV_BLACKS];t[1]=r->look.shadows;t[2]=r->look.midtones;t[3]=r->look.highlights;t[4]=r->v[EV_WHITES];
        t[5]=r->look.contrast;
        if(hues){n=0;ln_num(line[nl],32,&n,hues,0);ln_put(line[nl],32,&n,hues>1?" hues adjusted":" hue adjusted");nl++;}
        if(bands){n=0;ln_put(line[nl],32,&n,"Split tone, ");ln_num(line[nl],32,&n,bands,0);ln_put(line[nl],32,&n,bands>1?" bands":" band");nl++;}
        if(r->look.wb_on&&(r->look.wb_ab||r->look.wb_gm)){n=0;ln_put(line[nl],32,&n,"WB A");ln_num(line[nl],32,&n,r->look.wb_ab,1);
            ln_put(line[nl],32,&n," G");ln_num(line[nl],32,&n,r->look.wb_gm,1);nl++;}
        if(r->v[EV_SHARP]&&nl<3){n=0;ln_put(line[nl],32,&n,"Sharpness ");ln_num(line[nl],32,&n,r->v[EV_SHARP],1);nl++;}
    }
    {int n=0;ln_put(line[nl],32,&n,"Curve: ");ln_put(line[nl],32,&n,curve_word(t));nl++;}
    curve_box(d,X,186,128,104,t,-1,0);
    for(int i=0;i<nl;i++)label(d,X+142,208+26*i,15,192,T_CREAM,line[i]);
}
static int lib_fav(const struct studio_style *s,int it)
{
    if(it<0)return 0;
    if(it<s->colour_count)return s->colour_favs&&s->colour_favs[it];
    return s->mono_favs&&s->mono_favs[it-s->colour_count];
}
/* The Camera tab's mode k: its UI number, its name (static text for one we do not know), whether it is offered now */
static const char *stock_at(const struct studio_style *s,int k,unsigned *mode,int *offered)
{
    static char other[16];
    const char *name;
    int n=0;
    *mode=k>=0&&k<s->stock_n&&s->stock_mode?s->stock_mode[k]:255u;
    *offered=k>=0&&k<s->stock_n&&s->stock_on&&s->stock_on[k];
    name=lib_mode_name(*mode);
    if(name)return name;
    ln_put(other,16,&n,"Mode ");ln_num(other,16,&n,(int)*mode,0);
    return other;
}
/* A mode's swatch: its colour, an ART filter's split with a lighter half; dimmed when not offered now */
static void stock_swatch(struct display_list *d,int x,int y,int w,unsigned mode,int offered)
{
    unsigned c=lib_mode_rgb(mode);
    if(!offered)c=(c>>1&0x7f7f7fu)+(T_SURFACE>>1&0x7f7f7fu);
    shelf_box(d,x,y,w,w,4,c);
    if(lib_mode_art(mode))shelf_box(d,x+w/2,y+3,w/2-3,w-6,2,(c>>1&0x7f7f7fu)+(T_CREAM>>1&0x7f7f7fu));
}
/* The library (spec 5.1): the sectioned list on the left, the selected recipe on the right */
static void draw_library(struct display_list *d,const struct shelf *v,const char names[][SHELF_NAME+1],
                    const char *applied,const struct studio_style *s)
{
    const struct lib_list *l=s->lib;
    const int y0=100,y1=432,L=28,R=330,view=y1-y0,X=360;
    int selected_top=0,acc=0,sel=lib_find(l,s->lib_item);
    char cp[]="Colour Profile 1",mp[]="Monochrome 1";
    cp[15]+=(char)v->slot;mp[11]+=(char)v->slot;
    if(sel<0)sel=lib_step(l,0,1);
    {   /* two menus in place of the old banner (owner, round 12): the halves RECIPES | INGREDIENTS on top (rear dial),
           the half in use gold and underlined; a rule; under it that half's pages (front dial), the one shown cream and
           underlined. The applied recipe with its dot stays on the right of the top row */
        static const char *const tabs[LIB_TABS]={"Colour","Mono","Looks","Mono","Camera","Art"};
        int rec=l->tab<LT_RECIPES,hw=display_advance(16,"RECIPES"),iw=display_advance(16,"INGREDIENTS");
        label(d,L+4,34,16,hw+4,rec?T_GOLD:T_MUTED,"RECIPES");
        label(d,L+4+hw+24,34,16,iw+4,rec?T_MUTED:T_GOLD,"INGREDIENTS");
        shelf_box(d,rec?L+4:L+4+hw+24,40,rec?hw:iw,3,1,T_GOLD);
        if(s->applied_item>=0){
            int w=label_right(d,692,34,14,220,T_CREAM,applied);
            st_dot(d,692-w-12,29,4,T_GOLD);
        }else label_right(d,692,34,14,260,T_MUTED,applied);
        shelf_box(d,28,52,664,1,0,T_LINE);
        for(int t=rec?0:LT_RECIPES,x=L+4;t<(rec?LT_RECIPES:LIB_TABS);t++){
            int w=display_advance(17,tabs[t]);
            label(d,x,80,17,w+4,t==l->tab?T_CREAM:T_MUTED,tabs[t]);
            if(t==l->tab)shelf_box(d,x,85,w,2,1,T_CREAM);
            x+=w+18;                        /* the four Ingredients pages inside the list's column */
        }
    }
    for(int r=0;r<l->n;r++){
        if(r==sel)selected_top=acc;
        acc+=lib_height(l->row[r]);
    }
    int sc=s->lib_scroll?*s->lib_scroll:0;
    if(selected_top-sc<0)sc=selected_top;
    if(selected_top+LIB_ROW_H-sc>view)sc=selected_top+LIB_ROW_H-view;
    if(sc>acc-view)sc=acc-view>0?acc-view:0;
    if(s->lib_scroll)*s->lib_scroll=sc;
    for(int r=0,top=0;r<l->n;r++){
        int it=l->row[r],y=y0+top-sc,h=lib_height(it),on=r==sel;
        top+=h;
        if(y>=y1)break;
        if(y<y0||y+h>y1)continue;           /* whole rows only */
        if(it==LR_SEP){shelf_box(d,L+12,y+4,R-L-12,1,0,T_LINE);continue;}
        if(!lib_selectable(it)){
            st_section(d,L+12,y+19,it==LR_YOURS?"YOUR RECIPES":"BUILT-IN");continue;
        }
        if(on){shelf_box(d,L,y+2,R-L,LIB_ROW_H-4,5,T_RAISED);shelf_box(d,L,y+2,3,LIB_ROW_H-4,1,T_GOLD);}
        if(it>=0){
            int mono=it>=s->colour_count;
            const char *name=mono?s->mono_names[it-s->colour_count]:s->colour_names[it];
            st_can(d,L+12,y+9,30,mono?0x8e8f88u:shelf_jacket(name));
            int nw=display_advance(20,name);if(nw>R-L-96)nw=R-L-96;
            label(d,L+48,y+33,20,R-L-96,T_CREAM,name);
            if(lib_fav(s,it))st_star(d,L+48+nw+14,y+25,8,T_MUTED);
            if(it==s->applied_item)st_dot(d,R-18,y+25,5,T_GOLD);
            else if(it==s->held_item)st_dot(d,R-18,y+25,4,T_MUTED);
        }else if(it==LR_NEW||it==LR_NEW_MONO){
            shelf_box(d,L+19,y+24,16,2,1,T_MUTED);shelf_box(d,L+26,y+17,2,16,1,T_MUTED);
            label(d,L+48,y+33,20,240,on?T_CREAM:T_MUTED,"New recipe");
        }else if(LR_IS_MODE(it)){
            unsigned mode;int offered;
            const char *name=stock_at(s,LR_MODE_INDEX(it),&mode,&offered);
            stock_swatch(d,L+14,y+13,24,mode,offered);
            label(d,L+48,y+33,display_advance(20,name)>R-L-60?17:20,R-L-60,offered?T_CREAM:T_DIM,name);
        }else if(it==LR_SETTINGS){
            st_dot(d,L+26,y+25,10,on?T_CREAM:T_MUTED);st_dot(d,L+26,y+25,6,on?T_RAISED:T_BG);
            label(d,L+48,y+33,20,240,on?T_CREAM:T_MUTED,"Settings");
            st_chevron(d,R-18,y+25,6,0,on?T_CREAM:T_MUTED);
        }else{
            shelf_box(d,L+15,y+14,22,22,3,T_LINE);shelf_box(d,L+19,y+18,14,14,2,T_SURFACE);
            label(d,L+48,y+33,20,240,on?T_CREAM:T_MUTED,"Picture Mode screen");
            st_chevron(d,R-18,y+25,6,0,on?T_CREAM:T_MUTED);
        }
    }
    if(acc>view){int bh=view*view/acc;shelf_box(d,R+10,y0+sc*view/acc,3,bh<12?12:bh,1,T_LINE);}
    int it=l->row[sel];
    if(it>=0){
        int local=v->cursor;
        st_can(d,X,62,52,s->mono?0x8e8f88u:shelf_jacket(names[local]));
        label(d,X+50,86,22,282,T_CREAM,names[local]);
        const char *kind=s->mono?(s->is_copy?"Your mono recipe":"Mono ingredient, read-only"):s->is_copy?"Your recipe":"Ingredient, read-only";
        label(d,X+50,112,15,230,T_MUTED,kind);
        if(s->starred)st_star(d,X+64+display_advance(15,kind),106,7,T_MUTED);
        if(it==s->applied_item)label_right(d,692,112,15,80,T_GOLD,"Active");
        draw_summary(d,s,X);
        char where[40];int n=0;
        where[0]=0;
        if(s->message)ln_put(where,40,&n,s->message);
        else if(it==s->held_item)ln_put(where,40,&n,"Color Creator holds it; OK uses it");
        else if(s->cc&&!s->mono)ln_put(where,40,&n,"Applies to Color Creator");   /* whatever mode is up */
        else if(s->no_dest&&s->home[s->mono]<0)ln_put(where,40,&n,s->mono?"OK asks which Monochrome Profile":"OK asks which Colour Profile");
        else if(s->no_dest){
            char h[]="1";
            h[0]+=(char)s->home[s->mono];
            ln_put(where,40,&n,s->mono?"Applies to Monochrome Profile ":"Applies to Colour Profile ");
            ln_put(where,40,&n,h);
        }
        else{ln_put(where,40,&n,"Applies to ");ln_put(where,40,&n,s->mono?mp:cp);}
        label(d,X,322,15,332,s->message?T_GOLD:T_MUTED,where);
        if(!s->sheet)HINTS2(d,{"OK","Shoot"},{K_RIGHT,s->is_copy?"Edit":"New recipe"},{"INFO","More"});
    }else if(it==LR_SETTINGS){
        label(d,X,90,22,330,T_CREAM,"Settings");
        label(d,X,122,15,330,T_MUTED,"Profile slots and Studio colours");
        if(s->message)label(d,X,322,15,332,T_GOLD,s->message);
        if(!s->sheet)HINTS2(d,{"OK","Open"});
    }else if(it==LR_NEW||it==LR_NEW_MONO){
        label(d,X,90,22,330,T_CREAM,it==LR_NEW?"New recipe":"New mono recipe");
        label(d,X,122,15,330,T_MUTED,"From scratch: neutral settings,");
        label(d,X,146,15,330,T_MUTED,it==LR_NEW?"or Right on an ingredient (Looks).":"or Right on an ingredient (Mono).");
        if(s->message)label(d,X,322,15,332,T_GOLD,s->message);
        if(!s->sheet)HINTS2(d,{"OK","Create"});
    }else if(LR_IS_MODE(it)){
        unsigned mode;int offered;
        const char *name=stock_at(s,LR_MODE_INDEX(it),&mode,&offered);
        stock_swatch(d,X,64,40,mode,offered);
        label(d,X+54,94,22,278,T_CREAM,name);
        label(d,X+54,118,15,278,T_MUTED,lib_mode_art(mode)?"Ingredient: ART filter":"Ingredient: camera mode");
        label(d,X,172,15,330,T_MUTED,"The camera's own mode, shot as it is:");
        label(d,X,196,15,330,T_MUTED,"no Studio recipe is used.");
        if(offered)label(d,X,232,15,330,T_MUTED,"OK chooses it and goes to shooting.");
        else label(d,X,232,15,330,T_MUTED,"Not available in this shooting mode.");
        if(s->message)label(d,X,322,15,332,T_GOLD,s->message);
        label(d,X,268,15,330,T_MUTED,"Shoot only: it cannot start a recipe.");
        if(!s->sheet&&offered)HINTS2(d,{"OK","Shoot"});
    }else{
        label(d,X,90,22,330,T_CREAM,"Camera's Picture Mode screen");
        label(d,X,122,15,330,T_MUTED,"The camera's own screen, with every");
        label(d,X,146,15,330,T_MUTED,"mode and its settings. Also MENU.");
        if(!s->sheet)HINTS2(d,{"OK","Open"});
    }
}

/* (sheet drawing below the pages) */
/* The swatch of colour k with the recipe's hue, saturation and lightness (a step of hue is drawn as 4 degrees) */
static unsigned sector_rgb(const struct recipe *v,int k,int dh,int ds,int dl)
{
    return hsl(sector_hue[k]+4*(v->v[EV_HUE+k]+dh),62+7*(v->look.sat[k]+ds),52+3*(v->v[EV_LIGHT+k]+dl));
}
/* R5-13 phase 4: the touch areas of the Live View frame being drawn, latest on top */
#define ST_HITS 64
static struct {short x,y,w,h;struct st_hit a;} st_hits[ST_HITS];
static int st_nhits;
static void hit_add(int x,int y,int w,int h,int kind,int idx,int p,int sector,int bx,int bw,int r)
{
    if(st_nhits>=ST_HITS||w<=0||h<=0)return;
    struct st_hit *o=&st_hits[st_nhits].a;
    st_hits[st_nhits].x=(short)x;st_hits[st_nhits].y=(short)y;st_hits[st_nhits].w=(short)w;st_hits[st_nhits].h=(short)h;
    o->kind=kind;o->idx=idx;o->p=p;o->sector=sector;o->x=bx;o->w=bw;o->r=r;
    o->lo=p>=0?ws_lo(p):0;o->hi=p>=0?ws_hi(p):100;
    o->choice=p==WP_WBMODE||(p>=WP_TINT&&p<WP_BALANCE&&!((p-WP_TINT)&1));
    st_nhits++;
}
int studio_hit(int x,int y,struct st_hit *out)
{
    for(int i=st_nhits-1;i>=0;i--)
        if(x>=st_hits[i].x&&x<st_hits[i].x+st_hits[i].w&&y>=st_hits[i].y&&y<st_hits[i].y+st_hits[i].h){
            *out=st_hits[i].a;return out->kind;}
    out->kind=!st_nhits||(x>=64&&x<330)?HIT_PICTURE:HIT_NONE;   /* the panel's own glass and the rail's: nothing */
    return out->kind;
}
int studio_hit_value(const struct st_hit *h,int x)
{
    int lo=h->lo,hi=h->hi,v,span=h->w-2*h->r;
    if(h->choice)v=lo+(x-h->x)*(hi-lo+1)/(h->w>0?h->w:1);
    else if(span<=0)v=lo;
    else{int a=(x-h->x-h->r)*(hi-lo);v=lo+(a<0?(a-span/2)/span:(a+span/2)/span);}
    if(h->p<0)v=100-v;                  /* Base's amount: the blend's share grows to the left (the split's place) */
    return v<lo?lo:v>hi?hi:v;
}
/* The Colour tool adjusting (spec 5.2, after Lightroom's HSL panel): a tab per property, a row per colour with a band
 * of what that property does to it, the marker where the recipe has it. Up and Down pick the row, the rear dial the
 * tab, the front dial moves the marker */
#define BAND_SEGS 12
static void draw_hsl(struct display_list *d,const struct recipe *v,const struct recipe *st,int sector,int tab,int x,int y,int w)
{
    static const char *const tabs[3]={"Hue","Saturation","Lightness"};
    static const signed char base[3]={WP_HUE,WP_SAT,WP_LIGHT};
    int tx=x;
    for(int i=0;i<3;i++){
        int tw=display_advance(14,tabs[i]);
        label(d,tx,y+18,14,200,i==tab?T_CREAM:T_MUTED,tabs[i]);
        if(i==tab)shelf_box(d,tx,y+25,tw,3,1,T_GOLD);
        hit_add(tx-8,y,tw+16,32,HIT_CTL,i,-1,-1,0,0,0);
        tx+=tw+28;
    }
    if(w>=400)label_right(d,x+w,y+18,14,200,T_DIM,"REAR DIAL");   /* not in the narrow column over Live View */
    int bx=x+132,bw=w-132-52,lo=ws_lo(base[tab]),hi=ws_hi(base[tab]),top=y+38,rh=27;
    char buf[16];
    for(int k=0;k<12;k++){
        int ry=top+rh*k,on=k==sector,val=ws_get(v,base[tab]+k);
        if(on){shelf_box(d,x-8,ry,w+8,rh-2,4,T_RAISED);shelf_box(d,x-8,ry,3,rh-2,1,T_GOLD);}
        hit_add(x-8,ry,bx-x+4,rh,HIT_SECTOR,k,-1,-1,0,0,0);
        hit_add(bx-4,ry,x+w-bx+4,rh,HIT_BAR,tab,base[tab]+k,k,bx,bw,0);
        label(d,x+6,ry+18,14,120,on?T_CREAM:T_MUTED,ws_sectors[k]);
        int bh=on?15:9,by=ry+(rh-2-bh)/2,ns=on?BAND_SEGS:BAND_SEGS/2;   /* R5-13: half the records off the row */
        for(int j=0;j<ns;j++){
            int at=lo*2*ns+(hi-lo)*(2*j+1),sx=bx+bw*j/ns;   /* the step at the segment's middle, x 2N */
            int dh=0,ds=0,dl=0,step=at/(2*ns);
            if(tab==0)dh=step-v->v[EV_HUE+k];else if(tab==1)ds=step-v->look.sat[k];else dl=step-v->v[EV_LIGHT+k];
            shelf_box(d,sx,by,bx+bw*(j+1)/ns-sx,bh,0,sector_rgb(v,k,dh,ds,dl));
        }
        int mx=bx+bw*(val-lo)/(hi-lo),was=ws_get(st,base[tab]+k);
        if(was!=val){int gx=bx+bw*(was-lo)/(hi-lo);shelf_box(d,gx-1,by-3,2,bh+6,0,T_MUTED);}
        shelf_box(d,bx+bw*(-lo)/(hi-lo),by+bh,1,3,0,T_DIM);
        shelf_box(d,mx-2,by-3,4,bh+6,1,on?T_GOLD:T_CREAM);
        if(val||on)label_right(d,x+w-6,ry+18,14,44,on?T_GOLD:T_CREAM,ws_text(v,base[tab]+k,buf));
    }
}
/* White balance as two sliders (after Lightroom's Temp and Tint): amber - blue on the front dial, green - magenta on
 * the rear, each a band of the shift's colour cast with the marker at the value and a dim one where it started */
static unsigned wb_rgb(int ab,int gm)       /* as the camera's fine-tune grid (editor.c wb_colour) */
{
    int r=112,g=112,b=112;
#define TOWARD(v,t,n) ((v)+((t)-(v))*(n)/7)
    if(ab>0){r=TOWARD(r,240,ab);g=TOWARD(g,150,ab);b=TOWARD(b,30,ab);}
    else if(ab<0){r=TOWARD(r,40,-ab);g=TOWARD(g,110,-ab);b=TOWARD(b,240,-ab);}
    if(gm>0){r=TOWARD(r,50,gm);g=TOWARD(g,200,gm);b=TOWARD(b,70,gm);}
    else if(gm<0){r=TOWARD(r,220,-gm);g=TOWARD(g,60,-gm);b=TOWARD(b,190,-gm);}
#undef TOWARD
    return (unsigned)r<<16|(unsigned)g<<8|(unsigned)b;
}
/* The Kelvin slider's band: the light of that temperature, orange (2000 K) - white (5400 K) - blue (14000 K) */
static unsigned kelvin_rgb(int step)
{
    int r,g,b;
    if(step<0){int f=-step;r=245+(255-245)*f/35;g=242+(140-242)*f/35;b=235+(40-235)*f/35;}
    else{r=245+(120-245)*step/20;g=242+(165-242)*step/20;b=235+(255-235)*step/20;}
    return (unsigned)r<<16|(unsigned)g<<8|(unsigned)b;
}
/* One slider: a band of n colours (colour(j)), the marker at value (lo..hi), a dim one where it started */
static void wb_band(struct display_list *d,int x,int y,int w,int h,int lo,int hi,int val,int was,int kind)
{
    int n=kind?hi-lo+1:28;
    if(n>28)n=28;
    for(int j=0;j<n;j++){
        int sx=x+w*j/n,at=lo+(hi-lo)*(2*j+1)/(2*n);
        shelf_box(d,sx,y,x+w*(j+1)/n-sx,h,0,kind==1?wb_rgb(lo+j,0):kind==2?wb_rgb(0,lo+j):kelvin_rgb(at));
    }
    if(was!=val){int gx=x+w*(2*(was-lo)+1)/(2*(hi-lo+1));shelf_box(d,gx-1,y-3,2,h+6,0,T_MUTED);}
    int mx=x+w*(2*(val-lo)+1)/(2*(hi-lo+1));
    shelf_box(d,mx-3,y-4,6,h+8,2,T_BG);shelf_box(d,mx-2,y-3,4,h+6,1,T_GOLD);
}
/* The White balance tool adjusting (after Lightroom's WB: a mode, Temp, Tint): the Mode as a row of choices, the Kelvin
 * slider while the mode is Kelvin, and the A-B / G-M shift as fine tune on top. sel: the row the D-pad is on */
static void draw_wb_sliders(struct display_list *d,const struct recipe *v,const struct recipe *st,int x,int y,int w,
                            int sel)
{
    static const char *const titles[3]={"Mode","Kelvin","Fine tune"},*const dials[3]={"DIALS","FRONT 1, REAR 4","FRONT A-B, REAR G-M"};
    static const short top[3]={0,84,184};
    static char buf[16];                    /* static: drawing runs only on the camera's UI task */
    int mode=v->x[RX_WB],kelvin=mode==RXW_KELVIN;
    for(int k=0;k<3;k++){
        int ty=y+top[k]+22,on=k==sel,dim=k==1&&!kelvin;
        if(on)shelf_box(d,x-12,y+top[k]+4,3,k==2?100:k==1?74:64,1,T_GOLD);
        label(d,x,ty,16,200,dim?T_DIM:on?T_CREAM:T_MUTED,titles[k]);
        if(!dim)label(d,x+display_advance(16,titles[k])+14,ty-1,14,240,T_DIM,dials[k]);
    }
    /* Mode: the six choices, the recipe's filled */
    for(int m=0;m<RXW_COUNT;m++){
        int cx=x+w*m/RXW_COUNT,cw=w/RXW_COUNT-8,cy=y+34;
        shelf_box(d,cx,cy,cw,30,5,m==mode?(sel==0?T_GOLD:T_CREAM):T_RAISED);
        if(m==st->x[RX_WB]&&m!=mode)shelf_box(d,cx,cy+27,cw,3,1,T_MUTED);
        display_type(d,cx+cw/2,cy+21,14,cw-6,1,rgba(m==mode?T_INK:T_MUTED),rx_wb_names[m]);
    }
    /* Kelvin */
    if(kelvin){
        label_right(d,x+w,y+top[1]+22,16,100,sel==1?T_GOLD:T_CREAM,ws_text(v,WP_KELVIN,buf));
        wb_band(d,x,y+top[1]+34,w,24,RX_KELVIN_LO,RX_KELVIN_HI,v->x[RX_KELVIN],
                st->x[RX_WB]==RXW_KELVIN?st->x[RX_KELVIN]:v->x[RX_KELVIN],0);
        label(d,x,y+top[1]+78,14,100,T_MUTED,"2000 K");
        label_right(d,x+w,y+top[1]+78,14,100,T_MUTED,"14000 K");
    }else label(d,x,y+top[1]+52,14,w,sel==1?T_MUTED:T_DIM,sel==1?"Choose Kelvin as the mode first":
                mode?"The mode's own temperature. Kelvin sets one":"The camera's WB, as it is set");
    /* Fine tune: the two shifts */
    for(int k=0;k<2;k++){
        static const char *const names[2]={"Amber - blue","Green - magenta"};
        int p=k?WP_GM:WP_AB,by=y+top[2]+36+38*k,val=ws_get(v,p);
        label(d,x,by+16,14,150,T_MUTED,names[k]);
        wb_band(d,x+160,by,w-160-70,22,-7,7,val,ws_get(st,p),k?2:1);
        label_right(d,x+w,by+17,15,60,sel==2?T_GOLD:T_CREAM,ws_text(v,p,buf));
    }
    /* the mode is not written to the camera yet (it waits for Color Creator): say so, the shift is */
    if(sel<2 && (mode || v->x[RX_WB]!=st->x[RX_WB]))
        label(d,x,y+top[2]+136,14,w,T_MUTED,"Mode and Kelvin are saved in the recipe, not yet set on the camera");
}
/* The tint a split-tone ramp shows at k of n (0 black .. n-1 white) */
static unsigned split_rgb(const struct recipe *v,int k,int n)
{
    int b=k*3/n,col=v->v[EV_TINTS+2*b],st=v->v[EV_TINTS+2*b+1];
    return hsl(sector_hue[col%12],st*6,6+k*88/(n-1));
}
/* Split tone on one wheel (owner, 2026-12-07: "hi/shd/mid all on one colour wheel, so you can see the split in the
 * same place"): S, M and H markers at each band's colour, as far out as its strength, a line from the centre; a dim dot
 * where a band started; the band the selected control moves ringed in gold (band -1: none). A band that is off is not
 * drawn unless selected (it would sit on the centre under the others). The panel and Live View draw the same */
static void st_split_wheel(struct display_list *d,const struct recipe *v,const struct recipe *st,int band,int cx,int cy,int R)
{
    static const char *const tag[3]={"S","M","H"};
    int r=R-12,m=R>=90?12:10;
    wheel_rim(d,cx,cy,R,8,24,T_SURFACE);
    st_dot(d,cx,cy,2,T_DIM);
    for(int b=0;b<3;b++){
        int col=v->v[EV_TINTS+2*b]%12,str=v->v[EV_TINTS+2*b+1],c0=st->v[EV_TINTS+2*b]%12,s0=st->v[EV_TINTS+2*b+1];
        if((c0!=col||s0!=str)&&s0)st_dot(d,wheel_x(cx,r,sector_hue[c0],100*s0),wheel_y(cy,r,sector_hue[c0],100*s0),4,T_MUTED);
        if(str)st_line(d,cx,cy,wheel_x(cx,r,sector_hue[col],100*str),wheel_y(cy,r,sector_hue[col],100*str),b==band?6:4,
                       b==band?T_GOLD:T_MUTED);
    }
    for(int k=0;k<3;k++){
        int b=band>=0?(band+1+k)%3:k;           /* the selected band last, on top */
        int col=v->v[EV_TINTS+2*b]%12,str=v->v[EV_TINTS+2*b+1];
        if(!str&&b!=band)continue;
        int px=wheel_x(cx,r,sector_hue[col],100*str),py=wheel_y(cy,r,sector_hue[col],100*str);
        if(b==band)st_dot(d,px,py,m+4,T_GOLD);
        st_dot(d,px,py,m+1,T_BG);st_dot(d,px,py,m,str?hsl(sector_hue[col],70,50):T_CREAM);
        display_type(d,px,py+5,14,2*m,1,rgba(T_BG),tag[b]);
    }
}
/* The ramp of greys split tone tints, black to white */
static void st_split_ramp(struct display_list *d,const struct recipe *v,int x,int y,int w,int h)
{
    for(int k=0;k<24;k++){
        int sx=x+k*w/24;
        shelf_box(d,sx,y,x+(k+1)*w/24-sx,h,0,split_rgb(v,k,24));
    }
}
/* The channel mix's picture: six colours before (top) and after (below) the mixer */
static void ws_mix_pic(struct display_list *d,const struct recipe *v,int x,int y,int w,int h)
{
    static const unsigned char in[6][3]={{210,50,50},{210,200,50},{50,190,60},{50,190,200},{60,80,210},{200,60,200}};
    signed char mix[COL_MIX];s16 f[9];
    for(int i=0;i<COL_MIX;i++)mix[i]=v->v[EV_MIX+i];
    col_mix_matrix(mix,f);
    int cw=w/6;
    for(int c=0;c<6;c++){
        unsigned out=0;
        for(int i=0;i<3;i++){
            int o=(f[3*i]*in[c][0]+f[3*i+1]*in[c][1]+f[3*i+2]*in[c][2])/128;
            out=out<<8|(unsigned)(o<0?0:o>255?255:o);
        }
        unsigned before=(unsigned)in[c][0]<<16|(unsigned)in[c][1]<<8|in[c][2];
        shelf_box(d,x+c*cw,y,cw-6,h/3,0,before);
        shelf_box(d,x+c*cw,y+h/3+3,cw-6,h-h/3-3,0,out);
    }
}
/* The navigating view's shorthand: changed colours as "Red  H+2 S-1", up to `rows` lines from y */
static void colour_lines(struct display_list *d,const struct recipe *v,int x,int y,int w,int rows)
{
    int shown=0,more=0;
    for(int k=0;k<12;k++){
        int h=v->v[EV_HUE+k],sa=v->look.sat[k],l=v->v[EV_LIGHT+k];
        if(!h&&!sa&&!l)continue;
        if(shown==rows){more++;continue;}
        char b[24];int n=0;b[0]=0;
        if(h){ln_put(b,24,&n,"H");ln_num(b,24,&n,h,1);ln_put(b,24,&n," ");}
        if(sa){ln_put(b,24,&n,"S");ln_num(b,24,&n,sa,1);ln_put(b,24,&n," ");}
        if(l){ln_put(b,24,&n,"L");ln_num(b,24,&n,l,1);}
        st_dot(d,x+6,y+22*shown-5,5,sector_rgb(v,k,0,0,0));
        label(d,x+20,y+22*shown,14,130,T_MUTED,ws_sectors[k]);
        label_right(d,x+w,y+22*shown,14,w-150,T_CREAM,b);
        shown++;
    }
    if(!shown)label(d,x,y,14,w,T_MUTED,"No colour changes");
    if(more){char b[16];int n=0;b[0]=0;ln_put(b,16,&n,"+");ln_num(b,16,&n,more,0);ln_put(b,16,&n," more");
             label(d,x,y+22*shown,14,w,T_DIM,b);}
}
/* The workspace (spec 5.2): the header, the tool list and the selected tool's panel. Navigating, the panel shows the
 * tool's picture with its values in shorthand below; adjusting, the list folds away, the picture grows and the
 * controls are named beside or below it */
static void st_colour_wheel(struct display_list *d,const struct recipe *v,int sector,int cx,int cy,int R);
static void st_wb_grid(struct display_list *d,const struct recipe *v,const struct recipe *st,int x,int y,int c);
static void draw_workspace(struct display_list *d,const struct studio_style *s)
{
    const struct ws_draft *w=s->ws;
    static struct recipe v,st;static struct ws_draft z;     /* static: see curve_box */
    static struct ws_ctl c[WS_CTLS];static char buf[16],buf2[16];   /* static: see curve_box */
    int nav=!s->ws_focus,t=s->ws_tool<0||s->ws_tool>=WT_COUNT?0:s->ws_tool;
    const int X=nav?300:28,W=nav?392:664,S=340;
    ws_value(w,&v);
    z=*w;for(int p=0;p<WP_COUNT;p++)z.adj[p]=0;  /* where the draft started: its values before any adjustment */
    ws_value(&z,&st);
    int n=ws_controls(t,s->ws_sector,c),sel=s->ws_ctl[t]<0||s->ws_ctl[t]>=n?0:s->ws_ctl[t];
    /* the header: the name (a gold dot when unsaved) and what saving does */
    int tw=display_advance(20,s->ws_title);if(tw>380)tw=380;
    label(d,28,36,20,380,T_CREAM,s->ws_title);
    if(w->dirty)st_dot(d,28+tw+12,29,4,T_GOLD);
    if(!nav){                               /* the path (R4-2): the recipe, then the tool you are in */
        int px=28+tw+(w->dirty?24:10);
        st_chevron(d,px+4,29,6,0,T_MUTED);
        label(d,px+18,36,20,692-270-px-18,T_MUTED,ws_tool_names[t]);
    }
    label_right(d,692,34,14,260,T_MUTED,s->ws_what);
    shelf_box(d,28,52,664,1,0,T_LINE);
    /* the tool list: where the gold bar is, the D-pad is */
    for(int i=0;nav&&i<WT_COUNT;i++){
        int y=64+44*i,on=i==t;
        const char *sum;
        if(on){shelf_box(d,28,y,236,38,5,T_RAISED);shelf_box(d,28,y,3,38,1,T_GOLD);}
        label(d,42,y+25,15,132,T_CREAM,ws_tool_names[i]);
        if(i==WT_BASE){
            int q=0;buf[0]=0;
            if(w->blend!=WS_OFF){ln_put(buf,16,&q,"Blend ");ln_num(buf,16,&q,w->share,0);ln_put(buf,16,&q,"%");sum=buf;}
            else sum=s->ws_base;
        }else sum=ws_summary(i,&v,buf);
        label_right(d,250,y+25,14,70,T_MUTED,sum);
    }
    if(nav)shelf_box(d,280,64,1,368,0,T_LINE);
    int rx=X,rw=W,ry=64,lines=0;                /* lines: the controls as shorthand text under the picture */
    int focus=nav?-1:c[sel].front;
    if(t==WT_COLOUR && !nav){
        draw_hsl(d,&v,&st,s->ws_sector%12,sel,X+8,60,W-8);
        n=0;
    }else if(t==WT_COLOUR){
        /* a vectorscope: each colour's dot where the camera puts it, a line to where the recipe moves it (hue round
           the wheel, saturation out from the middle); lightness is in the lines below */
        int R=100,cx=X+R,cy=64+R;
        st_colour_wheel(d,&v,-1,cx,cy,R);   /* the same wheel as Live View (R3-6) */
        label(d,X+2*R+24,96,14,W-2*R-24,T_MUTED,"Dot: camera");
        label(d,X+2*R+24,116,14,W-2*R-24,T_MUTED,"Blob: recipe");
        label(d,X+2*R+24,136,14,W-2*R-24,T_MUTED,"Shade: lightness");
        colour_lines(d,&v,X,292,W,5);       /* five and "+n more": clear of the message at 424, and fewer records */
        n=0;
    }else if(t==WT_WB && !nav){
        draw_wb_sliders(d,&v,&st,X+12,64,W-24,sel);
        n=0;
    }else if(t==WT_WB){
        /* the A-B / G-M grid as Live View draws it (the editor's 15 x 15 cells were 225 records) */
        shelf_box(d,X,64,240,240,6,T_SURFACE);
        st_wb_grid(d,&v,&st,X+15,64+15,14);
        label(d,X+120-4,64+13,14,20,T_MUTED,"G");label(d,X+120-5,64+240-2,14,20,T_MUTED,"M");
        label(d,X+3,64+125,14,20,T_MUTED,"B");label(d,X+228,64+125,14,20,T_MUTED,"A");
        if(nav){ry=64+240+16;lines=1;}else{rx=X+S+24;rw=W-S-24;}
    }else if(t==WT_TONE){
        int tv[6]={v.v[EV_BLACKS],v.look.shadows,v.look.midtones,v.look.highlights,v.v[EV_WHITES],v.look.contrast};
        int t0[6]={st.v[EV_BLACKS],st.look.shadows,st.look.midtones,st.look.highlights,st.v[EV_WHITES],st.look.contrast};
        int pt=focus==WP_BLACKS?0:focus==WP_SHADOWS?1:focus==WP_MIDTONES?2:focus==WP_HIGHLIGHTS?3:
               focus==WP_WHITES?4:focus==WP_CONTRAST?5:-1;
        static struct rx_curve pc;          /* static: the UI task's stack */
        int ptmode=!nav&&s->ws_point>=0;
        if(ptmode)ws_points(w,&pc);else pc=v.curve;
        if(ptmode)pt=-1;
        if(nav){curve_box(d,X,64,W,236,tv,-1,t0);points_box(d,X,64,W,236,&pc,-1);ry=64+236+16;lines=1;}
        else{curve_box(d,X,64,S,S,tv,pt,t0);points_box(d,X,64,S,S,&pc,ptmode?s->ws_point:-1);rx=X+S+24;rw=W-S-24;}
    }else if(t==WT_SPLIT){
        int band=!nav&&focus>=WP_TINT&&focus<WP_BALANCE?(focus-WP_TINT)/2:-1;
        /* one wheel; in the panel on the right with the controls down the left (owner, 2026-12-07) */
        if(nav){st_split_wheel(d,&v,&st,-1,X+W/2,64+96,96);st_split_ramp(d,&v,X,64+204,W,14);ry=64+204+14+28;lines=1;}
        else{
            int R=136,cx=X+W-R-4;
            st_split_wheel(d,&v,&st,band,cx,64+R,R);
            st_split_ramp(d,&v,cx-R,64+2*R+16,2*R,14);
            rw=W-2*R-40;
        }
    }else if(t==WT_MIX){
        ws_mix_pic(d,&v,X,64,W,nav?150:90);
        label(d,X,64+(nav?150:90)+18,14,300,T_DIM,"BEFORE ABOVE, AFTER BELOW");
        ry=64+(nav?150:90)+30;lines=nav;
    }else if(t==WT_DETAIL || t==WT_BASE)lines=nav;
    if(!nav && n){st_section(d,rx+12,ry+10,ws_tool_names[t]);ry+=18;}
    int pairs=0;
    for(int i=0;i<n;i++)pairs|=c[i].kind==CK_PAIR;
    if(pairs && !lines){
        label_right(d,rx+rw-76,ry+8,14,60,T_MUTED,"FRONT");label_right(d,rx+rw-12,ry+8,14,60,T_MUTED,"REAR");ry+=14;
    }
    /* shorthand: two columns when there are more than four */
    int cols=lines&&t==WT_TONE?2:1,lh=lines?24:n>6?35:40,cwid=rw/cols;
    for(int i=0;i<n;i++){
        int col=lines?i%cols:0,row=lines?i/cols:i;
        int y=ry+lh*row,cx=rx+col*cwid,cw=cwid-(col?0:(cols>1?16:0)),on=!nav&&i==sel;
        int off=!ws_ctl_on(&c[i],&v)||(c[i].kind==CK_AMOUNT&&w->blend==WS_OFF);
        const char *text="";
        if(lines){y-=12;}
        else if(on){shelf_box(d,cx,y,cw,34,5,T_RAISED);shelf_box(d,cx,y,3,34,1,T_GOLD);}
        int cap=14,base=lines?y+22:y+23;
        label(d,cx+(lines?0:12),base,cap,c[i].kind==CK_PAIR?cw-200:cw*62/100,off?T_DIM:on||!lines?(on?T_CREAM:T_MUTED):T_MUTED,c[i].label);
        unsigned vc=off?T_DIM:on?T_GOLD:T_CREAM;
        int right=cx+cw-(lines?0:12);
        if(c[i].kind==CK_PAIR){
            int b=(c[i].front-WP_TINT)/2;
            if(c[i].front>=WP_TINT&&c[i].front<WP_BALANCE&&v.v[EV_TINTS+2*b+1])
                shelf_box(d,right-178,base-13,14,14,3,hsl(sector_hue[v.v[EV_TINTS+2*b]%12],70,50));
            label_right(d,right-64,base,cap,100,vc,ws_text(&v,c[i].front,buf));
            label_right(d,right,base,cap,40,vc,ws_text(&v,c[i].rear,buf2));
            continue;
        }
        if(c[i].kind==CK_NUM)text=ws_text(&v,c[i].front,buf);
        else if(c[i].kind==CK_KELVIN)text=off?"-":ws_text(&v,c[i].front,buf);
        else if(c[i].kind==CK_START)text=s->ws_base;
        else if(c[i].kind==CK_BLEND)text=w->blend!=WS_OFF?s->ws_blend:"Off";
        else if(c[i].kind==CK_AMOUNT){
            int q=0;buf[0]=0;
            if(w->blend!=WS_OFF){ln_num(buf,16,&q,w->share,0);ln_put(buf,16,&q,"%");}else ln_put(buf,16,&q,"-");
            text=buf;
        }else if(c[i].kind==CK_POINTS){
            int q=0;buf[0]=0;
            if(v.curve.n){ln_num(buf,16,&q,v.curve.n,0);ln_put(buf,16,&q," points");}else ln_put(buf,16,&q,"None");
            text=on&&s->ws_point>=0?"Editing":buf;
        }else if(t==WT_DETAIL)text=c[i].note;
        label_right(d,right,base,cap,cw/2,vc,text);
    }
    if(t==WT_BASE){
        int y=ry+(lines?lh*n:40*n)+22,L=X+64,ww=W-64;
        st_section(d,X,y+14,"A");swatches(d,L,y,ww,20,&w->base,0);
        label(d,X,y+44,14,60,T_CREAM,"RESULT");swatches(d,L,y+30,ww,20,&v,0);
        if(w->blend!=WS_OFF){st_section(d,X,y+74,"B");swatches(d,L,y+60,ww,20,&w->b,0);}
    }
    /* A tool always shows over Live View (round 13: draw_see_through has its notes and hints); the panel is the list */
    if(s->message)label(d,X,424,14,W,T_GOLD,s->message);
    if(!s->sheet && nav)HINTS2(d,{"OK",s->ws_ok?s->ws_ok:"Save"},{K_RIGHT,"Adjust"},{"INFO","More"});
}

/* The open sheet over the page (spec 5.3) */
static void draw_sheet(struct display_list *d,const struct studio_style *s)
{
    static const char *const labels[]={"Add to favourites","Remove from favourites","Duplicate","Rename","Delete",
                                       "Save as new recipe","Discard changes","Save and apply","Keep editing","Keep",
                                       "Profile slots","Colour Profile 1","Colour Profile 2","Colour Profile 3"};
    int alert=s->sheet==SH_DELETE,y=st_sheet(d,s->sheet_n,alert,s->sheet_title?s->sheet_title:"",s->sheet_body);
    for(int i=0;i<s->sheet_n;i++){
        int r=s->sheet_rows[i];
        static const char *const mp[]={"Monochrome Profile 1","Monochrome Profile 2","Monochrome Profile 3"};
        const char *l=s->mono && r>=SR_CP1 && r<=SR_CP3?mp[r-SR_CP1]:r==SR_COMMIT&&s->ws_ok?s->ws_ok:r==SR_DISCARD&&s->sheet==SH_LEAVE?"Discard":
                      r==SR_RESET_TOOL?s->reset_label:r==SR_PASTE?s->paste_label:r==SR_DISCARD&&s->sheet==SH_RESET?"Undo all changes":r==SR_PASTE_FROM?"From":r==SR_PALETTE?"Studio colours":r>=0&&r<=SR_CP3?labels[r]:"";
        st_row(d,160,y+38*i,400,(i==s->sheet_row?ROW_SELECTED|ROW_FOCUS:0)|(r==SR_DELETE||r==SR_DISCARD?ROW_ALERT:0)|
               (r==SR_SLOTS||r==SR_PASTE?ROW_OPENS:0),l?l:"",
               r>=SR_CP1&&r<=SR_CP3?s->slot_text[(s->mono?3:0)+r-SR_CP1]:r==SR_PASTE_FROM?s->paste_from:
               r==SR_PALETTE?studio_palette_label(studio_palette_now()):0);
    }
    HINTS2(d,{"OK","Choose"},{"INFO","Close"});    /* INFO closes what INFO opened (R4-5); MENU too */
}
/* Profile slots (spec 5.5): each profile, what it holds, the one in use (gold dot) and the home of each kind */
static void draw_slots(struct display_list *d,const struct studio_style *s)
{
    static const char *const names[SLOTS]={"Colour Profile 1","Colour Profile 2","Colour Profile 3",
                                           "Monochrome Profile 1","Monochrome Profile 2","Monochrome Profile 3"};
    st_header(d,"Profile slots",T_CREAM);
    st_section(d,44,78,s->cc?"COLOUR":"COLOUR PROFILES");
    st_section(d,44,250,"MONOCHROME PROFILES");
    int top=86;
    if(s->cc){                              /* Color Creator first: Studio's colour home, not a row to choose */
        static const char cc[]="Color Creator";
        st_row(d,28,86,664,0,cc,s->cc_text);
        int nx=44+display_advance(15,cc)+14;
        if(s->slot_in_use==SLOT_CC){st_dot(d,nx+4,86+20,4,T_GOLD);nx+=16;}
        label(d,nx,86+25,14,60,T_GOLD,"HOME");
        top=124;
    }
    for(int i=0;i<SLOTS;i++){
        int y=i<3?top+(s->cc?36:38)*i:258+38*(i-3),home=s->home[i/3]==i%3&&!(s->cc&&i<3),sel=i==s->slot_row;
        st_row(d,28,y,664,sel?ROW_SELECTED|ROW_FOCUS:0,names[i],s->slot_text[i]);
        int nx=44+display_advance(15,names[i])+14;     /* after the name, however long */
        if(i==s->slot_in_use){st_dot(d,nx+4,y+20,4,T_GOLD);nx+=16;}
        if(home)label(d,nx,y+25,14,60,T_GOLD,"HOME");
    }
    label(d,28,420,14,664,s->message?T_GOLD:T_MUTED,s->message?s->message:
          s->cc?"Colour recipes go to Color Creator. OK sets the mono home.":"OK sets the home profile for the selected kind.");
    HINTS2(d,{"OK","Make home"},{K_UD,"Choose"},{"MENU","Back"});
}
#define HINTS(...) do{const struct st_hint h_[]={__VA_ARGS__};st_hints(&d,h_,(int)(sizeof h_/sizeof h_[0]));}while(0)
/* See-through (owner, 2026-12-06): while adjusting, OK leaves only this bar at the foot; the drawing's surface starts
 * clear, so what is above it is the camera's own picture (the Color Creator's ring shows live view the same way; camera
 * check pending). The bar (owner, 2026-12-07: graphics, not text, as the OM-3 Color Creator's wheel): the tool's
 * picture on the left in small (the colour wheel, the grading wheels, the WB grid, the curve, the mixer) and its
 * controls as sliders whose bands are the control's own colours; the selected one gold, the keys under them */
/* One slider w x h at x, y: a band of what the value does (a colour's hue, saturation or lightness; Kelvin's light; a
 * WB shift's cast; a tint's colours or strength; the WB modes) or a plain track filled from zero; the marker at the
 * value, a dim tick where it started */
static void st_slider(struct display_list *d,int x,int y,int w,int h,const struct recipe *v,int p,int was,int on)
{
    int lo=ws_lo(p),hi=ws_hi(p),val=ws_get(v,p),mx,gx;
    unsigned mark=on?T_GOLD:T_CREAM;
    if(hi<=lo||w<8)return;
    if(p==WP_WBMODE || (p>=WP_TINT&&p<WP_BALANCE&&!((p-WP_TINT)&1))){   /* a choice: one cell each, the chosen ringed */
        int n=hi-lo+1;
        for(int j=0;j<n;j++){
            int sx=x+w*j/n,cw=x+w*(j+1)/n-sx-2;
            unsigned col=p==WP_WBMODE?(lo+j==val?T_CREAM:T_RAISED):hsl(sector_hue[j],62,52);
            if(lo+j==val){shelf_box(d,sx-2,y-4,cw+4,h+8,2,mark);}
            else if(lo+j==was)shelf_box(d,sx,y+h+2,cw,2,0,T_MUTED);
            shelf_box(d,sx,y,cw,h,1,col);
        }
        return;
    }
    mx=x+w*(val-lo)/(hi-lo);gx=x+w*(was-lo)/(hi-lo);
    if(p<WP_MIX || p==WP_KELVIN || p==WP_AB || p==WP_GM || (p>WP_TINT&&p<WP_BALANCE)){
        for(int j=0;j<BAND_SEGS;j++){
            int sx=x+w*j/BAND_SEGS,at2=lo*2*BAND_SEGS+(hi-lo)*(2*j+1),step=at2/(2*BAND_SEGS);   /* the step mid-segment */
            unsigned col;
            if(p<WP_MIX){
                int k=p%12,dh=0,ds=0,dl=0;
                if(p>=WP_LIGHT)dl=step-v->v[EV_LIGHT+k];else if(p>=WP_HUE)dh=step-v->v[EV_HUE+k];
                else ds=step-v->look.sat[k];
                col=sector_rgb(v,k,dh,ds,dl);
            }else if(p==WP_KELVIN)col=kelvin_rgb(step);
            else if(p==WP_AB)col=wb_rgb(step,0);
            else if(p==WP_GM)col=wb_rgb(0,step);
            else col=hsl(sector_hue[ws_get(v,p-1)%12],step*6,50);    /* a tint's strength: grey to its colour */
            shelf_box(d,sx,y,x+w*(j+1)/BAND_SEGS-sx,h,0,col);
        }
    }else{                                  /* a plain track, filled from zero (or from its foot) to the value */
        int z=lo<0?x+w*(-lo)/(hi-lo):x;
        shelf_box(d,x,y+h/2-2,w,4,2,T_LINE);
        if(mx!=z)shelf_box(d,mx<z?mx:z,y+h/2-2,mx<z?z-mx:mx-z,4,2,on?T_GOLD:T_MUTED);
        if(lo<0)shelf_box(d,z,y-1,1,h+2,0,T_DIM);
    }
    if(was!=val)shelf_box(d,gx-1,y-3,2,h+6,0,T_MUTED);
    shelf_box(d,mx-3,y-4,6,h+8,2,T_BG);shelf_box(d,mx-2,y-3,4,h+6,1,mark);
}
/* A floating chip over live view (owner, 2026-12-07: "just a hint of being able to see through them"): the background
 * at ST_GLASS of 255 so the picture shows faintly through, a faint light edge, the accent's outline when it is the
 * one adjusted. The drawing's plane is laid over live view with its alpha (the clear surface shows the picture), so
 * the box's alpha is what shows through; camera check pending */
#ifndef ST_GLASS
#define ST_GLASS 0xd8u
#endif
static void st_chip(struct display_list *d,int x,int y,int w,int h,int on)
{
    shelf_box_rgba(d,x,y,w,h,8,T_BG<<8|ST_GLASS,0);
    if(on)shelf_box_rgba(d,x-1,y-1,w+2,h+2,9,T_GOLD<<8|255u,12);
    else shelf_box_rgba(d,x,y,w,h,8,T_CREAM<<8|0x30u,4);
}
/* A circle of radius r at cx, cy as shelf_oval draws it (four cubic quarters), in rgba: stroke 0 fills */
static void st_circle(struct display_list *d,int cx,int cy,int r,unsigned rgba_,unsigned stroke)
{
    int x=4*cx,y=4*((int)d->height-cy),R=4*r,u=(R*552+500)/1000;
    const unsigned char ops[]={2,12,12,12,12,0};
    short xy[]={(short)(x+R),(short)y,(short)(x+R),(short)(y+u),(short)(x+u),(short)(y+R),(short)x,(short)(y+R),
                (short)(x-u),(short)(y+R),(short)(x-R),(short)(y+u),(short)(x-R),(short)y,(short)(x-R),(short)(y-u),
                (short)(x-u),(short)(y-R),(short)x,(short)(y-R),(short)(x+u),(short)(y-R),(short)(x+R),(short)(y-u),
                (short)(x+R),(short)y};
    display_path(d,ops,xy,6,13,rgba_,stroke);
}
/* A glass disc of radius r at cx, cy: what a round picture floats on, as a chip's background */
static void st_disc(struct display_list *d,int cx,int cy,int r)
{
    st_circle(d,cx,cy,r,T_BG<<8|ST_GLASS,0);
    st_circle(d,cx,cy,r,T_CREAM<<8|0x30u,4);
}
/* One control as a row of the Detail list (owner, 2026-12-08: rows over Live View, as Colour's bars): the name and
 * value on a line, the slider (two thin ones for a pair) under them; the adjusted row in a gold-edged chip */
static void st_ctl_row(struct display_list *d,int x,int y,int w,int h,const struct ws_ctl *c,const struct recipe *v,
                       const struct recipe *st,int on,int idx)
{
    static char a[16],b[16],line[24];
    int off=!ws_ctl_on(c,v),ix=x+12,iw=w-24,n=0,pair=c->rear>=0;
    if(on)st_chip(d,x,y,w,h,1);
    line[0]=0;
    if(off)ln_put(line,24,&n,"Off");
    else if(c->front>=0){
        ln_put(line,24,&n,ws_text(v,c->front,a));
        if(pair){const char *r=ws_text(v,c->rear,b);if(!(r[0]=='-'&&!r[1])){ln_put(line,24,&n," ");ln_put(line,24,&n,r);}}
    }
    {   int vw=display_advance(15,line);if(vw>iw/2)vw=iw/2;
        label_right(d,x+w-12,y+18,15,vw,off?T_DIM:on?T_GOLD:T_CREAM,line);
        label(d,ix,y+18,15,iw-vw-8,off?T_DIM:on?T_CREAM:T_MUTED,c->label);
    }
    if(c->front>=0)hit_add(x,y,w,h,HIT_BAR,idx,c->front,-1,ix,iw,0);else hit_add(x,y,w,h,HIT_CTL,idx,-1,-1,0,0,0);
    if(off||c->front<0)return;
    if(pair){st_slider(d,ix,y+h-14,iw,5,v,c->front,ws_get(st,c->front),on);
             st_slider(d,ix,y+h-6,iw,5,v,c->rear,ws_get(st,c->rear),on);}
    else st_slider(d,ix,y+h-10,iw,7,v,c->front,ws_get(st,c->front),on);
}
/* The Colour tool's picture: the twelve colours as a wheel (Yellow at the top, clockwise, as the OM-3's Color
 * Creator), each the colour the recipe makes it, a dark dot on those it changes; the one adjusted pulled out, ringed
 * gold, and its colour in the middle */
static void st_colour_wheel(struct display_list *d,const struct recipe *v,int sector,int cx,int cy,int R)
{
    /* R3-6 (owner, 2026-12-08: not the pie; "something like" the summary's wheel, the hue shift "really handy", the area
       better used): each colour a round blob where the recipe puts it - round the wheel by its hue shift, out from the
       middle by its saturation, in its new colour (lighter or darker in the colour itself) - and a line from a small
       mark where the camera has it. The colour adjusted is ringed in gold, with a tick on the rim (-1: none).
       One size for every blob (owner, round 7: sized by lightness they overlapped and were not readable): twelve
       at 62% of the rim are about 28 px apart at R 100, a blob 14 px across with its 2 px edge */
    int r=R-14,size=R/14<4?4:R/14;
    wheel_rim(d,cx,cy,R,5,24,T_SURFACE);
    st_dot(d,cx,cy,r*62/100+1,T_LINE);st_dot(d,cx,cy,r*62/100-1,T_SURFACE);
    for(int pass=0;pass<2;pass++)           /* the marks and lines first, every blob over them */
    for(int j=0;j<12;j++){
        int k=sector>=0?(sector+1+j)%12:j;  /* the one adjusted last, on top */
        int a0=sector_hue[k],a1=a0+4*v->v[EV_HUE+k],f=10*(62+7*v->look.sat[k]);
        f=f<80?80:f>1000?1000:f;
        int x0=wheel_x(cx,r,a0,620),y0=wheel_y(cy,r,a0,620),x1=wheel_x(cx,r,a1,f),y1=wheel_y(cy,r,a1,f);
        if(!pass){
            if(x0!=x1||y0!=y1){st_dot(d,x0,y0,3,T_MUTED);st_line(d,x0,y0,x1,y1,k==sector?6:4,k==sector?T_GOLD:T_MUTED);}
            continue;
        }
        if(k==sector){
            st_dot(d,x1,y1,size+6,T_GOLD);
            st_line(d,wheel_x(cx,R+3,a0,1000),wheel_y(cy,R+3,a0,1000),wheel_x(cx,R-7,a0,1000),wheel_y(cy,R-7,a0,1000),
                    12,T_GOLD);
        }
        int sz=k==sector?size+2:size;
        st_dot(d,x1,y1,sz+2,T_BG);st_dot(d,x1,y1,sz,sector_rgb(v,k,0,0,0));
    }
}
/* The camera's A-B / G-M grid, c px a cell: the shift's dot, a dim one where it started */
static void st_wb_grid(struct display_list *d,const struct recipe *v,const struct recipe *st,int x,int y,int c)
{
    /* two steps a cell (8 x 8, the last row and column one step): 64 records for the camera's renderer, not 225 */
    for(int j=0;j<8;j++)for(int i=0;i<8;i++){
        int ab=-7+2*i,gm=7-2*j,cw=i<7?2*c:c,ch=j<7?2*c:c;
        shelf_box(d,x+(ab+7)*c,y+(7-gm)*c,cw,ch,0,wb_rgb(ab+(i<7),gm-(j<7)));
    }
    shelf_box(d,x+7*c+c/2,y,1,15*c,0,T_BG);shelf_box(d,x,y+7*c+c/2,15*c,1,0,T_BG);
    int sx=x+(st->look.wb_ab+7)*c+c/2,sy=y+(7-st->look.wb_gm)*c+c/2,px=x+(v->look.wb_ab+7)*c+c/2,py=y+(7-v->look.wb_gm)*c+c/2;
    if(sx!=px||sy!=py)st_dot(d,sx,sy,4,T_MUTED);
    st_dot(d,px,py,8,T_BG);st_dot(d,px,py,5,T_CREAM);
}
/* The width st_hints takes for h */
static int st_hints_w(const struct st_hint *h,int n)
{
    int w=0;
    if(n>5)n=5;
    for(int i=0;i<n;i++){
        const char *k=h[i].key;int aw=display_advance(16,h[i].action);
        w+=(k[0]>=1&&k[0]<=4&&!k[1]?(k[0]<=2?40:26):display_advance(12,k)+14)+9+(aw>200?200:aw)+(n>4?14:24);
    }
    return w-(n>4?14:24);
}
/* See-through (owner, 2026-12-07, after the OM-3's Color Creator: "truly transparent ... make each of the elements a
 * little bigger", readable): while a tool is adjusted the picture is the camera's own, under floating chips only - the
 * colour (or tool) and whether it shows live at the top, the tool's picture at the bottom left, the controls as chips
 * along the bottom (three at a time, the adjusted one ringed in gold), the keys on a pill under them. Text 14 px and up.
 * The drawing's surface starts clear (the Color Creator's ring shows live view the same way; camera check pending) */
/* R5-13 phase 2 (idea 11): gradient sliders - the bar shows what moving it does. The colour at step `step` of p, 1;
 * 0 where the control has no colour of its own (a plain track) */
static int st_grad_rgb(const struct recipe *v,int p,int step,unsigned *col)
{
    static const short tone_l[5]={10,30,50,70,90},mix_h[3]={0,120,230};
    if(p<WP_MIX){
        int k=p%12,dh=0,ds=0,dl=0;
        if(p>=WP_LIGHT)dl=step-v->v[EV_LIGHT+k];else if(p>=WP_HUE)dh=step-v->v[EV_HUE+k];else ds=step-v->look.sat[k];
        *col=sector_rgb(v,k,dh,ds,dl);
    }else if(p<WP_TINT){int ch=(p-WP_MIX)/2;    /* a channel: its hue swung, or grey to its colour */
        *col=(p-WP_MIX)&1?hsl(mix_h[ch],45+step*6,50):hsl(mix_h[ch]+step*8,70,52);}
    else if(p<WP_BALANCE)*col=hsl(sector_hue[ws_get(v,p-1)%12],step*6,50);   /* a tint's strength (its colour: cells) */
    else if(p==WP_BALANCE){              /* toward the shadows' tint, or the highlights' */
        int sb=step<0,k=sb?0:2;*col=hsl(sector_hue[v->v[EV_TINTS+2*k]%12],(sb?-step:step)*9,48);}
    else if(p>=WP_BLACKS && p<=WP_HIGHLIGHTS){    /* its band's grey, darker or lighter */
        int b=p==WP_BLACKS?0:p==WP_WHITES?4:p-WP_SHADOWS+1;*col=hsl(0,0,tone_l[b]+step*(b==0||b==4?2:4));}
    else if(p==WP_CONTRAST)*col=hsl(0,0,30+(step+2)*12);
    else if(p==WP_KELVIN)*col=kelvin_rgb(step);
    else if(p==WP_AB)*col=wb_rgb(step,0);
    else if(p==WP_GM)*col=wb_rgb(0,step);
    else return 0;
    return 1;
}
/* One gradient bar w x h at x, y for p: its band (or a plain track filled from zero), a gold edge when adjusted, a
 * dim tick where it started, a round knob at the value */
#define GRAD_SEGS 10
static void st_gbar(struct display_list *d,int x,int y,int w,int h,const struct recipe *v,int p,int was,int on)
{
    int lo=ws_lo(p),hi=ws_hi(p),val=ws_get(v,p),r=h/2;
    unsigned col;
    if(hi<=lo||w<2*h)return;
    if(p==WP_WBMODE || (p>=WP_TINT&&p<WP_BALANCE&&!((p-WP_TINT)&1))){st_slider(d,x,y,w,h,v,p,was,on);return;}
    if(on)shelf_box(d,x-2,y-2,w+4,h+4,r+2,T_GOLD);
    if(st_grad_rgb(v,p,lo,&col)){      /* the ends round: the last and the first drawn first, the middle over them */
        int sw=w/GRAD_SEGS;
        for(int j=GRAD_SEGS-1,o=0;o<GRAD_SEGS;o++,j=o==1?0:o-1){
            int sx=x+w*j/GRAD_SEGS,ex=x+w*(j+1)/GRAD_SEGS,at2=lo*2*GRAD_SEGS+(hi-lo)*(2*j+1);
            st_grad_rgb(v,p,at2/(2*GRAD_SEGS),&col);
            if(j==GRAD_SEGS-1)shelf_box(d,sx-sw/2,y,ex-sx+sw/2,h,r,col);
            else if(j==0)shelf_box(d,sx,y,ex-sx+sw/2,h,r,col);
            else shelf_box(d,sx,y,ex-sx,h,0,col);
        }
    }else{
        int z=x+r+(w-h)*(lo<0?-lo:0)/(hi-lo),mx=x+r+(w-h)*(val-lo)/(hi-lo);
        shelf_box(d,x,y,w,h,r,T_LINE);
        if(mx!=z)shelf_box(d,mx<z?mx:z,y+h/4,mx<z?z-mx:mx-z,h-h/2,h/4,on?T_GOLD:T_MUTED);
    }
    int mx=x+r+(w-h)*(val-lo)/(hi-lo),gx=x+r+(w-h)*(was-lo)/(hi-lo);
    if(lo<0)shelf_box(d,x+r+(w-h)*(-lo)/(hi-lo),y+h,1,4,0,T_DIM);
    if(was!=val)shelf_box(d,gx-1,y-3,2,h+6,0,T_MUTED);
    st_dot(d,mx,y+r,r+4,T_BG);st_dot(d,mx,y+r,r+2,on?T_GOLD:T_CREAM);
}
/* A control as a gradient slider row at y: its name and value (16 px), then its bar (a pair: two); the height used */
static int st_grow(struct display_list *d,int x,int y,int w,int bh,const struct ws_ctl *c,const struct recipe *v,
                   const struct recipe *st,int on,int idx)
{
    static char a[16],b[16],line[24];
    int off=!ws_ctl_on(c,v),ix=x+12,iw=w-24,n=0,pair=c->rear>=0;
    line[0]=0;
    if(off)ln_put(line,24,&n,"Off");
    else if(c->front>=0){
        ln_put(line,24,&n,ws_text(v,c->front,a));
        if(pair){const char *r=ws_text(v,c->rear,b);if(!(r[0]=='-'&&!r[1])){ln_put(line,24,&n," ");ln_put(line,24,&n,r);}}
    }
    int vw=display_advance(16,line);if(vw>iw/2)vw=iw/2;
    if(on)shelf_box(d,x,y,3,24,1,T_GOLD);
    label_right(d,x+w-12,y+18,16,vw,off?T_DIM:on?T_GOLD:T_CREAM,line);
    label(d,ix,y+18,16,iw-vw-8,off?T_DIM:on?T_CREAM:T_MUTED,c->label);
    hit_add(x,y,w,26,HIT_CTL,idx,-1,-1,0,0,0);
    if(c->front<0)return 26;
    int by=y+28,h=26+bh+8;
    hit_add(x,by-8,w,bh+(pair?12:16),HIT_BAR,idx,c->front,-1,ix,iw,bh/2);
    if(pair)hit_add(x,by+bh+4,w,bh+12,HIT_BAR,idx,c->rear,-1,ix,iw,bh/2);
    st_gbar(d,ix,by,iw,bh,v,c->front,ws_get(st,c->front),on&&!off);
    if(pair){st_gbar(d,ix,by+bh+8,iw,bh,v,c->rear,ws_get(st,c->rear),on&&!off);h+=bh+8;}
    return h;
}
/* The view switch (R5-13): one segment per view, the one shown filled gold */
static void st_switch(struct display_list *d,int t,int at,int x,int y,int w)
{
    int n=ws_views(t),hw=w/n;
    shelf_box_rgba(d,x,y,w,32,16,T_INK<<8|0x99u,0);shelf_box_rgba(d,x,y,w,32,16,T_LINE<<8|255u,4);
    for(int i=0;i<n;i++){
        if(i==at)shelf_box(d,x+2+i*hw,y+2,hw-4,28,14,T_GOLD);
        hit_add(x+i*hw,y-4,hw,40,HIT_VIEW,i,-1,-1,0,0,0);
        display_type(d,x+i*hw+hw/2,y+22,n>2?14:15,hw-8,1,rgba(i==at?T_INK:T_CREAM),ws_view_names[t][i]);
    }
}
/* Base (R5-13, after round 4's mock-up the owner liked): the recipe it starts from and the one it blends with as
 * cards, the amount as a bar between them, the result's colours under it */
static void st_base_view(struct display_list *d,const struct studio_style *s,int n,int sel,
                         const struct recipe *v,int x,int y,int w)
{
    const struct ws_draft *ws=s->ws;
    int bl=ws->blend!=WS_OFF,sh=bl?ws->share:0;
    static char pa[12];int q=0;
    for(int i=0;i<2&&i<n;i++){
        int cy=y+6+i*96,on=sel==i;
        const char *name=i?(bl&&s->ws_blend?s->ws_blend:"None"):s->ws_base?s->ws_base:"";
        label(d,x+4,cy+14,14,w,T_MUTED,i?"BLEND WITH":"START FROM");
        st_chip(d,x,cy+22,w,56,on);
        hit_add(x,cy,w,80,HIT_CTL,i,-1,-1,0,0,0);
        label(d,x+16,cy+58,20,w-60,i&&!bl?T_DIM:on?T_GOLD:T_CREAM,name);
        label_right(d,x+w-14,cy+58,22,30,on?T_GOLD:T_MUTED,">");
    }
    {   /* the amount: the start's share in cream, the blend's in gold, a knob between */
        int ay=y+206,on=sel==2,bx=x+12,bw=w-24,split=bx+bw*(100-sh)/100;
        pa[0]=0;
        if(!bl)ln_put(pa,12,&q,"Off");else if(sh==100)ln_put(pa,12,&q,"100 %");else{ln_num(pa,12,&q,sh,0);ln_put(pa,12,&q," %");}
        if(on)shelf_box(d,x,ay,3,24,1,T_GOLD);
        label(d,bx,ay+18,16,bw/2,bl?on?T_CREAM:T_MUTED:T_DIM,"Amount");
        label_right(d,bx+bw,ay+18,16,bw/2,bl?on?T_GOLD:T_CREAM:T_DIM,pa);
        if(on)shelf_box(d,bx-2,ay+26,bw+4,18,9,T_GOLD);
        hit_add(x,ay,w,56,HIT_BAR,2,-1,-1,bx,bw,0);
        shelf_box(d,bx,ay+28,bw,14,7,bl?T_GOLD:T_RAISED);
        if(bl&&split>bx)shelf_box(d,bx,ay+28,split-bx+(split<bx+bw?7:0),14,7,T_CREAM);
        if(bl){st_dot(d,split,ay+35,11,T_BG);st_dot(d,split,ay+35,9,on?T_GOLD:T_CREAM);}
    }
    label(d,x+4,y+290,14,w,T_MUTED,"THE RESULT");
    swatches(d,x+4,y+300,w-8,40,v,1);
}
/* R5-13 (idea 11, owner 2026-12-11): a tool's icon for the rail, s px from its middle; on: gold */
static void st_tool_icon(struct display_list *d,int t,int cx,int cy,int s,unsigned colour)
{
    static const unsigned wheel[6]={0xe8c33au,0xe2643au,0xcf3aa8u,0x3c64d8u,0x2fc6cfu,0x3ac24au};
    switch(t){
    case WT_BASE:                       /* two recipes, one over the other */
        shelf_box_rgba(d,cx-s+s/3,cy-s,s+s/3,s+s/3,3,colour<<8|0x80u,0);
        shelf_box_rgba(d,cx-s,cy-s/3,s+s/3,s+s/3,3,colour<<8|255u,8);
        break;
    case WT_COLOUR:for(int i=0;i<6;i++)st_dot(d,cx+s*isin(i*60+90)/1600,cy-s*isin(i*60)/1600,s/2,wheel[i]);break;
    case WT_SPLIT:st_dot(d,cx-s/3,cy,s*2/3,0x4f7fd8u);st_dot(d,cx+s/3,cy,s*2/3,0xe0a050u);break;
    case WT_WB:                         /* a sun */
        st_circle(d,cx,cy,s/2,colour<<8|255u,8);
        for(int i=0;i<8;i++){int a=i*45;
            st_line(d,cx+s*7/10*isin(a+90)/1000,cy-s*7/10*isin(a)/1000,cx+s*isin(a+90)/1000,cy-s*isin(a)/1000,8,colour);}
        break;
    case WT_TONE:
        shelf_box_rgba(d,cx-s,cy-s,2*s,2*s,3,colour<<8|0x90u,6);
        st_line(d,cx-s,cy+s,cx+s,cy-s,10,colour);
        break;
    case WT_MIX:st_dot(d,cx,cy-s/3,s/2,0xe0504au);st_dot(d,cx-s/3,cy+s/4,s/2,0x4ac060u);st_dot(d,cx+s/3,cy+s/4,s/2,0x4a7ae0u);break;
    default:for(int i=0;i<3;i++)for(int j=0;j<3;j++)st_dot(d,cx-s*2/3+i*s*2/3,cy-s*2/3+j*s*2/3,(i+j)%2?3:2,colour);
    }
}
/* The rail (R5-13): the tools as icons down the left, the one shown marked; on the rail (Left from a tool's first
 * control) its edge is gold and the tool's name shows beside it, gone once back in the controls */
#define RAIL_Y 66
#define RAIL_STEP 52
static void st_rail(struct display_list *d,int t,int on)
{
    st_chip(d,8,RAIL_Y,52,WT_COUNT*RAIL_STEP+8,on);
    for(int i=0;i<WT_COUNT;i++){
        int cy=RAIL_Y+4+i*RAIL_STEP+RAIL_STEP/2;
        if(i==t){shelf_box(d,12,cy-22,44,44,10,T_RAISED);shelf_box(d,9,cy-14,4,28,2,T_GOLD);}
        st_tool_icon(d,i,34,cy,12,i==t?T_GOLD:on?T_CREAM:T_MUTED);
        hit_add(4,cy-RAIL_STEP/2,60,RAIL_STEP,HIT_RAIL,i,-1,-1,0,0,0);
    }
    if(on){
        int cy=RAIL_Y+4+t*RAIL_STEP+RAIL_STEP/2,nw=display_advance(22,ws_tool_names[t]);
        st_chip(d,66,cy-24,nw+32,48,1);
        label(d,82,cy+9,22,nw,T_CREAM,ws_tool_names[t]);
    }
}
/* See-through (owner, 2026-12-07, after the OM-3's Color Creator: "truly transparent ... make each of the elements a
 * little bigger", readable): while a tool is adjusted the picture is the camera's own. R5-13 (idea 11, owner
 * 2026-12-11): the rail of tools down the left, one glass panel on the right from the top of the screen with the tool
 * and the control in use (and its value) as its title; no Live chip, no keys pill. The panel holds the tool's picture
 * and its controls as rows. The drawing's surface starts clear */
#define PANEL_X 330
#define PANEL_W 374
static void draw_see_through(struct display_list *d,const struct studio_style *s)
{
    /* static: drawing runs only on the camera's UI task, whose stack is small and not ours to size */
    static struct ws_ctl c[WS_CTLS];
    static struct recipe v,st;static struct ws_draft z;
    static char title[40],a[16],b[16];
    int t=s->ws_tool<0||s->ws_tool>=WT_COUNT?0:s->ws_tool,n=ws_controls(t,s->ws_sector,c),sel=s->ws_ctl[t];
    if(sel<0||sel>=n)sel=0;
    ws_value(s->ws,&v);
    z=*s->ws;for(int p=0;p<WP_COUNT;p++)z.adj[p]=0;  /* where the draft started, as the workspace's */
    ws_value(&z,&st);
    int f=c[sel].front,sector=s->ws_sector%12;
    st_rail(d,t,s->ws_rail);
    st_chip(d,PANEL_X,14,PANEL_W,456,0);
    {   /* the title: the tool, then the control in use and its value (Colour: the colour's) in gold at the right */
        const char *name=ws_tool_names[t];
        int q=0,nw=display_advance(22,name),room=PANEL_W-28-nw-18;
        title[0]=0;
        if(t==WT_COLOUR){ln_put(title,40,&q,ws_sectors[sector]);ln_put(title,40,&q," ");}
        ln_put(title,40,&q,c[sel].label);
        if(ws_ctl_on(&c[sel],&v)&&f>=0&&c[sel].kind!=CK_START&&c[sel].kind!=CK_BLEND){
            const char *x=ws_text(&v,f,a);ln_put(title,40,&q," ");ln_put(title,40,&q,x);
            if(c[sel].rear>=0){const char *r=ws_text(&v,c[sel].rear,b);if(!(r[0]=='-'&&!r[1])){ln_put(title,40,&q," ");ln_put(title,40,&q,r);}}
        }
        label(d,PANEL_X+16,46,22,nw,T_CREAM,name);
        label_right(d,PANEL_X+PANEL_W-16,45,display_advance(18,title)<=room?18:15,room,T_GOLD,title);
        shelf_box(d,PANEL_X+12,62,PANEL_W-24,1,0,T_LINE);
    }
    {   /* not Live: say what the picture shows instead, small at the bottom left (every change is in force at once,
           round 13; the effects are the still's; the camera's WB is set in an OK or INFO press) */
        int wb=f==WP_AB||f==WP_GM||f==WP_WBMODE||f==WP_KELVIN;   /* R4-8: WB previewed where wb_live says */
        int cam=(f>=WP_SAT&&f<WP_HUE)||(f>=WP_SHADOWS&&f<=WP_CONTRAST)||f==WP_SHARP;   /* Color Creator's cells */
        int live=(f>=WP_HUE&&f<WP_SHADOWS)||(wb&&s->wb_live&&!s->wb_pending)||(cam&&s->cc_live);
        const char *w=f<0||live||(wb&&!s->wb_pending)?0:wb?"INFO sets the WB":f>=WP_HALATION?"Stills only":
                      cam?"On the camera's mode":"Set on Done";
        if(w){
            int ww=display_advance(15,w);
            st_chip(d,68,434,ww+24,32,0);
            label(d,80,456,15,ww,T_GOLD,w);
        }
    }
    /* R5-13: the view switch (INFO the next) under the title where a tool has more than one; then the view */
    int view=s->ws_view[t]%ws_views(t),Y0=70;
    if(ws_views(t)>1){st_switch(d,t,view,PANEL_X+12,Y0,PANEL_W-24);Y0+=42;}
    const int PX=PANEL_X+12,PW=PANEL_W-24,ROWS=PANEL_X+6,RW=PANEL_W-12;
    int sliders=0;                      /* the view is the tool's controls as gradient sliders */
    if(t==WT_BASE)st_base_view(d,s,n,sel,&v,PX,Y0,PW);
    else if(t==WT_COLOUR && view==0){   /* one colour: the twelve, before over after, then its H, S, L */
        swatches(d,PX+4,Y0+4,PW-8,34,&v,1);
        int sw=(PW-8)/12;
        shelf_box_rgba(d,PX+4+sector*sw-3,Y0,sw+4,42,4,T_GOLD<<8|255u,10);
        for(int k=0;k<12;k++)hit_add(PX+4+k*sw,Y0-4,sw,50,HIT_SECTOR,k,-1,-1,0,0,0);
        for(int i=0;i<n;i++)st_grow(d,ROWS,Y0+56+i*92,RW,18,&c[i],&v,&st,i==sel,i);
    }
    else if(t==WT_COLOUR && view==1)draw_hsl(d,&v,&st,sector,sel<3?sel:0,PX+4,Y0-8,PW-8);   /* R4-11: all colours */
    else if(t==WT_DETAIL || (view==0 && t!=WT_TONE) || (t==WT_TONE && view==1))sliders=1;
    else{   /* a picture, its controls as rows under it, four at a time about the adjusted one */
        int PY=Y0,PH=470-8-4*40-PY,cx=PX+PW/2,cy=PY+PH/2;
        if(t==WT_COLOUR){int R=PH/2-6;st_disc(d,cx,cy,R+10);st_colour_wheel(d,&v,sector,cx,cy,R);}
        else if(t==WT_SPLIT){
            int bnd=f>=WP_TINT&&f<WP_BALANCE?(f-WP_TINT)/2:1;
            static const char *const bands[3]={"SHADOWS","MIDTONES","HIGHLIGHTS"};
            st_split_wheel(d,&v,&st,bnd,cx-50,cy,PH/2-8);
            display_type(d,PX+PW-62,cy+6,14,120,1,rgba(T_CREAM),bands[bnd]);
        }else if(t==WT_WB){int k=(PH-6)/15;st_wb_grid(d,&v,&st,PX+(PW-15*k)/2,PY+(PH-15*k)/2,k);}
        else if(t==WT_TONE){
            int tv[6]={v.v[EV_BLACKS],v.look.shadows,v.look.midtones,v.look.highlights,v.v[EV_WHITES],v.look.contrast};
            int t0[6]={st.v[EV_BLACKS],st.look.shadows,st.look.midtones,st.look.highlights,st.v[EV_WHITES],st.look.contrast};
            int pt=f==WP_BLACKS?0:f==WP_SHADOWS?1:f==WP_MIDTONES?2:f==WP_HIGHLIGHTS?3:f==WP_WHITES?4:f==WP_CONTRAST?5:-1;
            static struct rx_curve pc;
            if(s->ws_point>=0)ws_points(s->ws,&pc);else pc=v.curve;  /* Points mode over Live View too (round 13) */
            curve_box(d,PX+6,PY+2,PW-12,PH-4,tv,s->ws_point>=0?-1:pt,t0);
            points_box(d,PX+6,PY+2,PW-12,PH-4,&pc,s->ws_point);
        }else if(t==WT_MIX){
            ws_mix_pic(d,&v,PX+16,PY+4,PW-26,PH-30);
            display_type(d,cx,PY+PH-6,14,PW,1,rgba(T_MUTED),"BEFORE ABOVE, AFTER BELOW");
        }
        int k=n<=4?n:4,first=sel-1;
        if(first>n-k)first=n-k;
        if(first<0)first=0;
        for(int i=first;i<n&&i<first+k;i++)st_ctl_row(d,ROWS,PY+PH+4+(i-first)*40,RW,40,&c[i],&v,&st,i==sel,i);
    }
    if(sliders){    /* every control a gradient slider; bars as thick as the room allows, else a window about the
                       adjusted one (Detail), a mark where there are more */
        int room=470-6-Y0,bh=18,total=0,first=0,last=n-1;
#define ROW_H(i) (34+bh+(c[i].rear>=0?bh+8:0))
        for(;;){total=0;for(int i=0;i<n;i++)total+=ROW_H(i);if(total<=room||bh<=10)break;bh-=4;}
        if(total>room){
            int used=ROW_H(sel);first=last=sel;
            if(sel>0 && used+ROW_H(sel-1)<=room){first=sel-1;used+=ROW_H(first);}
            while(last<n-1 && used+ROW_H(last+1)<=room){last++;used+=ROW_H(last);}
            while(first>0 && used+ROW_H(first-1)<=room){first--;used+=ROW_H(first);}
            total=used;
        }
        int gap=(room-total)/(last-first+1);if(gap>22)gap=22;
        int y=Y0;
        for(int i=first;i<=last;i++){st_grow(d,ROWS,y,RW,bh,&c[i],&v,&st,i==sel,i);y+=ROW_H(i)+gap;}
#undef ROW_H
        if(first>0)st_tri(d,PANEL_X+PANEL_W-8,Y0+8,5,0,T_MUTED);
        if(last<n-1)st_tri(d,PANEL_X+PANEL_W-8,460,5,2,T_MUTED);
    }
}
/* A mono row's name and value, as the panel shows them */
static void mono_row_text(const struct studio_style *s,const struct mono_ui *ui,int c,const char **name,const char **value,
                          char number[8])
{
    *name=c==MC_BASE?"Start from":c==MC_MIXB?"Mix with":c==MC_SHARE?"Its share":
          c>=MC_EFFECT_OFF?studio_effects[c-MC_EFFECT_OFF].name:c==MC_SHADING?"Vignette":mono_label(c);
    if(c==MC_SHARE){int n=0;number[0]=0;ln_num(number,8,&n,ui->share,0);ln_put(number,8,&n," %");}
    *value=c==MC_BASE?s->ws_base:c==MC_MIXB?(s->ws_blend?s->ws_blend:"None"):c==MC_SHARE?number:
           c>=MC_EFFECT_OFF?studio_effects[c-MC_EFFECT_OFF].unavailable:mono_text(c,ui->draft.v[c],number);
}
/* A mono tool over Live View (R4-9, as colour's R4-7): the tool at the top left, the tone curve at the middle right,
 * the controls as chips along the bottom. A Monochrome Profile's settings are the camera's own, written on Save: the
 * picture shows the recipe in use until then, and the chip says so */
static void draw_mono_live(struct display_list *d,const struct studio_style *s)
{
    static char pos[16],number[8];
    const struct mono_ui *ui=s->mono_ui;
    int tool=ui->tool<0||ui->tool>=MT_COUNT?0:ui->tool,n=mono_rows(tool),sel=ui->row[tool];
    if(sel<0||sel>=n)sel=0;
    {
        const char *name=mono_tools[tool],*sub=0;
        int q=0,nw=display_advance(22,name),sw;
        if(n>3){pos[0]=0;ln_num(pos,16,&q,sel+1,0);ln_put(pos,16,&q," of ");ln_num(pos,16,&q,n,0);sub=pos;}
        sw=sub?display_advance(16,sub)+14:0;
        st_chip(d,16,14,nw+sw+28,44,0);
        label(d,30,45,22,nw,T_CREAM,name);
        if(sub)label(d,30+nw+14,44,16,sw,T_MUTED,sub);
    }
    {
        int live=s->mono_preview&&(tool==MT_FILTER||tool==MT_TONING||(tool==MT_TONE&&s->cc_live));   /* R5-9: tone on CC */
        const char *w=live?"Live":"Shows after Save";
        int ww=display_advance(16,w)+(live?20:0);
        st_chip(d,704-ww-28,14,ww+28,44,0);
        if(live)st_dot(d,704-ww-14+5,36,5,T_ALERT);
        label_right(d,690,44,16,ww,live?T_CREAM:T_GOLD,w);
    }
    if(tool==MT_TONE){
        const int PW=232,PH=232,PX=704-PW,PY=72;
        int tone[6]={0,ui->draft.v[MC_SHADOW],ui->draft.v[MC_MID],ui->draft.v[MC_HIGH],0,ui->draft.v[MC_CONTRAST]};
        int c=mono_control_at(tool,sel);
        st_chip(d,PX,PY,PW,PH,0);
        curve_box(d,PX+6,PY+6,PW-12,PH-12,tone,c==MC_SHADOW?1:c==MC_MID?2:c==MC_HIGH?3:c==MC_CONTRAST?5:-1,0);
    }
    {
        int k=n<=3?n:4,gap=12,cw=(704-16-gap*(k-1))/(k?k:1),first=sel-1;
        if(first>n-k)first=n-k;
        if(first<0)first=0;
        for(int i=first;i<n&&i<first+k;i++){
            int c=mono_control_at(tool,i),on=i==sel,x=16+(i-first)*(cw+gap),y=340;
            int off=c==MC_MIXB?0:c==MC_SHARE?ui->mixb<0:c>=MC_EFFECT_OFF||!mono_enabled(&ui->draft,c);
            const char *name,*value;
            mono_row_text(s,ui,c,&name,&value,number);
            st_chip(d,x,y,cw,88,on);
            label(d,x+14,y+28,16,cw-28,off?T_DIM:on?T_CREAM:T_MUTED,name);
            label(d,x+14,y+62,18,cw-28,off?T_DIM:on?T_GOLD:T_CREAM,value?value:"");
        }
    }
    {
        /* the same four as colour's Live View: five are wider than the screen */
        const struct st_hint h[]={{K_LR,"Control"},{"DIAL","Adjust"},{"HOLD OK","Reset"},{"MENU","Back"}};   /* round 14, as colour */
        st_chip(d,16,434,st_hints_w(h,4)+24,34,0);
        st_hints(d,h,4);
    }
}
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *v,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *s,const struct edit *e)
{
    (void)e;                            /* the compact editor's state: the workspace draws from s->ws */
    if (!v->open || v->count<1 || v->cursor<0 || v->cursor>=v->count) return 0;
    struct display_list d;
    display_begin_full(&d,buf,cap);
    st_nhits=0;                         /* touch areas: only what this frame draws over Live View */
    if(s->page==ST_WORKSPACE && s->ws && s->see_through && s->ws_focus && !s->sheet){
        if(!s->ui_hidden)draw_see_through(&d,s);
        else shelf_box_rgba(&d,0,0,1,1,0,0u,0);  /* hidden: one clear record (a list with none is refused) */
        return display_finish(&d);
    }
    if(s->page==ST_EDITOR && s->mono && s->mono_ui && s->mono_ui->focus && s->mono_ui->live && !s->sheet){
        draw_mono_live(&d,s);
        return display_finish(&d);
    }
    shelf_box(&d,0,0,720,480,0,T_BG);
    if((s->page==ST_LIBRARY && s->lib) || (s->page==ST_WORKSPACE && s->ws)){
        /* under a sheet, no page (2026-12-07): every glyph is a record for the camera's renderer, and a sheet over a full
           page made the heaviest frames (80 KB, 445 records); a restart while editing is not explained, so the frames are
           kept well inside the limits */
        if(s->sheet)draw_sheet(&d,s);
        else if(s->page==ST_LIBRARY)draw_library(&d,v,names,applied,s);else draw_workspace(&d,s);
        return display_finish(&d);
    }
    if(s->page==ST_SLOTS){
        draw_slots(&d,s);
        return display_finish(&d);
    }
    char cp[]="Colour 1", mp[]="Mono 1"; cp[7]+=(char)v->slot; mp[5]+=(char)v->slot;
    st_header(&d,s->mono?mp:s->cc?"Color Creator":s->no_dest?"No profile":cp,s->no_dest&&(s->mono||!s->cc)?T_MUTED:T_CREAM);
    label(&d,150,32,14,260,T_MUTED,s->renaming?"Actions":s->page==ST_NAME?"Name":s->mono_ui && s->mono_ui->editing>=0?"Edit saved recipe":"New monochrome copy");
    if(s->page==ST_EDITOR && s->mono && s->mono_ui){
        const struct mono_ui *ui=s->mono_ui;
        int tool=ui->tool;
        /* as in the colour workspace: adjusting folds the tool list away and brings the curve in */
        int x=300,w=392,y=64;
        int tone[6]={0,ui->draft.v[MC_SHADOW],ui->draft.v[MC_MID],ui->draft.v[MC_HIGH],0,ui->draft.v[MC_CONTRAST]};
        if(!ui->focus){
            for(int i=0;i<MT_COUNT;i++)
                st_row(&d,28,64+42*i,236,i==tool?ROW_SELECTED|ROW_FOCUS:0,mono_tools[i],0);
            shelf_box(&d,280,64,1,368,0,T_LINE);
            if(tool==MT_TONE){curve_box(&d,300,64,392,190,tone,-1,0);y=266;}     /* the picture first */
        }else{
            x=28;w=664;
            if(tool==MT_TONE){
                int c=ui->focus?mono_control_at(tool,ui->row[tool]):-1;
                curve_box(&d,28,64,340,340,tone,c==MC_SHADOW?1:c==MC_MID?2:c==MC_HIGH?3:c==MC_CONTRAST?5:-1,0);
                x=392;w=300;
            }
            st_section(&d,x+12,y+10,mono_tools[tool]);y+=18;
        }
        for(int i=0;i<mono_rows(tool);i++){
            int c=mono_control_at(tool,i),off=c==MC_MIXB?0:c==MC_SHARE?ui->mixb<0:!mono_enabled(&ui->draft,c);
            const char *name,*value;char number[8];
            mono_row_text(s,ui,c,&name,&value,number);
            st_row(&d,x,y+40*i,w,(ui->focus && ui->row[tool]==i?ROW_SELECTED|ROW_FOCUS:0)|(off?ROW_OFF:0),name,value);
        }
        if(s->message)label(&d,300,424,14,392,T_GOLD,s->message);
        if(s->sheet)draw_sheet(&d,s);
        else if(ui->focus)HINTS({K_LR,"Control"},{"DIAL","Adjust"},{"HOLD OK","Reset"},{"MENU","Back"});
        else HINTS({"OK",ui->dirty?(ui->editing>=0?"Save and apply":"Save new and apply"):"Apply"},{K_RIGHT,"Adjust"},{"INFO","More"});
    }else{
        label(&d,54,120,14,300,T_MUTED,s->renaming?"RENAME COPY":"SAVE NEW RECIPE");
        for(int i=0;i<12;i++){
            char ch[]={s->draft_name[i],0};int x=54+51*i;
            shelf_box(&d,x,145,45,60,5,i==s->letter?T_RAISED:T_SURFACE);
            if(i==s->letter)shelf_box(&d,x,201,45,4,1,T_GOLD);
            display_type(&d,x+22,188,24,38,1,rgba(T_CREAM),ch);
        }
        label(&d,54,260,15,600,s->message?T_GOLD:T_MUTED,s->message?s->message:"Turn a dial to choose a character");
        HINTS({"OK",s->renaming?"Rename":"Save copy"},{K_LR,"Position"},{"MENU","Back"});
    }
    return display_finish(&d);
}
