/* A card with another camera's look file (../lookbank.h) beside our STUDIO.BIN: Studio lists its looks, applies one with
 * all its settings, and keeps favourites and recipes beside it. The harness is test_stripflow.c's */
#define STRIP_MAIN strip_main
#include "test_stripflow.c"

static struct omk_file bank_card;               /* the card's LOOKS.BIN */
static omk_file *open_bank(omk_mod *m,const char *name,const char *mode)
{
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
static void restart(void){free(looks);free(frame);free(bank_recipes);bank_recipes=0;looks=0;frame=0;nlooks=imported=studio_on=0;load_looks();}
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
int main(void)
{
    omk_api fake={.file_open=open_bank,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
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
    free(frame);free(looks);free(bank_recipes);
    if(failed)return 1;
    puts("ok");return 0;
}
