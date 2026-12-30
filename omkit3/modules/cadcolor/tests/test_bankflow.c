/* A card with another camera's look file (../lookbank.h) beside our STUDIO.BIN: Studio lists its looks, applies one with
 * all its settings, and keeps favourites and recipes beside it. The harness is test_stripflow.c's */
#define STRIP_MAIN strip_main
#include "test_stripflow.c"

static struct omk_file bank_card;               /* the card's LOOKS.BIN */
static struct omk_file txt_card;                /* and its RECIPES.TXT */
static omk_file *open_bank(omk_mod *m,const char *name,const char *mode)
{
    if(!strcmp(name,"RECIPES.TXT")){txt_card.pos=0;return txt_card.len?&txt_card:NULL;}
    if(strcmp(name,"LOOKS.BIN"))return open_file(m,name,mode);
    if(!bank_card.len)return NULL;
    bank_card.pos=0;return &bank_card;
}
static void little(u8 *p,u32 v){for(int i=0;i<4;i++)p[i]=(u8)(v>>(8*i));}
/* An E-P7 version 3 file of 32 looks, "Film 1".. : hue i % 7, clarity 2, blacks -3, a shadow tint */
static void ep7_card(void)
{
    u8 *b=bank_card.data;
    bank_card.len=64+64*32;memset(b,0,bank_card.len);memcpy(b,"EP7B",4);
    b[4]=3;b[6]=64;little(b+12,64*32);b[24]=32;b[26]=64;
    for(int i=0;i<32;i++){
        u8 *r=b+64+64*i;
        r[0]=(u8)(i%7);r[28]=3;r[29]=2;r[32]=1;r[33]=(u8)-3;r[35]=4;r[46]=1;r[61]=0x25;
        sprintf((char *)r+48,"Film %d",i+1);
    }
    little(b+16,lb_crc2(b,16,b+20,bank_card.len-20));
}
static void folders_reset(void);
static void restart(void){folders_reset();free(looks);free(frame);free(bank_recipes);bank_recipes=0;looks=0;frame=0;nlooks=imported=studio_on=0;load_looks();}
/* D140: the other cameras' folders at the top of the card, as core.card_read gives them */
static struct {const char *dir,*name;struct omk_file f;} root_files[]={{"OM3MOD","FILMS.BIN",{{0},0,0}},{"OM3MOD","LOOKS.BIN",{{0},0,0}},{"OM3MOD","CURVES.BIN",{{0},0,0}},{"EP7MOD","LOOKS.BIN",{{0},0,0}}};
enum {R_FILMS,R_LOOKS,R_CURVES,R_EP7,R_N};
static int root_lists,root_opens,watches;static char watched_files[160];static const char *other_ini;
static u32 root_list(omk_mod *m,const char *dir,const char *mask,char (*names)[13],u32 max)
{
    u32 n=0;(void)m;CHECK(!strcmp(mask,"*.BIN"));root_lists++;
    for(int i=0;i<R_N && n<max;i++)if(root_files[i].f.len && !strcmp(root_files[i].dir,dir))strcpy(names[n++],root_files[i].name);
    return n;
}
static omk_file *root_open(omk_mod *m,const char *dir,const char *name)
{
    (void)m;root_opens++;
    for(int i=0;i<R_N;i++)if(root_files[i].f.len && !strcmp(root_files[i].dir,dir) && !strcmp(root_files[i].name,name)){root_files[i].f.pos=0;return &root_files[i].f;}
    CHECK(!"a file opened that the listing does not have");return NULL;
}
static int root_watch(omk_mod *m,const char *dir,const char *name){(void)m;watches++;strcat(strcat(strcat(strcat(watched_files,dir),"/"),name)," ");return 0;}
static const omk_cardread root_svc={OMK_CARDREAD_VERSION,sizeof(omk_cardread),root_list,root_open,root_watch};
static int have_svc=1;
static int find_svc(omk_mod *m,const char *name,u32 version,const void **table,u32 *size)
{
    (void)m;if(!have_svc || strcmp(name,OMK_CARDREAD_SVC) || version!=1)return -1;
    *table=&root_svc;*size=sizeof(root_svc);return 0;
}
static const char *config_other(omk_mod *m,const char *key,const char *def){return !strcmp(key,"other_looks") && other_ini?other_ini:config_text(m,key,def);}
static void put(int i,const u8 *data,u32 len){memcpy(root_files[i].f.data,data,len);root_files[i].f.len=len;}
/* An OM-3 LOOKS.BIN of n looks, "<name> 1"..: hue i % 5, clarity 1; its CURVES.BIN gives look 1 a red curve and look 2 black and white */
static u8 o3[1632],o3c[BANK_CURVES];
static void om3_make(const char *name,int n)
{
    memset(o3,0,sizeof(o3));memcpy(o3,"OM3P",4);little(o3+4,1632);o3[12]=1;o3[14]=20;
    memset(o3c,0,sizeof(o3c));memcpy(o3c,"OM3K",4);o3c[4]=2;o3c[6]=BANK_CURVES&255;o3c[7]=BANK_CURVES>>8;o3c[12]=20;
    for(int i=0;i<n;i++){
        o3[32+64*i]=(u8)(i%5);o3[32+64*i+12]=(u8)(name[0]&3);o3[32+64*i+47]=1;sprintf((char *)o3+1312+16*i,"%s %d",name,i+1);
        little(o3c+32+20*i,looks_crc32(o3+32+64*i,64));
    }
    o3c[32+4]=2;o3c[52+19]=0x2c;            /* v0.42: black and white, Magenta, a level */
    little(o3+8,looks_crc32(o3+12,1620));little(o3c+8,looks_crc32(o3c+12,BANK_CURVES-12));
}
static void folders_reset(void){root_lists=root_opens=watches=0;watched_files[0]=0;}
static void again(void){restart();}
static void folder_flow(void)
{
    static u8 pack[8+40+1632+BANK_CURVES];
    struct recipe r;
    /* neither folder: two listings, nothing opened, STUDIO.BIN as ever; what may come is watched */
    files[0].len=sizeof(looks_fixture);bank_card.len=0;again();
    EQ(imported,4);CHECK(!strcmp(studio_bank,"STUDIO.BIN") && !bank_recipes);EQ(root_lists,2);EQ(root_opens,0);
    CHECK(!strcmp(watched_files,"OM3MOD/FILMS.BIN OM3MOD/LOOKS.BIN EP7MOD/LOOKS.BIN "));
    /* the OM-3's LOOKS.BIN with its CURVES.BIN, where that camera has them; the black and white look left out */
    om3_make("Film",20);put(R_LOOKS,o3,sizeof(o3));put(R_CURVES,o3c,sizeof(o3c));again();
    EQ(imported,19);CHECK(!strcmp(studio_bank,"OM3MOD\\LOOKS.BIN") && archive_writable);EQ(root_lists,1);
    resolve(0,&r);CHECK(!strcmp(r.look.name,"Film 1"));EQ(r.x[RX_RGB],4);EQ(r.x[RX_CLARITY],1);
    resolve(1,&r);CHECK(!strcmp(r.look.name,"Film 3"));
    CHECK(!strcmp(watched_files,"OM3MOD/FILMS.BIN OM3MOD/LOOKS.BIN OM3MOD/CURVES.BIN OM3MOD/FILMISO.BIN "));
    /* a recipe and a star are saved beside it: the library is in our own folder, the look file is read back there */
    int copies=(int)library.count;
    pending_library=library;pending_library.fav[2]=1;CHECK(studio_write(api,NULL,&pending_library));
    again();CHECK(library.fav[2]);EQ(library.count,copies);
    root_files[R_LOOKS].f.data[40]++;pending_library=library;CHECK(!studio_write(api,NULL,&pending_library));root_files[R_LOOKS].f.data[40]--;
    /* the same file in our own folder as well: ours is read, the other's folder not even listed, the stars stay */
    bank_card.len=sizeof(o3);memcpy(bank_card.data,o3,sizeof(o3));again();
    EQ(imported,20);CHECK(!strcmp(studio_bank,"LOOKS.BIN") && library.fav[2]);EQ(root_lists,0);EQ(watches,0);
    om3_make("Other",5);memcpy(bank_card.data,o3,sizeof(o3));again();
    EQ(imported,5);resolve(0,&r);CHECK(!strcmp(r.look.name,"Other 1"));
    bank_card.len=0;
    /* FILMS.BIN goes before the separate files; without a curves part it takes the CURVES.BIN beside it */
    om3_make("Pack",20);memset(pack,0,sizeof(pack));memcpy(pack,"OMFS",4);pack[4]=1;pack[6]=2;
    strcpy((char *)pack+8,"LOOKS.BIN");little(pack+20,48);little(pack+24,1632);strcpy((char *)pack+28,"CURVES.BIN");little(pack+40,1680);little(pack+44,BANK_CURVES);
    memcpy(pack+48,o3,1632);memcpy(pack+1680,o3c,BANK_CURVES);put(R_FILMS,pack,sizeof(pack));again();
    EQ(imported,19);CHECK(!strcmp(studio_bank,"OM3MOD\\FILMS.BIN"));resolve(0,&r);CHECK(!strcmp(r.look.name,"Pack 1"));EQ(r.x[RX_RGB],4);
    pending_library=library;CHECK(studio_write(api,NULL,&pending_library));
    strcpy((char *)root_files[R_FILMS].f.data+28,"NAMES.BIN");put(R_CURVES,o3c,sizeof(o3c));again();
    EQ(imported,19);resolve(0,&r);EQ(r.x[RX_RGB],4);
    /* one without looks, or damaged: the separate file, then the E-P7's, then our own */
    root_files[R_FILMS].f.data[4]=9;again();EQ(imported,20);CHECK(!strcmp(studio_bank,"OM3MOD\\LOOKS.BIN"));
    resolve(0,&r);CHECK(!strcmp(r.look.name,"Film 1"));EQ(r.x[RX_RGB],0);         /* those curves are another file's */
    ep7_card();put(R_EP7,bank_card.data,bank_card.len);bank_card.len=0;again();CHECK(!strcmp(studio_bank,"OM3MOD\\LOOKS.BIN"));
    root_files[R_LOOKS].f.data[40]++;again();EQ(imported,32);CHECK(!strcmp(studio_bank,"EP7MOD\\LOOKS.BIN"));EQ(root_lists,2);
    pending_library=library;CHECK(studio_write(api,NULL,&pending_library));
    root_files[R_LOOKS].f.data[40]--;
    /* both cameras' folders: other_looks says which */
    other_ini="ep7";again();EQ(imported,32);EQ(root_lists,1);CHECK(!strcmp(watched_files,"EP7MOD/LOOKS.BIN "));
    other_ini="om3";again();EQ(imported,20);
    root_files[R_LOOKS].f.len=0;again();EQ(imported,4);CHECK(!strcmp(studio_bank,"STUDIO.BIN"));
    other_ini="off";again();EQ(imported,4);EQ(root_lists,0);EQ(watches,0);
    other_ini="both";again();EQ(imported,32);
    other_ini=NULL;have_svc=0;again();EQ(imported,4);EQ(root_lists,0);have_svc=1;  /* a core without the service */
}
static void bank_flow(void)
{
    struct recipe r;
    EQ(nlooks,32);EQ(imported,32);CHECK(studio_on && archive_writable && bank_recipes && !strcmp(studio_bank,"LOOKS.BIN"));
    resolve(30,&r);EQ(r.look.hue[0],-2);EQ(r.v[EV_BLACKS],-3);EQ(r.x[RX_CLARITY],2);EQ(r.x[RX_WB],RXW_DAYLIGHT);
    open_visit();look(30);K(OMK_KEY_OK);rest();
    if(!visit)open_visit();
    EQ(held[0].index,31);CHECK(!strncmp(held[0].name,"Film 31",7) && own[0].on);
    EQ(prof[0].hue[0],-2);EQ(prof[0].blacks,-3);EQ(prof[0].tints[0],5);EQ(prof[0].tints[1],4);EQ(own_x[0][RX_CLARITY],2);
    /* an edit is saved beside this file, standing in for the look; the 32nd's star too */
    look(31);tool(WT_COLOUR);front(1);CHECK(wsd.dirty);to_lists();rest();
    EQ(library.count,1);EQ(library.copies[0].origin,32);EQ(library.copies[0].x[RX_CLARITY],2);EQ(library.copies[0].values[EV_BLACKS],-3);
    pending_library=library;pending_library.fav[31]=1;pending_library.fav[0]=1;CHECK(studio_write(api,NULL,&pending_library));
    restart();
    EQ(imported,32);EQ(library.count,1);CHECK(library.fav[31] && library.fav[0] && !library.fav[1] && library.copies[0].origin==32);
    /* the file changed on the card behind the camera's back: nothing is written over the library */
    bank_card.data[100]++;pending_library=library;CHECK(!studio_write(api,NULL,&pending_library));bank_card.data[100]--;
    /* taken off again, or damaged: STUDIO.BIN as ever, the recipe kept */
    bank_card.data[100]++;restart();EQ(imported,4);CHECK(!bank_recipes && !strcmp(studio_bank,"STUDIO.BIN"));EQ(library.count,1);
    bank_card.len=0;restart();EQ(imported,4);CHECK(archive_writable && !library.fav[0]);EQ(origin_of(4),0);
    /* LOOKS.BIN of ours beside STUDIO.BIN: after it; alone: the bank, and it saves */
    bank_card.len=files[0].len;memcpy(bank_card.data,files[0].data,bank_card.len);restart();EQ(imported,4);CHECK(!strcmp(studio_bank,"STUDIO.BIN"));
    files[0].len=0;restart();EQ(imported,4);CHECK(!strcmp(studio_bank,"LOOKS.BIN"));
    pending_library=library;CHECK(studio_write(api,NULL,&pending_library));
}
/* D130 with D113, D140: a profile that holds a look of another camera's file gives photos a note with all of that look, which
 * reads back as what the tables are made from */
static char bank_note[PN_MAX+1];
static int bank_comment(omk_mod *m,const char *t){(void)m;strcpy(bank_note,t?t:"");return 0;}
static void notes_flow(void)
{
    static const struct pn_note none;
    int full=0;
    note_on=1;if(visit)shelf_over(visit,OMK_VISIT_END_LEAVE,0);
    rest();current_profile=OMK_PROF_COLOR(1);
    for(int i=0;i<imported;i++){
        struct recipe r;struct pn_note n;const prof_t *p=&prof[0];
        resolve(i,&r);if(!same_name(r.look.name,looks[i].name))CHECK(0);
        studio_apply_job=(u32)i+1;rest();step(NULL);EQ(held[0].index,i+1);
        CHECK(bank_note[0] && strlen(bank_note)<=PN_MAX);CHECK(pn_read(bank_note,(u32)strlen(bank_note),&n));
        CHECK(!strncmp(n.name,looks[i].name,strlen(n.name)) && n.name[0]);EQ(n.slot,1);
        for(int c=0;c<12;c++){EQ(n.hue[c],p->hue[c]);EQ(n.light[c],p->light[c]);}
        for(int c=0;c<COL_MIX;c++)EQ(n.mix[c],p->mix[c]);
        for(int c=0;c<COL_TINTS;c++)EQ(n.tints[c],p->tints[c]);
        for(int c=0;c<RX_RGB_N;c++)EQ(n.rgb[c],p->rgb[c]);
        EQ(n.balance,p->balance);EQ(n.blacks,p->blacks);EQ(n.whites,p->whites);EQ(n.ab,looks[i].wb_on?looks[i].wb_ab:0);
        full+=memcmp(n.rgb,none.rgb,sizeof(n.rgb))!=0||n.blacks!=0;
    }
    CHECK(full);note_on=0;
}
/* D242: RECIPES.TXT, LookLab's file for this camera: whole recipes, before every other file; a photo of one says the same line */
#define NOTE_LINE "bMstzS&A80S&yn-!H5d8qnr"   /* made by LookLab (looklab/photocode.js) */
static void recipes_flow(void)
{
    struct recipe r;
    const char *line="Caduceus Portra 400: " NOTE_LINE;
    char text[400];
    sprintf(text,"# Caduceus for OM-5\r\n%s\r\n\r\nCaduceus Broken: 12345\r\n",line);
    txt_card.len=(u32)strlen(text);memcpy(txt_card.data,text,txt_card.len);
    restart();EQ(imported,1);CHECK(bank_recipes && !strcmp(studio_bank,"RECIPES.TXT") && archive_writable);
    resolve(0,&r);CHECK(!strcmp(r.look.name,"Portra 400"));EQ(r.look.sat[0],2);EQ(r.v[EV_SHARP],-4);EQ(r.x[RX_HALATION],3);
    EQ(r.x[RX_WB],RXW_KELVIN);EQ(r.x[RX_KELVIN],-15);EQ(r.x[RX_GRAIN_TYPE],7);
    pending_library=library;CHECK(studio_write(api,NULL,&pending_library));
    note_on=1;rest();current_profile=OMK_PROF_COLOR(1);studio_apply_job=1;rest();step(NULL);
    CHECK(!strcmp(bank_note,line));note_on=0;
    txt_card.len=8;restart();CHECK(strcmp(studio_bank,"RECIPES.TXT"));
    txt_card.len=0;restart();
}
int main(void)
{
    omk_api fake={.file_open=open_bank,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_other,.svc_find=find_svc,.exif_comment=bank_comment,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=strip_sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256];
    (void)studio_main;(void)strip_main;
    ui_ini="strip";
    api=&fake;cad=&cadfake;names_on=1;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    ep7_card();load_looks();mono_writable=mono_read(api,NULL,&mono_lib);mono_sync();
    ws_autosave_on=1;ws_base_on=ws_effects_on=mono_effects_on=1;ws_art_on=1;
    block=tables;deltas=adjustments;tone=tone_nodes;shown=OMK_PROF_COLOR(1);
    bank_flow();
    ep7_card();restart();EQ(imported,32);notes_flow();bank_card.len=0;restart();
    folder_flow();
    {om3_make("Pack",20);put(R_LOOKS,o3,sizeof(o3));put(R_CURVES,o3c,sizeof(o3c));root_files[R_FILMS].f.len=0;restart();EQ(imported,19);notes_flow();}
    recipes_flow();
    free(frame);free(looks);free(bank_recipes);
    if(failed)return 1;
    puts("ok");return 0;
}
