/* D118, a saved photo in place of Live View: the key events the camera delivers, on a card with the bank of looks and photos
 * in two folders of DCIM. Checks: which photo is next (numbers with gaps, folders without a JPEG, the ends), the photo on the
 * screen as it is and under a recipe, a change in a tool on it at once, both lists' ways in, the visit's end, and a card
 * without photos, a damaged one, a core without the service. The harness is test_studioflow.c's */
#ifndef PHOTO_MAIN                          /* test_photoraw.c has its own, and a camera that develops */
#define PHOTO_MAIN main
#define PHOTO_RAW 0,0
#define PHOTO_CADDRV
#define PHOTO_FLOWS CHECK(pr.off);browse_flow();lost_flow();tuned_flow();more_photo_flow();parts_flow();noted_flow();undo_flow();thumb_flow();none_flow();
#endif
#define STRIP_MAIN strip_main
#include "test_stripflow.c"
#include "photo_fixture.h"
#include "photo_noted.h"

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
static char photos_note[PN_MAX+1];              /* the note the next photos get (notes.h) */
static int finds,shows,photo_file_open,is_busy;
static struct omk_file photo_f;
static u8 photo_bad[sizeof(photo_file)];
static u8 noted[NOTED_MAX];                  /* kind 3: with a recipe in it */
static u32 noted_n;
static int more_steps;                      /* the UI task comes in while the core task works: asked for in the middle of a turn */
static int find_photo(omk_mod *m,const char *folder,const char *mask,char name[13],u32 *size){
    (void)m;finds++;if(more_steps){int n=more_steps;more_steps=0;ph_choose(1,n);}
    for(int i=0;i<PHOTOS;i++)if(dcim[i].kind!=2&&(folder?!strcmp(dcim[i].folder,folder)&&fits(mask,dcim[i].name):fits(mask,dcim[i].folder))){
        strcpy(name,folder?dcim[i].name:dcim[i].folder);if(size)*size=dcim[i].kind==3?noted_n:sizeof(photo_file);return 1;}
    return 0;
}
static omk_file *open_photo(omk_mod *m,const char *folder,const char *name){
    (void)m;
    for(int i=0;i<PHOTOS;i++)if(dcim[i].kind!=2&&!strcmp(dcim[i].folder,folder)&&!strcmp(dcim[i].name,name)){
        CHECK(!photo_file_open);photo_file_open=1;
        if(dcim[i].kind==3){memcpy(photo_f.data,noted,noted_n);photo_f.len=noted_n;photo_f.pos=0;return &photo_f;}
        memcpy(photo_f.data,dcim[i].kind?photo_bad:photo_file,sizeof(photo_file));photo_f.len=sizeof(photo_file);photo_f.pos=0;return &photo_f;}
    return NULL;
}
static int seek_photo(omk_mod *m,omk_file *f,u32 at){(void)m;if(at>f->len)return -1;f->pos=at;return 0;}
static void close_photo(omk_file *f){if(f==&photo_f)photo_file_open=0;else close_file(f);}
static void *alloc_photo(omk_mod *m,u32 size){(void)m;return calloc(1,size);}
static int no_work,works;
static void *work_photo(omk_mod *m,u32 size){works++;return no_work?0:alloc_photo(m,size);}
static const omk_photo_layer *layer;
static omk_photo_layer layer_now;
static int quicks,thumbs;                    /* the pictures of half the size, and the thumbnails */
static int show_photo(omk_mod *m,const omk_photo_layer *l){(void)m;shows++;layer=0;if(l){layer_now=*l;layer=&layer_now;CHECK((l->w==512&&l->h==384&&l->scale==320)||(l->w==256&&l->h==192&&l->scale==640)||(l->w==160&&l->h==120&&l->scale==1024));CHECK(l->sw==l->w&&l->sh==l->h);quicks+=l->w==256;thumbs+=l->w==160;}return 0;}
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
static const omk_photo photo_fake={OMK_PHOTO_VERSION,sizeof(omk_photo),find_photo,open_photo,seek_photo,alloc_photo,show_photo,busy_photo,tables_photo,PHOTO_RAW,work_photo};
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

static void older(int n){front(-n);}         /* the front dial back along the card, as in Play */
static void browse_flow(void){
    open_visit();look(C(1));
    CHECK(!ph.on&&!layer&&!strcmp(style.photo_name,"Live View"));
    act(SI_PHOTO);EQ(so_item[SK.opt],SI_PHOTO);snapshot("options_photo");
    CHECK(!works);                          /* nothing taken by a start, only by the first photo (D185) */
    no_work=1;K(OMK_KEY_OK);turns();EQ(ph_why(),PHF_MEMORY);CHECK(!layer&&!photo_file_open&&!strcmp(style.photo_say,"Not enough memory."));
    older(1);turns();EQ(ph_why(),PHF_MEMORY);no_work=0;older(1);turns();EQ(ph.num,112);CHECK(layer&&!ph_why());EQ(works,3);
    rear(-1);turns();CHECK(!ph.on&&!layer);ph.have=ph.loaded=0;K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS);
    K(OMK_KEY_OK);CHECK(SK.sub==SB_PHOTO&&ph.on&&!layer);snapshot("photo_wait");
    CHECK(!strcmp(style.photo_say,"Reading the photo"));
    turns();CHECK(layer&&ph.num==112&&!strcmp(ph.folder,"103MINE1")&&!photo_file_open);snapshot("photo");
    CHECK(style.photo_cover&&!strcmp(style.photo_name,"PC260112.JPG")&&!style.photo_say&&!strcmp(ph_words(),"Taken in Colour Profile 1. Colours it already has stay."));
    older(-1);turns();EQ(ph.num,112);CHECK(layer&&!ph_why());     /* the newest: no newer */
    older(1);turns();EQ(ph.num,110);EQ(ph_why(),PHF_READ);snapshot("photo_bad");
    older(1);turns();EQ(ph.num,1);CHECK(!ph_why());
    older(1);turns();EQ(ph.num,9999);CHECK(!strcmp(ph.folder,"100OMSYS"));     /* 101 has a RAW alone */
    older(2);turns();EQ(ph.num,98);
    older(5);turns();EQ(ph.num,98);CHECK(!ph_why()&&!ph_waits());     /* the oldest */
    older(-4);turns();EQ(ph.num,110);CHECK(!strcmp(ph.folder,"103MINE1"));
    finds=0;older(-1);turns();EQ(ph.num,112);CHECK(finds<200&&!ph_why());
    /* D187: steps asked while a turn goes to a photo are gone after it, none lost; those before Live View was chosen are void */
    more_steps=2;older(1);turns();EQ(ph.num,9999);CHECK(!more_steps&&!ph_asked());
    more_steps=1;older(1);turns();EQ(ph.num,98);
    older(-1);turns();EQ(ph.num,103);older(-1);turns();EQ(ph.num,9999);
    ph_choose(1,-2);ph_choose(0,0);CHECK(!ph_asked());ph_choose(1,0);CHECK(!ph_asked());older(-1);turns();EQ(ph.num,1);
    older(-1);turns();EQ(ph_why(),PHF_READ);ph_choose(0,0);CHECK(!ph_why());ph_choose(1,0);older(-1);turns();EQ(ph.num,112);CHECK(!ph_why());
    K(OMK_KEY_MENU);CHECK(SK.sub==SB_OPTIONS&&layer);K(OMK_KEY_MENU);CHECK(!SK.sub&&layer&&visit);snapshot("looks_photo");
}
/* The recipes saved while a photo is up (D461): its nodes and table are in the file's buffer and are made again, the photo is not
 * read again; also in the middle of its way in, and with Live View chosen before they are made */
static void spoil(void){rec_used(REC_BUF);memset(rec_buf,0xa5,REC_BUF);}
void lost_flow(void);
void lost_flow(void){
    static u32 was[2][512*384];
    for(int c=0;c<2;c++){look(C(c));turns();CHECK(layer&&layer->w==512);memcpy(was[c],layer->pixels,sizeof(was[c]));}
    CHECK(memcmp(was[0],was[1],sizeof(was[0]))!=0);
    for(int c=0;c<2;c++){
        int n=finds;spoil();ph_kick();turns();EQ(finds,n);CHECK(!ph.redo&&ph.loaded==PHS_WHOLE);
        look(C(c));turns();CHECK(layer&&layer->w==512);CHECK(!memcmp(was[c],layer->pixels,sizeof(was[c])));
    }
    for(int k=1;k<14;k++){                  /* after k steps of a change, and of a photo's way in */
        look(C(0));if(queued)flush_job();
        for(int i=1;i<k&&waited;i++){waited=0;press_raw(OMK_KEY_WAKE,0);if(queued)flush_job();}
        spoil();turns();CHECK(layer&&layer->w==512);CHECK(!memcmp(was[0],layer->pixels,sizeof(was[0])));
        look(C(1));turns();CHECK(!memcmp(was[1],layer->pixels,sizeof(was[1])));
        ph.loaded=PHS_NONE;ph_kick();if(queued)flush_job();
        for(int i=1;i<k&&waited;i++){waited=0;press_raw(OMK_KEY_WAKE,0);if(queued)flush_job();}
        spoil();turns();CHECK(layer&&layer->w==512&&!photo_file_open);CHECK(!memcmp(was[1],layer->pixels,sizeof(was[1])));
    }
    spoil();ph_kick();if(queued)flush_job();
    ph_choose(0,0);ph_kick();turns();CHECK(!layer);ph_choose(1,0);ph_kick();turns();CHECK(layer&&layer->w==512);CHECK(!memcmp(was[1],layer->pixels,sizeof(was[1])));
}
static void tuned_flow(void){
    u32 was,now;
    int n;
    /* the picture is turned as the EXIF says: stored red top left, it is top right, and bars are beside it */
    look(C(0));turns();
    K(OMK_KEY_DOWN);turns();CHECK(!sk_lib());
    tool(WT_COLOUR);
    was=pixel(256+70,100);CHECK(!(pixel(20,200)>>8)&&!(pixel(500,200)>>8)&&(was>>24)>120);
    /* a saturation in the tools waits for the red button (D382), whose sign is dim until there is something to update */
    EQ(style.photo_sign,1);snapshot("photo_uptodate");
    row_at(1);n=shows;front(-3);turns();EQ(shows,n);EQ(style.photo_sign,2);CHECK(pixel(256+70,100)==was);snapshot("photo_update");
    front(3);EQ(style.photo_sign,1);        /* turned back: nothing to update */
    K(OMK_KEY_REC);turns();EQ(shows,n);
    front(-3);tap(HIT_KEY,OMK_KEY_REC,-1);turns();CHECK(pixel(256+70,100)!=was&&shows>n);EQ(style.photo_sign,1);     /* a finger on the sign is the button */
    front(3);K(OMK_KEY_REC);turns();CHECK(pixel(256+70,100)==was);
    /* then on the photo within its turns, half the size first; the camera is not asked for a picture */
    {const void *t=layer->pixels;n=shows;
     quicks=0;front(-3);K(OMK_KEY_REC);turns();now=pixel(256+70,100);CHECK(now!=was&&layer->pixels==t&&shows==n+2&&quicks==1);EQ(asked,11);
     is_busy=1;front(3);K(OMK_KEY_REC);for(int i=0;i<3;i++){if(queued)flush_job();press_raw(OMK_KEY_WAKE,0);}CHECK(shows==n+2);is_busy=0;
     turns();CHECK(layer->pixels==t&&pixel(256+70,100)==was);}
    front(1);K(OMK_KEY_REC);turns();K(OMK_KEY_INFO);n=shows;K(OMK_KEY_INFO);turns();EQ(shows,n);     /* nothing changed: nothing painted */
    /* a black and white recipe, a camera mode it knows and one it does not: the photo as it is */
    to_lists();rest();turns();rear(1);EQ(lib.tab,LT_MONO);side(1);turns();now=pixel(256+70,100);CHECK(near_to(now,(int)(now>>24),(int)(now>>24),(int)(now>>24)));
    rear(1);EQ(lib.tab,LT_ART);turns();CHECK(ph_now.kind==PHL_SAME);CHECK(near_to(pixel(256+70,100),200,30,30));
    rear(1);EQ(lib.tab,LT_CAMERA);
    for(int r=0;r<lib.n;r++){side(-20);side(r);turns();EQ(ph_now.kind==PHL_MODE,stock_mode[LR_MODE_INDEX(sk_item())]<=2||stock_mode[LR_MODE_INDEX(sk_item())]==5);}
    rear(-3);EQ(lib.tab,LT_COLOUR);
}
static void swipe(int from,int to){
    touch(from,200,OMK_TOUCH_PRESS);
    for(int k=1;k<=8;k++)touch(from+(to-from)*k/8,200,OMK_TOUCH_SLIDE);
    touch(to,200,OMK_TOUCH_LIFT);
}
static void more_photo_flow(void){
    /* from a recipe that was in the tools, and Live View again: at once, and the same photo back without reading it */
    look(C(1));K(OMK_KEY_DOWN);turns();
    act(SI_PHOTO);snapshot("more_photo");K(OMK_KEY_OK);CHECK(SK.sub==SB_PHOTO);turns();snapshot("photo_tools");
    rear(-1);CHECK(!ph.on);if(queued)flush_job();CHECK(!layer);
    int n=finds;rear(1);turns();CHECK(layer&&finds==n);
    tap(HIT_ITEM,0,-1);if(queued)flush_job();CHECK(!layer&&!ph.on);tap(HIT_ITEM,1,-1);turns();CHECK(layer);
    u32 num=ph.num;CHECK(!style.photo_close);tap(HIT_ITEM,2,-1);turns();CHECK(ph.on&&!pr.close);     /* no close-up of a JPEG */
    swipe(400,500);turns();CHECK(ph.num!=num);swipe(500,400);turns();EQ(ph.num,num);swipe(500,460);turns();EQ(ph.num,num);
    side(-1);turns();CHECK(ph.num!=num);side(1);turns();EQ(ph.num,num);      /* Left older, Right newer, as in Play */
    rear(-1);CHECK(!ph.on);older(1);CHECK(ph.on);turns();EQ(ph.num,num);      /* from Live View the photo held, first */
    K(OMK_KEY_INFO);CHECK(style.photo_say&&ph.about);snapshot("photo_about");K(OMK_KEY_INFO);CHECK(!style.photo_say);
    K(OMK_KEY_OK);CHECK(!SK.sub&&sk_lib()&&visit&&layer);K(OMK_KEY_DOWN);tool(WT_COLOUR);turns();CHECK(layer);snapshot("photo_hsl");      /* the tools on it */
    /* the visit over: the photo off within a step, and the next visit is on Live View */
    to_lists();K(OMK_KEY_MENU);CHECK(!visit);step(0);CHECK(!layer&&!photo_file_open);waited=0;
    open_visit();CHECK(!ph.on&&!layer);step(0);CHECK(!layer);
    /* closed while a photo is read: its file too */
    act(SI_PHOTO);K(OMK_KEY_OK);older(1);K(OMK_KEY_MENU);K(OMK_KEY_MENU);
    ph_since(0);ph.state=PH_FIND;ph_open();CHECK(photo_file_open);K(OMK_KEY_MENU);CHECK(!visit);queued=0;ph.job=0;waited=0;
    step(0);CHECK(!layer&&!photo_file_open);
}
/* D130: a photo with the recipe it was taken with in it */
static void show_noted(const char *text,int mode){
    noted_n=photo_noted(noted,text,mode);dcim[PHOTOS-1].kind=3;
    ph.loaded=0;ph.have=0;ph.shown=0;layer=0;ph_choose(1,PH_NEWEST);
    K(OMK_KEY_INFO);K(OMK_KEY_INFO);turns();CHECK(layer&&!ph_why()&&ph.num==112);
}
/* D341: a film with parts given up, on a saved photo: those are the camera's tables with the sliders, the rest the film's */
static void parts_flow(void){
    static u8 f[OMK_ISPB_SIZE],own[OMK_ISPB_SIZE];
    static prof_t p;
    u8 *tables=film_tables;u32 have=film_have;
    int cb;
    memset(&p,0,sizeof(p));
    CHECK(ph_recipe(&p,0)==1);memcpy(own,ph_m->block,sizeof(own));     /* the camera's own */
    cb=(int)omk_ispb_u16(own,OMK_ISPB_CB);
    p.csat=-20;CHECK(ph_recipe(&p,0)==1&&!omk_ispb_u16(ph_m->block,OMK_ISPB_CB)&&!omk_ispb_u16(ph_m->block,OMK_ISPB_CR));
    p.csat=4;CHECK(ph_recipe(&p,0)==1);EQ((int)omk_ispb_u16(ph_m->block,OMK_ISPB_CB),(cb*24+10)/20);
    CHECK(!memcmp(ph_m->block+OMK_ISPB_GAMMA,own+OMK_ISPB_GAMMA,OMK_ISPB_SIZE-OMK_ISPB_GAMMA));p.csat=0;
    for(u32 i=0;i<sizeof(f);i++)f[i]=(u8)(7*i+1);
    f[OMK_ISPB_PRESENT]=ISP_PARTS&255;f[OMK_ISPB_PRESENT+1]=ISP_PARTS>>8;
    film_tables=f;film_have=p.film=0x1234;
    CHECK(ph_recipe(&p,0)==1&&!memcmp(ph_m->block,f,sizeof(f)));      /* whole */
    p.parts=FILM_P_TONE;CHECK(ph_recipe(&p,0)==1);
    CHECK(!memcmp(ph_m->block+OMK_ISPB_GAMMA,own+OMK_ISPB_GAMMA,OMK_ISPB_SECTOR_MASK-OMK_ISPB_GAMMA));
    CHECK(!memcmp(ph_m->block+OMK_ISPB_SECTOR_MASK,f+OMK_ISPB_SECTOR_MASK,OMK_ISPB_SIZE-OMK_ISPB_SECTOR_MASK)&&
          !memcmp(ph_m->block+OMK_ISPB_MATRIX,f+OMK_ISPB_MATRIX,18)&&!memcmp(ph_m->block+OMK_ISPB_CB,f+OMK_ISPB_CB,4));
    p.parts=FILM_P_ALL;CHECK(ph_recipe(&p,0)==1&&!memcmp(ph_m->block+OMK_ISPB_MATRIX,own+OMK_ISPB_MATRIX,OMK_ISPB_SIZE-OMK_ISPB_MATRIX));
    film_tables=tables;film_have=have;
}
static void noted_flow(void){
    static struct pn_note n;
    static struct recipe r;
    char t[PN_FIELD+1];
    u32 plain,same;
    open_visit();look(C(1));act(SI_PHOTO);K(OMK_KEY_OK);turns();K(OMK_KEY_MENU);K(OMK_KEY_MENU);
    /* taken with the look the strip is on: that look gives the photo as it is, whatever its settings are */
    CHECK(sk_item()>=0&&sk_item()<nlooks);resolve(sk_item(),&r);
    memset(&n,0,sizeof(n));n.slot=1;strcpy(n.name,"Old one");
    for(int i=0;i<12;i++){n.hue[i]=r.v[EV_HUE+i];n.light[i]=r.v[EV_LIGHT+i];}
    for(int i=0;i<6;i++){n.mix[i]=r.v[EV_MIX+i];n.tints[i]=r.v[EV_TINTS+i];}
    n.balance=r.v[EV_BALANCE];n.blacks=r.v[EV_BLACKS];n.whites=r.v[EV_WHITES];n.curve=r.curve;
    if(r.look.wb_on){n.ab=r.look.wb_ab;n.gm=r.look.wb_gm;}
    n.mix[0]=5;n.mix[1]=6;                  /* and a strong Colour Mix on top */
    CHECK(pn_write(&n,t));
    show_noted(t,0);EQ(ph.noted,PHN_OFF);CHECK(!strcmp(ph_words(),"Taken with Old one. Its look is taken off first."));
    snapshot("photo_noted");same=pixel(256+70,100);
    show_noted("Somebody's words",0);EQ(ph.noted,PHN_NONE);CHECK(!strncmp(ph_words(),"Taken in Colour Profile 1.",26));
    plain=pixel(256+70,100);CHECK(plain!=same);
    n.mix[0]=n.mix[1]=0;n.mix[0]=r.v[EV_MIX];n.mix[1]=r.v[EV_MIX+1];
    /* the camera's settings of the shot count too: the fixture's are not the look's, so put them in with a film's way */
    CHECK(pn_write(&n,t));show_noted(t,0);EQ(ph.noted,PHN_OFF);
    /* the note of a photo in another picture mode, or another profile's: not this photo's */
    show_noted(t,PJ_M_NATURAL);EQ(ph.noted,PHN_NONE);
    show_noted(t,PJ_M_CP1+1);EQ(ph.noted,PHN_NONE);
    t[strlen(t)/2]^=1;show_noted(t,0);EQ(ph.noted,PHN_NONE);     /* damaged */
    n.film=0x12345678;CHECK(pn_write(&n,t));show_noted(t,0);EQ(ph.noted,PHN_NO_FILM);
    CHECK(strstr(ph_words(),"film is not on this card"));snapshot("photo_noted_nofilm");
    K(OMK_KEY_MENU);CHECK(!visit);step(0);waited=0;
}
/* the tables a noted recipe is undone with are the ones the same recipe is put in with: the photo as it is */
static void undo_flow(void){
    static struct pn_note n;
    static prof_t p;
    static u8 first[OMK_ISPB_SIZE];
    ph.info.has=PJ_HAS_MODE|PJ_HAS_COMMENT;ph.info.mode=PJ_M_CP1+1;
    memset(ph.info.comment,' ',PJ_COMMENT);
    memset(&n,0,sizeof(n));n.slot=2;n.hue[2]=4;n.light[9]=-3;n.mix[2]=3;n.mix[3]=5;n.tints[0]=6;n.tints[1]=4;n.balance=-2;
    n.blacks=2;n.ab=3;n.gm=-2;n.rgb[4]=7;n.grade[3]=-4;n.curve.n=3;n.curve.pt[2]=100;n.curve.pt[3]=130;n.curve.pt[4]=n.curve.pt[5]=255;
    CHECK(pn_write(&n,ph.info.comment));ph.info.comment[strlen(ph.info.comment)]=' ';
    CHECK(ph_was()==1&&ph.noted==PHN_OFF);memcpy(first,ph_m->block,sizeof(first));
    memset(&p,0,sizeof(p));
    for(int i=0;i<12;i++){p.hue[i]=n.hue[i];p.light[i]=n.light[i];p.cells[i]=ph.info.sat[i];}
    p.cells[FILM_CONTRAST]=ph.info.contrast;p.cells[FILM_HIGHLIGHTS]=ph.info.highlights;p.cells[FILM_MIDTONES]=ph.info.midtones;p.cells[FILM_SHADOWS]=ph.info.shadows;
    for(int i=0;i<6;i++){p.mix[i]=n.mix[i];p.tints[i]=n.tints[i];}
    p.balance=n.balance;p.blacks=n.blacks;p.wb_ab=n.ab;p.wb_gm=n.gm;p.rgb[4]=n.rgb[4];p.grade[3]=n.grade[3];p.curve=n.curve;
    CHECK(ph_recipe(&p,0)==1&&!memcmp(first,ph_m->block,sizeof(first)));
}
/* D380: a photo with a thumbnail is seen at once, in the recipe's colours, and the picture itself after it */
static void thumb_flow(void){
    struct pj_info o;
    u32 first;
    noted_n=photo_thumbed(noted,ph.info.preview_len);dcim[PHOTOS-1].kind=3;
    open_visit();look(C(1));ph.have=ph.loaded=0;thumbs=0;act(SI_PHOTO);K(OMK_KEY_OK);
    for(int k=0;k<100&&!thumbs;k++){if(queued)flush_job();waited=0;press_raw(OMK_KEY_WAKE,0);}
    o=ph.info;CHECK(o.thumb_at&&layer&&layer->w==160&&ph.thumb&&style.photo_cover);
    CHECK(near_to(((const u32 *)layer->pixels)[omk_photo_at(20,60,160)],0,0,0));       /* turned upright: bars beside it */
    first=((const u32 *)layer->pixels)[omk_photo_at(100,90,160)];CHECK(first>>24>120);
    turns();CHECK(layer->w==512&&!ph.thumb&&ph.loaded==PHS_WHOLE);
    {u32 p=pixel(320,96);CHECK(near_to(first,(int)(p>>24),(int)(p>>16&255),(int)(p>>8&255)));}
    /* gone on before the picture was read: dropped */
    older(1);turns();older(-1);if(queued)flush_job();older(1);turns();EQ(ph.num,110);older(-1);turns();EQ(ph.num,112);CHECK(layer->w==512);
    dcim[PHOTOS-1].kind=0;K(OMK_KEY_MENU);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(!visit);step(0);waited=0;ph.have=ph.loaded=0;
}
static void none_flow(void){
    for(int i=0;i<PHOTOS;i++)dcim[i].kind=2;
    ph.have=ph.loaded=0;
    open_visit();act(SI_PHOTO);K(OMK_KEY_OK);turns();EQ(ph_why(),PHF_CARD);CHECK(!layer);snapshot("photo_none");
    older(1);turns();EQ(ph_why(),PHF_CARD);
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(!visit);step(0);waited=0;
    photo=0;                                /* a core without the service */
    open_visit();act(SI_PHOTO);CHECK(!(SK.can>>SI_PHOTO&1));K(OMK_KEY_OK);CHECK(SK.sub==SB_OPTIONS&&!ph.on&&!waited);snapshot("options_nophoto");
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);
}
static int comment_kept(omk_mod *m,const char *t){(void)m;strcpy(photos_note,t?t:"");return 0;}
static u32 ms_run(void){static u32 t;return t+=4;}
int PHOTO_MAIN(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_photo,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_service,
        .isp_override=override,.exif_comment=comment_kept,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_run,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_photo,.pm_listed=listed_fake PHOTO_CADDRV};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256],gammas[768];
    (void)parts_flow;                       /* test_photoraw.c has its own flows */
    (void)studio_main;(void)strip_main;
    memcpy(photo_bad,photo_file,sizeof(photo_file));
    for(u32 i=4;i<1400;i++)photo_bad[i]=0;
    ui_ini="strip";
    api=&fake;cad=&cadfake;names_on=1;
    card_recipes();CHECK(studio_on && SK.on && photo==&photo_fake);
    ws_autosave_on=1;block=tables;deltas=adjustments;tone=tone_nodes;camera=gammas;shown=OMK_PROF_COLOR(1);
    PHOTO_FLOWS
    free(frame);free(looks);
    if(failed)return 1;
    puts("ok");return 0;
}
