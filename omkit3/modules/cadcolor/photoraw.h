/* The RAW of the photo under Studio (omkit3/DECISIONS.md D121): part of photoshow.h, the core task's side but for `close`.
 * The JPEG with the recipe's tables is there within the dial's turn; once it has rested, the camera develops the photo's own RAW
 * with the recipe (CADDRV's raw_photo_*) and that picture takes its place, until the next turn. The RAW is read from the card
 * once. All of it is the camera's work beside Live View: here the look is given, its tables are put in force, and the picture is
 * brought from the camera's memory to the screen: whole, or its middle at full size (the close-up: grain and
 * sharpness are lost in the whole). A photo without a RAW stays as it is */
#define PR_REST_MS 400                      /* a dial that has not turned for so long rests: what "at rest" means here. A
                                               development cannot be cut short, so one is not begun at every step of a turn */
#define PR_WAKE_MS 60                       /* the screen's timer while the camera works */
enum { PR_NEW,                              /* a photo not looked at yet */
       PR_NONE,                             /* it has no RAW, or this card's core, or [CADCOLOR] photo_raw is not on */
       PR_OPEN,                             /* the camera reads it */
       PR_HAVE,                             /* there */
       PR_MAKE,                             /* being developed with pr.raw */
       PR_PAINT,                            /* the picture on its way to the texture */
       PR_FAILED };                         /* not to be had: pr.why */
static struct {
    volatile int close;                     /* the UI task's: the photo's middle at full size is wanted */
    int off;                                /* [CADCOLOR] photo_raw = off (the default, D183), or no core.photo 2 */
    int open;                               /* the camera has something of ours, or may have */
    volatile int state;
    u32 why;
    u32 gen;                                /* the look under way, its number; 0 none */
    int k;                                  /* ... the profile its tables stand in for, -1 none of ours */
    u32 seq;                                /* ... ph.look_seq as it was */
    u32 made;                               /* the ph.look_seq the camera's picture is of, 0 none */
    volatile int shown;                     /* the texture on the screen is of the RAW: 1 the whole, 2 the close-up */
    int part;                               /* what is being painted, as `shown` */
    u32 t_look,y,oy;                        /* the picture's row; the line of the texture its sum is for */
    u32 n;                                  /* ... and the rows in that sum */
    caddrv_raw_photo pic;
} pr={.k=-1};
static u32 pr_row[1024];                    /* a row of the camera's picture: 2048 pixels */
static u32 pr_sum[PH_W][3];
static u8 pr_rgb[PH_W*3];

static void pr_look_off(void)               /* Live View's tables in force again */
{
    if(pr.gen||photo_k>=0)dirty=1;
    pr.gen=0;pr.k=photo_k=-1;
}
static void pr_state(int s){pr.state=s;ph.news++;}
/* The photo goes, or Studio does. Asked again until the camera has given everything back */
static void pr_drop(void)
{
    if(pr.open){
        caddrv_raw_photo s;
        cad->raw_photo_close(self);
        if(cad->raw_photo_state(self,&s)||s.state==OMK_RAWPH_NONE)pr.open=0;
    }
    pr_look_off();
    pr.state=PR_NEW;pr.made=0;pr.shown=0;pr.why=0;
}
static int pr_close_now(void){return pr.close?2:1;}
static int pr_waits(void)
{
    if(pr.off||!ph.loaded||pr.state==PR_NONE||pr.state==PR_FAILED)return pr.open&&pr.state==PR_FAILED;
    if(pr.state==PR_HAVE&&ph_now.kind==PHL_SAME)return 0;       /* the photo as it was taken: the JPEG is that */
    return pr.state!=PR_HAVE||pr.made!=ph.look_done||pr.shown!=pr_close_now();
}
/* PC260112.JPG's RAW on the card: 1 there */
static int pr_find(char name[13])
{
    char orf[13],got[13];
    u32 size=0;
    for(int i=0;i<13;i++)orf[i]=ph.name[i];
    orf[9]='O';orf[10]='R';orf[11]='F';
    if(!photo->find(self,ph.folder,orf,got,&size)||!size)return 0;
    for(int i=0;i<13;i++)name[i]=got[i];
    return 1;
}
static void pr_fail(u32 why)
{
    pr_look_off();
    pr.why=why;
    cad->raw_photo_close(self);             /* open: until it says that all is given back (pr_drop, pr_turn) */
    pr_state(PR_FAILED);
}
/* The look on the screen given to the camera, its tables in place of the profile's it is developed as */
static void pr_give(void)
{
    caddrv_raw o=ph_now.raw;
    int mono=OMK_PROF_IS_MONO(o.prof)!=0;
    pr_look_off();
    pr.seq=ph.look_done;
    if(o.prof!=OMK_PROF_NONE&&!mono){
        photo_p=ph_now.p;
        photo_p.mono_on=0;
        photo_p.wb_ab=photo_p.wb_gm=0;      /* the camera develops with the recipe's own white balance */
        photo_p.wb_kr=photo_p.wb_kb=0;
        pr.k=photo_k=(int)OMK_PROF_NUM(o.prof)-1;
    }
    pr.made=0;
    pr.gen=cad->raw_photo_look(self,&o);
    dirty=1;                                /* the tables: raw_publish, which says raw_ready */
    if(!pr.gen){pr_fail(OMK_RAWPH_DEVELOP);return;}
    pr.t_look=api->ms();
    pr_state(PR_MAKE);
}
static u8 pr_u8(s32 v){return (u8)(v<0?0:v>255?255:v);}
/* The sums of a line of ow columns, n rows each, sw source columns: as the JPEG's colours (BT.601, the whole range) */
static void pr_line(u32 *to,u32 ow,u32 oh,u32 sw)
{
    for(u32 x=0;x<ow;x++){
        u32 c=((x+1)*sw+ow-1)/ow-(x*sw+ow-1)/ow,k=(c?c:1)*pr.n;      /* the columns pr_add put here */
        s32 y=(s32)((pr_sum[x][0]+k/2)/k),cb=(s32)((pr_sum[x][1]+k/2)/k)-128,cr=(s32)((pr_sum[x][2]+k/2)/k)-128;
        pr_rgb[3*x]=pr_u8(y+((91881*cr+32768)>>16));
        pr_rgb[3*x+1]=pr_u8(y-((22554*cb+46802*cr+32768)>>16));
        pr_rgb[3*x+2]=pr_u8(y+((116130*cb+32768)>>16));
    }
    ph_put(to,ow,oh,pr.oy,pr_rgb,ow);
    for(u32 x=0;x<ow;x++)pr_sum[x][0]=pr_sum[x][1]=pr_sum[x][2]=0;
    pr.n=0;
}
/* A row of n pixels, Y Cb Y Cr, into the sums */
static void pr_add(const u8 *s,u32 n,u32 ow)
{
    u32 x=0,at=0;
    for(u32 i=0;i<n;i++){
        const u8 *g=s+(i&~1u)*2;
        pr_sum[x][0]+=s[2*i];pr_sum[x][1]+=g[1];pr_sum[x][2]+=g[3];
        for(at+=ow;at>=n;at-=n)x++;
    }
}
/* Some rows of the picture, until the turn is over. 1 - the texture is whole */
static int pr_paint(u32 t0)
{
    int side=ph.info.turn&1;
    u32 mw=side?PH_H:PH_W,mh=side?PH_W:PH_H,sw,sh,ow,oh,at,pitch,*to=ph_face[ph.face];
    if(pr.part==2){                         /* the middle, a pixel a pixel */
        sw=ow=mw;sh=oh=mh;pitch=pr.pic.full_pitch;
        at=pr.pic.full_at+(pr.pic.full_h-sh)/2*pitch+((pr.pic.full_w-sw)/2&~1u)*2;
    }else{
        sw=pr.pic.w;sh=pr.pic.h;pitch=pr.pic.pitch;at=pr.pic.at;
        ow=mw;oh=(sh*mw+sw/2)/sw;           /* as large as the texture takes it, its shape kept */
        if(oh>mh){oh=mh;ow=(sw*mh+sh/2)/sh;}
    }
    if(!pr.y){
        if(photo->busy(to))return 0;
        for(u32 i=0;i<PH_W*PH_H;i++)to[i]=PC_PIXEL(0,0,0);     /* beside the picture: Live View does not show through */
        for(u32 x=0;x<PH_W;x++)pr_sum[x][0]=pr_sum[x][1]=pr_sum[x][2]=0;
        pr.n=pr.oy=0;
    }
    while(pr.y<sh){
        int rc=photo->image(self,pr_row,at+pr.y*pitch,sw*2);
        if(rc<0){pr_fail(OMK_RAWPH_DEVELOP);return 0;}
        if(!rc)return 0;                    /* the window to it is in use: the next turn */
        pr_add((const u8 *)pr_row,sw,ow);pr.n++;pr.y++;
        if(pr.y==sh||pr.y*oh/sh!=pr.oy){pr_line(to,ow,oh,sw);pr.oy=pr.y*oh/sh;}
        if(ph_since(t0)>=PH_TURN_MS)break;
    }
    return pr.y>=sh;
}
/* A turn of the core task with nothing left to do for the quick preview, whose look is on the screen */
static void pr_turn(u32 t0)
{
    caddrv_raw_photo s;
    char name[13];
    int rested=ph_since(ph.t_rest)>=PR_REST_MS;
    if(pr.off)return;
    if(pr.state==PR_FAILED){                /* its memory back, whenever that is */
        if(pr.open&&(cad->raw_photo_state(self,&s)||s.state==OMK_RAWPH_NONE||s.state==OMK_RAWPH_FAILED))pr.open=0;
        return;
    }
    if(pr.state==PR_NEW){
        if(!rested||api->card_busy())return;
        if(pr.open){pr_drop();return;}      /* the photo before is still being given back */
        if(!pr_find(name)){pr_state(PR_NONE);return;}
        int rc=cad->raw_photo_open(self,ph.folder,name);
        if(rc==-2)return;
        if(rc){pr.why=OMK_RAWPH_READ;pr_state(PR_FAILED);return;}
        pr.open=1;pr_state(PR_OPEN);
        return;
    }
    if(pr.state==PR_NONE||cad->raw_photo_state(self,&s))return;
    if(s.state==OMK_RAWPH_FAILED||s.state==OMK_RAWPH_END||s.state==OMK_RAWPH_NONE){
        if(s.state!=OMK_RAWPH_END){pr_fail(s.why?s.why:(u32)OMK_RAWPH_READ);}
        return;
    }
    if(pr.state==PR_OPEN){
        if(s.state!=OMK_RAWPH_HELD)return;
        pr_state(PR_HAVE);
    }
    if(pr.state==PR_MAKE){
        if(s.state!=OMK_RAWPH_HELD)return;  /* the look before a turn of the dial too: the camera cannot be stopped */
        pr_look_off();
        pr.pic=s;
        if(s.look){pr.made=pr.seq;
            api->log(self,OMK_LOG_INFO,"photo: the RAW with this look after %u ms (the development %u ms)",ph_since(pr.t_look),s.make_ms);}
        pr_state(PR_HAVE);
    }
    if(pr.state==PR_HAVE){
        if(ph_now.kind==PHL_SAME)return;
        if(pr.made!=ph.look_done){if(rested)pr_give();return;}
        if(pr.shown==pr_close_now())return;
        pr.part=pr_close_now();pr.y=0;ph.face=ph.shown==1;pr.state=PR_PAINT;
        if(!pr.pic.at||pr.pic.w>2048||!pr.pic.w||!pr.pic.h||(pr.part==2&&!pr.pic.full_at)){pr_fail(OMK_RAWPH_DEVELOP);return;}
    }
    if(pr.state==PR_PAINT){
        if(pr.made!=ph.look_done||pr.part!=pr_close_now()){pr.state=PR_HAVE;return;}
        if(!pr_paint(t0))return;
        pr.shown=pr.part;
        pr.state=PR_HAVE;
        ph_layer(ph.face+1);
    }
}
/* ---- what the screen says (the UI task) ---- */
static int pr_can(void){return !pr.off&&ph.loaded&&pr.state!=PR_NONE&&pr.state!=PR_FAILED&&ph_now.kind!=PHL_SAME;}
static const char *pr_words(void)
{
    if(pr.off||!ph.loaded||pr.state==PR_NONE||ph_now.kind==PHL_SAME)return 0;
    if(pr.state==PR_FAILED)return pr.why==OMK_RAWPH_LARGE?"A High Res Shot: seen from its JPEG alone.":"The camera could not use its RAW: seen from its JPEG.";
    if(pr.shown==2)return "The middle of the RAW at full size, with this recipe.";
    if(pr.shown)return "Its RAW, developed with this recipe by the camera.";
    return pr.state==PR_OPEN?"Seen from its JPEG while the RAW is read.":pr.state==PR_NEW?0:"Seen from its JPEG while the RAW is developed.";
}
static const char *pr_note(void)            /* beside the photo's edge, on every screen */
{
    if(!pr_can()||pr.state==PR_NEW)return 0;
    return pr.shown==2?"RAW, full size":pr.shown?"RAW":pr.state==PR_OPEN?"JPEG - reading the RAW":"JPEG - RAW to follow";
}
static void pr_start(void)                  /* the services are found */
{
    pr.off=!photo||!photo->large||!photo->image||!cad->raw_photo_open||!api->cfg_bool(self,"photo_raw",0);
}
