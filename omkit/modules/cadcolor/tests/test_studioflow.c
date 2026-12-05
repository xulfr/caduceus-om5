/* Drive the camera module with the same key events the strip delivers. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../shelf_state.c"
#include "../shelf_panel.c"
#include "../shelf_list.c"
#include "../shelfui.c"
#include "../shelf_editor.c"
#include "../editui.c"
#include "../fullscreen.c"
#undef PAPER
#define label studio_label
#include "../studioui.c"
#undef label
#define le32 read_little32
#include "../looks.c"
#include "../colmap.c"
#include "../studioarchive.c"
#include "../mono.c"
#define shelf_draw draw_visit
#include "../cadcolor.c"
#undef shelf_draw
#include "cani_check.h"
#include "looks_fixture.h"

struct omk_file { u8 data[4096]; u32 len, pos; };
static struct omk_file files[5];
static u32 current_profile=OMK_PROF_COLOR(1);
static s16 cell_store[2048];
static int mono_writes;
static int busy, writes, publications, short_write;
static int override(omk_mod *m,const void *data,u32 size){
    (void)m;CHECK(data && size==OMK_ISPB_SIZE);
    return ++publications==1?-2:0;
}
static int sharp(omk_mod *m,u32 p,s32 value){
    (void)m;CHECK(p==OMK_PROF_COLOR(1) && value==0);return 0;
}
static s16 last_sat;
static u32 generation;
static void (*queued)(void *);
static void *argument;
static omk_file *open_file(omk_mod *m,const char *name,const char *mode)
{
    (void)m;
    const char *names[]={"STUDIO.BIN","STUDYA.DAT","STUDYB.DAT","MONOA.DAT","MONOB.DAT"};
    for(int i=0;i<5;i++)if(!strcmp(names[i],name)){
        omk_file *f=files+i;
        if(*mode=='r' && !f->len)return NULL;
        if(*mode=='w')f->len=0;
        f->pos=0;return f;
    }
    return NULL;
}
static u32 read_file(omk_file *f,void *out,u32 n){
    if(n>f->len-f->pos)n=f->len-f->pos;
    memcpy(out,f->data+f->pos,n);f->pos+=n;return n;
}
static u32 write_file(omk_file *f,const void *in,u32 n){
    if(n>sizeof(f->data)-f->pos)return 0;
    if(short_write)n/=2;                    /* power or media lost mid-write: a torn slot */
    memcpy(f->data+f->pos,in,n);f->pos+=n;f->len=f->pos;return n;
}
static void close_file(omk_file *f){(void)f;}
static int card(void){return busy;}
static void *reserve(omk_mod *m,u32 n){(void)m;return calloc(1,n);}
static void release(omk_mod *m,void *p){(void)m;free(p);}
static int config(omk_mod *m,const char *key,int def){(void)m;(void)key;return def;}
static void logger(omk_mod *m,int level,const char *fmt,...){(void)m;(void)level;(void)fmt;}
static u32 profile(void){return current_profile;}
static u32 begin(omk_mod *m,u32 screen,omk_visit_fn end,void *ctx){
    (void)m;(void)end;(void)ctx;CHECK(screen==OMK_UI_PICTMODE);return ++generation;
}
static u32 now(omk_mod *m){(void)m;return generation;}
static int end_visit(omk_mod *m,u32 g){(void)m;CHECK(g==generation);return 0;}
static int draw(omk_mod *m,u32 g,const void *data,u32 n){
    (void)m;CHECK(g==generation && !cani(data,n) && rd16((const u8 *)data+4)==720);
    if(n>max_bytes)max_bytes=n;
    u32 records=rd16((const u8 *)data+8);
    if(records>max_records)max_records=records;
    return 0;
}
static int defer_job(omk_mod *m,void (*fn)(void *),void *arg){
    (void)m;CHECK(!queued);queued=fn;argument=arg;return 0;
}
static void flush_job(void){CHECK(queued);if(queued){queued(argument);queued=NULL;}}
static int read_cells(omk_mod *m,const u16 *c,s16 *v,u32 n){
    (void)m;
    if(n==1 && c[0]==1578){v[0]=18;return 0;}
    CHECK(n==MONO_CELLS && c[0]>=1007 && c[0]<=1009);
    for(u32 i=0;i<n;i++)v[i]=cell_store[c[i]];
    return 0;
}
static int write_cells(omk_mod *m,const u16 *c,const s16 *v,u32 n){
    (void)m;
    if(n==MONO_CELLS){                      /* a mono recipe: the profile's ten cells, inside the core's list */
        for(u32 i=0;i<n;i++){CHECK(c[i]>=990 && c[i]<=1029);cell_store[c[i]]=v[i];}
        mono_writes++;return 0;
    }
    CHECK(n==19 && c[0]==928 && c[17]==1581 && c[18]==1594);
    last_sat=v[0];writes++;return 0;
}
static int press(u32 key,int steps){
    omk_ev_pm_key d={0};d.key=key;d.steps=steps;d.item=OMK_PM_ITEM_STRIP;
    return shelf_keys(&d);
}
static void capture(const char *name,const void *data,size_t length){
    const char *dir=getenv("STUDIO_FRAME_DIR");if(!dir)return;
    char path[512];snprintf(path,sizeof(path),"%s/%s",dir,name);
    FILE *f=fopen(path,"wb");CHECK(f);if(f){CHECK(fwrite(data,1,length,f)==length);fclose(f);}
}
static void snapshot(const char *name){
    char path[24];snprintf(path,sizeof(path),"%s.bin",name);capture(path,frame,64+rd32(frame+12));
}
/* Library helpers for the card management checks */
static void browse(int target){
    if(view.cursor!=target)press(OMK_KEY_DIAL_FRONT,target-view.cursor);
    CHECK(view.cursor==target);
}
static void finish_save(void){flush_job();press(OMK_KEY_OK_UP,0);}
static void save_copy(void){
    browse(0);press(OMK_KEY_INFO,0);CHECK(style.page==ST_EDITOR);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);press(OMK_KEY_OK,0);finish_save();
}
static void manage(int target,int choice){
    browse(target);press(OMK_KEY_INFO,0);CHECK(style.page==ST_MANAGE && style.choice==SC_EDIT);
    for(int i=0;i<choice;i++)press(OMK_KEY_DOWN,0);
    CHECK(style.choice==choice);
}
static int named(int index,const char *name){return !strcmp(shelf_names[index],name);}
static void disk_matches(void){
    struct studio_archive disk;
    CHECK(studio_read(api,NULL,library.bank,&disk) && disk.generation==library.generation &&
          disk.count==library.count && disk.stars==library.stars && disk.crc==library.crc);
}
static void card_management(void){
    files[1].data[0]^=1;                    /* undo the damage check */
    CHECK(press(OMK_KEY_INFO,0) && visit && view.cursor==4);
    /* A full library: every default name is distinct, then a ninth copy is refused */
    while(library.count<STUDIO_COPIES){
        save_copy();
        CHECK(style.page==ST_LIBRARY && !strcmp(style.message,"Copy saved"));
    }
    CHECK(nlooks==12 && named(5,"Study 02") && named(11,"Study 08"));
    disk_matches();
    browse(0);press(OMK_KEY_INFO,0);CHECK(style.page==ST_LIBRARY && !strcmp(style.message,"Copy library unavailable"));
    manage(11,SC_EDIT);snapshot("manage");
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_MANAGE && !strcmp(style.message,"Copy library unavailable"));
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_LIBRARY);
    /* Favourite Study 03 and Study 08; apply Study 04 */
    browse(6);press(OMK_KEY_UP,0);finish_save();
    browse(11);press(OMK_KEY_UP,0);finish_save();
    CHECK(library.stars==(1u|1u<<6|1u<<11));
    browse(7);int before=writes;press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(writes==before+1 && !visit && stepped[0]==8);
    step(NULL);CHECK(held[0].index==8 && own[0].on);
    own_t applied=own[0];prof_t rendered=prof[0];
    /* Delete Study 02 with the card busy, then torn: nothing moves and the older generation still reads */
    press(OMK_KEY_INFO,0);CHECK(view.cursor==7);
    struct studio_archive kept=library;
    manage(5,SC_DELETE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(style.page==ST_CONFIRM);
    snapshot("delete");
    busy=1;press(OMK_KEY_OK,0);finish_save();busy=0;
    CHECK(!strcmp(style.message,"Card write failed") && style.page==ST_CONFIRM);
    CHECK(!memcmp(&library,&kept,sizeof(kept)) && stepped[0]==8 && nlooks==12);
    short_write=1;press(OMK_KEY_OK,0);finish_save();short_write=0;
    CHECK(!strcmp(style.message,"Card write failed") && !memcmp(&library,&kept,sizeof(kept)));
    disk_matches();                         /* the torn slot is rejected; the previous generation remains */
    press(OMK_KEY_OK,0);finish_save();
    CHECK(!strcmp(style.message,"Copy deleted") && style.page==ST_LIBRARY);
    CHECK(library.count==7 && nlooks==11 && view.count==11 && view.cursor==5 && named(5,"Study 03"));
    CHECK(library.stars==(1u|1u<<5|1u<<10));   /* favourites follow their copies */
    CHECK(stepped[0]==7 && held[0].index==7 && named(6,"Study 04") && !gone_name[0][0]);
    disk_matches();
    /* The applied copy itself: its settings stay in force and the library says so */
    manage(6,SC_DELETE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);press(OMK_KEY_OK,0);finish_save();
    CHECK(!strcmp(style.message,"Copy deleted") && library.count==6 && !stepped[0] && !held[0].index);
    CHECK(!strcmp(gone_name[0],"Study 04") && style.applied_gone && library.stars==(1u|1u<<5|1u<<9));
    CHECK(!memcmp(&own[0],&applied,sizeof(applied)));
    step(NULL);CHECK(!memcmp(&prof[0],&rendered,sizeof(rendered)));
    snapshot("library-deleted");
    /* A new copy takes the lowest free default name */
    save_copy();CHECK(named(10,"Study 02") && library.count==7);
    /* Rename a favourite: identity, index and star stay */
    manage(5,SC_RENAME);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_NAME && style.renaming && !strncmp(draft_name,"Study 03    ",LOOK_NAME));
    snapshot("rename");
    for(int i=0;i<7;i++)press(OMK_KEY_RIGHT,0);
    press(OMK_KEY_DOWN,0);                  /* "Study 03" -> "Study 02": taken */
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(style.message,"Name already in use") && !archive_job && style.page==ST_NAME);
    press(OMK_KEY_UP,0);press(OMK_KEY_UP,0);/* "Study 04": free since its copy was deleted */
    press(OMK_KEY_OK,0);finish_save();
    CHECK(!strcmp(style.message,"Copy renamed") && style.page==ST_LIBRARY && !style.renaming);
    CHECK(named(5,"Study 04") && !strcmp(library.copies[1].look.name,"Study 04") && view.cursor==5);
    CHECK(library.stars==(1u|1u<<5|1u<<9) && library.count==7);
    disk_matches();
    /* MENU from rename returns to Manage, then the library, without a write */
    u32 generation_now=library.generation;
    manage(5,SC_RENAME);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_MANAGE && !style.renaming);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_LIBRARY && library.generation==generation_now);
    /* Delete waits for an apply the core task has not finished */
    browse(6);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(studio_apply_job && stepped[0]==7 && !gone_name[0][0]);
    press(OMK_KEY_INFO,0);manage(6,SC_DELETE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(style.message,"Applying - try again") && !queued && library.count==7);
    step(NULL);CHECK(!studio_apply_job && held[0].index==7);
    press(OMK_KEY_OK,0);finish_save();CHECK(!strcmp(style.message,"Copy deleted") && !stepped[0]);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    /* After a restart the card holds exactly what the library showed */
    struct studio_archive restarted;
    CHECK(studio_read(api,NULL,library.bank,&restarted) && restarted.count==6 && restarted.stars==library.stars);
    for(u32 i=0;i<restarted.count;i++)CHECK(!strcmp(restarted.copies[i].look.name,library.copies[i].look.name));
}
static void mono_flow(void){
    struct mono_archive disk;
    current_profile=OMK_PROF_MONO(2);
    mono_writable=mono_read(api,NULL,&mono_lib);mono_sync();
    CHECK(mono_writable && !mono_lib.count);
    for(int i=0;i<MONO_PRESETS;i++)CHECK(mono_valid(&mono_presets[i]));
    /* The profile's own cells match no recipe; opening is INFO on the strip */
    CHECK(press(OMK_KEY_INFO,0) && visit && mono_visit && mono.slot==1 && mono.count==MONO_PRESETS);
    CHECK(!mono_applied[1] && mono_own[1]);snapshot("mono-library");
    /* Apply Red Filter: ten cells of Monochrome Profile 2 */
    press(OMK_KEY_RIGHT,0);CHECK(mono.cursor==1);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(mono_writes==1 && !visit && !mono_visit && mono_applied[1]==2);
    CHECK(cell_store[1008]==3 && cell_store[1013]==2 && cell_store[995]==1 && cell_store[991]==0);
    CHECK(cell_store[1007]==0 && cell_store[1012]==0);   /* profiles 1 and 3 untouched */
    /* After a restart the cells still say Red Filter */
    mono_applied[1]=0;
    press(OMK_KEY_INFO,0);CHECK(mono_applied[1]==2 && mono.cursor==1 && !mono_own[1]);
    /* Edit it as a new copy */
    press(OMK_KEY_INFO,0);CHECK(mono.page==MP_EDITOR && !strncmp(mono.name,"Mono 01",7));
    press(OMK_KEY_DIAL_FRONT,4);CHECK(mono.draft.v[MC_FILTER]==4);        /* Red, Magenta, Blue, Cyan, Green */
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_REAR,1);
    CHECK(mono.row==MC_TONING && mono.draft.v[MC_TONING]==1);
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,9);CHECK(mono.draft.v[MC_GRAIN]==3);   /* clamped at High */
    press(OMK_KEY_UP,0);press(OMK_KEY_INFO,0);CHECK(mono.draft.v[MC_TONING]==0);          /* reset */
    press(OMK_KEY_DIAL_FRONT,1);snapshot("mono-editor");
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(mono.page==MP_NAME);
    /* A torn write keeps the library and the card as they were */
    short_write=1;press(OMK_KEY_OK,0);flush_job();short_write=0;press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(mono.message,"Card write failed") && !mono_lib.count && mono.page==MP_NAME);
    CHECK(!mono_read(api,NULL,&disk));    /* the only slot is torn: read only until a good write */
    files[4].len=0;                         /* the photographer removes the torn file (generation 1: slot B) */
    press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(mono.message,"Copy saved") && mono_lib.count==1 && mono.cursor==MONO_PRESETS);
    CHECK(!strcmp(mono_names[MONO_PRESETS],"Mono 01") && mono.page==MP_LIBRARY);
    CHECK(mono_read(api,NULL,&disk) && disk.count==1 && disk.copies[0].v[MC_GRAIN]==3 && disk.copies[0].v[MC_TONING]==1);
    /* Favourite and apply the copy, then delete it: favourite gone, the profile keeps its settings */
    press(OMK_KEY_UP,0);flush_job();press(OMK_KEY_OK_UP,0);CHECK(mono_lib.stars==1u<<MONO_PRESETS);
    CHECK(sizeof(struct mono_archive)==204 && files[3].len==204 && files[4].len==204);  /* the web's layout */
    capture("MONOA.DAT",files[3].data,files[3].len);
    capture("MONOB.DAT",files[4].data,files[4].len);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(mono_applied[1]==MONO_PRESETS+1);
    CHECK(cell_store[1008]==4 && cell_store[1004]==1 && cell_store[1000]==3);   /* Green, Sepia, grain High */
    press(OMK_KEY_INFO,0);CHECK(mono_applied[1]==MONO_PRESETS+1 && mono.cursor==MONO_PRESETS);
    press(OMK_KEY_INFO,0);CHECK(mono.page==MP_MANAGE);snapshot("mono-manage");
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DOWN,0);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(mono.page==MP_CONFIRM);
    int before=mono_writes;
    press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(mono.message,"Copy deleted") && !mono_lib.count && !mono_lib.stars && !mono_applied[1]);
    CHECK(!strcmp(mono_gone[1],"Mono 01") && mono_writes==before && cell_store[1000]==3);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    /* Reopened: the cells match no recipe now */
    press(OMK_KEY_INFO,0);CHECK(!mono_applied[1] && mono_own[1]);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* Both generations damaged: read only, no write is attempted */
    files[3].data[0]^=1;files[4].data[0]^=1;files[3].len=files[4].len=sizeof(struct mono_archive);
    CHECK(!mono_read(api,NULL,&disk));
    current_profile=OMK_PROF_COLOR(1);
}
int main(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,.visit_begin=begin,.visit_now=now,.visit_end=end_visit,
        .isp_override=override,.prof_sharp=sharp,.ui_draw=draw,.defer=defer_job,.prof_read=read_cells,.prof_write=write_cells};
    api=&fake;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    load_looks();CHECK(studio_on && nlooks==4 && archive_writable);
    CHECK(press(OMK_KEY_INFO,0));snapshot("library");
    CHECK(press(OMK_KEY_UP,0));flush_job();press(OMK_KEY_OK_UP,0);CHECK(library.stars==1);
    press(OMK_KEY_INFO,0);snapshot("hue");
    for(int i=0;i<ST_TOOLS;i++){
        CHECK(style.tool==i);if(i==ST_TONE)snapshot("tone");
        press(OMK_KEY_DOWN,0);
    }
    for(int i=0;i<ST_SAT;i++)press(OMK_KEY_DOWN,0);
    press(OMK_KEY_DIAL_FRONT,-3);int expected=style.draft.sat[0];
    CHECK(expected==looks[0].sat[0]-3);
    press(OMK_KEY_OK,0);snapshot("name");press(OMK_KEY_OK_UP,0);
    busy=1;press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_NAME && !library.count && !writes);
    busy=0;press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(nlooks==5 && view.cursor==4 && library.count==1 && !writes);
    struct studio_archive restored;
    CHECK(studio_read(api,NULL,library.bank,&restored) && restored.count==1);
    CHECK(!strcmp(restored.copies[0].look.name,"Study 01"));
    press(OMK_KEY_OK,0);CHECK(writes==1 && !visit && last_sat==expected);
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];
    block=tables;deltas=adjustments;shown=OMK_PROF_COLOR(1);
    step(NULL);CHECK(own[0].on && publications==1 && dirty);
    step(NULL);CHECK(publications==2 && !dirty && prof[0].hue[0]==library.copies[0].look.hue[0]);
    press(OMK_KEY_INFO,0);CHECK(view.cursor==4);
    press(OMK_KEY_INFO,0);press(OMK_KEY_MENU,0);CHECK(style.page==ST_LIBRARY && writes==1);
    press(OMK_KEY_MENU,0);CHECK(!visit && writes==1);
    capture("STUDYA.DAT",files[1].data,files[1].len);
    capture("STUDYB.DAT",files[2].data,files[2].len);
    files[1].data[0]^=1;CHECK(studio_read(api,NULL,library.bank,&restored) && !restored.count && restored.stars==1);
    card_management();
    mono_flow();
    /* Optional reverse interoperability check. Read a browser-authored seed
       beside its base bank, using the production camera archive reader. */
    const char *seed_dir=getenv("STUDIO_SEED_TEST_DIR");
    if(seed_dir){
        const char *paths[]={"STUDIO.BIN","STUDYB.DAT"};
        memset(files,0,sizeof(files));
        for(int i=0;i<2;i++){
            char path[512];snprintf(path,sizeof(path),"%s/%s",seed_dir,paths[i]);
            FILE *input=fopen(path,"rb");CHECK(input);
            if(input){
                struct omk_file *f=files+(i?2:0);
                f->len=(u32)fread(f->data,1,sizeof(f->data),input);fclose(input);
            }
        }
        u32 bank=looks_crc32(files[0].data,files[0].len);
        CHECK(studio_read(api,NULL,bank,&restored));
        CHECK(restored.count>0 && restored.generation==1 && restored.crc==checksum(&restored));
    }
    free(frame);free(looks);
    if(failed)return 1;
    puts("ok");return 0;
}
