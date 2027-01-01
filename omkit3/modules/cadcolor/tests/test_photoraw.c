/* D121, the RAW of the photo under Studio: a camera that reads and develops as slowly as the test wants. Checks: nothing asked for
 * while a dial turns; the look the camera gets is the strip's, and its tables are in force when raw_ready says so; the picture's colours
 * and place, the close-up; a dial turned while the camera develops; a photo without a RAW, a High Res Shot, a failure; everything
 * given back when Studio, the photo or Live View goes. The harness is test_photoflow.c's */
#define PHOTO_MAIN photo_main
#define PHOTO_RAW large_fake,image_fake
#define PHOTO_CADDRV ,.raw_photo_open=open_raw,.raw_photo_look=look_raw,.raw_photo_state=state_raw,.raw_photo_close=close_raw,.raw_ready=ready_raw
#define PHOTO_FLOWS raw_rest_flow();raw_turn_flow();raw_look_flow();raw_none_flow();raw_leave_flow();
#include "omk_api.h"
#include "caddrv.h"
#include <string.h>
static int large_fake(omk_mod *m,int on),image_fake(omk_mod *m,void *to,u32 at,u32 len);
static int open_raw(omk_mod *m,const char *folder,const char *name),state_raw(omk_mod *m,caddrv_raw_photo *s);
static u32 look_raw(omk_mod *m,const caddrv_raw *r);
static void close_raw(omk_mod *m),ready_raw(omk_mod *m,u32 gen);
static void raw_rest_flow(void),raw_turn_flow(void),raw_look_flow(void),raw_none_flow(void),raw_leave_flow(void);
#include "test_photoflow.c"

/* The camera */
static caddrv_raw_photo cam;
static caddrv_raw cam_look;
static char cam_name[13];
static int cam_opens,cam_looks,cam_closes,cam_over,cam_window,tables_right;
static u32 cam_gen=40,cam_ready;
static char note_then[PN_MAX+1];
static int large_fake(omk_mod *m,int on){(void)m;CHECK(!"the module asks CADDRV, not core");return on;}
static int open_raw(omk_mod *m,const char *folder,const char *name){
    (void)m;CHECK(!strcmp(folder,ph.folder)&&!strcmp(name+8,".ORF"));
    if(cam.state!=OMK_RAWPH_NONE&&cam.state!=OMK_RAWPH_FAILED)return -2;
    strcpy(cam_name,name);memset(&cam,0,sizeof(cam));cam.state=OMK_RAWPH_WAIT;cam_opens++;return 0;
}
static u32 look_raw(omk_mod *m,const caddrv_raw *r){
    (void)m;CHECK(cam.state==OMK_RAWPH_HELD||cam.state==OMK_RAWPH_MAKE);
    cam_look=*r;strcpy(note_then,photos_note);cam.state=OMK_RAWPH_MAKE;cam.look=0;cam_looks++;cam_ready=0;return ++cam_gen;
}
static int state_raw(omk_mod *m,caddrv_raw_photo *s){(void)m;*s=cam;return 0;}
static void close_raw(omk_mod *m){(void)m;cam_closes++;if(cam_over)cam.state=OMK_RAWPH_END;else cam.state=OMK_RAWPH_NONE;}
static void ready_raw(omk_mod *m,u32 gen){
    (void)m;cam_ready=gen;
    if(OMK_PROF_IS_MONO(cam_look.prof)||cam_look.prof==OMK_PROF_NONE)tables_right=shown==OMK_PROF_NONE;
    else tables_right=shown==cam_look.prof&&settings(OMK_PROF_NUM(shown))==&photo_p&&!photo_p.wb_ab&&!photo_p.wb_kr;
}
/* The camera's memory: the whole at 0xb1000000, 1920 x 1440, a red left half and a grey right; the development at 0xb4000000, 5184 x 3888,
 * its brightness the column's last bit but one, red */
static int image_fake(omk_mod *m,void *to,u32 at,u32 len){
    u8 *d=to;
    (void)m;CHECK(!(at&3)&&!(len&3)&&len<=4096);
    if(cam_window){cam_window--;return 0;}
    for(u32 i=0;i<len;i+=4){
        u32 a=at+i,x;
        if(a>=0xb4000000u){x=(a-0xb4000000u)%10368/2;d[i]=x&2?200:40;d[i+1]=128;d[i+2]=x&2?200:40;d[i+3]=128;}
        else{x=(a-0xb1000000u)%3840/2;d[i]=d[i+2]=76;d[i+1]=x<960?85:128;d[i+3]=x<960?255:128;}
    }
    return 1;
}
static void pass(int n){for(int i=0;i<n;i++){if(queued)flush_job();if(waited){waited=0;press_raw(OMK_KEY_WAKE,0);}step(0);}}
static void cam_read(void){CHECK(cam.state==OMK_RAWPH_WAIT);cam.state=OMK_RAWPH_LOAD;pass(3);cam.state=OMK_RAWPH_HELD;}
static void cam_made(void){
    CHECK(!strcmp(note_then,photos_note));  /* D130: the tables are the RAW's now, the note for photos stays Live View's */
    CHECK(cam.state==OMK_RAWPH_MAKE&&cam_ready==cam_gen&&tables_right);
    cam.state=OMK_RAWPH_HELD;cam.look=cam_gen;cam.make_ms=2300;
    cam.at=0xb1000000u;cam.w=1920;cam.h=1440;cam.pitch=3840;cam.full_at=0xb4000000u;cam.full_w=5184;cam.full_h=3888;cam.full_pitch=10368;
}
/* The next photo's JPEG on the screen */
static void to_photo(u32 num){for(int i=0;i<12&&ph.num!=num;i++){older(1);for(int k=0;k<200&&ph_quick();k++)pass(1);}EQ(ph.num,num);CHECK(ph.loaded);}

static u32 redrawn(void){ph.news++;press_raw(OMK_KEY_WAKE,0);return rd16(frame+8);}
static int note_drawn(void){u32 n=redrawn(),k;pr.off=1;k=redrawn();pr.off=0;redrawn();return k<n;}     /* pr_note is in the picture */
static void raw_rest_flow(void){
    open_visit();look(C(1));act(SI_PHOTO);K(OMK_KEY_OK);
    for(int k=0;k<200&&(ph_quick()||!ph.shown);k++)pass(1);
    CHECK(layer&&ph.num==112&&!cam_opens);     /* the newest has no RAW */
    pass(200);EQ(pr.state,PR_NONE);CHECK(!cam_opens&&!style.photo_note&&!style.photo_close&&!ph_waits());
    to_photo(103);
    pass(200);EQ(cam_opens,1);CHECK(!strcmp(cam_name,"PC240103.ORF")&&style.photo_close);
    CHECK(!strcmp(ph_words(),"Seen from its JPEG while the RAW is read."));snapshot("photo_reading");
    cam_read();pass(200);EQ(cam_looks,1);EQ(pr.state,PR_MAKE);EQ(photo_k,0);
    CHECK(!strcmp(ph_words(),"Seen from its JPEG while the RAW is developed.")&&!strcmp(style.photo_note,"JPEG - RAW to follow"));
    cam_window=5;cam_made();pass(200);EQ(pr.shown,1);EQ(photo_k,-1);CHECK(!ph_waits());
    CHECK(settings(1)!=&photo_p&&!strcmp(style.photo_note,"RAW")&&!strcmp(ph_words(),"Its RAW, developed with this recipe by the camera."));
    snapshot("photo_raw");
    /* the fixture is turned by a quarter: the red left half is on top, bars beside the picture */
    CHECK(ph.info.turn&1);
    CHECK(near_to(pixel(256,60),254,0,0)&&near_to(pixel(256,320),76,76,76)&&pixel(20,200)==255&&pixel(500,200)==255);
    CHECK(near_to(pixel(112+2,60),254,0,0)&&near_to(pixel(112+285,60),254,0,0)&&near_to(pixel(256,2),254,0,0)&&near_to(pixel(256,381),76,76,76));
    /* its middle, a pixel a pixel */
    rear(1);CHECK(pr.close&&ph.on);pass(200);EQ(pr.shown,2);EQ(cam_looks,1);snapshot("photo_close");
    CHECK(!strcmp(style.photo_note,"RAW, full size")&&pixel(100,100)==pixel(300,100)&&pixel(100,100)!=pixel(100,102)&&pixel(0,0)>>8&&pixel(511,383)>>8);
    rear(1);EQ(ph_view(),2);rear(-1);pass(200);EQ(pr.shown,1);EQ(cam_looks,1);CHECK(!ph_waits());
}
static void raw_turn_flow(void){
    u32 was;
    int n;
    K(OMK_KEY_MENU);K(OMK_KEY_MENU);pass(1);K(OMK_KEY_DOWN);pass(200);CHECK(!sk_lib()&&pr.shown);     /* the same look: the same picture */
    EQ(cam_looks,1);
    tool(WT_COLOUR);
    /* the dial turns: the RAW stays as it is, the camera is left alone. The red button: the JPEG at once, and the RAW without a wait */
    row_at(1);
    for(int i=0;i<4;i++){front(-1);pass(100);EQ(pr.shown,1);EQ(cam_looks,1);EQ(style.photo_sign,2);}
    K(OMK_KEY_REC);for(int k=0;k<200&&pr.shown;k++)pass(1);EQ(pr.shown,0);EQ(cam_looks,1);
    for(int k=0;k<200&&ph_quick();k++)pass(1);
    CHECK(!strcmp(style.photo_note,"JPEG - RAW to follow"));
    snapshot("tools_quick");
    pass(200);EQ(cam_looks,2);CHECK(cam_look.sat[0]!=0||cam_look.sat[1]!=0||cam_look.sat[2]!=0);
    was=layer?pixel(256,60):0;
    /* turned again while the camera develops: the JPEG follows, what the camera makes is not shown, the newest look comes next */
    front(1);K(OMK_KEY_REC);for(int k=0;k<200&&ph_quick();k++)pass(1);
    CHECK(pixel(256,60)!=was||1);cam_ready=cam_gen;tables_right=1;
    pass(5);EQ(cam_looks,2);cam_made();n=shows;pass(8);EQ(shows,n);EQ(pr.shown,0);
    pass(200);EQ(cam_looks,3);cam_made();pass(200);EQ(pr.shown,1);snapshot("tools_raw");
    /* ... or while its picture is brought: dropped */
    front(1);K(OMK_KEY_REC);pass(200);EQ(cam_looks,4);cam_made();cam_window=1000;pass(20);EQ(pr.state,PR_PAINT);
    front(-1);K(OMK_KEY_REC);cam_window=0;for(int k=0;k<200&&ph_quick();k++)pass(1);EQ(pr.shown,0);pass(200);EQ(cam_looks,5);cam_made();pass(200);EQ(pr.shown,1);
}
static void raw_look_flow(void){
    to_lists();rest();pass(200);if(cam.state==OMK_RAWPH_MAKE)cam_made();
    rear(1);EQ(lib.tab,LT_MONO);side(1);pass(200);
    CHECK(OMK_PROF_IS_MONO(cam_look.prof)&&cam_ready==cam_gen);EQ(photo_k,-1);cam_made();pass(200);EQ(pr.shown,1);CHECK(note_drawn());
    rear(2);EQ(lib.tab,LT_CAMERA);
    for(int r=0;r<lib.n;r++){
        side(-20);side(r);pass(200);
        if(ph_now.kind!=PHL_MODE)continue;
        CHECK(cam_look.prof==OMK_PROF_NONE&&cam_look.stock==ph_now.mode&&cam_look.wb==-1);
        if(cam.state==OMK_RAWPH_MAKE)cam_made();
        pass(200);EQ(pr.shown,1);
    }
    rear(-1);EQ(lib.tab,LT_ART);{int n=cam_looks;pass(200);EQ(ph_now.kind,PHL_SAME);EQ(cam_looks,n);EQ(pr.shown,0);CHECK(!style.photo_note&&!ph_waits());}
    rear(-2);EQ(lib.tab,LT_COLOUR);pass(200);if(cam.state==OMK_RAWPH_MAKE)cam_made();pass(200);EQ(pr.shown,1);
}
static void raw_none_flow(void){
    int n=cam_opens;
    act(SI_PHOTO);K(OMK_KEY_OK);pass(5);
    /* another photo: this one's given back first, which takes the camera a while */
    cam_over=1;older(-1);pass(200);EQ(ph.num,9999);CHECK(ph.loaded&&layer);EQ(cam_opens,n);EQ(pr.shown,0);CHECK(pr.open);
    cam_over=0;cam.state=OMK_RAWPH_NONE;pass(200);EQ(pr.state,PR_NONE);CHECK(!pr.open&&!ph_waits());EQ(cam_opens,n);
    older(1);pass(200);EQ(ph.num,103);EQ(cam_opens,n+1);
    cam.state=OMK_RAWPH_FAILED;cam.why=OMK_RAWPH_LARGE;pass(200);EQ(pr.state,PR_FAILED);CHECK(layer&&!pr.open&&!ph_waits()&&!style.photo_note&&!style.photo_close);
    CHECK(!strcmp(ph_words(),"A High Res Shot: seen from its JPEG alone."));snapshot("photo_highres");
    older(-1);pass(200);older(1);pass(200);EQ(cam_opens,n+2);cam_read();pass(200);
    cam.state=OMK_RAWPH_FAILED;cam.why=OMK_RAWPH_DEVELOP;pass(200);EQ(pr.state,PR_FAILED);EQ(photo_k,-1);
    CHECK(!strcmp(ph_words(),"The camera could not use its RAW: seen from its JPEG.")&&!ph_waits());
    /* D202: developed, says the camera, and no picture: told once, not developed again and again */
    older(-1);pass(200);older(1);pass(200);EQ(cam_opens,n+3);cam_read();pass(200);cam_made();cam.at=0;pass(200);EQ(pr.state,PR_FAILED);CHECK(!ph_waits());
    older(-1);pass(200);older(1);pass(200);EQ(cam_opens,n+4);cam_read();pass(200);CHECK(cam.state==OMK_RAWPH_MAKE);
}
static void raw_leave_flow(void){
    int n=cam_closes;
    /* Live View while the camera develops */
    cam_over=1;rear(-1);CHECK(!ph.on);pass(3);CHECK(!layer&&cam_closes>n&&pr.open&&ph_waits());EQ(photo_k,-1);
    cam_over=0;cam.state=OMK_RAWPH_NONE;pass(3);CHECK(!pr.open&&!ph_waits());
    rear(1);n=cam_opens;for(int k=0;k<200&&cam_opens==n;k++)pass(1);EQ(cam_opens,n+1);CHECK(layer);cam_read();pass(200);
    /* Studio closed by the shutter */
    cam_over=1;K(OMK_KEY_MENU);K(OMK_KEY_MENU);K(OMK_KEY_MENU);CHECK(!visit);step(0);CHECK(!layer&&pr.open);step(0);
    cam_over=0;cam.state=OMK_RAWPH_NONE;step(0);step(0);CHECK(!pr.open);EQ(photo_k,-1);waited=0;
    pr.off=1;open_visit();act(SI_PHOTO);K(OMK_KEY_OK);n=cam_opens;pass(200);EQ(cam_opens,n);CHECK(layer&&!ph_waits());     /* photo_raw = off */
    CHECK(!photo_file_open);
}
int main(void){(void)browse_flow;(void)tuned_flow;(void)more_photo_flow;(void)noted_flow;(void)undo_flow;(void)thumb_flow;(void)none_flow;(void)turns;note_on=1;raw_ini=1;return photo_main();}
