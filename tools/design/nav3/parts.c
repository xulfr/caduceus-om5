/* The parts of docs/STUDIO-NAVIGATION-2.md's prototype, drawn with Studio's own code: the tools' pages in every row and place,
 * the recipes' tiles, the signs. Writes one JSON of display lists (base64) to stdout, for build.cjs. Nothing here is on a card.
 *   gcc -std=c99 -O1 -w -I OMKIT/src/sdk/include -I omkit3/ext/caddrv -I omkit3/ext/cadfind -I omkit3/modules/cadcolor THIS -o parts && ./parts */
#define FILM_MAIN film_tests_main
#include "../../../omkit3/modules/cadcolor/tests/test_filmflow.c"
static u8 pb[200000],pb2[200000];
static struct display_list D;
static int first=1;
static void b64(const u8 *p,unsigned n){static const char a[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for(unsigned i=0;i<n;i+=3){unsigned v=p[i]<<16|(i+1<n?p[i+1]:0)<<8|(i+2<n?p[i+2]:0);putchar(a[v>>18]);putchar(a[v>>12&63]);putchar(i+1<n?a[v>>6&63]:'=');putchar(i+2<n?a[v&63]:'=');}}
static void begin_part(void){display_begin_full(&D,pb,sizeof(pb));st_nhits=0;}
static void end_part(const char *name){u32 n=display_finish(&D);if(!n){fprintf(stderr,"no %s\n",name);failed++;return;}
    printf("%s\n\"%s\":\"",first?"":",",name);first=0;b64(pb,64+rd32(pb+12));putchar('"');}
static void page(int t,int view,int row,int pick)
{
    static struct recipe v;char q[40];
    struct display_list x;
    style.ws_tool=t;SK.view[0][t]=view;SK.row[0][t]=row;SK.pick[0][t]=pick;SK.rail=0;
    display_begin_full(&x,pb2,sizeof(pb2));strip_frame(&x,&style);ws_value(&wsd,&v);
    begin_part();
    switch(t){
    case WT_BASE:su_base(&D,&style,&v);break;case WT_WB:su_wb(&D,&style,&v);break;case WT_TONE:su_tone(&D,&style,&v);break;
    case WT_COLOUR:su_hsl(&D,&style,&v);break;case WT_MIX:su_mix(&D,&style,&v);break;case WT_SPLIT:su_grade(&D,&style,&v);break;
    case WT_DETAIL:su_detail(&D,&style,&v);break;case WT_ISO:su_iso(&D,&style,v.x[RX_ISO]);break;
    default:{static char b[16];su_effects(&D,&style,ws_effect(&v),v.x[RX_BORDER],su_text(&v,strip_colour_param(WT_FX,0,su.row,0,&v),b));}
    }
    snprintf(q,40,"p%d_%d_%d_%d",t,view,row,pick);end_part(q);
}
static void tiles(int t,const char *l)
{
    char q[20];
    tab(t);
    for(int i=0;i<lib.n;i++){
        int it=lib.row[i];
        for(int on=0;on<2;on++){
            begin_part();
            if(t==LT_CAMERA||t==LT_ART){unsigned m;int off;stock_at(&style,LR_MODE_INDEX(it),&m,&off);su_scene(&D,40,40,on?150:116,on?72:58,m);}
            else{su_box(&D,40,40,on?196:160,on?72:60,ST_R,on?T_RAISED:T_SURFACE,on?255:0xd0);su_look(&D,&style,it,40,40,on?196:160,on?72:60,on);}
            snprintf(q,20,"k%s_%d_%d",l,i,on);end_part(q);
        }
        unsigned m;int off;
        printf(",\n\"n%s_%d\":\"%s\"",l,i,t==LT_CAMERA||t==LT_ART?stock_at(&style,LR_MODE_INDEX(it),&m,&off):su_title(&style,it));
        if(t==LT_COLOUR||t==LT_FILM){static struct recipe r;printf(",\n\"u%s_%d\":%u",l,i,it>=0&&!style.lib_recipe(it,&r)?su_used(&r,0,0):0);}
        if(t==LT_MONO)printf(",\n\"u%s_%d\":%u",l,i,it>=0?su_used(0,style.lib_mono(it-style.colour_count),0):0);
    }
    printf(",\n\"c%s\":%d",l,lib.n);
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
    (void)studio_main;(void)film_tests_main;
    ui_ini="strip";
    for(int i=0;i<FILMS;i++){film_make(film_files[i].data,100+50*i);film_files[i].len=FILM_FILE_SIZE;}
    api=&fake;cad=&cadfake;names_on=1;
    card_recipes();CHECK(studio_on && SK.on);
    block=tables;deltas=adjustments;tone=tone_nodes;shown=OMK_PROF_COLOR(1);
    reboot();ws_base_on=ws_effects_on=mono_effects_on=ws_art_on=1;open_visit();
    putchar('{');
    for(int i=0;i<4;i++){static const int c[4]={SP_COPY,SP_UNDO,SP_FILTER,SP_TONING};char q[8];begin_part();su_sign(&D,c[i],40,40,T_CREAM);snprintf(q,8,"s%d",c[i]);end_part(q);}
    for(int t=0;t<WT_COUNT;t++){char q[8];begin_part();su_sign(&D,t,40,40,T_CREAM);snprintf(q,8,"s%d",t);end_part(q);}
    begin_part();su_sign(&D,SP_SET,40,40,T_CREAM);end_part("sset");
    begin_part();g_dial_sign(&D,40,40,0,T_CREAM);end_part("dr");begin_part();g_dial_sign(&D,40,40,1,T_CREAM);end_part("df");
    tiles(LT_COLOUR,"Colour");tiles(LT_FILM,"Film");tiles(LT_MONO,"Mono");tiles(LT_CAMERA,"Camera");tiles(LT_ART,"Art");
    to_lists();look(C(1));K(OMK_KEY_DOWN);K(OMK_KEY_DOWN);
    printf(",\n\"rows\":{");int f=1;
    for(int t=0;t<WT_COUNT;t++)for(int v=0;v<strip_views(0,t);v++){
        printf("%s\"%d_%d\":[",f?"":",",t,v);f=0;
        for(int r=0;r<strip_rows(0,t,v,0);r++)printf("%s%d",r?",":"",strip_picks(0,t,v,r));
        printf("]");}
    printf("}");
    for(int t=0;t<WT_COUNT;t++)for(int v=0;v<strip_views(0,t);v++)for(int k=0;k<12;k++)for(int r=0;r<strip_rows(0,t,v,k);r++){
        int n=strip_picks(0,t,v,r);if(k<(n?n:1))page(t,v,r,k);}
    printf(",\n\"tops\":{");f=1;
    for(int t=0;t<WT_COUNT;t++)for(int v=0;v<strip_views(0,t);v++){style.ws_tool=t;su.view=v;printf("%s\"%d_%d\":%d",f?"":",",t,v,su_top(&style));f=0;}
    printf("},\n\"order\":[%d,%d,%d,%d,%d,%d,%d,%d,%d]",WT_BASE,WT_WB,WT_TONE,WT_COLOUR,WT_MIX,WT_SPLIT,WT_DETAIL,WT_FX,WT_ISO);
    printf(",\n\"adv\":[%d,%d],\"pal\":[\"%06x\",\"%06x\",\"%06x\",\"%06x\",\"%06x\",\"%06x\",\"%06x\"]}\n",display_advance(20,"Portra 400"),display_advance(14,"Highlights"),T_BG,T_SURFACE,T_RAISED,T_LINE,T_CREAM,T_MUTED,T_GOLD);
    return failed;
}
