#include "studioui.h"
#include "effects.h"
#include "colmap.h"
#include "stockedit.h"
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
/* R5-15: the ink's opacity (255 but for the rail's unselected icons, which let more of Live View through) */
static unsigned ink=255u;
#define rgba(c) ((c)<<8|ink)
#define INK(a) ((a)*ink/255u)
/* R5-15 (owner 2026-12-11): the rail bigger - 7 tools 58 px apart in a 66 px column, icons 18 px from their middle (owner: bigger still) */
#define RAIL_Y 34
#define RAIL_STEP 58
#define RAIL_X 8
#define RAIL_W 66
#define RAIL_RIGHT (RAIL_X+RAIL_W+4)
#define RAIL_ICON 18
int display_advance(int cap,const char *s);
/* R5-15: how far down the panel's content reaches (labels and touch areas right of PANEL_X), for panel_fit */
static int g_bottom;
#define G_EXTENT(x,b) do{if((x)>=330&&(b)>g_bottom)g_bottom=(b);}while(0)
static void label(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    G_EXTENT(x,y+6);
    display_type(d,x,y,cap,width,0,rgba(colour),s);
}
/* Right-aligned at x; squeezed into width like label. Returns the width drawn */
static int label_right(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    int w=display_advance(cap,s);
    if(w>width)w=width;
    G_EXTENT(x,y+6);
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
static void st_circle(struct display_list *d,int cx,int cy,int r,unsigned rgba_,unsigned stroke);
static void st_dot(struct display_list *d,int x,int y,int r,unsigned colour)
{
    if(ink==255u)shelf_oval(d,x-r,y-r,2*r,2*r,colour);else st_circle(d,x,y,r,rgba(colour),0);
}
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
#define K_UP "\x05"
#define K_DOWN "\x06"
struct st_hint { const char *key, *action; };
static void st_hints(struct display_list *d,const struct st_hint *h,int n)
{
    int x=28;
    if(n>5)n=5;
    for(int i=0;i<n;i++){
        const char *k=h[i].key;int w;
        if(k[0]>=1&&k[0]<=6&&!k[1]){
            w=k[0]<=2?40:26;
            shelf_box(d,x,439,w,24,4,T_LINE);
            if(k[0]==1){st_tri(d,x+12,451,5,0,T_CREAM);st_tri(d,x+28,451,5,2,T_CREAM);}
            else if(k[0]==2){st_tri(d,x+12,451,5,3,T_CREAM);st_tri(d,x+28,451,5,1,T_CREAM);}
            else st_tri(d,x+13,451,6,k[0]==3?1:k[0]==4?3:k[0]==5?0:2,T_CREAM);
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
/* (sheet drawing below the pages) */
/* The swatch of colour k with the recipe's hue, saturation and lightness (a step of hue is drawn as 4 degrees) */
static unsigned sector_rgb(const struct recipe *v,int k,int dh,int ds,int dl)
{
    return hsl(sector_hue[k]+4*(v->v[EV_HUE+k]+dh),62+7*(v->look.sat[k]+ds),52+3*(v->v[EV_LIGHT+k]+dl));
}
/* the colour as it is before the recipe's H, S, L (owner 2026-12-14: an unchanged colour's before and after differed -
   the before was drawn its own way): sector_rgb with nothing changed, so an unchanged colour's two halves match */
static unsigned sector_before(int k){return hsl(sector_hue[k],62,52);}
/* R5-13 phase 4: the touch areas of the Live View frame being drawn, latest on top */
#define ST_HITS 64
static int g_panel_end=470;             /* R5-15: the panel's foot, as panel_fit left it (below it, the picture) */
static struct {short x,y,w,h;struct st_hit a;} st_hits[ST_HITS];
static int st_nhits;
static void hit_add(int x,int y,int w,int h,int kind,int idx,int p,int sector,int bx,int bw,int r)
{
    if(kind!=HIT_RAIL)G_EXTENT(x+w,y+h);
    if(st_nhits>=ST_HITS||w<=0||h<=0)return;
    struct st_hit *o=&st_hits[st_nhits].a;
    st_hits[st_nhits].x=(short)x;st_hits[st_nhits].y=(short)y;st_hits[st_nhits].w=(short)w;st_hits[st_nhits].h=(short)h;
    o->kind=kind;o->idx=idx;o->p=p;o->sector=sector;o->x=bx;o->w=bw;o->r=r;
    o->lo=p>=0?ws_lo(p):0;o->hi=p>=0?ws_hi(p):100;
    o->choice=p==WP_WBMODE||p==WP_GRAIN_TYPE||p==WP_BASE||p==WP_BASE2||(p>=WP_TINT&&p<WP_BALANCE&&!((p-WP_TINT)&1));
    st_nhits++;
}
int studio_hit(int x,int y,struct st_hit *out)
{
    for(int i=st_nhits-1;i>=0;i--)
        if(x>=st_hits[i].x&&x<st_hits[i].x+st_hits[i].w&&y>=st_hits[i].y&&y<st_hits[i].y+st_hits[i].h){
            *out=st_hits[i].a;return out->kind;}
    out->kind=!st_nhits||(x>=RAIL_RIGHT&&x<330)||(x>=330&&y>g_panel_end)?HIT_PICTURE:HIT_NONE;   /* the panel's own glass and the rail's: nothing */
    return out->kind;
}
int studio_hit_value(const struct st_hit *h,int x,int y)
{
    int lo=h->lo,hi=h->hi,v,span=h->w-2*(h->r<0?-h->r:h->r);
    if(h->choice)v=lo+(x-h->x)*(hi-lo+1)/(h->w>0?h->w:1);
    else if(span<=0)v=lo;
    else{
        int a=h->r<0?(h->x+h->w+h->r-y)*(hi-lo):(x-h->x-h->r)*(hi-lo);   /* upright: from the foot up */
        v=lo+(a<0?(a-span/2)/span:(a+span/2)/span);
    }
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
                      r==SR_RESET_TOOL?s->reset_label:r==SR_EDIT?"Edit":r==SR_RESTORE?(s->restore_builtin?"Restore built-in version":"Restore card version"):r==SR_PASTE?s->paste_label:r==SR_DISCARD&&s->sheet==SH_RESET?"Undo all changes":r==SR_PASTE_FROM?"From":r==SR_PALETTE?"Studio colours":r>=0&&r<=SR_CP3?labels[r]:"";
        st_row(d,160,y+38*i,400,(i==s->sheet_row?ROW_SELECTED|ROW_FOCUS:0)|(r==SR_DELETE||r==SR_DISCARD||r==SR_RESTORE?ROW_ALERT:0)|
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
/* A floating chip over live view (owner, 2026-12-07: "just a hint of being able to see through them"): the background
 * at ST_GLASS of 255 so the picture shows faintly through, a faint light edge, the accent's outline when it is the
 * one adjusted. The drawing's plane is laid over live view with its alpha (the clear surface shows the picture), so
 * the box's alpha is what shows through; camera check pending */
#ifndef ST_GLASS
#define ST_GLASS 0xd8u
#endif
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
/* See-through (owner, 2026-12-07, after the OM-3's Color Creator: "truly transparent ... make each of the elements a
 * little bigger", readable): while a tool is adjusted the picture is the camera's own, under floating chips only - the
 * colour (or tool) and whether it shows live at the top, the tool's picture at the bottom left, the controls as chips
 * along the bottom (three at a time, the adjusted one ringed in gold), the keys on a pill under them. Text 14 px and up.
 * The drawing's surface starts clear (the Color Creator's ring shows live view the same way; camera check pending) */
/* R5-13: idea 11 as the agreed mock-up draws it (owner, 2026-12-11: "it should be exactly the same"): every size,
 * place and colour below is tools/design/r511_round3.py / r511_round4.py / r511_round5.py's, in the same 720 x 480
 * pixels. What the camera cannot do the same: the type is the camera's own font (one weight), gradients are
 * GRAD_SEGS bands, and Detail's 1:1 crop is not possible over Live View (the picture is the camera's) */
#define PANEL_X 330
#define PANEL_W 374
#define PANEL_GLASS 0x80u
#define CARD_GLASS 0xa0u
#define ST_R 10                           /* R5-15: every box's corners (tracks and knobs: round) */
#define GRAD_SEGS 10

static const unsigned mock_hues[12]={0xd8c23au,0xe0902eu,0xe2643au,0xd93a3au,0xcf3aa8u,0x8a44d6u,0x3c64d8u,0x2f9ad8u,
                                     0x2fc6cfu,0x2fc79au,0x3ac24au,0x9ccc3au};
/* the mock-up's glass: SURFACE at its opacity (0..255), an edge of `quarter`/4 px */
static void st_glass(struct display_list *d,int x,int y,int w,int h,int r,unsigned alpha,unsigned edge,unsigned quarter)
{
    shelf_box_rgba(d,x,y,w,h,r,T_SURFACE<<8|alpha,0);
    if(quarter)shelf_box_rgba(d,x,y,w,h,r,edge<<8|255u,quarter);
}
static void sign_rgba(struct display_list *d,const int *p,unsigned n,unsigned rgba_)
{
    unsigned char ops[12];short xy[22];
    if(n>10)n=10;
    for(unsigned i=0;i<n;i++){ops[i]=i?4:2;xy[2*i]=(short)(4*p[2*i]);xy[2*i+1]=(short)(4*((int)d->height-p[2*i+1]));}
    ops[n]=0;
    display_path(d,ops,xy,n+1,n,rgba_,0);
}
/* An open line through n points (n <= 12), quarter/4 px wide */
static void st_polyline(struct display_list *d,const int *p,unsigned n,unsigned quarter,unsigned colour)
{
    unsigned char ops[13];short xy[24];
    if(n>12)n=12;
    for(unsigned i=0;i<n;i++){ops[i]=i?4:2;xy[2*i]=(short)(4*p[2*i]);xy[2*i+1]=(short)(4*((int)d->height-p[2*i+1]));}
    display_path(d,ops,xy,n,n,rgba(colour),quarter);
}
/* cos and sin of degrees x 1000, screen axes (y down) */
static int mcos(int a){return isin(a+90);}
/* round 5's seg(): the ring piece between radii r0 and r1 from angle a0 to a1 (degrees, clockwise from 3 o'clock) */
static void st_seg(struct display_list *d,int cx,int cy,int r0,int r1,int a0,int a1,unsigned rgba_)
{
    int p[20],n=0;
    for(int k=0;k<5;k++){int a=a0+(a1-a0)*k/4;p[n++]=cx+r1*mcos(a)/1000;p[n++]=cy+r1*isin(a)/1000;}
    for(int k=4;k>=0;k--){int a=a0+(a1-a0)*k/4;p[n++]=cx+r0*mcos(a)/1000;p[n++]=cy+r0*isin(a)/1000;}
    sign_rgba(d,p,10,rgba_);
}
static unsigned mixc(unsigned a,unsigned b,int t)    /* t 0..1000 from a to b */
{
    unsigned o=0;
    for(int s=0;s<24;s+=8){int x=(int)(a>>s&255),y=(int)(b>>s&255);o|=(unsigned)(x+(y-x)*t/1000)<<s;}
    return o;
}
/* A gradient's GRAD_SEGS bands from k stops (at: 0..1000) */
static void ramp(unsigned out[GRAD_SEGS],const unsigned *cols,const short *at,int k)
{
    for(int j=0;j<GRAD_SEGS;j++){
        int t=(2*j+1)*1000/(2*GRAD_SEGS),i=0;
        while(i<k-2&&t>at[i+1])i++;
        int span=at[i+1]-at[i];
        out[j]=mixc(cols[i],cols[i+1],span?(t-at[i])*1000/span:0);
    }
}
static void ramp2(unsigned out[GRAD_SEGS],unsigned a,unsigned b)
{const unsigned c[2]={a,b};const short at[2]={0,1000};ramp(out,c,at,2);}
static void ramp3(unsigned out[GRAD_SEGS],unsigned a,unsigned b,unsigned c,int mid)
{const unsigned k[3]={a,b,c};const short at[3]={0,(short)mid,1000};ramp(out,k,at,3);}
/* A band w x h, its ends round (vertical: from the bottom up) */
static void st_band(struct display_list *d,int x,int y,int w,int h,const unsigned *cols,int up)
{
    int r=(up?w:h)/2,len=up?h:w,sw=len/GRAD_SEGS;
    G_EXTENT(x+w,y+h+4);
    for(int j=GRAD_SEGS-1,o=0;o<GRAD_SEGS;o++,j=o==1?0:o-1){   /* the ends first, the middle over their round */
        int a=len*j/GRAD_SEGS,b=len*(j+1)/GRAD_SEGS,e=j==GRAD_SEGS-1?-sw/2:0,f=j==0?sw/2:0,rr=e||f?r:0;
        if(!up)shelf_box(d,x+a+e,y,b-a-e+f,h,rr,cols[j]);
        else shelf_box(d,x,y+h-b-f,w,b-a-e+f,rr,cols[j]);
    }
}
static int g_pos(int v,int lo,int hi){return hi>lo?(v<lo?0:v>hi?1000:(v-lo)*1000/(hi-lo)):500;}
/* round 3's gslider: the name and the value above (18 and 20 px, gold when adjusted), the bar (h px) showing what
 * moving it does, the middle marked, the knob at pos (0..1000) */
/* The dial sign (design language, owner round 22: a picture, not "front dial" in words; style A chosen from four
 * mock-ups, research/dial-sign-options.png): a knurled dial with F (the front dial) or R (the rear) in it, in the
 * label's colour. 22 x 22 px, its foot on the text's baseline y */
#define DIAL_SIGN_W 22
static void g_dial_sign(struct display_list *d,int x,int y,int front,unsigned colour)
{
    const int cx=x+11,cy=y-8,r=11;
    st_dot(d,cx,cy,r+1,T_INK);
    st_dot(d,cx,cy,r,colour);
    for(int k=0;k<16;k++)st_seg(d,cx,cy,r-2,r+1,k*45/2-5,k*45/2+5,T_INK<<8|0xffu);   /* the knurling */
    display_type(d,cx,cy+5,11,18,1,rgba(T_INK),front?"F":"R");
    G_EXTENT(x+DIAL_SIGN_W,y+3);
}
/* ---- R5-39 (owner, mock-ups 2026-12-14: "the actual controls are squashed"): the panel's header the tool and its
 * views as icons (INFO the next), its footer what is highlighted and what the dials do, controls on one line each
 * (owner: "inline labels for the sliders"), and the trash button's column down the left (Colour All and Wheel: H S L;
 * Split tone: the bands, Highlights at the top) ---- */
#define P_X0 (PANEL_X+16)
#define P_W (PANEL_W-32)
#define COL_W 34
#define C_X0 (PANEL_X+52)                       /* the content beside the column */
#define C_W (PANEL_W-66)
#define ROW_LW 116                              /* a row's name */
#define ROW_VW 74                               /* its value */
/* R5-39 review (owner: "make sure the font hierarchy is correct"): one scale, and text never squeezed to fit - the
 * title; a control's name and value; a group's heading and a pair's parts (muted, smaller); the footer's words;
 * notes; small tags. Each a size of its own, the next down clearly smaller */
#define FS_TITLE 22
#define FS_ROW 16
#define FS_HEAD 14
#define FS_FOOT 15
#define FS_NOTE 13
#define FS_TAG 11
static int g_part,g_half,g_band;                 /* R5-14: the part the D-pad is on (WS_PART_*), a pair's bar, the band */
static const char *g_foot,*g_rear,*g_front;     /* the footer's words, set as the view is drawn */
static char g_foot_buf[48];
static int g_row_tx,g_row_tw;                  /* the last row's track, for its touch */
static int g_lw;                                /* R5-39 review: a group's names' width - its tracks in line */
static int g_vw;                                /* and its values' width (0: the value's own) - one track length */
static int lw_fit(const char *name,int cur){int w=display_advance(FS_ROW,name)+18;return w>cur?w:cur;}
static unsigned g_glass_from,g_glass_to;
static void g_head(struct display_list *d,const char *tool,int faded)
{
    g_glass_from=d->used;
    st_glass(d,PANEL_X,14,PANEL_W,456,ST_R,faded?0x40u:PANEL_GLASS,T_LINE,faded?3:6);
    g_glass_to=d->used;g_bottom=62;g_panel_end=470;g_lw=0;
    label(d,PANEL_X+16,46,FS_TITLE,PANEL_W/2+24,faded?T_MUTED:T_CREAM,tool);
    shelf_box(d,PANEL_X+12,60,PANEL_W-24,1,0,T_LINE);
}
static void g_view_icon(struct display_list *d,const char *name,int cx,int cy,unsigned c)
{
    switch(name[0]){
    case 'O':shelf_box(d,cx-3,cy-9,6,18,2,c);break;                          /* One: a bar */
    case 'A':for(int i=-1;i<=1;i++)shelf_box(d,cx+i*6-2,cy-9+(i+1)*2,4,18-(i+1)*2,1,c);break;   /* All: bars */
    case 'W':st_circle(d,cx,cy,7,c<<8|255u,14);break;                       /* Wheel: a ring */
    case 'G':for(int i=0;i<3;i++)for(int j=0;j<3;j++)shelf_box(d,cx-9+i*7,cy-9+j*7,5,5,0,c);break;   /* Grid */
    case 'C':{int p[]={cx-9,cy+9,cx-3,cy+7,cx+3,cy-7,cx+9,cy-9};st_polyline(d,p,4,10,c);break;}   /* Curve */
    default:for(int i=-1;i<=1;i++){                                         /* Sliders */
        static const signed char k[3]={4,-3,6};
        shelf_box(d,cx-9,cy+i*6-1,18,2,1,c);st_dot(d,cx+k[i+1],cy+i*6,3,c);}
    }
}
/* the views as icons at the header's right, the one shown gold; INFO the next */
static void g_views(struct display_list *d,int t,int at)
{
    int n=ws_views(t),x=PANEL_X+PANEL_W-12;
    if(n<2)return;
    for(int i=n-1;i>=0;i--){
        x-=32;
        if(i==at){shelf_box(d,x,22,28,28,6,T_RAISED);shelf_box_rgba(d,x,22,28,28,6,T_GOLD<<8|255u,6);}
        g_view_icon(d,ws_view_names[t][i],x+14,36,i==at?T_GOLD:T_MUTED);
        hit_add(x-2,16,32,40,HIT_VIEW,i,-1,-1,0,0,0);
    }
    x-=46;
    shelf_box_rgba(d,x,27,40,18,9,T_MUTED<<8|255u,4);
    display_type(d,x+20,40,10,38,1,rgba(T_MUTED),"INFO");
}
/* the footer under the content: what is highlighted, then the dials' signs and what each does there */
static void g_footer(struct display_list *d)
{
    int y=g_bottom+10;
    if(y<120)y=120;
    if(y>432)return;                    /* no room (Base with the camera base): the title said it before */
    shelf_box(d,PANEL_X+12,y,PANEL_W-24,1,0,T_LINE);
    int r=PANEL_X+PANEL_W-14,base=y+27;
    for(int k=0;k<2;k++){                       /* the front dial at the right, the rear before it */
        const char *w=k?g_rear:g_front;
        if(!w)continue;
        unsigned c=k?T_MUTED:T_GOLD;
        r-=label_right(d,r,base,13,96,c,w)+4;
        g_dial_sign(d,r-DIAL_SIGN_W,base+4,!k,c);
        r-=DIAL_SIGN_W+10;
    }
    if(g_foot&&*g_foot){int room=r-PANEL_X-20,cap=display_advance(FS_FOOT,g_foot)<=room?FS_FOOT:FS_NOTE;
        label(d,PANEL_X+16,base,cap,room,T_CREAM,g_foot);}
    G_EXTENT(PANEL_X+20,y+36);
}
/* One control on a line at centre cy: its name (sub: a pair's part, smaller, right against the track), a thin track
   showing what moving it does, the knob, the value; the line lit when it is the one highlighted */
static void g_row(struct display_list *d,int cy,int x,int w,int lw,const char *name,const char *value,
                  const unsigned *cols,int pos,int sel,int dim,int sub,int centre)
{
    unsigned tc=dim?T_DIM:sel?T_GOLD:T_CREAM;
    const int h=12;
    int nw=display_advance(sub?FS_HEAD:FS_ROW,name)+(sub?14:18);
    if(nw>lw)lw=nw;                     /* the name whole: the track shorter */
    int vw=value?display_advance(FS_ROW,value)+12:0;
    if(vw<ROW_VW)vw=ROW_VW;
    if(vw>130)vw=130;
    if(g_vw)vw=g_vw;                    /* owner: a track's length not to change with its value */
    int tx=x+lw,tw=w-lw-vw,kx=tx+6+(tw-12)*pos/1000;
    g_row_tx=tx;g_row_tw=tw;
    if(sel)shelf_box(d,x-6,cy-17,w+12,34,ST_R,T_RAISED);
    if(sub)label_right(d,tx-14,cy+5,FS_HEAD,lw-14,dim?T_DIM:sel?T_GOLD:T_MUTED,name);
    else label(d,x,cy+6,FS_ROW,lw-14,tc,name);
    label_right(d,x+w,cy+6,FS_ROW,vw-8,tc,value?value:"");
    if(sel)shelf_box(d,tx-2,cy-h/2-2,tw+4,h+4,h/2+2,T_GOLD);
    st_band(d,tx,cy-h/2,tw,h,cols,0);
    if(dim)shelf_box_rgba(d,tx,cy-h/2,tw,h,h/2,T_INK<<8|0x99u,0);
    if(centre)shelf_box_rgba(d,tx+tw/2-1,cy-h/2-3,2,h+6,0,T_CREAM<<8|0x80u,0);
    int r=sel?10:8;
    st_dot(d,kx,cy,r+1,T_INK);st_dot(d,kx,cy,r-1,dim?T_MUTED:T_CREAM);
}
/* a row's touch: the whole line, the value from where the track is */
static void row_hit(int cy,int x,int w,int lw,int idx,int p,int sector)
{
    (void)lw;                           /* the track as g_row drew it */
    hit_add(x-4,cy-17,w+8,34,HIT_BAR,idx,p,sector,g_row_tx,g_row_tw,6);
}
static void g_bin(struct display_list *d,int x,int y,unsigned colour);
/* the trash button's column: its sign at the top, then three tags, the one chosen lit (gold edge: the D-pad on it) */
static void g_column(struct display_list *d,int y0,int y1,const char *const *tags,const signed char *idx,int on)
{
    int x=PANEL_X+8,h=(y1-y0-40)/3,focus=g_part==WS_PART_ROW;
    shelf_box_rgba(d,x,y0,COL_W,y1-y0,ST_R,T_INK<<8|0x66u,0);
    shelf_box_rgba(d,x,y0,COL_W,y1-y0,ST_R,(focus?T_GOLD:T_LINE)<<8|255u,focus?8:4);
    g_bin(d,x+10,y0+26,T_MUTED);
    for(int i=0;i<3;i++){
        int cy=y0+40+h*i+h/2,s=i==on;
        if(s){shelf_box(d,x+4,cy-h/2+3,COL_W-8,h-6,6,T_RAISED);shelf_box_rgba(d,x+4,cy-h/2+3,COL_W-8,h-6,6,T_GOLD<<8|255u,5);}
        display_type(d,x+COL_W/2,cy+8,20,COL_W,1,rgba(s?T_GOLD:T_MUTED),tags[i]);
        hit_add(x,cy-h/2,COL_W,h,HIT_CTL,idx[i],-1,-1,0,0,0);
    }
}
/* A tool's icon (r511_mockups.py S.icon), s px from its middle */
static void st_tool_icon(struct display_list *d,int t,int cx,int cy,int s,unsigned colour)
{
    switch(t){
    case WT_BASE:                       /* two stacked squares */
        shelf_box_rgba(d,cx-s*8/10,cy-s*4/10,s*11/10,s*11/10,3,colour<<8|INK(255u),10);
        shelf_box_rgba(d,cx-s*3/10,cy-s*8/10,s*11/10,s*11/10,3,colour<<8|INK(0x80u),0);
        break;
    case WT_COLOUR:                     /* a small wheel */
        for(int i=0;i<6;i++){int a0=i*60-90,a1=i*60-30,p[10],n=0;
            p[n++]=cx;p[n++]=cy;
            for(int k=0;k<4;k++){int a=a0+(a1-a0)*k/3;p[n++]=cx+s*mcos(a)/1000;p[n++]=cy+s*isin(a)/1000;}
            sign(d,p,5,mock_hues[i*2]);}
        break;
    case WT_SPLIT:                      /* cool and warm halves */
        for(int h=0;h<2;h++){int p[20],n=0;
            for(int k=0;k<=8;k++){int a=h?-90+k*180/8:90+k*180/8;p[n++]=cx+s*mcos(a)/1000;p[n++]=cy+s*isin(a)/1000;}
            sign(d,p,9,h?0xe0a050u:0x4f7fd8u);}
        break;
    case WT_WB:                         /* a sun */
        st_circle(d,cx,cy,s*45/100,colour<<8|INK(255u),10);
        for(int i=0;i<8;i++){int a=i*45;
            st_line(d,cx+s*7*mcos(a)/10000,cy+s*7*isin(a)/10000,cx+s*mcos(a)/1000,cy+s*isin(a)/1000,10,colour);}
        break;
    case WT_TONE:{                      /* an S in a box */
        shelf_box_rgba(d,cx-s,cy-s,2*s,2*s,3,colour<<8|INK(0x99u),6);
        int p[18],n=0;
        for(int k=0;k<=8;k++){   /* the cubic (cx-s,cy+s) (cx-.2s,cy+s) (cx+.2s,cy-s) (cx+s,cy-s) */
            int u=k*125,v=1000-u;
            long bx=(long)v*v/1000*v/1000*(-s*10)+3L*v*v/1000*u/1000*(-s*2)+3L*v*u/1000*u/1000*(s*2)+(long)u*u/1000*u/1000*(s*10);
            long byy=(long)v*v/1000*v/1000*(s*10)+3L*v*v/1000*u/1000*(s*10)+3L*v*u/1000*u/1000*(-s*10)+(long)u*u/1000*u/1000*(-s*10);
            p[n++]=cx+(int)(bx/10000);p[n++]=cy+(int)(byy/10000);}
        st_polyline(d,p,9,10,colour);
        break;}
    case WT_MIX:{                       /* three circles */
        static const unsigned c[3]={0xe0504au,0x4ac060u,0x4a7ae0u};
        for(int i=0;i<3;i++){int a=i*120-90;
            st_circle(d,cx+s*42*mcos(a)/100000,cy+s*42*isin(a)/100000,s*55/100,c[i]<<8|INK(0xbfu),0);}
        break;}
    case WT_COUNT:                      /* a colour filter (mono): a lens, half tinted */
        st_dot(d,cx,cy,s,0xd0503au);st_dot(d,cx,cy,s-3,T_BG);st_dot(d,cx+s/4,cy,s*2/3,0xd0503au);
        st_circle(d,cx,cy,s,colour<<8|INK(255u),6);
        break;
    default:                            /* Detail: grain dots */
        for(int i=0;i<3;i++)for(int j=0;j<3;j++)st_dot(d,cx-s*7/10+i*s*7/10,cy-s*7/10+j*s*7/10,(i+j)%2?3:2,colour);
    }
}
/* round 2's slim rail (focus: on the rail, its edge gold) and round 3's rail_name while moving along it */
static void st_rail_of(struct display_list *d,int n,const char *const *names,const signed char *icons,int t,int on)
{
    /* R5-15: off the rail, its glass faint and the tools not in use half-seen (more Live View through); on it, as before */
    int mid=RAIL_X+RAIL_W/2;
    st_glass(d,RAIL_X,RAIL_Y,RAIL_W,n*RAIL_STEP+8,ST_R,on?0xe6u:0x73u,on?T_GOLD:T_LINE,on?8:4);
    for(int i=0;i<n;i++){
        int cy=RAIL_Y+4+i*RAIL_STEP+RAIL_STEP/2;
        if(i==t){shelf_box(d,RAIL_X+5,cy-26,RAIL_W-10,52,ST_R,T_RAISED);shelf_box(d,RAIL_X+1,cy-16,4,32,2,T_GOLD);}
        ink=i==t||on?255u:0x8cu;
        st_tool_icon(d,icons?icons[i]:i,mid,cy,RAIL_ICON,i==t?T_GOLD:on?T_CREAM:T_MUTED);
        ink=255u;
        hit_add(RAIL_X-4,cy-RAIL_STEP/2,RAIL_W+8,RAIL_STEP,HIT_RAIL,i,-1,-1,0,0,0);
    }
    if(on){
        int cy=RAIL_Y+4+t*RAIL_STEP+RAIL_STEP/2,nw=display_advance(22,names[t]);
        st_glass(d,RAIL_RIGHT+2,cy-24,nw+40,48,ST_R,0xf5u,T_GOLD,8);
        label(d,RAIL_RIGHT+20,cy+8,22,nw,T_CREAM,names[t]);
    }
}
static void st_rail(struct display_list *d,int t,int on){st_rail_of(d,WT_COUNT,ws_tool_names,0,t,on);}
/* round 4's title_panel: the panel from the top, the tool's icon and name, the control in use and its value in gold */
/* R5-15 (owner: the panel shows Live View through it; Base and WB left a dark block below their last control): the
   panel's foot up to its content - the glass's two records (fill, edge), drawn first, their lower points lifted */
static void panel_fit(struct display_list *d)
{
    int end=g_bottom+18;
    if(end>470)end=470;
    if(end<120)end=120;
    g_panel_end=end;
    int lift=4*(470-end),mid=4*((int)d->height-242);
    if(!lift||d->failed)return;
    for(unsigned at=g_glass_from;at+16<=g_glass_to;){
        u8 *r=d->data+at;
        unsigned ns=(unsigned)(r[12]|r[13]<<8),np=(unsigned)(r[14]|r[15]<<8),al=(ns+3)&~3u;
        if(r[0]!=1&&r[0]!=3)return;
        for(unsigned i=0;i<np;i++){
            u8 *y=r+16+al+4*i+2;int v=y[0]|y[1]<<8;
            if(v<mid){v+=lift;y[0]=(u8)v;y[1]=(u8)(v>>8);}
        }
        at+=16+al+4*np;
    }
}
/* R5-15: what the picture shows when it is not the change (owner: not a pill over Live View) - a small line at the
   panel's foot (a full panel: small at the picture's foot) */
/* Round 30 (owner): the trash button's sign - a small bin - beside the subheadings its press steps round (ws_trash):
   Colour's H S L (All, Wheel), Split tone's bands */
static void g_bin(struct display_list *d,int x,int y,unsigned colour)
{
    shelf_box(d,x+4,y-15,6,2,1,colour);             /* the handle */
    shelf_box(d,x,y-13,14,2,1,colour);              /* the lid */
    shelf_box(d,x+2,y-10,10,11,2,colour);           /* the bin */
    shelf_box(d,x+5,y-8,1,7,0,T_INK);shelf_box(d,x+8,y-8,1,7,0,T_INK);
}
static void g_note(struct display_list *d,const char *w)
{
    if(!w)return;
    if(g_bottom+22<=462){label(d,PANEL_X+16,g_bottom+22,FS_NOTE,PANEL_W-32,T_MUTED,w);return;}
    int ww=display_advance(15,w);       /* a full panel: small at the picture's foot, as before */
    st_glass(d,RAIL_RIGHT+2,436,ww+24,30,ST_R,0xb0u,T_LINE,3);
    label(d,RAIL_RIGHT+14,456,15,ww,T_MUTED,w);
}
/* R5-14: the part of the panel the D-pad is on (WS_PART_*) and, on a pair, its bar; set by draw_see_through */
/* A control's value as Studio writes it (a pair: "a / b"; a tint: its colour and strength, or Off) */
static const char *g_value(const struct recipe *v,const struct ws_ctl *c,char *out,int cap)
{
    static char a[16],b[16];int q=0;
    out[0]=0;
    if(!ws_ctl_on(c,v)){ln_put(out,cap,&q,"Off");return out;}
    if(c->front<0)return out;
    if(c->front==WP_GRAIN && !ws_get(v,WP_GRAIN)){ln_put(out,cap,&q,"Off");return out;}   /* round 30: its tile faded */
    ln_put(out,cap,&q,ws_text(v,c->front,a));
    if(c->rear>=0){
        const char *r=ws_text(v,c->rear,b);
        if(r[0]=='-'&&!r[1])return out;
        int tint=c->front>=WP_TINT&&c->front<WP_BALANCE;
        ln_put(out,cap,&q,tint?" ":" / ");ln_put(out,cap,&q,r);
    }
    return out;
}
/* The grey ramp of a control with no colour of its own (round 4's detail: #5a5f6a to #e8ebf0) */
static void ramp_grey(unsigned out[GRAD_SEGS]){ramp2(out,0x5a5f6au,0xe8ebf0u);}
/* One control as a gradient slider at baseline y, its ramp by what it is */
static void g_ctl(struct display_list *d,int y,const struct ws_ctl *c,int idx,const struct recipe *v,int sel,int h)
{
    static char val[24];
    unsigned cols[GRAD_SEGS];
    int p=c->front,x=PANEL_X+16,w=PANEL_W-32;
    if(p<0)return;
    if(p==WP_KELVIN)ramp3(cols,0x6f9cffu,0xf4f1eau,0xffa040u,450);
    else if(p==WP_CONTRAST)ramp2(cols,0x6a6a6au,0xf4f4f4u);
    else if(p==WP_BLACKS)ramp2(cols,0x000000u,0x3a3a3au);
    else if(p==WP_SHADOWS)ramp2(cols,0x151515u,0x707070u);
    else if(p==WP_MIDTONES)ramp2(cols,0x454545u,0xb0b0b0u);
    else if(p==WP_HIGHLIGHTS)ramp2(cols,0x8a8a8au,0xecececu);
    else if(p==WP_WHITES)ramp2(cols,0xc8c8c8u,0xffffffu);
    else if(p==WP_BALANCE){int sh=sector_hue[v->v[EV_TINTS]%12],hh=sector_hue[v->v[EV_TINTS+4]%12];
        ramp2(cols,v->v[EV_TINTS+1]?hsl(sh,60,45):hsl(185,60,45),v->v[EV_TINTS+5]?hsl(hh,80,55):hsl(35,80,55));}
    else ramp_grey(cols);
    (void)h;                            /* R5-39: one line, y its middle */
    int centre=ws_lo(p)<0&&ws_hi(p)>0,lw=g_lw?g_lw:lw_fit(c->label,ROW_LW);
    g_row(d,y,x,w,lw,c->label,g_value(v,c,val,24),cols,g_pos(ws_get(v,p),ws_lo(p),ws_hi(p)),sel,!ws_ctl_on(c,v),0,centre);
    row_hit(y,x,w,lw,idx,p,-1);
}
/* A pair control as round 4's pair: a tint (a colour round the wheel, its strength) or a channel (hue, strength) */
static void g_ctl_pair(struct display_list *d,int y,const struct ws_ctl *c,int idx,const struct recipe *v,int sel)
{
    static char val[24];
    unsigned c1[GRAD_SEGS],c2[GRAD_SEGS];
    int f=c->front,r=c->rear,p1,p2,x=PANEL_X+16,w=PANEL_W-32;
    if(f>=WP_TINT&&f<WP_BALANCE){       /* the twelve colours in Studio's order, then grey to the colour */
        int k=ws_get(v,f)%12,h=sector_hue[k];
        for(int j=0;j<GRAD_SEGS;j++)c1[j]=hsl(sector_hue[j*12/GRAD_SEGS],80,52);
        ramp2(c2,hsl(h,0,50),hsl(h,85,50));
        p1=k*1000/11;p2=g_pos(ws_get(v,r),ws_lo(r),ws_hi(r));
    }else if(f>=WP_MIX&&f<WP_TINT){
        static const short mh[3]={0,120,230};int h=mh[(f-WP_MIX)/2];
        ramp3(c1,hsl(h-50,80,52),hsl(h,80,52),hsl(h+50,80,52),500);ramp2(c2,hsl(h,0,50),hsl(h,90,50));
        p1=g_pos(ws_get(v,f),ws_lo(f),ws_hi(f));p2=g_pos(ws_get(v,r),ws_lo(r),ws_hi(r));
    }else{
        ramp_grey(c1);ramp_grey(c2);
        p1=g_pos(ws_get(v,f),ws_lo(f),ws_hi(f));p2=g_pos(ws_get(v,r),ws_lo(r),ws_hi(r));
    }
    /* R5-39: the pair's name, then each part on its own line, named (owner: a second bar with no name) */
    const char *a="Amount",*b="Shape";
    if(f>=WP_MIX&&f<WP_TINT){a="Hue";b="Strength";}
    else if(f>=WP_TINT&&f<WP_BALANCE){a="Colour";b="Strength";}
    else if(f==WP_GRAIN){a="Strength";b="Type";}
    else if(f==WP_GND){a="Stops";b="Line";}
    else if(f==WP_GND_EDGE){a="Edge";b="Tilt";}
    int off=!ws_ctl_on(c,v),dim2=f==WP_GRAIN&&!ws_get(v,WP_GRAIN);
    static char u1[16],u2[16];
    label(d,x,y,FS_HEAD,w,off?T_DIM:sel?T_GOLD:T_MUTED,c->label);
    (void)val;
    g_row(d,y+28,x,w,ROW_LW,a,off?"Off":ws_text(v,f,u1),c1,p1,sel&&!g_half,off,1,ws_lo(f)<0);
    row_hit(y+28,x,w,ROW_LW,idx,f,-1);
    g_row(d,y+64,x,w,ROW_LW,b,off?"":ws_text(v,r,u2),c2,p2,sel&&g_half,off||dim2,1,ws_lo(r)<0);
    row_hit(y+64,x,w,ROW_LW,idx,r,-1);
}
/* ---- the screens ---- */
/* A: Base (round 30, owner: "match the strip") - Start from and Blend with as two short filmstrips: the choice in
 * force in the middle, the one before and after either side (the front dial steps along), the amount
 * between them under. The choices go round as ws_cycle: Colour n now (a profile to read), Neutral, the looks; None, the
 * looks */
#define BF_W 104
static void lib_tone(const struct recipe *r,int t[6]);
static void mini_curve(struct display_list *d,int x,int y,int w,int h,const int t[6],unsigned colour);
static void lib_mark(struct display_list *d,int x,int y,int src,unsigned colour);
#define BF_H 50
static const char *base_name(const struct studio_style *s,int blend,int at)
{
    if(blend && at==WS_OFF)return "None";
    if(at==WS_KEPT)return blend?(s->ws_blend?s->ws_blend:""):(s->ws_base?s->ws_base:"");
    if(!blend && at==WS_NEUTRAL)return "Neutral";
    if(!blend && at==WS_CAPTURE)return s->ws->base_src==WS_CAPTURE&&s->ws_base?s->ws_base:"Profile now";
    return at>=0&&at<s->colour_count&&s->colour_names?s->colour_names[at]:"";
}
static void base_frame(struct display_list *d,const struct studio_style *s,int blend,int at,int x,int y,int on,int hot)
{
    static struct recipe r;
    const struct ws_draft *w=s->ws;
    int cur=at==(blend?w->blend:w->base_src),t[6];
    unsigned ink=on?T_CREAM:T_MUTED;
    st_glass(d,x,y,BF_W,BF_H,ST_R,0xc0u,on&&hot?T_GOLD:on?T_CREAM:T_LINE,on&&hot?10:on?5:3);
    if(blend && at==WS_OFF){shelf_box(d,x+BF_W/2-14,y+BF_H/2-1,28,3,1,ink);return;}
    if(!blend && at==WS_CAPTURE && !cur){lib_mark(d,x+BF_W/2-7,y+BF_H/2-8,LS_CAMERA,ink);return;}
    if(!blend && at==WS_NEUTRAL){
        for(int i=0;i<8;i++)shelf_box(d,x+6+i*(BF_W-12)/8,y+6,(BF_W-12)/8-2,14,2,hsl(0,0,22+i*8));
        static const int flat[6]={0,200,400,600,800,1000};
        mini_curve(d,x+8,y+24,40,22,flat,ink);
        return;
    }
    if(cur)r=blend?w->b:w->base;
    else if(!s->lib_recipe || s->lib_recipe(at,&r))return;
    swatches(d,x+6,y+6,BF_W-12,14,&r,0);lib_tone(&r,t);
    mini_curve(d,x+8,y+24,40,22,t,ink);
}
static void base_strip(struct display_list *d,const struct studio_style *s,int blend,int y,int hot)
{
    const struct ws_draft *w=s->ws;
    int first=blend?-1:s->no_dest?-1:-2,count=s->colour_count-first,cur=blend?w->blend:w->base_src,X=PANEL_X;
    if(!blend && cur==WS_CAPTURE && s->no_dest)cur=WS_NEUTRAL;
    label(d,X+16,y-8,14,160,hot?T_GOLD:T_MUTED,blend?"Blend with":"Start from");
    for(int k=-1;k<=1;k++){
        int at=cur;
        if(k){
            int c=cur==WS_KEPT?first-(k>0):cur;          /* a saved blend's own values: the choices start over */
            if(count<=0)continue;
            at=((c-first+k)%count+count)%count+first;
            if(!blend && at==-2)at=WS_CAPTURE;
            if(at==cur)continue;
        }
        int x=X+PANEL_W/2-BF_W/2+k*(BF_W+12);
        base_frame(d,s,blend,at,x,y,!k,hot);
        display_type(d,x+BF_W/2,y+BF_H+18,14,BF_W,1,rgba(!k?(hot?T_GOLD:T_CREAM):T_MUTED),base_name(s,blend,at));
    }
    hit_add(X+8,y-24,PANEL_W-16,BF_H+50,HIT_CTL,blend,-1,-1,0,0,0);
    for(int k=-1;k<=1;k+=2)                 /* round 31: a tap on the one before or after chooses it (sector 100 + step) */
        hit_add(X+PANEL_W/2-BF_W/2+k*(BF_W+12),y,BF_W,BF_H+24,HIT_CTL,blend,-1,100+k,0,0,0);
}
static void v_base(struct display_list *d,const struct studio_style *s,int sel,const struct recipe *v)
{
    static char pa[12],cap[48];
    const struct ws_draft *w=s->ws;
    int bl=w->blend!=WS_OFF,q=0;
    base_strip(d,s,0,96,sel==0);
    base_strip(d,s,1,204,sel==1);
    unsigned cols[GRAD_SEGS];
    ramp2(cols,hsl(30,55,55),hsl(5,80,50));
    pa[0]=0;
    if(!bl)ln_put(pa,12,&q,"Off");else if(w->share>=100)ln_put(pa,12,&q,"100 %");
    else{ln_num(pa,12,&q,w->share,0);ln_put(pa,12,&q," %");}
    g_row(d,318,P_X0,P_W,ROW_LW,"Amount",pa,cols,bl?w->share*10:0,sel==2,!bl,0,0);   /* R5-39: one line */
    row_hit(318,P_X0,P_W,ROW_LW,2,-1,-1);
    g_rear="move";g_front="choose";
    if(!ws_base_on){                         /* round 29: the camera base is hidden by default */
        (void)cap;(void)v;return;
    }
    /* R5-25 (owner round 22): the camera base - its four modes, the recipe's filled - and a second mixed in */
    {
        static char val[24];
        int x=P_X0,w=P_W,mode=v->x[RX_BASE],mix=v->x[RX_BASE_MIX],hot=sel==3,y=362;
        /* R5-39 review: as every control, a line each - the modes on the line, the one in force filled */
        int lw=display_advance(FS_ROW,"Camera base")+18,tx,tw,cw;
        if(lw<ROW_LW)lw=ROW_LW;
        tx=x+lw;tw=w-lw;cw=tw/RXB_COUNT;
        if(hot)shelf_box(d,x-6,y-17,w+12,34,ST_R,T_RAISED);
        label(d,x,y+6,FS_ROW,lw-14,hot?T_GOLD:T_CREAM,"Camera base");
        for(int m=0;m<RXB_COUNT;m++){
            int cx=tx+m*cw;
            shelf_box(d,cx+1,y-12,cw-2,24,5,m==mode?(hot?T_GOLD:T_CREAM):T_SURFACE);
            display_type(d,cx+cw/2,y+4,FS_TAG,cw-4,1,rgba(m==mode?T_INK:T_MUTED),rx_base_names[m]);
        }
        hit_add(x-4,y-17,w+8,34,HIT_BAR,3,WP_BASE,-1,tx,tw,0);
        y=404;hot=sel==4;
        int m2=hot&&!g_half,a2=hot&&g_half;
        q=0;val[0]=0;
        if(mix>0||m2){ln_put(val,24,&q,rx_base_names[v->x[RX_BASE2]%RXB_COUNT]);ln_put(val,24,&q," ");}
        ln_put(val,24,&q,mix>0?ws_text(v,WP_BASE_MIX,cap):"Off");
        unsigned cols[GRAD_SEGS];
        ramp2(cols,hsl(40,10,40),hsl(40,45,62));
        g_row(d,y,x,w,ROW_LW,"Mix in",val,cols,mix*100,m2||a2,!mix&&!hot,0,0);
        row_hit(y,x,w,ROW_LW,4,WP_BASE_MIX,-1);
    }
}
/* B: Colour, one colour (R5-39, owner: "make the swatches the primary visual") - the twelve the width of the panel,
   before over after, a dot on each the recipe changes; that colour's H, S, L a line each under them */
static const char *const sector_tags[12]={"Yel","Ora","R-O","Red","Mag","Pur","Blu","B-C","Cyn","Teal","Grn","Y-G"};
static void v_colour_one(struct display_list *d,const struct ws_ctl *c,int sel,int sector,const struct recipe *v)
{
    static char val[16];
    int x0=PANEL_X+12,w=PANEL_W-24,sw=w/12,top=74,hot=g_part==WS_PART_COLOUR;
    for(int k=0;k<12;k++){
        int sx=x0+k*sw+2,ww=sw-4;
        shelf_box(d,sx,top,ww,34,4,sector_before(k));   /* before */
        shelf_box(d,sx,top+36,ww,118,4,sector_rgb(v,k,0,0,0));                 /* after */
        if(ws_get(v,WP_HUE+k)||ws_get(v,WP_SAT+k)||ws_get(v,WP_LIGHT+k))st_dot(d,sx+ww/2,top+142,3,T_CREAM);
        if(k==sector)shelf_box_rgba(d,sx-3,top-3,ww+6,160,6,(hot?T_GOLD:T_CREAM)<<8|255u,hot?10:5);
        display_type(d,sx+ww/2,top+174,10,sw,1,rgba(k==sector?(hot?T_GOLD:T_CREAM):T_MUTED),sector_tags[k]);
        hit_add(sx-2,top-4,sw,184,HIT_SECTOR,k,-1,-1,0,0,0);
    }
    int h=sector_hue[sector],lw=ROW_LW;
    for(int i=0;i<3;i++)lw=lw_fit(c[i].label,lw);
    for(int i=0;i<3;i++){
        unsigned cols[GRAD_SEGS];int p=c[i].front,cy=284+i*42;
        if(i==0)ramp3(cols,hsl(h-45,75,52),hsl(h,75,52),hsl(h+45,75,52),500);
        else if(i==1)ramp2(cols,hsl(h,0,50),hsl(h,95,50));
        else ramp3(cols,hsl(h,70,12),hsl(h,70,50),hsl(h,70,88),500);
        g_row(d,cy,P_X0,P_W,lw,c[i].label,ws_text(v,p,val),cols,g_pos(ws_get(v,p),ws_lo(p),ws_hi(p)),
              i==sel&&g_part==WS_PART_CTL,0,0,1);
        row_hit(cy,P_X0,P_W,lw,i,p,-1);
    }
    g_rear="colour";g_front="value";
}
static const char *const hsl_tags[3]={"H","S","L"};
static const signed char hsl_idx[3]={0,1,2};
/* C: Colour, all colours - the column H S L; one upright slider per colour */
static void v_colour_all(struct display_list *d,int sel,int sector,const struct recipe *v)
{
    static const signed char base[3]={WP_HUE,WP_SAT,WP_LIGHT};
    static char val[16];
    int x=C_X0-4,w=C_W+8,cw=w/12,top=112,bot=392,tab=sel<3?sel:0,hot=g_part==WS_PART_COLOUR;
    g_column(d,72,bot+16,hsl_tags,hsl_idx,tab);
    int p0=base[tab],lo=ws_lo(p0),hi=ws_hi(p0);
    for(int k=0;k<12;k++){
        int cx=x+k*cw+cw/2,on=k==sector,val0=ws_get(v,p0+k),h=sector_hue[k];
        unsigned cols[GRAD_SEGS];
        if(on){shelf_box(d,cx-cw/2+1,74,cw-2,bot-74+16,ST_R,T_RAISED);
               shelf_box_rgba(d,cx-cw/2+1,74,cw-2,bot-74+16,ST_R,(hot?T_GOLD:T_LINE)<<8|255u,hot?8:4);}
        if(val0||on)display_type(d,cx,98,13,cw,1,rgba(on?T_GOLD:T_CREAM),ws_text(v,p0+k,val));
        else st_dot(d,cx,93,2,T_DIM);
        if(tab==0)ramp3(cols,hsl(h-45,75,52),hsl(h,75,52),hsl(h+45,75,52),500);
        else if(tab==1)ramp2(cols,hsl(h,0,50),hsl(h,95,50));
        else ramp3(cols,hsl(h,70,12),hsl(h,70,50),hsl(h,70,88),500);
        st_band(d,cx-7,top,14,bot-top,cols,1);
        shelf_box_rgba(d,cx-11,(top+bot)/2,22,2,0,T_CREAM<<8|0x80u,0);
        int ty=bot-10-(bot-top-20)*g_pos(val0,lo,hi)/1000,r=on?11:9;
        st_dot(d,cx,ty,r+1,T_INK);st_dot(d,cx,ty,r-1,T_CREAM);
        hit_add(cx-cw/2,top-36,cw,bot-top+56,HIT_BAR,tab,p0+k,k,top,bot-top,-10);   /* r < 0: upright */
    }
    g_rear="colour";g_front="value";
}
/* D: Colour, wheel - the column H S L; before on the inner ring, after outside reaching out with saturation; the
   colour's H S L in the footer */
static void v_colour_wheel(struct display_list *d,int sel,int sector,const struct recipe *v)
{
    static char u[16];
    int cx=C_X0+C_W/2,cy=236,r=134,q=0;
    g_column(d,72,404,hsl_tags,hsl_idx,sel<3?sel:0);
    for(int k=0;k<12;k++){
        int a=-90+(3-k)*30,a0=a-14,a1=a+14,reach=r*(860+28*v->look.sat[k])/1000;
        if(reach<r*62/100)reach=r*62/100;
        st_seg(d,cx,cy,r*42/100,r*56/100,a0,a1,rgba(sector_before(k)));
        if(k==sector)st_seg(d,cx,cy,r*60/100-2,reach+2,a0-1,a1+1,rgba(g_part==WS_PART_COLOUR?T_GOLD:T_CREAM));
        st_seg(d,cx,cy,r*60/100,reach,a0,a1,rgba(sector_rgb(v,k,0,0,0)));
        hit_add(cx+r*72/100*mcos(a)/1000-16,cy+r*72/100*isin(a)/1000-16,32,32,HIT_SECTOR,k,-1,-1,0,0,0);
    }
    display_type(d,cx,cy+2,16,r*80/100,1,rgba(T_CREAM),ws_sectors[sector]);
    {   static const signed char base[3]={WP_HUE,WP_SAT,WP_LIGHT};static const char *const n[3]={"H","S","L"};
        g_foot_buf[0]=0;ln_put(g_foot_buf,48,&q,ws_sectors[sector]);
        for(int j=0;j<3;j++){ln_put(g_foot_buf,48,&q,"  ");ln_put(g_foot_buf,48,&q,n[j]);ln_put(g_foot_buf,48,&q,ws_text(v,base[j]+sector,u));}
        g_foot=g_foot_buf;
        display_type(d,cx,cy+24,15,r*80/100,1,rgba(T_GOLD),ws_text(v,base[sel<3?sel:0]+sector,u));
    }
    g_rear="colour";g_front="value";
}
/* E/F: Split tone - the column H M S (owner: Highlights at the top); the band's colour and strength, the balance */
static const char *const band_tags[3]={"H","M","S"};
static const signed char band_idx[3]={2,1,0};
static const char *const band_names[3]={"Shadows","Midtones","Highlights"};
static void g_band_rows(struct display_list *d,int y,const struct ws_ctl *c,int sel,const struct recipe *v)
{
    static char val[16];
    unsigned cols[GRAD_SEGS];
    const struct ws_ctl *p=&c[g_band];
    int col=ws_get(v,p->front)%12,st=ws_get(v,p->rear),h=sector_hue[col],on=sel==g_band&&g_part==WS_PART_CTL;
    /* owner 2026-12-14: the Colour track changed length with its colour's name (Magenta, Pink) and was small - the
       name on the band's line, a chip of the colour in the value's place, both lines' values one width */
    label(d,C_X0,y,FS_HEAD,C_W/2,T_MUTED,band_names[g_band]);   /* y+30, y+76: the two lines */
    label_right(d,C_X0+C_W,y,FS_HEAD,C_W/2,st?T_CREAM:T_MUTED,ws_sectors[col]);
    for(int j=0;j<GRAD_SEGS;j++)cols[j]=hsl(sector_hue[j*12/GRAD_SEGS],80,52);
    g_vw=48;
    g_row(d,y+30,C_X0,C_W,104,"Colour","",cols,col*1000/11,on,0,0,0);
    st_dot(d,C_X0+C_W-12,y+30,10,on?T_GOLD:T_LINE);st_dot(d,C_X0+C_W-12,y+30,8,hsl(h,st?70:25,52));
    row_hit(y+30,C_X0,C_W,104,g_band,p->front,-1);
    ramp2(cols,hsl(h,0,50),hsl(h,85,50));
    g_row(d,y+76,C_X0,C_W,104,"Strength",st?ws_text(v,p->rear,val):"Off",cols,g_pos(st,ws_lo(p->rear),ws_hi(p->rear)),on,!st,0,0);
    row_hit(y+76,C_X0,C_W,104,g_band,p->rear,-1);
    g_vw=0;
}
static void split_foot(const struct ws_ctl *c,const struct recipe *v)
{
    static char u[16];
    const struct ws_ctl *p=&c[g_band];
    int q=0,st=ws_get(v,p->rear);
    g_foot_buf[0]=0;ln_put(g_foot_buf,48,&q,band_names[g_band]);ln_put(g_foot_buf,48,&q,": ");
    if(st){ln_put(g_foot_buf,48,&q,ws_sectors[ws_get(v,p->front)%12]);ln_put(g_foot_buf,48,&q," ");
        ln_put(g_foot_buf,48,&q,ws_text(v,p->rear,u));}
    else ln_put(g_foot_buf,48,&q,"off");
    g_foot=g_foot_buf;g_rear="colour";g_front="strength";
}
static void v_split(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
    if(n<3)return;
    g_column(d,72,250,band_tags,band_idx,2-g_band);
    g_band_rows(d,100,c,sel,v);
    for(int x=P_X0;x<P_X0+P_W;x+=10)shelf_box(d,x,266,5,1,0,T_LINE);
    if(n>3)g_ctl(d,298,&c[3],3,v,sel==3,0);
    if(sel!=3||g_part!=WS_PART_CTL)split_foot(c,v);
}
static void v_split_wheel(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
    static const char *const tag[3]={"S","M","H"};
    int cx=C_X0+C_W/2,cy=206,r=124;
    if(n<3)return;
    g_column(d,72,340,band_tags,band_idx,2-g_band);
    for(int k=0;k<36;k++)st_seg(d,cx,cy,r*9/10,r,k*10-95,k*10-85,rgba(hsl(k*10,75,52)));
    st_circle(d,cx,cy,r*88/100,T_INK<<8|0x8cu,0);
    st_circle(d,cx,cy,r*88*3/1000,T_LINE<<8|255u,4);st_circle(d,cx,cy,r*88*6/1000,T_LINE<<8|255u,4);
    for(int pass=0;pass<2;pass++)for(int o=0;o<3;o++){
        int b=(g_band+1+o)%3,col=v->v[EV_TINTS+2*b]%12,st=v->v[EV_TINTS+2*b+1],h=sector_hue[col],on=b==g_band;
        int rr=r*88/100*st/10,px=cx+rr*mcos(h-90)/1000,py=cy+rr*isin(h-90)/1000;
        if(!pass){st_line(d,cx,cy,px,py,6,T_MUTED);continue;}
        st_dot(d,px,py,(on?15:13)+(on?2:1),on?T_GOLD:T_CREAM);
        st_dot(d,px,py,(on?15:13)-1,hsl(h,st?70:0,50));
        display_type(d,px,py+6,16,30,1,rgba(T_CREAM),tag[b]);
        hit_add(px-16,py-16,32,32,HIT_CTL,b,-1,-1,0,0,0);
    }
    if(n>3)g_ctl(d,372,&c[3],3,v,sel==3,0);
    if(sel!=3||g_part!=WS_PART_CTL)split_foot(c,v);
}
/* G: White balance, sliders - the mode as signs (owner: "we should have icons"), Kelvin, the fine tune */
static void wb_sign(struct display_list *d,int m,int cx,int cy,unsigned c)
{
    switch(m){
    case RXW_CAMERA:shelf_box_rgba(d,cx-11,cy-7,22,15,3,c<<8|255u,8);st_circle(d,cx,cy+1,4,c<<8|255u,8);break;
    case RXW_AUTO:display_type(d,cx,cy+5,13,40,1,rgba(c),"AWB");break;
    case RXW_DAYLIGHT:
        st_dot(d,cx,cy,5,c);
        for(int i=0;i<8;i++){int a=i*45;st_line(d,cx+8*mcos(a)/1000,cy+8*isin(a)/1000,cx+12*mcos(a)/1000,cy+12*isin(a)/1000,8,c);}
        break;
    case RXW_SHADE:{int p[]={cx-12,cy+3,cx,cy-9,cx+12,cy+3};sign(d,p,3,c);
        for(int i=0;i<4;i++)shelf_box(d,cx-12+i*7,cy+8,4,2,0,c);
        break;}
    case RXW_CLOUDY:st_dot(d,cx-5,cy+2,6,c);st_dot(d,cx+3,cy-2,8,c);shelf_box(d,cx-11,cy+1,22,8,3,c);break;
    default:display_type(d,cx,cy+6,17,30,1,rgba(c),"K");
    }
}
static void g_wb_modes(struct display_list *d,int y,int mode,int on)
{
    int cw=P_W/RXW_COUNT;
    for(int m=0;m<RXW_COUNT;m++){
        int x=P_X0+m*cw,s=m==mode;
        shelf_box(d,x+2,y,cw-4,42,6,s?T_RAISED:T_SURFACE);
        if(s)shelf_box_rgba(d,x+2,y,cw-4,42,6,(on?T_GOLD:T_CREAM)<<8|255u,on?8:5);
        wb_sign(d,m,x+cw/2,y+21,s?(on?T_GOLD:T_CREAM):T_MUTED);
    }
    hit_add(P_X0,y-4,cw*RXW_COUNT,50,HIT_BAR,0,WP_WBMODE,-1,P_X0,cw*RXW_COUNT,0);
    label(d,P_X0,y+66,16,P_W,on?T_GOLD:T_CREAM,rx_wb_names[mode>=0&&mode<RXW_COUNT?mode:0]);
}
#define WB_LW lw_fit("Magenta-Green",ROW_LW)
static void wb_fine(struct display_list *d,int y,int k,int sel,const struct recipe *v)
{
    static char val[16];
    unsigned cols[GRAD_SEGS];
    int on=sel==k&&!g_half&&g_part==WS_PART_CTL,on2=sel==k&&g_half&&g_part==WS_PART_CTL;
    label(d,P_X0,y,FS_HEAD,P_W,T_MUTED,"Fine tune");
    ramp3(cols,0x5a8cf0u,0xd8d8d8u,0xe8a040u,500);
    g_row(d,y+28,P_X0,P_W,WB_LW,"Blue-Amber",ws_text(v,WP_AB,val),cols,g_pos(ws_get(v,WP_AB),ws_lo(WP_AB),ws_hi(WP_AB)),on,0,0,1);
    row_hit(y+28,P_X0,P_W,WB_LW,k,WP_AB,-1);
    ramp3(cols,0xd050c0u,0xd8d8d8u,0x4cc070u,500);
    g_row(d,y+68,P_X0,P_W,WB_LW,"Magenta-Green",ws_text(v,WP_GM,val),cols,g_pos(ws_get(v,WP_GM),ws_lo(WP_GM),ws_hi(WP_GM)),on2,0,0,1);
    row_hit(y+68,P_X0,P_W,WB_LW,k,WP_GM,-1);
}
static void v_wb(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
    g_wb_modes(d,72,ws_get(v,WP_WBMODE),sel==0&&g_part==WS_PART_CTL);
    for(int i=0;i<n;i++)if(c[i].front==WP_KELVIN)g_ctl(d,178,&c[i],i,v,sel==i,0);
    wb_fine(d,226,n-1,sel,v);
}
/* H: White balance, grid - Kelvin above (Up to it), the fine tune as one dot: the front dial A-B, the rear G-M */
static void v_wb_grid(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
    static char u[16];
    int g=248,gx=PANEL_X+PANEL_W/2-g/2,gy=126,q=0;
    for(int i=0;i<n;i++)if(c[i].front==WP_KELVIN)g_ctl(d,88,&c[i],i,v,sel==i,0);
    for(int j=0;j<8;j++)for(int i=0;i<8;i++){   /* blue to amber across, magenta (foot) to green (top) over it */
        unsigned row=i<4?mixc(0x5a8cf0u,0xcfcfcfu,i*1000/4+125):mixc(0xcfcfcfu,0xe8a040u,(i-4)*1000/4+125);
        int t2=j*1000/7;unsigned tint=t2<500?0x3cc070u:0xd050c0u;int amt=(t2<500?500-t2:t2-500)*55/50;
        shelf_box(d,gx+g*i/8,gy+g*j/8,g*(i+1)/8-g*i/8,g*(j+1)/8-g*j/8,0,mixc(row,tint,amt>550?550:amt));
    }
    for(int k=1;k<8;k++){shelf_box_rgba(d,gx+g*k/8,gy,1,g,0,T_INK<<8|0x40u,0);shelf_box_rgba(d,gx,gy+g*k/8,g,1,0,T_INK<<8|0x40u,0);}
    if(sel==n-1&&g_part==WS_PART_CTL)shelf_box_rgba(d,gx-3,gy-3,g+6,g+6,4,T_GOLD<<8|255u,8);
    int ab=ws_get(v,WP_AB),gm=ws_get(v,WP_GM),px=gx+g/2+ab*g/16,py=gy+g/2-gm*g/16;
    st_dot(d,px,py,14,T_GOLD);st_dot(d,px,py,11,T_CREAM);
    hit_add(gx,gy,g,g,HIT_GRID,n-1,WP_AB,-1,gx,g,0);  /* R5-15: a touch sets the shift */
    if(st_nhits)st_hits[st_nhits-1].a.y=gy;
    display_type(d,gx+g/2,gy-6,16,20,1,rgba(T_CREAM),"G");display_type(d,gx+g/2,gy+g+20,16,20,1,rgba(T_CREAM),"M");G_EXTENT(gx+g,gy+g+24);
    display_type(d,gx-16,gy+g/2+6,16,20,1,rgba(T_CREAM),"B");display_type(d,gx+g+16,gy+g/2+6,16,20,1,rgba(T_CREAM),"A");
    if(sel==n-1){
        g_foot_buf[0]=0;ln_put(g_foot_buf,48,&q,"A-B ");ln_put(g_foot_buf,48,&q,ws_text(v,WP_AB,u));
        ln_put(g_foot_buf,48,&q,"  G-M ");ln_put(g_foot_buf,48,&q,ws_text(v,WP_GM,u));g_foot=g_foot_buf;
        g_front="A-B";g_rear="G-M";
    }
}
/* I: Tone curve, curve - every point named on the curve with its value, the one chosen gold (the rear dial picks it,
   owner R5-39); Contrast below */
static void v_tone(struct display_list *d,const struct studio_style *s,const struct ws_ctl *c,int n,int sel,
                   const struct recipe *v)
{
    static const signed char tp[5]={WP_BLACKS,WP_SHADOWS,WP_MIDTONES,WP_HIGHLIGHTS,WP_WHITES};
    static const char *const tn[5]={"Black ","Shadows ","Mid ","High ","White "};
    static const signed char anc[5]={0,0,0,1,1},dx[5]={10,14,14,-14,-14},dy[5]={-8,26,26,-14,30};
    static char t[32],val[16];
    static int pill[5][3];
    static unsigned char ops[ST_CURVE_N+1];static short xy[2*(ST_CURVE_N+1)];
    int tv[6]={v->v[EV_BLACKS],v->look.shadows,v->look.midtones,v->look.highlights,v->v[EV_WHITES],v->look.contrast};
    int ix=PANEL_X+20,iy=80,iw=PANEL_W-40,ih=250,H=(int)d->height,f=sel>=0?c[sel].front:-1;
    shelf_box_rgba(d,ix-6,iy-6,iw+12,ih+12,6,T_INK<<8|0x55u,0);
    for(int k=1;k<4;k++){shelf_box_rgba(d,ix+iw*k/4,iy,1,ih,0,T_LINE<<8|0xa0u,0);shelf_box_rgba(d,ix,iy+ih*k/4,iw,1,0,T_LINE<<8|0xa0u,0);}
    for(int k=0;k<16;k++){int a=k*1000/16,b=a+1000/32;
        st_line(d,ix+iw*a/1000,iy+ih-ih*a/1000,ix+iw*b/1000,iy+ih-ih*b/1000,4,T_DIM);}
    for(int i=0;i<=ST_CURVE_N;i++){
        ops[i]=i?4:2;xy[2*i]=(short)(4*ix+4*iw*i/ST_CURVE_N);
        xy[2*i+1]=(short)(4*(H-iy-ih)+4*ih*curve_at(tv,i*1000/ST_CURVE_N)/1000);
    }
    display_path(d,ops,xy,ST_CURVE_N+1,ST_CURVE_N+1,rgba(f==WP_CONTRAST?T_GOLD:T_CREAM),12);
    if(s->ws_point>=0){
        static struct rx_curve pc;ws_points(s->ws,&pc);
        points_box(d,ix-6,iy-6,iw+12,ih+12,&pc,s->ws_point);
    }else for(int k=0;k<5;k++){
        int px=ix+iw*k/4,py=iy+ih-ih*curve_at(tv,250*k)/1000,on=f==tp[k],q=0;
        int idx=-1;for(int i=0;i<n;i++)if(c[i].front==tp[k])idx=i;
        st_dot(d,px,py,(on?7:4)+1,T_INK);st_dot(d,px,py,on?7:4,on?T_GOLD:T_CREAM);
        t[0]=0;ln_put(t,32,&q,tn[k]);ln_put(t,32,&q,ws_text(v,tp[k],val));
        int w=display_advance(13,t)+16,bx=anc[k]?px+dx[k]-w:px+dx[k],by=py+dy[k]-21;
        if(bx<ix)bx=ix;
        if(bx+w>ix+iw)bx=ix+iw-w;
        for(int tries=0;tries<2;tries++){   /* clear of the labels before it and inside the box */
            int hit=by<iy||by+24>iy+ih;
            for(int j=0;j<k;j++)hit|=bx<pill[j][0]+pill[j][2]&&pill[j][0]<bx+w&&by<pill[j][1]+26&&pill[j][1]<by+26;
            if(!hit)break;
            by=tries?py-12:py+(dy[k]>0?-dy[k]-5:14);
        }
        if(by<iy)by=iy;
        if(by+24>iy+ih)by=iy+ih-24;
        pill[k][0]=bx;pill[k][1]=by;pill[k][2]=w;
        shelf_box_rgba(d,bx,by,w,24,12,T_INK<<8|0xccu,0);
        if(on)shelf_box_rgba(d,bx,by,w,24,12,T_GOLD<<8|255u,6);
        display_type(d,bx+w/2,by+17,13,w,1,rgba(on?T_GOLD:T_MUTED),t);
        if(idx>=0)hit_add(bx,by,w,24,HIT_CTL,idx,-1,-1,0,0,0);
    }
    for(int i=0;i<n;i++)if(c[i].front==WP_CONTRAST)g_ctl(d,iy+ih+36,&c[i],i,v,sel==i,0);
    g_rear="point";g_front="value";
}
/* J: Tone curve, sliders - each band's own range of grey, a line each */
static void v_tone_sliders(struct display_list *d,const struct studio_style *s,const struct ws_ctl *c,int n,int sel,
                           const struct recipe *v)
{
    (void)s;
    g_lw=ROW_LW;for(int i=0;i<n;i++)g_lw=lw_fit(c[i].label,g_lw);
    for(int i=0;i<n;i++)g_ctl(d,96+i*46,&c[i],i,v,sel==i,0);
}
/* K: Channel mix - red, green, blue, each its hue and strength named */
static void v_mix(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
    for(int i=0;i<n&&i<3;i++)g_ctl_pair(d,92+i*108,&c[i],i,v,i==sel);
}
/* M: Detail with the stills-only effects off, the card's default (owner 2026-12-14: the page for grain, with the
 * mock-up's tiles; Sharpness kept - the profile's own setting): Sharpness, then Grain - its strength and its type a line each,
 * then the type before, the type set and the type after as tiles (as Base's strips: the front dial steps along).
 * A tile's grain is a sketch of the type's character - fine or coarse, even or clumped - drawn as dots, its contrast
 * the strength's; not the type's own tile */
static void grain_swatch(struct display_list *d,int x,int y,int w,int h,int type,int strength,int on,int hot)
{
    /* per type: dot radius (1..4), dots, clumping (0 even .. 2 clumped) - finest to coarsest as rx_grain_files says */
    static const unsigned char rad[RX_GRAIN_TYPES]={2,1,1,1,2,2,2,3,3,3,2};
    static const unsigned char cnt[RX_GRAIN_TYPES]={44,52,50,56,44,40,44,34,34,30,40};
    static const unsigned char clump[RX_GRAIN_TYPES]={0,0,1,0,1,2,0,1,2,2,1};
    int t=type<0||type>=RX_GRAIN_TYPES?0:type,a=0x90+strength*0x12;   /* always seen: the type's character */
    if(a>0xf0)a=0xf0;
    shelf_box(d,x,y,w,h,6,0x7a7a7au);
    unsigned seed=0x9e3779b9u*(unsigned)(t+1);
    int cx=x+w/2,cy=y+h/2;
    for(int k=0;k<cnt[t];k++){
        seed=seed*1103515245u+12345u;int px=x+5+(int)((seed>>8)%(unsigned)(w-10));
        seed=seed*1103515245u+12345u;int py=y+5+(int)((seed>>8)%(unsigned)(h-10));
        if(clump[t]){px=(px*(3-clump[t])+((k&1)?x+w/3:cx+w/6)*clump[t])/3;py=(py*(3-clump[t])+((k&2)?y+h/3:cy+h/6)*clump[t])/3;}
        unsigned c=(seed>>20)&1?0x1a1a1au:0xf0f0f0u;
        shelf_box_rgba(d,px-rad[t],py-rad[t],2*rad[t],2*rad[t],rad[t],c<<8|(unsigned)a,0);
    }
    shelf_box_rgba(d,x,y,w,h,6,(on&&hot?T_GOLD:on?T_CREAM:T_LINE)<<8|255u,on&&hot?10:on?5:3);
}
static void v_detail(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v);
static void v_detail_grain(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
    static char u1[16];
    unsigned cols[GRAD_SEGS];
    int gi=-1;
    for(int i=0;i<n;i++)if(c[i].front==WP_GRAIN)gi=i;
    if(gi<0){v_detail(d,c,n,sel,v);return;}
    int st=ws_get(v,WP_GRAIN),ty=ws_get(v,WP_GRAIN_TYPE),on=sel==gi&&g_part==WS_PART_CTL,s1=on&&!g_half,s2=on&&g_half;
    if(ty<0||ty>=RX_GRAIN_TYPES)ty=0;
    g_lw=ROW_LW;
    for(int i=0;i<n;i++)if(i!=gi&&c[i].rear<0)g_lw=lw_fit(c[i].label,g_lw);
    int y=96;
    for(int i=0;i<n;i++)if(i!=gi&&c[i].rear<0){g_ctl(d,y,&c[i],i,v,sel==i,0);y+=46;}   /* Sharpness */
    label(d,P_X0,y-4,FS_HEAD,P_W,on?T_GOLD:T_MUTED,c[gi].label);   /* Grain: its two lines, then the tiles */
    ramp_grey(cols);
    g_row(d,y+24,P_X0,P_W,g_lw,"Strength",st?ws_text(v,WP_GRAIN,u1):"Off",cols,g_pos(st,ws_lo(WP_GRAIN),ws_hi(WP_GRAIN)),s1,0,1,0);
    row_hit(y+24,P_X0,P_W,g_lw,gi,WP_GRAIN,-1);
    /* owner 2026-12-14: no Type line - the tiles are the type (the D-pad Down onto them, the front dial along; a
       tile beside the middle tapped, one step), faded while the grain is off */
    int tw=(P_W-24)/3,th=78;
    y+=56;
    for(int k=-1;k<=1;k++){
        int t=(ty+k+RX_GRAIN_TYPES)%RX_GRAIN_TYPES,x=P_X0+(k+1)*(tw+12);
        grain_swatch(d,x,y,tw,th,t,st,!k,s2);
        if(!st)shelf_box_rgba(d,x,y,tw,th,6,T_INK<<8|0xb0u,0);   /* off: faded */
        display_type(d,x+tw/2,y+th+20,FS_HEAD,tw,1,rgba(!k?(s2?T_GOLD:st?T_CREAM:T_MUTED):T_DIM),rx_grain_names[t]);
        hit_add(x,y,tw,th+26,HIT_CTL,gi,WP_GRAIN_TYPE,100+k,0,0,0);
    }
    G_EXTENT(PANEL_X+20,y+th+28);
    g_rear="move";g_front="value";
    if(!on){static char f[40];int q=0;f[0]=0;ln_put(f,40,&q,"Sharpness ");ln_put(f,40,&q,ws_text(v,WP_SHARP,u1));g_foot=f;}
    else if(s2){static char f[40];int q=0;f[0]=0;ln_put(f,40,&q,"Grain ");ln_put(f,40,&q,rx_grain_names[ty]);g_foot=f;}
    else{static char f[40];int q=0;f[0]=0;ln_put(f,40,&q,"Grain ");ln_put(f,40,&q,st?ws_text(v,WP_GRAIN,u1):"Off");g_foot=f;}
}
/* L: Detail - a line each, a pair its name and its two parts; a window about the one adjusted */
static void v_detail(struct display_list *d,const struct ws_ctl *c,int n,int sel,const struct recipe *v)
{
#define DH(i) (ws_ctl_hidden(c,i,v)?0:c[i].rear>=0?104:46)
    int room=430-72,first=sel,last=sel,used=DH(sel);
    if(sel>0&&used+DH(sel-1)<=room){first=sel-1;used+=DH(first);}
    while(last<n-1&&used+DH(last+1)<=room){last++;used+=DH(last);}
    while(first>0&&used+DH(first-1)<=room){first--;used+=DH(first);}
    int y=72;
    g_lw=ROW_LW;for(int i=first;i<=last;i++)if(DH(i)&&c[i].rear<0)g_lw=lw_fit(c[i].label,g_lw);
    for(int i=first;i<=last;i++){
        if(!DH(i))continue;
        if(c[i].rear>=0)g_ctl_pair(d,y+22,&c[i],i,v,i==sel);else g_ctl(d,y+24,&c[i],i,v,i==sel,0);
        y+=DH(i);
    }
#undef DH
    if(first>0)st_tri(d,PANEL_X+PANEL_W-10,70,5,0,T_MUTED);
    if(last<n-1)st_tri(d,PANEL_X+PANEL_W-10,y+4,5,2,T_MUTED);
}
/* See-through (owner, 2026-12-07, after the OM-3's Color Creator): while a tool is adjusted the picture is the camera's
 * own. R5-13 (idea 11, owner 2026-12-11): the rail of tools down the left, one panel on the right titled with the tool
 * and the control in use; INFO cycles the tool's views (the switch under the title). The drawing's surface starts
 * clear */
/* R5-16 (owner, 2026-12-11, mock-ups A and C): the library over Live View - the tabs top left, the looks as a strip of
 * frames along the foot (drawn marks: the hue strip and the curve; the camera draws no pictures), the highlighted one
 * previewed in Live View; INFO its recipe card; Stock a compact list */
#define LIB_FW 120
#define LIB_FH 80
#define LIB_FY 318
static void lib_tone(const struct recipe *r,int t[6])
{
    t[0]=r->v[EV_BLACKS];t[1]=r->look.shadows;t[2]=r->look.midtones;t[3]=r->look.highlights;t[4]=r->v[EV_WHITES];
    t[5]=r->look.contrast;
}
static void mono_tone(const struct mono_look *m,int t[6])
{
    t[0]=0;t[1]=m->v[MC_SHADOW];t[2]=m->v[MC_MID];t[3]=m->v[MC_HIGH];t[4]=0;t[5]=m->v[MC_CONTRAST];
}
static void mini_curve(struct display_list *d,int x,int y,int w,int h,const int t[6],unsigned colour)
{
    int p[24];
    for(int i=0;i<12;i++){p[2*i]=x+w*i/11;p[2*i+1]=y+h-h*curve_at(t,i*1000/11)/1000;}
    st_polyline(d,p,12,8,colour);
}
static void mono_ramp(struct display_list *d,int x,int y,int w,int h,const struct mono_look *m)
{
    static const short tint[5][2]={{0,0},{32,30},{215,22},{280,18},{120,16}};
    int t[6],k=m->v[MC_TONING]>=0&&m->v[MC_TONING]<=4?m->v[MC_TONING]:0;
    mono_tone(m,t);
    for(int i=0;i<8;i++)shelf_box(d,x+i*w/8,y,w/8-2,h,2,hsl(tint[k][0],tint[k][1],6+curve_y(t,i*20/7)*88/1000));
}
/* Where it came from: a card's outline (loaded), a camera (made here); a gold dot once changed in camera */
static void lib_mark(struct display_list *d,int x,int y,int src,unsigned colour)
{
    if(src&LS_CARD){shelf_box_rgba(d,x,y,12,15,2,colour<<8|0xe0u,6);shelf_box(d,x+8,y,4,4,1,colour);}
    else if(src&LS_CAMERA){shelf_box_rgba(d,x-1,y+3,15,11,2,colour<<8|0xe0u,6);st_dot(d,x+6,y+8,2,colour);
        shelf_box(d,x+3,y+1,5,3,1,colour);}
    else if(src&LS_BUILTIN){st_dot(d,x+6,y+8,7,colour);st_dot(d,x+6,y+8,4,T_SURFACE);}   /* Studio's own: a ring */
    if(src&LS_EDITED)st_dot(d,x+17,y+2,3,T_GOLD);
}
static const char *lib_src_words(int src)
{
    return src&LS_EDITED?(src&LS_BUILTIN?"Built in, edited":"From card, edited"):src&LS_CAMERA?"Made in camera":src&LS_CARD?"From card":
           src&LS_BUILTIN?"Built into Studio":"";
}
static const char *lib_name(const struct studio_style *s,int it)
{
    if(it>=0)return it<s->colour_count?s->colour_names[it]:s->mono_names[it-s->colour_count];
    return it==LR_NEW||it==LR_NEW_MONO?"New look":it==LR_SETTINGS?"Settings":"";
}
/* Round 31 (R4-9 parity): a mono look's colour filter as a small dot of its colour (none: nothing) */
static void filter_dot(struct display_list *d,int x,int y,int f,int r)
{
    static const unsigned rgb[9]={0,0xf2d23cu,0xf29a2eu,0xe0432eu,0x3fae4cu,0x9ccf3au,0xd84fb0u,0x3f6fe0u,0x2fbfd0u};
    if(f<=0||f>8)return;
    st_dot(d,x,y,r+1,T_INK);st_dot(d,x,y,r,rgb[f]);
}
static void lib_frame(struct display_list *d,const struct studio_style *s,int it,int x,int y,int on)
{
    st_glass(d,x,y,LIB_FW,LIB_FH,ST_R,0xc0u,on?T_GOLD:T_LINE,on?10:3);
    if(it==LR_NEW||it==LR_NEW_MONO){
        shelf_box(d,x+LIB_FW/2-14,y+LIB_FH/2-1,28,3,1,on?T_CREAM:T_MUTED);
        shelf_box(d,x+LIB_FW/2-1,y+LIB_FH/2-14,3,28,1,on?T_CREAM:T_MUTED);
        return;
    }
    if(it==LR_SETTINGS){
        st_dot(d,x+LIB_FW/2,y+LIB_FH/2,14,on?T_CREAM:T_MUTED);st_dot(d,x+LIB_FW/2,y+LIB_FH/2,8,T_SURFACE);
        return;
    }
    if(it<0)return;
    int t[6];
    if(it>=s->colour_count){
        const struct mono_look *m=s->lib_mono?s->lib_mono(it-s->colour_count):0;
        if(!m)return;
        mono_ramp(d,x+8,y+8,LIB_FW-16,22,m);mono_tone(m,t);
        filter_dot(d,x+LIB_FW/2+4,y+LIB_FH-16,m->v[MC_FILTER],5);   /* round 31: its filter */
    }else{
        static struct recipe r;
        if(!s->lib_recipe || s->lib_recipe(it,&r))return;
        swatches(d,x+8,y+8,LIB_FW-16,22,&r,0);lib_tone(&r,t);
    }
    mini_curve(d,x+10,y+38,50,32,t,T_CREAM);
    lib_mark(d,x+LIB_FW-28,y+LIB_FH-24,s->lib_src?s->lib_src(it):0,T_CREAM);
}
/* The recipe card (INFO): name, where it came from, the hue strip, the curve and its lines */
static void lib_card(struct display_list *d,const struct studio_style *s,int it)
{
    const int X=352,W=356,Y=14,H=252;
    st_glass(d,X,Y,W,H,ST_R,PANEL_GLASS+0x30u,T_LINE,3);
    int src=s->lib_src?s->lib_src(it):0;
    label(d,X+16,Y+34,21,W-60,T_CREAM,lib_name(s,it));
    lib_mark(d,X+W-36,Y+16,src,T_CREAM);
    label(d,X+16,Y+58,14,W-32,src&LS_EDITED?T_GOLD:T_MUTED,lib_src_words(src));
    if(it==s->applied_item)label_right(d,X+W-16,Y+58,14,140,T_GOLD,"In use");
    char line[4][32];int nl=0,t[6],n;
    for(int i=0;i<4;i++)line[i][0]=0;
    if(it>=s->colour_count){
        const struct mono_look *m=s->lib_mono?s->lib_mono(it-s->colour_count):0;char num[8];
        if(!m)return;
        mono_ramp(d,X+16,Y+72,W-32,28,m);mono_tone(m,t);
        n=0;if(m->v[MC_FILTER]){ln_put(line[nl],32,&n,mono_text(MC_FILTER,m->v[MC_FILTER],num));ln_put(line[nl],32,&n," filter");}
        else ln_put(line[nl],32,&n,"No filter");
        nl++;
        if(m->v[MC_TONING]>0&&m->v[MC_TONING]<=4){n=0;ln_put(line[nl],32,&n,mono_text(MC_TONING,m->v[MC_TONING],num));ln_put(line[nl],32,&n," toning");nl++;}
        if(m->v[MC_GRAIN]){n=0;ln_put(line[nl],32,&n,"Grain ");ln_put(line[nl],32,&n,mono_text(MC_GRAIN,m->v[MC_GRAIN],num));nl++;}
    }else{
        static struct recipe r;
        if(!s->lib_recipe || s->lib_recipe(it,&r))return;
        int hues=0,bands=0;
        swatches(d,X+16,Y+72,W-32,28,&r,0);lib_tone(&r,t);
        for(int i=0;i<12;i++)hues+=r.v[EV_HUE+i]||r.look.sat[i]||r.v[EV_LIGHT+i];
        for(int b=0;b<3;b++)bands+=r.v[EV_TINTS+2*b+1]!=0;
        if(hues){n=0;ln_num(line[nl],32,&n,hues,0);ln_put(line[nl],32,&n,hues>1?" colours changed":" colour changed");nl++;}
        if(bands){n=0;ln_put(line[nl],32,&n,"Split tone, ");ln_num(line[nl],32,&n,bands,0);ln_put(line[nl],32,&n,bands>1?" bands":" band");nl++;}
        if(r.look.wb_on&&(r.look.wb_ab||r.look.wb_gm)){n=0;ln_put(line[nl],32,&n,"WB A");ln_num(line[nl],32,&n,r.look.wb_ab,1);
            ln_put(line[nl],32,&n," G");ln_num(line[nl],32,&n,r.look.wb_gm,1);nl++;}
        if(r.x[RX_HALATION]&&nl<3){n=0;ln_put(line[nl],32,&n,"Halation ");ln_num(line[nl],32,&n,r.x[RX_HALATION],0);nl++;}
        if(r.x[RX_GRAIN]&&nl<3){n=0;ln_put(line[nl],32,&n,"Grain ");ln_num(line[nl],32,&n,r.x[RX_GRAIN],0);nl++;}
    }
    {n=0;ln_put(line[nl],32,&n,"Curve: ");ln_put(line[nl],32,&n,curve_word(t));nl++;}
    curve_box(d,X+16,Y+112,118,118,t,-1,0);
    for(int i=0;i<nl;i++)label(d,X+148,Y+136+26*i,15,W-164,T_CREAM,line[i]);
}
static void lib_tabs(struct display_list *d,int tab)
{
    static const char *const names[LIB_TABS]={"Colour","Mono","Stock"};
    int w=0;
    for(int t=0;t<LIB_TABS;t++)w+=display_advance(17,names[t])+(t?20:0);
    st_glass(d,14,14,w+32,40,ST_R,PANEL_GLASS,T_LINE,3);
    for(int t=0,x=30;t<LIB_TABS;t++){
        int tw=display_advance(17,names[t]);
        label(d,x,41,17,tw+4,t==tab?T_GOLD:T_MUTED,names[t]);
        if(t==tab)shelf_box(d,x,47,tw,3,1,T_GOLD);
        hit_add(x-8,14,tw+16,40,HIT_VIEW,t,-1,-1,0,0,0);
        x+=tw+20;
    }
}
static void lib_note(struct display_list *d,const char *w)
{
    if(!w)return;
    int ww=display_advance(15,w);
    st_glass(d,24,LIB_FY-50,ww+24,30,ST_R,0xc0u,T_LINE,3);
    label(d,36,LIB_FY-30,15,ww,T_GOLD,w);
}
/* Stock (round 30, owner: "match the strip"): the camera's picture modes, its ART filters, then its Picture Mode screen,
 * as frames along the same filmstrip - a ramp in the mode's colour, ART and its variant on a filter; the front dial
 * and Left/Right step along, the highlighted mode over Live View (stock_live) */
static unsigned rgb_scale(unsigned c,int pc)
{
    unsigned r=(c>>16&255u)*(unsigned)pc/100,g=(c>>8&255u)*(unsigned)pc/100,b=(c&255u)*(unsigned)pc/100;
    return (r>255u?255u:r)<<16|(g>255u?255u:g)<<8|(b>255u?255u:b);
}
static void stock_frame(struct display_list *d,const struct studio_style *s,int it,int x,int y,int on)
{
    st_glass(d,x,y,LIB_FW,LIB_FH,ST_R,0xc0u,on?T_GOLD:T_LINE,on?10:3);
    if(!LR_IS_MODE(it)){                      /* the Picture Mode screen: three sliders */
        for(int i=0;i<3;i++){
            int ly=y+22+i*18;
            shelf_box(d,x+24,ly,LIB_FW-48,3,1,on?T_CREAM:T_MUTED);
            st_dot(d,x+34+((i*37+20)%(LIB_FW-68)),ly+1,5,on?T_CREAM:T_MUTED);
        }
        return;
    }
    unsigned mode;int offered;char fam[24];
    stock_at(s,LR_MODE_INDEX(it),&mode,&offered);
    unsigned c=lib_mode_rgb(mode),ink=on?T_CREAM:offered?T_MUTED:T_DIM;
    for(int i=0;i<8;i++)
        shelf_box(d,x+8+i*(LIB_FW-16)/8,y+8,(LIB_FW-16)/8-2,30,2,offered?rgb_scale(c,35+i*14):rgb_scale(c,20+i*4));
    if(lib_mode_art(mode)){
        static const char *const vn[3]={"I","II","III"};
        int v=lib_family(mode,fam,sizeof(fam));
        label(d,x+10,y+LIB_FH-12,13,40,ink,"ART");
        if(v>=1&&v<=3)label_right(d,x+LIB_FW-10,y+LIB_FH-12,16,40,on?T_GOLD:ink,vn[v-1]);
    }else lib_mark(d,x+LIB_FW-28,y+LIB_FH-24,LS_CAMERA,ink);
}
static void lib_stock(struct display_list *d,const struct studio_style *s,int sel)
{
    const struct lib_list *l=s->lib;
    shelf_box_rgba(d,0,LIB_FY-14,720,480-LIB_FY+14,0,T_INK<<8|0x90u,0);
    for(int r=0;r<l->n;r++){
        int x=360-LIB_FW/2+(r-sel)*(LIB_FW+12),f=l->row[r];
        if(x<0||x+LIB_FW>720)continue;           /* whole frames only */
        stock_frame(d,s,f,x,LIB_FY,r==sel);
        hit_add(x,LIB_FY,LIB_FW,LIB_FH,HIT_SECTOR,r,-1,-1,0,0,0);
        unsigned mode;int offered=1;char fam[24];
        const char *name=LR_IS_MODE(f)?stock_at(s,LR_MODE_INDEX(f),&mode,&offered):"Picture Mode";
        if(LR_IS_MODE(f)&&lib_mode_art(mode)){lib_family(mode,fam,sizeof(fam));name=fam;}   /* its variant is on the frame */
        display_type(d,x+LIB_FW/2,LIB_FY+LIB_FH+19,display_advance(14,name)>LIB_FW?12:14,LIB_FW,1,
                     rgba(r==sel?T_GOLD:offered?T_MUTED:T_DIM),name);
    }
    if(sel<0)return;
    int it=l->row[sel];
    const char *why;
    if(LR_IS_MODE(it)){
        unsigned mode;int offered;
        stock_at(s,LR_MODE_INDEX(it),&mode,&offered);
        why=!offered?"Not available in this mode":lib_mode_art(mode)?"ART filter, the camera's own":"The camera's own, as it is";
    }else why="The camera's own settings";
    {   /* small, over the picture, where the strip says where OK puts a look */
        int ww=display_advance(14,why);
        st_glass(d,704-ww-24,14,ww+24,30,ST_R,PANEL_GLASS,T_LINE,3);
        label(d,704-ww-12,34,14,ww,T_MUTED,why);
    }
    if(s->message)lib_note(d,s->message);
    if(!s->sheet){
        struct se_ctl c[SE_MAX];
        unsigned mode;int offered;
        if(LR_IS_MODE(it))stock_at(s,LR_MODE_INDEX(it),&mode,&offered);
        if(LR_IS_MODE(it) && se_controls(mode,c))HINTS2(d,{"OK","Shoot"},{K_DOWN,"Edit"},{K_LR,"Modes"});
        else HINTS2(d,{"OK",LR_IS_MODE(it)?"Shoot":"Open"},{K_LR,"Modes"},{"MENU","Back"});
    }
}
static void draw_library(struct display_list *d,const struct shelf *v,const char names[][SHELF_NAME+1],
                    const char *applied,const struct studio_style *s)
{
    const struct lib_list *l=s->lib;
    int sel=lib_find(l,s->lib_item);
    (void)v;(void)names;(void)applied;
    if(sel<0)sel=lib_step(l,0,1);
    lib_tabs(d,l->tab);
    if(l->tab==LT_STOCK){lib_stock(d,s,sel);return;}
    int it=sel>=0?l->row[sel]:LR_NEW;
    if(s->lib_card && it>=0)lib_card(d,s,it);
    shelf_box_rgba(d,0,LIB_FY-14,720,480-LIB_FY+14,0,T_INK<<8|0x90u,0);
    for(int r=0;r<l->n;r++){
        int x=360-LIB_FW/2+(r-sel)*(LIB_FW+12),f=l->row[r];
        if(x<0||x+LIB_FW>720)continue;           /* whole frames only (a point off the screen voids the list) */
        lib_frame(d,s,f,x,LIB_FY,r==sel);
        hit_add(x,LIB_FY,LIB_FW,LIB_FH,HIT_SECTOR,r,-1,-1,0,0,0);
        const char *name=lib_name(s,f);
        int nw=display_advance(14,name);if(nw>LIB_FW)nw=LIB_FW;
        display_type(d,x+LIB_FW/2,LIB_FY+LIB_FH+19,14,LIB_FW,1,rgba(r==sel?T_GOLD:T_MUTED),name);
        if(f>=0 && f==s->applied_item)st_dot(d,x+LIB_FW/2-nw/2-9,LIB_FY+LIB_FH+14,3,T_GOLD);
    }
    if(s->message)lib_note(d,s->message);
    else if(!s->lib_card && it>=0 && s->lib_dest){        /* where OK puts it, small, over the picture */
        int ww=display_advance(14,s->lib_dest);
        st_glass(d,704-ww-24,14,ww+24,30,ST_R,PANEL_GLASS,T_LINE,3);
        label(d,704-ww-12,34,14,ww,T_MUTED,s->lib_dest);
    }
    if(s->sheet)return;
    if(it>=0)HINTS2(d,{"OK","Shoot"},{K_DOWN,"Edit"},{K_UP,"More"},{"INFO",s->lib_card?"Hide":"Recipe"});
    else if(it==LR_SETTINGS)HINTS2(d,{"OK","Open"},{K_LR,"Looks"});
    else HINTS2(d,{"OK","New look"},{K_LR,"Looks"});
}
static void draw_see_through(struct display_list *d,const struct studio_style *s)
{
    /* static: drawing runs only on the camera's UI task, whose stack is small and not ours to size */
    static struct ws_ctl c[WS_CTLS];
    static struct recipe v;
    static char title[48],a[16],b[16];
    int t=s->ws_tool<0||s->ws_tool>=WT_COUNT?0:s->ws_tool,n=ws_controls(t,s->ws_sector,c),sel=s->ws_ctl[t];
    if(sel<0||sel>=n)sel=0;
    ws_value(s->ws,&v);
    int f=c[sel].front,sector=s->ws_sector%12,view=s->ws_view[t]%ws_views(t);
    g_part=s->ws_part;g_half=s->ws_half&&c[sel].kind==CK_PAIR;g_band=s->ws_band%3;
    st_rail(d,t,s->ws_rail);
    {   /* the title: the control in use and its value (Colour: "Red saturation +2") */
        int q=0;title[0]=0;
        if(t==WT_COLOUR && g_part==WS_PART_COLOUR && view!=1)ln_put(title,48,&q,ws_sectors[sector]);   /* the colour */
        else if(t==WT_COLOUR){
            ln_put(title,48,&q,ws_sectors[sector]);ln_put(title,48,&q," ");
            int at=q;ln_put(title,48,&q,c[sel].label);if(title[at]>='A'&&title[at]<='Z')title[at]=(char)(title[at]+32);
        }else ln_put(title,48,&q,c[sel].label);
        if(c[sel].kind==CK_START||c[sel].kind==CK_BLEND){
            ln_put(title,48,&q," ");ln_put(title,48,&q,c[sel].kind==CK_START?(s->ws_base?s->ws_base:""):
                   s->ws->blend!=WS_OFF&&s->ws_blend?s->ws_blend:"None");
        }else if(c[sel].kind==CK_AMOUNT){
            if(s->ws->blend!=WS_OFF){ln_put(title,48,&q," ");ln_num(title,48,&q,s->ws->share>99?99:s->ws->share,0);ln_put(title,48,&q," %");}
        }else if(c[sel].kind!=CK_POINTS && !(t==WT_COLOUR && g_part==WS_PART_COLOUR && view!=1)){
            ln_put(title,48,&q," ");ln_put(title,48,&q,g_value(&v,&c[sel],a,16));
        }
        (void)b;
        /* R5-39: the header the tool and its views; what is highlighted goes to the footer */
        g_head(d,ws_tool_names[t],s->ws_rail);
        g_foot=title;g_rear="move";g_front="value";
    }
    /* Round 20 (owner): on the rail the tool's panel as it stands, nothing in it highlighted - flicking down the tools
       shows each one's settings; the gold edge is on the rail, not the panel */
    if(s->ws_rail)g_part=-1;
    g_views(d,t,view);
    {   /* the control highlighted: none while the D-pad is on the switch (Colour: its views say, by g_part) */
        int csel=t!=WT_COLOUR&&g_part!=WS_PART_CTL?-1:sel;
    switch(t){
    case WT_BASE:v_base(d,s,csel,&v);break;
    case WT_COLOUR:
        if(view==0)v_colour_one(d,c,sel,sector,&v);
        else if(view==1)v_colour_all(d,sel,sector,&v);
        else v_colour_wheel(d,sel,sector,&v);
        break;
    case WT_SPLIT:if(view==0)v_split(d,c,n,csel,&v);else v_split_wheel(d,c,n,csel,&v);break;
    case WT_WB:if(view==0)v_wb(d,c,n,csel,&v);else v_wb_grid(d,c,n,csel,&v);break;
    case WT_TONE:if(view==0)v_tone(d,s,c,n,csel,&v);else v_tone_sliders(d,s,c,n,csel,&v);break;
    case WT_MIX:v_mix(d,c,n,csel,&v);break;
    default:if(ws_effects_on)v_detail(d,c,n,sel,&v);else v_detail_grain(d,c,n,sel,&v);
    }
    }
    {   /* not Live: say what the picture shows instead, small at the bottom left (in the open picture) */
        int wb=f==WP_AB||f==WP_GM||f==WP_WBMODE||f==WP_KELVIN;   /* R4-8: WB previewed where wb_live says */
        int cam=(f>=WP_SAT&&f<WP_HUE)||(f>=WP_SHADOWS&&f<=WP_CONTRAST)||f==WP_SHARP;   /* Color Creator's cells */
        int live=(f>=WP_HUE&&f<WP_SHADOWS)||f>=WP_BASE||(wb&&s->wb_live&&!s->wb_pending)||(cam&&s->cc_live);
        /* R5-39 review (owner: "remove UI fluff"): a note only where Live View does not show the change - one wording
           each: Stills only (never in Live View), Shows after Save (once saved); WB's pending OK as before */
        const char *w=f<0||live||f==WP_GRAIN||(wb&&!s->wb_pending)?0:wb?"OK sets the WB":f>=WP_HALATION?"Stills only":
                      "Shows after Save";
        if(s->ws_rail)g_rear=g_front=0;     /* on the rail: the dials are the tools' */
        g_footer(d);
        if(!s->ws_rail)g_note(d,w);
    }
    panel_fit(d);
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
/* Chips three to a row (round 4's WB modes): the one set gold; sel: the control is the one adjusted (a cream ring) */
static void g_chips(struct display_list *d,int y,const char *const *names,int n,int at,int sel)
{
    for(int i=0;i<n;i++){
        int x=PANEL_X+16+(i%3)*116,yy=y+(i/3)*42,on=i==at;
        shelf_box(d,x,yy,108,36,ST_R,on?T_GOLD:T_SURFACE);
        if(!on)shelf_box_rgba(d,x,yy,108,36,ST_R,T_LINE<<8|255u,4);
        else if(sel)shelf_box_rgba(d,x-2,yy-2,112,40,ST_R+2,T_CREAM<<8|255u,6);
        display_type(d,x+54,yy+24,display_advance(17,names[i])<=100?17:14,104,1,rgba(on?T_INK:T_CREAM),names[i]);
    }
}
/* Round 31 (R4-9 parity): mono's Start from and Mix with as colour's Base strips - the looks in the library's order
 * (Mix with: None first), the front dial along them */
static void mono_strip(struct display_list *d,const struct studio_style *s,int mix,int y,int hot)
{
    const struct mono_ui *ui=s->mono_ui;
    int count=ui->count,first=mix?-1:0,span=count-first,cur=mix?ui->mixb:ui->base,X=PANEL_X,t[6];
    label(d,X+16,y-8,14,160,hot?T_GOLD:T_MUTED,mix?"Mix with":"Start from");
    for(int k=-1;k<=1;k++){
        if(span<=0)break;
        int at=((cur-first+k)%span+span)%span+first;
        if(k && at==cur)continue;
        int x=X+PANEL_W/2-BF_W/2+k*(BF_W+12),on=!k;
        unsigned ink=on?T_CREAM:T_MUTED;
        st_glass(d,x,y,BF_W,BF_H,ST_R,0xc0u,on&&hot?T_GOLD:on?T_CREAM:T_LINE,on&&hot?10:on?5:3);
        const struct mono_look *m=at>=0&&s->lib_mono?s->lib_mono(at):0;
        if(at<0)shelf_box(d,x+BF_W/2-14,y+BF_H/2-1,28,3,1,ink);
        else if(m){
            mono_ramp(d,x+6,y+6,BF_W-12,14,m);mono_tone(m,t);
            mini_curve(d,x+8,y+24,40,22,t,ink);
            filter_dot(d,x+BF_W-16,y+BF_H-12,m->v[MC_FILTER],4);
        }
        const char *name=at<0?"None":s->mono_names?s->mono_names[at]:"";
        display_type(d,x+BF_W/2,y+BF_H+18,14,BF_W,1,rgba(on?(hot?T_GOLD:T_CREAM):T_MUTED),name);
    }
    hit_add(X+8,y-24,PANEL_W-16,BF_H+50,HIT_CTL,mix,-1,-1,0,0,0);
    for(int k=-1;k<=1;k+=2)             /* a frame beside the middle: a tap steps that way (as colour's Base) */
        hit_add(X+PANEL_W/2-BF_W/2+k*(BF_W+12),y,BF_W,BF_H+24,HIT_CTL,mix,-1,100+k,0,0,0);
}
/* A mono tool over Live View (R4-9; R5-13: as colour's, the rail of mono tools and one titled panel). A Monochrome
 * Profile's settings are the camera's own, written on Save: the picture shows the recipe in use until then, and a
 * small note says so */
static void draw_mono_live(struct display_list *d,const struct studio_style *s)
{
    static const signed char icons[MT_COUNT]={WT_BASE,WT_COUNT,WT_SPLIT,WT_TONE,WT_DETAIL};
    static char title[48],number[8],pa[12];
    static const char *chip[9];
    const struct mono_ui *ui=s->mono_ui;
    int tool=ui->tool<0||ui->tool>=MT_COUNT?0:ui->tool,n=mono_rows(tool),sel=ui->row[tool];
    if(sel<0||sel>=n)sel=0;
    int csel=mono_control_at(tool,sel),X=PANEL_X,W=PANEL_W;
    st_rail_of(d,MT_COUNT,mono_tools,icons,tool,ui->rail);
    {
        const char *cn,*cv;int q=0;
        mono_row_text(s,ui,csel,&cn,&cv,number);
        title[0]=0;ln_put(title,48,&q,cn);
        if(cv&&csel<MC_EFFECT_OFF){ln_put(title,48,&q," ");ln_put(title,48,&q,cv);}
        g_head(d,mono_tools[tool],ui->rail);   /* R5-39 (as colour's): the tool, the footer what is highlighted */
        g_foot=title;g_rear="move";g_front="value";
    }
    if(ui->rail){sel=-99;csel=-1;}     /* round 20: on the rail the tool's panel as it stands, nothing highlighted */
    unsigned cols[GRAD_SEGS];
    if(tool==MT_BASE){
        int bl=ui->mixb>=0,q=0;
        mono_strip(d,s,0,96,sel==0);       /* round 31 (R4-9 parity): as colour's Base, two short strips */
        mono_strip(d,s,1,204,sel==1);
        pa[0]=0;if(!bl)ln_put(pa,12,&q,"Off");else if(ui->share>=100)ln_put(pa,12,&q,"100 %");
        else{ln_num(pa,12,&q,ui->share,0);ln_put(pa,12,&q," %");}
        ramp2(cols,0x5a5f6au,0xe8ebf0u);
        g_row(d,318,P_X0,P_W,ROW_LW,"Its share",pa,cols,bl?ui->share*10:0,sel==2,!bl,0,0);
        row_hit(318,P_X0,P_W,ROW_LW,2,-1,-1);
        g_front="choose";
    }else if(tool==MT_FILTER||tool==MT_TONING){
        int c=tool==MT_FILTER?MC_FILTER:MC_TONING,k=c==MC_FILTER?9:5,v=ui->draft.v[c];
        static const signed char order[9]={0,1,2,3,6,7,8,4,5};
        static char names[9][8];
        for(int i=0;i<k;i++){const char *t=mono_text(c,c==MC_FILTER?order[i]:i,number);int j=0;
            while(t[j]&&j<7){names[i][j]=t[j];j++;}names[i][j]=0;chip[i]=names[i];}
        label(d,X+16,90,FS_HEAD,W-32,sel==0?T_GOLD:T_MUTED,c==MC_FILTER?"Colour filter":"Colour");
        g_chips(d,102,chip,k,c==MC_FILTER?mono_filter_place(v):v,sel==0);
        if(tool==MT_FILTER){
            int lo,hi,lv=ui->draft.v[MC_LEVEL],on=mono_enabled(&ui->draft,MC_LEVEL);
            mono_range(MC_LEVEL,&lo,&hi);ramp_grey(cols);
            g_row(d,254,P_X0,P_W,ROW_LW,"Level",on?mono_text(MC_LEVEL,lv,number):"Off",cols,g_pos(lv,lo,hi),sel==1,!on,0,0);
            G_EXTENT(X+20,272);
        }else{                          /* the toning on a grey ramp, black to white */
            static const short tone_h[5]={-1,32,215,280,120};
            int tt=v<0||v>4?0:v;
            label(d,X+16,234,FS_HEAD,W-32,T_MUTED,"Black to white");
            for(int j=0;j<10;j++){
                shelf_box(d,X+16+(W-32)*j/10,244,(W-32)/10+1,36,j==0||j==9?8:0,
                          tone_h[tt]<0?hsl(0,0,4+j*10):hsl(tone_h[tt],30,4+j*10));
            }
            G_EXTENT(X+20,282);
        }
    }else if(tool==MT_TONE){
        static const signed char mc[3]={MC_SHADOW,MC_MID,MC_HIGH},anc[3]={0,0,1},dx[3]={14,14,-14},dy[3]={26,26,-14};
        static char t[32];
        static unsigned char ops[ST_CURVE_N+1];static short xy[2*(ST_CURVE_N+1)];
        int tv[6]={0,ui->draft.v[MC_SHADOW],ui->draft.v[MC_MID],ui->draft.v[MC_HIGH],0,ui->draft.v[MC_CONTRAST]};
        int ix=X+20,iy=80,iw=W-40,ih=250,H=(int)d->height;
        shelf_box_rgba(d,ix,iy,iw,ih,6,T_INK<<8|0x55u,0);
        for(int g=1;g<4;g++){shelf_box_rgba(d,ix+iw*g/4,iy,1,ih,0,T_LINE<<8|0x80u,0);
            shelf_box_rgba(d,ix,iy+ih*g/4,iw,1,0,T_LINE<<8|0x80u,0);}
        for(int k=0;k<16;k++){int a=k*1000/16,b=a+1000/32;st_line(d,ix+iw*a/1000,iy+ih-ih*a/1000,ix+iw*b/1000,iy+ih-ih*b/1000,4,T_DIM);}
        for(int i=0;i<=ST_CURVE_N;i++){ops[i]=i?4:2;xy[2*i]=(short)(4*ix+4*iw*i/ST_CURVE_N);
            xy[2*i+1]=(short)(4*(H-iy-ih)+4*ih*curve_at(tv,i*1000/ST_CURVE_N)/1000);}
        display_path(d,ops,xy,ST_CURVE_N+1,ST_CURVE_N+1,rgba(csel==MC_CONTRAST?T_GOLD:T_CREAM),12);
        for(int k=0;k<3;k++){
            int px=ix+iw*(k+1)/4,py=iy+ih-ih*curve_at(tv,250*(k+1))/1000,on=csel==mc[k],q=0;
            st_dot(d,px,py,(on?7:4)+1,T_INK);st_dot(d,px,py,on?7:4,on?T_GOLD:T_CREAM);
            {static const char *const pn[3]={"Shadows ","Mid ","High "};   /* as colour's curve: the point and its value */
            t[0]=0;ln_put(t,32,&q,pn[k]);ln_put(t,32,&q,mono_text(mc[k],ui->draft.v[mc[k]],number));}
            int w=display_advance(13,t)+18,bx=anc[k]?px+dx[k]-w:px+dx[k],by=py+dy[k]-19;
            if(bx+w>ix+iw-4)bx=ix+iw-4-w;
            if(by<iy+4)by=iy+4;
            if(by+24>iy+ih-4)by=iy+ih-28;
            shelf_box_rgba(d,bx,by,w,24,12,T_INK<<8|0xccu,0);
            shelf_box_rgba(d,bx,by,w,24,12,(on?T_GOLD:T_LINE)<<8|255u,on?8:4);
            display_type(d,bx+w/2,by+17,13,w,1,rgba(on?T_GOLD:T_CREAM),t);
        }
        int lo,hi;mono_range(MC_CONTRAST,&lo,&hi);ramp2(cols,0x6a6a6au,0xf4f4f4u);
        g_row(d,iy+ih+36,P_X0,P_W,ROW_LW,"Contrast",mono_text(MC_CONTRAST,ui->draft.v[MC_CONTRAST],number),cols,
              g_pos(ui->draft.v[MC_CONTRAST],lo,hi),csel==MC_CONTRAST,0,0,lo<0&&0<hi);
        G_EXTENT(X+20,iy+ih+54);
    }else{                              /* Detail: Sharpness, then the effects (not on Monochrome) */
        int lw=ROW_LW;
        for(int i=0;i<n;i++){const char *cn,*cv;mono_row_text(s,ui,mono_control_at(tool,i),&cn,&cv,number);lw=lw_fit(cn,lw);}
        for(int i=0;i<n;i++){
            int c=mono_control_at(tool,i),y=96+i*46;
            const char *cn,*cv;mono_row_text(s,ui,c,&cn,&cv,number);
            if(c<MC_COUNT){int lo,hi;mono_range(c,&lo,&hi);ramp_grey(cols);
                g_row(d,y,P_X0,P_W,lw,cn,cv,cols,g_pos(ui->draft.v[c],lo,hi),i==sel,0,0,lo<0&&0<hi);}
            else{if(i==sel)shelf_box(d,P_X0-6,y-17,P_W+12,34,ST_R,T_RAISED);
                label(d,P_X0,y+6,16,P_W/2,i==sel?T_GOLD:T_CREAM,cn);
                label_right(d,P_X0+P_W,y+6,16,P_W/2,i==sel?T_GOLD:T_MUTED,cv?cv:"");}
            G_EXTENT(X+20,y+18);
        }
    }
    if(ui->rail)g_rear=g_front=0;
    g_footer(d);
    {
        int live=s->mono_preview&&(tool==MT_FILTER||tool==MT_TONING||(tool==MT_TONE&&s->cc_live));   /* R5-9: tone on CC */
        if(!ui->rail)g_note(d,live?0:"Shows after Save");
    }
    panel_fit(d);
}
/* A stock mode's own settings (owner, 2026-12-14): one panel over Live View, a line per setting (R5-39: as the
 * tools', the name, the track or the choice's places, the value), the footer the setting in use; written to the
 * camera as they change */
static void draw_stock_ed(struct display_list *d,const struct studio_style *s)
{
    static char title[48];
    const struct se_view *e=s->stock_ed;
    int sel=e->sel<0||e->sel>=e->n?0:e->sel,q=0;
    title[0]=0;
    if(e->n){ln_put(title,48,&q,e->name[sel]);ln_put(title,48,&q," ");ln_put(title,48,&q,e->value[sel]);}
    g_head(d,e->title?e->title:"",0);
    g_foot=title;g_rear="move";g_front="value";
    int lw=ROW_LW;
    for(int i=0;i<e->n;i++)lw=lw_fit(e->name[i],lw);
    for(int i=0;i<e->n;i++){
        int x=P_X0,y=96+i*46,w=P_W;
        if(e->steps[i]>1){              /* a choice: its places in a row on the line, the one set filled */
            int n=e->steps[i],on_sel=i==sel;
            unsigned tc=on_sel?T_GOLD:T_CREAM;
            int vw=display_advance(FS_ROW,e->value[i])+12;
            if(vw<ROW_VW)vw=ROW_VW;
            if(vw>130)vw=130;
            int tx=x+lw,tw=w-lw-vw,gap=3,pw=(tw-gap*(n-1))/n;
            if(on_sel)shelf_box(d,x-6,y-17,w+12,34,ST_R,T_RAISED);
            label(d,x,y+6,FS_ROW,lw-14,tc,e->name[i]);
            label_right(d,x+w,y+6,16,vw-8,tc,e->value[i]);
            for(int k=0;k<n;k++){
                int px=tx+k*(pw+gap),on=k==e->at[i];
                shelf_box(d,px,y-7,pw,14,5,on?(on_sel?T_GOLD:T_CREAM):T_SURFACE);
                if(!on)shelf_box_rgba(d,px,y-7,pw,14,5,T_LINE<<8|255u,3);
            }
            g_row_tx=tx;g_row_tw=tw;
        }else{
            unsigned cols[GRAD_SEGS];
            if(e->sat[i])ramp2(cols,0x6a6a6au,e->rgb);else ramp_grey(cols);
            g_row(d,y,x,w,lw,e->name[i],e->value[i],cols,e->pos[i],i==sel,0,0,0);
        }
        row_hit(y,x,w,lw,i,-1,-1);
        G_EXTENT(PANEL_X+20,y+18);
    }
    g_footer(d);
    g_note(d,e->message);
    panel_fit(d);
}
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *v,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *s,const struct edit *e)
{
    (void)e;                            /* the compact editor's state: the workspace draws from s->ws */
    if (!v->open || v->count<1 || v->cursor<0 || v->cursor>=v->count) return 0;
    struct display_list d;
    display_begin_full(&d,buf,cap);
    st_nhits=0;                         /* touch areas: only what this frame draws over Live View */
    if(s->stock_ed && !s->sheet){         /* a stock mode's own settings, over Live View */
        if(!s->ws_peek)draw_stock_ed(&d,s);
        else shelf_box_rgba(&d,0,0,1,1,0,0u,0);
        return display_finish(&d);
    }
    if(s->page==ST_WORKSPACE && s->ws && s->see_through && !s->sheet){   /* round 20: the rail too */
        if(!s->ui_hidden && !s->ws_peek)draw_see_through(&d,s);   /* R5-15: the trash button held - Live View only */
        else shelf_box_rgba(&d,0,0,1,1,0,0u,0);  /* hidden: one clear record (a list with none is refused) */
        return display_finish(&d);
    }
    if(s->page==ST_EDITOR && s->mono && s->mono_ui && s->mono_ui->live && !s->sheet){   /* round 20: the rail too */
        if(!s->ws_peek)draw_mono_live(&d,s);
        else shelf_box_rgba(&d,0,0,1,1,0,0u,0);
        return display_finish(&d);
    }
    if(s->page==ST_LIBRARY && s->lib && !s->sheet){      /* R5-16: over Live View */
        draw_library(&d,v,names,applied,s);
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
