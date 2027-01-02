/* The strip's drawing (D81): part of studioui.c, included at its end - its palette, signs and touch areas. The picture
 * is the camera's own on top; at the foot are the sections, as they lie on the screen (D336): the lists and a recipe's
 * actions on one line, the recipes or a tool's page, the tools' row. The line with the keys is white, the others grey.
 * White is what the rear dial picks, the accent the number the front dial changes, the same on every screen. The
 * design's screens: studio-redesign/round2 (its measures are kept). Every point stays on the 720 x 480 surface: one
 * outside loses the whole frame (display.c) */
#define SU_W 720
#define SU_SEGS 24
/* The sizes of letters (D337), no others: a key's cap; all plain words; a number beside its slider; what is picked; the number
 * the dial changes and a recipe's name over its card */
#define Z_KEY 10
#define Z_TEXT 14
#define Z_VALUE 16
#define Z_PICK 20
#define Z_BIG 26
#define SU_R 8                              /* every box's corners; an edge: 10 where the keys are, 5 elsewhere */


static const char *const su_part_names[NP_COUNT]={"All","WB","Tone","Colour","Grade","Finish"};
/* ---- what is where (shared with the keys, stripkeys.h) ---- */
int strip_at(int v,int n){return v<0||n<1?0:v>=n?n-1:v;}
int strip_views(int mono,int t)
{
    if(mono)return t==MT_TONE?2:1;
    return t==WT_COLOUR?3:t==WT_WB||t==WT_TONE||t==WT_SPLIT||(t==WT_BASE&&ws_base_on)?2:1;
}
int strip_rows(int mono,int t,int view,int pick)
{
    if(mono)return t==MT_BASE||t==MT_FX?2:1;
    switch(t){
    case WT_MIX:return 3;                   /* Saturation, then the channels */
    case WT_BASE:case WT_WB:case WT_FX:return 2;     /* WB's grid: the grid, Mode; Effects: the effect, the border */
    case WT_TONE:return WS_CHANNELS;
    case WT_COLOUR:return view==2?2:3;      /* the wheel (hue and saturation, a dial each), Lightness */
    case WT_SPLIT:return 2;                 /* the wheel, Luminance; Blending, Balance */
    case WT_DETAIL:return pick==2||pick==3?2:1;     /* the picked tile; Halation's and Glow's Threshold under it (D105) */
    default:return 1;
    }
}
int strip_picks(int mono,int t,int view,int row)
{
    if(mono)return t==MT_TONE?4:t==MT_DETAIL?(mono_effects_on?5:2):0;
    switch(t){
    case WT_WB:return row&&!view?2:0;
    case WT_TONE:return row?5:6;            /* the channels have no Contrast */
    case WT_COLOUR:return 12;
    case WT_MIX:return row?3:0;
    case WT_PARTS:return NP_COUNT;
    case WT_SPLIT:return view?0:4;
    case WT_DETAIL:return ws_effects_on?5:2;     /* Sharpness, Grain; the stills' Halation, Glow, Clarity (D103) */
    default:return 0;
    }
}
int strip_colour_param(int t,int view,int row,int pick,const struct recipe *v)
{
    static const signed char tone[6]={WP_BLACKS,WP_SHADOWS,WP_MIDTONES,WP_HIGHLIGHTS,WP_WHITES,WP_CONTRAST};
    int n=strip_picks(0,t,view,row);
    row=strip_at(row,strip_rows(0,t,view,pick));
    if(n)pick=strip_at(pick,n);
    switch(t){
    case WT_ISO:return WP_ISO;              /* one line of values: either dial goes along it */
    case WT_BASE:return !row?-1:view?WP_BASE_MIX:SP_SHARE;
    case WT_WB:if(view&&!row)return WP_GM;return row&&!view?(pick?WP_GM:WP_AB):v->x[RX_WB]==RXW_KELVIN?WP_KELVIN:-1;
    case WT_TONE:return row?WP_RGB+5*(row-1)+pick:tone[pick];
    case WT_COLOUR:if(view==2)return (row?WP_LIGHT:WP_SAT)+pick;return (row==0?WP_HUE:row==1?WP_SAT:WP_LIGHT)+pick;
    case WT_MIX:return row?WP_MIX+2*pick+row-1:WP_CSAT;
    case WT_PARTS:return -1;
    case WT_SPLIT:
        if(view)return row?WP_BALANCE:WP_GBLEND;
        return pick==3?(row?WP_GGLUM:WP_GSAT):row?WP_GLUM+pick:WP_TINT+2*pick+1;
    case WT_DETAIL:
        return pick==0?WP_SHARP:pick==1?WP_GRAIN:pick==4?WP_CLARITY:(pick==2?WP_HALATION:WP_GLOW)+(row?2:0);
    default:{
        if(row)return WP_BORDER;
        int e=ws_effect(v);
        return e==WE_VIGNETTE?WP_SHADING:e==WE_PINHOLE?WP_PINHOLE:e==WE_WEDGE?WP_WEDGE:-1;}
    }
}
/* Where both dials change a number (D104: the wheels, the WB grid; D105: Detail) the front dial's is strip_colour_param's, this
 * the rear's. -1: it picks, as in every other tool; -2: nothing */
int strip_rear_param(int t,int view,int row,int pick)
{
    if(t==WT_SPLIT&&!view)return pick==3?WP_GHUE:WP_TINT+2*pick;
    if(t==WT_COLOUR&&view==2)return WP_HUE+pick;
    if(t==WT_DETAIL)return pick==1?WP_GRAIN_TYPE:pick==2||pick==3?(pick==2?WP_HALATION:WP_GLOW)+1:-2;
    return t==WT_WB&&view&&!row?WP_AB:-1;
}
int strip_mono_param(int t,int view,int row,int pick,const struct mono_look *l)
{
    (void)view;
    static const signed char tone[4]={MC_SHADOW,MC_MID,MC_HIGH,MC_CONTRAST},detail[5]={MC_SHARP,MC_GRAIN,MC_HALATION,MC_GLOW,MC_CLARITY};
    switch(t){
    case MT_BASE:return row?SP_SHARE:-1;
    case MT_FILTER:return l->v[MC_FILTER]?MC_LEVEL:-1;
    case MT_TONING:return -1;
    case MT_TONE:return tone[strip_at(pick,4)];
    case MT_DETAIL:return detail[strip_at(pick,5)];
    case MT_ISO:return MC_ISO;
    default:return row?MC_BORDER:mono_strength_control(l);
    }
}

/* ---- signs and boxes ---- */
static void su_box(struct display_list *d,int x,int y,int w,int h,int r,unsigned c,unsigned a){shelf_box_rgba(d,x,y,w,h,r,c<<8|a,0);}
static void su_edge(struct display_list *d,int x,int y,int w,int h,int r,unsigned c,unsigned q){shelf_box_rgba(d,x,y,w,h,r,c<<8|255u,q);}
static void su_txt(struct display_list *d,int x,int y,int cap,int width,unsigned c,const char *s){display_type(d,x,y,cap,width,0,rgba(c),s);}
static void su_mid(struct display_list *d,int x,int y,int cap,int width,unsigned c,const char *s){display_type(d,x,y,cap,width,1,rgba(c),s);}
static int su_rgt(struct display_list *d,int x,int y,int cap,unsigned c,const char *s)
{
    int w=display_advance(cap,s);
    display_type(d,x-w,y,cap,700,0,rgba(c),s);
    return w;
}
/* A message's colour: the accent of warnings for one the person must act on, plain for work done */
static unsigned su_said(const char *m)
{
    static const char *const good[]={"Copy ","Copied","Your copy","Renamed","Deleted","OK starts","Favourite","Changes saved","Recipes added","Left out","Restored","As it was","Reset","Saving","Home saved","In ","Out of ","Removed","Back in","Group deleted"};
    for(u32 i=0;i<sizeof(good)/sizeof(good[0]);i++){
        int j=0;
        while(good[i][j]&&good[i][j]==m[j])j++;
        if(!good[i][j])return T_CREAM;
    }
    return T_ALERT;
}
/* Width of s at cap, at most max (display_type squeezes the rest in) */
static int su_adv(int cap,const char *s,int max){int w=display_advance(cap,s);return w>max?max:w;}
static const char *su_num(int v)            /* one of eight, so a line can hold several */
{
    static char q[8][8];static int i;
    char *b=q[i=(i+1)&7];int n=0;
    b[0]=0;ln_num(b,8,&n,v,1);
    return b;
}
/* What the frame is on, for the screens below: set by strip_frame */
static struct { int hot, row, pick, view; const char *note; } su;
/* The scrim: the picture runs under it, solid enough to read on from `top` */
static void su_scrim(struct display_list *d,int top)
{
    for(int i=0;i<14;i++)su_box(d,0,top-56+i*4,SU_W,4,0,T_BG,(unsigned)(0xdc*(i+1)*(i+1)/225));
    su_box(d,0,top,SU_W,480-top,0,T_BG,0xdc);
    g_panel_end=480;                        /* touch: what is above is the picture (HIT_ITEM, below) */
    hit_add(0,0,SU_W,top-20,HIT_PICTURE,0,-1,-1,0,0,0);
}
static void su_scrim_fold(struct display_list *d)
{
    for(int i=0;i<12;i++)su_box(d,0,396+i*4,SU_W,4,0,T_BG,(unsigned)(0xb0*(i+1)*(i+1)/144));
    su_box(d,0,444,SU_W,36,0,T_BG,0xb0);
    hit_add(0,0,SU_W,480,HIT_PICTURE,0,-1,-1,0,0,0);
}
static void su_bar_hit(int x,int y,int w,int row,int pick,int lo,int hi)     /* a slider: x .. x + w over lo .. hi */
{
    int k=st_nhits;
    hit_add(x-14,y-14,w+28,28,HIT_BAR,row,-1,pick,x,w,0);
    if(st_nhits>k){st_hits[k].a.lo=lo;st_hits[k].a.hi=hi;}
}
/* A tool's sign, 34 px across round x, y (D320: half as big again as before, the owner found them too small) */
static void su_icon(struct display_list *d,int t,int x,int y,unsigned c)
{
    switch(t){
    case WT_COLOUR:for(int i=0;i<4;i++){static const signed char a[4]={-5,-15,-8,-2},b[4]={8,3,15,11};
        su_box(d,x-16+i*9,y+a[i],5,b[i]-a[i],2,c,255);}break;
    case WT_MIX:st_circle(d,x-6,y,11,c<<8|255u,10);st_circle(d,x+6,y,11,c<<8|255u,10);break;
    case WT_SPLIT:st_circle(d,x,y,15,c<<8|255u,10);st_dot(d,x+6,y-5,4,c);break;
    case WT_FX:su_edge(d,x-16,y-12,32,25,4,c,10);st_circle(d,x,y,7,c<<8|255u,10);break;
    case WT_ISO:su_mid(d,x,y+6,17,46,c,"ISO");break;
    case WT_DETAIL:for(int i=0;i<3;i++)for(int j=0;j<3;j++)st_dot(d,x-11+i*11,y-11+j*11,(i+j)%2?3:2,c);break;
    case WT_TONE:{int p[]={x-15,y+12,x-9,y+11,x-3,y+4,x+3,y-4,x+9,y-11,x+15,y-12};st_polyline(d,p,6,13,c);break;}
    case WT_WB:st_circle(d,x,y,7,c<<8|255u,10);
        for(int i=0;i<8;i++)st_line(d,x+12*mcos(i*45)/1000,y+12*isin(i*45)/1000,x+16*mcos(i*45)/1000,y+16*isin(i*45)/1000,10,c);
        break;
    default:su_edge(d,x-14,y-6,19,19,4,c,10);su_edge(d,x-5,y-12,19,19,4,c,10);
    }
}
enum { SP_COPY=20, SP_UNDO, SP_FILTER, SP_TONING, SP_SET,       /* the tool row's signs beside the colour tools' (WT_*) */
       SP_NEW, SP_RENAME, SP_FAV, SP_DELETE, SP_PHOTO, SP_ADD, SP_GEAR, SP_PARTS, SP_FINISH };      /* a recipe's actions, as so_item has them (D336) */
static void su_sign(struct display_list *d,int t,int x,int y,unsigned c)
{
    switch(t){
    case SP_COPY:{                          /* an arrow into a tray */
        int a[]={x-11,y+4,x-11,y+11,x+11,y+11,x+11,y+4},b[]={x,y-11,x,y+4},h[]={x-5,y-2,x,y+4,x+5,y-2};
        st_polyline(d,a,4,10,c);st_polyline(d,b,2,10,c);st_polyline(d,h,3,10,c);break;}
    case SP_UNDO:{                          /* an arrow that turns back */
        int a[]={x-11,y-4,x+4,y-4,x+8,y-1,x+11,y+4,x+8,y+8,x+4,y+11,x-4,y+11},h[]={x-5,y-10,x-11,y-4,x-5,y+2};
        st_polyline(d,a,7,10,c);st_polyline(d,h,3,10,c);break;}
    case SP_FILTER:st_circle(d,x,y,15,c<<8|255u,10);su_box(d,x-1,y-14,3,28,0,c,255);su_box(d,x,y-9,12,18,4,c,255);break;
    case SP_TONING:st_dot(d,x,y+5,9,c);st_tri(d,x,y-8,8,0,c);break;
    case SP_NEW:su_edge(d,x-13,y-13,26,26,4,c,10);st_line(d,x,y-6,x,y+6,10,c);st_line(d,x-6,y,x+6,y,10,c);break;
    case SP_RENAME:{                        /* a pencil */
        int a[]={x-12,y+12,x-10,y+4,x+6,y-12,x+12,y-6,x-4,y+10,x-12,y+12};
        st_polyline(d,a,6,10,c);st_line(d,x+2,y-8,x+8,y-2,10,c);break;}
    case SP_FAV:{
        int p[22];
        for(int i=0;i<11;i++){int k=i%2?6:14,g=(i*36+270)%360;p[2*i]=x+k*mcos(g)/1000;p[2*i+1]=y+1+k*isin(g)/1000;}
        st_polyline(d,p,11,10,c);break;}
    case SP_DELETE:{
        int a[]={x-9,y-9,x-7,y+13,x+7,y+13,x+9,y-9};
        st_polyline(d,a,4,10,c);st_line(d,x-12,y-9,x+12,y-9,10,c);st_line(d,x-4,y-13,x+4,y-13,10,c);
        st_line(d,x-3,y-3,x-2,y+7,8,c);st_line(d,x+3,y-3,x+2,y+7,8,c);break;}
    case SP_PHOTO:{                         /* a picture: hills and a sun */
        int a[]={x-11,y+7,x-4,y-2,x+1,y+4,x+5,y,x+11,y+7};
        su_edge(d,x-15,y-12,30,24,4,c,10);st_polyline(d,a,5,10,c);st_dot(d,x+6,y-5,2,c);break;}
    case SP_ADD:{                           /* one more on the pile */
        int a[]={x-13,y-4,x-13,y+12,x+5,y+12};
        st_polyline(d,a,3,10,c);su_edge(d,x-8,y-13,21,20,4,c,10);st_line(d,x+3,y-8,x+3,y+2,10,c);st_line(d,x-2,y-3,x+8,y-3,10,c);break;}
    case SP_GEAR:st_circle(d,x,y,4,c<<8|255u,10);st_circle(d,x,y,9,c<<8|255u,10);
        for(int i=0;i<8;i++)st_line(d,x+10*mcos(i*45)/1000,y+10*isin(i*45)/1000,x+14*mcos(i*45)/1000,y+14*isin(i*45)/1000,10,c);
        break;
    case SP_SET:for(int k=0;k<3;k++){su_box(d,x-15,y-12+k*11,30,3,0,c,255);st_dot(d,x-6+(k*11)%17,y-11+k*11,4,c);}break;
    case SP_PARTS:for(int i=0;i<4;i++)su_edge(d,x-14+(i&1)*16,y-14+(i>>1)*16,12,12,3,c,10);break; /* what it is made of */
    case SP_FINISH:for(int i=0;i<3;i++)for(int j=0;j<3;j++)st_dot(d,x-11+i*11,y-11+j*11,(i+j)%2?3:2,c);break;
    default:su_icon(d,t,x,y,c);
    }
}

/* A key's sign and what the key does there, at the foot of a question, a photo or the recipe card. A finger on it is the key */
struct su_key { int key; const char *cap, *does; int tri; };
static int su_key_w(const struct su_key *k){return (k->cap?display_advance(10,k->cap)+12:24)+8+display_advance(14,k->does);}
static void su_key(struct display_list *d,int *x,const struct su_key *k)
{
    int w=k->cap?display_advance(10,k->cap)+12:24,all=su_key_w(k);
    su_box(d,*x,448,w,20,5,T_LINE,255);
    if(k->cap)su_mid(d,*x+w/2,462,10,w,T_CREAM,k->cap);else st_tri(d,*x+w/2,458,5,k->tri,T_CREAM);
    su_txt(d,*x+w+8,463,14,200,T_MUTED,k->does);
    if(k->key!=OMK_KEY_OK)hit_add(*x-8,438,all+16,42,HIT_KEY,k->key,-1,-1,0,0,0);    /* OK shoots: a press, never a touch */
    *x+=all+22;
}
static void su_foot(struct display_list *d,const struct su_key *k,int n)     /* the last one, OK, at the right */
{
    int x=28;
    su_box(d,28,436,664,1,0,T_LINE,255);
    for(int i=0;i<n;i++){if(k[i].key==OMK_KEY_OK)x=692-su_key_w(k+i);su_key(d,&x,k+i);}
}

/* The points drawn since used: pct of their way from cx, cy (the list counts quarters, up from the foot) */
static void su_moved(struct display_list *d,unsigned used,int cx,int cy,int pct)
{
    while(used+16<=d->used&&!d->failed){
        unsigned char *p=d->data+used;
        unsigned ns=p[12]|(unsigned)p[13]<<8,np=p[14]|(unsigned)p[15]<<8,at=16+((ns+3)&~3u);
        for(unsigned i=0;i<2*np;i++){
            unsigned char *q=p+at+2*i;
            int c=i&1?4*(480-cy):4*cx,v=c+((q[0]|q[1]<<8)-c)*pct/100;
            if(v<0)v=0;
            q[0]=(unsigned char)v;q[1]=(unsigned char)(v>>8);
        }
        used+=at+4*np;
    }
}
static void su_sized(struct display_list *d,int t,int x,int y,int pct,unsigned c){unsigned u=d->used;su_sign(d,t,x,y,c);su_moved(d,u,x,y,pct);}
/* ---- the tools' row ---- */
#define SU_RAIL 408                         /* its line; 72 px to the foot, a place 65 wide: for a finger (D338) */
#define SU_UP 28                            /* the pages and the lists are drawn to end at SU_RAIL + SU_UP, then raised clear of it */
/* What was drawn and can be touched since used and hits, SU_UP higher; under it the strip's own shade to the foot */
static void su_raise(struct display_list *d,unsigned used,int hits)
{
    while(used+16<=d->used&&!d->failed){
        unsigned char *p=d->data+used;
        unsigned ns=p[12]|(unsigned)p[13]<<8,np=p[14]|(unsigned)p[15]<<8,at=16+((ns+3)&~3u);
        for(unsigned i=0;i<np;i++){
            unsigned char *q=p+at+4*i+2;    /* quarters, up from the foot */
            int v=(q[0]|q[1]<<8)+4*SU_UP;
            if(v>4*480)v=4*480;
            q[0]=(unsigned char)v;q[1]=(unsigned char)(v>>8);
        }
        used+=at+4*np;
    }
    for(;hits<st_nhits;hits++){
        struct st_hit *a=&st_hits[hits].a;
        st_hits[hits].y=(short)(st_hits[hits].y-SU_UP);a->y-=SU_UP;
        if(a->kind==HIT_BAR&&a->r<0)a->x-=SU_UP;     /* an upright slider */
    }
    su_box(d,0,480-SU_UP,SU_W,SU_UP,0,T_BG,0xdc);
}
static const signed char su_places[3][8]={{SP_PARTS,WT_WB,WT_TONE,WT_COLOUR,WT_SPLIT,SP_FINISH,SP_UNDO,-1},
    {SP_PARTS,WT_TONE,SP_FILTER,SP_FINISH,SP_COPY,SP_UNDO,-1,-1},{SP_SET,SP_UNDO,-1,-1,-1,-1,-1,-1}};
static const char *const su_shorts[3][8]={{"Base","WB","Tone","Colour","Grade","Finish","Undo"},{"Base","Tone","Filter","Finish","Copy in","Undo"},{"Settings","Undo"}};
static int su_count_of(int kind){int n=0;while(n<8&&su_places[kind][n]>=0)n++;return n;}
/* The place shown, from 0 along the row */
static int su_place(const struct studio_style *s)
{
    const struct strip_ui *u=&s->strip;
    if(u->kind==SK_STOCK)return u->stk==2;
    if(u->more)return su_count_of(u->kind)-3+u->more;
    return sg_of(u->kind==SK_MONO,u->kind==SK_MONO&&s->mono_ui?s->mono_ui->tool:s->ws_tool);
}
/* The tools the recipe uses, a bit each: a dot on the row. l: a mono one; blend: Base mixes two */
static unsigned su_used(const struct recipe *v,const struct mono_look *l,int blend)
{
    unsigned u=(unsigned)(blend!=0)<<WT_BASE;
    if(l){
        u|=(unsigned)(l->v[MC_FILTER]!=0)<<MT_FILTER|(unsigned)(l->v[MC_TONING]!=0)<<MT_TONING;
        u|=(unsigned)((l->v[MC_SHADOW]|l->v[MC_MID]|l->v[MC_HIGH]|l->v[MC_CONTRAST])!=0)<<MT_TONE;
        u|=(unsigned)((l->v[MC_SHARP]|l->v[MC_GRAIN]|(mono_effects_on?l->v[MC_HALATION]|l->v[MC_GLOW]|l->v[MC_CLARITY]:0))!=0)<<MT_DETAIL;
        return sg_bits(1,u|(unsigned)(mono_effect(l)!=WE_NONE||l->v[MC_BORDER])<<MT_FX|(unsigned)(l->v[MC_ISO]!=0)<<MT_ISO);
    }
    if(!v)return 0;
    int k=0;
    for(int i=0;i<12;i++)k|=v->look.sat[i]|v->v[EV_HUE+i]|v->v[EV_LIGHT+i];
    u|=(unsigned)(k!=0)<<WT_COLOUR;
    u|=(unsigned)(v->x[RX_BASE]||v->x[RX_BASE_MIX])<<WT_BASE;
    u|=(unsigned)(v->x[RX_WB]!=RXW_CAMERA||v->look.wb_ab||v->look.wb_gm)<<WT_WB;
    k=v->v[EV_BLACKS]|v->v[EV_WHITES]|v->look.shadows|v->look.midtones|v->look.highlights|v->look.contrast;
    for(int c=1;c<WS_CHANNELS;c++)k|=rgb_any(v,c);
    u|=(unsigned)(k!=0)<<WT_TONE;
    k=0;for(int i=0;i<6;i++)k|=v->v[EV_MIX+i];
    u|=(unsigned)((k|v->x[RX_SAT])!=0)<<WT_MIX;
    k=v->x[RX_GR_SAT]|v->x[RX_GR_GLUM];for(int b=0;b<3;b++)k|=v->v[EV_TINTS+2*b+1]|v->x[RX_GR_LUM+b];
    u|=(unsigned)(k!=0)<<WT_SPLIT;
    k=v->v[EV_SHARP]|v->x[RX_GRAIN];if(ws_effects_on)k|=v->x[RX_HALATION]|v->x[RX_GLOW]|v->x[RX_CLARITY];
    u|=(unsigned)(k!=0)<<WT_DETAIL;
    u|=(unsigned)(ws_get(v,WP_CSAT)!=0)<<WT_MIX;
    return sg_bits(0,u|(unsigned)(ws_effect(v)!=WE_NONE||v->x[RX_BORDER])<<WT_FX|(unsigned)(v->x[RX_ISO]!=0)<<WT_ISO);
}
/* ---- the tabs (D336) ---- */
/* A word and the arrow of its key, centred on x, y: dir 0 Up, 2 Down */
static void su_way(struct display_list *d,int x,int y,int cap,const char *t,int dir,unsigned c)
{
    int w=display_advance(cap,t),l=x-(w+18)/2;
    su_txt(d,l,y+cap*3/8,cap,w+4,c,t);st_tri(d,l+w+12,y,5,dir,c);
}
/* The line at y, round what is picked: a..b, up to an edge above it or down to one below. on: white, where the keys are; the other
 * lines on the screen are grey (D336) */
#define SU_GREY mixc(T_LINE,T_MUTED,500)
static void su_tab(struct display_list *d,int y,int a,int b,int to,int on)
{
    int k=to<y?8:-8,p[]={2,y,a,y,a,to+k,a+8,to,b-8,to,b,to+k,b,y,718,y};
    if(on)su_box(d,a,to<y?to:y,b-a,to<y?y-to:to-y,8,T_BG,0xa0);
    st_polyline(d,p,8,on?7:6,on?T_CREAM:SU_GREY);
}
static void su_rule(struct display_list *d,int y){st_line(d,2,y,718,y,6,SU_GREY);}
static int su_keep(int x,int w){return x-w/2<20?20+w/2:x+w/2>700?700-w/2:x;}     /* the middle of a tab w wide, held on the screen */
static int su_row_at(int n,int i)           /* place i of n */
{
    int pitch=n>1?650/(n-1):0;
    if(pitch>96)pitch=96;
    return 360-pitch*(n-1)/2+i*pitch;
}
static void su_mark(struct display_list *d,int kind,int i,int x,int y,unsigned used,unsigned c)
{
    su_sized(d,su_places[kind][i],x,y,122,c);
    if(kind!=SK_STOCK&&used>>i&1)st_dot(d,x+25,y-18,4,T_GOLD);
}
/* Under the recipes: the tools of the one shown, a dot on those it uses. A finger opens one */
static void su_below(struct display_list *d,int kind,unsigned used)
{
    int n=su_count_of(kind),w=n>1?su_row_at(n,1)-su_row_at(n,0):60;
    su_box(d,0,SU_RAIL,SU_W,480-SU_RAIL,0,T_BG,0x70);
    for(int i=0;i<n;i++){
        int x=su_row_at(n,i);
        su_mark(d,kind,i,x,SU_RAIL+28,used,T_MUTED);su_mid(d,x,SU_RAIL+62,14,w-6,T_MUTED,su_shorts[kind][i]);
        hit_add(x-w/2,SU_RAIL,w,480-SU_RAIL,HIT_RAIL,i+1,-1,-1,0,0,0);
    }
}
/* The line over a tool's page: INFO's views stand on it, at the right */
static void su_views(struct display_list *d,const struct studio_style *s,int y)
{
    static const char *const names[2][STRIP_TOOLS][3]={
        {[WT_PARTS]={"Parts"},[WT_BASE]={"Blend","Camera"},[WT_ISO]={"ISO"},[WT_WB]={"Sliders","Grid"},[WT_TONE]={"Curve","Sliders"},[WT_COLOUR]={"One","All","Wheel"},
         [WT_MIX]={"Overall"},[WT_SPLIT]={"Wheels","Blend"},[WT_DETAIL]={"Detail"},[WT_FX]={"Effects"}},
        {[MT_BASE]={"Recipes"},[MT_ISO]={"ISO"},[MT_FILTER]={"Filter"},[MT_TONING]={"Toning"},[MT_TONE]={"Curve","Sliders"},[MT_DETAIL]={"Detail"},[MT_FX]={"Effects"}}};
    int m=s->strip.kind==SK_MONO,t=m?s->mono_ui->tool:s->ws_tool,g=sg_of(m,t),n,x=686,a=0,b=0,now,vw;
    if(s->strip.kind==SK_STOCK||s->strip.more||(n=sg_pages(m,g))<2){su_rule(d,y);return;}
    now=sg_page(m,t,su.view);
    for(int i=n-1;i>=0;i--){
        int q=sg_page_tool(m,g,i,&vw);
        const char *v=names[m][q][vw];int w=display_advance(14,v);
        su_txt(d,x-w,y-8,14,w+2,i==now?T_CREAM:T_MUTED,v);
        if(i==now){a=x-w-10;b=x+10;}
        hit_add(x-w-12,y-34,w+24,38,HIT_VIEW,i,-1,-1,0,0,0);
        x-=w+24;
    }
    su_tab(d,y,a,b,y-25,0);
    int kw=display_advance(10,"INFO")+10;
    su_box(d,x+2-kw,y-21,kw,17,5,T_LINE,255);su_mid(d,x+2-kw/2,y-9,10,kw,T_CREAM,"INFO");
}

/* ---- the strip's parts ---- */
static int su_ok(struct display_list *d,int y,const char *w)     /* the OK cap and what it does, at the right */
{
    int k=su_rgt(d,692,y,14,T_MUTED,w);
    su_box(d,692-k-36,y-16,28,21,5,T_LINE,255);su_mid(d,692-k-22,y-2,10,28,T_CREAM,"OK");
    return 692-k-40;
}
/* Over a RAW in Play: OK's sign, which a finger may press too: it only goes back to the camera's Yes / No */
static void su_use(struct display_list *d,int y)
{
    int x=su_ok(d,y,"Use this look");
    hit_add(x-16,y-34,720-x+16,y>440?50:42,HIT_KEY,OMK_KEY_OK,-1,-1,0,0,0);
}
/* The first line: the tool, what the rear dial has picked (white; solo: nothing to pick), the front dial's number (the
 * accent), and between them a message or a note */
static void su_head(struct display_list *d,const struct studio_style *s,int y,const char *tool,const char *pick,int solo,const char *val)
{
    int x=28,right=692;
    if(!su.hot)return;                      /* under the tools' row only the values (su_tools) */
    if(tool){su_txt(d,x,y,14,200,T_MUTED,tool);x+=su_adv(14,tool,200)+18;}
    if(val){int w=su_rgt(d,692,y,26,T_GOLD,val);g_dial_sign(d,692-w-34,y+1,1,T_GOLD);right=692-w-40;}
    if(pick){
        if(!solo){g_dial_sign(d,x,y+1,0,T_CREAM);x+=30;}
        su_txt(d,x,y,20,right-x-6,T_CREAM,pick);x+=su_adv(20,pick,right-x-6)+18;
    }
    const char *m=s->message?s->message:su.note;
    if(m&&right-x>60)su_txt(d,x,y,14,right-x-8,s->message?su_said(s->message):T_MUTED,m);
}
/* The line at the top where both dials change a number: each named, with its sign. pick: what Left and Right pick */
static void su_head2(struct display_list *d,const struct studio_style *s,int y,const char *tool,const char *pick,const char *rn,const char *rv,const char *fn,const char *fv)
{
    int x=28,right=692;
    char b[32];
    if(!su.hot)return;
    su_txt(d,x,y,14,200,T_MUTED,tool);x+=su_adv(14,tool,200)+20;
    if(pick){
        st_tri(d,x,y-6,6,3,T_CREAM);x+=13;su_txt(d,x,y,20,150,T_CREAM,pick);x+=su_adv(20,pick,150)+13;
        st_tri(d,x,y-6,6,1,T_CREAM);x+=20;
    }
    const char *m=s->message?s->message:su.note;
    if(s->message&&pick){su_txt(d,x,y,14,right-x,su_said(m),m);return;}     /* said until the next key */
    for(int i=0;i<2;i++){
        const char *n=i?rn:fn,*v=i?rv:fv;int k=0;
        if(!n)continue;
        b[0]=0;ln_put(b,32,&k,n);if(*n)ln_put(b,32,&k," ");ln_put(b,32,&k,v);
        int w=su_rgt(d,right,y,20,T_GOLD,b);
        g_dial_sign(d,right-w-31,y+1,!i,T_GOLD);right-=w+50;
    }
    if(m&&right-x>80)su_txt(d,x,y,14,right-x,s->message?su_said(m):T_MUTED,m);
}
/* A tool's rows down its left side: Up and Down */
static void su_rows(struct display_list *d,const char *const *n,int k,int y0,int dy)
{
    for(int i=0;i<k;i++){
        int y=y0+i*dy,on=su.hot&&i==su.row;
        if(on){su_box(d,20,y-19,120,27,SU_R,T_RAISED,255);su_box(d,20,y-13,3,15,1,T_CREAM,255);}
        su_txt(d,32,y,14,104,on?T_CREAM:T_MUTED,n[i]);
        hit_add(8,y-dy/2-4,136,dy,HIT_CTL,i,-1,-1,0,0,0);
    }
}
static void su_track(struct display_list *d,int x,int y,int w,const unsigned *c,int n,int h,int pos,int centre,int hot)
{
    for(int i=0;i<n;i++){int a=w*i/n,b=w*(i+1)/n;su_box(d,x+a,y-h/2,b-a,h,0,c[i],255);}
    st_circle(d,x,y,h/2,c[0]<<8|255u,0);st_circle(d,x+w,y,h/2,c[n-1]<<8|255u,0);
    if(centre)su_box(d,x+w/2-1,y-h/2-5,2,h+10,0,T_CREAM,0x90);
    int k=x+w*pos/1000,r=hot?13:8;
    st_dot(d,k,y,r+2,T_BG);st_dot(d,k,y,r,hot?T_GOLD:T_CREAM);if(hot)st_dot(d,k,y,r-5,T_CREAM);
}
static void su_ramp(unsigned *o,int n,unsigned a,unsigned b,unsigned c)
{
    for(int i=0;i<n;i++){int t=(2*i+1)*1000/n;o[i]=t<1000?mixc(a,b,t):mixc(b,c,t-1000);}
}
static void su_grey(unsigned *o,int n){su_ramp(o,n,0x3a4258u,0x7a859au,0xe8ecf4u);}
static void su_sweep(unsigned *c,int n,int h){for(int i=0;i<n;i++)c[i]=hsl((h-28+56*i/n+360)%360,62,52);}
static int su_ppos(const struct recipe *v,int p){return g_pos(ws_get(v,p),ws_lo(p),ws_hi(p));}
static int su_centre(int p){return ws_lo(p)<0&&ws_hi(p)>0;}
/* A parameter as the strip writes it: a grade's hue in degrees */
static const char *su_text(const struct recipe *v,int p,char b[16])
{
    if(p<0)return 0;
    if(p==WP_GHUE||(p>=WP_TINT&&p<WP_BALANCE)){
        int z=p==WP_GHUE?3:(p-WP_TINT)/2,n=0;
        b[0]=0;
        if(p==WP_GHUE||!((p-WP_TINT)&1)){
            int h=zone_hue(v,z);
            if(h>=100)b[n++]=(char)('0'+h/100);
            if(h>=10)b[n++]=(char)('0'+h/10%10);
            b[n++]=(char)('0'+h%10);b[n]=0;
            return b;
        }
        ln_num(b,16,&n,ws_get(v,p),0);return b;
    }
    return ws_text(v,p,b);
}
/* The slider under a wheel: Down */
static void su_under_wheel(struct display_list *d,const struct recipe *v,const char *name,int q,const unsigned *a,int n)
{
    static char b[16];
    int on=su.hot&&su.row==1;
    su_box(d,28,394,664,36,8,on?T_RAISED:T_SURFACE,on?255:0xd0);
    if(on)su_edge(d,28,394,664,36,8,T_CREAM,10);
    st_tri(d,43,407,5,0,on?T_CREAM:T_DIM);st_tri(d,43,418,5,2,T_CREAM);
    su_txt(d,58,417,14,110,on?T_CREAM:T_MUTED,name);
    su_rgt(d,680,418,16,on?T_GOLD:T_CREAM,su_text(v,q,b));
    hit_add(24,392,150,42,HIT_CTL,1,-1,-1,0,0,0);
    su_track(d,186,412,430,a,n,12,su_ppos(v,q),1,on);
    su_bar_hit(186,412,430,1,-1,ws_lo(q),ws_hi(q));
}
/* A slider the width of the strip, its name and value in line: row i of the tool */
static void su_line(struct display_list *d,const struct recipe *v,int y,const char *l,int i,const unsigned *c,int n,int p,const char *val)
{
    static char b[16];
    int on=su.hot&&i==su.row,hue=p==WP_GHUE||(p>=WP_TINT&&p<WP_BALANCE&&!((p-WP_TINT)&1));
    if(on){su_box(d,20,y-14,680,28,SU_R,T_RAISED,255);su_box(d,20,y-8,3,16,1,T_CREAM,255);}
    su_txt(d,32,y+5,14,104,on?T_CREAM:T_MUTED,l);
    su_track(d,166,y,440,c,n,10,hue?zone_hue(v,p==WP_GHUE?3:(p-WP_TINT)/2)*1000/360:su_ppos(v,p),su_centre(p)&&!hue,on);
    su_rgt(d,688,y+5,16,on?T_GOLD:T_CREAM,val?val:su_text(v,p,b));
    hit_add(8,y-14,140,28,HIT_CTL,i,-1,-1,0,0,0);
    su_bar_hit(166,y,440,i,-1,hue?0:ws_lo(p),hue?36:ws_hi(p));      /* a hue: 10 degrees a step (sk_value) */
}
/* Columns of values off a middle line, the one picked in the accent */
static void su_cols(struct display_list *d,int x,int w,int n,const signed char *v,int lim,const unsigned *c,const char *const *nm,int y0,int half,int bw)
{
    int st=half*10/lim;
    su_box(d,x,y0,w,1,0,T_LINE,255);
    for(int k=0;k<n;k++){
        int cx=x+w*(2*k+1)/(2*n),on=su.hot&&k==su.pick,q=v[k]>lim?lim:v[k]<-lim?-lim:v[k],a=q>0?-q*st/10:0,b=q<0?-q*st/10:0,cw=w/n-2;
        if(on){su_box(d,cx-cw/2,y0-half-8,cw,2*half+(nm?46:32),SU_R,T_RAISED,255);su_edge(d,cx-cw/2,y0-half-8,cw,2*half+(nm?46:32),SU_R,T_CREAM,10);}
        su_box(d,cx-1,y0-half,2,2*half,0,T_LINE,255);
        if(on)su_box(d,cx-bw/2-3,y0+a-7,bw+6,b-a+14,7,T_GOLD,255);
        su_box(d,cx-bw/2,y0+a-4,bw,b-a+8,4,c[k],255);
        su_mid(d,cx,y0+half+17,nm?16:14,cw,on?T_GOLD:v[k]?T_CREAM:T_DIM,su_num(v[k]));
        if(nm)su_mid(d,cx,y0+half+34,14,cw,on?T_CREAM:T_MUTED,nm[k]);
        hit_add(cx-cw/2-1,y0-half-8,cw+2,2*half+46,HIT_SECTOR,k,-1,-1,0,0,0);
    }
}
static void su_chip(struct display_list *d,int x,int y,int w,int h,const char *s,int on,int hot,unsigned dot,int off)
{
    unsigned c=off?T_DIM:on?T_CREAM:T_MUTED;
    su_box(d,x,y,w,h,8,on&&hot?T_RAISED:T_SURFACE,255);
    if(on)su_edge(d,x,y,w,h,8,hot?T_CREAM:T_MUTED,hot?10:5);
    if(dot){st_dot(d,x+15,y+h/2,6,dot);su_txt(d,x+27,y+h/2+5,14,w-33,c,s);}
    else su_mid(d,x+w/2,y+h/2+5,14,w-10,c,s);
}
/* A row of n chips from x to 692, the ones about `sel` when they do not all fit */
static void su_chip_row(struct display_list *d,int row,int y,int h,const char *const *n,const unsigned *c,int k,int sel,int hot)
{
    int x=152,first=0,w=0;
    for(int i=0;i<k;i++)w+=display_advance(14,n[i])+(c?50:36);
    if(w>548)for(first=sel;first>0;first--){   /* as many before the one set as fit with it and the next */
        int t=0;
        for(int i=first-1;i<=sel+1&&i<k;i++)t+=display_advance(14,n[i])+(c?50:36);
        if(t>530)break;
    }
    if(first<0||sel<0)first=0;
    if(first>0)st_tri(d,144,y+h/2,5,3,T_MUTED);
    for(int i=first;i<k;i++){
        int cw=display_advance(14,n[i])+(c?42:28);
        if(x+cw>692){st_tri(d,(x>692?692:x)+8,y+h/2,5,1,T_MUTED);break;}
        su_chip(d,x,y,cw,h,n[i],i==sel,hot,c?c[i]:0,0);
        hit_add(x-4,y-3,cw+8,h+6,HIT_ITEM,i,-1,row,0,0,0);
        x+=cw+8;
    }
}

/* ---- the looks ---- */
/* A look's shape: its twelve colours as bars off a middle line, up with saturation, in the colours it gives */
static void su_shape(struct display_list *d,const struct recipe *r,int x,int y,int w,int h,int bw)
{
    int top=ws_hi(WP_SAT),room=h/2-3;      /* the strongest colour stays in its box (D337) */
    for(int k=0;k<12;k++){
        int cx=x+w*(2*k+1)/24,v=r->look.sat[k],a=v>0?-v*room/top:0,b=v<0?-v*room/top:0;
        su_box(d,cx-bw/2,y+h/2+a-3,bw,b-a+6,bw>5?3:2,sector_rgb(r,k,0,0,0),255);
    }
}
static void su_mono_shape(struct display_list *d,const struct mono_look *m,int x,int y,int w,int h)
{
    static const unsigned tint[5]={0xe6e8ecu,0xe0bf92u,0xa8c4f0u,0xccb0e8u,0xb0dcbcu};
    unsigned c=tint[strip_at(m->v[MC_TONING],5)];
    for(int k=0;k<6;k++)su_box(d,x+k*w/6,y,(k+1)*w/6-k*w/6,h,0,mixc(0x14161au,c,k*200),255);
    if(m->v[MC_FILTER])filter_dot(d,x+w/6,y+h/2,m->v[MC_FILTER],h>40?6:4);
}
/* D111: a film as its cassette, the band in the film's colour, and its leader, out to w */
static void su_film(struct display_list *d,const struct film *f,int x,int y,int w,int h,int on)
{
    int cw=h*2/3,ly=y+h/6,lh=h*2/3,step=h>46?11:13,hole=h>46?4:3;
    unsigned c=on?f->rgb:mixc(T_SURFACE,f->rgb,700);
    if(w>cw+8){                             /* the leader first: it comes out of the cassette's lip */
        su_box(d,x+cw-2,ly,w-cw+2,lh,2,f->mono?0x55585eu:0x5b4134u,255);
        for(int i=x+cw+6;i+hole<x+w;i+=step){
            su_box(d,i,ly+3,hole,hole,0,T_BG,0xd0);su_box(d,i,ly+lh-3-hole,hole,hole,0,T_BG,0xd0);
        }
    }
    su_box(d,x+cw/3,y,cw/3,h,1,0x7c8088u,255);                 /* the spool's ends */
    su_box(d,x,y+3,cw,h-6,3,0x1b1c20u,255);
    su_box(d,x,y+h/4,cw,h/2,0,c,255);
    su_box(d,x+3,y+h/2-1,cw-6,2,0,0x1b1c20u,0xb0);
}
/* What a recipe starts from, before its name (D431): a film's cassette in its colour, the cube of a film that came with a recipe. 0 none */
enum { NM_NONE, NM_FILM, NM_LUT };
static int su_tag(const struct recipe *r){u32 id=film_id_get(r->x+RX_FILM);return !id?NM_NONE:film_carried_find(id)?NM_LUT:NM_FILM;}
static int su_mark_w(int t,int h){return t==NM_LUT?h+7:t?h*2/3+7:0;}
static void su_mark_of(struct display_list *d,const struct studio_style *s,const struct recipe *r,int x,int y,int h)
{
    int t=su_tag(r);
    if(t==NM_LUT){
        int a[]={x+h/2,y,x+h,y+h/4,x+h,y+h*3/4,x+h/2,y+h,x,y+h*3/4,x,y+h/4,x+h/2,y},b[]={x,y+h/4,x+h/2,y+h/2,x+h,y+h/4};
        st_polyline(d,a,7,7,0x8fd0c8u);st_polyline(d,b,3,7,0x8fd0c8u);st_line(d,x+h/2,y+h/2,x+h/2,y+h,7,0x8fd0c8u);
    }else if(t==NM_FILM){
        const struct film *f=s->film?s->film(r):0;int w=h*2/3;
        su_box(d,x,y+1,w,h-2,3,0x858a94u,255);su_box(d,x,y+h/4+1,w,h/2-1,0,f?f->rgb:0x5a5c62u,255);
    }
}
/* ---- the groups and the films in the lists (struct nav_view) ---- */
static int su_state(const struct studio_style *s,int it){return s->nav&&it>=0&&it<s->colour_count?s->nav->state(it):0;}
static int su_in(const struct studio_style *s,int it,int set){return s->nav&&s->nav->in(it,set);}
static int su_changed(const struct studio_style *s,int it){return (su_state(s,it)&3)==2;}
/* A recipe's name with its marks, in the middle of x (or from it, left: 1) */
static void su_named(struct display_list *d,const struct studio_style *s,int it,int x,int y,int cap,int width,unsigned c,int left)
{
    static struct recipe r;
    const char *n=it==LR_NEW||it==LR_NEW_MONO?"New recipe":LR_IS_MODE(it)&&s->nav?s->nav->name(it):lib_name(s,it);
    int got=it>=0&&it<s->colour_count&&s->lib_recipe&&!s->lib_recipe(it,&r),m=got?su_tag(&r):0,ed=su_changed(s,it),h=cap>16?20:16;
    int mw=su_mark_w(m,h),w=su_adv(cap,n,width-mw-(ed?20:0)),all=mw+w+(ed?20:0);
    if(!left)x-=all/2;
    if(m)su_mark_of(d,s,&r,x,y-cap*3/8-h/2+1,h);
    su_txt(d,x+mw,y,cap,w+2,c,n);
    if(ed)su_sized(d,SP_RENAME,x+mw+w+13,y-cap*3/8,50,c);
}
static void su_colour_tile(struct display_list *d,const struct studio_style *s,const struct recipe *r,int own,int x,int y,int w,int h,int on)
{
    int cw=(h-20)*3/4,t[6]={0},lw=w-cw-26;
    static struct recipe full;
    const struct film *f=s->film?s->film(r):0;
    if(f&&!ff_has(f->id)){                  /* no values for it: its cassette */
        su_film(d,f,x+12,y+10,w-26,h-20,on);
        if(own&&on)su_txt(d,x+12+(h-20)*2/3+8,y+h/2+5,14,w-40-(h-20)*2/3,T_CREAM,f->name);
        return;
    }
    ff_shown(r,&full);r=&full;              /* as its sliders show it (D341); the film itself is a mark by the name */
    lib_tone(r,t);
    if(ws_get(r,WP_CSAT)<=RX_SAT_MIN)for(int k=0;k<6;k++)su_box(d,x+10+k*(lw-4)/6,y+10,(k+1)*(lw-4)/6-k*(lw-4)/6,h-20,0,mixc(0x14161au,0xe6e8ecu,k*200),255);      /* no colour: greys */
    else su_shape(d,r,x+8,y+8,lw,h-16,h>70?8:h>46?6:5);
    st_line(d,x+w-cw-10,y+h-10,x+w-12,y+10,3,T_DIM);
    mini_curve(d,x+w-cw-10,y+10,cw-2,h-20,t,on?T_CREAM:T_MUTED);
}
static void su_mono_tile(struct display_list *d,const struct mono_look *m,int x,int y,int w,int h,int on)
{
    int cw=(h-20)*3/4,t[6]={0};
    su_mono_shape(d,m,x+10,y+10,w-cw-30,h-20);mono_tone(m,t);
    st_line(d,x+w-cw-10,y+h-10,x+w-12,y+10,3,T_DIM);
    mini_curve(d,x+w-cw-10,y+10,cw-2,h-20,t,on?T_CREAM:T_MUTED);
}
/* Item it of the library in a box: -1 none, LR_NEW New recipe */
static void su_scene(struct display_list *d,int x,int y,int w,int h,unsigned mode);
static void su_look(struct display_list *d,const struct studio_style *s,int it,int x,int y,int w,int h,int on)
{
    static struct recipe r;
    if(it==LR_NEW||it==LR_NEW_MONO){
        su_box(d,x+w/2-14,y+h/2-1,28,3,1,on?T_CREAM:T_MUTED,255);su_box(d,x+w/2-2,y+h/2-14,3,28,1,on?T_CREAM:T_MUTED,255);
        return;
    }
    if(LR_IS_MODE(it)){unsigned mode;int off;stock_at(s,LR_MODE_INDEX(it),&mode,&off);su_scene(d,x+8,y+8,w-16,h-16,mode);return;}
    if(it<0)return;
    if(it>=s->colour_count){
        const struct mono_look *m=s->lib_mono?s->lib_mono(it-s->colour_count):0;
        if(m)su_mono_tile(d,m,x,y,w,h,on);
    }else if(s->lib_recipe&&!s->lib_recipe(it,&r))su_colour_tile(d,s,&r,it>=s->colour_adds,x,y,w,h,on);
}
static const char *su_item_words(const struct studio_style *s,int it)
{
    static char b[48];
    int n=0,src=s->lib_src?s->lib_src(it):0,mono=it>=s->colour_count,at=mono?it-s->colour_count:it;
    const u8 *fav=mono?s->mono_favs:s->colour_favs;
    int st=su_state(s,it);
    b[0]=0;
    if(st&3){
        ln_put(b,48,&n,st&4?"Came with its film":"OM Kit film");
        if((st&3)==2)ln_put(b,48,&n,", edited");
    }else ln_put(b,48,&n,lib_src_words(src));
    if(!s->nav){if(fav&&fav[at])ln_put(b,48,&n,n?", favourite":"Favourite");}
    else for(int k=0;k<s->nav->gr->sets;k++)if(su_in(s,it,k)){if(n)ln_put(b,48,&n,", ");ln_put(b,48,&n,s->nav->gr->name[k]);}
    if(it==s->applied_item)ln_put(b,48,&n,n?", in use":"In use");
    return b;
}
static const char *su_title(const struct studio_style *s,int it){return it==LR_NEW||it==LR_NEW_MONO?"New recipe":LR_IS_MODE(it)&&s->nav?s->nav->name(it):lib_name(s,it);}
enum { SU_KINDS=4 };
static const char *const su_kinds[SU_KINDS]={"Colour","Mono","Art","Stock"};
#define SU_ACT 422                          /* the first action */
/* The lists, the rear dial's, on a line at y; at its right the front dial's: what can be done with the recipe shown (D336, D337), a
 * sign each that stays where it is, the picked one in a tab with its name over it */
static void su_tabs(struct display_list *d,const struct studio_style *s,int y)
{
    static const char *const t[LIB_TABS_ALL]={"Colour","Mono","Stock","Art","Film","Add recipes"};
    const struct strip_ui *u=&s->strip;
    int state=su_state(s,s->lib_item),back=(state&3)==2;       /* a film or an import that was changed goes back to what it was */
    const char *const n[SO_COUNT]={"New from this","Rename","Groups",back?"Restore":state==1?"Remove":"Delete","Photo","Add recipes","Settings"};
    int x=50,add=s->lib->tab==LT_ADD,o=u->sub==SB_OPTIONS?u->opt:-1,a=0,b=0;      /* Add: no list of the dial's, a turn goes back */
    g_dial_sign(d,18,y-6,0,T_CREAM);
    if(!add&&s->nav){                       /* the groups, a line, then the four lists; as many words as fit round the one shown */
        const struct groups *gr=s->nav->gr;
        int now=s->nav->stop,sets=gr->sets,all=sets+SU_KINDS,from=0,end=u->raw?480:SU_ACT-62,last=now,i;
#define SU_ANY(k) (s->nav->any>>(k)&1)
#define SU_STOP(k) ((k)?(k)<sets?gr->name[k]:su_kinds[(k)-sets]:"")
#define SU_STOP_W(k) ((k)?display_advance(14,SU_STOP(k)):19)
#define SU_STOP_GAP(k) ((k)==sets-1?27:15)
        for(int k=now+1;k<all;k++)if(SU_ANY(k)){last=k;break;}
        for(;from<now;from++){              /* the next one is to be seen too */
            int w=50;
            for(int k=from;k<=last;k++)if(SU_ANY(k))w+=SU_STOP_W(k)+(k<last?SU_STOP_GAP(k):0);
            if(w<=end)break;
        }
        for(i=from;i<all;i++){
            int w=SU_STOP_W(i),on=i==now;
            if(!SU_ANY(i))continue;
            if(x+w>end+4)break;
            if(on){a=x-9;b=x+w+9;if(o<0)su_tab(d,y,a,b,y-25,0);}
            if(i)su_txt(d,x,y-7,14,w+4,on?T_CREAM:T_MUTED,SU_STOP(i));else su_sized(d,SP_FAV,x+9,y-13,62,on?T_CREAM:T_MUTED);
            hit_add(x-8,y-32,w+15,38,HIT_VIEW,i,-1,-1,0,0,0);
            x+=w+SU_STOP_GAP(i);
            if(i==sets-1)su_box(d,x-14,y-20,1,14,0,T_LINE,255);
        }
        for(now=from;now>0&&!SU_ANY(now-1);)now--;
        if(now)st_tri(d,36,y-12,5,3,T_MUTED);
        while(i<all&&!SU_ANY(i))i++;
        if(i<all){st_tri(d,x,y-12,5,1,T_MUTED);hit_add(x-6,y-32,26,38,HIT_VIEW,i,-1,-1,0,0,0);}
        add=-1;
    }
    for(int i=0;i<(add<0?0:add?1:lib_tab_count());i++){         /* by place */
        int k=add?LT_ADD:lib_tab_at(i),w=display_advance(14,t[k]),on=k==s->lib->tab;
        if(on){a=x-9;b=x+w+9;if(o<0)su_tab(d,y,a,b,y-25,0);}
        su_txt(d,x,y-7,14,w+4,on?T_CREAM:T_MUTED,t[k]);
        if(!add)hit_add(x-8,y-32,w+15,38,HIT_VIEW,i,-1,-1,0,0,0);
        x+=w+15;
    }
    if(u->raw){su_use(d,y-7);return;}
    g_dial_sign(d,SU_ACT-44,y-6,1,T_CREAM);
    for(int i=0;i<SO_COUNT;i++){
        int cx=SU_ACT+i*44,ok=u->can>>so_item[i]&1,fav=i+SP_NEW==SP_FAV&&su_in(s,s->lib_item,-1);
        if(i!=o)su_sized(d,i==3&&back?SP_UNDO:SP_NEW+i,cx,y-15,68,!ok?T_DIM:fav?T_GOLD:T_MUTED);
        hit_add(cx-22,y-36,44,42,HIT_ACT,i,-1,-1,0,0,0);
    }
    if(o<0)return;
    int w=display_advance(Z_TEXT,n[o]),cx=SU_ACT+o*44,ok=u->can>>so_item[o]&1;
    su_tab(d,y,cx-22,cx+22,y-36,1);
    su_mid(d,su_keep(cx,w+2),y-43,Z_TEXT,w+4,ok?T_CREAM:T_MUTED,n[o]);su_sized(d,o==3&&back?SP_UNDO:SP_NEW+o,cx,y-15,74,!ok?T_MUTED:o+SP_NEW==SP_FAV&&su_in(s,s->lib_item,-1)?T_GOLD:T_CREAM);
}
static const char *su_explain(const struct studio_style *s,int g,const char *name);
static const char *su_of(const struct studio_style *s);
extern const signed char so_item[SO_COUNT];
/* The lists' shade and their line; over it a message, why an action cannot be done now, or what is special about the one shown */
#define SU_LISTS 285                        /* the line the lists stand on */
static void su_list_top(struct display_list *d,const struct studio_style *s,const char *say,unsigned c)
{
    const struct strip_ui *u=&s->strip;
    int act=u->sub==SB_OPTIONS&&u->opt>=0;
    if(act)say=u->can>>so_item[u->opt]&1?0:su_explain(s,so_item[u->opt],su_of(s));
    if(act)c=T_MUTED;
    if(s->message){say=s->message;c=su_said(say);}
    su_scrim(d,say?act?204:236:act?230:258);
    if(say)su_txt(d,28,act?216:249,14,664,c,say);
    su_tabs(d,s,SU_LISTS);
}
static const struct su_key su_card_keys[3]={{OMK_KEY_DOWN,0,"Edit",2},{OMK_KEY_INFO,"INFO","Close",-1},{OMK_KEY_OK,"OK","Shoot",-1}},
    su_back_key={OMK_KEY_MENU,"MENU","Back",-1};
static void su_list_fold(struct display_list *d,const char *name,unsigned c,const char *ok)
{
    su_scrim_fold(d);
    st_tri(d,34,458,6,3,T_CREAM);su_txt(d,48,464,Z_PICK,380,c,name);st_tri(d,62+su_adv(Z_PICK,name,380),458,6,1,T_CREAM);if(ok)su_ok(d,464,ok);else su_use(d,464);
}
/* The tab round the one shown, and under it the tools: its foot says what Down does */
static void su_pick_tab(struct display_list *d,const struct studio_style *s,int a,int b,const char *down)
{
    int on=s->strip.sub!=SB_OPTIONS;
    su_tab(d,434,a,b,299,on);su_way(d,(a+b)/2,424,14,down,2,on?T_CREAM:T_MUTED);
}
static void su_pick_hits(int a,int b){hit_add(a,415,b-a,27,HIT_KEY,OMK_KEY_DOWN,-1,-1,0,0,0);}       /* over the cards: the word is its key */
static void su_looks(struct display_list *d,const struct studio_style *s)
{
    static const short px[5]={0,78,262,484,656},pw[5]={64,158,196,158,64};
    static struct recipe r_;
    const struct lib_list *l=s->lib;
    int it=s->lib_item,at=l?lib_find(l,it):-1,new=it==LR_NEW||it==LR_NEW_MONO,mono=s->strip.kind==SK_MONO;
    if(at<0)return;
    if(s->strip.fold){su_list_fold(d,su_title(s,it),T_CREAM,s->strip.raw?0:"Shoot");return;}
    unsigned used=d->used;int hits=st_nhits;
    su_list_top(d,s,new?(it==LR_NEW&&!s->no_dest?"Starts from what you see":"Starts neutral"):0,T_MUTED);
    su_pick_tab(d,s,250,470,new?"Start":LR_IS_MODE(it)?"Settings":"Edit");
    for(int i=-2;i<=2;i++){
        int r=at+i,on=!i,bx=px[i+2],bw=pw[i+2],by=on?310:317,bh=on?72:60;
        if(r<0||r>=l->n)continue;
        su_box(d,bx,by,bw,bh,SU_R,on?T_RAISED:T_SURFACE,on?255:i==-2||i==2?0xb0:0xd0);
        if(i>=-1&&i<=1)su_look(d,s,l->row[r],bx,by,bw,bh,on);
        if(l->row[r]>=0&&l->row[r]==s->applied_item){st_dot(d,bx+bw-11,by+11,6,T_BG);st_dot(d,bx+bw-11,by+11,4,T_GOLD);}
        if(on)su_named(d,s,it,360,405,20,206,T_CREAM,0);
        else if(i==-1||i==1)su_named(d,s,l->row[r],bx+79,405,14,150,T_MUTED,0);
        hit_add(bx-4,by-6,bw+8,110,HIT_SECTOR,r,-1,-1,0,0,0);
    }
    su_pick_hits(250,470);
    su_raise(d,used,hits);
    const struct mono_look *m=mono&&!new&&s->lib_mono?s->lib_mono(it-s->colour_count):0;
    int got=!mono&&!new&&s->lib_recipe&&!s->lib_recipe(it,&r_);
    static struct recipe seen;              /* a film's parts as its sliders show them, here as in the tools */
    if(got)ff_shown(&r_,&seen);
    su_below(d,s->strip.kind,su_used(got?&seen:0,m,0));
}
/* What each thing that can be done with a recipe does, or why it cannot be done now */
static const char *su_explain(const struct studio_style *s,int g,const char *name)
{
    static char b[64];
    const struct strip_ui *u=&s->strip;
    int n=0,none=u->kind!=SK_STOCK&&s->page!=ST_LIBRARY&&(u->kind==SK_MONO?s->mono_ui->source:s->ws->src)<0;
    if(g==SI_PHOTO)return s->photo_can?"On a photo from the card, not on Live View.":"This card's OMKit cannot show photos.";
    if(!(u->can>>g&1)){
        if(u->kind==SK_STOCK)return g==SI_UNDO?"Nothing changed since you opened it.":"Not for the camera's own modes.";
        if(g==SI_UNDO)return "Nothing changed since you opened it.";
        if(none)return "Not saved yet: change something first.";
        if((g==SI_RENAME||g==SI_DELETE||g==SI_FAV)&&s->page==ST_LIBRARY&&s->lib&&s->lib->tab>=LT_FILM)return "Not one of your recipes yet: OK adds it.";
        if(su_state(s,s->lib_item)&&g==SI_RENAME)return "A film keeps its name. New from this makes one you can name.";
        if(g==SI_ADD&&s->lib&&s->lib->tab==LT_ADD)return "You are in it: OK adds the one shown.";
        if(s->lib_item<0&&g!=SI_ADD)return "Not for a new recipe.";
        return "RECIPES.TXT on this card is read only.";
    }
    switch(g){
    case SI_NEW:b[0]=0;ln_put(b,64,&n,"A copy to edit. ");ln_put(b,64,&n,name);ln_put(b,64,&n," is not changed.");return b;
    case SI_COPY:return "Bring one tool in from another recipe.";
    case SI_UNDO:return "Back to how it was when you opened it.";
    case SI_RECIPE:return "Its colours, curve and settings on one screen.";
    case SI_FAV:return "Favourites, or a group you name. It stays in this list too.";
    case SI_RENAME:return "Give it another name.";
    case SI_ADD:return "The starters, and looks from an OM-3 or E-P7 card.";
    case SI_DELETE:{int st=su_state(s,s->lib_item);return (st&3)==2?"Back to how it came. Asks first.":st==1?"Takes this film off the lists. Asks first.":"Takes it out of your recipes. Asks first.";}
    default:return "The profiles recipes go to, and Studio's colours.";
    }
}
const signed char so_item[SO_COUNT]={SI_NEW,SI_RENAME,SI_FAV,SI_DELETE,SI_PHOTO,SI_ADD,SI_SETTINGS};     /* their signs: SP_NEW and on */
static const char *su_edited(const struct studio_style *s);
/* The name of what the lists are on, or what is in the tools */
static const char *su_of(const struct studio_style *s)
{
    unsigned mode;int off;
    if(s->strip.kind==SK_STOCK)return stock_at(s,LR_MODE_INDEX(s->lib_item),&mode,&off);
    return s->page==ST_LIBRARY?su_title(s,s->lib_item):su_edited(s);
}
/* A saved photo in place of Live View (D118), looked at as in Play (D380): the photos one by one over the whole screen, and at
 * the foot its name and what it is looked at as. A line more only when asked for (INFO) or needed */
static void su_photo(struct display_list *d,const struct studio_style *s)
{
    static const char *const n[3]={"Live View","Photo","Close-up"};
    const char *say=s->message?s->message:s->photo_say;
    int x=28,w=su_adv(14,s->photo_name?s->photo_name:"",170);
    g_panel_end=480;                        /* touch: what is above is the picture */
    hit_add(0,0,SU_W,424,HIT_PICTURE,0,-1,-1,0,0,0);
    if(say){su_box(d,0,404,SU_W,28,0,T_BG,0xb0);su_mid(d,360,423,14,664,s->message?su_said(say):T_CREAM,say);}
    su_box(d,0,432,SU_W,48,0,T_BG,0xdc);
    su_key(d,&x,&su_back_key);
    if(s->photo_name)su_txt(d,262-w/2,461,14,170,T_CREAM,s->photo_name);
    g_dial_sign(d,262-w/2-34,462,1,T_CREAM);
    for(int i=0;i<3;i++){
        x=386+i*104;
        su_chip(d,x,438,98,36,n[i],i==s->photo_view,1,0,i==2&&!s->photo_close);
        hit_add(x-3,432,104,48,HIT_ITEM,i,-1,-1,0,0,0);
    }
}
/* In the tools over a photo (D382): the red button makes the photo anew. Dim while the photo has every change */
static void su_update(struct display_list *d,int on)
{
    const char *t="Update preview";
    int w=display_advance(14,t)+34,x=672-w;
    su_box(d,x,12,w,24,8,T_BG,200);
    st_dot(d,x+14,24,6,on?0xe0382eu:T_DIM);
    su_txt(d,x+26,29,14,300,on?T_CREAM:T_MUTED,t);
    hit_add(x-16,0,w+32,48,HIT_KEY,OMK_KEY_REC,-1,-1,0,0,0);
}

/* ---- the camera's own modes ---- */
/* A little landscape as each mode renders it, so that a mode is known by its look: a saturation and a contrast of 100 are
 * the scene's own, then a tint, then what the mode puts over it. An impression, by hand; the picture above is the mode */
enum { SF_NONE, SF_PIN, SF_SOFT, SF_LINE, SF_PART, SF_BAND, SF_GRAIN, SF_FRAME };
struct su_scene_of { unsigned char mode, fx; short sat, con; unsigned tint; short amt; };
static const struct su_scene_of su_scenes[]={
    {7,0,125,115,0,0},{0,0,160,125,0,0},{1,0,100,100,0,0},{2,0,55,90,0,0},{5,0,90,92,0xf0b890u,150},{3,0,0,105,0,0},{6,0,110,105,0,0},
    {20,0,95,90,0xf4c8a8u,220},{28,0,90,105,0x2f8f9fu,330},{21,0,130,105,0xc06fb0u,120},
    {29,0,240,150,0,0},{30,0,240,130,0x20102au,160},{9,SF_SOFT,85,85,0,0},{31,0,60,65,0xf2f4f0u,330},{32,0,55,65,0xf4ecc8u,360},
    {11,0,80,60,0xb8b8b0u,200},{33,SF_GRAIN,0,190,0,0},{34,SF_GRAIN,0,150,0,0},{35,SF_PIN,110,115,0,0},{36,SF_PIN,100,110,0x4f8a6au,170},
    {37,SF_PIN,100,110,0xc08040u,190},{38,SF_BAND,140,120,0,0},{39,SF_BAND,150,130,0,0},{40,0,120,125,0x9fc24au,260},{41,0,120,125,0xc84a7au,240},
    {16,0,0,95,0xb08a5cu,420},{42,0,45,170,0x3a3450u,200},{43,0,0,190,0,0},{44,SF_LINE,30,190,0xffffffu,150},{45,SF_LINE,90,150,0xffffffu,150},
    {46,SF_SOFT,90,70,0xffffffu,300},{47,SF_SOFT,60,70,0xffffffu,400},{48,0,80,85,0xd0a060u,260},{49,0,75,85,0x70a090u,240},{50,0,65,80,0xb890a0u,250},
    {51,SF_PART,0,100,0,0},{52,SF_PART,0,120,0,0},{53,SF_PART,30,100,0,0},{61,0,40,160,0,0},{62,0,30,140,0x90a0a0u,180},
    {63,SF_FRAME,85,90,0xd8c08au,170},
};
static unsigned su_graded(unsigned c,const struct su_scene_of *s)
{
    int l=((int)(c>>16&255)*30+(int)(c>>8&255)*59+(int)(c&255)*11)/100;
    unsigned o=0;
    for(int i=0;i<3;i++){
        int v=l+((int)(c>>(16-8*i)&255)-l)*s->sat/100;
        v=128+(v-128)*s->con/100;
        o=o<<8|(unsigned)(v<0?0:v>255?255:v);
    }
    return s->amt?mixc(o,s->tint,s->amt):o;
}
static void su_fill(struct display_list *d,const int *p,int n,unsigned c)    /* a shape of n corners */
{
    static unsigned char ops[12];
    static short xy[24];
    for(int i=0;i<n&&i<12;i++){ops[i]=i?4:2;xy[2*i]=(short)(4*p[2*i]);xy[2*i+1]=(short)(4*(480-p[2*i+1]));}
    display_path(d,ops,xy,(u32)n,(u32)n,rgba(c),0);
}
static void su_scene(struct display_list *d,int x,int y,int w,int h,unsigned mode)
{
    const struct su_scene_of *s=su_scenes+2;            /* a mode not in the table: Natural */
    for(u32 i=0;i<sizeof(su_scenes)/sizeof(su_scenes[0]);i++)if(su_scenes[i].mode==mode)s=su_scenes+i;
    unsigned hi=su_graded(0x3f86d8u,s),lo=su_graded(0xb4d6f0u,s);
    int sky=h*62/100;
    const int hills[]={x,y+sky,x,y+h*44/100,x+w*16/100,y+h*30/100,x+w*30/100,y+h*43/100,x+w*45/100,y+h*24/100,x+w*66/100,y+h*46/100,x+w*82/100,y+h*37/100,x+w,y+h*50/100,x+w,y+sky};
    const int wood[]={x,y+h,x,y+h*74/100,x+w*30/100,y+h*68/100,x+w*62/100,y+h*82/100,x+w,y+h*76/100,x+w,y+h};
    int bx=x+w*60/100,by=y+h*52/100,bw=w*17/100;
    const int roof[]={bx-3,by,bx+bw/2,by-h*13/100,bx+bw+3,by};
    for(int i=0;i<7;i++)su_box(d,x,y+sky*i/7,w,sky*(i+1)/7-sky*i/7,0,mixc(hi,lo,i*160),255);
    st_dot(d,x+w*73/100,y+h*25/100,h/9,su_graded(0xffe08au,s));
    su_fill(d,hills,9,su_graded(0x6a86a8u,s));
    su_box(d,x,y+sky,w,h-sky,0,su_graded(0x5c9a3eu,s),255);
    su_fill(d,wood,6,su_graded(0x2f5a2cu,s));
    su_box(d,bx,by,bw,h*20/100,0,su_graded(0xf2ead8u,s),255);
    su_fill(d,roof,3,s->fx==SF_PART?0xe0382cu:su_graded(0xe0442eu,s));
    switch(s->fx){
    case SF_PIN:for(int k=1;k<=4;k++){int a=w*k/13,b=h*k/12;su_box(d,x,y,w,b,0,0,0x58);su_box(d,x,y+h-b,w,b,0,0,0x58);su_box(d,x,y,a,h,0,0,0x58);su_box(d,x+w-a,y,a,h,0,0,0x58);}break;
    case SF_SOFT:st_circle(d,x+w*73/100,y+h*25/100,h/5,0xffffffu<<8|0x60u,0);su_box(d,x,y,w,h,0,0xffffffu,0x48);break;
    case SF_BAND:su_box(d,x,y,w,h/5,0,0xffffffu,0x50);su_box(d,x,y+h*4/5,w,h/5,0,0xffffffu,0x50);break;
    case SF_GRAIN:{unsigned q=7;for(int i=0;i<16;i++){q=q*1103515245u+12345u;int a=(int)((q>>8)%(unsigned)(w-4));q=q*1103515245u+12345u;su_box(d,x+a,y+(int)((q>>8)%(unsigned)(h-4)),3,3,0,i&1?0xffffffu:0,0x90);}break;}
    case SF_FRAME:su_edge(d,x,y,w,h,0,0xf4efe2u,28);break;
    case SF_LINE:st_polyline(d,hills+2,7,8,0x101010u);st_line(d,x,y+sky,x+w,y+sky,8,0x101010u);break;
    default:break;
    }
}
/* Camera and Art: one line each, an ART filter's variants one after another */
static void su_modes(struct display_list *d,const struct studio_style *s)
{
    static const short px[5]={18,144,285,460,586};
    const struct lib_list *l=s->lib;
    int at=l?lib_find(l,s->lib_item):-1,offered=1;
    unsigned mode;
    const char *name;
    if(at<0)return;
    name=stock_at(s,LR_MODE_INDEX(s->lib_item),&mode,&offered);
    if(s->strip.fold){su_list_fold(d,name,offered?T_CREAM:T_DIM,"Shoot");return;}
    unsigned used=d->used;int hits=st_nhits;
    su_list_top(d,s,offered?0:"Not in this shooting mode",T_ALERT);
    su_pick_tab(d,s,271,449,"Settings");
    for(int i=-2;i<=2;i++){
        int r=at+i,on=!i,x=px[i+2],w=on?150:116,h=on?72:58,y=on?312:319,off;
        if(r<0||r>=l->n)continue;
        name=stock_at(s,LR_MODE_INDEX(l->row[r]),&mode,&off);
        su_scene(d,x,y,w,h,mode);
        if(!on||!off)su_box(d,x,y,w,h,0,T_BG,off?0x58:0xa8);
        if(on)su_mid(d,360,405,20,164,off?T_CREAM:T_MUTED,name);else su_mid(d,x+w/2,405,14,114,off?T_MUTED:T_DIM,name);
        hit_add(x-4,y-6,w+8,102,HIT_SECTOR,r,-1,-1,0,0,0);
    }
    if(at>2)st_tri(d,9,348,5,3,T_MUTED);
    if(at+3<l->n)st_tri(d,711,348,5,1,T_MUTED);
    su_pick_hits(271,449);
    su_raise(d,used,hits);
    su_below(d,SK_STOCK,0);
}
/* A stock mode's own settings: cards when it has sliders, else a row of choices each */
static void su_stock_ed(struct display_list *d,const struct studio_style *s)
{
    const struct se_view *e=s->stock_ed;
    int slider=0,fold=s->strip.fold,y=fold?464:304;
    for(int i=0;i<e->n;i++)slider|=!e->steps[i];
    if(fold)su_scrim_fold(d);else su_scrim(d,278);
    su_head(d,s,y,fold?e->title:"Settings",e->name[e->sel],!slider,slider?e->value[e->sel]:0);
    if(!slider&&su.hot)su_rgt(d,692,y,20,T_CREAM,e->value[e->sel]);
    if(fold)return;
    if(slider){
        int w=(664-8*(e->n-1))/e->n;
        for(int i=0;i<e->n;i++){
            int x=28+i*(w+8),on=su.hot&&i==e->sel,k=e->steps[i]?e->steps[i]:5,at=e->steps[i]?e->at[i]:e->pos[i]/250;
            su_box(d,x,322,w,96,8,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,x,322,w,96,8,T_CREAM,10);
            su_mid(d,x+w/2,345,14,w-10,on?T_CREAM:T_MUTED,e->name[i]);
            int cw=(w-20-(k-1)*4)/k;
            for(int q=0;q<k;q++)su_box(d,x+10+q*(cw+4),362,cw,10,3,q==at?(on?T_GOLD:T_CREAM):T_LINE,255);
            su_mid(d,x+w/2,402,16,w-10,on?T_GOLD:T_CREAM,e->value[i]);
            hit_add(x-4,322,w+8,96,HIT_SECTOR,i,-1,-1,0,0,0);
        }
        return;
    }
    static const char *rn[SE_ROWS];
    for(int i=0;i<e->n;i++)rn[i]=e->name[i];
    su.row=e->sel;
    int dy=e->n>1?33:40,y0=e->n>1?342:360;
    su_rows(d,rn,e->n,y0,dy);
    for(int i=0;i<e->n&&i<3;i++)
        su_chip_row(d,i,y0-20+i*dy,28,e->choice[i],e->dots[i],e->steps[i],e->at[i],su.hot&&i==e->sel);
}

/* ---- the colour tools ---- */
static const char *const su_hsl_rows[3]={"Hue","Saturation","Lightness"};
static void su_disc(struct display_list *d,int cx,int cy,int r,int on);
/* HSL's wheel (D104): each colour a point, round its hue and out its saturation, as far as the recipe moves it from its own
 * place on the ring */
static void su_hsl_point(const struct recipe *v,int k,int r,int moved,int *x,int *y)
{
    int m=sector_hue[k]+(moved?4*ws_get(v,WP_HUE+k):0)-90,q=(r-STRIP_WHEEL_IN)*((moved?ws_get(v,WP_SAT+k):0)+10)/17;
    *x+=q*mcos(m)/1000;*y+=q*isin(m)/1000;
}
int strip_hsl_near(const struct st_hit *h,const struct recipe *v,int x,int y)
{
    int best=h->idx,far=19*19;
    for(int i=0;i<12;i++){
        int px=h->x,py=h->y,q;
        su_hsl_point(v,i,h->w,1,&px,&py);q=(px-x)*(px-x)+(py-y)*(py-y);
        if(q<far){far=q;best=i;}
    }
    return best;
}
int strip_hsl_at(const struct st_hit *h,int x,int y,int k,int *hue)
{
    int g=sector_hue[k]/10,far=strip_wheel_at(h,x,y,&g),by=g*10-sector_hue[k];
    if(by>180)by-=360;else if(by<-180)by+=360;
    *hue=strip_at(by/4+7,15)-7;
    return strip_at(far*17/10-3,15)-7;
}
static void su_hsl_wheel(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static char b[2][16];
    const int cx=360,cy=302,r=84;
    int k=su.pick,q=(su.row?WP_LIGHT:WP_SAT)+k,hue=sector_hue[k];
    unsigned a[24];
    su_scrim(d,180);
    su_head2(d,s,206,"HSL",ws_sectors[k],"Hue",su_text(v,WP_HUE+k,b[0]),su_hsl_rows[su.row?2:1],su_text(v,q,b[1]));
    su_disc(d,cx,cy,r,1);st_circle(d,cx,cy,r+1,(su.hot?T_CREAM:T_LINE)<<8|255u,8);
    st_circle(d,cx,cy,(r-STRIP_WHEEL_IN)*10/17,T_BG<<8|0x90u,5);      /* where the colours stand unchanged */
    int n=st_nhits;
    hit_add(cx-r-8,cy-r-4,2*r+16,2*r+8,HIT_WHEEL,k,-1,k,cx,r,0);
    if(st_nhits>n)st_hits[n].a.y=cy;
    for(int j=1;j<=12;j++){
        int i=(k+j)%12,on=j==12,x=cx,y=cy,x0=cx,y0=cy;
        su_hsl_point(v,i,r,1,&x,&y);
        if(on){su_hsl_point(v,i,r,0,&x0,&y0);if(x!=x0||y!=y0)st_line(d,x0,y0,x,y,8,T_CREAM);}
        st_dot(d,x,y,on?14:8,T_BG);st_dot(d,x,y,on?12:6,on&&su.hot?T_GOLD:T_CREAM);st_dot(d,x,y,on?8:4,sector_rgb(v,i,0,0,0));
        n=st_nhits;
        if(!on)hit_add(x-13,y-13,26,26,HIT_SECTOR,i,-1,-1,cx,r,0);
        else hit_add(x-16,y-16,32,32,HIT_WHEEL,k,-1,k,cx,r,0);     /* over its neighbours: a finger takes it along */
        if(st_nhits>n)st_hits[n].a.y=cy;
    }
    su_mid(d,140,250,14,180,T_MUTED,"Before");su_box(d,60,262,160,80,10,sector_before(k),255);
    su_mid(d,580,250,14,180,T_MUTED,"After");su_box(d,500,262,160,80,10,sector_rgb(v,k,0,0,0),255);
    su_ramp(a,24,hsl(hue,60,22),hsl(hue,62,52),hsl(hue,62,80));
    su_under_wheel(d,v,su_hsl_rows[2],WP_LIGHT+k,a,24);
}
static void su_hsl(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static char b[16];
    int k=su.pick,p=strip_colour_param(WT_COLOUR,su.view,su.row,k,v);
    if(su.view==2){su_hsl_wheel(d,s,v);return;}
    su_scrim(d,278);
    su_head(d,s,304,"HSL",ws_sectors[k],0,su_text(v,p,b));
    if(su.view==0){
        for(int i=0;i<12;i++){
            int x=28+i*56;
            if(i==k&&su.hot)su_edge(d,x-4,314,56,30,SU_R,T_CREAM,10);
            su_box(d,x,318,24,22,3,sector_before(i),255);su_box(d,x+24,318,24,22,3,sector_rgb(v,i,0,0,0),255);
            hit_add(x-4,310,56,36,HIT_SECTOR,i,-1,-1,0,0,0);
        }
        unsigned a[SU_SEGS];int h=sector_hue[k];
        su_sweep(a,SU_SEGS,h);su_line(d,v,362,su_hsl_rows[0],0,a,SU_SEGS,WP_HUE+k,0);
        su_ramp(a,SU_SEGS,hsl(h,0,50),hsl(h,50,50),hsl(h,95,50));su_line(d,v,390,su_hsl_rows[1],1,a,SU_SEGS,WP_SAT+k,0);
        su_ramp(a,SU_SEGS,hsl(h,60,22),hsl(h,62,52),hsl(h,62,80));su_line(d,v,418,su_hsl_rows[2],2,a,SU_SEGS,WP_LIGHT+k,0);
    }else if(su.view==1){
        unsigned c[12];signed char q[12];int first=(su.row==0?WP_HUE:su.row==1?WP_SAT:WP_LIGHT);
        su_rows(d,su_hsl_rows,3,344,32);
        for(int i=0;i<12;i++){c[i]=sector_rgb(v,i,0,0,0);q[i]=(signed char)ws_get(v,first+i);}
        su_cols(d,152,540,12,q,ws_hi(first),c,0,362,40,26);
    }
}
/* A line of looks for Base: the one in force a place in, the choices about it, in the order of lib_line_at. first: the first choice (Neutral, what
 * the profile has; None), cur: the one in force */
static void su_look_line(struct display_list *d,const struct studio_style *s,int row,int y,int first,int count,int cur,int mono)
{
    int hot=su.hot&&su.row==row,adds=mono?MONO_PRESETS:s->colour_adds,a;
    if(cur>=0)cur=lib_line_place(cur,adds,count);
    a=cur-1;
    if(a+3>=count)a=count-4;
    if(a<first)a=first;
    for(int i=0;i<4;i++){
        int k=a+i,x=152+i*138,w=i==3?SU_W-x:130,on=k==cur;
        if(k>=count)break;
        su_box(d,x,y,w,46,8,on&&hot?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,x,y,w,46,8,hot?T_CREAM:T_MUTED,hot?10:5);
        if(k<0)su_mid(d,x+w/2,y+28,14,w-10,T_MUTED,row?"None":k==WS_CAPTURE&&!mono?"As it is now":"Neutral");
        else su_look(d,s,(mono?s->colour_count:0)+lib_line_at(k,adds,count),x,y,w,46,on);
        hit_add(x-4,y-2,w+8>SU_W-x+4?SU_W-x+4:w+8,50,HIT_ITEM,k+8,-1,row,0,0,0);     /* + 8: a choice before 0 too */
    }
}
static const char *su_share(int v)
{
    static char b[8];int n=0;
    b[0]=0;
    if(v>=100)ln_put(b,8,&n,"100");else ln_num(b,8,&n,v,0);
    ln_put(b,8,&n," %");
    return b;
}
static void su_base(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static const char *const rn[2]={"Start from","Blend with"},*const rc[2]={"Camera base","Mix in"},
                      *const cam[5]={"Off","Natural","Vivid","Muted","Portrait"};
    static const unsigned dot[5]={0,0x8fae6au,0xd8503au,0x8f9590u,0xd9a07fu};
    const struct ws_draft *w=s->ws;
    static char b[16];
    su_scrim(d,278);
    if(su.view){
        int m=ws_get(v,WP_BASE_MIX),b2=m?1+ws_get(v,WP_BASE2):0;
        su_head(d,s,304,"Base",su.row?cam[strip_at(b2,5)]:rx_base_names[strip_at(ws_get(v,WP_BASE),RXB_COUNT)],0,
                su.row&&m?ws_text(v,WP_BASE_MIX,b):0);
        su_rows(d,rc,2,347,52);
        su_chip_row(d,0,325,34,cam+1,dot+1,4,ws_get(v,WP_BASE),su.hot&&!su.row);
        su_chip_row(d,1,377,34,cam,dot,5,b2,su.hot&&su.row==1);
        return;
    }
    int on=w->blend!=WS_OFF;
    su_head(d,s,304,"Base",su.row?(on?s->ws_blend:"None"):s->ws_base,0,su.row&&on?su_share(w->share):0);
    su_rows(d,rn,2,347,52);
    su_look_line(d,s,0,320,s->no_dest?WS_NEUTRAL:WS_CAPTURE,s->colour_count,w->base_src==WS_KEPT?WS_NEUTRAL:w->base_src,0);
    su_look_line(d,s,1,372,-1,s->colour_count,w->blend==WS_KEPT?-9:w->blend,0);
}
/* The grid (D104): the rear dial goes across it, amber and blue, the front one up and down, green and magenta. Down: the mode */
static void su_wb_grid(struct display_list *d,const struct studio_style *s,const struct recipe *v,int mode)
{
    static char b[16];
    const int x=246,y=222,n=8,q=19,w=n*q*3/2,h=n*q;
    int on=su.hot&&!su.row,at=su.hot&&su.row,kelvin=mode==RXW_KELVIN;
    unsigned c[30];
    su_scrim(d,180);
    if(su.row)su_head(d,s,206,"White balance",rx_wb_names[mode],0,kelvin?ws_text(v,WP_KELVIN,b):0);
    else su_head2(d,s,206,"White balance",0,"Amber",su_num(ws_get(v,WP_AB)),"Green",su_num(ws_get(v,WP_GM)));
    for(int j=0;j<n;j++)for(int i=0;i<n;i++){
        unsigned e=mixc(0x4a78e0u,0xe09a38u,i*1000/7),f=mixc(0x46b864u,0xc84cb8u,j*1000/7);
        su_box(d,x+i*q*3/2,y+j*q,q*3/2+(i<n-1),q,0,mixc(e,f,500),255);
    }
    su_box(d,x+w/2-1,y,2,h,0,T_BG,0x80);su_box(d,x,y+h/2-1,w,2,0,T_BG,0x80);su_edge(d,x-1,y-1,w+2,h+2,3,on?T_CREAM:T_LINE,8);
    int px=x+w*su_ppos(v,WP_AB)/1000,py=y+h-h*su_ppos(v,WP_GM)/1000;
    if(on){su_box(d,x,py-1,w,2,0,T_CREAM,0xb0);su_box(d,px-1,y,2,h,0,T_CREAM,0xb0);}
    st_dot(d,px,py,13,T_BG);st_dot(d,px,py,11,on?T_GOLD:T_CREAM);st_dot(d,px,py,6,on?T_CREAM:T_BG);
    su_rgt(d,x-14,y+h/2+5,14,T_MUTED,"Blue");su_txt(d,x+w+14,y+h/2+5,14,90,T_MUTED,"Amber");
    su_mid(d,x+w/2,y+16,14,90,T_BG,"Green");su_mid(d,x+w/2,y+h-7,14,90,T_BG,"Magenta");
    int k=st_nhits;
    hit_add(x-10,y-10,w+20,h+16,HIT_GRID,0,-1,-1,x,w,0);
    if(st_nhits>k)st_hits[k].a.y=y;
    su_box(d,28,386,664,44,8,at?T_RAISED:T_SURFACE,at?255:0xd0);if(at)su_edge(d,28,386,664,44,8,T_CREAM,10);
    st_tri(d,43,403,5,0,at?T_CREAM:T_DIM);st_tri(d,43,414,5,2,T_CREAM);
    su_txt(d,58,413,14,80,at?T_CREAM:T_MUTED,"Mode");
    hit_add(24,384,110,48,HIT_CTL,1,-1,-1,0,0,0);
    for(int m=0;m<RXW_COUNT;m++){
        int mx=154+m*52,sel=m==mode;
        if(sel){su_box(d,mx-22,391,44,34,8,at?T_LINE:T_RAISED,255);su_edge(d,mx-22,391,44,34,8,at?T_CREAM:T_MUTED,at?10:5);}
        wb_sign(d,m,mx,408,sel?T_CREAM:T_MUTED);
        hit_add(mx-26,386,52,46,HIT_ITEM,m,-1,1,0,0,0);
    }
    if(kelvin){
        su_ramp(c,30,0x5f8ff5u,0xf3efe8u,0xffa040u);su_track(d,466,408,130,c,30,12,su_ppos(v,WP_KELVIN),0,at);
        su_bar_hit(466,408,130,1,-1,ws_lo(WP_KELVIN),ws_hi(WP_KELVIN));
        su_rgt(d,682,413,16,at?T_GOLD:T_CREAM,ws_text(v,WP_KELVIN,b));
    }else su_rgt(d,680,413,14,T_MUTED,rx_wb_names[mode]);
}
static void su_wb(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static const char *const rn[2]={"Mode","Tint"};
    static char b[16];
    int mode=strip_at(v->x[RX_WB],RXW_COUNT),p=strip_colour_param(WT_WB,su.view,su.row,su.pick,v);
    if(su.view){su_wb_grid(d,s,v,mode);return;}
    unsigned c[30];
    su_scrim(d,278);
    su_head(d,s,304,"White balance",su.row?(su.pick?"Green - Magenta":"Amber - Blue"):rx_wb_names[mode],0,su_text(v,p,b));
    su_rows(d,rn,2,346,58);
    for(int m=0;m<RXW_COUNT;m++){
        int x=176+m*52,on=m==mode,hot=on&&su.hot&&!su.row;
        if(on){su_box(d,x-22,322,44,36,8,T_RAISED,255);su_edge(d,x-22,322,44,36,8,hot?T_CREAM:T_MUTED,hot?10:5);}
        wb_sign(d,m,x,341,on?T_CREAM:T_MUTED);
        hit_add(x-26,318,52,44,HIT_ITEM,m,-1,0,0,0,0);
    }
    if(mode==RXW_KELVIN){
        su_ramp(c,30,0x5f8ff5u,0xf3efe8u,0xffa040u);su_track(d,484,341,196,c,30,14,su_ppos(v,WP_KELVIN),0,su.hot&&!su.row);
        su_bar_hit(484,341,196,0,-1,ws_lo(WP_KELVIN),ws_hi(WP_KELVIN));
    }else su_txt(d,490,346,14,200,T_DIM,"Kelvin: a number to set");
    for(int i=0;i<2;i++){
        int x=i?436:152,on=su.hot&&su.row&&su.pick==i,q=i?WP_GM:WP_AB;
        if(i)su_ramp(c,20,0xd050c0u,0xb9bec9u,0x4cc070u);else su_ramp(c,20,0x5a8cf0u,0xb9bec9u,0xe8a040u);
        su_txt(d,x,404,14,62,on?T_CREAM:T_MUTED,i?"Green":"Amber");su_track(d,x+70,399,150,c,20,10,su_ppos(v,q),1,on);
        su_rgt(d,i?692:410,404,16,on?T_GOLD:T_CREAM,su_num(ws_get(v,q)));
        su_bar_hit(x+70,399,150,1,i,ws_lo(q),ws_hi(q));
    }
}
/* The curve through five points (np of them marked): t the tone, plus channel ch's own points; faint: the tone under a
 * channel, or the tone with its contrast */
static int su_curve_y(const struct recipe *v,const int t[6],int ch,int x)
{
    int y=curve_at(t,x)+(ch?rgb_off(v,ch,x):0);
    return y<0?0:y>1000?1000:y;
}
static void su_curve_path(struct display_list *d,const struct recipe *v,const int t[6],int ch,int ix,int iy,int iw,int ih,unsigned c,unsigned q)
{
    static unsigned char ops[ST_CURVE_N+1];static short xy[2*(ST_CURVE_N+1)];
    for(int i=0;i<=ST_CURVE_N;i++){
        ops[i]=i?4:2;xy[2*i]=(short)(4*ix+4*iw*i/ST_CURVE_N);
        xy[2*i+1]=(short)(4*(480-iy-ih)+4*ih*su_curve_y(v,t,ch,i*1000/ST_CURVE_N)/1000);
    }
    display_path(d,ops,xy,ST_CURVE_N+1,ST_CURVE_N+1,rgba(c),q);
}
static void su_curve(struct display_list *d,const struct recipe *v,const int tone[6],int ch,int ix,int iw,int sel,unsigned col)
{
    const int iy=282,ih=112;
    int t[6];
    for(int i=0;i<5;i++)t[i]=tone[i];
    t[5]=0;                                 /* the points stay on theirs; contrast is its own line (D76) */
    for(int k=0;k<5;k++)su_box(d,ix+iw*k/4-(k==4),iy,1,ih,0,T_LINE,0xb0);
    st_line(d,ix,iy+ih,ix+iw,iy,3,T_LINE);
    if(ch)su_curve_path(d,v,t,0,ix,iy,iw,ih,T_DIM,7);
    else if(tone[5])su_curve_path(d,v,tone,0,ix,iy,iw,ih,T_GOLD,7);
    if(!ch&&v)for(int k=1;k<WS_CHANNELS;k++)if(rgb_any(v,k))su_curve_path(d,v,t,k,ix,iy,iw,ih,mixc(T_BG,chan_rgb_[k],600),6);
    su_curve_path(d,v,t,ch,ix,iy,iw,ih,col,12);
    for(int k=0;k<5;k++){
        int px=ix+iw*k/4,py=iy+ih-ih*su_curve_y(v,t,ch,250*k)/1000;
        if(su.hot&&k==sel){su_box(d,px-1,py,2,iy+ih-py,0,T_GOLD,255);st_dot(d,px,py,12,T_BG);st_dot(d,px,py,10,T_GOLD);st_dot(d,px,py,5,T_CREAM);}
        else{st_dot(d,px,py,6,T_BG);st_dot(d,px,py,4,T_CREAM);}
    }
}
static void su_contrast(struct display_list *d,int value,int on,int pick)
{
    int y=390-72*(value+2)/4;
    su_box(d,600,282,92,140,8,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,600,282,92,140,8,T_CREAM,8);
    su_mid(d,646,304,14,84,on?T_CREAM:T_MUTED,"Contrast");su_box(d,645,318,2,72,0,T_LINE,255);
    st_dot(d,646,y,on?11:8,on?T_GOLD:T_CREAM);
    su_mid(d,646,412,16,80,on?T_GOLD:T_CREAM,su_num(value));
    int k=st_nhits;
    hit_add(600,282,92,140,HIT_BAR,0,-1,pick,318,72,-1);
    if(st_nhits>k){st_hits[k].a.lo=-2;st_hits[k].a.hi=2;}
}
static const char *const su_points[6]={"Black","Shadows","Midtones","Highlights","White","Contrast"};
static void su_tone(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static const char *const rn[4]={"RGB","Red","Green","Blue"};
    static char b[16];
    int ch=su.row,p=strip_colour_param(WT_TONE,su.view,ch,su.pick,v),t[6];
    signed char q[6];
    lib_tone(v,t);
    for(int k=0;k<6;k++)q[k]=(signed char)(ch?(k<5?v->x[RX_RGB+5*(ch-1)+k]:0):t[k]);
    su_scrim(d,236);
    su_head(d,s,262,"Tone curve",su_points[su.pick],0,su_text(v,p,b));
    for(int i=0;i<4;i++){
        int y=304+i*32,on=su.hot&&i==ch;
        if(on){su_box(d,20,y-19,104,27,SU_R,T_RAISED,255);su_box(d,20,y-13,3,15,1,T_CREAM,255);}
        st_dot(d,40,y-5,5,chan_rgb(i));su_txt(d,54,y,14,70,on?T_CREAM:T_MUTED,rn[i]);
        hit_add(8,y-20,120,32,HIT_CTL,i,-1,-1,0,0,0);
    }
    if(su.view){
        static const unsigned grey[6]={0x2a3040u,0x5a6378u,0x8d97aau,0xc0c8d6u,0xf4f6fau,0xb9a4ffu};
        unsigned c[6];
        for(int i=0;i<6;i++)c[i]=ch&&i<5?mixc(grey[i],chan_rgb_[ch],500):grey[i];
        su_cols(d,140,552,ch?5:6,q,RX_RGB_MAX>7?RX_RGB_MAX:7,c,su_points,338,46,36);
        return;
    }
    int iw=ch?500:420;
    su_curve(d,v,t,ch,152,iw,su.pick,chan_rgb(ch));
    for(int k=0;k<5;k++){
        int px=152+iw*k/4;
        su_mid(d,px,415,16,60,su.hot&&k==su.pick?T_GOLD:q[k]?T_CREAM:T_DIM,su_num(q[k]));
        hit_add(px-iw/8,276,iw/4,150,HIT_SECTOR,k,-1,-1,0,0,0);
    }
    if(!ch)su_contrast(d,t[5],su.hot&&su.pick==5,5);
}
static void su_mix(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static const char *const n[3]={"Red","Green","Blue"},*const rn[2]={"Hue","Strength"};static const short hu[3]={0,120,225};
    static char b[16];
    unsigned g[24];
    su_scrim(d,236);
    su_head(d,s,262,su.row?"Channel mix":"Colour",su.row?n[su.pick]:"Saturation",!su.row,su_text(v,strip_colour_param(WT_MIX,0,su.row,su.pick,v),b));
    su_ramp(g,24,0x8d97aau,hsl(20,45,52),hsl(12,95,52));su_line(d,v,290,"Saturation",0,g,24,WP_CSAT,0);
    int nh=st_nhits;
    su.row--;su_rows(d,rn,2,366,40);su.row++;
    for(;nh<st_nhits;nh++)st_hits[nh].a.idx++;
    for(int i=0;i<3;i++){
        int x=152+i*182,on=su.hot&&i==su.pick;
        unsigned a[12];
        su_box(d,x,316,174,108,8,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,x,316,174,108,8,T_CREAM,10);
        st_dot(d,x+16,332,6,hsl(hu[i],70,55));su_txt(d,x+28,337,14,140,on?T_CREAM:T_MUTED,n[i]);
        hit_add(x-4,316,182,108,HIT_SECTOR,i,su.row?su.row:1,-1,0,0,0);
        for(int j=0;j<2;j++){
            int p=WP_MIX+2*i+j,y=362+j*40,hot=on&&su.row==j+1;
            if(j)su_ramp(a,12,hsl(hu[i],0,50),hsl(hu[i],45,50),hsl(hu[i],90,52));else su_sweep(a,12,hu[i]);
            su_track(d,x+16,y,108,a,12,9,su_ppos(v,p),1,hot);su_rgt(d,x+166,y+5,16,hot?T_GOLD:T_CREAM,su_num(ws_get(v,p)));
            su_bar_hit(x+16,y,108,j+1,i,ws_lo(p),ws_hi(p));
        }
    }
}
static const char *const su_zones[6]={"Shadows","Midtones","Highlights","All","Blending","Balance"};
int strip_wheel_at(const struct st_hit *h,int x,int y,int *hue)
{
    int far=0,full=h->w-STRIP_WHEEL_IN;
    if(full<=0)return 0;
    for(int g=0;g<36;g++){                  /* the direction the point is furthest in; how far is the saturation */
        int q=((x-h->x)*mcos(g*10-90)+(y-h->y)*isin(g*10-90));
        if(q>far){far=q;*hue=g;}
    }
    far=(far/100+full/2)/full;
    return far>10?10:far;
}
/* A zone's wheel: round is the hue, out from the grey middle the saturation; on the one picked a line shows the hue, also at none */
static void su_disc(struct display_list *d,int cx,int cy,int r,int on)
{
    int by=on?20:24,rings=on?8:7;           /* the wheels not picked lie dimmed: fewer pieces, for the frame's budget */
    for(int q=0;q<360;q+=by)st_seg(d,cx,cy,0,r,q-100,q-99+by,rgba(hsl(q,84,50)));
    for(int g=rings-1;g>0;g--)st_circle(d,cx,cy,r*g/rings,0x7c8088u<<8|(on?0x48u:0x50u),0);      /* fades to grey */
}
static void su_wheel(struct display_list *d,const struct recipe *v,int z,int cx,int cy,int r,int on)
{
    int h=zone_hue(v,z),sat=zone_sat(v,z),c=mcos(h-90),s=isin(h-90),rr=(r-STRIP_WHEEL_IN)*sat/10,px=cx+rr*c/1000,py=cy+rr*s/1000;
    su_disc(d,cx,cy,r,on);
    if(!on)st_circle(d,cx,cy,r+1,T_BG<<8|0x78u,0);
    st_circle(d,cx,cy,r+1,(on?T_CREAM:T_LINE)<<8|255u,8);
    if(on)st_line(d,cx,cy,cx+(r-2)*c/1000,cy+(r-2)*s/1000,10,T_CREAM);
    st_dot(d,px,py,on?14:9,T_BG);st_dot(d,px,py,on?12:7,on?T_GOLD:T_CREAM);
    st_dot(d,px,py,on?8:5,sat?hsl(h,30+6*sat,50):0x7c8088u);
    int k=st_nhits;
    hit_add(cx-r-8,cy-r-4,2*r+16,2*r+32,HIT_WHEEL,z,-1,z,cx,r,0);
    if(st_nhits>k)st_hits[k].a.y=cy;
}
/* Colour grade as the owner asked for it (D101, D104): four wheels, Left and Right pick one; the rear dial its hue, the front
 * dial its saturation, Down its luminance. INFO: what holds for all zones */
static void su_grade(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static char b[2][16];
    int k=su.pick,p=strip_colour_param(WT_SPLIT,su.view,su.row,k,v);
    unsigned a[24];
    if(su.view){
        su_scrim(d,278);
        su_head(d,s,304,"Colour grade",su_zones[4+su.row],1,su_text(v,p,b[0]));
        su_grey(a,24);su_line(d,v,342,su_zones[4],0,a,24,WP_GBLEND,0);
        su_txt(d,166,370,14,520,T_MUTED,"How softly the zones run into each other");
        su_ramp(a,24,zone_sat(v,0)?hsl(zone_hue(v,0),60,45):0x5a6378u,0x8d97aau,zone_sat(v,2)?hsl(zone_hue(v,2),70,55):0xd8dee8u);
        su_line(d,v,396,su_zones[5],1,a,24,WP_BALANCE,0);
        su_txt(d,166,424,14,520,T_MUTED,"Left: more of the photo is shadows. Right: more is highlights");
        return;
    }
    su_scrim(d,180);
    su_head2(d,s,206,"Grade",su_zones[k],"Hue",su_text(v,strip_rear_param(WT_SPLIT,0,0,k),b[0]),su.row?"Luminance":"Saturation",su_text(v,p,b[1]));
    for(int z=0;z<4;z++){
        int cx=111+z*166,on=su.hot&&z==k;
        su_wheel(d,v,z,cx,290,70,on);
        su_mid(d,cx,382,14,150,on?T_CREAM:T_MUTED,su_zones[z]);
    }
    int h=zone_hue(v,k),c=zone_sat(v,k)*5;
    su_ramp(a,24,hsl(h,c,16),hsl(h,c,48),hsl(h,c,84));
    su_under_wheel(d,v,"Luminance",strip_colour_param(WT_SPLIT,0,1,k,v),a,24);
}
static const char *const su_details[5]={"Sharpness","Grain","Halation","Glow","Clarity"},*const su_parts[3]={"Strength","Radius","Threshold"};
struct su_num { const char *val; short lo,hi,v; };       /* a number: how it is written, its limits, where it stands */
/* Detail (D103, D105): a tile for each effect, dimmed when it is off, and under them what the picked one has, each part with the
 * sign of what changes it: the front dial strength, the rear dial grain's type or the radius, Down the threshold.
 * type: grain's, in words, number at */
static void su_tiles(struct display_list *d,const struct su_num *t,int n,const struct su_num *part,int parts,const char *type,int at)
{
    int w=(664-(n-1)*6)/n;
    for(int i=0;i<n;i++){
        const struct su_num *o=&t[i];
        int x=28+i*(w+6),on=su.hot&&i==su.pick,l=w-24,z=x+12+(o->lo<0?l*-o->lo/(o->hi-o->lo):0),k=x+12+l*(o->v-o->lo)/(o->hi-o->lo);
        su_box(d,x,288,w,84,SU_R,on?T_RAISED:T_SURFACE,on?255:o->v?0xe0:0x90);
        if(on)su_edge(d,x,288,w,84,SU_R,T_CREAM,10);
        su_txt(d,x+12,310,14,l,on||o->v?T_CREAM:T_MUTED,su_details[i]);
        su_txt(d,x+12,343,20,l,o->v?T_CREAM:on?T_MUTED:T_DIM,o->val);
        su_box(d,x+12,356,l,6,3,T_LINE,255);
        if(o->v)su_box(d,k<z?k:z,356,k<z?z-k:k-z,6,3,on?T_GOLD:T_CREAM,255);
        if(o->lo<0)su_box(d,z-1,353,2,12,0,T_MUTED,255);
        hit_add(x-3,282,w+6,96,HIT_SECTOR,i,-1,0,0,0,0);
    }
    int m=parts+(type!=0);
    w=(664-(m-1)*8)/m;
    for(int i=0;i<m;i++){
        int x=28+i*(w+8),front=su.hot&&i==(su.row?2:0),rear=su.hot&&i==1,on=front||rear;
        su_box(d,x,384,w,42,SU_R,on?T_RAISED:T_SURFACE,on?255:0xc0);
        if(front&&su.row)su_edge(d,x,384,w,42,SU_R,T_CREAM,10);
        if(on)g_dial_sign(d,x+10,413,front,T_GOLD);
        else if(su.hot)st_tri(d,x+21,405,6,i?2:0,T_CREAM);     /* a key away: Down to Threshold, Up from it */
        su_txt(d,x+42,m>2?406:410,14,94,on?T_CREAM:T_MUTED,i<parts?su_parts[i]:"Type");
        hit_add(x-3,381,w+6,48,HIT_SECTOR,su.pick,-1,i==2,0,0,0);
        if(i>=parts){                       /* no slider: a name, and an arrow to each side */
            st_tri(d,x+102,405,6,3,at>0?T_CREAM:T_DIM);st_tri(d,x+w-16,405,6,1,at<RX_GRAIN_TYPES-1?T_CREAM:T_DIM);
            su_mid(d,x+(86+w)/2,411,16,w-138,!t[1].v?T_MUTED:on?T_GOLD:T_CREAM,type);
            if(at>0)hit_add(x+80,381,w/2-37,48,HIT_ITEM,at-1,-1,0,0,0,0);
            if(at<RX_GRAIN_TYPES-1)hit_add(x+43+w/2,381,w/2-40,48,HIT_ITEM,at+1,-1,0,0,0,0);
            continue;
        }
        const struct su_num *o=&part[i];
        su_rgt(d,x+w-12,m>2?407:411,16,on?T_GOLD:T_CREAM,o->val);
        int bx=x+(m>2?44:130),l=m>2?w-60:w-(bx-x)-(m>1?76:122),y=m>2?417:405,h=m>2?4:8;     /* three to the line: the slider is under the name */
        int z=bx+(o->lo<0?l*-o->lo/(o->hi-o->lo):0),k=bx+l*(o->v-o->lo)/(o->hi-o->lo),q=m>2?5:on?11:8,hits=st_nhits;
        su_box(d,bx-h/2,y-h/2,l+h,h,h/2,T_LINE,255);
        if(k!=z)su_box(d,k<z?k:z,y-h/2,k<z?z-k:k-z,h,h/2,on?T_GOLD:T_CREAM,255);
        if(o->lo<0)su_box(d,z-1,y-h/2-3,2,h+6,0,T_MUTED,255);
        st_dot(d,k,y,q+2,T_BG);st_dot(d,k,y,q,on?T_GOLD:o->v?T_CREAM:T_MUTED);
        su_bar_hit(bx,y,l,i==2,su.pick,o->lo,o->hi);
        if(i==1&&st_nhits>hits)st_hits[hits].a.p=strip_rear_param(WT_DETAIL,0,0,su.pick);     /* the rear dial's: no row of its own */
    }
}
static void su_detail(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static const signed char P[5]={WP_SHARP,WP_GRAIN,WP_HALATION,WP_GLOW,WP_CLARITY};
    static char b[8][16];
    struct su_num t[5],part[3];
    int n=strip_picks(0,WT_DETAIL,0,0),k=su.pick,parts=k==2||k==3?3:1,ty=strip_at(ws_get(v,WP_GRAIN_TYPE),RX_GRAIN_TYPES);
    for(int i=0;i<n+parts;i++){
        int q=i<n?P[i]:P[k]+i-n;
        struct su_num o={ws_text(v,q,b[i]),(short)ws_lo(q),(short)ws_hi(q),(short)ws_get(v,q)};
        if(i<n)t[i]=o;else part[i-n]=o;
    }
    const char *type=k==1?rx_grain_names[ty]:0;
    su_scrim(d,248);
    if(k>1)su.note="Shows in stills only";
    su_head2(d,s,274,"Detail",su_details[k],type?"":parts>1?su_parts[1]:0,type?type:parts>1?part[1].val:0,su_parts[su.row?2:0],part[su.row?2:0].val);
    su_tiles(d,t,n,part,parts,type,ty);
}
/* Row 0 the effect: the rear dial's choice, the front dial's strength. Row 1 the border (D223), one number: black to the
 * left, white to the right, wider from the middle */
static void su_effects(struct display_list *d,const struct studio_style *s,int e,int border,const char *val)
{
    static const char *const names[WE_COUNT]={"None","Vignette","Pin Hole","White Edge","Shade T+B","Shade L+R","Frame","Soft Focus","Blur T+B","Blur L+R","Star Light"};
    int n=ws_effect_count(),a=e-3;
    if(a>n-7)a=n-7;
    if(a<0)a=0;
    static const char *const rn[1]={"Border"};
    unsigned c[12];
    int row=su.row,hot=su.hot&&row;
    su_scrim(d,238);
    su.note=row?(border?"In Live View and the JPEG":0):e>=WE_PLANNER?"Shows in stills only":0;
    su_head(d,s,264,"Effects",row?"Border":ws_effect_names[strip_at(e,WE_COUNT)],row,val);
    for(int i=0;i<7&&a+i<n;i++){
        int x=28+i*95,k=a+i,on=k==e,q=su.hot&&!row;
        effect_swatch(d,x,284,88,62,k,on,0);
        if(on)su_edge(d,x-3,281,94,68,8,q?T_CREAM:T_MUTED,q?10:5);else su_box(d,x,284,88,62,6,T_BG,0x50);
        su_mid(d,x+44,368,14,86,on?T_CREAM:T_MUTED,names[k]);
        hit_add(x-3,278,95,98,HIT_ITEM,k,-1,0,0,0,0);
    }
    if(a>0)st_tri(d,14,315,6,3,T_MUTED);
    if(a+7<n)st_tri(d,706,315,6,1,T_MUTED);
    su.row--;su_rows(d,rn,1,409,40);su.row++;
    if(st_nhits)st_hits[st_nhits-1].a.idx=1;     /* the name is row 1's */
    su_ramp(c,12,0x101216u,0x5a6378u,0xf4f6fau);
    su_txt(d,158,409,14,50,T_MUTED,"Black");su_txt(d,644,409,14,50,T_MUTED,"White");
    su_track(d,216,404,412,c,12,12,g_pos(border,-RX_BORDER_MAX,RX_BORDER_MAX),1,hot);
    su_bar_hit(216,404,412,1,-1,-RX_BORDER_MAX,RX_BORDER_MAX);
}

/* The recipe's ISO (D230): None, then the camera's own values, nine at a time; either dial */
static void su_iso(struct display_list *d,const struct studio_style *s,int e)
{
    int n=RX_ISO_MAX+1,a=e-4;
    if(a>n-9)a=n-9;
    if(a<0)a=0;
    su_scrim(d,278);
    su.note=e?"Your own comes back after this recipe":"The camera's own stays";
    su_head(d,s,304,"ISO",0,0,rx_iso_name(e));
    su_box(d,28,390,664,1,0,T_LINE,255);
    for(int i=0;i<9&&a+i<n;i++){
        int x=28+i*74,k=a+i,on=k==e;
        if(on){su_box(d,x,340,72,40,8,T_RAISED,255);su_edge(d,x,340,72,40,8,su.hot?T_CREAM:T_MUTED,su.hot?10:5);}
        su_mid(d,x+36,366,on?20:16,66,on?T_CREAM:T_MUTED,rx_iso_name(k));
        su_box(d,x+35,on?384:387,3,on?13:7,1,on?T_GOLD:T_MUTED,255);
        hit_add(x-1,322,74,104,HIT_ITEM,k,-1,0,0,0,0);
    }
    if(a>0)st_tri(d,14,361,6,3,T_MUTED);
    if(a+9<n)st_tri(d,706,361,6,1,T_MUTED);
}

/* ---- the mono tools ---- */
static const char *su_mono_val(const struct mono_look *l,int c)
{
    static char b[8];
    return c<0||c>=MC_COUNT?0:mono_text(c,l->v[c],b);
}
static void su_mono(struct display_list *d,const struct studio_style *s)
{
    static const char *const names[4]={"Shadows","Midtones","Highlights","Contrast"},*const rb[2]={"Start from","Mix with"};
    static const signed char tone[4]={MC_SHADOW,MC_MID,MC_HIGH,MC_CONTRAST},order[9]={0,1,2,3,6,7,8,4,5};
    const struct mono_ui *ui=s->mono_ui;
    const struct mono_look *l=&ui->draft;
    int t=ui->tool,p=strip_mono_param(t,su.view,su.row,su.pick,l),q[6];
    const char *val=su_mono_val(l,p);
    switch(t){
    case MT_BASE:
        su_scrim(d,278);
        su_head(d,s,304,"Base",su.row?s->ws_blend:s->ws_base,0,su.row&&ui->mixb>=0?su_share(ui->share):0);
        su_rows(d,rb,2,347,52);
        su_look_line(d,s,0,320,0,ui->count,ui->base,1);su_look_line(d,s,1,372,-1,ui->count,ui->mixb,1);
        break;
    case MT_FILTER:{
        static const unsigned c[9]={0x8d97aau,0xe8c840u,0xe89040u,0xe0483fu,0xd050b0u,0x4f7fe0u,0x48b8d0u,0x4cb060u,0xa8c840u};
        static const char *const n[9]={"None","Yellow","Orange","Red","Magenta","Blue","Cyan","Green","Yel-Grn"};
        int at=mono_filter_place(l->v[MC_FILTER]);char b[8];
        su_scrim(d,278);
        su_head(d,s,304,"Colour filter",mono_text(MC_FILTER,l->v[MC_FILTER],b),0,val);
        for(int i=0;i<9;i++){
            int cx=65+i*74,on=i==at;
            if(on){if(su.hot)su_box(d,cx-35,318,70,106,SU_R,T_RAISED,255);su_edge(d,cx-35,318,70,106,SU_R,su.hot?T_CREAM:T_MUTED,su.hot?10:5);}
            st_dot(d,cx,358,on?26:21,c[i]);
            if(!i){st_dot(d,cx,358,18,T_BG);st_line(d,cx-13,371,cx+13,345,7,c[0]);}
            else if(on)st_dot(d,cx,358,20,mixc(c[i],0,250));
            su_mid(d,cx,412,14,70,on?T_CREAM:T_MUTED,n[i]);
            hit_add(cx-37,316,74,110,HIT_ITEM,i,-1,0,0,0,0);
        }
        (void)order;
        break;}
    case MT_TONING:{
        static const char *const n[5]={"None","Sepia","Blue","Purple","Green"};
        static const unsigned c[5]={0xeceef2u,0xe6c79cu,0xa8c4f0u,0xccb0e8u,0xb0dcbcu};
        int at=strip_at(l->v[MC_TONING],5);
        su_scrim(d,278);
        su_head(d,s,304,"Toning",n[at],0,0);
        for(int i=0;i<5;i++){
            int x=28+i*134,on=i==at;
            for(int k=0;k<9;k++){int a=x+126*k/9,b=x+126*(k+1)/9;su_box(d,a,328,b-a,58,0,mixc(0x101216u,c[i],(k+1)*1000/9),255);}
            if(on)su_edge(d,x-3,325,132,64,8,su.hot?T_CREAM:T_MUTED,su.hot?10:5);
            su_mid(d,x+63,412,14,120,on?T_CREAM:T_MUTED,n[i]);
            hit_add(x-4,320,134,104,HIT_ITEM,i,-1,0,0,0,0);
        }
        break;}
    case MT_TONE:
        mono_tone(l,q);
        if(su.view){
            static const unsigned c[4]={0x5a6378u,0x8d97aau,0xd8dee8u,0xb9a4ffu};
            signed char v[4];
            for(int i=0;i<4;i++)v[i]=l->v[tone[i]];
            su_scrim(d,264);
            su_head(d,s,290,"Tone curve",names[su.pick],0,val);
            su_cols(d,28,664,4,v,7,c,names,350,38,60);
            break;
        }
        su_scrim(d,236);
        su_head(d,s,262,"Tone curve",names[su.pick],0,val);
        su_curve(d,0,q,0,40,520,su.pick<3?su.pick+1:-1,T_CREAM);
        for(int k=0;k<3;k++){
            char b[24];int n=0,x=40+520*(k+1)/4;
            b[0]=0;ln_put(b,24,&n,names[k]);ln_put(b,24,&n," ");ln_num(b,24,&n,l->v[tone[k]],1);
            su_mid(d,x,415,14,126,su.hot&&k==su.pick?T_GOLD:T_MUTED,b);
            hit_add(x-65,276,130,150,HIT_SECTOR,k,-1,-1,0,0,0);
        }
        su_contrast(d,l->v[MC_CONTRAST],su.hot&&su.pick==3,3);
        break;
    case MT_DETAIL:{
        static char b[5][8];
        struct su_num o[5];
        int n=strip_picks(1,t,0,0);
        for(int i=0;i<n;i++){
            int k=strip_mono_param(t,0,0,i,l),lo,hi;
            mono_range(k,&lo,&hi);
            o[i].val=(i==2||i==3)&&!l->v[k]?"Off":mono_text(k,l->v[k],b[i]);o[i].lo=(short)lo;o[i].hi=(short)hi;o[i].v=(short)l->v[k];
        }
        su_scrim(d,248);
        if(su.pick>1)su.note="Shows in stills only";
        su_head(d,s,274,"Detail",su_details[su.pick],0,o[su.pick].val);
        su_tiles(d,o,n,&o[su.pick],1,0,0);
        break;}
    case MT_ISO:su_iso(d,s,l->v[MC_ISO]);break;
    default:su_effects(d,s,mono_effect(l),l->v[MC_BORDER],val);
    }
}

/* What the recipe is made of: a tile a part with its picture and where it came from; the front dial takes it from another
 * film or recipe, the whole recipe at the first. A finger on the one picked goes into its tool */
static void su_parts_page(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    const struct nav_view *nav=s->nav;
    if(!nav)return;
    int n=nav->src_n,now=nav->from[su.pick],t[6];
    const char *own=s->ws->src<0?"As it is now":"Edited",*w=now<0?own:nav->src_name(now);
    lib_tone(v,t);
    su_scrim(d,248);
    su_head(d,s,274,"From",su_part_names[su.pick],0,0);
    if(su.hot&&!s->message){int k=su_rgt(d,692,274,20,T_GOLD,w);g_dial_sign(d,692-k-31,275,1,T_GOLD);}
    for(int i=0;i<NP_COUNT;i++){
        int x=28+i*111,on=su.hot&&i==su.pick,src=nav->from[i],y=314;
        const char *f=src<0?i||s->ws->src<0?own:"Mixed":nav->src_name(src);
        su_box(d,x,288,109,90,SU_R,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,x,288,109,90,SU_R,T_CREAM,10);
        su_txt(d,x+10,308,14,92,on?T_CREAM:T_MUTED,su_part_names[i]);
        switch(i){
        case NP_ALL:if(su_tag(v))su_mark_of(d,s,v,x+10,y+6,26);else su_sized(d,SP_PARTS,x+22,y+18,80,T_MUTED);break;
        case NP_WB:{
            unsigned c=mixc(0x8d97aau,v->look.wb_ab>0?0xe09a38u:0x4a78e0u,(v->look.wb_ab<0?-v->look.wb_ab:v->look.wb_ab)*140);
            st_circle(d,x+24,y+19,11,c<<8|255u,0);su_txt(d,x+42,y+24,14,62,T_MUTED,rx_wb_names[strip_at(v->x[RX_WB],RXW_COUNT)]);break;}
        case NP_TONE:
            for(int k=3;k>0;k--)if(rgb_any(v,k))su_curve_path(d,v,t,k,x+12,y+2,84,34,chan_rgb_[k],6);
            mini_curve(d,x+12,y+2,84,34,t,T_CREAM);break;
        case NP_COLOUR:
            if(ws_get(v,WP_CSAT)<=RX_SAT_MIN)for(int k=0;k<6;k++)su_box(d,x+10+k*14,y+4,14,30,0,mixc(0x14161au,0xe6e8ecu,k*200),255);
            else su_shape(d,v,x+8,y,92,38,5);
            break;
        case NP_GRADE:for(int k=0;k<3;k++){int q=zone_sat(v,k);st_dot(d,x+22+k*30,y+19,10,q?hsl(zone_hue(v,k),30+6*q,50):T_LINE);}break;
        default:su_sized(d,SP_FINISH,x+22,y+19,90,v->x[RX_GRAIN]||v->v[EV_SHARP]?T_CREAM:T_DIM);
            su_txt(d,x+42,y+24,14,62,T_MUTED,v->x[RX_GRAIN]?"Grain":"");
        }
        su_txt(d,x+10,370,14,94,src<0?T_MUTED:src?T_CREAM:T_DIM,f);
        hit_add(x-1,284,111,98,HIT_SECTOR,i,-1,-1,0,0,0);
    }
    for(int i=1;now<0&&i<NP_COUNT;i++)if(nav->from[i]>0)now=nav->from[i];     /* edited: round what another part is from */
    if(now<0)now=0;
    int a=now-2;
    if(a>n-5)a=n-5;
    if(a<0)a=0;
    for(int i=0;i<5&&a+i<n;i++){
        int x=28+i*134,on=a+i==nav->from[su.pick];
        su_chip(d,x,388,128,38,nav->src_name(a+i),on,0,0,0);
        if(on)su_edge(d,x,388,128,38,8,T_GOLD,8);
        hit_add(x-3,384,134,48,HIT_ITEM,a+i,-1,-1,0,0,0);
    }
    if(a>0)st_tri(d,14,407,6,3,T_MUTED);
    if(a+5<n)st_tri(d,706,407,6,1,T_MUTED);
}

/* ---- what the actions and the row open ---- */
static const char *su_edited(const struct studio_style *s)      /* the recipe in the tools, by name */
{
    if(s->strip.kind==SK_MONO)return s->mono_ui->source>=0&&s->mono_names?s->mono_names[s->mono_ui->source]:"New recipe";
    return s->ws_title;
}
/* What a recipe is, on one screen (D96): its colours, its curve and a line for each other tool. INFO in a list, where the
 * front dial pages through them, or from its actions */
static void su_and_border(char val[40],int *n,int border)       /* the effect's line: the border after it, or alone */
{
    char b[8];
    if(!border)return;
    if(val[0]=='N'&&val[1]=='o'){val[0]=0;*n=0;}else ln_put(val,40,n,", ");
    ln_put(val,40,n,ws_border_text(border,b));ln_put(val,40,n," border");
}
static void su_card(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static const char *const cl[7]={"WB","Colour grade","Grain","Sharpness","Effect","Base","ISO"},
                      *const ml[7]={"Filter","Toning","Grain","Sharpness","Effect","Base","ISO"};
    static struct recipe r;
    static char val[7][40],b[16];
    const struct film *film=0;
    int lib=s->page==ST_LIBRARY,mono=s->strip.kind==SK_MONO,t[6],n[7]={0},x=28;
    const char *name=lib?lib_name(s,s->lib_item):su_edited(s);
    const struct mono_look *l=!mono?0:lib?(s->lib_mono?s->lib_mono(s->lib_item-s->colour_count):0):&s->mono_ui->draft;
    if(mono&&!l)return;
    if(!mono&&lib){static struct recipe seen;if(!s->lib_recipe||s->lib_recipe(s->lib_item,&r))return;ff_shown(&r,&seen);v=&seen;}
    for(int i=0;i<7;i++)val[i][0]=0;
    su_scrim(d,176);
    su_txt(d,x,206,26,320,T_CREAM,name);x+=su_adv(26,name,320)+16;
    if(s->message)su_txt(d,x,205,14,692-x,su_said(s->message),s->message);
    else if(s->lib_src&&s->lib_item>=0&&(lib||(mono?s->mono_ui->source:s->ws->src)>=0))su_txt(d,x,205,14,692-x,T_MUTED,su_item_words(s,s->lib_item));
    if(mono){
        char m[8];
        su_mono_shape(d,l,28,232,270,120);mono_tone(l,t);
        ln_put(val[0],40,&n[0],mono_text(MC_FILTER,l->v[MC_FILTER],m));
        if(l->v[MC_FILTER]){ln_put(val[0],40,&n[0]," ");ln_put(val[0],40,&n[0],mono_text(MC_LEVEL,l->v[MC_LEVEL],m));}
        ln_put(val[1],40,&n[1],mono_text(MC_TONING,l->v[MC_TONING],m));ln_put(val[2],40,&n[2],mono_text(MC_GRAIN,l->v[MC_GRAIN],m));
        ln_put(val[3],40,&n[3],mono_text(MC_SHARP,l->v[MC_SHARP],m));
        ln_put(val[4],40,&n[4],ws_effect_names[mono_effect(l)]);su_and_border(val[4],&n[4],l->v[MC_BORDER]);
        if(!lib){
            ln_put(val[5],40,&n[5],s->ws_base);
            if(s->mono_ui->mixb>=0){ln_put(val[5],40,&n[5]," + ");ln_put(val[5],40,&n[5],s->ws_blend);}
        }
    }else{
        int z=0;
        for(int k=0;k<12;k++){
            int cx=28+270*(2*k+1)/24,q=v->look.sat[k],a=q>0?-q*9:0,e=q<0?-q*9:0;
            su_box(d,cx-9,292+a-4,18,e-a+8,4,sector_rgb(v,k,0,0,0),255);
        }
        lib_tone(v,t);
        ln_put(val[0],40,&n[0],v->x[RX_WB]==RXW_KELVIN?ws_text(v,WP_KELVIN,b):rx_wb_names[strip_at(v->x[RX_WB],RXW_COUNT)]);
        if(v->look.wb_ab||v->look.wb_gm){ln_put(val[0],40,&n[0]," A");ln_num(val[0],40,&n[0],v->look.wb_ab,1);
            ln_put(val[0],40,&n[0]," G");ln_num(val[0],40,&n[0],v->look.wb_gm,1);}
        for(int i=0;i<4;i++)z+=zone_sat(v,i)!=0||ws_get(v,i>2?WP_GGLUM:WP_GLUM+i)!=0;
        if(z){ln_num(val[1],40,&n[1],z,0);ln_put(val[1],40,&n[1],z>1?" zones":" zone");}else ln_put(val[1],40,&n[1],"None");
        if(v->x[RX_GRAIN]){ln_put(val[2],40,&n[2],rx_grain_names[strip_at(v->x[RX_GRAIN_TYPE],RX_GRAIN_TYPES)]);ln_put(val[2],40,&n[2],", ");}
        ln_put(val[2],40,&n[2],ws_text(v,WP_GRAIN,b));
        ln_num(val[3],40,&n[3],v->v[EV_SHARP],1);
        int e=ws_effect(v),p=strip_colour_param(WT_FX,0,0,0,v);
        ln_put(val[4],40,&n[4],ws_effect_names[e]);if(p>=0){ln_put(val[4],40,&n[4]," ");ln_put(val[4],40,&n[4],ws_text(v,p,b));}
        su_and_border(val[4],&n[4],v->x[RX_BORDER]);
        film=s->film?s->film(v):0;
        if(film)ln_put(val[5],40,&n[5],film->name);          /* D111: what it is made on */
        else if(!lib){
            ln_put(val[5],40,&n[5],s->ws_base);
            if(s->ws->blend!=WS_OFF){ln_put(val[5],40,&n[5]," + ");ln_put(val[5],40,&n[5],s->ws_blend);}
        }else{                              /* in a list: the camera's base under it */
            ln_put(val[5],40,&n[5],rx_base_names[strip_at(ws_get(v,WP_BASE),RXB_COUNT)]);
            if(ws_get(v,WP_BASE_MIX)){ln_put(val[5],40,&n[5]," + ");ln_put(val[5],40,&n[5],rx_base_names[strip_at(ws_get(v,WP_BASE2),RXB_COUNT)]);}
        }
    }
    int iso=mono?l->v[MC_ISO]:v->x[RX_ISO];
    if(iso)ln_put(val[6],40,&n[6],rx_iso_name(iso));        /* D230: a line only where the recipe has one */
    su_txt(d,28,372,14,200,T_MUTED,mono?"Tones":"Colours");
    su_box(d,322,232,130,120,6,T_SURFACE,0xd0);mini_curve(d,328,238,118,108,t,T_CREAM);su_txt(d,322,372,14,130,T_MUTED,"Tone curve");
    for(int i=0;i<7;i++){
        const char *q=mono?ml[i]:i==5&&film?"Film":lib&&i==5?"Camera base":cl[i];
        if(!val[i][0])continue;
        int y=246+i*(iso?21:25),room=206-su_adv(14,q,120),w=su_adv(14,val[i],room);     /* all the line has: a blend is two names */
        su_txt(d,476,y,14,120,T_MUTED,q);su_txt(d,692-w,y,14,room,T_CREAM,val[i]);
    }
    if(!lib)return;
    int at=lib_find(s->lib,s->lib_item);
    if(at>0&&(s->lib->row[at-1]>=0||LR_IS_MODE(s->lib->row[at-1]))){st_tri(d,34,409,6,3,T_MUTED);su_txt(d,48,414,14,200,T_MUTED,su_title(s,s->lib->row[at-1]));hit_add(20,392,220,42,HIT_SECTOR,at-1,-1,-1,0,0,0);}
    if(at>=0&&at+1<s->lib->n){st_tri(d,686,409,6,1,T_MUTED);su_rgt(d,674,414,14,T_MUTED,su_title(s,s->lib->row[at+1]));hit_add(480,392,220,42,HIT_SECTOR,at+1,-1,-1,0,0,0);}
    if(s->strip.raw)su_foot(d,(const struct su_key[3]){su_card_keys[0],su_card_keys[1],{OMK_KEY_OK,"OK","Use",-1}},3);
    else su_foot(d,su_card_keys,3);
}
static const char *const su_mono_tools[MT_COUNT]={"Base","Colour filter","Toning","Tone curve","Detail","Effects","ISO"};
static void su_copy(struct display_list *d,const struct studio_style *s)
{
    const struct strip_ui *u=&s->strip;
    int mono=u->kind==SK_MONO,t=u->copy_tool[mono],src=u->copy_src[mono],n=mono?MT_COUNT:WT_COUNT,count=mono?s->mono_ui->count:s->colour_count,adds=mono?MONO_PRESETS:s->colour_adds,a=src-1,x;
    static const char *const rn[2]={"Settings","From"};
    const char *const *tn=mono?su_mono_tools:ws_tool_names,(*names)[13]=mono?s->mono_names:s->colour_names,*from=names[lib_line_at(src,adds,count)];
    su_scrim(d,260);
    if(su.hot){
        su_txt(d,28,286,14,120,T_MUTED,"Copy");x=28+display_advance(14,"Copy")+16;
        if(!u->copy_row){g_dial_sign(d,x,287,0,T_CREAM);x+=30;}
        su_txt(d,x,286,20,170,u->copy_row?T_MUTED:T_CREAM,tn[t]);x+=su_adv(20,tn[t],170)+14;
        su_txt(d,x,286,14,60,T_MUTED,"from");x+=display_advance(14,"from")+14;
        if(u->copy_row){g_dial_sign(d,x,287,0,T_CREAM);x+=30;}
        int right=su_ok(d,285,"Copy");
        su_txt(d,x,286,20,right-x-8,u->copy_row?T_CREAM:T_MUTED,from);
    }
    su.row=u->copy_row;
    su_rows(d,rn,1,325,40);
    for(int i=1;i<n;i++){
        int cx=176+(i-1)*52,on=i==t,hot=on&&su.hot&&!u->copy_row;
        if(on){su_box(d,cx-23,300,46,40,8,T_RAISED,255);su_edge(d,cx-23,300,46,40,8,hot?T_CREAM:T_MUTED,hot?10:5);}
        static const signed char of[MT_COUNT]={WT_BASE,SP_FILTER,SP_TONING,WT_TONE,WT_DETAIL,WT_FX,WT_ISO};
        su_sign(d,of[i%MT_COUNT],cx,320,on?T_CREAM:T_MUTED);
        hit_add(cx-26,298,52,44,HIT_ITEM,i,-1,0,0,0,0);
    }
    su.row--;su_rows(d,rn+1,1,385,60);su.row++;
    if(st_nhits)st_hits[st_nhits-1].a.idx=1;     /* the second name is row 1 */
    if(s->message&&su.hot)su_rgt(d,692,325,14,su_said(s->message),s->message);
    if(a+3>=count)a=count-4;
    if(a<0)a=0;
    for(int i=0;i<4&&a+i<count;i++){
        int bx=152+i*137,k=a+i,on=k==src,hot=on&&su.hot&&u->copy_row;
        su_box(d,bx,348,130,56,SU_R,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,bx,348,130,56,SU_R,hot?T_CREAM:T_MUTED,hot?10:5);
        int at=lib_line_at(k,adds,count);
        su_look(d,s,(mono?s->colour_count:0)+at,bx,348,130,56,on);
        su_mid(d,bx+65,424,14,126,on?T_CREAM:T_MUTED,names[at]);
        hit_add(bx-3,346,137,82,HIT_ITEM,k,-1,1,0,0,0);
    }
}
static void su_settings(struct display_list *d,const struct studio_style *s)
{
    static const char *const rn[3]={"Colour","Mono","Palette"};
    static char w[24];
    int row=strip_at(s->strip.set_row,3),x=28+display_advance(14,"Settings")+18,n=0;
    const char *now=studio_palette_label(studio_palette_now());
    if(row<2){w[0]=0;ln_put(w,24,&n,row?"Mono Profile ":"Colour Profile ");ln_num(w,24,&n,strip_at(s->home[row],3)+1,0);now=w;}
    su_scrim(d,260);
    if(su.hot){
        su_txt(d,28,288,14,100,T_MUTED,"Settings");g_dial_sign(d,x,289,0,T_CREAM);su_txt(d,x+30,288,20,240,T_CREAM,now);x+=48+su_adv(20,now,240);
        int right=su_ok(d,287,"Done");
        const char *m=s->message?s->message:row<2?"where OK puts a recipe":0;
        if(m)su_txt(d,x,287,14,right-x-8,s->message?su_said(s->message):T_MUTED,m);
    }
    su.row=row;
    su_rows(d,rn,3,330,40);
    for(int j=0;j<2;j++)for(int i=0;i<3;i++){
        char l[40];const char *t=s->slot_text[3*j+i];int q=0;
        l[0]=0;ln_num(l,40,&q,i+1,0);ln_put(l,40,&q,"  ");ln_put(l,40,&q,t?t:"");
        su_chip(d,152+i*182,308+j*40,176,34,l,i==strip_at(s->home[j],3),su.hot&&row==j,0,0);
        hit_add(149+i*182,306+j*40,182,38,HIT_ITEM,i,-1,j,0,0,0);
    }
    for(int i=0;i<STUDIO_PALETTES;i++){
        su_chip(d,152+i*136,388,130,34,studio_palette_label(i),i==studio_palette_now(),su.hot&&row==2,st_pals[i].gold,0);
        hit_add(149+i*136,386,136,38,HIT_ITEM,i,-1,2,0,0,0);
    }
}
static const char su_letters[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
static void su_name(struct display_list *d,const struct studio_style *s)
{
    char q[2]={0,0};
    const char *nm=s->draft_name;
    int at=strip_at(s->letter,LOOK_NAME),n=(int)sizeof(su_letters)-1,x=28;
    su_scrim(d,278);
    const char *what=s->nav&&s->nav->naming?"Group":"Rename";
    su_txt(d,x,304,14,120,T_MUTED,what);x+=display_advance(14,what)+18;
    g_dial_sign(d,x,305,0,T_CREAM);x+=30;su_txt(d,x,304,20,120,T_CREAM,"Letter");x+=display_advance(20,"Letter")+18;
    g_dial_sign(d,x,305,1,T_GOLD);x+=36;
    int right=su_ok(d,303,"Save");
    if(s->message)su_txt(d,x,303,14,right-x-8,su_said(s->message),s->message);
    for(int i=0;i<LOOK_NAME;i++){
        int bx=28+i*56,on=i==at,j=0;
        q[0]=nm[i];
        su_box(d,bx,344,48,54,8,on?T_RAISED:T_SURFACE,255);
        if(on){
            while(j<n&&su_letters[j]!=nm[i])j++;
            su_edge(d,bx,344,48,54,8,T_CREAM,10);
            char a[2]={su_letters[(j+n-1)%n],0},b[2]={su_letters[(j+1)%n],0};
            su_mid(d,bx+24,336,16,48,T_MUTED,a);su_mid(d,bx+24,418,16,48,T_MUTED,b);
        }
        su_mid(d,bx+24,381,26,46,on?T_GOLD:T_CREAM,q);
        hit_add(bx-4,322,56,104,HIT_ITEM,i,-1,0,0,0,0);
    }
}
/* A question: its answers along the line, OK takes the one picked */
static void su_ask(struct display_list *d,const struct studio_style *s,const char *q,const char *body,const char *const *c,int n,int sel,const char *act)
{
    int w=(664-8*(n-1))/n;
    su_scrim(d,278);
    int right=su_ok(d,303,act);
    su_txt(d,28,304,20,right-36,T_CREAM,q);
    if(body||s->message)su_txt(d,28,330,14,660,s->message?su_said(s->message):T_MUTED,s->message?s->message:body);
    for(int i=0;i<n;i++){
        su_chip(d,28+i*(w+8),352,w,56,c[i],i==sel,1,0,0);
        hit_add(24+i*(w+8),350,w+8,60,HIT_ITEM,i,-1,0,0,0,0);
    }
}
/* How far up each page reaches */
static int su_top(const struct studio_style *s)
{
    int k=s->strip.kind,t;
    if(s->strip.more)return 258;
    if(k==SK_STOCK)return 276;
    t=k==SK_MONO?s->mono_ui->tool:s->ws_tool;
    if(k==SK_MONO)return t==MT_TONE?(su.view?262:234):t==MT_FX?236:t==MT_DETAIL?246:276;
    return (t==WT_COLOUR&&su.view==2)||(t==WT_WB&&su.view)?178:t==WT_TONE||t==WT_MIX?234:t==WT_FX?236:t==WT_SPLIT&&!su.view?178:t==WT_DETAIL||t==WT_PARTS?246:276;
}
/* Where the strip is, in words: the tool, what is picked and its row, the number. 1 - nothing to pick there */
struct su_words { const char *tool, *pick, *row, *val; };
static int su_say(const struct studio_style *s,const struct recipe *v,struct su_words *o)
{
    static char b[16];
    int k=s->strip.kind,t=k==SK_MONO?s->mono_ui->tool:s->ws_tool,solo=0;
    const char *tool,*pick=0,*val=0,*row=0;
    if(k==SK_MONO){
        static const char *const tone[4]={"Shadows","Midtones","Highlights","Contrast"};
        const struct mono_look *l=&s->mono_ui->draft;
        int p=strip_mono_param(t,su.view,su.row,su.pick,l);
        tool=su_mono_tools[strip_at(t,MT_COUNT)];
        val=p==SP_SHARE?(s->mono_ui->mixb>=0?su_share(s->mono_ui->share):0):su_mono_val(l,p);
        pick=t==MT_BASE?(su.row?s->ws_blend:s->ws_base):t==MT_FILTER?mono_text(MC_FILTER,l->v[MC_FILTER],b):t==MT_TONING?mono_text(MC_TONING,l->v[MC_TONING],b):
             t==MT_TONE?tone[su.pick]:t==MT_FX?(su.row?"Border":ws_effect_names[mono_effect(l)]):t==MT_ISO?0:su_details[su.pick];
    }else{
        static const char *const mix[3]={"Red","Green","Blue"},*const mr[2]={"hue","strength"},*const gr[2]={"saturation","luminance"},*const hr[3]={"hue","saturation","lightness"},
                          *const ch[4]={0,"red","green","blue"},*const gl[3]={"strength","radius","threshold"};
        int p=strip_colour_param(t,su.view,su.row,su.pick,v);
        tool=t==WT_PARTS?"Parts":ws_tool_names[strip_at(t,WT_COUNT)];
        val=p==SP_SHARE?(s->ws->blend!=WS_OFF?su_share(s->ws->share):0):su_text(v,p,b);
        switch(t){
        case WT_BASE:pick=su.view?(su.row&&!ws_get(v,WP_BASE_MIX)?"Off":rx_base_names[strip_at(ws_get(v,su.row?WP_BASE2:WP_BASE),RXB_COUNT)]):
                     su.row?s->ws_blend:s->ws_base;break;
        case WT_WB:pick=su.view&&!su.row?"Green - Magenta":su.row&&!su.view?(su.pick?"Green - Magenta":"Amber - Blue"):rx_wb_names[strip_at(v->x[RX_WB],RXW_COUNT)];break;
        case WT_TONE:pick=su_points[su.pick];row=ch[su.row];break;
        case WT_COLOUR:pick=ws_sectors[su.pick];row=hr[su.view==2?su.row+1:su.row];solo=su.view==2;break;
        case WT_MIX:pick=su.row?mix[su.pick]:"Saturation";row=su.row?mr[su.row-1]:0;solo=!su.row;break;
        case WT_PARTS:pick=su_part_names[su.pick];break;
        case WT_SPLIT:pick=su_zones[su.view?4+su.row:su.pick];row=su.view?0:gr[su.row];solo=1;break;
        case WT_DETAIL:pick=su_details[su.pick];
            row=su.pick==1?"strength":su.pick==2||su.pick==3?gl[su.row?2:0]:0;solo=1;break;
        case WT_ISO:break;
        default:pick=su.row?"Border":ws_effect_names[ws_effect(v)];solo=su.row;
        }
    }
    o->tool=tool;o->pick=pick;o->row=row;o->val=val;
    return solo;
}
/* The tool in one line, the picture clear above it */
static void su_folded(struct display_list *d,const struct studio_style *s,const struct recipe *v)
{
    static char t2[32];
    struct su_words w;
    int n=0,solo=su_say(s,v,&w);
    su_scrim_fold(d);
    t2[0]=0;ln_put(t2,32,&n,w.tool);if(w.row){ln_put(t2,32,&n,"  ");ln_put(t2,32,&n,w.row);}
    su_head(d,s,464,t2,w.pick,solo,w.val);
}
/* The tools (D336), at the foot of every page: its line opens up to the page of the one picked. White, and its name under the sign,
 * while the keys are on it, grey while they are in the page. Each sign stays in its place; a finger opens any of them (D338) */
static void su_rail(struct display_list *d,const struct studio_style *s,unsigned used)
{
    int kind=s->strip.kind,n=su_count_of(kind),at=strip_at(su_place(s),n),on=s->strip.rail,y=SU_RAIL,x=su_row_at(n,at),pitch=n>1?su_row_at(n,1)-su_row_at(n,0):60;
    su_box(d,0,y,SU_W,480-y,0,T_BG,0x70);
    su_tab(d,y,x-38,x+38,477,on);
    for(int i=0;i<n;i++){
        int q=su_row_at(n,i),off=su_places[kind][i]==SP_UNDO&&!(s->strip.can>>SI_UNDO&1);
        unsigned c=i==at?off?T_MUTED:T_CREAM:off?T_DIM:T_MUTED;
        su_mark(d,kind,i,q,y+28,used,c);su_mid(d,q,y+62,14,pitch-6,c,su_shorts[kind][i]);
        hit_add(q-pitch/2,y,pitch,480-y,HIT_RAIL,i+1,-1,-1,0,0,0);
    }
}
/* Over the rail where there is no page: Copy a tool in and Undo changes before OK, a mode without settings */
static void su_bare(struct display_list *d,const struct studio_style *s)
{
    int kind=s->strip.kind,undo=su_places[kind][strip_at(su_place(s),su_count_of(kind))]==SP_UNDO,w;
    const char *name=su_of(s),*say=s->message?s->message:undo||s->strip.more?su_explain(s,undo?SI_UNDO:SI_COPY,0):"This mode has no settings of its own.";
    su_scrim(d,382);
    w=su_adv(14,name,400);
    su_mid(d,352,398,14,400,T_MUTED,name);st_tri(d,352+w/2+14,393,5,0,T_MUTED);
    su_mid(d,360,423,14,664,s->message?su_said(say):T_MUTED,say);
    hit_add(200,374,320,34,HIT_HOME,0,-1,-1,0,0,0);
}
/* Over a tool's page: its line, with the views, and the recipe's name, which goes back to the recipes */
static void su_over(struct display_list *d,const struct studio_style *s,int top)
{
    int y=top-2,said=s->strip.rail&&s->message;
    const char *name=said?s->message:su_of(s);
    for(int i=0;i<8;i++)su_box(d,0,y-34+i*4,SU_W,4,0,T_BG,(unsigned)(i<4?24*(i+1):(8-i)*24));      /* readable on a bright sky */
    su_txt(d,28,y-9,14,said?360:202,said?su_said(name):T_MUTED,name);
    su_views(d,s,y);
    hit_add(0,y-36,240,36,HIT_HOME,0,-1,-1,0,0,0);
}
/* A saved photo is narrower than the screen: Live View does not show beside it */
static void su_cover(struct display_list *d){su_box(d,0,0,40,480,0,0,255);su_box(d,680,0,40,480,0,0,255);}
static void strip_screen(struct display_list *d,const struct studio_style *s)
{
    static struct recipe v;
    static const char *const cp[3]={"Colour Profile 1","Colour Profile 2","Colour Profile 3"},*const mp[3]={"Mono Profile 1","Mono Profile 2","Mono Profile 3"},
                      *const yes[2]={"Keep it","Delete"},*const off[2]={"Keep it","Remove"},*const undo[2]={"Keep my changes","Restore"},*const bring[2]={"Add them","Leave out"};
    static char q[40];
    const struct strip_ui *u=&s->strip;
    int mono=u->kind==SK_MONO,lib=s->page==ST_LIBRARY,t=mono&&s->mono_ui?s->mono_ui->tool:s->ws_tool,n=0;
    t=strip_at(t,mono?MT_COUNT:WT_COUNT+1);
    su.hot=1;su.note=0;
    su.view=u->view[mono][t]%strip_views(mono,t);
    su.row=strip_at(u->row[mono][t],strip_rows(mono,t,su.view,strip_at(u->pick[mono][t],strip_picks(mono,t,su.view,0))));
    su.pick=strip_at(u->pick[mono][t],strip_picks(mono,t,su.view,su.row));
    if(s->wb_pending&&s->ws&&s->ws->dirty&&!mono&&t==WT_WB)su.note="INFO or OK sets it";
    if(!lib&&!mono&&s->ws)ws_shown(s->ws,&v);
    if(s->photo_cover)su_cover(d);
    if(s->photo_note){su_box(d,48,12,display_advance(14,s->photo_note)+20,24,8,T_BG,200);su_txt(d,58,29,14,300,T_CREAM,s->photo_note);}
    if(s->sheet==SH_HOME){su_ask(d,s,s->sheet_title,"Studio remembers it. Change it later in Settings.",s->mono?mp:cp,3,s->sheet_row,"Shoot");su_foot(d,&su_back_key,1);return;}
    if(u->sub==SB_BRING&&u->bring<0){
        static const char *const ok[1]={"OK"};
        static char say[96];
        say[0]=0;ln_put(say,96,&n,u->bring==-1?"These are from the safety copy. A save keeps your file as ":"Some mixes open as plain recipes. A save keeps your file as ");
        ln_put(say,96,&n,u->kept);ln_put(say,96,&n,".");
        su_ask(d,s,u->bring==-1?"RECIPES.TXT is damaged":"A part of RECIPES.TXT is damaged",say,ok,1,0,"Go on");
        su_foot(d,&(struct su_key){OMK_KEY_MENU,"MENU","Later",-1},1);return;
    }
    if(u->sub==SB_BRING){
        q[0]=0;ln_put(q,40,&n,"Add ");ln_num(q,40,&n,u->bring,0);ln_put(q,40,&n,u->bring>1?" newer recipes?":" newer recipe?");
        su_ask(d,s,q,"Saved in the camera after you copied RECIPES.TXT.",bring,2,u->choice,"Choose");
        su_foot(d,&(struct su_key){OMK_KEY_MENU,"MENU","Later",-1},1);return;
    }
    if(u->sub==SB_DELETE){
        const char *name=mono?(s->mono_names?s->mono_names[strip_at(s->lib_item-s->colour_count,MONO_MAX)]:""):s->colour_names[strip_at(s->lib_item,s->colour_count)];
        int back=!mono&&su_changed(s,s->lib_item),hide=!mono&&su_state(s,s->lib_item)==1;
        q[0]=0;ln_put(q,40,&n,back?"Restore ":hide?"Remove ":"Delete ");ln_put(q,40,&n,name);ln_put(q,40,&n,"?");
        su_ask(d,s,q,back?"Your changes to it are lost.":hide?"It goes off the lists. Add recipes brings it back.":"A profile using it keeps its settings.",back?undo:hide?off:yes,2,u->choice,"Choose");
        su_foot(d,&su_back_key,1);return;
    }
    if(u->sub==SB_DROP&&s->nav){
        q[0]=0;ln_put(q,40,&n,"Delete the group ");ln_put(q,40,&n,s->nav->gr->name[strip_at(s->strip.drop,GR_SETS)]);ln_put(q,40,&n,"?");
        su_ask(d,s,q,"What is in it stays in your lists.",yes,2,u->choice,"Choose");
        su_foot(d,&su_back_key,1);return;
    }
    if(u->sub==SB_SETS&&s->nav){            /* the groups it is in */
        const struct groups *gr=s->nav->gr;
        int sets=gr->sets,all=sets+(sets<GR_SETS),show=all<5?all:5,from=u->choice>=show?u->choice-show+1:0,w=(664-8*(show-1))/show,right;
        su_scrim(d,278);right=su_ok(d,303,u->choice<sets?su_in(s,s->lib_item,u->choice)?"Take out":"Put in":"Name it");
        su_named(d,s,s->lib_item,28,304,20,right-36,T_CREAM,1);
        su_txt(d,28,330,14,640,T_MUTED,"Groups it is in");
        for(int i=0;i<show;i++){
            int k=from+i,x=28+i*(w+8),on=k==u->choice,in=k<sets&&su_in(s,s->lib_item,k);
            const char *name=k<sets?gr->name[k]:"New group";int nw=display_advance(14,name),cx=x+w/2;
            su_chip(d,x,352,w,56,"",on,1,0,0);
            su_mid(d,cx+12,385,14,w-34,on||in?T_CREAM:T_MUTED,name);cx-=nw/2;
            if(k>=sets){su_box(d,cx-13,379,13,3,1,T_MUTED,255);su_box(d,cx-8,374,3,13,1,T_MUTED,255);}
            else if(!k)su_sized(d,SP_FAV,cx-5,379,60,in?T_GOLD:T_DIM);
            else if(in){int t[]={cx-12,380,cx-8,385,cx,375};st_polyline(d,t,3,12,T_GOLD);}
            else su_edge(d,cx-13,373,13,13,3,T_DIM,6);
            hit_add(x-4,350,w+8,60,HIT_ITEM,k,-1,0,0,0,0);
        }
        if(from)st_tri(d,14,380,6,3,T_MUTED);
        if(from+show<all)st_tri(d,706,380,6,1,T_MUTED);
        if(u->choice&&u->choice<sets){
            const struct su_key k[2]={su_back_key,{OMK_KEY_INFO,"INFO","Rename group",-1}};
            su_foot(d,k,2);
            int rx=692-display_advance(14,"Delete group");
            su_txt(d,rx,463,14,160,T_MUTED,"Delete group");su_sized(d,SP_DELETE,rx-16,457,64,T_CREAM);hit_add(rx-34,438,720-rx+34,42,HIT_KEY,OMK_KEY_DELETE,-1,-1,0,0,0);
        }else su_foot(d,&su_back_key,1);
        return;
    }
    if(u->sub==SB_NAME){su_name(d,s);su_foot(d,&su_back_key,1);return;}
    if(u->sub==SB_SETTINGS){su_settings(d,s);su_foot(d,&su_back_key,1);return;}
    if(u->sub==SB_PHOTO){su_photo(d,s);return;}
    if((lib&&u->kind!=SK_STOCK)||(u->kind==SK_STOCK&&!u->stk)){
        if(u->kind==SK_STOCK&&!(s->nav&&s->nav->open))su_modes(d,s);
        else if(u->sub==SB_CARD&&s->lib_item>=0)su_card(d,s,&v);
        else su_looks(d,s);
        return;
    }
    const struct mono_look *l=mono?&s->mono_ui->draft:0;
    unsigned used=u->kind==SK_STOCK?0:su_used(l?0:&v,l,mono?s->mono_ui->mixb>=0:s->ws&&s->ws->blend!=WS_OFF);
    unsigned drawn=d->used;int hits=st_nhits;
    if(u->rail&&(u->more||(u->kind==SK_STOCK&&(u->stk==2||!s->stock_ed)))){su_bare(d,s);su_raise(d,drawn,hits);su_rail(d,s,used);return;}
    const char *message=s->message;
    if(u->rail)((struct studio_style *)s)->message=0;       /* said over the page, which is dimmed (su_over) */
    if(u->sub==SB_COPY&&u->kind!=SK_STOCK)su_copy(d,s);
    else if(u->kind==SK_STOCK){
        if(s->stock_ed)su_stock_ed(d,s);
    }else if(u->fold)su_folded(d,s,&v);
    else if(mono)su_mono(d,s);
    else switch(t){
    case WT_BASE:su_base(d,s,&v);break;
    case WT_WB:su_wb(d,s,&v);break;
    case WT_TONE:su_tone(d,s,&v);break;
    case WT_COLOUR:su_hsl(d,s,&v);break;
    case WT_MIX:su_mix(d,s,&v);break;
    case WT_PARTS:su_parts_page(d,s,&v);break;
    case WT_SPLIT:su_grade(d,s,&v);break;
    case WT_DETAIL:su_detail(d,s,&v);break;
    case WT_ISO:su_iso(d,s,v.x[RX_ISO]);break;
    default:{static char b[16];su_effects(d,s,ws_effect(&v),v.x[RX_BORDER],su_text(&v,strip_colour_param(WT_FX,0,su.row,0,&v),b));}
    }
    ((struct studio_style *)s)->message=message;
    if(u->fold)return;
    n=su_top(s);
    if(u->rail)su_box(d,0,n,SU_W,SU_RAIL+SU_UP-n,0,T_BG,0x73);
    su_over(d,s,n);su_raise(d,drawn,hits);su_rail(d,s,used);
}
static void strip_frame(struct display_list *d,const struct studio_style *s)
{
    if(s->strip.hide){                      /* the Play button (D460): the picture alone, nothing to touch */
        if(s->photo_cover)su_cover(d);
        else su_box(d,0,0,1,1,0,0,0);       /* one clear record: a list with none is refused */
        return;
    }
    strip_screen(d,s);
    if(s->photo_sign&&!s->sheet)su_update(d,s->photo_sign>1);      /* last: over the picture's touch area */
}
