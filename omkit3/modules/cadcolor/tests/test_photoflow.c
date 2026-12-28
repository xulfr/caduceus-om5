/* D118, a saved photo in place of Live View: the key events the camera delivers, on a card with the bank of looks and photos
 * in two folders of DCIM. Checks: which photo is next (numbers with gaps, folders without a JPEG, the ends), the photo on the
 * screen as it is and under a recipe, a change in a tool on it at once, both lists' ways in, the visit's end, and a card
 * without photos, a damaged one, a core without the service. The harness is test_studioflow.c's */
#ifndef PHOTO_MAIN                          /* test_photoraw.c has its own, and a camera that develops */
#define PHOTO_MAIN main
#define PHOTO_RAW 0,0
#define PHOTO_CADDRV
#define PHOTO_FLOWS browse_flow();tuned_flow();more_photo_flow();none_flow();
#endif
#define STRIP_MAIN strip_main
#include "test_stripflow.c"
#include "photo_fixture.h"

static struct {const char *folder,*name;int kind;} dcim[]={     /* kind 0 the fixture, 1 damaged, 2 gone */
    {"100OMSYS","PC240098.JPG",0},{"100OMSYS","PC240103.JPG",0},{"100OMSYS","PC240103.ORF",0},{"100OMSYS","_C249999.JPG",0},
    {"101OMSYS","PC250004.ORF",0},{"103MINE1","PC260001.JPG",0},{"103MINE1","PC260110.JPG",1},{"103MINE1","PC260112.JPG",0}};
#define PHOTOS (int)(sizeof(dcim)/sizeof(dcim[0]))
static int fits(const char *mask,const char *name){
    for(;*mask;mask++,name++){
        if(*mask=='?'){if(!*name||*name=='.')return 0;}
        else if(*mask!=*name)return 0;
    }
    return !*name;
}
static int finds,shows,photo_file_open,is_busy;
static struct omk_file photo_f;
static u8 photo_bad[sizeof(photo_file)];
static int find_photo(omk_mod *m,const char *folder,const char *mask,char name[13],u32 *size){
    (void)m;finds++;
    for(int i=0;i<PHOTOS;i++)if(dcim[i].kind!=2&&(folder?!strcmp(dcim[i].folder,folder)&&fits(mask,dcim[i].name):fits(mask,dcim[i].folder))){
        strcpy(name,folder?dcim[i].name:dcim[i].folder);if(size)*size=sizeof(photo_file);return 1;}
    return 0;
}
static omk_file *open_photo(omk_mod *m,const char *folder,const char *name){
    (void)m;
    for(int i=0;i<PHOTOS;i++)if(dcim[i].kind!=2&&!strcmp(dcim[i].folder,folder)&&!strcmp(dcim[i].name,name)){
        CHECK(!photo_file_open);photo_file_open=1;
        memcpy(photo_f.data,dcim[i].kind?photo_bad:photo_file,sizeof(photo_file));photo_f.len=sizeof(photo_file);photo_f.pos=0;return &photo_f;}
    return NULL;
}
static int seek_photo(omk_mod *m,omk_file *f,u32 at){(void)m;if(at>f->len)return -1;f->pos=at;return 0;}
static void close_photo(omk_file *f){if(f==&photo_f)photo_file_open=0;else close_file(f);}
static void *alloc_photo(omk_mod *m,u32 size){(void)m;return calloc(1,size);}
static const omk_photo_layer *layer;
static omk_photo_layer layer_now;
static int show_photo(omk_mod *m,const omk_photo_layer *l){(void)m;shows++;layer=0;if(l){layer_now=*l;layer=&layer_now;CHECK(l->w==512&&l->h==384&&l->sw==512&&l->scale==320);}return 0;}
static int busy_photo(const void *p){(void)p;return is_busy;}
static int asked;
/* Tables of the camera's kind: a straight gamma and tone, a gain that grows with the saturations, twelve windows */
static void w16(u8 *b,int at,int v){b[at]=(u8)v;b[at+1]=(u8)((unsigned)v>>8);}
static int tables_photo(omk_mod *m,const omk_photo_look *k,u8 *b){
    int sat=0;(void)m;asked=(int)k->mode;
    memset(b,0,OMK_ISPB_SIZE);w16(b,0,1);w16(b,OMK_ISPB_PRESENT,31);
    for(int i=0;i<9;i++)w16(b,OMK_ISPB_MATRIX+2*i,i%4?0:128);
    for(int i=0;i<12;i++)sat+=k->sat[i];
    w16(b,OMK_ISPB_CB,144+4*sat);w16(b,OMK_ISPB_CR,182+5*sat);
    for(int i=0;i<256;i++){for(int c=0;c<3;c++)w16(b,OMK_ISPB_GAMMA+512*c+2*i,i*16);w16(b,OMK_ISPB_TONE+2*i,i*4);}
    w16(b,OMK_ISPB_SECTOR_MASK,0xfff);
    for(int r=0;r<12;r++){
        int at=OMK_ISPB_SECTORS+24*r;w16(b,at,(r%6)*5461+r/6*2730);w16(b,at+2,5461);w16(b,at+6,1023);
        for(int i=0;i<7*16;i++)w16(b,OMK_ISPB_PROFILES+224*r+2*i,8000);
    }
    return 0;
}
static const omk_photo photo_fake={OMK_PHOTO_VERSION,sizeof(omk_photo),find_photo,open_photo,seek_photo,alloc_photo,show_photo,busy_photo,tables_photo,PHOTO_RAW};
static int find_service(omk_mod *m,const char *name,u32 v,const void **t,u32 *size){
    (void)m;
    if(strcmp(name,OMK_PHOTO_SVC)||v>OMK_PHOTO_VERSION)return -1;
    *t=&photo_fake;*size=sizeof(photo_fake);return 0;
}
static u32 waited;                          /* the wake asked for */
static int wake_photo(omk_mod *m,u32 gen,u32 ms){(void)m;CHECK(gen==visit&&visit);waited=ms;return 0;}
static int turns(void){                     /* the core task and the screen's timer until nothing is left */
    int n=0;
    while(n<500){
        if(queued)flush_job();
        if(!waited)break;
        waited=0;n++;
        press_raw(OMK_KEY_WAKE,0);
    }
    CHECK(n<500);return n;
}
static u32 pixel(int x,int y){              /* of the 512 x 384 on the screen, from its top */
    return ((const u32 *)layer->pixels)[omk_photo_at((u32)x,(u32)(383-y),512)];
}
static int near_to(u32 p,int r,int g,int b){
    int d=abs((int)(p>>24)-r)+abs((int)(p>>16&255)-g)+abs((int)(p>>8&255)-b);
    if(d>18)fprintf(stderr,"%d %d %d, not %d %d %d\n",(int)(p>>24),(int)(p>>16&255),(int)(p>>8&255),r,g,b);
    return d<=18;
}

static void browse_flow(void){
    open_visit();look(1);
    CHECK(!ph.on&&!layer&&!strcmp(style.photo_name,"Live View"));
    K(OMK_KEY_UP);front(SI_COUNT);EQ(so_item[SK.opt],SI_PHOTO);snapshot("options_photo");
    K(OMK_KEY_OK);CHECK(SK.sub==SB_PHOTO&&ph.on&&!layer);snapshot("photo_wait");
    CHECK(!strcmp(style.photo_say,"Reading the photo"));
    turns();CHECK(layer&&ph.num==112&&!strcmp(ph.folder,"103MINE1")&&!photo_file_open);snapshot("photo");
    CHECK(style.photo_cover&&!strcmp(style.photo_name,"PC260112.JPG")&&!strcmp(style.photo_say,"Taken in Colour Profile 1. Colours it already has stay."));
    front(-1);turns();EQ(ph.num,112);CHECK(layer&&!ph.fail);     /* the newest: no newer */
    front(1);turns();EQ(ph.num,110);EQ(ph.fail,PHF_READ);snapshot("photo_bad");
    front(1);turns();EQ(ph.num,1);CHECK(!ph.fail);
    front(1);turns();EQ(ph.num,9999);CHECK(!strcmp(ph.folder,"100OMSYS"));     /* 101 has a RAW alone */
    front(2);turns();EQ(ph.num,98);
    front(5);turns();EQ(ph.num,98);CHECK(!ph.fail&&!ph_waits());     /* the oldest */
    front(-4);turns();EQ(ph.num,110);CHECK(!strcmp(ph.folder,"103MINE1"));
    finds=0;front(-1);turns();EQ(ph.num,112);CHECK(finds<200&&!ph.fail);
    K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS&&layer);K(OMK_KEY_MENU);CHECK(!SK.sub&&layer&&visit);snapshot("looks_photo");
}
static void tuned_flow(void){
    u32 was,now;
    int n;
    /* the picture is turned as the EXIF says: stored red top left, it is top right, and bars are beside it */
    ph.go=0;look(0);turns();
    K(OMK_KEY_DOWN);turns();CHECK(!sk_lib());
    if(sk_tool()!=WT_COLOUR)tool(WT_COLOUR);
    was=pixel(256+70,100);CHECK(!(pixel(20,200)>>8)&&!(pixel(500,200)>>8)&&(was>>24)>120);
    /* a saturation in the tools: on the photo within its turns, on the other texture; the camera is not asked for a picture */
    {const void *t=layer->pixels;n=shows;
     row_at(1);front(-3);turns();now=pixel(256+70,100);CHECK(now!=was&&layer->pixels!=t&&shows==n+1);EQ(asked,11);
     is_busy=1;front(3);for(int i=0;i<3;i++){if(queued)flush_job();press_raw(OMK_KEY_WAKE,0);}CHECK(shows==n+1);is_busy=0;
     turns();CHECK(layer->pixels==t&&pixel(256+70,100)==was);}
    front(1);turns();K(OMK_KEY_INFO);n=shows;K(OMK_KEY_INFO);turns();EQ(shows,n);     /* nothing changed: nothing painted */
    /* a black and white recipe, a camera mode it knows and one it does not: the photo as it is */
    to_lists();rest();turns();rear(1);EQ(lib.tab,LT_MONO);front(1);turns();now=pixel(256+70,100);CHECK(near_to(now,(int)(now>>24),(int)(now>>24),(int)(now>>24)));
    rear(1);EQ(lib.tab,LT_CAMERA);
    for(int r=0;r<lib.n;r++){front(-20);front(r);turns();EQ(ph_now.kind==PHL_MODE,stock_mode[LR_MODE_INDEX(sk_item())]<=2||stock_mode[LR_MODE_INDEX(sk_item())]==5);}
    rear(1);EQ(lib.tab,LT_ART);turns();CHECK(ph_now.kind==PHL_SAME);CHECK(near_to(pixel(256+70,100),200,30,30));
    rear(-3);EQ(lib.tab,LT_COLOUR);
}
static void more_photo_flow(void){
    /* from More, and Live View again: at once, and the same photo back without reading it */
    look(1);K(OMK_KEY_DOWN);turns();
    more_at(SI_PHOTO);snapshot("more_photo");K(OMK_KEY_OK);CHECK(SK.sub==SB_PHOTO);turns();snapshot("photo_tools");
    rear(-1);CHECK(!ph.on);if(queued)flush_job();CHECK(!layer);
    int n=finds;rear(1);turns();CHECK(layer&&finds==n);
    tap(HIT_ITEM,0,-1);if(queued)flush_job();CHECK(!layer&&!ph.on);tap(HIT_ITEM,1,-1);turns();CHECK(layer);
    u32 num=ph.num;CHECK(!style.photo_close);tap(HIT_ITEM,2,-1);turns();CHECK(ph.on&&!pr.close);     /* no close-up of a JPEG */
    tap(HIT_ITEM,4,-1);turns();CHECK(ph.num!=num);tap(HIT_ITEM,3,-1);turns();EQ(ph.num,num);
    K(OMK_KEY_OK);CHECK(!SK.sub&&SK.more&&visit&&layer);
    /* the visit over: the photo off within a step, and the next visit is on Live View */
    to_lists();K(OMK_KEY_MENU);CHECK(!visit);step(0);CHECK(!layer&&!photo_file_open);waited=0;
    open_visit();CHECK(!ph.on&&!layer);step(0);CHECK(!layer);
    /* closed while a photo is read: its file too */
    K(OMK_KEY_UP);front(SI_COUNT);K(OMK_KEY_OK);front(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);
    ph_since(0);ph.state=PH_FIND;ph_open();CHECK(photo_file_open);K(OMK_KEY_MENU);CHECK(!visit);queued=0;ph.job=0;waited=0;
    step(0);CHECK(!layer&&!photo_file_open);
}
static void none_flow(void){
    for(int i=0;i<PHOTOS;i++)dcim[i].kind=2;
    ph.have=ph.loaded=0;
    open_visit();K(OMK_KEY_UP);front(SI_COUNT);K(OMK_KEY_OK);turns();EQ(ph.fail,PHF_CARD);CHECK(!layer);snapshot("photo_none");
    front(1);turns();EQ(ph.fail,PHF_CARD);
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(!visit);step(0);waited=0;
    photo=0;                                /* a core without the service */
    open_visit();K(OMK_KEY_UP);front(SI_COUNT);CHECK(!(SK.can>>SI_PHOTO&1));K(OMK_KEY_OK);CHECK(SK.sub==SB_OPTIONS&&!ph.on&&!waited);snapshot("options_nophoto");
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);
}
static u32 ms_run(void){static u32 t;return t+=4;}
int PHOTO_MAIN(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_photo,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_service,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_run,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_photo,.pm_listed=listed_fake PHOTO_CADDRV};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)studio_main;(void)strip_main;
    memcpy(photo_bad,photo_file,sizeof(photo_file));
    for(u32 i=4;i<1400;i++)photo_bad[i]=0;
    ui_ini="strip";
    api=&fake;cad=&cadfake;names_on=1;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    load_looks();mono_writable=mono_read(api,NULL,&mono_lib);mono_sync();CHECK(studio_on && SK.on && photo==&photo_fake);
    ws_autosave_on=1;block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    PHOTO_FLOWS
    free(frame);free(looks);
    if(failed)return 1;
    puts("ok");return 0;
}
