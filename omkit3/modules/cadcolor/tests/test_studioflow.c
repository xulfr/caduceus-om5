/* Drive the camera module with the same key events the strip delivers. */
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#define STUDIO_COPIES 8                   /* the scenario below fills the library: a small ceiling */
#define MONO_COPIES 8
#include "../shelf_state.c"
#include "../shelf_list.c"
#include "../shelfui.c"
#include "../editui.c"
#undef PAPER
#define label studio_label
#include "../liblist.c"
#include "../stockedit.c"
#include "../workspace.c"
#include "../studioui.c"
#undef label
#define le32 read_little32
#include "../looks.c"
#include "../colmap.c"
#include "../recfile.c"
#include "../lookbank.c"
#include "../studioarchive.c"
#include "../mono.c"
#include "../recipemix.c"
#include "../film.c"
#include "../photojpg.c"
#include "../photocol.c"
#include "../photonote.c"
#include "../custom.c"
#include "../isohold.c"
#define shelf_draw draw_visit
#include "../cadcolor.c"
#undef shelf_draw
/* frame, looks and film_tables are the module's own memory (D162); the flows that free them, to start again, go on as they were */
static void free_own(void *p){if(p!=(void *)frame && p!=(void *)looks && p!=(void *)film_tables)free(p);}
#define free(p) free_own(p)
static char mode_name[0x21][32];         /* R2-2: what pm_name gave each profile ("" the camera's own) */
/* The favourites as a mask: bit i - list index i (the bank's looks, then the copies) */
static u32 stars_of(struct studio_archive *a)
{
    u32 m=0;
    for(int i=0;i<32;i++)if(*colour_fav(a,i))m|=1u<<i;
    return m;
}
static u32 mono_stars_of(const struct mono_archive *a)
{
    u32 m=0;
    for(int i=0;i<32&&i<MONO_MAX;i++)if(a->fav[i])m|=1u<<i;
    return m;
}
#include "cani_check.h"
#include "looks_fixture.h"

struct omk_file { u8 data[16384]; u32 len, pos; };
static struct omk_file files[6];
static u32 current_profile=OMK_PROF_COLOR(1);
static s16 cell_store[2048];
static int mono_writes;
static int busy, writes, publications, short_write;
static u8 last_block[OMK_ISPB_SIZE];static int last_block_on;
static int override(omk_mod *m,const void *data,u32 size){
    (void)m;CHECK((data && size==OMK_ISPB_SIZE) || (!data && !size));   /* NULL: no override (neutral) */
    last_block_on=data!=0;if(data)memcpy(last_block,data,OMK_ISPB_SIZE);
    return ++publications==1?-2:0;
}
static u32 list_fake(omk_mod *m,const char *pattern,char (*names)[13],u32 max){
    (void)m;(void)pattern;
    const char *all[]={"STUDIO.BIN","STUDY2A.DAT","STUDY2B.DAT","MONO2A.DAT","MONO2B.DAT","STYLE.DAT"};
    u32 n=0;
    for(int i=0;i<6 && n<max;i++)if(files[i].len)strcpy(names[n++],all[i]);
    return n;
}
static int sharps;
static int sharp(omk_mod *m,u32 p,s32 value){
    (void)m;CHECK((p==OMK_PROF_COLOR(1) || p==OMK_PROF_COLOR(2) || p==OMK_PROF_COLOR(3)) && value==0);sharps++;return 0;
}
static s16 last_sat,last_ab;static u16 last_first;static int wb_writes,wb_mode=-1,wb_kelvin;
static s16 fake_wb=18,fake_kelvin=5400;   /* the camera's WB mode (setting 1578) and Kelvin (1632) in force */
static u32 generation;
static void (*queued)(void *);
static void *argument;
static void run_queued(void){void (*fn)(void *)=queued;void *a=argument;queued=NULL;fn(a);}   /* what it asks for itself stays queued */
static int opens;
static omk_file *open_file(omk_mod *m,const char *name,const char *mode)
{
    (void)m;opens++;
    const char *names[]={"STUDIO.BIN","STUDY2A.DAT","STUDY2B.DAT","MONO2A.DAT","MONO2B.DAT","STYLE.DAT"};
    for(int i=0;i<6;i++)if(!strcmp(names[i],name)){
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
static int studio_ini=1;                   /* [CADCOLOR] studio */
static int raw_ini=-1;                       /* [CADCOLOR] photo_raw, -1 not set */
static int config(omk_mod *m,const char *key,int def){(void)m;return !strcmp(key,"studio")?studio_ini:!strcmp(key,"photo_raw")&&raw_ini>=0?raw_ini:def;}
static const char *home_ini="cp";          /* [CADCOLOR] home: the flows up to entry_flow are the Colour Profile home's */
static const char *ui_ini="classic";        /* [CADCOLOR] ui: these flows are the panels'; the strip's are test_stripflow.c */
static const char *config_text(omk_mod *m,const char *key,const char *def){
    (void)m;return !strcmp(key,"home")?home_ini:!strcmp(key,"ui")?ui_ini:def;
}
static int draw_fail;
static int frames_lost;                     /* frames Studio built and could not draw (a refused display list) */
static void logger(omk_mod *m,int level,const char *fmt,...){
    (void)m;(void)level;if(!draw_fail&&!strncmp(fmt,"shelf: frame not shown",22))frames_lost++;
}
static u32 profile(void){return current_profile;}
static int cc_stored;                       /* the stored picture mode is the stock Color Creator (no profile active) */
static int natural_on;                      /* round 27: core API 47's pm_natural (0: as a core before it) */
static int track_stock;                     /* switch_matrix: the fake keeps the stored stock mode as the camera does */
static u8 fake_stock_mode=1;                /* (the UI's number; a profile chosen stores Natural, Color Creator 21) */
static int natural_fake(void){
    return natural_on && current_profile==OMK_PROF_NONE && !cc_stored && (!track_stock || fake_stock_mode==1);
}
static u32 ui_stock;                        /* round 31: core API 48's pm_stock_now (0: not known) */
static u32 stock_now_fake(void){
    if(track_stock)return current_profile==OMK_PROF_NONE?OMK_PROF_STOCK(fake_stock_mode):0;
    return current_profile==OMK_PROF_NONE?ui_stock:0;
}
static u32 picture_mode(void){return current_profile!=OMK_PROF_NONE?current_profile:cc_stored?OMK_PROF_CC:OMK_PROF_NONE;}
static u32 begin(omk_mod *m,u32 screen,omk_visit_fn end,void *ctx){
    (void)m;(void)end;(void)ctx;CHECK(screen==OMK_UI_PICTMODE);return ++generation;
}
static u32 now(omk_mod *m){(void)m;return generation;}
static int end_visit(omk_mod *m,u32 g){(void)m;CHECK(g==generation);return 0;}
static int draws;                           /* frames shown */
static int draw(omk_mod *m,u32 g,const void *data,u32 n){
    draws++;
    if(draw_fail)return -1;
    (void)m;CHECK(g==generation && !cani(data,n) && rd16((const u8 *)data+4)==720);
    if(n>max_bytes)max_bytes=n;
    u32 records=rd16((const u8 *)data+8);  /* the CANI header's record count: Studio's budget is 480 of core's 512 */
    CHECK(records<=480);
    if(records>max_records)max_records=records;
    return 0;
}
static int show_at_once;
static int defer_job(omk_mod *m,void (*fn)(void *),void *arg){
    (void)m;
    if(fn==show_now && !show_at_once){show_job=0;return 0;}     /* D161: test_tasks.c's; the step does it in the other flows */
    if(queued){run_queued();}   /* a job from an earlier visit (a home): the core task ran it meanwhile */
    queued=fn;argument=arg;return 0;
}
static u32 clock_ms=1000;
static u32 ms_fake(void){return clock_ms;}
static void flush_job(void){CHECK(queued);if(queued){run_queued();}}
static int stock_cell(u16 c){return c<904 || (c>=1461 && c<=1475);}   /* core API 49: a stock mode's own */
static int se_writes;
static int read_cells(omk_mod *m,const u16 *c,s16 *v,u32 n){
    (void)m;
    if(stock_cell(c[0])){for(u32 i=0;i<n;i++){CHECK(stock_cell(c[i]));v[i]=cell_store[c[i]];}return 0;}
    if(n==1 && c[0]==1578){v[0]=fake_wb;return 0;}
    if(n==1 && c[0]==1632){v[0]=fake_kelvin;return 0;}
    if(n==2 && c[0]>=1580 && c[0]<1593 && c[1]==c[0]+13){v[0]=cell_store[c[0]];v[1]=cell_store[c[1]];return 0;}  /* the WB shift in force (R4-8) */
    if(n==LOOK_CELLS){                      /* a Colour Profile's camera cells (Capture) */
        u32 k=(u32)(c[0]-928)/12;            /* Colour Profile k (round 24: a preview's own, any home) */
        CHECK(c[0]>=928 && k<3 && c[0]==928+12*k && c[12]==908+k && c[13]==904+k && c[16]==978+3*k);
        for(u32 i=0;i<n;i++)v[i]=cell_store[c[i]];
        return 0;
    }
    if(n==1){CHECK((c[0]>=904 && c[0]<=984) || (c[0]>=1580 && c[0]<1606) || (c[0]>=990 && c[0]<=1031));v[0]=cell_store[c[0]];return 0;}   /* round 25: a preview's, one at a time */
    CHECK(n==MONO_CELLS && c[0]>=1007 && c[0]<=1009);
    for(u32 i=0;i<n;i++)v[i]=cell_store[c[i]];
    return 0;
}
static int cp_idx(u16 cell){int i=0;while(i<cp_n && cp_cell[i]!=cell)i++;CHECK(i<cp_n);return i<cp_n?i:0;}   /* round 25 */
static int cp_writes,cp_window=1;          /* round 24: a preview's cells (core API 46: a visit's keys) */
static int write_cells(omk_mod *m,const u16 *c,const s16 *v,u32 n){
    (void)m;
    if(stock_cell(c[0])){for(u32 i=0;i<n;i++){CHECK(stock_cell(c[i]));cell_store[c[i]]=v[i];}se_writes++;return 0;}
    if(cp_writing){
        if(!cp_window)return -2;
        CHECK((!cc_home || cp_mono) && n>=1 && n<=32);
        for(u32 i=0;i<n;i++){
            if(c[i]==1578)fake_wb=v[i];else if(c[i]==1632)fake_kelvin=v[i];
            else{CHECK((c[i]>=904 && c[i]<=984) || (c[i]>=1580 && c[i]<1606) || (c[i]>=990 && c[i]<=1031));
                 cell_store[c[i]]=v[i];}   /* round 28: a mono look's too */
        }
        cp_writes++;return 0;
    }
    /* the recipe's WB mode (and Kelvin) after its Colour Profile cells: taken off, the rest checked as before */
    u32 cp=n>=LOOK_CELLS && c[0]>=928 && c[0]<=952?LOOK_CELLS:0;
    if(n>cp && c[cp]==1578){
        wb_mode=v[cp];wb_kelvin=n>cp+1 && c[cp+1]==1632?v[cp+1]:0;
        u32 skip=wb_kelvin?2:1;
        static u16 cc[LOOK_CELLS+4];static s16 vv[LOOK_CELLS+4];
        for(u32 i=0,j=0;i<n;i++)if(i<cp||i>=cp+skip){cc[j]=c[i];vv[j++]=v[i];}
        c=cc;v=vv;n-=skip;
        if(!n)return 0;
    }
    if(n==MONO_CELLS){                      /* a mono recipe: the profile's ten cells, inside the core's list */
        for(u32 i=0;i<n;i++){CHECK(c[i]>=990 && c[i]<=1029);cell_store[c[i]]=v[i];}
        mono_writes++;return 0;
    }
    if(n==2){                               /* home = cc: only the look's WB shift, never a Colour Profile cell */
        CHECK(cc_home && c[0]>=1580 && c[0]<1593 && c[1]==c[0]+13);
        last_ab=v[0];wb_writes++;return 0;
    }
    CHECK(!cc_home);                        /* home = cc writes no Colour Profile cell */
    CHECK((n==17 || n==19) && c[0]>=928 && c[0]<=952 && (c[0]-928)%12==0);   /* 19: the look's WB shift too */
    if(n==19)CHECK(c[17]>=1580 && c[17]<1593 && c[18]==c[17]+13);
    last_sat=v[0];last_first=c[0];writes++;return 0;
}
static u32 selected=0xff;static int select_rc,selects,writes_at_select;
static int select_mode(omk_mod *m,u32 p){
    (void)m;CHECK(visit && cad->visit_now(m)==visit);
    if(select_rc)return select_rc;
    selected=p;selects++;writes_at_select=writes;
    cc_stored=p==OMK_PROF_CC || p==OMK_PROF_STOCK(21u);                         /* Color Creator: stored, no profile */
    fake_stock_mode=(u8)(cc_stored?21u:OMK_PROF_IS_STOCK(p)?OMK_PROF_STOCK_MODE(p):1u);   /* a profile stores Natural */
    current_profile=cc_stored||OMK_PROF_IS_STOCK(p)?OMK_PROF_NONE:p;return 0;    /* a stock mode: no profile either */
}
/* Core API 36: the camera's own modes as OM-5 Mark II 1.1 lists them; stock_refused is one its rules refuse now */
static const u8 fake_stock[]={7,0,1,2,5,3,6,20,28,21,29,30,9,31,32,11,33,34,35,36,37,38,39,40,41,16,42,43,44,45,46,47,48,
                              49,50,51,52,53,61,62,63,58};   /* 58: one the camera lists that we cannot name */
#define FAKE_STOCKS (int)sizeof(fake_stock)
static u32 stock_refused=0xff;
static u8 unticked[64];                     /* the camera's Picture Mode Settings, by UI mode: 1 not ticked */
static int listed_fake(u32 p){return OMK_PROF_IS_STOCK(p)?!unticked[OMK_PROF_STOCK_MODE(p)&63]:-1;}
static int stock_list(u32 i,u32 *p){
    if(!p || i>=sizeof(fake_stock))return -1;
    *p=OMK_PROF_STOCK(fake_stock[i]);return fake_stock[i]!=stock_refused && !unticked[fake_stock[i]];
}
static int press_raw(u32 key,int steps){
    if(!visit && key==OMK_KEY_INFO && queued){run_queued();}   /* between visits the core task ran it */
    omk_ev_pm_key d={0};d.key=key;d.steps=key==OMK_KEY_DIAL_FRONT?-steps:steps;d.item=OMK_PM_ITEM_STRIP;   /* round 20: the
                                    firmware's front dial counts the other way; the flows speak of right as + */
    return shelf_keys(&d);
}
/* The flows below were written for round 13's keys inside a tool (Up/Down the control, wrapping; Left/Right the value;
 * Colour's rear dial its H, S, L). Round 14 (the D-pad moves, the dials change) gives the same moves other keys: press()
 * translates, so the flows keep their meaning; keys_flow checks round 14's keys themselves with press_raw */
static int row_to(int k,int n){              /* along a row (no wrap) to control k of n */
    int r=1;
    for(int i=0;i<n;i++){
        int at=mono_visit?mono.row[mono.tool]:style.ws_ctl[style.ws_tool];
        if(at==k)break;
        r=press_raw(mono_visit?(at<k?OMK_KEY_DOWN:OMK_KEY_UP):(at<k?OMK_KEY_RIGHT:OMK_KEY_LEFT),0);   /* R5-14: mono's a column */
    }
    return r;
}
/* R5-14 (round 15): the D-pad's stops in a tool's panel; to stop (part, control k, half) by Up/Down */
/* R5-39: onto the column down the panel's left (Colour All / Wheel: H S L; Split tone: the bands) - Left from the panel;
   the colour highlighted as it was (Left along the colours on the way) */
/* Where a hit of kind and idx is on the screen (the last frame's): 1 found */
static int hit_find(int kind,int idx,int *x,int *y){
    struct st_hit h;
    for(int yy=0;yy<486;yy+=3)for(int xx=0;xx<726;xx+=3)
        if(studio_hit(xx,yy,&h)==kind && h.idx==idx){*x=xx+3;*y=yy+3;return 1;}
    return 0;
}
static int to_column(void){
    int s=style.ws_sector,r=1;
    for(int i=0;i<16 && style.ws_focus && style.ws_part!=WS_PART_ROW;i++)r=press_raw(OMK_KEY_LEFT,0);
    style.ws_sector=s;
    return r;
}
static int ws_stop_to(int part,int k,int half){
    int r=1;
    if(style.ws_tool==WT_TONE && !(style.ws_view[WT_TONE]%2) && part==WS_PART_CTL && k<5){   /* R5-39: the curve's
                                           point is the rear dial's */
        for(int i=0;i<8 && style.ws_ctl[WT_TONE]>=5;i++)r=press_raw(OMK_KEY_UP,0);
        if(style.ws_ctl[WT_TONE]!=k)r=press_raw(OMK_KEY_DIAL_REAR,k-style.ws_ctl[WT_TONE]);
        return r;
    }
    if(part==WS_PART_ROW)return to_column();
    for(int i=0;i<64;i++){
        struct ws_ctl c[WS_CTLS];struct ws_stop st[2*WS_CTLS+2];
        int t=style.ws_tool,n=ws_controls(t,style.ws_sector,c),sel=style.ws_ctl[t];
        int m=ws_stops(t,style.ws_view[t]%ws_views(t),c,n,st),at=ws_stop_at(st,m,sel),to=-1;
        for(int j=0;j<m;j++)if(st[j].part==part&&(part!=WS_PART_CTL||(st[j].ctl==k&&st[j].half==half)))to=j;
        if(to<0||to==at)break;
        r=press_raw(to<at?OMK_KEY_UP:OMK_KEY_DOWN,0);
    }
    return r;
}
static int lib_item_now(void);
static int press(u32 key,int steps){
    int ud=key==OMK_KEY_UP||key==OMK_KEY_DOWN,lr=key==OMK_KEY_LEFT||key==OMK_KEY_RIGHT;
    {   /* R5-16: the library's old intents on the filmstrip - Up/Down the next row (wrapping), Right edits, INFO an
           item's More; the dials step the tabs */
        int col=visit && !mono_visit && style.page==ST_LIBRARY && !style.sheet;
        int mon=visit && mono_visit && mono.page==MP_LIBRARY && !style.sheet;
        if(col || mon){
            int it=lib_item_now(),row=lib_find(&lib,it);
            if(ud && row>=0 && lib.n>0){
                int to=((row+(key==OMK_KEY_UP?-1:1))%lib.n+lib.n)%lib.n;
                return press_raw(OMK_KEY_DIAL_FRONT,to-row);
            }
            if(key==OMK_KEY_RIGHT)return press_raw(OMK_KEY_DOWN,0);
            if(key==OMK_KEY_INFO && it>=0)return press_raw(OMK_KEY_UP,0);
        }
    }
    if(visit && mono_visit && mono.page==MP_EDITOR && !style.sheet && key==OMK_KEY_DIAL_REAR)
        return press_raw(OMK_KEY_DIAL_FRONT,steps);  /* round 13's rear dial as the front (R5-14: the rear, the tool) */
    if(visit && mono_visit && mono.page==MP_EDITOR && mono.focus && !style.sheet && (ud||lr)){
        int n=mono_rows(mono.tool),at=mono.row[mono.tool];
        if(lr)return press_raw(OMK_KEY_DIAL_FRONT,key==OMK_KEY_RIGHT?1:-1);
        return row_to(((at+(key==OMK_KEY_UP?-1:1))%n+n)%n,n);
    }
    if(!visit || mono_visit || style.page!=ST_WORKSPACE || !style.ws_focus || style.sheet || style.ws_rail)
        return press_raw(key,steps);
    int t=style.ws_tool,view=style.ws_view[t]%ws_views(t);
    struct ws_ctl c[WS_CTLS];int n=ws_controls(t,style.ws_sector,c),at=style.ws_ctl[t];
    if(t==WT_COLOUR){
        int vpart=view==0?WS_PART_CTL:WS_PART_COLOUR;   /* where the value is changed */
        if(lr){ws_stop_to(vpart,at,0);return press_raw(OMK_KEY_DIAL_FRONT,key==OMK_KEY_RIGHT?1:-1);}
        if(key==OMK_KEY_DIAL_FRONT){ws_stop_to(vpart,at,0);return press_raw(key,steps);}
        if(key==OMK_KEY_DIAL_REAR){         /* round 13: rear, H S L */
            int k=((at+steps)%n+n)%n;
            if(view==0)return ws_stop_to(WS_PART_CTL,k,0);
            to_column();                    /* R5-39: H S L down the column */
            int r=1;while(style.ws_ctl[t]!=k)r=press_raw(style.ws_ctl[t]<k?OMK_KEY_DOWN:OMK_KEY_UP,0);
            int s=style.ws_sector;r=press_raw(OMK_KEY_RIGHT,0);style.ws_sector=s;
            return r;
        }
        if(ud){                             /* round 13: Up/Down the colour, wrapping */
            int s2=((style.ws_sector+(key==OMK_KEY_UP?-1:1))%12+12)%12,r=1;
            ws_stop_to(WS_PART_COLOUR,0,0);
            while(style.ws_sector!=s2)r=press_raw(style.ws_sector<s2?OMK_KEY_RIGHT:OMK_KEY_LEFT,0);
            return r;
        }
        return press_raw(key,steps);
    }
    if(t==WT_SPLIT && at<3 && (lr || key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR)){
        /* round 22: the band's colour on the rear dial, its strength on the front (round 13's were the other way) */
        ws_stop_to(WS_PART_CTL,at,0);
        return press_raw(key==OMK_KEY_DIAL_REAR?OMK_KEY_DIAL_FRONT:OMK_KEY_DIAL_REAR,lr?(key==OMK_KEY_RIGHT?1:-1):steps);
    }
    if(ud){                                 /* the next control shown (R5-15: Detail's shapes hidden while off) */
        struct recipe v;int k=at;ws_value(&wsd,&v);
        do k=((k+(key==OMK_KEY_UP?-1:1))%n+n)%n;while(k!=at && ws_ctl_hidden(c,k,&v));
        return ws_stop_to(WS_PART_CTL,k,0);
    }
    if(lr){ws_stop_to(WS_PART_CTL,at,0);return press_raw(OMK_KEY_DIAL_FRONT,key==OMK_KEY_RIGHT?1:-1);}
    if(key==OMK_KEY_DIAL_FRONT){ws_stop_to(WS_PART_CTL,at,0);return press_raw(key,steps);}
    if(key==OMK_KEY_DIAL_REAR){             /* round 13's rear dial: a pair's second, Kelvin by 4, the amount by 10 */
        int r;
        if(c[at].kind==CK_PAIR){ws_stop_to(WS_PART_CTL,at,1);r=press_raw(OMK_KEY_DIAL_FRONT,steps);ws_stop_to(WS_PART_CTL,at,0);return r;}
        ws_stop_to(WS_PART_CTL,at,0);
        return press_raw(OMK_KEY_DIAL_FRONT,c[at].kind==CK_KELVIN?4*steps:c[at].kind==CK_AMOUNT?2*steps:steps);
    }
    return press_raw(key,steps);
}
static void capture(const char *name,const void *data,size_t length){
    const char *dir=getenv("STUDIO_FRAME_DIR");if(!dir)return;
    char path[512];snprintf(path,sizeof(path),"%s/%s",dir,name);
    FILE *f=fopen(path,"wb");CHECK(f);if(f){CHECK(fwrite(data,1,length,f)==length);fclose(f);}
}
static void tap_ok(void){press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);}   /* in a tool: acts on release */
static void hold_ok(void){press(OMK_KEY_OK,0);press(OMK_KEY_OK_HOLD,0);press(OMK_KEY_OK_UP,0);}   /* reset */
static int t_live;                         /* ws_to stays in Live View */
static void to_panel(void){                 /* Live View to the full panel, where the checks start: no key leads there
                                               since R4-7 but Colour's INFO (its bars); the panel stays for the checks */
    if(style.see_through){style.see_through=0;preview_follow();}
    if(mono_visit && mono.live){mono.live=0;mono_draw();}
}
/* Round 13: inside a tool MENU goes back (Left adjusts); elsewhere Left as before */
/* On the rail (focus off): Down to the tool t, whatever the rail's order */
static void rail_to(int t){for(int i=0;i<WT_COUNT && style.ws_tool!=t;i++)press(OMK_KEY_DOWN,0);}
static void go_left(void){                /* round 20: MENU leaves the rail too (Left there does nothing) */
    if((style.page==ST_WORKSPACE && !mono_visit && !style.sheet) ||
       (mono_visit && mono.page==MP_EDITOR && mono.focus && !style.sheet)){press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);}
    else press(OMK_KEY_LEFT,0);
}
/* Round 14: Reset is on INFO's sheet from the tools (hold MENU never reached Studio on the camera) */
static void reset_sheet(void){
    if((style.page==ST_WORKSPACE && style.ws_focus && !mono_visit) || (mono_visit && mono.focus))
        go_left();                          /* out of a tool, if in one */
    press_raw(OMK_KEY_INFO,0);
    CHECK(style.sheet==SH_WSMORE && style.sheet_rows[0]==SR_RESET_TOOL);
}
#define STUDIO_REC_BUDGET 400
#define STUDIO_BYTE_BUDGET 65536
static void snapshot(const char *name){
    CHECK(!frames_lost);frames_lost=0;
    /* a frame budget inside core's (512 records, 96 KB): the camera's renderer has not been measured (a restart while
       editing, 2026-12-07, round 4b debug log, is unexplained) */
    {u32 rec=rd16(frame+8),bytes=rd32(frame+12);
     if(!rec||rec>STUDIO_REC_BUDGET||bytes>STUDIO_BYTE_BUDGET)fprintf(stderr,"%s: %u records, %u bytes\n",name,rec,bytes);
     CHECK(rec>0 && rec<=STUDIO_REC_BUDGET && bytes<=STUDIO_BYTE_BUDGET);}   /* rec 0: a failed frame, nothing shown */
    char path[24];snprintf(path,sizeof(path),"%s.bin",name);capture(path,frame,64+rd32(frame+12));
}
/* Library helpers for the card management checks */
static void to_tab(int tab){               /* round 20: the rear dial steps the tabs */
    for(int i=0;i<LIB_TABS && lib.tab!=tab;i++)press_raw(OMK_KEY_DIAL_REAR,1);
    CHECK(lib.tab==tab);
}
static int lib_item_now(void){return mono_visit?(mono_item>=0?nlooks+mono_item:mono_item):style.lib_item;}
static void to_item(int target){           /* along the strip to target, on its tab */
    to_tab(lib_tab_of(target,nlooks));
    int at=lib_find(&lib,lib_item_now()),want=lib_find(&lib,target);
    CHECK(want>=0);
    for(int i=0;i<LIB_ROWS && at!=want;i++){
        press_raw(at<want?OMK_KEY_RIGHT:OMK_KEY_LEFT,0);
        at=lib_find(&lib,lib_item_now());
    }
    CHECK(lib_item_now()==target);
}
static void browse(int target){            /* to target's tab, then along it (favourites first) */
    to_item(target);
    CHECK(!mono_visit && view.cursor==target && style.lib_item==target);
}
static void to_settings(void){             /* the library's Settings frame (R4-6), opened */
    to_tab(LT_COLOUR);
    for(int i=0;i<LIB_ROWS && style.lib_item!=LR_SETTINGS;i++)press_raw(OMK_KEY_RIGHT,0);
    CHECK(style.lib_item==LR_SETTINGS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.sheet==SH_SETTINGS && style.sheet_rows[0]==SR_SLOTS);
}
static void finish_save(void){flush_job();press(OMK_KEY_OK_UP,0);}
static void sheet_to(int row){              /* an open sheet's cursor to row */
    CHECK(style.sheet!=SH_NONE && style.sheet_row==0);
    for(int i=0;i<style.sheet_n && style.sheet_rows[style.sheet_row]!=row;i++)press(OMK_KEY_DOWN,0);
    CHECK(style.sheet_rows[style.sheet_row]==row);
}
static void manage(int target,int row){     /* INFO on target: More, cursor on row */
    browse(target);press(OMK_KEY_INFO,0);CHECK(style.sheet==SH_MORE);sheet_to(row);
}
static void save_copy(void){                /* More -> Duplicate on built-in look 0 */
    manage(0,SR_DUP);press(OMK_KEY_OK,0);finish_save();
}
static void star(int target){              /* More -> Add to (or Remove from) favourites */
    browse(target);press(OMK_KEY_INFO,0);CHECK(style.sheet==SH_MORE);
    int fav=SR_FAV;
    for(int i=0;i<style.sheet_n;i++)if(style.sheet_rows[i]==SR_UNFAV)fav=SR_UNFAV;
    sheet_to(fav);                          /* R5-16: Edit first */
    press(OMK_KEY_OK,0);CHECK(style.page==ST_LIBRARY && style.sheet==SH_NONE);finish_save();
}
static void delete_at(int target){         /* More -> Delete, then Delete? -> Delete (the cursor starts on Keep) */
    manage(target,SR_DELETE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.sheet==SH_DELETE && style.sheet_rows[0]==SR_KEEP);
    press(OMK_KEY_DOWN,0);press(OMK_KEY_OK,0);
}
static int named(int index,const char *name){return !strcmp(shelf_names[index],name);}
static void disk_matches(void){
    struct studio_archive disk;
    CHECK(studio_read(api,NULL,library.bank,&disk) && disk.generation==library.generation &&
          disk.count==library.count && stars_of(&disk)==stars_of(&library) && disk.crc==library.crc);
}
static void card_management(void){
    files[1].data[0]^=1;                    /* undo the damage check */
    CHECK(press(OMK_KEY_INFO,0) && visit && view.cursor==4);
    /* R5-16: the edit of card look 0 stands in for it - the strip shows it in the look's place, under the look's name;
     * More offers Restore card version, not Delete; Restore deletes the copy and puts the cursor on the look */
    CHECK(lib_find(&lib,0)<0 && lib_find(&lib,4)==1 && style.lib_item==4);
    press(OMK_KEY_INFO,0);CHECK(style.sheet==SH_MORE && style.sheet_rows[0]==SR_EDIT);
    {int has_del=0,has_restore=0;
     for(int i=0;i<style.sheet_n;i++){has_del|=style.sheet_rows[i]==SR_DELETE;has_restore|=style.sheet_rows[i]==SR_RESTORE;}
     CHECK(has_restore && !has_del);}
    snapshot("sheet-more-standin");
    sheet_to(SR_RESTORE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);finish_save();
    CHECK(style.page==ST_LIBRARY && !strcmp(style.message,"Card version restored"));
    CHECK(library.count==0 && nlooks==4 && view.cursor==0 && style.lib_item==0 && lib_find(&lib,0)==1);
    /* A full library: Duplicate gives every copy a distinct name from its source, then a ninth is refused */
    while(library.count<STUDIO_COPIES){
        save_copy();
        CHECK(style.page==ST_LIBRARY && !strcmp(style.message,"Copy saved"));
    }
    CHECK(nlooks==12 && named(5,"Portra 02") && named(11,"Portra 08"));
    disk_matches();
    manage(0,SR_DUP);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_LIBRARY && !strcmp(style.message,"Not saved: too many recipes") && !queued && nlooks==12);
    manage(11,SR_RENAME);CHECK(style.sheet_n==5 && style.sheet_rows[0]==SR_EDIT && style.sheet_rows[4]==SR_DELETE);snapshot("sheet-more-copy");
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* Settings > Studio colours: OK the next palette at once, the sheet stays on the row; kept in STYLE.DAT */
    {int was=studio_palette_now();to_settings();
     for(int i=0;i<style.sheet_n && style.sheet_rows[style.sheet_row]!=SR_PALETTE;i++)press(OMK_KEY_DOWN,0);
     press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
     CHECK(studio_palette_now()==(was+1)%STUDIO_PALETTES && pal_dirty && style.sheet==SH_SETTINGS);
     CHECK(style.sheet_rows[style.sheet_row]==SR_PALETTE);snapshot("sheet-more-palette");
     palette_write(0);studio_palette_set(was);CHECK(palette_file()==(was+1)%STUDIO_PALETTES);   /* read back after ready (late_read) */
     studio_palette_set((was+1)%STUDIO_PALETTES);
     for(int i=1;i<STUDIO_PALETTES;i++){press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);}
     CHECK(studio_palette_now()==was && style.sheet==SH_SETTINGS);pal_dirty=0;files[5].len=0;}
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_LIBRARY && style.sheet==SH_NONE);
    /* Favourite Portra 03 and Portra 08; apply Portra 04 */
    star(6);star(11);
    CHECK(stars_of(&library)==(1u|1u<<6|1u<<11));
    browse(7);int before=writes;press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(writes==before+1 && !visit && stepped[0]==8);
    step(NULL);CHECK(held[0].index==8 && own[0].on);
    own_t applied=own[0];prof_t rendered=prof[0];
    /* Delete Portra 02 with the card busy, then torn: nothing moves and the older generation still reads */
    press(OMK_KEY_INFO,0);CHECK(view.cursor==7);
    struct studio_archive kept=library;
    manage(5,SR_DELETE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.sheet==SH_DELETE && style.sheet_row==0 && style.sheet_rows[0]==SR_KEEP && !style.sheet_body);
    CHECK(!strcmp(style.sheet_title,"Delete Portra 02?"));
    snapshot("sheet-delete");
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(style.sheet==SH_NONE && !queued && nlooks==12);  /* Keep */
    short_write=1;delete_at(5);finish_save();short_write=0;
    CHECK(!strcmp(style.message,"Card write failed") && !memcmp(&library,&kept,sizeof(kept)));
    disk_matches();                         /* the torn slot is rejected; the previous generation remains */
    delete_at(5);finish_save();
    CHECK(!strcmp(style.message,"Deleted") && style.page==ST_LIBRARY);
    CHECK(library.count==7 && nlooks==11 && view.count==11 && view.cursor==5 && named(5,"Portra 03"));
    CHECK(stars_of(&library)==(1u|1u<<5|1u<<10));   /* favourites follow their copies */
    CHECK(stepped[0]==7 && held[0].index==7 && named(6,"Portra 04") && !gone_name[0][0]);
    disk_matches();
    /* The applied copy itself: the question says so, its settings stay in force and the library says so */
    manage(6,SR_DELETE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.sheet_body && !strcmp(style.sheet_body,"Colour Profile 1 keeps its settings."));
    press(OMK_KEY_DOWN,0);press(OMK_KEY_OK,0);finish_save();
    CHECK(!strcmp(style.message,"Deleted") && library.count==6 && !stepped[0] && !held[0].index);
    CHECK(!strcmp(gone_name[0],"Portra 04") && style.applied_gone && stars_of(&library)==(1u|1u<<5|1u<<9));
    CHECK(!memcmp(&own[0],&applied,sizeof(applied)));
    step(NULL);CHECK(!memcmp(&prof[0],&rendered,sizeof(rendered)));
    snapshot("library-deleted");
    /* A new copy takes the lowest free default name */
    save_copy();CHECK(named(10,"Portra 02") && library.count==7);
    /* Rename a favourite: identity, index and star stay */
    manage(5,SR_RENAME);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_NAME && style.renaming && !strncmp(draft_name,"Portra 03   ",LOOK_NAME));
    snapshot("rename");
    for(int i=0;i<8;i++)press(OMK_KEY_RIGHT,0);
    press(OMK_KEY_DOWN,0);                  /* "Portra 03" -> "Portra 02": taken */
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(style.message,"Name already in use") && !archive_job && style.page==ST_NAME);
    press(OMK_KEY_UP,0);press(OMK_KEY_UP,0);/* "Portra 04": free since its copy was deleted */
    press(OMK_KEY_OK,0);finish_save();
    CHECK(!strcmp(style.message,"Renamed") && style.page==ST_LIBRARY && !style.renaming);
    CHECK(named(5,"Portra 04") && !strcmp(library.copies[1].look.name,"Portra 04") && view.cursor==5);
    CHECK(stars_of(&library)==(1u|1u<<5|1u<<9) && library.count==7);
    disk_matches();
    /* MENU from rename returns to the library without a write */
    u32 generation_now=library.generation;
    manage(5,SR_RENAME);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(style.page==ST_LIBRARY && !style.renaming && library.generation==generation_now && visit);
    /* Delete waits for an apply the core task has not finished */
    browse(6);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(studio_apply_job && stepped[0]==7 && !gone_name[0][0]);
    press(OMK_KEY_INFO,0);delete_at(6);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(style.message,"Applying - try again") && !queued && library.count==7);
    step(NULL);CHECK(!studio_apply_job && held[0].index==7);
    delete_at(6);finish_save();CHECK(!strcmp(style.message,"Deleted") && !stepped[0]);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    /* After a restart the card holds exactly what the library showed */
    struct studio_archive restarted;
    CHECK(studio_read(api,NULL,library.bank,&restarted) && restarted.count==6 && stars_of(&restarted)==stars_of(&library));
    for(u32 i=0;i<restarted.count;i++)CHECK(!strcmp(restarted.copies[i].look.name,library.copies[i].look.name));
    /* Boot: each slot is opened once (the newer is decoded from the read that compared them); with the folder listed,
       a file not there is not opened at all */
    {   struct studio_archive again;
        opens=0;CHECK(studio_read(api,NULL,library.bank,&again) && again.count==6 && opens==2);
        u32 keep=files[1].len;files[1].len=0;
        boot_list();CHECK(rec_absent && boot_absent("STUDY2A.DAT") && !boot_absent("STUDIO.BIN") && boot_absent("CUSTOM.DAT"));
        CHECK(!boot_there("CURRENT.DAT") && boot_there("STUDY2B.DAT"));
        opens=0;CHECK(studio_read(api,NULL,library.bank,&again) && opens==1);
        boot_list_done();CHECK(!rec_absent && boot_there("CUSTOM.DAT"));
        files[1].len=keep;
    }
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
    press(OMK_KEY_DOWN,0);CHECK(mono.cursor==1 && mono_item==1);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(mono_writes==1 && !visit && !mono_visit && mono_applied[1]==2);
    CHECK(cell_store[1008]==3 && cell_store[1013]==2 && cell_store[995]==1 && cell_store[991]==0);
    CHECK(cell_store[1007]==0 && cell_store[1012]==0);   /* profiles 1 and 3 untouched */
    /* After a restart the cells still say Red Filter */
    mono_applied[1]=0;
    press(OMK_KEY_INFO,0);CHECK(mono_applied[1]==2 && mono.cursor==1 && !mono_own[1]);
    /* Edit it (R5-16): the copy it makes will stand in for the preset, under its name */
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(mono.page==MP_EDITOR && !strncmp(mono.name,"Red Filter",10) && mono.origin==2);
    {   /* R5-15 (round 18's notes): in a mono tool Up/Down or the rear dial the row, the front dial alone the value,
           Left onto the rail, Right nothing; on the tools list the rear dial the tool */
        struct mono_look keep=mono.draft;
        int was=mono.dirty,count=mono_rows(MT_FILTER);
        while(mono.tool!=MT_FILTER)press_raw(OMK_KEY_DOWN,0);
        press_raw(OMK_KEY_RIGHT,0);CHECK(mono.focus && mono.live && mono.row[MT_FILTER]==0);
        int f=mono.draft.v[MC_FILTER];
        press_raw(OMK_KEY_RIGHT,0);CHECK(mono.draft.v[MC_FILTER]==f && !mono.rail);           /* Right: nothing */
        if(mono_filter_place(f)<8){press_raw(OMK_KEY_DIAL_FRONT,1);CHECK(mono.draft.v[MC_FILTER]==mono_step(MC_FILTER,f,1));}
        press_raw(OMK_KEY_LEFT,0);CHECK(mono.rail);press_raw(OMK_KEY_RIGHT,0);CHECK(!mono.rail && mono.focus);
        press_raw(OMK_KEY_UP,0);CHECK(mono.row[MT_FILTER]==0);                               /* stops at the top */
        for(int i=0;i<count+1;i++)press_raw(OMK_KEY_DOWN,0);
        CHECK(mono.row[MT_FILTER]==count-1);                                               /* and the foot */
        press_raw(OMK_KEY_DIAL_REAR,-1);CHECK(mono.tool==MT_FILTER && mono.focus && mono.row[MT_FILTER]==count-2);
        press_raw(OMK_KEY_DIAL_REAR,1);CHECK(mono.tool==MT_FILTER && mono.row[MT_FILTER]==count-1);   /* rear: rows */
        {                                   /* round 30: the trash button - no subheadings: a press nothing; held Live View */
            int r0=mono.row[MT_FILTER];
            press_raw(OMK_KEY_DELETE,0);CHECK(mono.row[MT_FILTER]==r0 && !style.ws_peek);
            press_raw(OMK_KEY_DELETE,0);CHECK(mono.row[MT_FILTER]==r0 && !style.ws_peek);   /* round 33d: no held view */
        }
        press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!mono.focus);
        press_raw(OMK_KEY_DIAL_REAR,1);CHECK(mono.tool==MT_TONING && !mono.focus);
        while(mono.tool!=MT_BASE)press_raw(OMK_KEY_UP,0);
        mono.draft=keep;mono.dirty=was;mono.live=0;mono.row[MT_FILTER]=0;
    }
    /* Base: Mix with the next entry at 50 %, then its share 0 - the draft back to Start from's */
    {
        struct mono_look base=mono.draft,mixed;
        press(OMK_KEY_RIGHT,0);to_panel();press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,2);
        mono_mix(mono_at(&mono_lib,mono.base),mono_at(&mono_lib,1),50,&mixed);
        CHECK(mono.mixb==1 && mono.share==50 && !memcmp(mono.draft.v,mixed.v,MC_COUNT));
        snapshot("mono-mix");
        press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,-5);
        CHECK(mono.share==0 && !memcmp(mono.draft.v,base.v,MC_COUNT));
        press(OMK_KEY_UP,0);press(OMK_KEY_DIAL_FRONT,-2);press(OMK_KEY_UP,0);go_left();
        CHECK(mono.mixb==-1 && !mono.focus && mono.tool==MT_BASE);
        {   /* round 31 (R5-7): a tap on a frame beside the middle steps that way, as colour's Base */
            omk_ev_pm_key t={0};int b=mono.base;
            t.key=OMK_KEY_TOUCH;t.steps=OMK_TOUCH_TAP;t.x=620;t.y=215;
            CHECK(shelf_keys(&t) && mono.mixb==0 && mono.focus && mono.row[MT_BASE]==1);   /* Mix with: the first */
            t.x=380;CHECK(shelf_keys(&t) && mono.mixb==-1);                                /* None again */
            t.x=620;t.y=111;CHECK(shelf_keys(&t) && mono.base==(b+1)%mono.count && mono.row[MT_BASE]==0);
            t.x=380;CHECK(shelf_keys(&t) && mono.base==b);
            t.x=517;CHECK(shelf_keys(&t) && mono.base==b);                                 /* the middle: nothing */
            go_left();CHECK(!mono.focus && mono.tool==MT_BASE);
        }
        mono.dirty=0;
    }
    press(OMK_KEY_DOWN,0);CHECK(mono.tool==MT_FILTER);
    press(OMK_KEY_DIAL_FRONT,-3);CHECK(!mono.draft.v[MC_FILTER]);
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,1);CHECK(mono.draft.v[MC_LEVEL]==2);
    snapshot("mono-filter-none");press(OMK_KEY_UP,0);
    press(OMK_KEY_DIAL_FRONT,7);CHECK(mono.draft.v[MC_FILTER]==4); /* Green in the camera's order */
    go_left();press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_REAR,1);
    CHECK(mono.tool==MT_TONING && mono.draft.v[MC_TONING]==1);
    hold_ok();CHECK(mono.draft.v[MC_TONING]==0);
    press(OMK_KEY_DIAL_FRONT,1);go_left();
    /* R4-9: hold MENU in a mono recipe, Reset <tool> */
    reset_sheet();
    CHECK(style.sheet==SH_WSMORE && style.sheet_rows[0]==SR_RESET_TOOL && !strcmp(style.reset_label,"Reset Toning"));
    snapshot("mono-sheet-reset");
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(!style.sheet && mono.page==MP_EDITOR && mono.draft.v[MC_TONING]==0);
    press(OMK_KEY_RIGHT,0);press(OMK_KEY_DIAL_FRONT,1);snapshot("mono-toning");
    press_raw(OMK_KEY_DIAL_FRONT,3);snapshot("mono-toning-3");press_raw(OMK_KEY_DIAL_FRONT,-3);
    go_left();CHECK(mono.draft.v[MC_TONING]==1);
    press(OMK_KEY_DOWN,0);
    CHECK(mono.tool==MT_TONE);snapshot("mono-tone");
    /* R4-9: a mono tool opens over Live View; round 13: Up/Down the row, Left/Right the value, MENU back */
    press(OMK_KEY_RIGHT,0);CHECK(mono.focus && mono.live && mono.row[MT_TONE]==0);
    /* R4-9 experiment ([CADCOLOR] mono_preview = on): the draft's filter (Green) as the matrix's grey rows, its toning
       (Sepia) as the tints, laid over Live View while a mono tool is adjusted; off again when the switch is */
    mono_preview_on=1;press(OMK_KEY_DOWN,0);press(OMK_KEY_UP,0);step(NULL);
    CHECK(style.mono_preview && preview.mono_on && preview.mono_filter==4 && preview.tints[0]==1 && preview.tints[1]==3 &&
          preview_k>=0 && last_block_on);
    {   s16 m[9];
        for(int i=0;i<9;i++)m[i]=(s16)(last_block[OMK_ISPB_MATRIX+2*i]|last_block[OMK_ISPB_MATRIX+2*i+1]<<8);
        CHECK(m[0]==m[3] && m[0]==m[6] && m[1]==m[4] && m[2]==m[8] && m[0]+m[1]+m[2]==128 && m[1]>m[0] && m[1]>m[2]);
    }
    mono_preview_on=0;press(OMK_KEY_DOWN,0);press(OMK_KEY_UP,0);step(NULL);
    CHECK(!style.mono_preview && preview_k<0);
    /* D76: as colour's Tone curve - the rear dial the curve's point, Down to Contrast, Up back to that point */
    press_raw(OMK_KEY_UP,0);CHECK(mono.row[MT_TONE]==0);   /* the preview's Down/Up left it on Contrast */
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(mono.row[MT_TONE]==1);
    press_raw(OMK_KEY_DIAL_REAR,5);CHECK(mono.row[MT_TONE]==2);
    press_raw(OMK_KEY_DOWN,0);CHECK(mono.row[MT_TONE]==3);
    press_raw(OMK_KEY_DOWN,0);CHECK(mono.row[MT_TONE]==3);
    press_raw(OMK_KEY_UP,0);CHECK(mono.row[MT_TONE]==2);
    press_raw(OMK_KEY_DIAL_REAR,-1);CHECK(mono.row[MT_TONE]==1);
    snapshot("mono-live-tone");
    go_left();CHECK(!mono.focus && mono.tool==MT_TONE);                                 /* MENU: the tools */
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(mono.focus);snapshot("mono-tone-adjust");   /* the list folds, the curve comes in */
    go_left();CHECK(!mono.focus && mono.tool==MT_TONE);
    press(OMK_KEY_DOWN,0);press(OMK_KEY_RIGHT,0);to_panel();press(OMK_KEY_DOWN,0);
    press(OMK_KEY_DIAL_FRONT,9);CHECK(mono.draft.v[MC_GRAIN]==3);
    struct mono_look detail=mono.draft;
    /* D70: Detail as a Colour Profile's - Sharpness, Grain, Halation, Glow, Clarity */
    CHECK(mono_rows(MT_DETAIL)==(mono_effects_on?5:2) && mono_control_at(MT_DETAIL,1)==MC_GRAIN);
    if(mono_effects_on)CHECK(mono_control_at(MT_DETAIL,4)==MC_CLARITY);
    /* D70: the Effects tab as colour's - the rear dial the effect, one at a time; the front its strength (press_raw: the
       helper's press turns a mono rear dial into the front, round 13) */
    go_left();press(OMK_KEY_DOWN,0);CHECK(mono.tool==MT_FX);press(OMK_KEY_RIGHT,0);CHECK(mono.focus);
    press_raw(OMK_KEY_DIAL_REAR,2);CHECK(mono_effect(&mono.draft)==WE_PINHOLE && mono.draft.v[MC_PINHOLE]==3);
    press(OMK_KEY_DIAL_FRONT,-1);CHECK(mono.draft.v[MC_PINHOLE]==2);
    press(OMK_KEY_DIAL_FRONT,-5);CHECK(mono.draft.v[MC_PINHOLE]==1);   /* stays chosen: None is the rear dial's */
    press_raw(OMK_KEY_DIAL_REAR,1);
    CHECK(mono_effect(&mono.draft)==WE_WEDGE && mono.draft.v[MC_PINHOLE]==0 && mono.draft.v[MC_WEDGE]==3 &&
          !mono.draft.v[MC_SHADING] && !mono.draft.v[MC_ART]);
    snapshot("mono-effects");
    press_raw(OMK_KEY_DIAL_REAR,-1);press_raw(OMK_KEY_DIAL_REAR,-1);
    CHECK(mono_effect(&mono.draft)==WE_VIGNETTE && mono.draft.v[MC_SHADING] && !mono.draft.v[MC_PINHOLE] &&
          !mono.draft.v[MC_WEDGE]);
    press_raw(OMK_KEY_DIAL_REAR,-1);CHECK(mono_effect(&mono.draft)==WE_NONE && mono.row[MT_FX]==0);
    CHECK(!memcmp(&detail,&mono.draft,sizeof(detail)));
    go_left();press(OMK_KEY_UP,0);CHECK(mono.tool==MT_DETAIL);press(OMK_KEY_RIGHT,0);
    mono.row[MT_DETAIL]=1;
    snapshot("mono-editor");
    {int k=mono_effects_on;mono_effects_on=0;press(OMK_KEY_DOWN,0);press(OMK_KEY_UP,0);snapshot("mono-detail-default");
     mono_effects_on=k;press(OMK_KEY_DOWN,0);press(OMK_KEY_UP,0);}   /* the card's rows */
    shelf_over(visit,0,0);CHECK(mono_keep && !visit);
    press(OMK_KEY_INFO,0);CHECK(mono.page==MP_EDITOR && mono.focus && mono.tool==MT_DETAIL && mono.row[MT_DETAIL]==1);
    CHECK(mono.draft.v[MC_GRAIN]==3 && !mono_keep);
    go_left();press(OMK_KEY_INFO,0);CHECK(style.sheet==SH_WSMORE);
    sheet_to(SR_SAVEAS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(mono.page==MP_NAME && !strncmp(mono.name,"Mono 01",7) && !mono.origin);   /* Save as new: a variant */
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
    press(OMK_KEY_INFO,0);CHECK(mono.page==MP_MANAGE && mono.choice==0);
    for(int i=0;i<3;i++)press(OMK_KEY_DOWN,0);   /* Edit, Duplicate, Rename, then the favourite */
    press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);CHECK(mono_stars_of(&mono_lib)==1u<<MONO_PRESETS);
    CHECK(mono.page==MP_LIBRARY && mono.cursor==MONO_PRESETS && mono_item==MONO_PRESETS);
    CHECK(lib.tab==LT_MONO && lib.row[0]==LR_NEW_MONO && lib_find(&lib,nlooks+MONO_PRESETS)>0);   /* your mono recipes */
    CHECK(lib_find(&lib,nlooks)>0 && lib_tab_of(nlooks,nlooks)==LT_MONO);   /* R5-16: presets are mono looks */
    snapshot("mono-favourite");
    CHECK(files[3].len==REC_SIZE(1,MONO_PAYLOAD_V2) && files[4].len);
    capture("MONO2A.DAT",files[3].data,files[3].len);
    capture("MONO2B.DAT",files[4].data,files[4].len);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(mono_applied[1]==MONO_PRESETS+1);
    CHECK(cell_store[1008]==4 && cell_store[1004]==1 && cell_store[1000]==3);   /* Green, Sepia, grain High */
    press(OMK_KEY_INFO,0);CHECK(mono_applied[1]==MONO_PRESETS+1 && mono.cursor==MONO_PRESETS);
    /* Replace a saved copy and apply it in the same OK; keep the name, favourite and position. */
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(mono.editing==MONO_PRESETS);
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,1);go_left();
    press(OMK_KEY_OK,0);CHECK(!visit && cell_store[1008]==5 && queued);
    flush_job();press(OMK_KEY_OK_UP,0);press(OMK_KEY_INFO,0);
    CHECK(mono_lib.count==1 && mono_stars_of(&mono_lib)==(1u<<MONO_PRESETS) && mono.cursor==MONO_PRESETS);
    CHECK(!strcmp(mono_names[mono.cursor],"Mono 01") && mono_lib.copies[0].v[MC_FILTER]==5 && cell_store[1008]==5);
    press(OMK_KEY_INFO,0);CHECK(mono.page==MP_MANAGE);snapshot("mono-manage");
    for(int i=0;i<4;i++)press(OMK_KEY_DOWN,0);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(mono.page==MP_CONFIRM);
    int before=mono_writes;
    CHECK(mono.choice==0);press(OMK_KEY_DOWN,0);
    press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(mono.message,"Deleted") && !mono_lib.count && !mono_stars_of(&mono_lib) && !mono_applied[1]);
    CHECK(!strcmp(mono_gone[1],"Mono 01") && mono_writes==before && cell_store[1000]==3);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    /* Reopened: the cells match no recipe now */
    press(OMK_KEY_INFO,0);CHECK(!mono_applied[1] && mono_own[1]);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* A failed automatic save leaves the profile applied and returns to the same draft on re-entry. */
    press(OMK_KEY_INFO,0);press(OMK_KEY_RIGHT,0);to_panel();press(OMK_KEY_DOWN,0);
    press(OMK_KEY_DIAL_FRONT,1);go_left();press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(style.sheet==SH_NONE && visit && queued && mono.page==MP_LIBRARY);   /* leaving saves (R4-9), no question */
    short_write=1;flush_job();short_write=0;press(OMK_KEY_DOWN,0);
    CHECK(mono_keep==3 && !mono_lib.count);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    press(OMK_KEY_INFO,0);CHECK(mono.page==MP_EDITOR && mono.tool==MT_FILTER && mono.dirty);
    CHECK(!strcmp(mono.message,"Not saved"));
    press(OMK_KEY_RIGHT,0);CHECK(mono.focus);tap_ok();CHECK(!mono.focus && mono.page==MP_EDITOR);   /* OK: Done */
    press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(!visit && !mono_keep && mono_lib.count==1 && mono_applied[1]==MONO_PRESETS+1);
    /* R5-16: that was an edit of the preset Neutral - saved under its name, standing in for it in its place; its More
       ends in Restore built-in version (no question), which deletes the copy, the profile keeping its settings */
    CHECK(!strcmp(mono_names[MONO_PRESETS],"Neutral") && mono_origin(&mono_lib,MONO_PRESETS)==1);
    CHECK(mono_stand_in(&mono_lib,0)==MONO_PRESETS);
    press(OMK_KEY_INFO,0);CHECK(mono.cursor==MONO_PRESETS && lib_find(&lib,nlooks)<0 && lib_find(&lib,nlooks+MONO_PRESETS)==1);
    CHECK(lib_src_cb(nlooks+MONO_PRESETS)==(LS_BUILTIN|LS_EDITED));
    press(OMK_KEY_INFO,0);
    {int rows[MM_COUNT],n=mono_manage_rows(&mono,&mono_lib,rows);CHECK(n==5 && rows[0]==MM_EDIT && rows[4]==MM_RESTORE);}
    snapshot("mono-manage-standin");
    for(int i=0;i<4;i++)press(OMK_KEY_DOWN,0);
    press(OMK_KEY_OK,0);flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(mono.message,"Built-in version restored") && !mono_lib.count && mono.cursor==0 && mono.page==MP_LIBRARY);
    CHECK(!mono_applied[1] && !strcmp(mono_gone[1],"Neutral"));
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* Both generations damaged: read only, no write is attempted */
    files[3].data[0]^=1;files[4].data[0]^=1;
    CHECK(!mono_read(api,NULL,&disk));
    files[3].data[0]^=1;files[4].data[0]^=1;    /* repaired: the card as it was */
    current_profile=OMK_PROF_COLOR(1);
}
static int index_of(const char *name){
    for(int i=0;i<nlooks;i++)if(!strcmp(shelf_names[i],name))return i;
    return -1;
}
static int writes_at_start;
static int writes_changed(void){return writes!=writes_at_start;}
/* The workspace (spec 5.2): edit in place, a new recipe, Start from Colour n now, Blend with */
static void ws_to(int tool,int control){  /* from the tool list: to a tool's control, focused */
    while(style.ws_tool!=tool)press(OMK_KEY_DOWN,0);
    press(OMK_KEY_RIGHT,0);
    while(style.ws_ctl[tool]!=control)press(tool==WT_COLOUR?OMK_KEY_DIAL_REAR:OMK_KEY_DOWN,1);   /* Colour: tabs */
    CHECK(style.ws_focus);
    /* into a tool is Live View from the start (monochrome: the panel); INFO: the panel, where the checks
       below start */
    if(!t_live)to_panel();
    CHECK(style.see_through==!mono_visit && style.ws_focus);   /* round 13: no panel, Live View only */
}
static void actions_flow(void){
    CHECK(press(OMK_KEY_INFO,0) && visit && library.count==6 && archive_writable);
    /* Edit a saved favourite in place: name, place and favourite stay; Save and apply writes the profile once */
    int target=imported+1;
    char name[SHELF_NAME+1];strcpy(name,shelf_names[target]);
    browse(target);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);step(NULL);CHECK(stepped[0]==target+1 && own[0].on);
    press(OMK_KEY_INFO,0);browse(target);
    if(!((stars_of(&library)>>target)&1))star(target);
    u32 stars=stars_of(&library),count=library.count,generation_now=library.generation;
    manage(target,SR_RENAME);
    CHECK(style.sheet_n==5 && style.sheet_rows[0]==SR_EDIT && style.sheet_rows[1]==SR_DUP && style.sheet_rows[2]==SR_RENAME);
    CHECK(style.sheet_rows[3]==SR_UNFAV && style.sheet_rows[4]==SR_DELETE);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* Leaving a changed draft saves it as it is (R4-4): your recipe in place, and in force (round 13), its camera
       settings aside (they go in an OK press) */
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.page==ST_WORKSPACE && wsd.src==target && !strcmp(style.ws_what,"Your recipe"));
    CHECK(!strcmp(style.ws_ok,"Done"));
    ws_to(WT_COLOUR,0);press(OMK_KEY_DIAL_FRONT,2);CHECK(wsd.dirty && !strcmp(style.ws_ok,"Done"));
    {int st=stepped[0];
     go_left();go_left();CHECK(style.sheet==SH_NONE && style.page==ST_LIBRARY && queued);
     CHECK(studio_apply_job&APPLY_VALUES);step(NULL);flush_job();press(OMK_KEY_DOWN,0);press(OMK_KEY_UP,0);
     CHECK(library.generation!=generation_now && !wsd.dirty && stepped[0]==st && !strcmp(shelf_names[target],name));
     browse(target);}
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(!wsd.dirty);
    ws_to(WT_COLOUR,0);
    struct recipe v;ws_value(&wsd,&v);
    int hue=v.v[EV_HUE]+2>7?5:v.v[EV_HUE]+2;
    press(OMK_KEY_DIAL_FRONT,hue-v.v[EV_HUE]);ws_value(&wsd,&v);CHECK(v.v[EV_HUE]==hue);snapshot("edit-in-place");
    /* A held OK resets one control only */
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,1);hold_ok();ws_value(&wsd,&v);
    CHECK(v.v[EV_HUE]==hue && !wsd.adj[WP_SAT]);
    /* Back to the tools and into Colour again: Live View - the draft's tables previewed on the profile */
    go_left();press(OMK_KEY_RIGHT,0);
    CHECK(style.see_through && style.ws_focus && preview_k==view.slot && preview.hue[0]==hue);
    snapshot("ws-see-through");
    {prof_t was=preview;press(OMK_KEY_DIAL_FRONT,-1);CHECK(memcmp(&was,&preview,sizeof(was)));   /* the preview follows */
     press(OMK_KEY_DIAL_FRONT,1);CHECK(!memcmp(&was,&preview,sizeof(was)));}
    /* Hide UI: Right takes it all off, the dials still adjust (the preview follows), any other key only shows it */
    /* INFO: the bars by H, S, L over Live View (R4-11), the preview still on; again: the wheel */
    snapshot("st-colour-one");             /* R5-13: one colour's H, S, L first; INFO all colours, the wheel */
    press(OMK_KEY_INFO,0);CHECK(style.see_through && style.ws_view[WT_COLOUR]==1 && style.ws_focus && preview_k==view.slot);
    snapshot("st-colour-bars");
    {int k=style.ws_ctl[WT_COLOUR];press(OMK_KEY_DIAL_REAR,1);snapshot("st-colour-bars-sat");press(OMK_KEY_DIAL_REAR,-1);
     CHECK(style.ws_ctl[WT_COLOUR]==k);}
    press(OMK_KEY_INFO,0);CHECK(style.see_through && style.ws_view[WT_COLOUR]==2 && !style.ui_hidden && style.ws_focus);
    snapshot("st-colour-wheel");
    /* Left / Right: the value, a step at a time (round 13); the control stays, Left never leaves; MENU: the tools */
    {int k=style.ws_ctl[WT_COLOUR];signed char adj[WP_COUNT];memcpy(adj,wsd.adj,sizeof adj);
     press(OMK_KEY_RIGHT,0);CHECK(style.ws_ctl[WT_COLOUR]==k && memcmp(adj,wsd.adj,sizeof adj) && style.see_through);
     press(OMK_KEY_LEFT,0);CHECK(style.ws_ctl[WT_COLOUR]==k && !memcmp(adj,wsd.adj,sizeof adj) && style.ws_focus);
     for(int i=0;i<3 && style.ws_ctl[WT_COLOUR]>0;i++)press(OMK_KEY_DIAL_REAR,-1);
     CHECK(style.ws_ctl[WT_COLOUR]==0 && style.see_through);
     go_left();CHECK(!style.ws_focus && style.see_through && style.ws_rail && preview_k>=0);   /* round 20: the rail, the draft still shown */
     press(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.see_through);
     for(int i=0;i<3 && style.ws_ctl[WT_COLOUR]!=k;i++)press(OMK_KEY_DIAL_REAR,1);
     CHECK(style.ws_ctl[WT_COLOUR]==k);}
    /* INFO cycles the views, all over Live View, kept per tool; MENU and OK: back to the rail (round 20) */
    press(OMK_KEY_INFO,0);CHECK(style.see_through && style.ws_view[WT_COLOUR]==0 && preview_k>=0 && style.ws_focus);
    press(OMK_KEY_INFO,0);CHECK(style.see_through && style.ws_view[WT_COLOUR]==1 && !style.ui_hidden && style.ws_focus);
    press(OMK_KEY_INFO,0);press(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_COLOUR]==0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus && style.see_through && style.ws_rail && preview_k>=0);
    press(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.see_through);
    tap_ok();CHECK(!style.ws_focus && style.see_through && style.ws_rail && preview_k>=0 && style.page==ST_WORKSPACE);
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.ws_focus && style.see_through);   /* no panel (round 13) */
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(!style.ws_focus && style.see_through && style.ws_rail && preview_k>=0 && style.page==ST_WORKSPACE);
    {   /* the see-through bar of each tool (the frames for review; no values change) */
        static const struct{int tool,ctl;const char *name;}bars[]={{WT_SPLIT,0,"st-split"},{WT_WB,2,"st-wb"},
            {WT_TONE,2,"st-tone"},{WT_TONE,5,"st-tone-2"},{WT_MIX,1,"st-mix"},{WT_DETAIL,3,"st-detail"},{WT_FX,1,"st-effects"},{WT_FX,2,"st-effects-pinhole"},{WT_FX,3,"st-effects-edge"},{WT_FX,WE_SHADE_TB,"st-effects-shade"},{WT_FX,WE_FRAME,"st-effects-frame"},{WT_FX,WE_STAR,"st-effects-star"},{WT_FX,WE_BLUR_TB,"st-effects-blur"},{WT_BASE,1,"st-base"}};
        t_live=1;
        for(unsigned i=0;i<sizeof bars/sizeof bars[0];i++){
            int gnd=0,vig=bars[i].tool==WT_FX,vctl=bars[i].ctl;
            ws_to(bars[i].tool,vig?0:bars[i].ctl);   /* Effects: the effect, vctl steps along */
            if(gnd){                        /* 2 stops over the top, the line 10 % higher; then back as it was */
                struct recipe r;press(OMK_KEY_DIAL_FRONT,2);press(OMK_KEY_DIAL_REAR,-2);ws_value(&wsd,&r);
                CHECK(r.x[RX_GND]==2 && r.x[RX_GND_LINE]==-2);
            }
            if(vig){                        /* R5-42 (owner 2026-12-14: one at a time): the rear dial vctl effects along (round 51) -
                                               Vignette -2, Pin Hole 3, White Edge 3 (each alone), the ART effects; live */
                struct recipe r;press_raw(OMK_KEY_DIAL_REAR,vctl);ws_value(&wsd,&r);CHECK(ws_effect(&r)==vctl);
                if(vctl==WE_VIGNETTE)CHECK(r.x[RX_SHADING]==-2 && !r.x[RX_ART]);
                if(vctl==WE_VIGNETTE){      /* round 51: the front dial its strength (+ darker), the rear's effect kept */
                    press_raw(OMK_KEY_DIAL_FRONT,1);ws_value(&wsd,&r);CHECK(r.x[RX_SHADING]==-3 && ws_effect(&r)==WE_VIGNETTE);
                    press_raw(OMK_KEY_DIAL_FRONT,-1);ws_value(&wsd,&r);CHECK(r.x[RX_SHADING]==-2);
                }
                if(vctl==WE_PINHOLE)CHECK(r.x[RX_PINHOLE]==3 && !r.x[RX_SHADING]);
                if(vctl==WE_WEDGE)CHECK(r.x[RX_WHITE_EDGE]==3 && !r.x[RX_PINHOLE] && !r.x[RX_SHADING]);
                if(vctl>=WE_ART)CHECK(r.x[RX_ART]==ws_we_art(vctl) && !r.x[RX_SHADING] && !r.x[RX_PINHOLE] && !r.x[RX_WHITE_EDGE]);
                {   /* the strength row of the vignette, Pin Hole, White Edge; none for the ART effects */
                    struct ws_ctl c[WS_CTLS];int n=ws_controls(WT_FX,0,c),shown=0;
                    for(int k=1;k<n;k++)shown+=!ws_ctl_hidden(c,k,&r);
                    CHECK(shown==(vctl<WE_ART));
                }
                if(vctl==WE_ART+1){         /* the tiles: the one beside tapped, one step; back */
                    CHECK(studio_touch(ST_TAP,635,150));ws_value(&wsd,&r);CHECK(ws_effect(&r)==vctl+1);
                    CHECK(studio_touch(ST_TAP,400,150));ws_value(&wsd,&r);CHECK(ws_effect(&r)==vctl);
                }
            }
            CHECK(style.see_through);snapshot(bars[i].name);
            if(bars[i].tool==WT_BASE){ws_base_on=0;draw_visit();snapshot("st-base-default");ws_base_on=1;draw_visit();}
            if(bars[i].tool==WT_DETAIL&&bars[i].ctl==3){   /* round 29's default: Sharpness and Grain */
                int keep=style.ws_ctl[WT_DETAIL];ws_effects_on=0;style.ws_ctl[WT_DETAIL]=1;draw_visit();
                snapshot("st-detail-default");
                {   /* the grain's tiles (owner 2026-12-14): the one beside the middle tapped, one step; on the tiles */
                    struct recipe r;int ty;ws_value(&wsd,&r);ty=r.x[RX_GRAIN_TYPE];
                    CHECK(studio_touch(ST_TAP,635,237));ws_value(&wsd,&r);
                    CHECK(r.x[RX_GRAIN_TYPE]==(ty+1)%RX_GRAIN_TYPES && style.ws_half==1 && style.ws_ctl[WT_DETAIL]==1);
                    CHECK(studio_touch(ST_TAP,400,237));ws_value(&wsd,&r);CHECK(r.x[RX_GRAIN_TYPE]==ty);
                    style.ws_half=0;
                    press_raw(OMK_KEY_DIAL_FRONT,2);press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_half==1 && style.ws_ctl[WT_DETAIL]==1);
                    snapshot("st-detail-grain-on");                                     /* on, on the tiles */
                    press_raw(OMK_KEY_UP,0);press_raw(OMK_KEY_DIAL_FRONT,-2);ws_value(&wsd,&r);CHECK(!r.x[RX_GRAIN]);
                    ws_value(&wsd,&r);CHECK(r.x[RX_GRAIN_TYPE]==ty);
                }
                ws_effects_on=1;style.ws_ctl[WT_DETAIL]=keep;draw_visit();
            }
            if(ws_views(bars[i].tool)==2 && bars[i].ctl!=5){   /* R5-13: the other view, INFO; again: back */
                char v2[32];snprintf(v2,sizeof v2,"%s-v2",bars[i].name);
                press(OMK_KEY_INFO,0);CHECK(style.ws_view[bars[i].tool]==1 && style.see_through);snapshot(v2);
                press(OMK_KEY_INFO,0);CHECK(style.ws_view[bars[i].tool]==0);
            }
            if(gnd){press(OMK_KEY_DIAL_FRONT,-2);press(OMK_KEY_DIAL_REAR,2);}
            if(vig){struct recipe r;press_raw(OMK_KEY_DIAL_REAR,-vctl);ws_value(&wsd,&r);CHECK(ws_effect(&r)==WE_NONE);}
            press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
        }
        {   /* Round 21: Grain type, the front dial through the tiles by name; round 30: one control, its second
               bar, always there (faded while the grain is off) */
            struct ws_ctl c[WS_CTLS];struct recipe r;
            CHECK(ws_controls(WT_DETAIL,0,c)==7 && c[5].front==WP_GRAIN && c[5].rear==WP_GRAIN_TYPE && c[5].kind==CK_PAIR);
            ws_value(&wsd,&r);CHECK(!r.x[RX_GRAIN] && !ws_ctl_hidden(c,5,&r));
            ws_to(WT_DETAIL,5);CHECK(!style.ws_half);press(OMK_KEY_DIAL_FRONT,2);
            ws_value(&wsd,&r);CHECK(r.x[RX_GRAIN]==2 && r.x[RX_GRAIN_TYPE]==0);
            press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_DETAIL]==5 && style.ws_half==1);   /* the D-pad: its tile */
            press_raw(OMK_KEY_DIAL_FRONT,3);ws_value(&wsd,&r);
            {char b[16];CHECK(r.x[RX_GRAIN_TYPE]==3 && !strcmp(ws_text(&r,WP_GRAIN_TYPE,b),"Fine 100"));}
            snapshot("st-detail-grain");
            press_raw(OMK_KEY_DIAL_FRONT,20);ws_value(&wsd,&r);CHECK(r.x[RX_GRAIN_TYPE]==RX_GRAIN_TYPES-1);
            ws_set(&wsd,WP_GRAIN_TYPE,0);ws_set(&wsd,WP_GRAIN,0);
            ws_value(&wsd,&r);CHECK(!r.x[RX_GRAIN] && !r.x[RX_GRAIN_TYPE]);
            draw_visit();snapshot("st-detail-grain-off");
            wsd.adj[WP_GRAIN_TYPE]=0;wsd.adj[WP_GRAIN]=0;
            press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
        }
        {   /* Round 30 (owner): the trash button - a press the next subheading tab (Colour All / Wheel: H, S, L,
               round). Round 33d (owner: also on the sliders; core 0069 - no release comes): One view the highlight down
               H, S, L; every press a step, no held Live View */
            ws_to(WT_COLOUR,0);
            int v0=style.ws_view[WT_COLOUR],part0;
            CHECK(v0==0 && style.ws_ctl[WT_COLOUR]==0);
            /* R5-39 (owner): One view has no H S L column - the trash button does nothing there */
            press_raw(OMK_KEY_DELETE,0);CHECK(style.ws_part==WS_PART_CTL && style.ws_ctl[WT_COLOUR]==0 && !style.ws_peek);
            press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_COLOUR]==1);part0=style.ws_part;
            press_raw(OMK_KEY_DELETE,0);CHECK(style.ws_ctl[WT_COLOUR]==1 && !style.ws_peek && style.ws_part==part0);
            snapshot("st-colour-trash");
            press_raw(OMK_KEY_DELETE,0);CHECK(style.ws_ctl[WT_COLOUR]==2);
            press_raw(OMK_KEY_DELETE,0);CHECK(style.ws_ctl[WT_COLOUR]==0);   /* round */
            press_raw(OMK_KEY_DELETE,0);press_raw(OMK_KEY_DELETE,0);CHECK(style.ws_ctl[WT_COLOUR]==2 && !style.ws_peek);
            press_raw(OMK_KEY_DELETE_UP,0);CHECK(style.ws_ctl[WT_COLOUR]==2 && !style.ws_peek);
            while(style.ws_view[WT_COLOUR]!=v0)press_raw(OMK_KEY_INFO,0);
            style.ws_ctl[WT_COLOUR]=0;
            press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
            /* Split tone: the bands */
            ws_to(WT_SPLIT,0);int b0=zone_row(ws_zone);
            press_raw(OMK_KEY_DELETE,0);press_raw(OMK_KEY_DELETE_UP,0);CHECK(zone_row(ws_zone)==(b0+1)%WS_ZONES);   /* down: H M S All */
            snapshot("st-split-trash");
            press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
        }
        {   /* R5-25: Base's Camera base - the front dial through the four modes - and Mix in: its mode (a share of
               30 % once one is chosen), then its share */
            struct ws_ctl c[WS_CTLS];struct recipe r;
            CHECK(ws_controls(WT_BASE,0,c)==5 && c[3].front==WP_BASE && c[4].kind==CK_PAIR && c[4].rear==WP_BASE_MIX);
            ws_to(WT_BASE,3);press(OMK_KEY_DIAL_FRONT,1);ws_value(&wsd,&r);
            {char b[16];CHECK(r.x[RX_BASE]==RXB_VIVID && !strcmp(ws_text(&r,WP_BASE,b),"Vivid"));}
            CHECK(preview.base[0]==RXB_VIVID);            /* over Live View as it is chosen */
            snapshot("st-base-camera");
            press(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_BASE]==4);
            press(OMK_KEY_DIAL_FRONT,3);ws_value(&wsd,&r);
            {char b[16];CHECK(r.x[RX_BASE2]==RXB_PORTRAIT && r.x[RX_BASE_MIX]==3 && !strcmp(ws_text(&r,WP_BASE_MIX,b),"30 %"));}
            press(OMK_KEY_DIAL_REAR,2);ws_value(&wsd,&r);CHECK(r.x[RX_BASE_MIX]==5);
            snapshot("st-base-mix");
            press(OMK_KEY_DIAL_REAR,20);ws_value(&wsd,&r);CHECK(r.x[RX_BASE_MIX]==RX_BASE_MIX_MAX);
            for(int p=WP_BASE;p<=WP_BASE_MIX;p++)wsd.adj[p]=0;
            ws_value(&wsd,&r);CHECK(!r.x[RX_BASE] && !r.x[RX_BASE2] && !r.x[RX_BASE_MIX]);
            press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
        }
        t_live=0;
        while(style.ws_tool!=WT_COLOUR)press(OMK_KEY_UP,0);
    }
    int w=writes;
    press(OMK_KEY_OK,0);CHECK(writes==w+1 && !visit && queued && stepped[0]==target+1);
    finish_save();                          /* no name page: the copy is replaced */
    CHECK(library.count==count && stars_of(&library)==stars && named(target,name) && copy_values[1][EV_HUE]==hue);
    CHECK(library.copies[1].look.hue[0]==hue && library.generation==generation_now+2 && !wsd.dirty);
    step(NULL);CHECK(held[0].index==target+1 && own[0].v[EV_HUE]==hue && writes==w+1);
    disk_matches();
    /* Unchanged: plain Apply, nothing saved */
    CHECK(press(OMK_KEY_INFO,0) && style.page==ST_LIBRARY && view.cursor==target);
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(!strcmp(style.ws_ok,"Done"));
    press(OMK_KEY_OK,0);CHECK(writes==w+2 && !visit && !queued && library.generation==generation_now+2);
    press(OMK_KEY_OK_UP,0);step(NULL);
    /* A half-press keeps a changed draft; the next visit opens on it, the tool as it was */
    CHECK(press(OMK_KEY_INFO,0));press(OMK_KEY_RIGHT,0);to_panel();ws_to(WT_TONE,0);press(OMK_KEY_DIAL_FRONT,1);
    CHECK(wsd.dirty);ws_value(&wsd,&v);
    CHECK(cp_k==0 && !cp_due);              /* round 24: the draft's cells shown */
    shelf_over(visit,0,0);CHECK(!visit);
    CHECK(cp_k==0);                         /* a half-press: no window, the cells stay until the next key */
    CHECK(press(OMK_KEY_INFO,0) && style.page==ST_WORKSPACE && wsd.dirty && style.ws_tool==WT_TONE && !style.message);
    CHECK(cp_k==0 && !cp_due);              /* that key: the draft shown again over the same own values */
    {struct recipe again;ws_value(&wsd,&again);CHECK(!memcmp(&again,&v,sizeof(v)));}
    snapshot("ws-resumed");
    /* Hold MENU: Undo all changes; then MENU back to the library writes nothing */
    go_left();reset_sheet();CHECK(style.sheet==SH_WSMORE);
    sheet_to(SR_DISCARD);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(style.sheet==SH_NONE && !wsd.dirty && visit);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(style.page==ST_LIBRARY && !wsd.dirty && !queued && writes==w+2);
    /* New recipe: neutral settings; Save new and apply gives it a free default name and applies it */
    for(int i=0;i<LIB_ROWS && style.lib_item!=LR_NEW;i++)press(OMK_KEY_DOWN,0);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_WORKSPACE && wsd.src==-1 && wsd.base_src==WS_NEUTRAL && !strcmp(style.ws_what,"From Neutral"));
    CHECK(!strcmp(style.ws_ok,"Done"));
    ws_value(&wsd,&v);
    for(int j=0;j<EV_COUNT;j++)CHECK(!v.v[j]);
    CHECK(!v.look.sat[0] && !v.look.contrast && !v.look.wb_on);
    /* Format v2 fields on it: halation 3, radius -1 (its shape row's front dial); glow 2; WB Shade */
    ws_to(WT_DETAIL,1);press(OMK_KEY_DIAL_FRONT,3);press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,-1);
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,2);
    snapshot("ws-fx");
    while(style.ws_ctl[WT_DETAIL]<WS_CTLS-1 && style.ws_ctl[WT_DETAIL]<6)press(OMK_KEY_DOWN,0);
    snapshot("ws-fx-mono");
    press(OMK_KEY_INFO,0);snapshot("see-through-fx");press(OMK_KEY_INFO,0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);snapshot("ws-fx-nav");
    /* R4-8: the A-B shift over Live View as the matrix's gains while the draft keeps the camera's WB mode */
    lib_cells_on=0;                         /* (round 25: with lib_cells the camera's own WB is written instead, below) */
    press_raw(OMK_KEY_INFO,0);press_raw(OMK_KEY_INFO,0);   /* the preview's own back (a key; the see-through on, off) */
    fake_wb=18;for(int i=1580;i<1606;i++)cell_store[i]=0;wb_snapshot();   /* the camera as R4-8 has it (the fake's apply
                                                                          writes no WB of its own) */
    t_live=1;ws_to(WT_WB,2);press(OMK_KEY_DIAL_FRONT,2);step(NULL);
    CHECK(style.wb_live && preview.wb_ab==2 && !preview.wb_gm && preview_k>=0 && last_block_on &&
          ((last_block[OMK_ISPB_PRESENT]|last_block[OMK_ISPB_PRESENT+1]<<8)&OMK_ISPB_P_MATRIX));
    {   int r0=(s16)(last_block[OMK_ISPB_MATRIX]|last_block[OMK_ISPB_MATRIX+1]<<8),
            b2=(s16)(last_block[OMK_ISPB_MATRIX+16]|last_block[OMK_ISPB_MATRIX+17]<<8);
        CHECK(r0>128 && b2<128); }          /* A: red up, blue down */
    snapshot("see-through-wb-live");
    /* R4-8: a change of WB mode over Live View as the temperatures' gains: Daylight (6) in force, Shade in the draft
       (warmer: red up, blue down), Kelvin 5400 in force and the draft's 3000 K (cooler); Auto: shown after Save */
    fake_wb=6;wb_snapshot();press(OMK_KEY_UP,0);press(OMK_KEY_UP,0);CHECK(style.ws_ctl[WT_WB]==0);
    press(OMK_KEY_DIAL_FRONT,3);step(NULL);
    CHECK(style.wb_live && preview.wb_kr>0 && preview.wb_kb<0 && preview.wb_ab==2 && last_block_on);
    {   int r0=(s16)(last_block[OMK_ISPB_MATRIX]|last_block[OMK_ISPB_MATRIX+1]<<8),
            b2=(s16)(last_block[OMK_ISPB_MATRIX+16]|last_block[OMK_ISPB_MATRIX+17]<<8);
        CHECK(r0>140 && b2<110); }
    snapshot("see-through-wb-mode-live");
    press(OMK_KEY_DIAL_FRONT,-2);step(NULL);           /* Auto: no temperature */
    CHECK(!style.wb_live && !preview.wb_kr && !preview.wb_kb);
    fake_wb=9;fake_kelvin=5400;wb_snapshot();press(OMK_KEY_DIAL_FRONT,4);step(NULL);   /* Kelvin, the draft's step */
    ws_value(&wsd,&v);
    CHECK(v.x[RX_WB]==RXW_KELVIN && style.wb_live && (preview.wb_kr!=0)==(rx_kelvin(v.x[RX_KELVIN])!=5400));
    press(OMK_KEY_DIAL_FRONT,-5);step(NULL);           /* the camera's own mode again */
    CHECK(style.wb_live && !preview.wb_kr && !preview.wb_kb);
    fake_wb=18;wb_snapshot();press(OMK_KEY_DOWN,0);press(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_WB]==2);step(NULL);
    press(OMK_KEY_DIAL_FRONT,-2);CHECK(!preview.wb_ab);tap_ok();t_live=0;
    lib_cells_on=1;fake_wb=18;wb_snapshot();
    ws_to(WT_WB,0);press(OMK_KEY_DIAL_FRONT,3);
    CHECK(fake_wb==8 && style.wb_live && !preview.wb_kr && !preview.wb_kb && cam_wb.mode==18);   /* round 25: the draft's
                                            WB mode the camera's own while shown; Studio still knows the profile's own */
    go_left();
    ws_value(&wsd,&v);
    CHECK(v.x[RX_HALATION]==3 && v.x[RX_HALATION+1]==-1 && v.x[RX_GLOW]==2 && v.x[RX_WB]==RXW_SHADE && !recipe_check(&v));
    wb_mode=-1;
    while(style.ws_tool!=WT_BASE)press(OMK_KEY_DOWN,0);
    press(OMK_KEY_OK,0);CHECK(writes==w+3 && !visit && !strncmp(draft_name,"New 01      ",LOOK_NAME));
    CHECK(wb_mode==8 && !wb_kelvin);        /* the recipe's WB mode Shade written in the same press (camera number 8) */
    finish_save();step(NULL);
    CHECK(press(OMK_KEY_INFO,0) && style.page==ST_LIBRARY);
    int fresh=index_of("New 01");CHECK(fresh==nlooks-1 && library.count==count+1);
    CHECK(stepped[0]==fresh+1 && held[0].index==fresh+1 && view.cursor==fresh);
    for(int j=0;j<EV_COUNT;j++)CHECK(!copy_values[fresh-imported][j]);
    CHECK(copy_x[fresh-imported][RX_HALATION]==3 && copy_x[fresh-imported][RX_WB]==RXW_SHADE);
    {struct studio_archive disk;           /* the card holds them: archive version 3 */
     CHECK(studio_read(api,NULL,library.bank,&disk) && !memcmp(disk.copies[fresh-imported].x,v.x,RX_COUNT));
     CHECK(files[1+(library.generation&1)].data[4]==3);
     capture("STUDY2V3.DAT",files[1+(library.generation&1)].data,files[1+(library.generation&1)].len);}   /* for the JS test */
    writes_at_start=writes;
    /* Start from Colour 1 now: Colour Profile 1's camera cells and CADCOLOR's settings in force for it */
    for(int j=0;j<12;j++)cell_store[928+j]=(s16)(j%11-5);
    cell_store[908]=1;cell_store[904]=-1;cell_store[976]=2;cell_store[977]=-3;cell_store[978]=4;
    browse(0);press(OMK_KEY_RIGHT,0);to_panel();
    {   /* round 24: a preview's cells are over them now - these stand for the profile's own (as Capture reads them) */
        u16 c[LOOK_CELLS];s16 x[LOOK_CELLS];look_t z={0};look_cells(&z,0,c,x);
        static const s16 o[5]={1,-1,2,-3,4};
        CHECK(cp_k==0 && cp_writes);
        for(int j=0;j<LOOK_CELLS;j++){
            int i=0;while(i<cp_n && cp_cell[i]!=c[j])i++;
            CHECK(i<cp_n);cp_own[i]=cell_store[c[j]]=(s16)(j<12?j%11-5:o[j-12]);
        }
    }
    ws_to(WT_BASE,0);
    press(OMK_KEY_DIAL_FRONT,-2);CHECK(wsd.base_src==WS_CAPTURE && !strcmp(style.ws_base,"Colour 1 now"));
    ws_value(&wsd,&v);
    CHECK(v.look.sat[0]==-5 && v.look.sat[11]==-5 && v.look.sat[5]==0 && v.look.contrast==1);
    CHECK(v.look.sharpness==-1 && v.v[EV_SHARP]==-1 && v.look.highlights==2 && v.look.midtones==-3);
    CHECK(v.look.shadows==4 && v.v[EV_HUE]==own[0].v[EV_HUE]);
    snapshot("ws-capture");
    cell_store[928]=9;{int i=0;while(i<cp_n && cp_cell[i]!=928)i++;CHECK(i<cp_n);cp_own[i]=9;}          /* out of the camera's range: refused, the base stays */
    press(OMK_KEY_DIAL_FRONT,1);CHECK(wsd.base_src==WS_NEUTRAL);
    press(OMK_KEY_DIAL_FRONT,-1);CHECK(wsd.base_src==WS_NEUTRAL && !strcmp(style.message,"Camera settings out of range"));
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);reset_sheet();
    sheet_to(SR_DISCARD);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(style.page==ST_LIBRARY && !writes_changed());
    for(int j=0;j<20;j++)cell_store[904+j]=0;
    for(int j=0;j<12;j++)cell_store[928+j]=0;
    for(int j=0;j<9;j++)cell_store[976+j]=0;
    /* Blend with: A built-in look 0, B the new neutral copy, at 0 %, 100 % and 30 % */
    struct recipe a,b,want;
    resolve(0,&a);resolve(fresh,&b);
    browse(0);press(OMK_KEY_RIGHT,0);to_panel();ws_to(WT_BASE,1);
    press(OMK_KEY_DIAL_FRONT,fresh+1);CHECK(wsd.blend==fresh && wsd.share==50 && !strcmp(style.ws_blend,"New 01"));
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_REAR,-6);CHECK(wsd.share==0);
    ws_value(&wsd,&v);CHECK(!memcmp(v.v,a.v,EV_COUNT) && !memcmp(v.look.sat,a.look.sat,12) && v.look.contrast==a.look.contrast);
    press(OMK_KEY_DIAL_REAR,20);CHECK(wsd.share==100);
    ws_value(&wsd,&v);CHECK(!memcmp(v.v,b.v,EV_COUNT) && !v.look.sat[0]);
    press(OMK_KEY_DIAL_REAR,-7);CHECK(wsd.share==30 && !recipe_mix(&a,&b,30,&want));
    ws_value(&wsd,&v);CHECK(!memcmp(v.v,want.v,EV_COUNT) && !memcmp(v.look.sat,want.look.sat,12));
    snapshot("ws-blend");
    /* More -> Save as new: the name page, saved without applying */
    go_left();press(OMK_KEY_INFO,0);sheet_to(SR_SAVEAS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_NAME && !strncmp(draft_name,"Mix 01      ",LOOK_NAME));
    press(OMK_KEY_OK,0);finish_save();CHECK(!strcmp(style.message,"Copy saved") && style.page==ST_LIBRARY);
    int mixed=index_of("Mix 01");CHECK(mixed==nlooks-1 && library.count==count+2 && writes_changed()==0);
    CHECK(!memcmp(copy_x[mixed-imported],want.x,RX_COUNT) && want.x[RX_HALATION]==0);
    CHECK(!memcmp(copy_values[mixed-imported],want.v,EV_COUNT) && !memcmp(library.copies[mixed-imported].look.sat,
                                                                          want.look.sat,12));
    {const struct studio_blend *bl=&library.blends[mixed-imported];    /* saved from the blend: what it was made of */
     CHECK(bl->on && bl->share==30 && !strcmp(bl->b.look.name,"New 01") && !strcmp(bl->base.look.name,shelf_names[0]));}
    disk_matches();
    /* The library is full: Save new and apply applies and keeps the draft, Applied, not saved */
    CHECK(library.count==STUDIO_COPIES);
    browse(0);press(OMK_KEY_RIGHT,0);to_panel();ws_to(WT_COLOUR,1);press(OMK_KEY_DIAL_FRONT,1);go_left();
    w=writes;press(OMK_KEY_OK,0);CHECK(writes==w+1 && !visit && !queued && !stepped[0]);
    press(OMK_KEY_OK_UP,0);step(NULL);CHECK(own[0].on && !held[0].index);
    CHECK(press(OMK_KEY_INFO,0) && style.page==ST_WORKSPACE && wsd.dirty && !strcmp(style.message,"Not saved"));
    press(OMK_KEY_INFO,0);sheet_to(SR_SAVEAS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_WORKSPACE && !strcmp(style.message,"Not saved: too many recipes"));
    press(OMK_KEY_INFO,0);sheet_to(SR_DISCARD);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_WORKSPACE && !wsd.dirty && wsd.src==0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_LIBRARY);
    /* Source deletion: the mix keeps its own values */
    delete_at(fresh);finish_save();
    CHECK(!strcmp(style.message,"Deleted") && index_of("New 01")<0);
    mixed=index_of("Mix 01");CHECK(mixed>=imported && !memcmp(copy_values[mixed-imported],want.v,EV_COUNT));
    disk_matches();
    struct studio_archive restarted;       /* and after a restart */
    CHECK(studio_read(api,NULL,library.bank,&restarted) && !memcmp(restarted.copies[mixed-imported].values,want.v,EV_COUNT));
    CHECK(restarted.blends[mixed-imported].on && restarted.blends[mixed-imported].share==30);
    /* The mix reopens as its blend, though New 01 is gone: B by its values and name, 30 %, the same recipe */
    w=writes;
    browse(mixed);press(OMK_KEY_RIGHT,0);to_panel();
    CHECK(style.page==ST_WORKSPACE && wsd.src==mixed && wsd.blend==WS_KEPT && wsd.base_src==WS_KEPT && wsd.share==30);
    CHECK(!strcmp(style.ws_blend,"New 01") && !strcmp(style.ws_base,shelf_names[0]) && !wsd.dirty);
    ws_value(&wsd,&v);CHECK(!memcmp(v.v,want.v,EV_COUNT));
    snapshot("ws-blend-kept");
    ws_to(WT_BASE,2);press(OMK_KEY_DIAL_FRONT,1);CHECK(wsd.share==35 && wsd.dirty);   /* still a blend to change (5 % a click) */
    go_left();press(OMK_KEY_INFO,0);sheet_to(SR_DISCARD);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(wsd.blend==WS_KEPT && wsd.share==30 && !wsd.dirty);                          /* discard: the saved blend */
    ws_to(WT_BASE,1);press(OMK_KEY_DIAL_FRONT,1);CHECK(wsd.blend==0 && wsd.share==30); /* Blend with: the list again */
    go_left();press(OMK_KEY_INFO,0);sheet_to(SR_DISCARD);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_LIBRARY && writes==w);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
}
static int on_row(int r)                    /* the cursor is on row r (a recipe of either kind, or a row of its own) */
{
    int it=lib.row[r];
    return it>=nlooks?mono_visit && mono_item==it-nlooks:it<0?(mono_visit?mono_item==it:style.lib_item==it):
           !mono_visit && style.lib_item==it;
}
/* R5-16 (owner 2026-12-11): the library as a filmstrip - Colour (New, the card's looks, yours, Settings), Mono (the
 * same) and Stock (the camera's named modes, then its screen). Left/Right or the rear dial along the strip, stopping at
 * the ends; the front dial the tab, back on the frame it was left on; INFO the card; Down edits, Up its More; browsing
 * writes nothing */
static void list_flow(void){
    int w=writes;
    CHECK(press(OMK_KEY_INFO,0) && visit && style.page==ST_LIBRARY && stars_of(&library));
    int ownc=nlooks-imported,ownm=(int)mono_lib.count,named=0;
    struct lib_list t;struct lib_kind ck,mk;
    stock_scan();lib_kinds(&ck,&mk);
    for(int k=0;k<stocks;k++)named+=lib_mode_named(stock_mode[k]);
#define BUILD(tab,n) lib_build(&t,tab,&ck,&mk,n)
    BUILD(LT_COLOUR,stocks);
    CHECK(t.row[0]==LR_NEW && t.n==imported+ownc+2 && t.row[t.n-1]==LR_SETTINGS);
    for(int r=1;r<t.n-1;r++)CHECK(t.row[r]>=0 && t.row[r]<nlooks && lib_find(&t,t.row[r])==r);
    BUILD(LT_MONO,stocks);
    CHECK(t.row[0]==LR_NEW_MONO && t.n==MONO_PRESETS+ownm+2 && t.row[t.n-1]==LR_SETTINGS);
    for(int r=1;r<t.n-1;r++)CHECK(t.row[r]>=nlooks && t.row[r]<nlooks+MONO_PRESETS+ownm);
    BUILD(LT_STOCK,stocks);
    CHECK(stocks==FAKE_STOCKS && named==FAKE_STOCKS-1 && t.n==named+1 && t.row[t.n-1]==LR_STOCK);   /* 58: left out */
    for(int r=1;r<t.n-1;r++)CHECK(!(lib_mode_art(stock_mode[LR_MODE_INDEX(t.row[r-1])]) &&
                                    !lib_mode_art(stock_mode[LR_MODE_INDEX(t.row[r])])));   /* the modes, then ART */
    {   /* the compact list: picture modes three a line, an ART filter's variants one line */
        static short ro[LIB_ROWS],co[LIB_ROWS];char fam[24];
        int lines=lib_stock_layout(&t,ro,co);
        CHECK(ro[0]==0 && co[0]==0 && ro[2]==0 && co[2]==2 && ro[3]==1 && co[3]==0);
        int pin=lib_find(&t,LR_MODE(20)),pin3=lib_find(&t,LR_MODE(20+2));        /* Pin Hole I and III */
        CHECK(stock_mode[18]==35 && pin>=0 && ro[lib_find(&t,LR_MODE(18))]==ro[lib_find(&t,LR_MODE(20))] &&
              co[lib_find(&t,LR_MODE(20))]==2 && ro[t.n-1]==lines-1 && pin3>pin);
        CHECK(lib_family(35,fam,sizeof(fam))==1 && !strcmp(fam,"Pin Hole") && lib_family(37,fam,sizeof(fam))==3);
        CHECK(lib_family(1,fam,sizeof(fam))==0 && !strcmp(fam,"Natural") && lib_family(63,fam,sizeof(fam))==0);
        CHECK(lib_stock_at(&t,ro,co,1,5)==5);                                   /* the nearest on the line */
    }
    BUILD(LT_STOCK,0);CHECK(t.n==1 && t.row[0]==LR_STOCK);               /* a core without the list: the screen only */
    {   /* a recipe standing in for a card look takes its place; the look itself is not listed */
        static signed char o[LOOK_MAX+STUDIO_COPIES];struct lib_kind c2=ck;
        for(int i=0;i<nlooks;i++)o[i]=0;
        o[nlooks-1]=2;c2.origin=o;
        lib_build(&t,LT_COLOUR,&c2,&mk,0);
        CHECK(lib_find(&t,1)<0 && lib_find(&t,nlooks-1)>0 && t.n==imported+ownc+1);
    }
#undef BUILD
    CHECK(lib_tab_of(LR_NEW,nlooks)==LT_COLOUR && lib_tab_of(LR_NEW_MONO,nlooks)==LT_MONO && lib_tab_of(LR_MODE(3),nlooks)==LT_STOCK);
    to_tab(LT_COLOUR);
    for(int i=0;i<LIB_ROWS && style.lib_item!=LR_NEW;i++)press_raw(OMK_KEY_LEFT,0);
    CHECK(style.lib_item==LR_NEW && !style.lib_preview && preview_k<0);snapshot("library-new");
    press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==LR_NEW);                      /* the strip stops at its ends */
    press_raw(OMK_KEY_RIGHT,0);CHECK(on_row(1) && !style.lib_card);
    press_raw(OMK_KEY_RIGHT,0);snapshot("library-strip");
    {   /* R5-16: the highlighted look over Live View, full screen; New has nothing to show */
        struct recipe r;prof_t want;resolve(style.lib_item,&r);unpack(r.v,&want);
        CHECK(style.lib_preview && preview_k>=0 && !memcmp(preview.hue,want.hue,sizeof(want.hue)) && writes==w);
        int was=style.lib_item;press_raw(OMK_KEY_RIGHT,0);
        resolve(style.lib_item,&r);unpack(r.v,&want);
        CHECK(style.lib_item!=was && style.lib_preview && !memcmp(preview.hue,want.hue,sizeof(want.hue)));
        press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==was);
        press_raw(OMK_KEY_UP,0);CHECK(style.sheet==SH_MORE && !style.lib_preview && preview_k<0);   /* a sheet: none */
        press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.sheet && style.lib_preview && preview_k>=0);
    }
    {   /* Round 24 (owner, round 23: scrolling showed a look only after OK): its camera settings too - the highlighted
           look's 17 cells in the profile while it is shown (only those that change), the profile's own back after */
        u16 c[LOOK_CELLS];s16 x[LOOK_CELLS],own0[LOOK_CELLS];struct recipe r;
        int was=style.lib_item,cw=cp_writes;
#define CELLS_ARE(look_x) do{for(int j=0;j<LOOK_CELLS;j++)if(j!=13)CHECK(cell_store[c[j]]==(look_x)[j]);}while(0)
        resolve(was,&r);look_cells(&r.look,(u32)preview_k,c,x);
        CHECK(cp_k==preview_k && !cp_due);CELLS_ARE(x);
        for(int j=0;j<LOOK_CELLS;j++)own0[j]=cp_own[cp_idx(c[j])];
        cell_store[c[0]]++;cp_now[cp_idx(c[0])]++;   /* one cell off (the test's looks share theirs): only it is written */
        press_raw(OMK_KEY_RIGHT,0);resolve(style.lib_item,&r);look_cells(&r.look,(u32)preview_k,c,x);
        CHECK(cp_k==preview_k && cp_writes==cw+1);CELLS_ARE(x);   /* the next */
        for(int j=0;j<LOOK_CELLS;j++)CHECK(cp_own[cp_idx(c[j])]==own0[j]);
        press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==was && cp_writes==cw+1);
        press_raw(OMK_KEY_UP,0);CHECK(style.sheet && cp_k<0);CELLS_ARE(own0);   /* the preview over: its own back */
        press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(cp_k>=0);
        cp_window=0;                        /* a write refused (outside the core's window): due, back at the next key */
        press_raw(OMK_KEY_UP,0);CHECK(style.sheet && cp_k>=0 && cp_due);
        cp_window=1;press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(cp_k>=0);
        press_raw(OMK_KEY_UP,0);CHECK(cp_k<0 && !cp_due);CELLS_ARE(own0);
        press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(cp_k>=0 && style.lib_preview);
        lib_cells_on=0;press_raw(OMK_KEY_RIGHT,0);CHECK(cp_k<0);CELLS_ARE(own0);   /* [CADCOLOR] lib_cells = off */
        press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==was && cp_k<0);lib_cells_on=1;
        press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_LEFT,0);CHECK(cp_k>=0);
        {   /* Round 25 (owner, round 24: "not updating fully"): a look's WB mode the camera's own while it is shown (the
               camera on Auto could not show a preset's temperature), the profile's own back after */
            int fw0=fake_wb,seen=0;
            for(int i=0;i<LIB_ROWS && !seen;i++){
                resolve(style.lib_item,&r);
                int want=rx_wb_camera(r.x[RX_WB]);
                if(want>=0 && want!=fw0){CHECK(fake_wb==want && !preview.wb_kr && style.wb_live);seen=1;}
                else press_raw(OMK_KEY_RIGHT,0);
            }
            CHECK(seen);
            press_raw(OMK_KEY_UP,0);CHECK(style.sheet && cp_k<0 && fake_wb==fw0);
            press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
            for(int i=0;i<LIB_ROWS && style.lib_item!=was;i++)press_raw(OMK_KEY_LEFT,0);
            CHECK(style.lib_item==was);
        }
#undef CELLS_ARE
    }
    {   /* R5-16 touch: a frame tapped is highlighted (and shown), nothing chosen; a tab tapped is that tab */
        int was=style.lib_item,next=lib.row[lib_find(&lib,was)+1];
        omk_ev_pm_key t={0};t.key=OMK_KEY_TOUCH;t.steps=OMK_TOUCH_TAP;t.x=490;t.y=358;
        CHECK(shelf_keys(&t) && style.lib_item==next && visit && writes==w && style.lib_preview);
        t.x=160;t.y=34;CHECK(shelf_keys(&t) && lib.tab==LT_MONO && mono_visit);
        t.x=70;CHECK(shelf_keys(&t) && lib.tab==LT_COLOUR && !mono_visit && style.lib_item==next);
        press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==was);
    }
    press_raw(OMK_KEY_INFO,0);CHECK(style.lib_card && style.page==ST_LIBRARY && !style.sheet);snapshot("library-card");
    press_raw(OMK_KEY_INFO,0);CHECK(!style.lib_card);
    press_raw(OMK_KEY_DIAL_FRONT,100);CHECK(style.lib_item==LR_SETTINGS);snapshot("library-settings");
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.lib_item==LR_SETTINGS);
    press_raw(OMK_KEY_DIAL_FRONT,-2);int left=style.lib_item;CHECK(left>=0);
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(lib.tab==LT_MONO && mono_visit && on_row(1));snapshot("library-mono");
    press_raw(OMK_KEY_RIGHT,0);CHECK(on_row(2));                        /* a new tab: its first look, not New */
    if(mono_preview_on)CHECK(style.mono_preview && preview.mono_on && preview_k>=0);   /* the mono look too */
    press_raw(OMK_KEY_INFO,0);CHECK(style.lib_card);snapshot("library-mono-card");press_raw(OMK_KEY_INFO,0);
    int sel0=selects;u32 prof0=current_profile;stock_live_on=1;
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(lib.tab==LT_STOCK && !mono_visit && style.lib_item==LR_MODE(0));
    /* round 28: a stock mode highlighted is the camera's mode at once; back to a look, the mode found again */
    CHECK(sp_active && sp_from==prof0 && selected==OMK_PROF_STOCK(fake_stock[0]) && selects==sel0+1);
    snapshot("library-stock");
    /* round 30: Stock is a strip too - Left/Right and the front dial along it, Up/Down nothing */
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.lib_item==LR_MODE(1));
    {   /* owner 2026-12-14: Down on a stock mode - its own settings, the camera's, written as they change (API 49) */
        int w0=se_writes;
        cell_store[311]=1;                  /* Vivid's Gradation: Normal */
        press_raw(OMK_KEY_DOWN,0);
        CHECK(se.open && se.n==4 && se.mode==0 && se.sel==0 && style.stock_ed && visit && se_writes==w0);
        CHECK(se.c[0].cell==117 && se.c[3].cell==311 && se_v.value[3] && !strcmp(se_v.value[3],"Normal"));
        snapshot("stock-edit");
        press_raw(OMK_KEY_RIGHT,0);CHECK(cell_store[117]==1 && se_writes==w0+1 && !strcmp(se_v.value[0],"+1"));
        press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_RIGHT,0);CHECK(cell_store[117]==2 && se_writes==w0+2);   /* stops at +2 */
        press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_DOWN,0);
        CHECK(se.sel==3);                   /* Gradation, the last: stays */
        press_raw(OMK_KEY_RIGHT,0);CHECK(cell_store[311]==2);          /* Normal -> High Key */
        press_raw(OMK_KEY_LEFT,0);press_raw(OMK_KEY_LEFT,0);CHECK(cell_store[311]==3);   /* -> Normal -> Auto */
        press_raw(OMK_KEY_INFO,0);CHECK(cell_store[117]==0 && cell_store[311]==1 && se.open);   /* the camera's defaults */
        press_raw(OMK_KEY_UP,0);press_raw(OMK_KEY_LEFT,0);CHECK(se.sel==2 && cell_store[119]==-1);
        press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);        /* as it was found */
        CHECK(!se.open && !style.stock_ed && visit && cell_store[117]==0 && cell_store[119]==0 && cell_store[311]==1);
        CHECK(style.lib_item==LR_MODE(1) && style.page==ST_LIBRARY && !style.sheet);
        press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_OK,0);press_raw(OMK_KEY_OK_UP,0);
        CHECK(!se.open && visit && cell_store[117]==1 && style.lib_item==LR_MODE(1));   /* OK: kept, the strip again */
        cell_store[117]=0;cell_store[311]=0;
        for(int i=1;i<16;i++)press_raw(OMK_KEY_RIGHT,0);
        CHECK(style.lib_item==LR_MODE(16) && fake_stock[16]==33);   /* Grainy Film I: its effect, filter, toning */
        press_raw(OMK_KEY_DOWN,0);CHECK(se.open && se.n==3 && se.c[0].cell==370 && se.c[1].cell==460);
        press_raw(OMK_KEY_RIGHT,0);CHECK(cell_store[370]==2);       /* Pin Hole */
        press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_RIGHT,0);
        CHECK(cell_store[460]==3);snapshot("stock-edit-art");      /* Red */
        press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);
        CHECK(!se.open && cell_store[370]==0 && cell_store[460]==0 && visit);
        for(int i=1;i<16;i++)press_raw(OMK_KEY_LEFT,0);
        CHECK(style.lib_item==LR_MODE(1));
    }
    press_raw(OMK_KEY_UP,0);CHECK(style.lib_item==LR_MODE(1) && !style.sheet);
    press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==LR_MODE(0));
    press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==LR_MODE(0));                  /* stops at the ends */
    press_raw(OMK_KEY_DIAL_FRONT,100);CHECK(style.lib_item==LR_STOCK);snapshot("library-stock-pm");
    press_raw(OMK_KEY_DIAL_FRONT,-3);snapshot("library-stock-art");
    press_raw(OMK_KEY_DIAL_FRONT,3);CHECK(style.lib_item==LR_STOCK);
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(lib.tab==LT_COLOUR && style.lib_item==left);   /* round the tabs, back where it was */
    press_raw(OMK_KEY_DIAL_REAR,-1);CHECK(lib.tab==LT_STOCK && style.lib_item==LR_STOCK);
    press_raw(OMK_KEY_INFO,0);CHECK(lib.tab==LT_STOCK && style.lib_item==LR_STOCK);   /* round 28: Stock has no card, INFO nothing */
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(lib.tab==LT_COLOUR);
    CHECK(!sp_active && selected==prof0 && current_profile==prof0);selects=sel0;stock_live_on=0;
    CHECK(writes==w && !queued);                                        /* browsing writes nothing */
    /* New look: OK opens neutral settings, nothing applied */
    for(int i=0;i<LIB_ROWS && style.lib_item!=LR_NEW;i++)press_raw(OMK_KEY_LEFT,0);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_WORKSPACE && wsd.src==-1 && writes==w && style.lib_item>=0);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_LIBRARY);
    /* Down edits: a saved copy in place */
    browse(nlooks-1);press_raw(OMK_KEY_DOWN,0);to_panel();CHECK(style.page==ST_WORKSPACE && wsd.src==nlooks-1);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* Up: a look's More - Edit first; a card look has nothing to delete or restore */
    browse(0);press_raw(OMK_KEY_UP,0);CHECK(style.sheet==SH_MORE && style.sheet_rows[0]==SR_EDIT);
    for(int i=0;i<style.sheet_n;i++)CHECK(style.sheet_rows[i]!=SR_DELETE && style.sheet_rows[i]!=SR_RESTORE);
    snapshot("library-more");
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!style.sheet && visit);
    browse(nlooks-1);press_raw(OMK_KEY_UP,0);CHECK(style.sheet_rows[style.sheet_n-1]==SR_DELETE);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    /* The camera's Picture Mode screen: OK gives the camera's own screen, nothing written or chosen */
    int s0=selects;
    to_tab(LT_STOCK);
    press_raw(OMK_KEY_DIAL_FRONT,100);CHECK(style.lib_item==LR_STOCK);
    press(OMK_KEY_OK,0);CHECK(!visit && writes==w && selects==s0);press(OMK_KEY_OK_UP,0);
}
/* Core API 36: Stock's modes. Down and Up do nothing; OK chooses the mode (no write) and goes to shooting; one the
 * camera refuses now is drawn dimmed and OK only says why */
static u32 leave_of(u32 key);
static int entry(void);
static void stock_to(int item){            /* along Stock's list to item */
    int at=lib_find(&lib,lib_item_now()),want=lib_find(&lib,item);
    CHECK(want>=0);
    if(at>=0)press_raw(OMK_KEY_DIAL_FRONT,want-at);
    CHECK(lib_item_now()==item);
}
static void camera_flow(void){
    int w=writes,m=mono_writes,s0=selects;
    u32 was=current_profile;
    stock_refused=28;                       /* asked once a visit (R4-12): refused from the start */
    CHECK(press(OMK_KEY_INFO,0) && visit);
    to_tab(LT_STOCK);
    CHECK(lib.tab==LT_STOCK && (LR_IS_MODE(style.lib_item) || style.lib_item==LR_STOCK));   /* where it was left */
    stock_to(LR_MODE(8));                                           /* Underwater */
    CHECK(!stock_on[8]);snapshot("library-camera-off");
    press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_UP,0);CHECK(visit && style.page==ST_LIBRARY && !style.sheet);
    stock_to(LR_MODE(8));
    CHECK(leave_of(OMK_KEY_OK)==0 && visit && selects==s0 && style.message);press(OMK_KEY_OK_UP,0);
    stock_refused=0xff;
    stock_to(LR_MODE(10));CHECK(stock_on[10]);                      /* Pop Art I */
    snapshot("library-camera-art");
    select_rc=-4;CHECK(leave_of(OMK_KEY_OK)==0 && visit && selects==s0 && style.message);press(OMK_KEY_OK_UP,0);
    select_rc=0;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && !visit && selects==s0+1 && selected==OMK_PROF_STOCK(29));
    CHECK(writes==w && mono_writes==m && current_profile==OMK_PROF_NONE);
    press(OMK_KEY_OK_UP,0);
    /* owner, round 9: an ART filter chosen, Studio again from the control panel, then a move: a restart */
    CHECK(entry() && visit);press(OMK_KEY_OK_UP,0);
    {
        static const u32 keys[]={OMK_KEY_DOWN,OMK_KEY_UP,OMK_KEY_DIAL_FRONT,OMK_KEY_DIAL_REAR,OMK_KEY_RIGHT,OMK_KEY_LEFT};
        for(u32 k=0;k<sizeof(keys)/sizeof(keys[0]);k++){
            press_raw(keys[k],k==3?-1:1);
            if(style.sheet){press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);}
            if(style.page!=ST_LIBRARY){press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);}
            snapshot("art-reentry");
        }
    }
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(!visit);
    /* back in: Stock comes back on the mode chosen last; from a Monochrome Profile too */
    current_profile=OMK_PROF_MONO(1);
    CHECK(press(OMK_KEY_INFO,0) && visit && mono_visit);
    to_tab(LT_STOCK);
    CHECK(lib.tab==LT_STOCK && mono_visit && mono_item==LR_MODE(10));          /* the frame Stock was left on */
    stock_to(LR_MODE(2));                                                       /* Natural */
    {   /* from the mono tab's Stock as well: Down - Natural's own settings; MENU - as they were */
        press_raw(OMK_KEY_DOWN,0);CHECK(se.open && mono_visit && se.mode==1 && se.c[0].cell==120);
        press_raw(OMK_KEY_LEFT,0);CHECK(cell_store[120]==-1);
        press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!se.open && visit && mono_visit && cell_store[120]==0);
    }
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && !visit && !mono_visit && selected==OMK_PROF_STOCK(1));
    CHECK(writes==w && mono_writes==m && selects>=s0+2);   /* round 33: and the previews lent over Pop Art, given back */
    press(OMK_KEY_OK_UP,0);
    current_profile=was;
}
/* Core API 33: the control panel's Picture Mode cell opens Studio over any mode */
static int nexts;
static void next_call(omk_ev *ev){(void)ev;nexts++;}
static int entry(void){
    omk_ev_pm_entry e={OMK_PM_FROM_SCP,OMK_PM_ITEM_STRIP,1};int before=nexts;
    if(!visit && queued){run_queued();}                         /* as press: run between visits */
    on_entry(NULL,&e,NULL);return nexts==before;
}
static u32 leave_of(u32 key){
    omk_ev_pm_key d={0};d.key=key;d.item=OMK_PM_ITEM_STRIP;CHECK(shelf_keys(&d));return d.leave;
}
static void entry_flow(void){
    int w=writes,m=mono_writes;
    CHECK(!visit && scp_on);
    /* A Colour Profile: its library; the opening OK's release and hold never apply */
    current_profile=OMK_PROF_COLOR(1);
    CHECK(entry() && visit && from_scp && !no_dest && !mono_visit && style.page==ST_LIBRARY && tail==OMK_KEY_OK);
    snapshot("entry-colour");
    CHECK(press(OMK_KEY_OK_HOLD,0) && press(OMK_KEY_OK_UP,0) && writes==w && visit);
    press(OMK_KEY_DOWN,0);
    while(!looks[view.cursor].wb_on || style.lib_item<0)press(OMK_KEY_DOWN,0);   /* the fake cells take a look with its WB shift */
    int cursor=view.cursor;studio_apply_job=0;
    CHECK(cp_k==0);                         /* round 24: the highlighted look's cells shown */
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && writes==w+1 && !visit && !from_scp);   /* applied, to shooting */
    CHECK(cp_k<0 && !cp_due);               /* the look's cells are the profile's own now: nothing goes back */
    CHECK(stepped[0]==cursor+1);press(OMK_KEY_OK_UP,0);
    /* Natural (no profile): the library over the working profile, Colour Profile 1 by default (owner, 2026-12-12; never
     * asked). The flow below has Colour Profile 2 as home, as chosen under Profile slots. MENU and Down give the camera's
     * screen, nothing written */
    current_profile=OMK_PROF_NONE;
    CHECK(home_of(-1)==0 && home_of(5)==0 && home_of(2)==2);
    style.home[0]=1;
    CHECK(entry() && visit && no_dest && view.applied==-1 && style.home[0]==1);snapshot("entry-natural");
    press(OMK_KEY_OK_UP,0);
    press(OMK_KEY_DOWN,0);
    CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && !from_scp && !no_dest && writes==w+1);   /* Stock modes */
    CHECK(!press(OMK_KEY_RIGHT,0));                                       /* the strip is the camera's again */
    press(OMK_KEY_MENU_UP,0);
    /* Natural again: a refused picture mode keeps Studio open; then Colour Profile 2 chosen as the picture mode and the
     * recipe written to it, in one OK, no question */
    CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
    while(!looks[view.cursor].wb_on || style.lib_item<0)press(OMK_KEY_DOWN,0);
    cursor=view.cursor;
    select_rc=-4;CHECK(leave_of(OMK_KEY_OK)==0 && visit && !selects && writes==w+1 && style.message);  /* refused */
    CHECK(style.sheet==SH_NONE && style.page==ST_LIBRARY);
    press(OMK_KEY_OK_UP,0);select_rc=0;studio_apply_job=0;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && selects==1 && selected==OMK_PROF_COLOR(2));
    CHECK(writes_at_select==w+1 && writes==w+2 && last_first==940 && stepped[1]==cursor+1 && !visit && !no_dest);
    CHECK(style.home[0]==1);
    press(OMK_KEY_OK_UP,0);
    step(NULL);current_profile=OMK_PROF_NONE;
    /* The second apply from Natural asks nothing: home, picture mode and recipe in one OK */
    CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(style.slot_text[1],shelf_names[cursor]));
    snapshot("entry-natural-home");
    studio_apply_job=0;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && selects==2 && selected==OMK_PROF_COLOR(2) && writes==w+3);
    press(OMK_KEY_OK_UP,0);
    {   /* Round 27 (owner, round 26: a fresh card - plain Natural - showed a look's tables only, not its camera settings,
           until the first OK): core API 47, the first preview lends Natural to the home Colour Profile; MENU gives it
           back with the profile's own settings; a half-press keeps it lent until the next visit, which opens as over
           Natural; OK on the home keeps it */
        int s0=selects,w0=writes;
        natural_on=1;step(NULL);current_profile=OMK_PROF_NONE;
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
        CHECK(cp_lent==1 && selects==s0+1 && selected==OMK_PROF_COLOR(2) && current_profile==OMK_PROF_COLOR(2));
        CHECK(cp_k==1 && preview_k==1 && no_dest && lent_get()==OMK_PROF_NONE && writes==w0);
        press_raw(OMK_KEY_RIGHT,0);CHECK(cp_k==1 && selects==s0+1);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && cp_lent<0 && cp_k<0);   /* Stock modes: all back */
        CHECK(selects==s0+2 && selected==OMK_PROF_NONE && current_profile==OMK_PROF_NONE && writes==w0);
        press(OMK_KEY_MENU_UP,0);
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);CHECK(cp_lent==1 && selects==s0+3);
        shelf_over(visit,0,0);step(NULL);CHECK(!visit && cp_lent==1 && cp_due);   /* a half-press: kept, logged */
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);   /* opens as over Natural, lent still */
        CHECK(cp_lent==1 && selects==s0+3 && cp_k==1);
        studio_apply_job=0;
        CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && cp_lent<0 && cp_k<0 && writes==w0+1);   /* chosen */
        CHECK(selected==OMK_PROF_COLOR(2) && current_profile==OMK_PROF_COLOR(2));
        press(OMK_KEY_OK_UP,0);
        natural_on=0;lib_cells_on=0;step(NULL);current_profile=OMK_PROF_NONE;   /* lib_cells off: never lent */
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);CHECK(cp_lent<0);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit);press(OMK_KEY_MENU_UP,0);lib_cells_on=1;
        current_profile=OMK_PROF_COLOR(2);
        selects=s0;writes=w0;               /* the counts the flow below goes on from */
    }
    {   /* Round 28 (owner: Studio opened over Natural landed on a look; Stock did not change Live View): over a stock
           mode Studio lands on it in Stock; a stock mode highlighted is the camera's at once, MENU puts back the mode
           found, a half-press keeps it; INFO on Stock does nothing */
        int s0=selects,w0=writes;
        stock_live_on=1;natural_on=1;step(NULL);current_profile=OMK_PROF_NONE;
        CHECK(entry() && visit && no_dest && lib.tab==LT_STOCK && style.lib_item==LR_MODE(2));   /* Natural */
        press(OMK_KEY_OK_UP,0);CHECK(selects==s0 && !sp_active && cp_lent<0);
        press_raw(OMK_KEY_LEFT,0);CHECK(style.lib_item==LR_MODE(1) && sp_active && sp_from==OMK_PROF_NONE);
        CHECK(selected==OMK_PROF_STOCK(0) && selects==s0+1);       /* Vivid shown */
        press_raw(OMK_KEY_INFO,0);CHECK(lib.tab==LT_STOCK && sp_active);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && !sp_active && selected==OMK_PROF_NONE && selects==s0+2);
        press(OMK_KEY_MENU_UP,0);
        CHECK(entry() && visit && style.lib_item==LR_MODE(2));press(OMK_KEY_OK_UP,0);
        press_raw(OMK_KEY_LEFT,0);CHECK(sp_active && selects==s0+3);
        {   /* a stock mode's settings open at a half-press: written as they changed, they stay */
            press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_RIGHT,0);CHECK(se.open && cell_store[117]==1);
        }
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);CHECK(!visit && !sp_active && last_stock==1);   /* kept: Vivid */
        CHECK(!se.open && !style.stock_ed && cell_store[117]==1);cell_store[117]=0;
        natural_on=0;
        CHECK(entry() && visit && style.lib_item==LR_MODE(1));press(OMK_KEY_OK_UP,0);   /* lands on Vivid */
        /* round 33: the colour strip's look shown over Vivid in a lent Colour Profile; MENU gives Vivid back */
        press_raw(OMK_KEY_DIAL_REAR,1);CHECK(lib.tab==LT_COLOUR && !sp_active && cp_lent>=0 && selects==s0+4);
        CHECK(cp_lent_from==OMK_PROF_STOCK(0));
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && cp_lent<0 && selected==OMK_PROF_STOCK(0));press(OMK_KEY_MENU_UP,0);
        /* round 31 (core API 48): a mode chosen on the camera's own strip or panel - Studio lands on it too */
        ui_stock=OMK_PROF_STOCK(fake_stock[3]);
        CHECK(entry() && visit && lib.tab==LT_STOCK && style.lib_item==LR_MODE(3));press(OMK_KEY_OK_UP,0);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit);press(OMK_KEY_MENU_UP,0);
        ui_stock=0;
        {   /* round 33 (owner: "it dropped me onto Portra 400 when I'd last been on one of the Stock profiles"):
               Color Creator chosen in Stock - Studio lands on it there, not on a look */
            int cs=cc_stored,ch=cc_home;
            cc_stored=1;cc_home=0;
            CHECK(entry() && visit && lib.tab==LT_STOCK && style.lib_item==LR_MODE(9) && fake_stock[9]==21);
            press(OMK_KEY_OK_UP,0);
            int s1=selects;press_raw(OMK_KEY_RIGHT,0);CHECK(sp_active && sp_from==OMK_PROF_CC && selects==s1+1);
            CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && selected==OMK_PROF_CC);press(OMK_KEY_MENU_UP,0);
            cc_stored=cs;cc_home=ch;
        }
        stock_live_on=0;last_stock=0;current_profile=OMK_PROF_COLOR(2);selects=s0;writes=w0;
    }
    {   /* Round 28 (owner, round 27: Gold highlighted, a half-press shot Gold but Studio still said Kodachrome): the
           screen left over a look the strip shows whole keeps it, as OK; Studio's own end does not */
        int w0=writes,s0=selects,i;
        u8 st=stepped[1];held_t hl=held[1];
        CHECK(entry() && visit && !no_dest && view.slot==1);press(OMK_KEY_OK_UP,0);
        press_raw(OMK_KEY_RIGHT,0);i=style.lib_item;
        CHECK(cp_k==1 && cp_item==i && i!=view.applied);
        shelf_over(visit,0,0);CHECK(!visit && cp_k==1 && stepped[1]==st);   /* Studio's own end: not kept (round 33d:
                                                                               sleep and power-off keep it, as a half-press) */
        CHECK(entry() && visit);press(OMK_KEY_OK_UP,0);
        while(style.lib_item!=i)press_raw(OMK_KEY_RIGHT,0);
        CHECK(cp_k==1 && cp_item==i);
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);
        CHECK(!visit && cp_k<0 && stepped[1]==i+1 && studio_apply_job==(1u<<8|(u32)(i+1)) && writes==w0);
        /* round 33d: not while the camera is busy or going down (card_busy, core 0068) - at the next free pass */
        /* round 65 (owner: the control panel's name 3-7 s after a half-press leave): the slot and the camera's name for
           it at once; the tables and the files still wait */
        {
            int o0=opens,p0=publications;
            busy=1;step(NULL);CHECK(studio_apply_job && held[1].index==i+1 && same_name(held[1].name,looks[i].name));
            CHECK(!strncmp(mode_name[OMK_PROF_COLOR(2)],looks[i].name,LOOK_NAME));   /* the control panel's name now */
            CHECK(opens==o0 && publications==p0);   /* no file, no tables */
            busy=-1;step(NULL);CHECK(studio_apply_job && held[1].index==i+1 && publications==p0);busy=0;
            step(NULL);CHECK(!studio_apply_job && held[1].index==i+1);
        }
        CHECK(entry() && visit && view.applied==i && style.lib_item==i);press(OMK_KEY_OK_UP,0);
        press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_UP,0);CHECK(style.sheet && cp_k<0 && cp_item<0);   /* a sheet: none */
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);CHECK(stepped[1]==i+1);
        step(NULL);
        stepped[1]=st;held[1]=hl;selects=s0;writes=w0;
    }
    {   /* Round 28 (owner: the mono strip showed Sepia as black and white until OK; a half-press did not keep it): a
           mono look's cells in the Monochrome Profile in use while shown, its own back on MENU; a half-press keeps it */
        u32 was=current_profile;u8 ap=mono_applied[0];u16 c[MONO_CELLS];s16 own[MONO_CELLS],v[MONO_CELLS];
        int mpo=mono_preview_on;mono_preview_on=1;   /* (on by default; the older flows run with it off) */
        current_profile=OMK_PROF_MONO(1);
        CHECK(press(OMK_KEY_INFO,0) && visit && mono_visit && !no_dest);
        mono_cells(&mono_presets[0],0,c,v);
        for(int j=0;j<MONO_CELLS;j++)own[j]=cell_store[c[j]];
        int i=-1;
        for(int n=0;n<8 && i<0;n++){
            press_raw(OMK_KEY_RIGHT,0);
            if(mono_item>=0 && mono_item!=(int)ap-1 && memcmp(mono_at(&mono_lib,mono_item)->v,own,sizeof(own)))i=mono_item;
        }
        CHECK(i>=0 && cp_k==0 && cp_mono && mp_item==i);
        mono_cells(mono_at(&mono_lib,i),0,c,v);
        for(int j=0;j<MONO_CELLS;j++)CHECK(cell_store[c[j]]==v[j]);     /* the look's own cells shown */
        press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!visit && cp_k<0);
        for(int j=0;j<MONO_CELLS;j++)CHECK(cell_store[c[j]]==own[j]);   /* MENU: the profile's own */
        CHECK(press(OMK_KEY_INFO,0) && visit && mono_visit);
        while(mono_item!=i)press_raw(OMK_KEY_RIGHT,0);
        CHECK(cp_mono && mp_item==i);
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);
        CHECK(!visit && cp_k<0 && mono_applied[0]==i+1);                 /* kept, as OK */
        for(int j=0;j<MONO_CELLS;j++)CHECK(cell_store[c[j]]==v[j]);
        mono_cells(&mono_presets[0],0,c,v);
        for(int j=0;j<MONO_CELLS;j++)cell_store[c[j]]=own[j];
        mono_applied[0]=ap;current_profile=was;step(NULL);mono_preview_on=mpo;
    }
    {   /* Round 31 (owner: the mono strip previewed nothing over plain Natural): Natural lent to the home Monochrome
           Profile for the preview, given back on MENU; a half-press keeps the look, the profile chosen */
        u32 was=current_profile;int s0=selects,mpo=mono_preview_on,h1=style.home[1];
        u8 ap[PROFILES];for(int j=0;j<PROFILES;j++)ap[j]=mono_applied[j];
        mono_preview_on=1;natural_on=1;current_profile=OMK_PROF_NONE;step(NULL);
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
        press_raw(OMK_KEY_DIAL_REAR,1);CHECK(lib.tab==LT_MONO && mono_visit);
        if(mono_item<0)press_raw(OMK_KEY_RIGHT,0);
        int k=cp_lent;
        CHECK(k>=0 && k<PROFILES && cp_lent_mono && selected==OMK_PROF_MONO((u32)k+1) && cp_mono && cp_k==k);
        {u16 c[MONO_CELLS];s16 v[MONO_CELLS];mono_cells(mono_at(&mono_lib,mono_item),(u32)k,c,v);
         for(int j=0;j<MONO_CELLS;j++)CHECK(cell_store[c[j]]==v[j]);}     /* the look shown over Natural */
        CHECK(lent_get()==OMK_PROF_NONE);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && cp_lent<0 && cp_k<0 && selected==OMK_PROF_NONE);   /* given back */
        press(OMK_KEY_MENU_UP,0);
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
        press_raw(OMK_KEY_DIAL_REAR,1);if(mono_item<0)press_raw(OMK_KEY_RIGHT,0);
        int i=mono_item;
        CHECK(cp_lent==k && cp_lent_mono && mp_item==i);
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);
        CHECK(!visit && cp_lent<0 && mono_applied[k]==i+1 && style.home[1]==k && current_profile==OMK_PROF_MONO((u32)k+1));
        for(int j=0;j<PROFILES;j++)mono_applied[j]=ap[j];
        style.home[1]=h1;natural_on=0;mono_preview_on=mpo;current_profile=was;step(NULL);selects=s0;
    }
    {   /* Round 33 (owner: on i-Enhance, scrolled the mono strip to Sepia - Live View did not follow; a half-press went
           back to i-Enhance): lent from the stock mode found, i-Enhance back on MENU; a half-press keeps the look */
        u32 was=current_profile;int s0=selects,mpo=mono_preview_on,h1=style.home[1],sl=stock_live_on;
        u8 ap[PROFILES];for(int j=0;j<PROFILES;j++)ap[j]=mono_applied[j];
        mono_preview_on=1;stock_live_on=1;natural_on=0;current_profile=OMK_PROF_NONE;ui_stock=OMK_PROF_STOCK(7);
        step(NULL);
        CHECK(entry() && visit && no_dest && lib.tab==LT_STOCK && style.lib_item==LR_MODE(0));press(OMK_KEY_OK_UP,0);
        for(int n=0;n<4 && lib.tab!=LT_MONO;n++)press_raw(OMK_KEY_DIAL_REAR,1);
        CHECK(lib.tab==LT_MONO && mono_visit);
        if(mono_item<0)press_raw(OMK_KEY_RIGHT,0);
        int k=cp_lent;
        CHECK(k>=0 && cp_lent_mono && cp_lent_from==OMK_PROF_STOCK(7) && selected==OMK_PROF_MONO((u32)k+1) && cp_k==k);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && cp_lent<0 && selected==OMK_PROF_STOCK(7));   /* i-Enhance back */
        press(OMK_KEY_MENU_UP,0);
        current_profile=OMK_PROF_NONE;     /* (the fake keeps no stock mode: i-Enhance as the camera stores it) */
        CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
        for(int n=0;n<4 && lib.tab!=LT_MONO;n++)press_raw(OMK_KEY_DIAL_REAR,1);
        if(mono_item<0)press_raw(OMK_KEY_RIGHT,0);
        int i=mono_item;
        CHECK(cp_lent==k && cp_lent_mono && mp_item==i);
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);
        CHECK(!visit && cp_lent<0 && mono_applied[k]==i+1 && current_profile==OMK_PROF_MONO((u32)k+1));   /* kept */
        for(int j=0;j<PROFILES;j++)mono_applied[j]=ap[j];
        ui_stock=0;stock_live_on=sl;
        style.home[1]=h1;mono_preview_on=mpo;current_profile=was;step(NULL);selects=s0;
    }
    {   /* Round 33c (owner: on Portra 400 in Colour Profile 1, Hard Mono in the mono strip, a half-press went back to
           Portra 400): the mono strip borrows the home Monochrome Profile over a Colour Profile too */
        u32 was=current_profile;int s0=selects,mpo=mono_preview_on,h1=style.home[1];
        u8 ap[PROFILES];for(int j=0;j<PROFILES;j++)ap[j]=mono_applied[j];
        mono_preview_on=1;natural_on=0;current_profile=OMK_PROF_COLOR(1);step(NULL);
        CHECK(entry() && visit && !no_dest && !mono_visit);press(OMK_KEY_OK_UP,0);
        for(int n=0;n<4 && lib.tab!=LT_MONO;n++)press_raw(OMK_KEY_DIAL_REAR,1);
        CHECK(lib.tab==LT_MONO && mono_visit && no_dest);
        if(mono_item<0)press_raw(OMK_KEY_RIGHT,0);
        int k=cp_lent;
        CHECK(k>=0 && cp_lent_mono && cp_lent_from==OMK_PROF_COLOR(1) && selected==OMK_PROF_MONO((u32)k+1) && cp_k==k);
        CHECK(leave_of(OMK_KEY_MENU)==0 && !visit && cp_lent<0 && selected==OMK_PROF_COLOR(1));   /* Portra back */
        press(OMK_KEY_MENU_UP,0);
        CHECK(entry() && visit);press(OMK_KEY_OK_UP,0);
        for(int n=0;n<4 && lib.tab!=LT_MONO;n++)press_raw(OMK_KEY_DIAL_REAR,1);
        if(mono_item<0)press_raw(OMK_KEY_RIGHT,0);
        int i=mono_item;
        CHECK(cp_lent==k && mp_item==i);
        shelf_over(visit,OMK_VISIT_END_LEAVE,0);
        CHECK(!visit && cp_lent<0 && mono_applied[k]==i+1 && current_profile==OMK_PROF_MONO((u32)k+1));   /* kept */
        for(int j=0;j<PROFILES;j++)mono_applied[j]=ap[j];
        style.home[1]=h1;mono_preview_on=mpo;current_profile=was;step(NULL);selects=s0;
    }
    step(NULL);current_profile=OMK_PROF_NONE;
    /* A changed draft from Natural, Colour Profile 3 the working profile (chosen under Profile slots): the draft applied
     * to it and saved as new, in one OK */
    style.home[0]=2;
    CHECK(entry() && visit && no_dest);press(OMK_KEY_OK_UP,0);
    browse(0);press(OMK_KEY_RIGHT,0);to_panel();ws_to(WT_COLOUR,1);press(OMK_KEY_DIAL_FRONT,-1);go_left();
    struct recipe v;ws_value(&wsd,&v);
    int copies=(int)library.count;
    studio_apply_job=0;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && selects==3 && selected==OMK_PROF_COLOR(3));
    CHECK(writes==w+4 && last_first==952 && !visit && !no_dest && queued && last_sat==v.look.sat[0]);
    CHECK(style.home[0]==2 && !style.home_draft);
    flush_job();step(NULL);CHECK(held[2].index==0 && own[2].on);
    press(OMK_KEY_OK_UP,0);                 /* collected after the core task's apply: Colour Profile 3 holds the copy */
    CHECK((int)library.count==copies+1 && !wsd.dirty && stepped[2]==nlooks && held[2].index==nlooks);
    /* Profile slots under More: what each profile holds, home and the one in use; OK moves home, nothing is written */
    current_profile=OMK_PROF_COLOR(3);
    CHECK(entry() && visit && !no_dest);press(OMK_KEY_OK_UP,0);
    to_settings();sheet_to(SR_SLOTS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_SLOTS && style.slot_row==2 && style.slot_in_use==2);
    CHECK(!strcmp(style.slot_text[2],shelf_names[nlooks-1]) && !strcmp(style.slot_text[4],"Neutral"));   /* deleted, its settings kept */
    snapshot("slots");
    press(OMK_KEY_DIAL_FRONT,-3);CHECK(style.slot_row==5);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.home[0]==2 && style.home[1]==2 && !strcmp(style.message,"Monochrome Profile 3 is home"));
    snapshot("slots-mono-home");
    press(OMK_KEY_DOWN,0);CHECK(style.slot_row==0);
    press(OMK_KEY_DIAL_REAR,2);CHECK(style.slot_row==2);
    press(OMK_KEY_UP,0);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.home[0]==1 && style.home[1]==2 && !strcmp(style.message,"Colour Profile 2 is home") && style.page==ST_SLOTS);
    go_left();CHECK(style.page==ST_LIBRARY);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(!visit && writes==w+4 && selects==3);
    if(queued)flush_job();                  /* the homes are on the card: archive v2's header */
    {struct studio_archive a;CHECK(studio_read(api,NULL,library.bank,&a) && a.home==1);}
    /* A Monochrome Profile: its own library; Apply goes to shooting */
    current_profile=OMK_PROF_MONO(2);
    CHECK(entry() && visit && mono_visit && from_scp);press(OMK_KEY_OK_UP,0);
    int back=mono_item,back_tab=lib.tab;
    to_tab(LT_MONO);
    for(int i=0;i<LIB_ROWS && mono_item!=LR_SETTINGS;i++)press(OMK_KEY_UP,0);   /* Settings > Profile slots */
    CHECK(mono_item==LR_SETTINGS);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);CHECK(style.sheet==SH_SETTINGS);
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_SLOTS && style.slot_row==5 && style.slot_in_use==4);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(style.page==ST_LIBRARY && mono_visit && mono.page==MP_LIBRARY);
    to_tab(back_tab);
    for(int i=0;i<LIB_ROWS && mono_item!=back;i++)press(OMK_KEY_DOWN,0);
    CHECK(mono_item==back);
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && mono_writes==m+1 && !visit && !mono_visit);
    press(OMK_KEY_OK_UP,0);
    if(queued)flush_job();
    {struct mono_archive a;CHECK(mono_read(api,NULL,&a) && a.home==2);}
    /* Pick a mono recipe from CP2 (R5-16, owner): it goes to Monochrome Profile 2, whatever the mono home; that is the
       home from then. Cancel and a refused selection both leave the camera alone. */
    current_profile=OMK_PROF_COLOR(2);
    CHECK(entry());press(OMK_KEY_OK_UP,0);
    to_tab(LT_MONO);   /* Ingredients > Mono */
    CHECK(mono_visit && no_dest && selects==3 && mono_writes==m+1);
    CHECK(mono_target()==1 && !strcmp(lib_dest_text(1),"Monochrome Profile 2"));   /* said before OK */
    snapshot("mono-from-colour");
    select_rc=-4;CHECK(leave_of(OMK_KEY_OK)==0 && visit && mono_writes==m+1 && !style.sheet);
    press(OMK_KEY_OK_UP,0);select_rc=0;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && !visit && mono_writes==m+2);
    CHECK(selected==OMK_PROF_MONO(2) && style.home[1]==1 && selects==4);
    press(OMK_KEY_OK_UP,0);
    current_profile=OMK_PROF_COLOR(2);CHECK(entry());press(OMK_KEY_OK_UP,0);
    to_tab(LT_MONO);   /* Ingredients > Mono */
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && !visit && mono_writes==m+3);
    CHECK(selected==OMK_PROF_MONO(2) && selects==5);
    press(OMK_KEY_OK_UP,0);
    /* Not taken: preference off, a visit already open, the first frame refused */
    current_profile=OMK_PROF_COLOR(1);
    scp_on=0;CHECK(!entry() && !visit);scp_on=1;
    draw_fail=1;CHECK(!entry() && !visit && !view.open);draw_fail=0;
    CHECK(press(OMK_KEY_INFO,0) && visit);CHECK(!entry());
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
}
/* home = cc (owner, 2026-12-06): colour recipes go to the stock Color Creator whatever mode is up; the Colour Profiles
 * stay the camera's own (no cell written, no tables on them, no stills Sharpness); mono keeps its Monochrome Profile home */
static int gamma_unknown(omk_mod *m,u32 kind,u16 *g,u32 *id){(void)m;(void)kind;(void)g;(void)id;return -1;}
static omk_prof_fx last_fx;static u32 last_fx_prof;static int fx_calls;
static int fake_tiles;
static u32 tiles_fake(omk_mod *m,char (*files)[13],u32 max){
    static const char *const t[]={"CINE500.GRN","tab400.grn","CLASS400.GRN"};(void)m;
    if(!fake_tiles)return 0;
    for(u32 i=0;i<3 && i<max && files;i++){u32 j=0;for(;t[i][j];j++)files[i][j]=t[i][j];files[i][j]=0;}
    return 3;
}
static int effects_fake(omk_mod *m,u32 prof,const omk_prof_fx *fx){(void)m;last_fx=*fx;last_fx_prof=prof;fx_calls++;return 0;}
static int tone_known;                  /* the fake camera tone: a gentle S (or unknown, -2) */
static int camera_tone_fake(omk_mod *m,u32 kind,u16 *t,u32 *id){
    (void)m;(void)kind;if(!tone_known)return -2;
    for(int i=0;i<256;i++)t[i]=(u16)(i*4+(i<128?-(i*(128-i))/64:((i-128)*(255-i))/64));
    *id=7;return 0;
}
/* R5-25: the camera's picture modes as a base (core API 45), faked: Natural and Vivid share a tone, Vivid's gains
 * 282 over Natural's 253, Portrait's tone 8 over Natural's; the camera's own gains 300; mode_known 0 - no job yet */
static int mode_known;
static int mode_base_fake(omk_mod *m,u32 kind,u32 mode,u16 *t,u16 *g,u32 *code){
    (void)m;(void)kind;if(code)*code=2001;if(!mode_known)return -2;
    for(int i=0;i<256;i++)t[i]=(u16)(i*4+(mode==OMK_BASE_PORTRAIT?8:mode==OMK_BASE_MUTED?-(i*(255-i))/256:0));
    g[0]=g[1]=mode==OMK_BASE_VIVID?282:253;g[2]=g[3]=300;return 0;
}
static u32 block_parts(void){return last_block_on?(u32)(last_block[OMK_ISPB_PRESENT]|last_block[OMK_ISPB_PRESENT+1]<<8):0;}
static int block16(int at){return (s16)(last_block[at]|last_block[at+1]<<8);}
static void base_flow(void){
    u32 old=shown;
    prof_t *p=&prof[CC_SLOT];
    u16 cam[256];u32 id;
    tone_known=1;camera_tone_fake(0,0,cam,&id);
    p->base[0]=RXB_VIVID;p->base[1]=0;p->base[2]=0;mode_known=0;dirty=1;publish(OMK_PROF_CC);
    CHECK(!(block_parts()&(OMK_ISPB_P_GAINS|OMK_ISPB_P_TONE)));          /* no job seen: nothing of the base */
    mode_known=1;dirty=1;publish(OMK_PROF_CC);
    CHECK((block_parts()&OMK_ISPB_P_GAINS) && block16(OMK_ISPB_CB)==334 && block16(OMK_ISPB_CR)==334);  /* 300 x 282 / 253 */
    CHECK((block_parts()&OMK_ISPB_P_TONE) && block16(OMK_ISPB_TONE+2*100)==cam[100]);   /* Vivid: Natural's tone */
    int n=publications;publish(OMK_PROF_CC);CHECK(publications==n);  /* nothing changed: not sent again */
    p->base[0]=RXB_PORTRAIT;dirty=1;publish(OMK_PROF_CC);
    CHECK(block16(OMK_ISPB_TONE+2*100)==cam[100]+8 && block16(OMK_ISPB_CB)==300);
    p->base[0]=RXB_NATURAL;p->base[1]=RXB_VIVID;p->base[2]=5;dirty=1;publish(OMK_PROF_CC);   /* half Vivid */
    CHECK(block16(OMK_ISPB_CB)==317 && block16(OMK_ISPB_TONE+2*100)==cam[100]);
    p->base[0]=RXB_MUTED;p->base[2]=0;dirty=1;publish(OMK_PROF_CC);
    CHECK(block16(OMK_ISPB_TONE+2*100)<cam[100] && block16(OMK_ISPB_TONE)==cam[0]);   /* softer midtones */
    p->mono_on=1;CHECK(!base_on(p));p->mono_on=0;
    p->base[0]=p->base[1]=p->base[2]=0;CHECK(!base_on(p));
    dirty=1;publish(old);tone_known=0;mode_known=0;
}
/* The freeform tone curve: published as the ISPB tone part over the camera's tone, only once that is known */
static void curve_flow(void){
    u32 old=shown;
    prof_t *p=&prof[CC_SLOT];
    struct rx_curve c={3,{0,0,128,160,255,255}};
    p->curve=c;dirty=1;tone_known=0;
    publish(OMK_PROF_CC);
    CHECK(!last_block_on || !((last_block[OMK_ISPB_PRESENT]|last_block[OMK_ISPB_PRESENT+1]<<8)&OMK_ISPB_P_TONE));
    tone_known=1;dirty=1;publish(OMK_PROF_CC);
    CHECK(last_block_on && ((last_block[OMK_ISPB_PRESENT]|last_block[OMK_ISPB_PRESENT+1]<<8)&OMK_ISPB_P_TONE));
    {u16 cam[256],want[256];u32 id;camera_tone_fake(0,0,cam,&id);rc_nodes(&c,cam,want);
     for(int i=0;i<256;i++)CHECK((last_block[OMK_ISPB_TONE+2*i]|last_block[OMK_ISPB_TONE+2*i+1]<<8)==want[i]);
     CHECK(want[128]>cam[128]);}      /* the midtones lifted over the camera's own */
    int n=publications;publish(OMK_PROF_CC);CHECK(publications==n);   /* nothing changed: not sent again */
    p->curve.n=0;dirty=1;publish(old);tone_known=0;
    /* Halation and glow: the slot's recipe gives the strengths of its picture mode's stills (core API 38) */
    {signed char x[RX_COUNT]={0};x[RX_HALATION]=4;x[RX_GLOW]=9;x[RX_HALATION+2]=-2;x[RX_GLOW+1]=5;
     x[RX_GRAIN]=2;x[RX_GRAIN_COLOUR]=3;
     int n0=fx_calls;effects_of(CC_SLOT,x);
     CHECK(fx_calls==n0+1 && last_fx.optics[OMK_OPTICS_HALATION]==4 && last_fx.optics[OMK_OPTICS_BLOOM]==5 &&
           last_fx.tile==-1 && last_fx.grain==2 && !last_fx.chroma &&   /* film grain only (round 22) */
           last_fx.shape[0]==2 && last_fx.shape[1]==0 && last_fx.shape[2]==0 && last_fx.shape[3]==-2 &&
           last_fx_prof==(cc_home?OMK_PROF_CC:OMK_PROF_COLOR(CC_SLOT+1)));
     effects_of(CC_SLOT,0);CHECK(!last_fx.optics[0] && !last_fx.optics[1]);}
    /* Grain types (round 21): the card's tiles by name, any order and case; a type whose tile is missing - the first */
    {fake_tiles=1;grain_types();fake_tiles=0;
     CHECK(grain_ready && grain_tile[0]==2 && grain_tile[10]==0 && grain_tile[3]==-1);   /* CLASS400, CINE500; no FINE100 */
     signed char x[RX_COUNT]={0};x[RX_GRAIN]=1;x[RX_GRAIN_TYPE]=10;effects_of(CC_SLOT,x);
     CHECK(last_fx.grain==1 && last_fx.tile==0 && last_fx.chroma==0);
     x[RX_GRAIN_TYPE]=0;effects_of(CC_SLOT,x);CHECK(last_fx.tile==2);
     x[RX_GRAIN_TYPE]=3;effects_of(CC_SLOT,x);CHECK(last_fx.tile==-1);
     effects_of(CC_SLOT,0);}
    /* The graduated ND (core API 42): stops and side, the line from the top, edge and tilt (5 degree steps) */
    {signed char x[RX_COUNT]={0};x[RX_GND]=-2;x[RX_GND_LINE]=4;x[RX_GND_EDGE]=2;x[RX_GND_TILT]=-3;
     effects_of(CC_SLOT,x);
     CHECK(last_fx.gnd==(0x80|2) && last_fx.gnd_line==70 && (last_fx.gnd_shape&3)==2 &&
           (signed char)last_fx.gnd_shape>>2==-6);
     x[RX_GND]=0;effects_of(CC_SLOT,x);CHECK(!last_fx.gnd);
     effects_of(CC_SLOT,0);}
}
static void cc_flow(void){
    CHECK(home_cc("cc") && !home_cc("") && !home_cc("CC") && !home_cc("cp"));   /* cp unless exactly cc (2026-12-12) */
    if(queued)flush_job();
    studio_apply_job=0;
    cc_home=1;style.cc=1;
    int w=writes,s0=selects,m=mono_writes,sh=sharps,wb=wb_writes,home=style.home[0];
    /* Natural: the control panel opens the colour library for Color Creator; OK chooses it and applies, never asks */
    current_profile=OMK_PROF_NONE;cc_stored=0;stepped[CC_SLOT]=0;   /* Color Creator holds no recipe yet */
    CHECK(entry() && visit && no_dest && view.slot==CC_SLOT && view.applied==-1 && !mono_visit);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(library_status(&style),"No profile"));
    snapshot("cc-entry-natural");
    {   /* See-through over Natural (owner, 2026-12-07: OK on Base did nothing): the picture, and the draft's tables on
           the mode in use; Left ends it and the tables follow the mode again */
        int pv=publications;
        press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.page==ST_WORKSPACE && no_dest);
        press(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.see_through && preview_k==CC_SLOT && target(mode_now())==OMK_PROF_CC);
        step(NULL);CHECK(publications>pv);
        go_left();CHECK(!style.ws_focus && style.see_through && preview_k==CC_SLOT);   /* round 20: the rail */
        go_left();CHECK(style.page==ST_LIBRARY && !style.see_through);  /* MENU: the library, its look shown */
    }
    while(!looks[view.cursor].wb_on || style.lib_item<0 || view.cursor>=imported)
        press(OMK_KEY_DOWN,0);              /* a card look with a WB shift */
    int cursor=view.cursor;
    select_rc=-4;                           /* refused: Studio stays, nothing written, no question */
    CHECK(leave_of(OMK_KEY_OK)==0 && visit && selects==s0 && wb_writes==wb && style.sheet==SH_NONE && style.message);
    press(OMK_KEY_OK_UP,0);select_rc=0;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && selects==s0+1 && selected==OMK_PROF_CC && cc_stored);
    CHECK(writes==w && wb_writes==wb+1 && last_ab==looks[cursor].wb_ab && stepped[CC_SLOT]==cursor+1 && !visit && !no_dest);
    CHECK(style.home[0]==home && style.sheet==SH_NONE && !style.home_draft);
    press(OMK_KEY_OK_UP,0);
    step(NULL);CHECK(!studio_apply_job && sharps==sh && shown==target(OMK_PROF_CC));
    /* (1b) Color Creator's own camera settings (core API 41, cc_values): not on the 0.3.0 line (DECISIONS.md D8) */
    step(NULL);CHECK(!strcmp(mode_name[OMK_PROF_CC],looks[cursor].name) && !mode_name[OMK_PROF_COLOR(CC_SLOT+1)][0]);   /* R2-2: the control panel names the recipe */
    {   /* R2-3: opened from Natural again, Studio is on the recipe Color Creator holds, marked in use */
        cc_stored=0;
        CHECK(entry() && visit && no_dest && view.applied==cursor && view.cursor==cursor && style.lib_item==cursor);
        press(OMK_KEY_OK_UP,0);CHECK(style.held_item==cursor && style.applied_item<0);snapshot("home-in-use");
        press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.page==ST_WORKSPACE);step(NULL);snapshot("ws-copy-of");
        go_left();CHECK(style.page==ST_LIBRARY);press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
        cc_stored=1;
    }
    /* Color Creator up: its library with the recipe it holds; a changed draft is previewed on it, then applied with no
     * mode change and no Colour Profile cell */
    CHECK(entry() && visit && !no_dest && view.slot==CC_SLOT && view.applied==cursor);press(OMK_KEY_OK_UP,0);
    CHECK(!strcmp(library_status(&style),shelf_names[cursor]) && style.applied_item==cursor);
    snapshot("cc-library");
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.page==ST_WORKSPACE);
    ws_to(WT_COLOUR,0);
    struct recipe v;ws_value(&wsd,&v);
    int hue=v.v[EV_HUE]>=0?-3:3;
    press(OMK_KEY_DIAL_FRONT,hue-v.v[EV_HUE]);ws_value(&wsd,&v);CHECK(v.v[EV_HUE]==hue);
    go_left();press(OMK_KEY_RIGHT,0);
    CHECK(style.see_through && preview_k==CC_SLOT && preview.hue[0]==hue);
    CHECK(style.cc_live);                   /* round 12: the draft live on Color Creator (no cc_values on the 0.3.0 line) */
    dirty=1;step(NULL);CHECK(shown==OMK_PROF_CC && !dirty);          /* the preview's tables on Color Creator */
    snapshot("cc-see-through");
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);go_left();
    CHECK((style.page==ST_LIBRARY && !style.see_through && style.lib_preview) ||   /* round 20: the strip's look */
          (style.page==ST_WORKSPACE && style.message));                       /* or, the library full, kept here */
    step(NULL);                             /* round 13: left, the draft is in force (the core task) and saved */
    if(queued)flush_job();
    int s1=selects;wb=wb_writes;
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && selects==s1 && writes==w && !visit);
    CHECK(wb_writes==wb+(v.look.wb_on?1:0));
    if(queued)flush_job();
    step(NULL);
    CHECK(own[CC_SLOT].on && own[CC_SLOT].v[EV_HUE]==hue && prof[CC_SLOT].hue[0]==hue && sharps==sh);
    CHECK(target(OMK_PROF_CC)==OMK_PROF_CC && shown==OMK_PROF_CC);
    press(OMK_KEY_OK_UP,0);
    /* The Colour Profiles render as the camera's own, Colour Profile 2 too (its slot holds Color Creator's recipe) */
    CHECK(target(OMK_PROF_COLOR(1))==OMK_PROF_NONE && target(OMK_PROF_COLOR(2))==OMK_PROF_NONE);
    current_profile=OMK_PROF_COLOR(2);cc_stored=0;
    step(NULL);CHECK(shown==OMK_PROF_NONE);
    /* INFO on a Colour Profile's strip: the library, for Color Creator */
    CHECK(press(OMK_KEY_INFO,0) && visit && no_dest && view.slot==CC_SLOT && view.applied==-1);
    CHECK(!strcmp(library_status(&style),"Colour Profile 2") && style.applied_item==-1);
    if(style.page==ST_WORKSPACE){           /* the full library refused the save: the applied draft waits; Discard */
        CHECK(library.count==STUDIO_COPIES && !strcmp(style.message,"Not saved"));
        reset_sheet();sheet_to(SR_DISCARD);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
        press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
        CHECK(style.page==ST_LIBRARY && visit);
    }
    /* Profile slots: Colour Profiles 1-3 the camera's own, Color Creator the colour home; OK on a colour row: no home */
    to_settings();sheet_to(SR_SLOTS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_SLOTS && style.cc && style.slot_in_use==1);
    for(int k=0;k<3;k++)CHECK(!strcmp(style.slot_text[k],"Camera's own"));
    CHECK(style.cc_text && strcmp(style.cc_text,"Camera's own"));
    snapshot("cc-slots");
    press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.home[0]==home && !strcmp(style.message,"Colour recipes go to Color Creator") && style.page==ST_SLOTS);
    go_left();CHECK(style.page==ST_LIBRARY);
    /* A look without a WB shift from Colour Profile 2: Color Creator chosen, nothing written at all */
    int plain=-1;
    for(int i=0;i<imported && plain<0;i++)if(!looks[i].wb_on)plain=i;
    CHECK(plain>=0);
    browse(plain);
    s1=selects;wb=wb_writes;
    press(OMK_KEY_OK,0);
    CHECK(!visit && selects==s1+1 && selected==OMK_PROF_CC && cc_stored && wb_writes==wb && writes==w);
    CHECK(stepped[CC_SLOT]==plain+1);
    press(OMK_KEY_OK_UP,0);
    step(NULL);CHECK(!own[CC_SLOT].on && shown==target(OMK_PROF_CC) && sharps==sh);
    /* Mono keeps its home: from Color Creator a mono recipe goes to the home Monochrome Profile */
    CHECK(entry() && visit && !no_dest && view.applied==plain);press(OMK_KEY_OK_UP,0);
    to_tab(LT_MONO);   /* Ingredients > Mono */
    CHECK(mono_visit && no_dest);
    CHECK(leave_of(OMK_KEY_OK)==OMK_PM_LEAVE_SHOOTING && mono_writes==m+1 && selected==OMK_PROF_MONO((u32)style.home[1]+1));
    CHECK(!cc_stored);
    press(OMK_KEY_OK_UP,0);
    /* From the Monochrome Profile back to the colour rows: they apply to Color Creator */
    CHECK(entry() && visit && mono_visit);press(OMK_KEY_OK_UP,0);
    to_tab(LT_COLOUR);   /* Ingredients > Looks */
    CHECK(!mono_visit && no_dest && view.slot==CC_SLOT);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    CHECK(writes==w && sharps==sh);
}
/* C1..C4 recall (custom.h): an apply under C2 links it; P puts the base back, C2 the link, an unlinked C3 the base */
static u32 dial;
static u32 dial_fake(void){return dial;}
static int name_fake(omk_mod *m,u32 prof,const char *t){(void)m;if(prof>0x20)return -1;
    for(int i=0;i<31;i++){mode_name[prof][i]=t?t[i]:0;if(!mode_name[prof][i])break;}mode_name[prof][31]=0;return 0;}
/* Profile k's own settings applied as Studio's own-settings path does (the compact shelf's edit_done, removed 2026-12-10) */
static signed char pending[PROFILES][EV_COUNT];
static void own_apply(u32 k){
    own[k].on=1;for(u32 i=0;i<EV_COUNT;i++)own[k].v[i]=pending[k][i];
    use_look(k);dirty=1;applied_done(k);publish(target(mode_now()));
}
/* 2026-12-10: the mono library and palette read by the core task after ready, taken by the GUI task at a visit's start */
static void late_flow(void){
    late_state=0;late_go=0;late_read();CHECK(late_state==0 && !late_mono);   /* not before module_init returns */
    late_go=1;busy=1;late_read();CHECK(late_state==0);busy=0;                /* not while the camera writes */
    int was_writable=mono_writable;mono_writable=0;
    late_read();CHECK(late_state==1 && late_mono);
    struct mono_archive want=*late_mono;
    CHECK(mono_writable==0);                /* nothing of the GUI's touched by the core task */
    late_take();CHECK(late_state==2 && mono_lib.count==want.count && mono_writable==late_writable);
    late_take();CHECK(late_state==2);       /* once */
    late_read();CHECK(!late_mono);          /* freed by the core task */
    mono_writable=was_writable;
}
/* [CADCOLOR] studio = off: no visits, no drawing buffer; the library (the copies the photo path holds) is still read */
static void studio_off_flow(void){
    if(visit){end_visit(0,visit);shelf_over(visit,0,0);}
    free(frame);frame=0;free(looks);looks=0;
    studio_ini=0;shelf_on=scp_on=1;
    load_looks();CHECK(studio_on && nlooks>=4 && !shelf_on && !scp_on && !frame);
    late_state=0;late_go=1;late_read();CHECK(late_state==2 && !late_mono);   /* nothing read for Studio */
    studio_ini=1;
}
static void custom_flow(void){
    if(queued)flush_job();
    studio_apply_job=0;visit=0;custom_on=1;cm_t.last=0;cm_t.touched=0;memset(cm_links,0,sizeof(cm_links));
    signed char xs[RX_COUNT];memset(xs,0,sizeof(xs));xs[RX_GRAIN]=2;xs[RX_GRAIN_TYPE]=4;
    u32 k=1;
    effects_of(k,0);
    dial=0;step(NULL);CHECK(cm_t.last==0);
    int hue=own[k].v[EV_HUE],on=own[k].on;
    dial=2;step(NULL);CHECK(cm_t.last==2 && !cm_links[1].used && own[k].v[EV_HUE]==hue);   /* unlinked: nothing changes */
    for(int i=0;i<EV_COUNT;i++)pending[k][i]=own[k].v[i];
    pending[k][EV_HUE]=(signed char)(hue>0?hue-1:hue+1);
    effects_of(k,xs);own_apply(k);
    CHECK(cm_links[1].used && cm_links[1].k==k && cm_links[1].v[EV_HUE]==pending[k][EV_HUE] && cm_links[1].x[RX_GRAIN]==2);
    CHECK(cm_job && queued);flush_job();CHECK(!cm_job);
    dial=0;step(NULL);
    CHECK(own[k].v[EV_HUE]==hue && own[k].on==on && last_fx.grain==0);                      /* the base back */
    dial=2;step(NULL);CHECK(own[k].v[EV_HUE]==pending[k][EV_HUE] && own[k].on && last_fx.grain==2);   /* C2's link */
    dial=3;step(NULL);CHECK(own[k].v[EV_HUE]==hue && last_fx.grain==0);                     /* unlinked C3: base */
    dial=2;step(NULL);CHECK(own[k].v[EV_HUE]==pending[k][EV_HUE]);
    visit=1;dial=0;step(NULL);CHECK(cm_t.last==2);visit=0;    /* not under a visit */
    step(NULL);CHECK(cm_t.last==0 && own[k].v[EV_HUE]==hue);
    /* The file round trip of what was written */
    struct cm_state back[CM_SLOTS];u8 buf[CM_FILE_MAX];u32 n=cm_pack(cm_links,buf);
    CHECK(!cm_parse(buf,n,PROFILES,back) && back[1].used && back[1].v[EV_HUE]==cm_links[1].v[EV_HUE]);
    {signed char bx[RX_COUNT];cm_x_get(&back[1],bx);CHECK(bx[RX_GRAIN]==2 && bx[RX_GRAIN_TYPE]==4);}
    custom_on=0;
}
/* Round 13: every change in force at once, saved when a tool is left or the visit ends (the camera's own menus) */
static void autosave_flow(void){
    ws_autosave_on=1;
    current_profile=OMK_PROF_NONE;cc_stored=1;   /* on Color Creator (home = cc) */
    CHECK(cc_home && press(OMK_KEY_INFO,0) && visit && !mono_visit && !queued);
    u32 k=0;CHECK(live_slot(&k));
    int target=imported;                    /* your recipe: saved in place */
    browse(target);press(OMK_KEY_RIGHT,0);
    CHECK(style.page==ST_WORKSPACE && wsd.src==target && !wsd.dirty);
    ws_to(WT_COLOUR,0);
    struct recipe v;ws_value(&wsd,&v);
    int was=v.v[EV_HUE],dir=was>0?-1:1;
    press(dir<0?OMK_KEY_LEFT:OMK_KEY_RIGHT,0);ws_value(&wsd,&v);
    CHECK(v.v[EV_HUE]==was+dir && wsd.dirty && live_due && !queued && style.ws_focus);   /* Left / Right: the value */
    step(NULL);CHECK(!live_due && own[k].on && own[k].v[EV_HUE]==was+dir);            /* in force, no Save */
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(!style.ws_focus && style.page==ST_WORKSPACE && queued && ws_autosave);       /* MENU: back, and saved */
    press(OMK_KEY_DOWN,0);CHECK(style.ws_tool==WT_COLOUR+1);press(OMK_KEY_UP,0);         /* keys go on while it saves */
    step(NULL);flush_job();press(OMK_KEY_DOWN,0);press(OMK_KEY_UP,0);
    CHECK(!wsd.dirty && style.page==ST_WORKSPACE && !archive_job && !ws_autosave);
    CHECK(library.copies[target-imported].values[EV_HUE]==was+dir && held[k].index==target+1);
    /* A half-press mid-edit: saved by the core task; the next visit is back in the tool, over Live View */
    press(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.see_through);
    press(dir<0?OMK_KEY_RIGHT:OMK_KEY_LEFT,0);CHECK(wsd.dirty);
    shelf_over(visit,0,0);CHECK(!visit && ws_commit_due && ws_keep);
    step(NULL);CHECK(queued && !ws_commit_due);step(NULL);flush_job();
    CHECK(press(OMK_KEY_INFO,0) && visit && style.page==ST_WORKSPACE && style.ws_focus && style.see_through);
    CHECK(!wsd.dirty && library.copies[target-imported].values[EV_HUE]==was && own[k].v[EV_HUE]==was);
    /* A built-in look's changes with the library full (as the flows leave it): in force, not saved, and said so */
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);go_left();CHECK(style.page==ST_LIBRARY && !queued);
    CHECK(library.count==STUDIO_COPIES);
    int plain=0;while(plain<imported && stand_in(plain)>=0)plain++;   /* R5-16: a card look no edit stands in for */
    CHECK(plain<imported);
    browse(plain);press(OMK_KEY_RIGHT,0);CHECK(wsd.src==plain);
    ws_to(WT_COLOUR,0);press(OMK_KEY_RIGHT,0);step(NULL);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(!queued && (studio_apply_job&APPLY_VALUES) && !strcmp(style.message,"Not saved: too many recipes"));
    step(NULL);CHECK(own[k].on && wsd.dirty && style.page==ST_WORKSPACE && !style.ws_focus);
    go_left();CHECK(style.page==ST_WORKSPACE && style.message && !strcmp(style.message,"Not saved: too many recipes"));
    style.message=0;wsd.dirty=0;            /* the flows after: a clean workspace */
    go_left();CHECK(style.page==ST_LIBRARY);
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(!visit);
    ws_autosave_on=0;
}
/* Round 14 (owner: "D pad is for moving around, dials are for changing controls"): the keys themselves */
static void keys_flow(void){
    current_profile=OMK_PROF_NONE;cc_stored=1;
    CHECK(press_raw(OMK_KEY_INFO,0) && visit && !mono_visit);
    browse(imported);press_raw(OMK_KEY_DOWN,0);CHECK(style.page==ST_WORKSPACE && !style.ws_focus);   /* R5-16: Down edits */
    struct ws_ctl c[WS_CTLS];int n;
    /* R5-14 (owner round 15): Up/Down the parts of the panel top to bottom, Left/Right along a row, the front dial
       the part highlighted, the rear dial the tool; Left where there is no row onto the rail */
    while(style.ws_tool!=WT_TONE)press_raw(OMK_KEY_DOWN,0);
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.see_through && style.ws_ctl[WT_TONE]==0);
    CHECK(style.ws_part==WS_PART_CTL);
    n=ws_controls(WT_TONE,0,c);
    /* R5-13, round 20: Left onto the rail (out of the tool, the tool list gone); there Up/Down the tool, its panel shown
       as it stands; Right back into its controls; Left there does nothing; MENU leaves the workspace */
    /* owner 2026-12-14: Tone's column RGB R G B first - Up/Down along it, the trash round it, Right back */
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_focus && style.ws_part==WS_PART_ROW && ws_channel==0);
    snapshot("st-tone-column");
    press_raw(OMK_KEY_DOWN,0);CHECK(ws_channel==1 && ws_controls(WT_TONE,0,c)==5 && c[0].front==WP_RGB);
    press_raw(OMK_KEY_DELETE,0);CHECK(ws_channel==2);
    press_raw(OMK_KEY_DELETE,0);press_raw(OMK_KEY_DELETE,0);CHECK(ws_channel==0);   /* round */
    press_raw(OMK_KEY_UP,0);CHECK(ws_channel==0);                                     /* the top */
    press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_RIGHT,0);
    CHECK(ws_channel==1 && style.ws_part==WS_PART_CTL && style.ws_ctl[WT_TONE]==0);  /* R's curve, its black */
    press_raw(OMK_KEY_DIAL_REAR,2);press_raw(OMK_KEY_DIAL_FRONT,3);
    {struct recipe r;ws_value(&wsd,&r);CHECK(r.x[RX_RGB+2]==3 && style.ws_ctl[WT_TONE]==2);}   /* R midtones +3 */
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_TONE]==2);                         /* no Contrast on R */
    snapshot("st-tone-red");
    press_raw(OMK_KEY_INFO,0);snapshot("st-tone-red-sliders");press_raw(OMK_KEY_INFO,0);
    press_raw(OMK_KEY_OK,0);press_raw(OMK_KEY_OK_HOLD,0);   /* hold: reset */
    {struct recipe r;ws_value(&wsd,&r);CHECK(r.x[RX_RGB+2]==0);}
    press_raw(OMK_KEY_DIAL_REAR,-2);CHECK(style.ws_ctl[WT_TONE]==0);
    while(ws_channel)press_raw(OMK_KEY_DELETE,0);
    wsd.dirty=0;
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_part==WS_PART_ROW);press_raw(OMK_KEY_LEFT,0);
    CHECK(!style.ws_focus && style.ws_rail && style.see_through && style.ws_tool==WT_TONE);
    press_raw(OMK_KEY_LEFT,0);CHECK(!style.ws_focus && style.ws_rail && style.page==ST_WORKSPACE);   /* never leaves */
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_rail && style.ws_tool==WT_TONE+1 && !wsd.dirty);
    snapshot("st-rail");
    press_raw(OMK_KEY_UP,0);CHECK(style.ws_rail && style.ws_tool==WT_TONE);
    snapshot("st-rail-tone");
    press_raw(OMK_KEY_RIGHT,0);CHECK(!style.ws_rail && style.ws_focus && style.ws_ctl[WT_TONE]==0 && !wsd.dirty);
    CHECK(style.ws_part==WS_PART_ROW);press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_part==WS_PART_CTL);   /* the column first */
    press_raw(OMK_KEY_OK,0);press_raw(OMK_KEY_OK_UP,0);
    CHECK(style.ws_rail && !style.ws_focus && style.see_through);                          /* OK: the rail too */
    press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_MENU,0);CHECK(style.ws_rail && !style.ws_focus);   /* MENU: the rail */
    press_raw(OMK_KEY_MENU_UP,0);press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && !style.ws_rail);
    if(style.ws_part==WS_PART_ROW)press_raw(OMK_KEY_RIGHT,0);
    /* R5-15: no switch to stop on - INFO is the view; Up stops at the top control */
    press_raw(OMK_KEY_UP,0);CHECK(style.ws_part==WS_PART_CTL && style.ws_ctl[WT_TONE]==0);   /* stops at the top */
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_TONE]==1 && style.ws_ctl[WT_TONE]==0 && !wsd.dirty);
    snapshot("st-switch");
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_TONE]==1 && !wsd.dirty);               /* sliders: moves only */
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(style.ws_ctl[WT_TONE]==2);press_raw(OMK_KEY_DIAL_REAR,-1);   /* rear: quick */
    while(style.ws_view[WT_TONE])press_raw(OMK_KEY_INFO,0);                                 /* round the views */
    CHECK(style.ws_part==WS_PART_CTL && !wsd.dirty && style.ws_ctl[WT_TONE]==1);
    /* R5-39 (owner: "have the dpad move down from the curve to the contrast"): on the curve the rear dial is the
       point; Down is Contrast; no Points */
    CHECK(n==6);
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(style.ws_tool==WT_TONE && style.ws_ctl[WT_TONE]==2 && !wsd.dirty);
    press_raw(OMK_KEY_DIAL_REAR,9);CHECK(style.ws_ctl[WT_TONE]==4);                          /* stops at White */
    press_raw(OMK_KEY_DIAL_REAR,-3);CHECK(style.ws_ctl[WT_TONE]==1);
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_ctl[WT_TONE]==1 && !style.ws_rail && !wsd.dirty);   /* nothing */
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_TONE]==5 && !wsd.dirty);                  /* Contrast */
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_TONE]==5);                                /* the foot */
    press_raw(OMK_KEY_UP,0);CHECK(style.ws_ctl[WT_TONE]==1);                                  /* the curve, its point */
    press_raw(OMK_KEY_DIAL_FRONT,1);CHECK(wsd.dirty);                                         /* the dial changes */
    press_raw(OMK_KEY_MENU,0);CHECK(!style.ws_focus && style.ws_tool==WT_TONE);press_raw(OMK_KEY_MENU_UP,0);
    /* a pair (Mix): each bar its own stop, the front dial on the one highlighted */
    for(int i=0;i<WT_COUNT && style.ws_tool!=WT_MIX;i++){press_raw(OMK_KEY_DOWN,0);}CHECK(style.ws_tool==WT_MIX);
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.ws_ctl[WT_MIX]==0 && !style.ws_half);
    {
        struct recipe v0,v1;ws_value(&wsd,&v0);
        press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_MIX]==0 && style.ws_half==1);
        snapshot("st-pair-second");
        press_raw(OMK_KEY_DIAL_FRONT,1);ws_value(&wsd,&v1);
        CHECK(ws_get(&v1,WP_MIX)==ws_get(&v0,WP_MIX) && ws_get(&v1,WP_MIX+1)!=ws_get(&v0,WP_MIX+1));
        press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_MIX]==1 && !style.ws_half);
    }
    press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
    /* the tools list: the rear dial is the tool there too */
    press_raw(OMK_KEY_DIAL_REAR,WT_DETAIL-WT_MIX);CHECK(style.ws_tool==WT_DETAIL && !style.ws_focus);
    /* a column (Detail): Up/Down the control, Right nothing */
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.ws_ctl[WT_DETAIL]==0);
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_DETAIL]==1);
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_ctl[WT_DETAIL]==1 && style.ws_focus && !style.ws_rail);
    press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
    /* Colour: the colour row above H, S, L; Left/Right or the rear dial the colour, the front dial nothing there */
    while(style.ws_tool!=WT_COLOUR)press_raw(OMK_KEY_UP,0);
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.ws_sector==0 && style.ws_ctl[WT_COLOUR]==0);
    press_raw(OMK_KEY_UP,0);CHECK(style.ws_part==WS_PART_COLOUR);
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_sector==1);
    {struct ws_draft before=wsd;press_raw(OMK_KEY_DIAL_FRONT,1);CHECK(style.ws_sector==1 && !memcmp(&before,&wsd,sizeof(wsd)));}
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(style.ws_sector==2);
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_sector==1);
    snapshot("st-colour-row");
    press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_part==WS_PART_CTL && style.ws_ctl[WT_COLOUR]==1);
    press_raw(OMK_KEY_DIAL_REAR,1);CHECK(style.ws_tool==WT_COLOUR && style.ws_sector==2 && style.ws_ctl[WT_COLOUR]==1);
    press_raw(OMK_KEY_DIAL_REAR,-1);CHECK(style.ws_sector==1 && style.ws_ctl[WT_COLOUR]==1);   /* the rear: the colour */
    /* all colours: the H S L row, then the colours (there the front dial the value) */
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_COLOUR]==1 && style.ws_part==WS_PART_COLOUR && style.ws_ctl[WT_COLOUR]==1);
    /* R5-39: H S L a column down the left - Left past the first colour onto it, Up/Down along it, Right back */
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_sector==0 && style.ws_part==WS_PART_COLOUR);
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_part==WS_PART_ROW && style.ws_focus && style.ws_ctl[WT_COLOUR]==1);
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_COLOUR]==2 && style.ws_part==WS_PART_ROW);
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_COLOUR]==2);                         /* the foot */
    snapshot("st-colour-column");
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_part==WS_PART_COLOUR && style.ws_sector==0 && style.ws_ctl[WT_COLOUR]==2);
    press_raw(OMK_KEY_RIGHT,0);press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_sector==2);
    {
        struct recipe v;
        press_raw(OMK_KEY_DIAL_FRONT,1);ws_value(&wsd,&v);CHECK(style.ws_sector==2 && ws_get(&v,WP_LIGHT+2)!=0 && wsd.dirty);
        press_raw(OMK_KEY_DIAL_FRONT,-1);
    }
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_COLOUR]==2 && style.ws_part==WS_PART_COLOUR);
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_COLOUR]==0);
    press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_UP,0);
    while(style.ws_sector>0 && !style.ws_rail)press_raw(OMK_KEY_LEFT,0);
    press_raw(OMK_KEY_LEFT,0);
    CHECK(style.ws_rail && style.ws_sector==0);                                            /* Left at the row's start */
    press_raw(OMK_KEY_RIGHT,0);CHECK(!style.ws_rail);
    {   /* R5-13 phase 4: touch, by the areas the last frame drew (the rail at x 8-60, the panel from x 330) */
        struct recipe v;struct st_hit h;
        CHECK(style.ws_view[WT_COLOUR]==0 && style.ws_tool==WT_COLOUR && style.see_through);
        CHECK(studio_hit(34,64+52*WT_COLOUR,&h)==HIT_RAIL && h.idx==WT_COLOUR && studio_hit(200,240,&h)==HIT_PICTURE);
        CHECK(studio_touch(ST_TAP,40,62) && style.ws_tool==WT_BASE && style.ws_focus);          /* an icon: that tool */
        {   /* round 31: Base's strips - a tap on the frame after or before chooses it */
            int b0=wsd.blend,s0=wsd.share;struct recipe keep=wsd.b;
            CHECK(b0==WS_OFF);
            CHECK(studio_touch(ST_TAP,620,215) && wsd.blend==0 && style.ws_ctl[WT_BASE]==1);   /* Blend with: the first */
            CHECK(studio_touch(ST_TAP,380,215) && wsd.blend==WS_OFF);                          /* None again */
            CHECK(studio_touch(ST_TAP,517,215) && wsd.blend==WS_OFF);                          /* its own: nothing */
            wsd.b=keep;wsd.share=s0;
        }
        CHECK(studio_touch(ST_TAP,34,64+52*WT_COLOUR) && style.ws_tool==WT_COLOUR);
        CHECK(studio_touch(ST_TAP,444,130) && style.ws_sector==3);                             /* a swatch: that colour */
        CHECK(studio_touch(ST_PRESS,680,326) && style.ws_ctl[WT_COLOUR]==1);                   /* Saturation's line */
        ws_value(&wsd,&v);CHECK(v.look.sat[3]==5);
        CHECK(studio_touch(ST_DRAG,538,40));ws_value(&wsd,&v);CHECK(v.look.sat[3]==0);          /* held: y is free */
        CHECK(studio_touch(ST_DRAG,300,40));ws_value(&wsd,&v);CHECK(v.look.sat[3]==-5);
        snapshot("st-touch");
        CHECK(studio_touch(ST_TAP,674,36) && style.ws_view[WT_COLOUR]==2);                     /* R5-39: the Wheel icon */
        CHECK(studio_touch(ST_TAP,200,240) && style.ui_hidden);                                /* the picture: off */
        CHECK(studio_touch(ST_TAP,500,300) && !style.ui_hidden && style.ws_view[WT_COLOUR]==2); /* any touch: on */
        CHECK(studio_touch(ST_EDGE_SWIPE,2,200) && style.ws_rail);                             /* the rail's names */
        CHECK(studio_touch(ST_TAP,34,64+52*WT_COLOUR) && !style.ws_rail);
        CHECK(studio_touch(ST_TAP,674,36) && style.ws_view[WT_COLOUR]==2);
        CHECK(studio_touch(ST_TAP,610,36) && style.ws_view[WT_COLOUR]==0);
        CHECK(studio_touch(ST_DRAG,600,300));ws_value(&wsd,&v);CHECK(v.look.sat[3]==-5);       /* no finger held */
        press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(style.ws_rail);          /* round 20: the rail */
        CHECK(studio_touch(ST_TAP,34,64+52*WT_COLOUR) && style.ws_focus && style.ws_tool==WT_COLOUR);      /* touch works there too */
    }
    /* Reset: INFO's sheet from the tools, its first row */
    press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);press_raw(OMK_KEY_INFO,0);
    CHECK(style.sheet==SH_WSMORE && style.sheet_rows[0]==SR_RESET_TOOL && !strcmp(style.reset_label,"Reset HSL"));
    press_raw(OMK_KEY_OK,0);press_raw(OMK_KEY_OK_UP,0);CHECK(!style.sheet && !strcmp(style.message,"Reset"));
    for(int p=WP_HUE;p<WP_HUE+12;p++)CHECK(!wsd.adj[p]);
    /* MENU on its press from the tools: the library (the change saved as it leaves) */
    step(NULL);                             /* the core task's tick (the change in force) */
    press_raw(OMK_KEY_MENU,0);CHECK(style.page==ST_LIBRARY);press_raw(OMK_KEY_MENU_UP,0);
    step(NULL);if(queued)flush_job();
    press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!visit);
}
/* R5-15, round 19's camera notes: Split tone's bands on a row of their own; the dial on Kelvin makes it the mode; a
   touch on the WB grid sets the shift */
static void r515_flow(void){
    struct recipe v;struct st_hit h;
    current_profile=OMK_PROF_NONE;cc_stored=1;
    CHECK(press_raw(OMK_KEY_INFO,0) && visit && !mono_visit);
    browse(imported);press_raw(OMK_KEY_DOWN,0);CHECK(style.page==ST_WORKSPACE && !style.ws_focus);   /* R5-16: Down edits */
    for(int i=0;i<WT_COUNT && style.ws_tool!=WT_SPLIT;i++)press_raw(OMK_KEY_DOWN,0);
    style.ws_view[WT_SPLIT]=0;ws_zone=0;
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_focus && style.ws_tool==WT_SPLIT);
    /* owner 2026-12-14 (RapidRaw's grade): the zones a column down the left - Highlights, Midtones, Shadows, All -
       Left onto it, Up/Down along it */
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_part==WS_PART_ROW && ws_zone==0 && style.ws_focus);
    press_raw(OMK_KEY_DOWN,0);CHECK(ws_zone==3);                                          /* All: the foot */
    press_raw(OMK_KEY_DOWN,0);CHECK(ws_zone==3);
    {struct ws_ctl c[WS_CTLS];int n2=ws_controls(WT_SPLIT,0,c);CHECK(n2==3 && c[0].front==WP_GHUE);}               /* no Blending, Balance */
    snapshot("st-grade-global");
    press_raw(OMK_KEY_UP,0);CHECK(ws_zone==0);
    press_raw(OMK_KEY_UP,0);press_raw(OMK_KEY_UP,0);press_raw(OMK_KEY_UP,0);CHECK(ws_zone==2 && !style.ws_rail);   /* the top */
    /* round 22 (owner): the rear dial turns the zone's hue round the wheel - 10 degrees a step now - the front dial
       its saturation, on the column */
    ws_value(&wsd,&v);int p0=ws_grade_pos(&v,2),s0=ws_get(&v,WP_TINT+5);
    press_raw(OMK_KEY_DIAL_REAR,1);ws_value(&wsd,&v);
    CHECK(wsd.dirty && ws_grade_pos(&v,2)==(p0+35)%36 && ws_get(&v,WP_TINT+5)==s0);   /* clockwise: +10 degrees */     /* the hue; saturation kept */
    press_raw(OMK_KEY_DIAL_FRONT,4);ws_value(&wsd,&v);CHECK(ws_get(&v,WP_TINT+5)==(s0+4>10?10:s0+4));
    /* the rows: Hue, Saturation, Luminance, Blending, Balance - each a stop */
    press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_part==WS_PART_CTL && style.ws_ctl[WT_SPLIT]==0);
    press_raw(OMK_KEY_DIAL_FRONT,2);ws_value(&wsd,&v);CHECK(ws_grade_pos(&v,2)==(p0+33)%36);   /* Hue */
    press_raw(OMK_KEY_DOWN,0);press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_SPLIT]==2);
    press_raw(OMK_KEY_DIAL_FRONT,3);ws_value(&wsd,&v);CHECK(v.x[RX_GR_LUM+2]==3);          /* Luminance */
    press_raw(OMK_KEY_DIAL_REAR,-3);ws_value(&wsd,&v);CHECK(ws_grade_pos(&v,2)==p0);       /* the rear: hue */
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_SPLIT]==3);
    press_raw(OMK_KEY_DIAL_FRONT,-2);ws_value(&wsd,&v);CHECK(v.x[RX_GR_BLEND]==-2);         /* Blending */
    press_raw(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_SPLIT]==4);                           /* Balance */
    snapshot("st-grade");
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_SPLIT]==1);snapshot("st-grade-wheel");
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_SPLIT]==0);
    {int x,y;CHECK(hit_find(HIT_CTL,110,&x,&y) && studio_touch(ST_TAP,x,y) && ws_zone==0 && style.ws_part==WS_PART_ROW);}   /* S on the column */
    press_raw(OMK_KEY_RIGHT,0);
    /* White balance: the dial on Kelvin makes it the mode */
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_part==WS_PART_ROW && !style.ws_rail);         /* R5-39: the column, */
    press_raw(OMK_KEY_LEFT,0);CHECK(style.ws_rail);                                         /* then the rail */
    for(int i=0;i<WT_COUNT && style.ws_tool!=WT_WB;i++){press_raw(OMK_KEY_DOWN,0);}press_raw(OMK_KEY_RIGHT,0);CHECK(style.ws_tool==WT_WB && style.ws_focus && !style.ws_rail);
    style.ws_view[WT_WB]=0;
    ws_value(&wsd,&v);CHECK(ws_get(&v,WP_WBMODE)!=RXW_KELVIN);
    for(int i=0;i<8 && style.ws_ctl[WT_WB]!=1;i++)press_raw(OMK_KEY_DOWN,0);
    CHECK(style.ws_ctl[WT_WB]==1);
    press_raw(OMK_KEY_DIAL_FRONT,1);ws_value(&wsd,&v);CHECK(ws_get(&v,WP_WBMODE)==RXW_KELVIN);
    /* the grid: a touch sets the shift, a finger held moves it */
    press_raw(OMK_KEY_INFO,0);CHECK(style.ws_view[WT_WB]==1);
    snapshot("st-wb-grid");
    CHECK(studio_hit(517,250,&h)==HIT_GRID);
    CHECK(studio_touch(ST_TAP,564,219));ws_value(&wsd,&v);CHECK(ws_get(&v,WP_AB)==3 && ws_get(&v,WP_GM)==2);
    CHECK(studio_touch(ST_PRESS,517,250));ws_value(&wsd,&v);CHECK(ws_get(&v,WP_AB)==0 && ws_get(&v,WP_GM)==0);
    CHECK(studio_touch(ST_DRAG,455,312));ws_value(&wsd,&v);CHECK(ws_get(&v,WP_AB)==-4 && ws_get(&v,WP_GM)==-4);
    /* owner, 2026-12-14: on the grid the front dial is A-B and the rear G-M, not the stops */
    CHECK(style.ws_ctl[WT_WB]==2);
    press_raw(OMK_KEY_DIAL_FRONT,2);ws_value(&wsd,&v);CHECK(ws_get(&v,WP_AB)==-2 && ws_get(&v,WP_GM)==-4);
    press_raw(OMK_KEY_DIAL_REAR,3);ws_value(&wsd,&v);CHECK(ws_get(&v,WP_AB)==-2 && ws_get(&v,WP_GM)==-1);
    CHECK(style.ws_ctl[WT_WB]==2);
    press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);CHECK(!style.ws_focus);
    step(NULL);if(queued)flush_job();
    press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);
    step(NULL);if(queued)flush_job();
    if(visit){press_raw(OMK_KEY_MENU,0);press_raw(OMK_KEY_MENU_UP,0);}
    CHECK(!visit);
}

/* The owner (2026-12-14, after rounds 33-33c each fixed one more case): "can we not review the code to make sure
 * switching between all types is going to work". Every mode the camera can be on x every path through Studio's strips x
 * every way out, with the same rules each time:
 *   MENU: the camera on the mode it was on, every profile's settings as they were, nothing lent or shown;
 *   OK, a half-press, sleep and power-off: the camera on what was highlighted last (a look in a profile of its kind,
 *     applied there; a stock mode), nothing lent or shown;
 *   every step along the way: Live View (the camera's mode and its settings) shows what is highlighted;
 *   the next visit: on what the camera is on (a profile's library, or Stock on the mode), and MENU there changes nothing */
static u32 cam_mode(void){
    return current_profile!=OMK_PROF_NONE?current_profile:cc_stored?OMK_PROF_CC:OMK_PROF_STOCK(fake_stock_mode);
}
static void set_cam(u32 m){
    current_profile=OMK_PROF_NONE;cc_stored=0;
    if(m==OMK_PROF_CC){cc_stored=1;fake_stock_mode=21;}
    else if(OMK_PROF_IS_STOCK(m))fake_stock_mode=(u8)OMK_PROF_STOCK_MODE(m);
    else{current_profile=m;fake_stock_mode=1;}
}
static int stock_index(u32 m){for(int i=0;i<FAKE_STOCKS;i++)if(fake_stock[i]==m)return i;return -1;}
enum{MX_COLOUR,MX_MONO,MX_STOCK};
enum{MX_MENU,MX_OK,MX_HALF,MX_SLEEP,MX_OFF,MX_LIST};   /* MX_LIST: OK on Stock modes */
static int mx_fail;
#define MX(c) do{if(!(c)){if(mx_fail++<100000)printf("  matrix: start %x path %s exit %d: %s (line %d) cam %x lent %d/%x k %d sp %d\n",start,path,exit_,#c,__LINE__,cam_mode(),cp_lent,cp_lent_from,cp_k,sp_active);}}while(0)
/* The item a path step highlights: a look not the one the profile in force holds, another stock mode */
static int mx_item(int kind){              /* a row on kind's tab, not what the camera already holds */
    u32 m=cam_mode();
    to_tab(kind==MX_COLOUR?LT_COLOUR:kind==MX_MONO?LT_MONO:LT_STOCK);
    if(kind==MX_COLOUR || kind==MX_MONO){
        int mono=kind==MX_MONO,k=m<0x20u && m && !!OMK_PROF_IS_MONO(m)==mono?(int)OMK_PROF_NUM(m)-1:-1,first=-1;
        for(int r=0;r<lib.n;r++){
            int it=lib.row[r];
            if(it<0 || (mono?it<nlooks || it>=nlooks+MONO_PRESETS:it>=nlooks))continue;   /* looks and presets only */
            if(first<0)first=it;
            if(k<0 || (mono?mono_applied[k]!=it-nlooks+1:stepped[k]!=it+1))return it;
        }
        return first;
    }
    return LR_MODE(stock_index(OMK_PROF_IS_STOCK(m) && OMK_PROF_STOCK_MODE(m)==2?5:2));   /* Muted, or Portrait */
}
static void mx_landing(u32 start,const char *path,int exit_){
    u32 m=cam_mode();
    if(visit)shelf_over(visit,OMK_VISIT_END_LEAVE,0);
    MX(entry() && visit);
    press(OMK_KEY_OK_UP,0);
    if(m<0x20u && m){
        int k=(int)OMK_PROF_NUM(m)-1;
        if(OMK_PROF_IS_MONO(m))MX(mono_visit && !no_dest && mono.slot==k);
        else MX(!mono_visit && !no_dest && view.slot==k);
    }else{
        u32 sm=m==OMK_PROF_CC?21u:OMK_PROF_STOCK_MODE(m);
        MX(lib.tab==LT_STOCK && no_dest && lib_item_now()==LR_MODE(stock_index(sm)));
    }
    MX(cp_lent<0);MX(!sp_active);                     /* landed: nothing borrowed, no other mode shown */
    MX(leave_of(OMK_KEY_MENU)==0 && !visit);press(OMK_KEY_MENU_UP,0);
    if(visit)shelf_over(visit,OMK_VISIT_END_LEAVE,0);
    MX(cam_mode()==m);MX(cp_lent<0);MX(cp_k<0);MX(!sp_active);
    cp_lent=-1;cp_k=-1;sp_active=0;cp_n=0;cp_due=0;     /* (a failure above does not run on into the next case) */
}
static void switch_matrix(void){
    static const u32 starts[]={OMK_PROF_STOCK(1),OMK_PROF_STOCK(0),OMK_PROF_STOCK(7),OMK_PROF_STOCK(29),OMK_PROF_CC,
                               OMK_PROF_COLOR(1),OMK_PROF_COLOR(2),OMK_PROF_MONO(1),OMK_PROF_MONO(2)};
    static const char *const names="CMS";
    int keep[8]={stock_live_on,mono_preview_on,natural_on,cc_home,lib_cells_on,adopt_on,lib_preview_on,stock_refused};
    stock_live_on=1;mono_preview_on=1;natural_on=1;cc_home=0;lib_cells_on=1;adopt_on=1;lib_preview_on=1;
    stock_refused=0xff;track_stock=1;last_stock=0;
    s16 cells[sizeof(cell_store)/sizeof(cell_store[0])];
    int cases=0;
    for(u32 si=0;si<sizeof(starts)/sizeof(starts[0]);si++)
    for(int len=1;len<=3;len++)
    for(int a=0;a<3;a++)for(int b=0;b<(len>=2?3:1);b++)for(int c=0;c<(len==3?3:1);c++)
    for(int exit_=MX_MENU;exit_<=MX_LIST;exit_++)
    for(int via=0;via<(starts[si]<0x20u?2:1);via++){   /* a profile's library: the control panel, or INFO on its strip */
        u32 start=starts[si];
        int steps[3]={a,b,c},last=steps[len-1],item=-1;
        char path[6]={via?'i':names[a],via?names[a]:len>=2?names[b]:0,via&&len>=2?names[b]:len==3?names[c]:0,
                      via&&len==3?names[c]:0,0,0};
        CHECK(!visit);
        ws_keep=0;mono_keep=0;style.home[0]=0;style.home[1]=0;style.page=ST_LIBRARY;style.sheet=SH_NONE;
        set_cam(start);step(NULL);if(queued)flush_job();
        memcpy(cells,cell_store,sizeof(cells));
        u8 st[PROFILES],ma[PROFILES],st0[PROFILES],ma0[PROFILES];
        for(int j=0;j<PROFILES;j++){st0[j]=stepped[j];ma0[j]=mono_applied[j];}
        if(via)MX(leave_of(OMK_KEY_INFO)==0 && visit);
        else{MX(entry() && visit);press(OMK_KEY_OK_UP,0);}
        /* (after entry: a Monochrome Profile's visit matches its cells to a look - mono_match - so the record is the
           profile's from here) */
        for(int j=0;j<PROFILES;j++){st[j]=stepped[j];ma[j]=mono_applied[j];}
        for(int i=0;i<len;i++){
            item=mx_item(steps[i]);to_item(item);
            u32 m=cam_mode();               /* shown: Live View is what is highlighted, the camera's settings too */
            if(steps[i]==MX_COLOUR){
                MX(m<0x20u && m && !OMK_PROF_IS_MONO(m) && cp_k==(int)OMK_PROF_NUM(m)-1 && !cp_mono && cp_item==item);
            }else if(steps[i]==MX_MONO){
                MX(m<0x20u && OMK_PROF_IS_MONO(m) && cp_k==(int)OMK_PROF_NUM(m)-1 && cp_mono && mp_item==item-nlooks);
            }else MX(m==OMK_PROF_STOCK(fake_stock[LR_MODE_INDEX(item)]) && cp_k<0);
        }
        cases++;
        if(exit_==MX_MENU || exit_==MX_LIST){
            if(exit_==MX_LIST){to_item(LR_STOCK);MX(leave_of(OMK_KEY_OK)==0 && !visit);press(OMK_KEY_OK_UP,0);}
            else{MX(leave_of(OMK_KEY_MENU)==0 && !visit);press(OMK_KEY_MENU_UP,0);}
            MX(cam_mode()==start);
            MX(!memcmp(cells,cell_store,sizeof(cells)));
            {int same=1;for(int j=0;j<PROFILES;j++)same&=st[j]==stepped[j] && ma[j]==mono_applied[j];MX(same);
             if(!same)printf("    stepped %d %d %d->%d %d %d mono %d %d %d->%d %d %d\n",st[0],st[1],st[2],stepped[0],stepped[1],stepped[2],ma[0],ma[1],ma[2],mono_applied[0],mono_applied[1],mono_applied[2]);}
        }else{
            if(exit_==MX_OK){
                u32 l=leave_of(OMK_KEY_OK);
                /* from the control panel, back to shooting; from INFO on the camera's strip, back to the strip - unless
                   the mode changed, when the strip's own highlight is stale: to shooting */
                MX(!visit && l==(via && cam_mode()==start?0u:OMK_PM_LEAVE_SHOOTING));
                if(visit && mx_fail<3)printf("    OK left the visit open: page %d sheet %d message %s mono %d no_dest %d\n",
                                             style.page,style.sheet,style.message?style.message:mono.message?mono.message:"-",mono_visit,no_dest);
                press(OMK_KEY_OK_UP,0);
                if(visit){shelf_over(visit,OMK_VISIT_END_LEAVE,0);}
            }
            else{shelf_over(visit,exit_==MX_SLEEP?OMK_VISIT_END_SLEEP:exit_==MX_OFF?OMK_VISIT_END_OFF:OMK_VISIT_END_LEAVE,0);
                 MX(!visit);}               /* round 33d: sleep and power-off keep it, as a half-press */
            step(NULL);if(queued)flush_job();step(NULL);
            u32 m=cam_mode();
            if(last==MX_COLOUR){
                MX(m<0x20u && m && !OMK_PROF_IS_MONO(m));
                if(m<0x20u && m && !OMK_PROF_IS_MONO(m))MX(stepped[OMK_PROF_NUM(m)-1]==item+1);
            }else if(last==MX_MONO){
                MX(m<0x20u && OMK_PROF_IS_MONO(m));
                if(m<0x20u && OMK_PROF_IS_MONO(m))MX(mono_applied[OMK_PROF_NUM(m)-1]==item-nlooks+1);
            }else MX(m==OMK_PROF_STOCK(fake_stock[LR_MODE_INDEX(item)]));
        }
        MX(cp_lent<0);MX(cp_k<0);MX(!sp_active);
        mx_landing(start,path,exit_);
        for(int j=0;j<PROFILES;j++){stepped[j]=st0[j];mono_applied[j]=ma0[j];}
    }
    if(mx_fail || cases!=3042)printf("  switch matrix: %d cases, %d failures\n",cases,mx_fail);
    CHECK(cases==3042);                      /* 9 modes x 39 paths x 6 ways out, + INFO's for the 4 profiles */
    CHECK(!mx_fail);
    track_stock=0;set_cam(OMK_PROF_NONE);fake_stock_mode=1;
    stock_live_on=keep[0];mono_preview_on=keep[1];natural_on=keep[2];cc_home=keep[3];lib_cells_on=keep[4];
    adopt_on=keep[5];lib_preview_on=keep[6];stock_refused=(u32)keep[7];
}
/* core.stills_ready (D49-D51): the stills of the mode in force wait while its tables are not in force in full; a mode
 * without tables of ours never waits; said to core only when it changes */
static u32 sr_k=~0u,sr_n;
static int sr_hold_fake(omk_mod *m,u32 k){(void)m;sr_k=k;sr_n++;return 0;}
static void stills_ready_flow(void){
    static const omk_stillready fake_sr={OMK_STILLREADY_VERSION,sizeof(omk_stillready),0,sr_hold_fake,0};
    u32 keep_shown=shown;int keep_dirty=dirty,keep_partial=shown_partial;
    sready=&fake_sr;sready_keys=~0u;
    ready_hold(OMK_PROF_NONE);CHECK(sr_k==0);                /* the camera's own: nothing waits */
    shown=OMK_PROF_COLOR(2);dirty=0;shown_partial=0;
    ready_hold(OMK_PROF_COLOR(1));CHECK(sr_k==1u<<KEY_CP);    /* another profile's tables in force: its stills wait */
    ready_hold(OMK_PROF_COLOR(2));CHECK(sr_k==0);             /* in force in full */
    u32 n=sr_n;ready_hold(OMK_PROF_COLOR(2));CHECK(sr_n==n);  /* unchanged: not said again */
    shown_partial=1;ready_hold(OMK_PROF_COLOR(2));CHECK(sr_k==1u<<KEY_CP);   /* the tone still to come */
    shown_partial=0;dirty=1;ready_hold(OMK_PROF_COLOR(2));CHECK(sr_k==1u<<KEY_CP);   /* changed, not published yet */
    dirty=0;ready_hold(OMK_PROF_CC);CHECK(sr_k==1u<<KEY_CC);  /* Color Creator's: key 9 */
    shown=OMK_PROF_CC;ready_hold(OMK_PROF_CC);CHECK(sr_k==0);
    sready=0;sready_keys=~0u;shown=keep_shown;dirty=keep_dirty;shown_partial=keep_partial;
}
static u32 wake_at;                       /* visit_wake: the ms asked for, 0 none */
static int wake_fake(omk_mod *m,u32 gen,u32 ms){(void)m;CHECK(gen && gen==visit);wake_at=ms;return 0;}
int main(void){
    omk_api fake={.file_open=open_file,.file_read=read_file,.file_write=write_file,
        .file_close=close_file,.card_busy=card,.log=logger,.alloc=reserve,.free=release,
        .cfg_bool=config,.prof_get=profile,
        .isp_override=override,.defer=defer_job,.next=next_call,
        .isp_camera_gamma=gamma_unknown,.isp_camera_tone=camera_tone_fake,.isp_mode_base=mode_base_fake,.cfg_str=config_text,
        .ms=ms_fake,.file_list=list_fake,.grain_list=tiles_fake};
    /* CADDRV's service (caddrv.h): what the 0.2.0 line's core gave */
    static caddrv_ui cadfake={.version=CADDRV_SVC_VERSION,.size=sizeof(caddrv_ui),
        .visit_begin=begin,.visit_now=now,.visit_end=end_visit,.prof_sharp=sharp,.ui_draw=draw,
        .prof_read=read_cells,.prof_write=write_cells,.pm_select=select_mode,.pm_mode=picture_mode,.pm_natural=natural_fake,
        .pm_stock_now=stock_now_fake,.prof_effects=effects_fake,.pm_stock=stock_list,.pm_custom=dial_fake,.pm_name=name_fake,.visit_wake=wake_fake,.pm_listed=listed_fake};
    api=&fake;cad=&cadfake;names_on=1;files[0].len=sizeof(looks_fixture);memcpy(files[0].data,looks_fixture,sizeof(looks_fixture));
    load_looks();CHECK(studio_on && nlooks==4 && archive_writable && !cc_home && !style.cc);
    ws_autosave_on=0;                       /* the older flows: saved on leaving only (autosave_flow checks the rest) */
    stock_live_on=0;                        /* the older flows: a stock mode chosen with OK only (round 28's own below) */
    ws_base_on=ws_effects_on=mono_effects_on=1;   /* the older flows: every row (round 28 leaves them out by default) */
    ws_art_on=1;                            /* round 49: the ART effects offered */
    CHECK(press(OMK_KEY_INFO,0));snapshot("library");
    star(0);CHECK(stars_of(&library)==1);
    /* More on a card look (R5-16): Edit, Duplicate, favourite - nothing to rename or delete; MENU closes it */
    press(OMK_KEY_INFO,0);CHECK(style.page==ST_LIBRARY && style.sheet==SH_MORE && style.sheet_n==3);
    CHECK(style.sheet_rows[0]==SR_EDIT && style.sheet_rows[1]==SR_DUP && style.sheet_rows[2]==SR_UNFAV);
    snapshot("sheet-more");press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);
    CHECK(style.page==ST_LIBRARY && style.sheet==SH_NONE && visit);
    /* The workspace on a built-in look: every tool opens and returns; nothing reaches the profile */
    press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.page==ST_WORKSPACE && wsd.src==0 && !wsd.dirty && style.editing==-1);
    static const char *const shots[WT_COUNT]={[WT_BASE]="ws-base",[WT_COLOUR]="ws-colour",[WT_SPLIT]="ws-split",[WT_WB]="ws-wb",[WT_TONE]="ws-tone",[WT_MIX]="ws-mix",[WT_DETAIL]="ws-detail",[WT_FX]="ws-effects",[WT_ISO]="ws-iso"};
    for(int t=0;t<WT_COUNT;t++){
        CHECK(style.ws_tool==t && !style.ws_focus);snapshot(shots[t]);
        static const char *const adjust[WT_COUNT]={[WT_BASE]="ws-base-adjust",[WT_COLOUR]="ws-colour-adjust",
            [WT_SPLIT]="ws-split-adjust",[WT_WB]="ws-wb-adjust",[WT_TONE]="ws-tone-adjust",[WT_MIX]="ws-mix-adjust",
            [WT_DETAIL]="ws-detail-adjust",[WT_FX]="ws-effects-adjust",[WT_ISO]="ws-iso-adjust"};
        press(OMK_KEY_RIGHT,0);to_panel();CHECK(style.ws_focus);snapshot(adjust[t]);
        struct ws_ctl c[WS_CTLS];int n=ws_controls(t,0,c);
        if(t==WT_COLOUR){                   /* rows are colours, the rear dial picks the tab */
            for(int i=0;i<12;i++){CHECK(style.ws_sector==i);press(OMK_KEY_DOWN,0);}
            for(int i=0;i<n;i++){CHECK(style.ws_ctl[t]==i);press(OMK_KEY_DIAL_REAR,1);}
            press(OMK_KEY_UP,0);CHECK(style.ws_sector==11);press(OMK_KEY_DOWN,0);
        }else{                              /* R5-15: Detail's shapes skipped while their effect is off */
            struct recipe v;ws_value(&wsd,&v);
            for(int i=0;i<n;i++){if((t==WT_DETAIL||t==WT_FX) && ws_ctl_hidden(c,i,&v))continue;CHECK(style.ws_ctl[t]==i);press(OMK_KEY_DOWN,0);}
        }
        CHECK(style.ws_ctl[t]==0 && style.ws_sector==0 && !wsd.dirty);
        go_left();CHECK(!style.ws_focus && style.ws_tool==t);
        press(OMK_KEY_DOWN,0);
    }
    CHECK(style.ws_tool==WT_BASE && !wsd.dirty && !writes && !queued);
    /* The dial shortcut: Down to Colour, a dial enters it on its first control (the colour) */
    rail_to(WT_COLOUR);press(OMK_KEY_DIAL_FRONT,1);CHECK(style.ws_focus && style.see_through && style.ws_sector==0 && !wsd.dirty);to_panel();
    press(OMK_KEY_DOWN,0);CHECK(style.ws_sector==1);press(OMK_KEY_UP,0);CHECK(style.ws_sector==0);
    press(OMK_KEY_DIAL_REAR,1);CHECK(style.ws_ctl[WT_COLOUR]==1);   /* Saturation */
    press(OMK_KEY_DIAL_REAR,-2);CHECK(style.ws_ctl[WT_COLOUR]==2);press(OMK_KEY_DIAL_REAR,2);CHECK(style.ws_ctl[WT_COLOUR]==1);
    press(OMK_KEY_DIAL_FRONT,-3);
    struct recipe now;ws_value(&wsd,&now);int expected=now.look.sat[0];
    CHECK(expected==(looks[0].sat[0]-3<-5?-5:looks[0].sat[0]-3) && wsd.dirty);
    snapshot("ws-colour-edit");
    /* Frames of split tone and tone moved from where they started (the dim markers), then everything put back */
    go_left();rail_to(WT_SPLIT);CHECK(style.ws_tool==WT_SPLIT);press(OMK_KEY_RIGHT,0);to_panel();
    press(OMK_KEY_DIAL_FRONT,7);press(OMK_KEY_DIAL_REAR,3);snapshot("ws-split-graded");
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,1);snapshot("ws-split-graded-hi");
    go_left();snapshot("ws-split-graded-nav");
    rail_to(WT_TONE);CHECK(style.ws_tool==WT_TONE);press(OMK_KEY_RIGHT,0);to_panel();
    press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,2);snapshot("ws-tone-moved");
    go_left();snapshot("ws-tone-moved-nav");press(OMK_KEY_RIGHT,0);to_panel();hold_ok();
    /* R5-39: no Points row (owner: not understood) - the freeform curve is not edited in Studio */
    go_left();rail_to(WT_SPLIT);press(OMK_KEY_RIGHT,0);to_panel();
    CHECK(style.ws_tool==WT_SPLIT && style.ws_ctl[WT_SPLIT]==2);hold_ok();
    press(OMK_KEY_UP,0);press(OMK_KEY_UP,0);hold_ok();
    for(int p=WP_TINT;p<WP_COUNT;p++)CHECK(!wsd.adj[p]);
    go_left();rail_to(WT_COLOUR);press(OMK_KEY_RIGHT,0);to_panel();
    CHECK(style.ws_tool==WT_COLOUR && style.ws_focus && style.ws_ctl[WT_COLOUR]==1);
    /* White balance: Mode, Kelvin (only in Kelvin mode), Fine tune: there the front dial is amber - blue, the rear green -
       magenta, INFO resets both */
    go_left();rail_to(WT_WB);CHECK(style.ws_tool==WT_WB);press(OMK_KEY_RIGHT,0);to_panel();
    {struct recipe w0,w1;ws_value(&wsd,&w0);
     CHECK(w0.x[RX_WB]==RXW_DAYLIGHT && style.ws_ctl[WT_WB]==0);   /* a look: Daylight (owner, round 12) */
     press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,3);CHECK(!wsd.adj[WP_KELVIN]);  /* Kelvin: not in Kelvin mode */
     CHECK(!strcmp(style.message?style.message:"",""));
     snapshot("ws-wb-kelvin-off");
     press(OMK_KEY_DOWN,0);CHECK(style.ws_ctl[WT_WB]==2);
     press(OMK_KEY_DIAL_FRONT,2);press(OMK_KEY_DIAL_REAR,-1);ws_value(&wsd,&w1);
     CHECK(w1.look.wb_ab==(w0.look.wb_ab+2>7?7:w0.look.wb_ab+2) && w1.look.wb_gm==(w0.look.wb_gm-1<-7?-7:w0.look.wb_gm-1));
     snapshot("ws-wb-sliders");
     hold_ok();CHECK(!wsd.adj[WP_AB] && !wsd.adj[WP_GM]);
     press(OMK_KEY_UP,0);press(OMK_KEY_UP,0);press(OMK_KEY_DIAL_REAR,9);ws_value(&wsd,&w1);
     CHECK(w1.x[RX_WB]==RXW_KELVIN && wsd.adj[WP_WBMODE]==RXW_KELVIN+1);
     press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,2);press(OMK_KEY_DIAL_REAR,-1);ws_value(&wsd,&w1);
     CHECK(w1.x[RX_KELVIN]==-2 && rx_kelvin(w1.x[RX_KELVIN])==5000);
     snapshot("ws-wb-kelvin");
     go_left();snapshot("ws-wb-kelvin-nav");press(OMK_KEY_RIGHT,0);to_panel();
     CHECK(style.ws_ctl[WT_WB]==1);press(OMK_KEY_INFO,0);snapshot("see-through-wb");press(OMK_KEY_INFO,0);
     hold_ok();press(OMK_KEY_UP,0);hold_ok();
     CHECK(!wsd.adj[WP_WBMODE] && !wsd.adj[WP_KELVIN]);}
    go_left();rail_to(WT_COLOUR);press(OMK_KEY_RIGHT,0);to_panel();
    CHECK(style.ws_tool==WT_COLOUR && style.ws_focus && style.ws_ctl[WT_COLOUR]==1);
    CHECK(!writes && !queued);
    /* Reset (INFO's sheet from the tools, round 14): this tool, every change; INFO closes it, nothing changed */
    go_left();reset_sheet();
    CHECK(style.sheet==SH_WSMORE && style.sheet_rows[0]==SR_RESET_TOOL && style.sheet_rows[2]==SR_DISCARD);
    CHECK(!strcmp(style.reset_label,"Reset HSL"));snapshot("sheet-reset");
    press(OMK_KEY_INFO,0);CHECK(style.sheet==SH_NONE && style.page==ST_WORKSPACE && wsd.dirty && !writes && !queued);
    {   /* Reset Colour: every colour back, the other tools kept */
        struct recipe before,after;ws_value(&wsd,&before);struct ws_draft keep=wsd;
        reset_sheet();press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
        ws_value(&wsd,&after);
        for(int j=0;j<12;j++)CHECK(!wsd.adj[WP_HUE+j] && !wsd.adj[WP_SAT+j] && !wsd.adj[WP_LIGHT+j]);
        CHECK(!strcmp(style.message,"Reset") && !writes && !queued);
        (void)before;(void)after;
        wsd=keep;                           /* back to the draft the rest of the flow expects */
        CHECK(style.page==ST_WORKSPACE && !style.ws_focus && wsd.dirty);
    }
    /* More in the workspace: Save as new names it from the base; MENU on the name returns to the draft */
    press(OMK_KEY_INFO,0);
    CHECK(style.sheet==SH_WSMORE && style.sheet_n==4 && style.sheet_rows[1]==SR_SAVEAS && style.sheet_rows[2]==SR_DISCARD);
    CHECK(style.sheet_rows[3]==SR_PASTE && !strcmp(style.paste_label,"Paste HSL from"));
    snapshot("sheet-wsmore");
    sheet_to(SR_SAVEAS);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
    CHECK(style.page==ST_NAME && !style.renaming && !strncmp(draft_name,"Portra 01   ",LOOK_NAME));snapshot("name");
    press(OMK_KEY_MENU,0);press(OMK_KEY_MENU_UP,0);CHECK(style.page==ST_WORKSPACE && wsd.dirty && !queued);
    {   /* Paste from: the Colour tool's settings from another recipe; the other tools stay as they are */
        struct recipe before,after,src;
        ws_value(&wsd,&before);
        press(OMK_KEY_INFO,0);sheet_to(SR_PASTE);press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
        CHECK(style.sheet==SH_PASTE && style.sheet_n==1 && paste_src>=0 && paste_src!=wsd.src);
        press(OMK_KEY_DOWN,0);press(OMK_KEY_DIAL_FRONT,-1);press(OMK_KEY_DOWN,0);
        int from=paste_src;
        snapshot("sheet-paste");
        press(OMK_KEY_OK,0);press(OMK_KEY_OK_UP,0);
        CHECK(style.sheet==SH_NONE && style.page==ST_WORKSPACE && !writes && !queued);
        resolve(from,&src);ws_value(&wsd,&after);
        for(int p=0;p<WP_COUNT;p++)
            CHECK(ws_get(&after,p)==(p<=WP_LIGHT+11?ws_get(&src,p):ws_get(&before,p)));
        CHECK(ws_paste(&wsd,WT_COLOUR,&src)==0 && ws_paste(&wsd,WT_BASE,&src)==0);
        for(int p=0;p<WP_COUNT;p++)wsd.adj[p]=0;   /* back to the draft the rest of the flow expects */
        for(int p=0;p<WP_COUNT;p++)ws_set(&wsd,p,ws_get(&before,p));
    }
    /* Save new and apply, a write that fails: the profile is written in this press, the draft is kept */
    CHECK(!strcmp(style.ws_ok,"Done"));
    ws_value(&wsd,&now);
    short_write=1;press(OMK_KEY_OK,0);
    CHECK(writes==1 && !visit && last_sat==expected && queued && stepped[0]==0 && studio_apply_job);
    flush_job();short_write=0;press(OMK_KEY_OK_UP,0);
    static u8 tables[OMK_ISPB_SIZE];static s16 adjustments[3][256];static u16 tone_nodes[256];
    block=tables;deltas=adjustments;tone=tone_nodes;shown=OMK_PROF_COLOR(1);
    step(NULL);CHECK(own[0].on && publications==1 && dirty && !studio_apply_job && !held[0].index);
    CHECK(!memcmp(own[0].v,now.v,EV_COUNT));
    step(NULL);CHECK(publications==2 && !dirty && prof[0].hue[0]==now.v[EV_HUE]);
    CHECK(press(OMK_KEY_INFO,0) && style.page==ST_WORKSPACE && !strcmp(style.message,"Not saved"));
    CHECK(wsd.dirty && !library.count && style.ws_tool==WT_COLOUR && nlooks==4);
    snapshot("ws-unsaved");
    /* Again with the card free (R5-16): an edit of card look 0 is saved under its name, standing in for it; the
     * profile then holds it */
    press(OMK_KEY_OK,0);CHECK(writes==2 && !visit && queued);
    flush_job();press(OMK_KEY_OK_UP,0);
    CHECK(archive_job==2);                  /* collected after the core task's apply */
    step(NULL);CHECK(held[0].index==0);
    CHECK(press(OMK_KEY_INFO,0) && style.page==ST_LIBRARY && !wsd.dirty);
    CHECK(nlooks==5 && view.cursor==4 && library.count==1 && stepped[0]==5 && held[0].index==5 && writes==2);
    struct studio_archive restored;
    CHECK(studio_read(api,NULL,library.bank,&restored) && restored.count==1);
    CHECK(!strcmp(restored.copies[0].look.name,shelf_names[0]) && !memcmp(restored.copies[0].values,now.v,EV_COUNT));
    CHECK(restored.copies[0].origin==1 && !strcmp(restored.copies[0].origin_name,shelf_names[0]));
    CHECK(origin_of(4)==1 && stand_in(0)==4);
    press(OMK_KEY_INFO,0);press(OMK_KEY_MENU,0);CHECK(style.page==ST_LIBRARY && writes==2);
    press(OMK_KEY_MENU,0);CHECK(!visit && writes==2);
    capture("STUDY2A.DAT",files[1].data,files[1].len);
    capture("STUDY2B.DAT",files[2].data,files[2].len);
    files[1].data[0]^=1;CHECK(studio_read(api,NULL,library.bank,&restored) && !restored.count && stars_of(&restored)==1);
    card_management();
    actions_flow();
    mono_flow();
    list_flow();
    entry_flow();
    camera_flow();
    cc_flow();
    curve_flow();
    base_flow();
    custom_flow();
    late_flow();
    autosave_flow();
    keys_flow();
    r515_flow();
    switch_matrix();
    {   /* R5-9 experiment: [CADCOLOR] cc_mono = red renders Color Creator as monochrome (the matrix's grey rows) */
        cc_mono=3;use_look(CC_SLOT);
        CHECK(cc_home && prof[CC_SLOT].mono_on && prof[CC_SLOT].mono_filter==3 && prof[CC_SLOT].mono_level==2);
        use_look(0);CHECK(!prof[0].mono_on);
        cc_mono=-1;
    }
    {   /* R5-9: [CADCOLOR] mono_home = cc - a Monochrome recipe applied to Color Creator: its look and effects as the
           recipe's, the filter and toning as Studio's tables; kept in CURRENT.DAT; a colour apply puts colour back */
        omk_ev_pm_key d;struct cm_state st;
        int n0=selects;
        memset(&d,0,sizeof(d));
        mono_cc=1;
        current_profile=OMK_PROF_COLOR(1);cc_stored=0;
        CHECK(press(OMK_KEY_INFO,0) && visit);
        mono.page=MP_LIBRARY;mono.cursor=1;     /* Red Filter: filter 3, level 2, Contrast +1 */
        struct mono_look sepia=mono_presets[1];sepia.v[MC_TONING]=1;sepia.v[MC_GRAIN]=2;sepia.v[MC_SHADING]=-2;
        CHECK(mono_to_cc(&sepia,"Red Sepia")==0 && selects==n0+1 && selected==OMK_PROF_CC);
        mono_end();
        while(studio_apply_job)step(NULL);
        CHECK(mono_of[CC_SLOT].on && mono_of[CC_SLOT].filter==3 && mono_of[CC_SLOT].level==2 && mono_of[CC_SLOT].toning==1);
        CHECK(prof[CC_SLOT].mono_on && prof[CC_SLOT].mono_filter==3 && prof[CC_SLOT].tints[0]==1 && prof[CC_SLOT].tints[1]==3);
        CHECK(own[CC_SLOT].on && own_x[CC_SLOT][RX_GRAIN]==2 && own_x[CC_SLOT][RX_SHADING]==-2 && !held[CC_SLOT].index &&
              !strncmp(held[CC_SLOT].name,"Red Sepia",9));
        CHECK(last_fx.grain==2 && last_fx.shading==-2);
        /* CURRENT.DAT: the mono comes back after a power-off */
        state_get(CC_SLOT,&st);mono_of[CC_SLOT].on=0;use_look(CC_SLOT);CHECK(!prof[CC_SLOT].mono_on);
        state_put(&st);CHECK(mono_of[CC_SLOT].on && prof[CC_SLOT].mono_on && prof[CC_SLOT].mono_filter==3);
        /* a colour recipe through the workspace's apply: colour again */
        {struct recipe r;neutral(&r);strcpy(r.look.name,"Colour");
         if(visit){cad->visit_end(NULL,visit);visit=0;}
         CHECK(press(OMK_KEY_INFO,0) && visit);
         CHECK(apply_recipe(CC_SLOT,&r,-1,"Colour")==0);
         while(studio_apply_job)step(NULL);
         CHECK(!mono_of[CC_SLOT].on && !prof[CC_SLOT].mono_on);
         shelf_over(visit,0,0);}
        /* a mono draft's tone live on Color Creator (cc_values) while a mono tool shows Live View; back on leaving */
        {   int mp=mono_preview_on;
            current_profile=OMK_PROF_NONE;cc_stored=1;
            CHECK(press(OMK_KEY_INFO,0) && visit);
            mono_visit=1;mono.page=MP_EDITOR;mono.live=1;mono_preview_on=1;
            mono.draft=mono_presets[1];mono.draft.v[MC_CONTRAST]=2;mono.draft.v[MC_HIGH]=-3;
            preview_follow();
            CHECK(style.cc_live && style.mono_preview);
            mono.live=0;preview_follow();
            CHECK(!style.cc_live);
            mono_visit=0;mono.page=MP_LIBRARY;mono_preview_on=mp;
            shelf_over(visit,0,0);}
        (void)d;mono_cc=0;
    }
    {   /* R5-3: a look's own WB from LOOKS.BIN bytes 39-40 (mode + 1, Kelvin step), else Daylight; a bad one Daylight */
        struct recipe r;
        signed char keep[2]={look_wb[1][0],look_wb[1][1]};
        resolve(1,&r);CHECK(r.x[RX_WB]==RXW_DAYLIGHT);
        look_wb[1][0]=1+RXW_KELVIN;look_wb[1][1]=-15;resolve(1,&r);
        CHECK(r.x[RX_WB]==RXW_KELVIN && r.x[RX_KELVIN]==-15 && rx_kelvin(-15)==3200);
        look_wb[1][0]=1+RXW_CAMERA;resolve(1,&r);CHECK(r.x[RX_WB]==RXW_CAMERA);
        look_wb[1][0]=1+RXW_KELVIN;look_wb[1][1]=40;resolve(1,&r);CHECK(r.x[RX_WB]==RXW_DAYLIGHT);
        look_wb[1][0]=9;resolve(1,&r);CHECK(r.x[RX_WB]==RXW_DAYLIGHT);
        look_wb[1][0]=keep[0];look_wb[1][1]=keep[1];
    }
    studio_off_flow();
    stills_ready_flow();
    /* Optional reverse interoperability check. Read a browser-authored seed
       beside its base bank, using the production camera archive reader. */
    const char *seed_dir=getenv("STUDIO_SEED_TEST_DIR");
    if(seed_dir){
        const char *paths[]={"STUDIO.BIN","STUDY2B.DAT"};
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
        CHECK(restored.count>0 && restored.generation==1);
    }
    free(frame);free(looks);
    if(failed)return 1;
    puts("ok");return 0;
}
