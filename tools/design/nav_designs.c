/* The designs for moving around Studio (docs/STUDIO-NAVIGATION.md), drawn with Studio's own code: frames for tools/shelf's player.
 * Pictures only: nothing here is on a card. Also presses today's keys and checks nav_count.py's numbers for today.
 *   gcc -std=c99 -O1 -w -I SDK/include -I omkit3/ext/caddrv -I omkit3/ext/cadfind -I omkit3/modules/cadcolor THIS -o nav && STUDIO_FRAME_DIR=DIR ./nav */
#define FILM_MAIN film_tests_main
#include "../../omkit3/modules/cadcolor/tests/test_filmflow.c"
static u8 nb[200000],nb2[200000];
static struct recipe nv;
static unsigned nused;
/* a tool's sign s px from its middle to its edge: su_icon's shapes, at any size */
static void nsign(struct display_list *d,int t,int x,int y,int s,unsigned c)
{
#define Z(k) ((k)*s/16)
    unsigned q=(unsigned)(10*s/16);if(q<7)q=7;
    switch(t){
    case WT_COLOUR:for(int i=0;i<4;i++){static const signed char a[4]={-5,-15,-8,-2},b[4]={8,3,15,11};
        su_box(d,x+Z(-16+i*9),y+Z(a[i]),Z(5),Z(b[i])-Z(a[i]),Z(2),c,255);}break;
    case WT_MIX:st_circle(d,x-Z(6),y,Z(11),c<<8|255u,q);st_circle(d,x+Z(6),y,Z(11),c<<8|255u,q);break;
    case WT_SPLIT:st_circle(d,x,y,Z(15),c<<8|255u,q);st_dot(d,x+Z(6),y-Z(5),Z(4),c);break;
    case WT_FX:su_edge(d,x-Z(16),y-Z(12),Z(32),Z(25),Z(4),c,q);st_circle(d,x,y,Z(7),c<<8|255u,q);break;
    case WT_ISO:su_mid(d,x,y+Z(6),Z(17),Z(50),c,"ISO");break;
    case WT_DETAIL:for(int i=0;i<3;i++)for(int j=0;j<3;j++)st_dot(d,x+(i-1)*Z(11),y+(j-1)*Z(11),(i+j)%2?Z(3):Z(2),c);break;
    case WT_TONE:{int p[]={x-Z(15),y+Z(12),x-Z(9),y+Z(11),x-Z(3),y+Z(4),x+Z(3),y-Z(4),x+Z(9),y-Z(11),x+Z(15),y-Z(12)};st_polyline(d,p,6,q+q/4,c);break;}
    case WT_WB:st_circle(d,x,y,Z(7),c<<8|255u,q);
        for(int i=0;i<8;i++)st_line(d,x+Z(12)*mcos(i*45)/1000,y+Z(12)*isin(i*45)/1000,x+Z(16)*mcos(i*45)/1000,y+Z(16)*isin(i*45)/1000,q,c);
        break;
    default:su_edge(d,x-Z(14),y-Z(6),Z(19),Z(19),Z(4),c,q);su_edge(d,x-Z(5),y-Z(12),Z(19),Z(19),Z(4),c,q);
    }
}
static const char *const nn[WT_COUNT]={[WT_BASE]="Base",[WT_WB]="White balance",[WT_TONE]="Tone curve",[WT_COLOUR]="HSL",[WT_MIX]="Channel mix",[WT_SPLIT]="Colour grade",
                                       [WT_DETAIL]="Detail",[WT_FX]="Effects",[WT_ISO]="ISO"};
static const signed char order[9]={WT_BASE,WT_WB,WT_TONE,WT_COLOUR,WT_MIX,WT_SPLIT,WT_DETAIL,WT_FX,WT_ISO};
static const char *nsays(int t)              /* what the tool has set, as su_railed says it */
{
    static char b[4][40],t2[16];static int w;char *o=b[w=(w+1)&3];int n=0,k=0;o[0]=0;
    if(t==WT_BASE)return style.ws_base;
    if(t==WT_COLOUR){for(int i=0;i<12;i++)k+=nv.look.sat[i]||nv.v[EV_HUE+i]||nv.v[EV_LIGHT+i];if(!k)return "Not changed";ln_num(o,40,&n,k,0);ln_put(o,40,&n," colours");return o;}
    const char *q=ws_summary(t,&nv,t2);
    ln_put(o,40,&n,q[0]=='O'&&q[1]=='f'?(t==WT_WB?"The camera's":"Not changed"):t==WT_ISO&&!nv.x[RX_ISO]?"The camera's":q);
    return o;
}
/* A key's cap and its word on one line at y; the right end */
static int nkey(struct display_list *d,int x,int y,const char *cap,int tri,const char *does,unsigned c)
{
    int w=cap?display_advance(10,cap)+12:24;
    su_box(d,x,y-14,w,18,5,T_LINE,255);
    if(cap)su_mid(d,x+w/2,y-1,10,w,T_CREAM,cap);else st_tri(d,x+w/2,y-5,5,tri,T_CREAM);
    su_txt(d,x+w+7,y,14,300,c,does);
    return x+w+7+display_advance(14,does)+20;
}
static void nscrim(struct display_list *d,int top)
{
    for(int i=0;i<14;i++)su_box(d,0,top-42+i*3,SU_W,3,0,T_BG,(unsigned)(0xdc*(i+1)*(i+1)/225));
    su_box(d,0,top,SU_W,480-top,0,T_BG,0xdc);
}
/* The bar with a tool open: MENU's word, where the tool is, the views (as they are) */
static void ncollapsed(struct display_list *d,int groups)
{
    static const signed char g2[9]={WT_WB,WT_TONE,WT_ISO,WT_BASE,WT_COLOUR,WT_MIX,WT_SPLIT,WT_DETAIL,WT_FX};
    int t=style.ws_tool,x;
    static const char *const v[WT_COUNT][3]={[WT_BASE]={"Recipes","Camera"},[WT_WB]={"Sliders","Grid"},[WT_TONE]={"Curve","Sliders"},[WT_COLOUR]={"One","All","Wheel"},[WT_SPLIT]={"Wheels","Blend"}};
    su_box(d,28,440,664,1,0,T_LINE,255);
    x=nkey(d,28,465,"MENU",0,"Tools",T_CREAM)+4;
    for(int i=0;i<9;i++){
        int q=groups==1?g2[i]:order[i],on=q==t;
        if(groups==1&&(i==3||i==7))x+=10;
        su_box(d,x,on?456:457,on?22:12,on?7:5,2,on?T_CREAM:nused>>q&1?T_GOLD:T_DIM,255);x+=on?27:17;
    }
    if(su_edited(&style))su_txt(d,x+16,465,14,150,T_MUTED,su_edited(&style));       /* which recipe this is */
    int n=strip_views(0,t);x=692;
    if(n<2)return;
    for(int i=n-1;i>=0;i--){int w=display_advance(15,v[t][i]);su_txt(d,x-w,465,15,w+2,i==su.view?T_CREAM:T_MUTED,v[t][i]);if(i==su.view)su_box(d,x-w,472,w,2,0,T_CREAM,255);x-=w+16;}
    int kw=display_advance(10,"INFO")+12;su_box(d,x-kw+4,451,kw,18,5,T_LINE,255);su_mid(d,x-kw/2+4,464,10,kw,T_CREAM,"INFO");
}
static void npage(struct display_list *d)
{
    switch(style.ws_tool){case WT_TONE:su_tone(d,&style,&nv);break;case WT_SPLIT:su_grade(d,&style,&nv);break;case WT_DETAIL:su_detail(d,&style,&nv);break;default:su_hsl(d,&style,&nv);}
}
/* 1: the nine in a row, the one picked grown and named */
static void nbar1(struct display_list *d,int at)
{
    nscrim(d,350);
    int x=nkey(d,28,372,0,0,"Open",T_MUTED);x=nkey(d,x,372,0,2,"New, copy, rename, settings",T_MUTED);
    nkey(d,692-display_advance(10,"MENU")-12-7-display_advance(14,"Recipes"),372,"MENU",0,"Recipes",T_MUTED);
    int cx[9],w=92,p=28;for(int i=0;i<9;i++){int k=i==at?96:71;cx[i]=p+k/2;p+=k;}
    for(int i=0;i<9;i++){
        int t=order[i],on=i==at,far=i<at?at-i:i-at;
        if(on){su_box(d,cx[i]-44,384,88,62,12,T_RAISED,255);su_edge(d,cx[i]-44,384,88,62,12,T_CREAM,12);}
        nsign(d,t,cx[i],415,on?25:far==1?19:16,on?T_CREAM:T_MUTED);
        if(nused>>t&1)st_dot(d,cx[i]+(on?36:24),on?393:392,3,T_GOLD);
    }
    const char *n=nn[order[at]],*h=nsays(order[at]);
    int a=display_advance(22,n),b=display_advance(15,h),l=cx[at]-(a+14+b)/2;
    if(l<28)l=28;if(l+a+14+b>692)l=692-a-14-b;
    su_txt(d,l,470,22,a+4,T_CREAM,n);su_txt(d,l+a+14,470,15,b+4,T_MUTED,h);
}
/* 2: three groups, as the lists have theirs (the rear dial), and a group's tools as tiles with their names (the front dial) */
static void nbar2(struct display_list *d,int g,int at)
{
    static const char *const gn[3]={"Light","Colour","Finish"};
    static const signed char gt[3][4]={{WT_WB,WT_TONE,WT_ISO,-1},{WT_BASE,WT_COLOUR,WT_MIX,WT_SPLIT},{WT_DETAIL,WT_FX,-1,-1}};
    nscrim(d,316);
    int x=28,n=0;while(n<4&&gt[g][n]>=0)n++;
    g_dial_sign(d,x,339,0,T_CREAM);x+=32;
    for(int i=0;i<3;i++){int w=display_advance(18,gn[i]);su_txt(d,x,338,18,w+2,i==g?T_CREAM:T_MUTED,gn[i]);if(i==g)su_box(d,x,345,w,3,1,T_CREAM,255);
        for(int k=0,u=0;k<4&&gt[i][k]>=0;k++)if(!u&&nused>>gt[i][k]&1){st_dot(d,x+w+7,328,3,T_GOLD);u=1;}
        x+=w+28;}
    int w=(664-3*10)/4;
    for(int i=0;i<n;i++){
        int t=gt[g][i],on=i==at,bx=28+i*(w+10);
        su_box(d,bx,354,w,88,ST_R,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,bx,354,w,88,ST_R,T_CREAM,10);
        nsign(d,t,bx+w/2,t==WT_ISO?390:377,t==WT_ISO?24:17,on?T_CREAM:T_MUTED);
        if(t!=WT_ISO)su_mid(d,bx+w/2,417,17,w-8,on?T_CREAM:T_MUTED,nn[t]);
        su_mid(d,bx+w/2,434,12,w-10,nused>>t&1?T_GOLD:T_MUTED,nsays(t));
    }
    x=nkey(d,28,465,0,0,"Open",T_MUTED);x=nkey(d,x,465,0,2,"New, copy, rename, settings",T_MUTED);
    nkey(d,692-display_advance(10,"MENU")-12-7-display_advance(14,"Recipes"),465,"MENU",0,"Recipes",T_MUTED);
}
/* Under 1 and 2: More's own page, one press of Down from any tool */
static void nmore(struct display_list *d)
{
    su_more(d,&style,&nv);
    su_box(d,28,440,664,1,0,T_LINE,255);
    int x=nkey(d,28,465,0,0,"Tools",T_MUTED);nkey(d,x,465,"MENU",0,"Back",T_MUTED);
}
/* The lists (Tom, 31 December: the tools there too, to see what there is): su_looks 58 px higher, the nine tools under it,
 * those the recipe uses lit. Down goes onto them */
static void nlist(struct display_list *d,int groups)
{
    static const short px[5]={0,90,262,470,642},pw[5]={78,160,196,160,78};
    static const signed char g2[9]={WT_WB,WT_TONE,WT_ISO,WT_BASE,WT_COLOUR,WT_MIX,WT_SPLIT,WT_DETAIL,WT_FX};
    static const char *const sh[WT_COUNT]={[WT_BASE]="Base",[WT_WB]="WB",[WT_TONE]="Tone",[WT_COLOUR]="HSL",[WT_MIX]="Mix",[WT_SPLIT]="Grade",[WT_DETAIL]="Detail",[WT_FX]="Effects",[WT_ISO]="ISO"};
    const struct studio_style *s=&style;const struct lib_list *l=s->lib;
    int it=s->lib_item,at=lib_find(l,it),o=-62;
    nscrim(d,270+o);su_tabs(d,s,293+o);su_count(d,s,293+o,0,T_MUTED);
    for(int i=-2;i<=2;i++){
        int r=at+i,on=!i,bx=px[i+2],bw=pw[i+2],by=(on?318:326)+o,bh=on?80:64;
        if(r<0||r>=l->n)continue;
        su_box(d,bx,by,bw,bh,ST_R,on?T_RAISED:T_SURFACE,on?255:i==-2||i==2?0xb0:0xd0);
        if(on)su_edge(d,bx,by,bw,bh,ST_R,T_CREAM,10);
        if(i>=-1&&i<=1)su_look(d,s,l->row[r],bx,by,bw,bh,on);
        if(on)su_mid(d,360,421+o,20,206,T_CREAM,su_title(s,it));
        else if(i==-1||i==1)su_mid(d,bx+80,420+o,14,170,T_MUTED,su_title(s,l->row[r]));
    }
    su_box(d,28,372,664,58,ST_R,T_SURFACE,0xd0);
    for(int i=0;i<9;i++){
        int t=groups?g2[i]:order[i],x=66+i*73+(groups?i<3?-4:i<7?0:4:0),on=nused>>t&1;
        nsign(d,t,x,t==WT_ISO?402:392,t==WT_ISO?17:15,on?T_CREAM:T_MUTED);
        if(t!=WT_ISO)su_mid(d,x,423,13,70,on?T_CREAM:T_MUTED,sh[t]);
        if(on)st_dot(d,x+22,379,3,T_GOLD);
        if(groups&&(i==2||i==6))su_box(d,x+38,380,1,42,0,T_LINE,255);
    }
    static const struct su_key k[4]={{OMK_KEY_UP,0,"Options",0},{OMK_KEY_DOWN,0,"Tools",2},{OMK_KEY_INFO,"INFO","Recipe card",-1},{OMK_KEY_OK,"OK","Shoot",-1}};
    su_foot(d,k,4);
}
/* 3: everything on one screen */
static void nwall(struct display_list *d,int r,int c)
{
    static const char *const an[9]={"New from this","Copy a tool in","Undo changes","Recipe card","Favourite","Rename","Delete","Settings","Photo"};
    nscrim(d,196);
    su_txt(d,28,218,15,200,T_MUTED,"Tools");
    for(int i=0;i<9;i++){
        int t=order[i],x=28+i%5*134,y=228+i/5*76,on=r==i/5&&c==i%5;
        su_box(d,x,y,128,70,ST_R,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,x,y,128,70,ST_R,T_CREAM,10);
        nsign(d,t,x+64,t==WT_ISO?y+37:y+27,t==WT_ISO?24:17,on?T_CREAM:T_MUTED);if(t!=WT_ISO)su_mid(d,x+64,y+61,15,122,on?T_CREAM:T_MUTED,nn[t]);
        if(nused>>t&1)st_dot(d,x+117,y+11,3,T_GOLD);
    }
    for(int i=0;i<9;i++)su_chip(d,28+i%5*134,384+i/5*32,128,28,an[i],r==2+i/5&&c==i%5,1,0,0);
    nkey(d,28,467,"MENU",0,"Recipes",T_MUTED);
    nkey(d,692-display_advance(10,"OK")-12-7-display_advance(14,"Open"),467,"OK",0,"Open",T_CREAM);
}
/* ---- variations on 1 (the owner, 1 January): on the recipe page a quiet row of signs, no names; Down lights it up. Down from
 * any tool stays More's page. In all three the row's ends join, and the front dial goes three at a time ---- */
static const char *const vshort[WT_COUNT]={[WT_BASE]="Base",[WT_WB]="WB",[WT_TONE]="Tone",[WT_COLOUR]="HSL",[WT_MIX]="Mix",[WT_SPLIT]="Grade",[WT_DETAIL]="Detail",[WT_FX]="Effects",[WT_ISO]="ISO"};
static int noedge;
static void vcards(struct display_list *d,int o)
{
    static const short px[5]={0,90,262,470,642},pw[5]={78,160,196,160,78};
    const struct studio_style *s=&style;const struct lib_list *l=s->lib;
    int it=s->lib_item,at=lib_find(l,it);
    for(int i=-2;i<=2;i++){
        int r=at+i,on=!i,bx=px[i+2],bw=pw[i+2],by=(on?318:326)+o,bh=on?80:64;
        if(r<0||r>=l->n)continue;
        su_box(d,bx,by,bw,bh,ST_R,on?T_RAISED:T_SURFACE,on?255:i==-2||i==2?0xb0:0xd0);
        if(on&&!noedge)su_edge(d,bx,by,bw,bh,ST_R,T_CREAM,10);
        if(i>=-1&&i<=1)su_look(d,s,l->row[r],bx,by,bw,bh,on);
        if(on)su_mid(d,360,421+o,20,206,T_CREAM,su_title(s,it));
        else if(i==-1||i==1)su_mid(d,bx+80,420+o,14,170,T_MUTED,su_title(s,l->row[r]));
    }
}
#define VO (-46)
static void vlist(struct display_list *d)
{
    static const struct su_key k[4]={{OMK_KEY_UP,0,"Options",0},{OMK_KEY_DOWN,0,"Tools",2},{OMK_KEY_INFO,"INFO","Recipe card",-1},{OMK_KEY_OK,"OK","Shoot",-1}};
    nscrim(d,270+VO);su_tabs(d,&style,293+VO);su_count(d,&style,293+VO,0,T_MUTED);vcards(d,VO);
    for(int i=0;i<9;i++){int x=68+i*73;nsign(d,order[i],x,409,15,T_MUTED);if(nused>>order[i]&1)st_dot(d,x+21,396,3,T_GOLD);}
    su_foot(d,k,4);
}
static void vkeys(struct display_list *d)
{
    int x=nkey(d,28,468,0,0,"Open",T_MUTED);nkey(d,x,468,0,2,"More",T_MUTED);
    nkey(d,692-display_advance(10,"MENU")-12-7-display_advance(14,"Recipes"),468,"MENU",0,"Recipes",T_MUTED);
}
/* A: the same row lights up where it is, the recipe stays over it. The line of the lists says the tool and what it has set */
static void vbar_a(struct display_list *d,int at)
{
    nscrim(d,270+VO);vcards(d,VO);
    su_box(d,0,256,SU_W,128,0,T_BG,0xa8);
    su_mid(d,360,421+VO,20,206,T_CREAM,su_title(&style,style.lib_item));
    const char *n=nn[order[at]],*h=nsays(order[at]);int a=display_advance(24,n);
    su_txt(d,28,250,24,a+4,T_CREAM,n);su_txt(d,28+a+14,249,15,300,T_MUTED,h);
    su_box(d,20,384,680,66,ST_R,T_SURFACE,0xff);
    for(int i=0;i<9;i++){
        int t=order[i],x=68+i*73,on=i==at;
        if(on){su_box(d,x-38,380,76,72,12,T_RAISED,255);su_edge(d,x-38,380,76,72,12,T_CREAM,12);}
        nsign(d,t,x,t==WT_ISO?(on?413:414):on?406:407,t==WT_ISO?(on?26:20):on?20:16,on?T_CREAM:0xc3cbdcu);
        if(t!=WT_ISO)su_mid(d,x,on?444:442,on?17:13,72,on?T_CREAM:0xc3cbdcu,vshort[t]);
        if(nused>>t&1)st_dot(d,x+(on?29:25),on?389:391,3,T_GOLD);
    }
    vkeys(d);
}
/* B: a magnifier, the picture clear: the one picked large under its name, smaller the further from it */
static void vbar_b(struct display_list *d,int at)
{
    static const short w[9]={132,92,70,58,54,54,54,54,54},z[9]={31,21,16,13,12,12,12,12,12};
    nscrim(d,346);
    int all=0,x,cx[9];for(int i=0;i<9;i++)all+=w[i<at?at-i:i-at];
    x=360-all/2;for(int i=0;i<9;i++){int k=w[i<at?at-i:i-at];cx[i]=x+k/2;x+=k;}
    const char *n=nn[order[at]],*h=nsays(order[at]);
    int a=display_advance(26,n),b=display_advance(15,h),l=cx[at]-(a+14+b)/2;
    if(l<28)l=28;if(l+a+14+b>692)l=692-a-14-b;
    su_txt(d,l,366,26,a+4,T_CREAM,n);su_txt(d,l+a+14,365,15,b+4,T_MUTED,h);
    for(int i=0;i<9;i++){
        int t=order[i],far=i<at?at-i:i-at,on=!far;
        if(on){su_box(d,cx[i]-56,378,112,72,14,T_RAISED,255);su_edge(d,cx[i]-56,378,112,72,14,T_CREAM,12);}
        nsign(d,t,cx[i],414,z[far],on?T_CREAM:far==1?0xc3cbdcu:T_MUTED);
        if(nused>>t&1)st_dot(d,cx[i]+(on?46:z[far]+6),on?388:414-z[far],3,T_GOLD);
    }
    vkeys(d);
}
/* C: as the recipes are picked: the tool in the middle, the others pass by, round and round */
static void vbar_c(struct display_list *d,int at)
{
    static const short px[5]={2,128,262,470,600},pw[5]={118,122,196,122,118};
    nscrim(d,322);
    for(int i=-2;i<=2;i++){
        int t=order[(at+i+9)%9],on=!i,bx=px[i+2],bw=pw[i+2],by=on?336:346,bh=on?102:82,cx=bx+bw/2;
        su_box(d,bx,by,bw,bh,ST_R,on?T_RAISED:T_SURFACE,on?255:0xd0);if(on)su_edge(d,bx,by,bw,bh,ST_R,T_CREAM,10);
        nsign(d,t,cx,on?(t==WT_ISO?382:368):(t==WT_ISO?388:376),t==WT_ISO?(on?32:22):on?24:17,on?T_CREAM:T_MUTED);
        if(t!=WT_ISO)su_mid(d,cx,on?414:416,on?20:14,on?188:112,on?T_CREAM:T_MUTED,nn[t]);
        if(on)su_mid(d,cx,431,13,180,nused>>t&1?T_GOLD:T_MUTED,nsays(t));
        else if(nused>>t&1)st_dot(d,bx+bw-12,by+12,3,T_GOLD);
    }
    vkeys(d);
    for(int i=0,x=330;i<9;i++){int on=i==at;su_box(d,x,on?460:461,on?16:8,on?6:4,2,on?T_CREAM:nused>>order[i]&1?T_GOLD:T_DIM,255);x+=on?20:12;}
}
/* D, the owner's concertina: recipe, tools, the tool's page and More from top to bottom, one open, a sliver of the others.
 * Down goes a panel deeper, Up back. A page is drawn on its own and laid 14 px lower by nav_sheet.cjs: More's sliver is lower than the bar */
static void sliver(struct display_list *d,int y,int dir,const char *label,const char *value,const char *more)
{
    su_box(d,12,y,696,27,7,T_SURFACE,255);
    st_tri(d,30,y+14,5,dir,T_CREAM);
    su_txt(d,46,y+19,14,120,T_MUTED,label);int x=46+display_advance(14,label)+12;
    if(value){su_txt(d,x,y+19,16,260,T_CREAM,value);x+=su_adv(16,value,260)+12;}
    if(more)su_txt(d,x,y+19,13,690-x,T_MUTED,more);
}
static void sliver_recipe(struct display_list *d,int y){sliver(d,y,0,"Recipe",su_title(&style,C(1)),"Colour, 2 of 4");}
static void sliver_more(struct display_list *d,int y){sliver(d,y,2,"More",0,"New from this, copy a tool in, undo, recipe card, settings");}
static void sliver_tools(struct display_list *d,int y,int dir,int at,int views)
{
    sliver(d,y,dir,"Tools",0,0);
    for(int i=0;i<9;i++){int t=order[i],x=113+i*24;if(i==at)su_box(d,x-12,y+2,24,23,5,T_RAISED,255);nsign(d,t,x,y+14,i==at?9:8,i==at?T_CREAM:nused>>t&1?T_GOLD:T_MUTED);}
    const char *n=nn[order[at]];
    su_txt(d,338,y+19,16,130,T_CREAM,n);
    if(!views){su_txt(d,338+su_adv(16,n,130)+10,y+19,13,200,T_MUTED,nsays(order[at]));return;}
    static const char *const v[2][3]={{"One","All","Wheel"},{"Wheels","Blend"}};
    int g=order[at]==WT_SPLIT,k=g?2:3,x=696;
    for(int i=k-1;i>=0;i--){int w=display_advance(14,v[g][i]);su_txt(d,x-w,y+19,14,w+2,i?T_MUTED:T_CREAM,v[g][i]);if(!i)su_box(d,x-w,y+23,w,2,0,T_CREAM,255);x-=w+12;}
    int kw=display_advance(10,"INFO")+12;su_box(d,x-kw+2,y+5,kw,17,5,T_LINE,255);su_mid(d,x-kw/2+2,y+17,10,kw,T_CREAM,"INFO");
}
static void vd_keys(struct display_list *d,const char *up,const char *down,const char *menu,const char *ok)
{
    int x=28;if(up)x=nkey(d,x,470,0,0,up,T_MUTED);if(down)x=nkey(d,x,470,0,2,down,T_MUTED);
    nkey(d,x,470,menu?"MENU":"INFO",0,menu?menu:"Recipe card",T_MUTED);
    if(ok)nkey(d,692-display_advance(10,"OK")-12-7-display_advance(14,ok),470,"OK",0,ok,T_MUTED);
}
static void vd_list(struct display_list *d)
{
    int o=-40;
    nscrim(d,270+o);su_tabs(d,&style,293+o);su_count(d,&style,293+o,0,T_MUTED);vcards(d,o);
    sliver_tools(d,391,2,3,0);sliver_more(d,421);vd_keys(d,"Options","Tools",0,"Shoot");
}
static void vd_tools(struct display_list *d,int at)
{
    nscrim(d,282);sliver_recipe(d,286);
    const char *n=nn[order[at]],*h=nsays(order[at]);int a=display_advance(22,n);
    su_txt(d,28,336,22,a+4,T_CREAM,n);su_txt(d,28+a+14,336,15,300,T_MUTED,h);
    for(int i=0;i<9;i++){
        int t=order[i],x=68+i*73,on=i==at;
        if(on){su_box(d,x-38,345,76,70,12,T_RAISED,255);su_edge(d,x-38,345,76,70,12,T_CREAM,12);}
        nsign(d,t,x,t==WT_ISO?(on?377:378):on?370:371,t==WT_ISO?(on?26:20):on?20:16,on?T_CREAM:0xc3cbdcu);
        if(t!=WT_ISO)su_mid(d,x,on?408:406,on?17:13,72,on?T_CREAM:0xc3cbdcu,vshort[t]);
        if(nused>>t&1)st_dot(d,x+(on?29:25),on?354:356,3,T_GOLD);
    }
    sliver_more(d,421);vd_keys(d,"Recipes","Open","Recipes",0);
}
static void vd_page(struct display_list *d,int top,int at)      /* what stands round a page whose strip reaches up to top */
{
    sliver_recipe(d,top+14-62);sliver_tools(d,top+14-32,0,at,1);
    su_box(d,0,449,SU_W,31,0,T_BG,255);sliver_more(d,451);
}
static void vd_more(struct display_list *d)
{
    static const char *const an[9]={"New from this","Copy a tool in","Undo changes","Recipe card","Favourite","Rename","Delete","Settings","Photo"};
    nscrim(d,268);sliver_recipe(d,272);sliver_tools(d,302,0,3,0);
    su_txt(d,28,352,15,660,T_CREAM,"Bring one tool, such as HSL, from another recipe.");
    for(int i=0;i<9;i++)su_chip(d,28+i%5*134,364+i/5*44,128,38,an[i],i==1,1,0,0);
    vd_keys(d,"Back",0,"Recipes","Open");
}
/* D and A again, stripped back (the owner, 1 January: less clutter, fewer words, what is open front and centre): one scrim, no
 * boxes round what is closed, a closed section one quiet word or sign in the middle, no key hints */
static void q_more(struct display_list *d,int y){for(int k=-1;k<2;k++)st_dot(d,360+k*11,y,2,T_MUTED);}
static void q_tool(struct display_list *d,int y,int at)
{
    const char *n=nn[order[at]];int w=display_advance(15,n),x=360-(w+28)/2;
    nsign(d,order[at],x+9,y-5,9,T_MUTED);su_txt(d,x+28,y,15,w+4,T_MUTED,n);
}
static void q_icons(struct display_list *d,int y,int at)        /* at -1: none picked */
{
    for(int i=0;i<9;i++){int t=order[i],on=i==at;if(on)nsign(d,t,68+i*73,t==WT_ISO?y+2:y,27,T_CREAM);else nsign(d,t,68+i*73,y,15,T_MUTED);}
    if(at<0)return;
    const char *n=nn[order[at]];int w=display_advance(22,n),x=68+at*73;
    if(x-w/2<20)x=20+w/2;if(x+w/2>700)x=700-w/2;
    su_mid(d,x,y+49,22,w+4,T_CREAM,n);
}
static void q_views(struct display_list *d,int y)
{
    static const char *const v[2][3]={{"One","All","Wheel"},{"Wheels","Blend"}};
    int g=style.ws_tool==WT_SPLIT,x=692;
    for(int i=g?1:2;i>=0;i--){int w=display_advance(14,v[g][i]);su_txt(d,x-w,y,14,w+2,i?T_MUTED:T_CREAM,v[g][i]);x-=w+14;}
    int kw=display_advance(10,"INFO")+10;su_box(d,x-kw+2,y-14,kw,17,5,T_LINE,0xc0);su_mid(d,x-kw/2+2,y-2,10,kw,T_MUTED,"INFO");     /* the one hint: nothing else says which key */
}
static void q_list(struct display_list *d,int concertina)
{
    int o=concertina?-2:-10;
    nscrim(d,270+o);su_tabs(d,&style,293+o);vcards(d,o);
    if(concertina){q_tool(d,447,3);q_more(d,467);}else q_icons(d,451,-1);
}
static void q_tools(struct display_list *d,int at,int concertina)
{
    nscrim(d,concertina?330:346);
    su_mid(d,360,concertina?346:364,15,300,T_MUTED,su_title(&style,C(1)));
    q_icons(d,concertina?386:406,at);
    if(concertina)q_more(d,466);
}
static void q_round(struct display_list *d,int top,int concertina)
{
    if(concertina)for(int i=0;i<8;i++)su_box(d,0,top+14-32+i*4,SU_W,4,0,T_BG,(unsigned)(i<4?24*(i+1):(8-i)*24));       /* the name readable on a bright sky */
    if(concertina){su_mid(d,360,top+14-6,15,300,T_MUTED,su_title(&style,C(1)));q_more(d,466);q_views(d,471);}
    else{su_mid(d,360,463,15,200,T_MUTED,su_title(&style,C(1)));q_views(d,463);}
}
static void q_more_open(struct display_list *d)
{
    static const char *const an[10]={"New from this","Copy a tool in","Undo changes","Recipe card","Favourite","Rename","Delete","Settings","Photo","Add recipes"};
    nscrim(d,338);
    su_mid(d,360,354,15,300,T_MUTED,su_title(&style,C(1)));
    for(int i=0;i<10;i++){
        int x=92+i%5*134,y=i/5?448:402,on=i==1;
        if(on){su_box(d,x-64,y-25,128,38,ST_R,T_RAISED,255);su_edge(d,x-64,y-25,128,38,ST_R,T_CREAM,10);}
        su_mid(d,x,y,16,122,on?T_CREAM:T_MUTED,an[i]);
    }
}
/* Three takes on the quiet concertina (the owner, 1 January: OK should open a tool too, and Down should be joined to it).
 * 1: an arrow under what is picked. 2: the next section peeks out from under a notch below it. 3: the picked tool a button with a
 * tail, and on the recipe page the faint signs with the dots of those in use */
#define NX(i) (68+(i)*73)
static void t_recipe(struct display_list *d,int y){su_mid(d,360,y,15,300,T_MUTED,su_title(&style,C(1)));}
static void t_row(struct display_list *d,int y,int skip,int dots)
{
    for(int i=0;i<9;i++)if(i!=skip){nsign(d,order[i],NX(i),y,15,T_MUTED);if(dots&&nused>>order[i]&1)st_dot(d,NX(i)+21,y-13,3,T_GOLD);}
}
static void t_picked(struct display_list *d,int y,int at,int *x)
{
    int t=order[at],w=display_advance(22,nn[t]);
    nsign(d,t,NX(at),t==WT_ISO?y+2:y,27,T_CREAM);*x=NX(at);
    if(*x-w/2<20)*x=20+w/2;if(*x+w/2>700)*x=700-w/2;
    su_mid(d,*x,y+49,22,w+4,T_CREAM,nn[t]);
}
static void notch(struct display_list *d,int y,int x)      /* the section below, its edge dipping under what is picked */
{
    int p[]={2,y,x-16,y,x,y+11,x+16,y,718,y};
    st_polyline(d,p,5,7,T_CREAM);
}
static void t_scrim(struct display_list *d,int top,int to)
{
    for(int i=0;i<14;i++)su_box(d,0,top-42+i*3,SU_W,3,0,T_BG,(unsigned)(0xdc*(i+1)*(i+1)/225));
    su_box(d,0,top,SU_W,to-top,0,T_BG,0xdc);
}
static void t_list(struct display_list *d,int v)
{
    int o=v==1?-14:-12;
    nscrim(d,270+o);su_tabs(d,&style,293+o);vcards(d,o);
    if(v==1){st_tri(d,360,419,6,2,T_CREAM);q_tool(d,446,3);q_more(d,467);}
    if(v==2){notch(d,423,360);t_row(d,457,-1,0);}
    if(v==3)t_row(d,449,-1,1);
}
static void t_tools(struct display_list *d,int v,int at)
{
    int x;
    if(v==1){nscrim(d,316);t_recipe(d,332);t_row(d,372,at,0);t_picked(d,372,at,&x);st_tri(d,x,436,7,2,T_CREAM);q_more(d,466);}
    if(v==2){t_scrim(d,300,480);t_recipe(d,316);t_row(d,356,at,0);t_picked(d,356,at,&x);notch(d,421,NX(at));}
    if(v==3){
        int t=order[at];x=NX(at);
        nscrim(d,326);t_recipe(d,342);t_row(d,388,at,1);
        su_box(d,x-39,354,78,74,12,T_CREAM,255);st_tri(d,x,433,9,2,T_CREAM);
        nsign(d,t,x,t==WT_ISO?392:382,t==WT_ISO?25:20,T_BG);if(t!=WT_ISO)su_mid(d,x,420,17,74,T_BG,vshort[t]);
        if(nused>>t&1)st_dot(d,x+30,363,3,0xb0601cu);
        q_more(d,466);
    }
}
static void t_peek(struct display_list *d){su_box(d,0,436,SU_W,44,0,T_BG,0x60);}      /* the heading that peeks out, quiet */
static void t_open(struct display_list *d,int top,int v,int at)
{
    if(v!=2){q_round(d,top,1);return;}
    for(int i=0;i<8;i++)su_box(d,0,top+14-36+i*4,SU_W,4,0,T_BG,(unsigned)(i<4?24*(i+1):(8-i)*24));
    int y=top+14-16,w=display_advance(15,su_title(&style,C(1)));
    su_txt(d,28,y+5,15,w+4,T_MUTED,su_title(&style,C(1)));
    nsign(d,order[at],NX(at),y-1,11,T_CREAM);notch(d,top+14-2,NX(at));
    q_more(d,466);q_views(d,471);
}
/* The owner's other idea: the recipes across the top as Studio's header, only the name of it left once the tools are open */
static void h_top(struct display_list *d,int to)
{
    su_box(d,0,0,SU_W,to,0,T_BG,0xdc);
    for(int i=0;i<14;i++)su_box(d,0,to+i*3,SU_W,3,0,T_BG,(unsigned)(0xdc*(14-i)*(14-i)/225));
}
static void h_name(struct display_list *d)
{
    for(int i=0;i<12;i++)su_box(d,0,i*4,SU_W,4,0,T_BG,(unsigned)(0xb0*(12-i)/12));
    su_mid(d,360,26,16,400,T_CREAM,su_title(&style,C(1)));
}
static void h_list(struct display_list *d)
{
    h_top(d,160);su_tabs(d,&style,30);vcards(d,-264);
    nscrim(d,424);t_row(d,449,-1,1);
}
static void h_tools(struct display_list *d,int at)
{
    int t=order[at],x=NX(at);
    h_name(d);nscrim(d,344);t_row(d,388,at,1);
    su_box(d,x-39,354,78,74,12,T_CREAM,255);st_tri(d,x,433,9,2,T_CREAM);
    nsign(d,t,x,t==WT_ISO?392:382,t==WT_ISO?25:20,T_BG);if(t!=WT_ISO)su_mid(d,x,420,17,74,T_BG,vshort[t]);
    if(nused>>t&1)st_dot(d,x+30,363,3,0xb0601cu);
    q_more(d,466);
}
/* Riffs on the notched line (the owner, 1 January): everything at the foot, the recipe's own actions above the recipes (Up), and
 * Copy a tool in and Undo at the end of the tools' row, so that there is no More. 1: a line above and one below. 2: the line rises
 * round what is picked, as a folder's tab. 3: the words stand in the line */
#define MX(i) (60+(i)*60)
static const char *m_name(int i){return i<9?nn[order[i]]:i==9?"Copy a tool in":"Undo changes";}
static void m_sign(struct display_list *d,int i,int x,int y,int r,unsigned c)
{
    if(i<9){nsign(d,order[i],x,order[i]==WT_ISO&&r>20?y+2:y,r,c);return;}
    int k=r*3/4,w=r*10/16<7?7:r*10/16;
    if(i==9){                                              /* an arrow into a tray */
        int a[]={x-k,y+k/3,x-k,y+k,x+k,y+k,x+k,y+k/3},b[]={x,y-k,x,y+k/3},h[]={x-k/2,y-k/5,x,y+k/3,x+k/2,y-k/5};
        st_polyline(d,a,4,w,c);st_polyline(d,b,2,w,c);st_polyline(d,h,3,w,c);
    }else{                                                 /* an arrow that turns back */
        int a[]={x-k,y-k/3,x+k/3,y-k/3,x+k*3/4,y-k/8,x+k,y+k/3,x+k*3/4,y+k*3/4,x+k/3,y+k,x-k/3,y+k},h[]={x-k/2,y-k*5/6,x-k,y-k/3,x-k/2,y+k/6};
        st_polyline(d,a,7,w,c);st_polyline(d,h,3,w,c);
    }
}
static void m_row(struct display_list *d,int y,int skip,int dots)
{
    for(int i=0;i<11;i++)if(i!=skip){m_sign(d,i,MX(i),y,15,T_MUTED);if(dots&&i<9&&nused>>order[i]&1)st_dot(d,MX(i)+20,y-13,3,T_GOLD);}
    su_box(d,MX(8)+29,y-12,2,24,0,T_LINE,255);
}
static int m_clamp(int x,int w){return x-w/2<20?20+w/2:x+w/2>700?700-w/2:x;}
static void m_line(struct display_list *d,int y,int x,int dip,unsigned c)      /* dip: 11 down, -11 up, 0 none */
{
    int p[]={2,y,x-16,y,x,y+dip,x+16,y,718,y};
    st_polyline(d,p,5,7,c);
}
static void m_tab(struct display_list *d,int y,int a,int b,int top)
{
    int p[]={2,y,a,y,a,top+8,a+8,top,b-8,top,b,top+8,b,y,718,y};
    su_box(d,a,top,b-a,y-top,8,T_BG,0xa0);st_polyline(d,p,8,7,T_CREAM);
}
static void m_word(struct display_list *d,int y,int x,int size,const char *t,int dir)     /* in the line: dir 0 up, 2 down, -1 no arrow */
{
    int w=display_advance(size,t),k=dir<0?0:20,h=(w+k)/2+12;x=m_clamp(x,2*h);
    int a[]={2,y,x-h,y},b[]={x+h,y,718,y};
    if(x-h>4)st_polyline(d,a,2,7,T_CREAM);
    if(x+h<716)st_polyline(d,b,2,7,T_CREAM);
    su_txt(d,x-h+12,y+size*3/8,size,w+4,T_CREAM,t);if(dir>=0)st_tri(d,x+h-18,y,6,dir,T_CREAM);
}
static void m_under(struct display_list *d,int y){su_box(d,0,y,SU_W,480-y,0,T_BG,0x70);}
static void m_list(struct display_list *d,int v)
{
    int o=v==2?-8:-14;
    if(v==1){
        nscrim(d,216);su_mid(d,360,232,14,660,T_MUTED,"New from this    Rename    Favourite    Delete    Add recipes");
        m_line(d,253,360,-11,T_CREAM);
    }else if(v==3){nscrim(d,232);m_word(d,245,360,15,"New, rename, delete",0);}
    else nscrim(d,262);
    su_tabs(d,&style,293+o+(v==2?0:-1));
    if(v==2){
        m_under(d,431);noedge=1;m_tab(d,431,250,470,303);vcards(d,o);noedge=0;
        st_tri(d,462,280,5,0,T_CREAM);su_txt(d,474,285,14,160,T_CREAM,"New, rename, delete");
        st_tri(d,650,280,5,2,T_CREAM);su_txt(d,662,285,14,50,T_CREAM,"Edit");
    }else{vcards(d,o);m_under(d,v==3?428:424);if(v==1)m_line(d,424,360,11,T_CREAM);else m_word(d,428,360,15,"Edit",2);}
    m_row(d,v==1?458:459,-1,1);
}
static void m_actions(struct display_list *d,int v)
{
    static const char *const an[8]={"Recipe card","Photo","Add recipes","Settings","New from this","Rename","Delete","Favourite"};
    nscrim(d,316);
    for(int i=0;i<8;i++){
        int x=102+i%4*172,y=i/4?394:346,on=i==4;
        if(on){su_box(d,x-76,y-25,152,38,ST_R,T_RAISED,255);su_edge(d,x-76,y-25,152,38,ST_R,T_CREAM,10);}
        su_mid(d,x,y,16,150,on?T_CREAM:T_MUTED,an[i]);
    }
    const char *t=su_title(&style,C(1));int w=display_advance(20,t);
    m_under(d,430);
    if(v==1){m_line(d,430,360,-11,T_CREAM);su_mid(d,360,463,20,300,T_CREAM,t);}
    if(v==2){                                              /* the tab hangs down round the recipe's name */
        int a=360-w/2-22,b=360+w/2+22,p[]={2,426,a,426,a,464,a+8,472,b-8,472,b,464,b,426,718,426};
        st_polyline(d,p,8,7,T_CREAM);su_mid(d,360,457,20,300,T_CREAM,t);
    }
    if(v==3)m_word(d,444,360,20,t,-1);
}
static void m_tools(struct display_list *d,int v,int at)
{
    const char *n=v!=2?m_name(at):at<9?vshort[order[at]]:at==9?"Copy in":"Undo";int w=display_advance(22,n),x=MX(at),t=m_clamp(x,w+(v==2?28:0));
    if(v==1){nscrim(d,300);t_recipe(d,314);m_line(d,325,360,8,T_LINE);m_row(d,362,at,1);m_sign(d,at,x,362,24,T_CREAM);su_mid(d,t,409,22,w+4,T_CREAM,n);m_under(d,422);m_line(d,422,x,11,T_CREAM);}
    if(v==2){
        int h=w/2+14;if(h<36)h=36;t=m_clamp(x,2*h);
        nscrim(d,304);t_recipe(d,318);m_under(d,424);m_tab(d,424,t-h,t+h,334);
        for(int i=0;i<11;i++)if(i!=at){int q=i<at?at<2?t-h-26:50+i*(t-h-76)/(at-1):at>8?t+h+24:670-(10-i)*(644-t-h)/(9-at);     /* the rest close up beside the tab */
            m_sign(d,i,q,376,15,T_MUTED);if(i<9&&nused>>order[i]&1)st_dot(d,q+20,363,3,T_GOLD);}
        m_sign(d,at,t,364,22,T_CREAM);su_mid(d,t,411,22,w+4,T_CREAM,n);
    }
    if(v==3){nscrim(d,322);t_recipe(d,336);m_row(d,378,at,1);m_sign(d,at,x,376,24,T_CREAM);m_under(d,420);m_word(d,420,x,20,n,2);}
    if(at==9)su_mid(d,360,461,16,660,T_MUTED,"HSL, a curve or any tool from another recipe");
}
static void m_open(struct display_list *d,int top,int v,int at)
{
    int y=top+12,x=MX(at),w=display_advance(15,su_title(&style,C(1)));
    for(int i=0;i<8;i++)su_box(d,0,y-34+i*4,SU_W,4,0,T_BG,(unsigned)(i<4?24*(i+1):(8-i)*24));
    su_txt(d,28,y-9,15,w+4,T_MUTED,su_title(&style,C(1)));
    if(v==1){m_sign(d,at,x,y-15,11,T_CREAM);m_line(d,y,x,11,T_CREAM);}
    if(v==2){m_tab(d,y,x-24,x+24,y-32);m_sign(d,at,x,y-15,11,T_CREAM);}
    if(v==3)m_word(d,y-4,x,16,m_name(at),-1);
    q_views(d,471);
}
/* The tab and the words together (the owner, 1 January): what is picked stands in a white tab whose foot says where Down goes, and on
 * the recipe's its top where Up goes; choices of a list or a view are the same tabs in a quiet line */
static void w_part(struct display_list *d,int y,int x,int size,const char *t,int dir)
{
    int w=display_advance(size,t),k=dir<0?0:18,l=x-(w+k)/2;
    su_txt(d,l,y+size*3/8,size,w+4,T_CREAM,t);if(dir>=0)st_tri(d,l+w+12,y,5,dir,T_CREAM);
}
static void w_tab(struct display_list *d,int y,int a,int b,int top,const char *up,const char *down,int size,int dir)
{
    int c=(a+b)/2;
    su_box(d,a,top,b-a,y-top,8,T_BG,0xa0);
    if(up){
        int g=(display_advance(13,up)+18)/2+7,p[]={2,y,a,y,a,top+8,a+8,top,c-g,top},q[]={c+g,top,b-8,top,b,top+8,b,y,718,y};
        st_polyline(d,p,5,7,T_CREAM);st_polyline(d,q,5,7,T_CREAM);w_part(d,top,c,13,up,0);
    }else{int p[]={2,y,a,y,a,top+8,a+8,top,b-8,top,b,top+8,b,y,718,y};st_polyline(d,p,8,7,T_CREAM);}
    if(down)w_part(d,y,c,size,down,dir);
}
#define T_QUIET 0x5a6580u
static void w_lists(struct display_list *d,int y)          /* the quiet tabs; y their line */
{
    static const char *const t[LIB_TABS_ALL]={"Colour","Mono","Camera","Art","Film","Add recipes"};
    int x=70;
    g_dial_sign(d,30,y-10,0,T_CREAM);
    for(int i=0;i<lib_tab_count();i++){
        const char *n=t[lib_tab_at(i)];int w=display_advance(15,n),on=lib_tab_at(i)==style.lib->tab;
        su_txt(d,x,y-7,15,w+4,on?T_CREAM:T_MUTED,n);
        if(on){int a=x-10,b=x+w+10,p[]={2,y,a,y,a,y-18,a+6,y-24,b-6,y-24,b,y-18,b,y,718,y};st_polyline(d,p,8,6,T_QUIET);}
        x+=w+24;
    }
}
static void w_views(struct display_list *d)                /* the same, hanging: the views are below the page */
{
    static const char *const v[2][3]={{"One","All","Wheel"},{"Wheels","Blend"}};
    int g=style.ws_tool==WT_SPLIT,x=686,a=0,b=0,y=453;
    for(int i=g?1:2;i>=0;i--){int w=display_advance(14,v[g][i]);su_txt(d,x-w,y+17,14,w+2,i?T_MUTED:T_CREAM,v[g][i]);if(!i){a=x-w-10;b=x+10;}x-=w+24;}
    int p[]={2,y,a,y,a,y+17,a+6,y+23,b-6,y+23,b,y+17,b,y,718,y};st_polyline(d,p,8,6,T_QUIET);
    int kw=display_advance(10,"INFO")+10;x=a-kw-8;su_box(d,x,y+4,kw,17,5,T_LINE,0xc0);su_mid(d,x+kw/2,y+16,10,kw,T_MUTED,"INFO");
}
static void w_list(struct display_list *d,const char *up)
{
    nscrim(d,262);w_lists(d,289);
    m_under(d,434);noedge=1;w_tab(d,434,250,470,303,up,"Edit",15,2);vcards(d,-5);noedge=0;
    m_row(d,461,-1,1);
}
static void w_tools(struct display_list *d,int at)
{
    const char *n=at<9?vshort[order[at]]:at==9?"Copy in":"Undo";
    int h=(display_advance(20,n)+18)/2+15,t;if(h<36)h=36;t=m_clamp(MX(at),2*h);
    nscrim(d,326);t_recipe(d,340);m_under(d,426);w_tab(d,426,t-h,t+h,354,0,n,20,at<10?2:-1);      /* Undo: OK alone, nothing opens */
    for(int i=0;i<11;i++)if(i!=at){
        int q=i<at?at<2?t-h-26:50+i*(t-h-76)/(at-1):at>8?t+h+24:670-(10-i)*(644-t-h)/(9-at);
        m_sign(d,i,q,388,15,T_MUTED);if(i<9&&nused>>order[i]&1)st_dot(d,q+20,375,3,T_GOLD);
    }
    m_sign(d,at,t,384,22,T_CREAM);
    if(at==9)su_mid(d,360,463,16,660,T_MUTED,"HSL, a curve or any tool from another recipe");
}
static void w_open(struct display_list *d,int top,int at)
{
    int y=top+12,x=MX(at),w=display_advance(15,su_title(&style,C(1)));
    for(int i=0;i<8;i++)su_box(d,0,y-34+i*4,SU_W,4,0,T_BG,(unsigned)(i<4?24*(i+1):(8-i)*24));
    su_txt(d,28,y-9,15,w+4,T_MUTED,su_title(&style,C(1)));
    w_tab(d,y,x-24,x+24,y-32,0,0,0,0);m_sign(d,at,x,y-15,11,T_CREAM);w_views(d);
}
static void w_actions(struct display_list *d,int at)       /* two rows of four; the row in use comes down to the line */
{
    static const char *const an[8]={"New from this","Rename","Delete","Favourite","Recipe card","Photo","Add recipes","Settings"};
    nscrim(d,328);m_under(d,424);
    for(int i=0;i<8;i++){
        int x=104+i%4*171,near=i/4==at/4,w=display_advance(18,an[i]);
        if(i==at){w_tab(d,424,x-w/2-14,x+w/2+14,372,0,"OK",15,-1);su_mid(d,x,403,18,w+4,T_CREAM,an[i]);}
        else su_mid(d,x,near?402:352,16,160,T_MUTED,an[i]);
    }
    int w=display_advance(15,su_title(&style,C(1)));
    su_mid(d,352,461,15,300,T_MUTED,su_title(&style,C(1)));st_tri(d,352+w/2+14,456,5,2,T_MUTED);
}
static void shot(const char *name,int what,int a,int b)
{
    struct display_list d;
    if(!sk_lib()){ws_value(&wsd,&nv);nused=su_used(&style,&nv);}
    display_begin_full(&d,nb2,sizeof(nb2));strip_frame(&d,&style);su.hot=1;     /* sets what the pages read */
    display_begin_full(&d,nb,sizeof(nb));st_nhits=0;
    if(what==0){npage(&d);ncollapsed(&d,a);}
    if(what==1)nbar1(&d,a);
    if(what==2)nbar2(&d,a,b);
    if(what==3)nmore(&d);
    if(what==4)nwall(&d,a,b);
    if(what==6)nlist(&d,a);
    if(what==7)vlist(&d);
    if(what==8)vbar_a(&d,a);
    if(what==9)vbar_b(&d,a);
    if(what==10)vbar_c(&d,a);
    if(what==11)npage(&d);
    if(what==12)vd_list(&d);
    if(what==13)vd_tools(&d,a);
    if(what==14)vd_page(&d,a,b);
    if(what==15)vd_more(&d);
    if(what==16)q_list(&d,a);
    if(what==17)q_tools(&d,a,b);
    if(what==18)q_round(&d,a,b);
    if(what==19)q_more_open(&d);
    if(what==20)t_list(&d,a);
    if(what==21)t_tools(&d,a,b);
    if(what==22)t_open(&d,b==5?178:276,a,b);
    if(what==23)t_peek(&d);
    if(what==27)m_list(&d,a);
    if(what==28)m_actions(&d,a);
    if(what==29)m_tools(&d,a,b);
    if(what==30)m_open(&d,178,a,b);
    if(what==31)w_list(&d,a?"New from this":"New, rename");
    if(what==32)w_tools(&d,a);
    if(what==33)w_open(&d,a==5?178:276,a);
    if(what==34)w_actions(&d,a);
    if(what==24)h_list(&d);
    if(what==25)h_tools(&d,a);
    if(what==26){h_name(&d);q_more(&d,466);q_views(&d,471);}
    if(what==5)strip_frame(&d,&style);
    u32 n=display_finish(&d);CHECK(n);
    CHECK(rd16(nb+8)<=STUDIO_REC_BUDGET && rd32(nb+12)<=STUDIO_BYTE_BUDGET);
    char p[40];snprintf(p,sizeof(p),"%s.bin",name);capture(p,nb,64+rd32(nb+12));
}
static int np;
static void P(u32 k){K(k);np++;}
static void today(void){                    /* the keys as they are, against nav_count.py */
    static const int tn[9]={6,5,4,1,4,5,6,7,8},an[9]={10,11,12,13,12,11,12,13,14};
    for(int i=0;i<9;i++){
        to_lists();look(C(1));np=0;P(OMK_KEY_DOWN);
        if(i!=3){P(OMK_KEY_MENU);for(int k=3;k!=i;k+=i>k?1:-1)P(i>k?OMK_KEY_RIGHT:OMK_KEY_LEFT);P(OMK_KEY_UP);}
        CHECK(!SK.rail && sk_place()==i+1);EQ(np,tn[i]);
    }
    for(int i=0;i<9;i++){
        to_lists();look(C(1));SK.grid=0;np=0;P(OMK_KEY_DOWN);P(OMK_KEY_MENU);for(int k=0;k<6;k++)P(OMK_KEY_RIGHT);P(OMK_KEY_UP);
        CHECK(sk_more()&&!SK.rail);
        int by=i>=4;if(by)P(OMK_KEY_DOWN);
        for(int k=by?5:0;k!=i;k+=i>k?1:-1)P(i>k?OMK_KEY_RIGHT:OMK_KEY_LEFT);
        CHECK(SK.grid==i);np++;EQ(np,an[i]);    /* and OK */
    }
}
int main(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_fake,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256];
    (void)studio_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;
    card_recipes();CHECK(studio_on && SK.on);
    block=tables;deltas=adjustments;tone=tone_nodes;shown=OMK_PROF_COLOR(1);
    reboot();open_visit();fprintf(stderr,"films %d of %d looks, %d recipes\n",film_looks,nlooks,nlooks-imported);today();
    to_lists();look(C(1));shot("now_list",5,0,0);K(OMK_KEY_DOWN);SK.grid=1;
    shot("c1",0,0,0);shot("c2",0,1,0);
    K(OMK_KEY_MENU);shot("now_bar",5,0,0);K(OMK_KEY_UP);shot("dp3",11,0,0);K(OMK_KEY_MENU);shot("g1a",1,3,0);shot("g1b",1,5,0);shot("g1c",1,8,0);
    shot("g2a",2,1,1);shot("g2b",2,1,3);shot("g2c",2,0,0);shot("g2d",2,2,0);
    shot("w3a",4,0,3);shot("w3b",4,1,0);shot("w3d",4,1,3);shot("w3c",4,2,1);
    K(OMK_KEY_RIGHT);K(OMK_KEY_RIGHT);K(OMK_KEY_UP);shot("o1",0,0,0);shot("o2",0,1,0);shot("o3",0,2,0);
    shot("dp5",11,0,0);
    place(sk_places()-1);K(OMK_KEY_UP);SK.grid=1;strip_prepare();sk_draw();shot("more",3,0,0);
    to_lists();shot("l1",6,0,0);shot("l2",6,1,0);
    /* the variations: nused is the recipe's from here on */
    unsigned u=nused;
    look(C(1));shot("v_list",7,0,0);
    for(int i=0;i<9;i++){char q[3][8];for(int k=0;k<3;k++){snprintf(q[k],8,"v%c%d",'a'+k,i);shot(q[k],8+k,i,0);}}
    shot("d_list",12,0,0);shot("d_tools",13,3,0);shot("d_r3",14,276,3);shot("d_r5",14,178,5);shot("d_more",15,0,0);
    shot("qd_list",16,1,0);shot("qd_t3",17,3,1);shot("qd_t5",17,5,1);shot("qa_list",16,0,0);shot("qa_t3",17,3,0);shot("qa_t5",17,5,0);shot("q_more",19,0,0);
    style.ws_tool=WT_COLOUR;shot("qd_r3",18,276,1);shot("qa_r3",18,276,0);style.ws_tool=WT_SPLIT;shot("qd_r5",18,178,1);shot("qa_r5",18,178,0);
    for(int v=1;v<4;v++){
        char q[12];
        snprintf(q,12,"t%d_list",v);shot(q,20,v,0);
        for(int k=3;k<6;k+=2){snprintf(q,12,"t%d_t%d",v,k);shot(q,21,v,k);style.ws_tool=order[k];snprintf(q,12,"t%d_r%d",v,k);shot(q,22,v,k);}
    }
    shot("t_peek",23,0,0);
    shot("h_list",24,0,0);shot("h_t3",25,3,0);shot("h_t5",25,5,0);style.ws_tool=order[5];shot("h_r5",26,0,0);
    for(int v=1;v<4;v++){
        char q[12];
        snprintf(q,12,"m%d_list",v);shot(q,27,v,0);snprintf(q,12,"m%d_act",v);shot(q,28,v,0);snprintf(q,12,"m%d_r5",v);shot(q,30,v,5);
        for(int k=3;k<10;k++){snprintf(q,12,"m%d_t%d",v,k);shot(q,29,v,k);}
    }
    shot("w_list",31,0,0);for(int i=0;i<8;i++){char q[8];snprintf(q,8,"w_a%d",i);shot(q,34,i,0);}
    for(int i=0;i<11;i++){char q[8];snprintf(q,8,"w_t%d",i);shot(q,32,i,0);}
    style.ws_tool=WT_COLOUR;shot("w_r3",33,3,0);style.ws_tool=WT_SPLIT;shot("w_r5",33,5,0);
    film(1);nused=0;shot("w_film",31,1,0);shot("v_film",7,0,0);nused=u;
    puts(failed?"FAILED":"ok");return failed;
}
