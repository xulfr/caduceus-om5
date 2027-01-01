/* Studio itself in a web page (docs/STUDIO-NAVIGATION-2.md): the module's own source with the host tests' stand-in camera, to
 * WebAssembly. The picture's colours are ours (made-up tables, none of the camera's). Built by build.cjs */
#ifndef D_SAT
#define D_SAT 40
#endif
#include "films.h"
#define FILM_MAIN film_main
#include "test_filmflow.c"
static omk_api A;static caddrv_ui U;
static u8 d_tables[OMK_ISPB_SIZE];static s16 d_adj[3][256];static u16 d_tone[256],d_gam[768];
static void calm(void){for(int i=0;i<8 && (studio_apply_job||live_due||queued||archive_job||mono_job||ws_commit_due);i++){step(NULL);if(queued)flush_job();}}
/* Tables in the camera's layout: a gamma near 1 / 2.2, a tone with contrast and the three bands, a gain, twelve colour windows */
static void d_make(u8 *b,int contrast,int high,int mid,int low,int gain,int warm,const signed char *sat){
    memset(b,0,OMK_ISPB_SIZE);ff16(b,1);ff16(b+OMK_ISPB_PRESENT,31);ff16(b+4,2);
    for(int i=0;i<9;i++)ff16(b+OMK_ISPB_MATRIX+2*i,i%4?0:128);
    if(warm){ff16(b+OMK_ISPB_MATRIX,128+warm);ff16(b+OMK_ISPB_MATRIX+2,-warm);ff16(b+OMK_ISPB_MATRIX+16,128-warm);ff16(b+OMK_ISPB_MATRIX+14,warm);}
    ff16(b+OMK_ISPB_CB,144*gain/100);ff16(b+OMK_ISPB_CR,182*gain/100);
    for(int i=0;i<256;i++){
        float x=i/255.f,s=1-x;int v;
        v=(int)(4095*__builtin_powf(x,1/2.2f));
        for(int c=0;c<3;c++)ff16(b+OMK_ISPB_GAMMA+512*c+2*i,v);
        v=(int)(1020*(x+contrast*.16f*x*s*(x-.5f)*4+high*.10f*x*x*s+mid*.05f*x*s*2+low*.10f*x*s*s));
        ff16(b+OMK_ISPB_TONE+2*i,v<0?0:v>1023?1023:v);
    }
    ff16(b+OMK_ISPB_SECTOR_MASK,0xfff);
    for(int r=0;r<12;r++){
        static const short mid_of[12]={155,112,62,356,292,221,134,89,24,318,265,196};
        u8 *p=b+OMK_ISPB_SECTORS+24*r;
        ff16(p,((mid_of[r]+330)%360)*32768/360);ff16(p+2,60*32768/360);ff16(p+6,512);ff16(p+10,1023);
        ff16(p+OMK_ISPB_REC_CHROMA,sat?D_SAT*sat[r]:0);
        for(int k=0;k<7;k++)for(int n=0;n<16;n++)ff16(b+OMK_ISPB_PROFILES+224*r+32*k+2*n,k==1?1000*n:n<8?2000*n:2000*(15-n));
    }
}
static const struct nav_fit *nav_fit_of(int i){const struct nav_fit *f=nav_fit;while(strcmp(f->stem,nav_films[i].stem))f++;return f;}
static struct rx_curve nav_curve(const struct nav_fit *f){
    static const u8 in[8]={0,16,40,72,112,160,208,255};struct rx_curve c={8,{0}};
    for(int k=0;k<8;k++){c.pt[2*k]=in[k];c.pt[2*k+1]=f->curve[k];}
    return c;
}
/* OM Kit's films for the page: as recipes of Studio's own settings (NEW), or as the film files the card has now */
#ifdef NEW
static void nav_block(u8 *b,int gain){d_make(b,0,0,0,0,gain,0,0);}
static void d_film(int i,struct studio_copy *c){
    const struct nav_fit *f=nav_fit_of(i);signed char *v=c->values,*x=c->x;
    memset(c,0,sizeof(*c));strcpy(c->look.name,nav_films[i].name);
    memcpy(v+EV_MIX,f->mix,6);v[EV_BLACKS]=f->bw[0];v[EV_WHITES]=f->bw[1];
    for(int k=0;k<12;k++){c->look.sat[k]=f->cell[k];c->look.hue[k]=v[EV_HUE+k]=f->hue[k];c->look.light[k]=v[EV_LIGHT+k]=f->light[k];}
    memcpy(x+RX_RGB,f->rgb,15);c->curve=nav_curve(f);
    x[RX_FILM]=(signed char)(i+1);x[RX_FILM+2]=f->sat;
}
static void d_library(void){
    static const char *const yours[4]={"Evening Walk","Beach Days","Kids Indoors","Market Hall"};
    for(u32 i=0;i<library.count&&i<4;i++){memset(library.copies[i].look.name,0,LOOK_NAME+1);strcpy(library.copies[i].look.name,yours[i]);}
    for(int i=0;i<NAV_FILMS;i++)d_film(i,&nav_orig[i]);
    struct studio_copy *l=&nav_orig[NAV_FILMS],*q=l+1;       /* a LUT and a LookLab recipe, dropped into LookLab */
    static const signed char warm[12]={1,3,2,1,0,-1,-2,-2,-2,-3,-3,-1};
    d_film(0,l);strcpy(l->look.name,"Warm Street");l->x[RX_FILM]=NAV_FILMS+1;memcpy(l->look.sat,warm,12);l->x[RX_FILM+2]=1;
    l->values[EV_TINTS]=8;l->values[EV_TINTS+1]=3;l->values[EV_TINTS+4]=1;l->values[EV_TINTS+5]=4;
    d_film(5,q);strcpy(q->look.name,"Teal Harbour");q->x[RX_FILM]=0;q->values[EV_TINTS]=8;q->values[EV_TINTS+1]=5;q->look.sat[1]=3;q->look.sat[2]=2;q->x[RX_GRAIN]=1;
    nav_n=NAV_ORIGS;
    library.copies[library.count++]=*l;library.copies[library.count++]=*q;
    for(int i=0;i<NAV_FILMS;i++)library.copies[library.count++]=nav_orig[i];
    sync_copies();nav_fresh();
    static const char *const fav[5]={"Beach Days","Portra 400","Tri-X 400","Gold 200","Dramatic Tone I"};
    for(int i=0;i<5;i++){int it=nav_find(fav[i]);if(it!=0x7fff)nav_put(it,0);}
}
#else
static void d_block(u8 *b,const struct nav_fit *f){
    static s16 d[3][256];static u16 cam[768],tone_[256],nodes[256];static const signed char none[6];struct rx_curve c=nav_curve(f);
    d_make(b,0,0,0,0,100+5*f->sat,0,f->cell);
    memcpy(cam,b+OMK_ISPB_GAMMA,1536);memcpy(tone_,b+OMK_ISPB_TONE,512);memset(d,0,sizeof(d));
    col_put_hsl(b,f->hue,f->light);col_put_mix(b,f->mix);
    col_tone_deltas(none,0,f->bw[0],f->bw[1],0,d);col_rgb_deltas(f->rgb,d);col_put_gamma(b,cam,(const s16(*)[256])d);
    rc_nodes(&c,tone_,nodes);col_put_tone(b,nodes);
}
static void d_films(void){
    for(int i=0;i<NAV_FILMS;i++){
        static char n[NAV_FILMS][24];
        strcpy(n[i],nav_films[i].stem);strcat(n[i],".ISP");film_names[i]=n[i];film_there[i]=1;
        film_make(film_files[i].data,100);d_block(film_files[i].data+80,nav_fit_of(i));film_files[i].len=FILM_FILE_SIZE;
    }
}
#endif
static int d_ask(omk_mod *m,const omk_photo_look *k,u8 *b){
    int v=k->mode==OMK_BASE_VIVID,u=k->mode==OMK_BASE_MUTED;(void)m;
    d_make(b,k->contrast+v-u,k->highlights,k->midtones,k->shadows,v?125:u?75:k->mode==OMK_BASE_PORTRAIT?92:100,0,k->mode==11?k->sat:0);return 0;
}
static struct ph_mem d_mem;static struct pc_node d_node[PC_NODES];static int d_have;
/* Two saved photos, their files given by the page, for the module's own photo view (D118) */
static u8 *d_jpg[2];static u32 d_len[2],d_pos;static int d_open=-1;static omk_photo_layer d_layer;static int d_shown;
static char d_file;
static const char *const d_name[2]={"P1010001.JPG","P1010002.JPG"};
static int d_fits(const char *m,const char *n){for(;*m;m++,n++)if(*m=='?'?!*n||*n=='.':*m!=*n)return 0;return !*n;}
static int d_find(omk_mod *m,const char *folder,const char *mask,char name[13],u32 *size){
    (void)m;
    if(!folder){if(!d_fits(mask,"100OMSYS"))return 0;strcpy(name,"100OMSYS");return 1;}
    for(int i=0;i<2;i++)if(d_len[i]&&!strcmp(folder,"100OMSYS")&&d_fits(mask,d_name[i])){strcpy(name,d_name[i]);if(size)*size=d_len[i];return 1;}
    return 0;
}
static omk_file *d_fopen(omk_mod *m,const char *f,const char *n){(void)m;(void)f;d_open=!strcmp(n,d_name[1]);d_pos=0;return (omk_file *)&d_file;}
static int d_seek(omk_mod *m,omk_file *f,u32 at){(void)m;(void)f;if(at>d_len[d_open])return -1;d_pos=at;return 0;}
static u32 d_read(omk_file *f,void *to,u32 n){
    if((char *)f!=&d_file)return read_file(f,to,n);
    u32 left=d_len[d_open]-d_pos;if(n>left)n=left;memcpy(to,d_jpg[d_open]+d_pos,n);d_pos+=n;return n;
}
static void d_close(omk_file *f){if((char *)f!=&d_file)close_file(f);}
static void *d_alloc(omk_mod *m,u32 n){(void)m;return calloc(1,n);}
static int d_show(omk_mod *m,const omk_photo_layer *l){(void)m;d_shown=l!=0;if(l)d_layer=*l;return 0;}
static int d_busy(const void *p){(void)p;return 0;}
static const omk_photo d_service={OMK_PHOTO_VERSION,sizeof(omk_photo),d_find,d_fopen,d_seek,d_alloc,d_show,d_busy,d_ask,0,0,d_alloc};
static void reopen(void){if(!visit){calm();open_visit();calm();}}
#define X(n) __attribute__((export_name(n)))
X("init") void d_init(void){
    A=(omk_api){.file_open=open_file,.file_read=d_read,.file_write=write_file,.file_close=d_close,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.svc_find=find_fake,.isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,.ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    U=(caddrv_ui){.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),.visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,.pm_stock_now=stock_now_fake,
        .prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    (void)studio_main;(void)strip_main;(void)film_main;
    ui_ini="strip";
#ifdef NEW
    for(int i=0;i<FILMS;i++)film_there[i]=0;
#else
    d_films();
#endif
    photo=&d_service;api=&A;cad=&U;names_on=1;
    empty_card();card_recipes();
    block=d_tables;deltas=d_adj;tone=d_tone;camera=d_gam;shown=OMK_PROF_COLOR(1);
    reboot();
#ifdef NEW
    d_library();
#endif
    ws_base_on=ws_effects_on=mono_effects_on=ws_art_on=1;reopen();to_lists();rear(-9);for(int i=0;i<20;i++)K(OMK_KEY_LEFT);K(OMK_KEY_RIGHT);calm();failed=0;
}
X("key") int d_key(int k,int n){
    int was=visit!=0;
    if(!was){reopen();return 2;}
    if(k==OMK_KEY_DIAL_REAR||k==OMK_KEY_DIAL_FRONT)press_raw((u32)k,n);else K((u32)k);
    calm();failed=0;return !visit?k==OMK_KEY_OK?3:4:1;
}
/* The page's names for the keys: UP DOWN LEFT RIGHT OK MENU INFO BIN REAR FRONT */
X("code") int d_code(int i){static const u32 k[]={OMK_KEY_UP,OMK_KEY_DOWN,OMK_KEY_LEFT,OMK_KEY_RIGHT,OMK_KEY_OK,OMK_KEY_MENU,OMK_KEY_INFO,OMK_KEY_DELETE,OMK_KEY_DIAL_REAR,OMK_KEY_DIAL_FRONT};return (int)k[i];}
X("tap") int d_tap(int x,int y){if(!visit){reopen();return 2;}touch(x,y,OMK_TOUCH_PRESS);touch(x,y,OMK_TOUCH_TAP);calm();failed=0;return 1;}
X("slide") void d_slide(int x0,int y0,int x,int y,int first){if(!visit)return;if(first)touch(x0,y0,OMK_TOUCH_PRESS);touch(x,y,OMK_TOUCH_SLIDE);calm();failed=0;}
#ifdef NEW
/* 1: with two groups made already */
X("way") void d_way(int w){
    static const char *const in[2][5]={{"Portra 400","Tri-X 400","Evening Walk","X-Tra 400","Vision3 200T"},{"Beach Days","Gold 200","Ektar 100","Warm Street","Vivid"}};
    static const char *const names[2]={"Street","Holiday"};
    for(int g=0;w==1&&g<2;g++){strcpy(nav_sets[1+g].name,names[g]);nav_sets[1+g].n=0;for(int i=0;i<5;i++){int it=nav_find(in[g][i]);if(it!=0x7fff)nav_put(it,1+g);}}
    if(w==1)nav_nsets=3;
    sk_to_stop(0);calm();sk_draw();
}
#else
X("way") void d_way(int w){(void)w;}
#endif
X("lift") void d_lift(int x,int y){if(visit)touch(x,y,OMK_TOUCH_LIFT);calm();}
X("frame_bytes") int d_bytes(void){return visit&&frame?(int)(64+rd32(frame+12)):0;}
X("frame_data") u8 *d_data(void){return (u8 *)frame;}
X("time") void d_time(u32 ms){if(ms>clock_ms)clock_ms=ms;}
X("wake") int d_wake(void){int w=wake_at!=0;for(int i=0;i<(ph_waits()?8:1)&&wake_at&&visit;i++){
    if(!(ph.info.has&PJ_HAS_MODE)){ph.info.has|=PJ_HAS_MODE;ph.info.mode=PJ_M_NATURAL;}   /* these files have no maker's notes: taken in Natural */
    wake();calm();}failed=0;return w;}
X("waits") int d_waits(void){return visit?(int)wake_at:0;}
X("bad") int d_bad(void){return frames_lost;}
/* The picture's colours under what Studio is on, as a saved photo gets them: 17 x 17 x 17 places, R << 16 | B and G (Q4) */
X("colours") struct pc_lut *d_colours(void){
    static struct ph_look want,now_;static u8 held_[sizeof(ph)];
    struct pc_look was;struct ph_mem *m=ph_m;int rc=0;
    memcpy(held_,&ph,sizeof(ph));want=ph_want;now_=ph_now;
    ph_m=&d_mem;ph.on=1;ph.info.iso=200;
    if(!d_have){d_make(d_mem.block,0,0,0,0,100,0,0);pc_load(&was,d_mem.block);pc_photo(d_node,&was,0,PC_NODES,PC_ALL);d_have=1;}
    ph_follow();ph_now=ph_want;
    for(int i=0;i<6&&(rc=ph_make())<0;i++){step(NULL);if(queued)flush_job();}
    if(rc==1)pc_table(d_mem.lut,d_node,&d_mem.tables,0,PC_NODES,PC_ALL);else pc_same(d_mem.lut);
    memcpy(&ph,held_,sizeof(ph));ph_want=want;ph_now=now_;ph_m=m;
    return d_mem.lut;
}
/* The saved photo on the screen, 512 x 384 from its top, R G B A; 0: Live View */
X("photo") u8 *d_photo(void){
    static u8 out[512*384*4];
    if(!d_shown||!visit)return 0;
    const u32 *p=d_layer.pixels;
    for(u32 y=0;y<384;y++)for(u32 x=0;x<512;x++){u32 v=p[omk_photo_at(x,383-y,512)];u8 *o=out+4*(512*y+x);o[0]=(u8)(v>>24);o[1]=(u8)(v>>16);o[2]=(u8)(v>>8);o[3]=255;}
    return out;
}
X("room") u8 *d_room(int i,u32 n){d_len[i]=n;return d_jpg[i]=malloc(n);}
int main(void){return 0;}
