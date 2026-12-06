#include "studioui.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/editor.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/draw.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/display.h"

/* Spec §8.1 colour tokens (tools/profile-studio/design/STUDIO-UX-SPEC.md). Gold only means: where the D-pad acts, what
 * is applied or unsaved, the focused value and what OK does */
#define T_BG 0x12100cu
#define T_SURFACE 0x1c1913u
#define T_RAISED 0x2a251cu
#define T_LINE 0x3b352au
#define T_CREAM 0xf3eddbu
#define T_MUTED 0xa99f8bu
#define T_DIM 0x6f6757u
#define T_GOLD 0xe2b866u
#define T_INK 0x14110du
#define T_ALERT 0xe8876au
#define rgba(c) ((c)<<8|255u)
int display_advance(int cap,const char *s);
static void label(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    display_type(d,x,y,cap,width,0,rgba(colour),s);
}
/* Right-aligned at x; squeezed into width like label. Returns the width drawn */
static int label_right(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    int w=display_advance(cap,s);
    if(w>width)w=width;
    display_type(d,x-w,y,cap,width,0,rgba(colour),s);
    return w;
}
/* Path signs: one filled record each, in screen pixels (y down) */
static void sign(struct display_list *d,const int *p,unsigned n,unsigned colour)
{
    unsigned char ops[12];short xy[22];
    if(n>10)n=10;
    for(unsigned i=0;i<n;i++){ops[i]=i?4:2;xy[2*i]=(short)(4*p[2*i]);xy[2*i+1]=(short)(4*((int)d->height-p[2*i+1]));}
    ops[n]=0;
    display_path(d,ops,xy,n+1,n,rgba(colour),0);
}
static void st_dot(struct display_list *d,int x,int y,int r,unsigned colour){shelf_oval(d,x-r,y-r,2*r,2*r,colour);}
/* A chevron (> or <) as a filled outline, centred on x, y */
static void st_chevron(struct display_list *d,int x,int y,int s,int left,unsigned colour)
{
    int k=left?-1:1,a=x-k*s/2,b=x+k*s/2,t=2*k;
    int p[]={a,y-s,b,y,a,y+s,a-t,y+s,b-t,y,a-t,y-s};
    if(left){for(int i=0;i<3;i++){int u=p[2*i],v=p[2*i+1];p[2*i]=p[10-2*i];p[2*i+1]=p[11-2*i];p[10-2*i]=u;p[11-2*i]=v;}}
    sign(d,p,6,colour);
}
/* A triangle pointing 0 up, 1 right, 2 down, 3 left */
static void st_tri(struct display_list *d,int x,int y,int s,int dir,unsigned colour)
{
    int h=s*7/10,p[6];
    if(dir==0){int q[]={x,y-s,x+s,y+h,x-s,y+h};for(int i=0;i<6;i++)p[i]=q[i];}
    else if(dir==2){int q[]={x,y+s,x-s,y-h,x+s,y-h};for(int i=0;i<6;i++)p[i]=q[i];}
    else if(dir==1){int q[]={x+s,y,x-h,y+s,x-h,y-s};for(int i=0;i<6;i++)p[i]=q[i];}
    else {int q[]={x-s,y,x+h,y-s,x+h,y+s};for(int i=0;i<6;i++)p[i]=q[i];}
    sign(d,p,3,colour);
}
/* A five-pointed star of radius r */
static void st_star(struct display_list *d,int x,int y,int r,unsigned colour)
{
    static const signed char unit[20]={0,-100,26,-36,95,-31,42,14,59,81,0,45,-59,81,-42,14,-95,-31,-26,-36};
    int p[20];
    for(int i=0;i<20;i++)p[i]=(i&1?y:x)+unit[i]*r/100;
    sign(d,p,10,colour);
}
/* A small film can, h high, in the look's jacket colour: the identity mark beside a name */
static void st_can(struct display_list *d,int x,int y,int h,unsigned jacket)
{
    int w=h*66/100;
    shelf_box(d,x+w/4,y,w/2,h*12/100,1,0x77705fu);
    shelf_box(d,x,y+h/10,w,h*9/10,3,0xd9d2bfu);
    shelf_box(d,x,y+h*18/100,w,h/5,0,jacket);
    shelf_box(d,x,y+h*74/100,w,h*18/100,0,jacket);
}
/* A section label (FAVOURITES, FRONT): muted, small */
static void st_section(struct display_list *d,int x,int y,const char *s){label(d,x,y,10,240,T_MUTED,s);}
/* A list row 38 px high from y: the raised fill when selected, the 3 px gold bar when it also has focus. The name at
 * cap 16 (15 for commands), the value right-aligned, and a chevron when the row opens something */
enum { ROW_SELECTED=1, ROW_FOCUS=2, ROW_OPENS=4, ROW_ALERT=8, ROW_OFF=16 };
static void st_row(struct display_list *d,int x,int y,int w,int flags,const char *name,const char *value)
{
    int on=flags&ROW_SELECTED;
    if(on)shelf_box(d,x,y+2,w,34,5,T_RAISED);
    if(on&&(flags&ROW_FOCUS))shelf_box(d,x,y+2,3,34,1,T_GOLD);
    unsigned c=flags&ROW_OFF?T_DIM:flags&ROW_ALERT?T_ALERT:on?T_CREAM:T_MUTED;
    int right=x+w-(flags&ROW_OPENS?30:14);
    if(flags&ROW_OPENS)st_chevron(d,x+w-16,y+20,5,0,on?T_CREAM:T_MUTED);
    int vw=value&&*value?label_right(d,right,y+25,14,w/2-14,flags&ROW_OFF?T_DIM:on&&(flags&ROW_FOCUS)?T_GOLD:T_CREAM,value)+12:0;
    label(d,x+16,y+26,15,right-vw-x-16,c,name);
}
/* A sheet: the frame centred on the screen with its title; returns the y of its first row (rows by st_row, 38 apart) */
static int st_sheet(struct display_list *d,int rows,int alert,const char *title,const char *body)
{
    int w=420,h=64+(body?28:0)+38*rows,x=360-w/2,y=240-h/2;
    if(y<60)y=60;
    shelf_box(d,x-2,y-2,w+4,h+4,11,alert?T_ALERT:T_LINE);
    shelf_box(d,x,y,w,h,10,T_SURFACE);
    label(d,x+22,y+36,17,w-44,alert?T_ALERT:T_CREAM,title);
    if(body)label(d,x+22,y+62,13,w-44,T_MUTED,body);
    return y+52+(body?28:0);
}
/* Key hints: at most three, on one line at baseline 458, in the order OK, D-pad, INFO. A key is text, or one of the
 * D-pad signs; the first action (what OK does) is gold */
#define K_UD "\x01"
#define K_LR "\x02"
#define K_RIGHT "\x03"
#define K_LEFT "\x04"
struct st_hint { const char *key, *action; };
static void st_hints(struct display_list *d,const struct st_hint *h,int n)
{
    int x=28;
    if(n>3)n=3;
    for(int i=0;i<n;i++){
        const char *k=h[i].key;int w;
        if(k[0]>=1&&k[0]<=4&&!k[1]){
            w=k[0]<=2?36:22;
            shelf_box(d,x,443,w,20,4,T_LINE);
            if(k[0]==1){st_tri(d,x+11,453,4,0,T_CREAM);st_tri(d,x+25,453,4,2,T_CREAM);}
            else if(k[0]==2){st_tri(d,x+11,453,4,3,T_CREAM);st_tri(d,x+25,453,4,1,T_CREAM);}
            else st_tri(d,x+11,453,5,k[0]==3?1:3,T_CREAM);
        }else{
            w=display_advance(10,k)+12;
            shelf_box(d,x,443,w,20,4,T_LINE);
            display_type(d,x+w/2,457,10,w,1,rgba(T_CREAM),k);
        }
        x+=w+8;
        int aw=display_advance(13,h[i].action);
        label(d,x,457,13,200,i?T_MUTED:T_GOLD,h[i].action);
        x+=(aw>200?200:aw)+24;
    }
}
/* The header: CADUCEUS, the page on the right, the divider */
static void st_header(struct display_list *d,const char *right,unsigned colour)
{
    label(d,28,32,12,120,T_GOLD,"CADUCEUS");
    if(right)label_right(d,692,32,13,300,colour,right);
    shelf_box(d,28,46,664,1,0,T_LINE);
}
static const char *const pages[ST_TOOLS]={"Hue","Lightness","Colour mix","Shadow tint","Midtone tint","Highlight tint","Tint balance","Black / white","Sharpness","Saturation","Tone curve","Contrast","White balance"};
static const char *const front[ST_TOOLS]={"Hue","Lightness","Hue","Colour","Colour","Colour","Balance","Black point","Sharpness","Saturation","Value","Contrast","Amber / blue"};
static const char *const rear[ST_TOOLS]={"Hue","Lightness","Strength","Strength","Strength","Strength","Balance","White point","Sharpness","Saturation","Value","Contrast","Green / magenta"};

/* Draw one instrument on the left. The editor emits 256-square quarter-pixel geometry. */
static void instrument_path(void *ctx,const unsigned char *ops,const short *xy,unsigned ns,
                            unsigned np,unsigned colour,unsigned width)
{
    static short points[640];
    if (np>320) { ((struct display_list *)ctx)->failed=1; return; }
    for (unsigned i=0;i<np;i++) {
        points[2*i]=4*36+xy[2*i]*5/4;
        points[2*i+1]=4*94+xy[2*i+1]*5/4;
    }
    display_path(ctx,ops,points,ns,np,colour,width*5/4);
}
static void instrument_text(void *ctx,int x,int y,int cap,unsigned colour,const char *s)
{
    display_type(ctx,36+5*x/4,66+5*y/4,5*cap/4,324-5*x/4,0,colour,s);
}
#define HINTS(...) do{const struct st_hint h_[]={__VA_ARGS__};st_hints(&d,h_,(int)(sizeof h_/sizeof h_[0]));}while(0)
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *v,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *s,const struct edit *e)
{
    if (!v->open || v->count<1 || v->cursor<0 || v->cursor>=v->count) return 0;
    struct display_list d;
    display_begin_full(&d,buf,cap);
    shelf_box(&d,0,0,720,480,0,T_BG);
    char cp[]="Colour 1", mp[]="Mono 1"; cp[7]+=(char)v->slot; mp[5]+=(char)v->slot;
    st_header(&d,s->mono?mp:s->no_dest?"No profile":cp,s->no_dest?T_MUTED:T_CREAM);
    label(&d,150,32,13,260,T_MUTED,s->page==ST_LIBRARY?(s->mono?"Mono library":"Library"):
          s->page==ST_MANAGE||s->page==ST_CONFIRM||s->renaming?"Actions":
          s->page==ST_MIX_PICK||s->page==ST_MIX?"Mix recipes":s->page==ST_DEST?"Apply to":
          s->page==ST_NAME?"Name":"Recipe editor");
    struct shelf_look look;
    int shown=s->page==ST_MIX_PICK||s->page==ST_MIX?s->mix_b:v->cursor;
    if(shown<0||shown>=v->count)shown=v->cursor;
    for(int i=0;i<=SHELF_NAME;i++)look.name[i]=names[shown][i];
    look.colour=s->mono?0x8e8f88u:shelf_jacket(look.name);
    int side=s->page==ST_LIBRARY || s->page==ST_MANAGE || s->page==ST_CONFIRM || s->page==ST_MIX_PICK ||
             s->page==ST_MIX || s->page==ST_DEST;
    if(side){
        st_can(&d,28,66,52,look.colour);
        label(&d,72,104,21,240,T_CREAM,look.name);
        if(s->starred)st_star(&d,40,148,8,T_GOLD);
        label(&d,s->starred?56:28,154,13,260,T_MUTED,s->mono?(s->is_copy?"Your mono recipe":"Built-in, monochrome"):
              s->is_copy?"Your recipe":"Built-in");
        shelf_box(&d,330,60,1,370,0,T_LINE);
    }
    if(s->page==ST_MANAGE){
        static const char *const choices[SC_COUNT]={"Edit","Edit as new copy","Mix with...","Rename",
                                                    "Delete","New neutral recipe","Capture Colour 1"};
        char capture[]="Capture Colour 1";capture[15]+=(char)v->slot;
        for(int i=0;i<s->nchoices && i<SC_COUNT;i++){
            int c=s->choices[i];
            st_row(&d,352,64+38*i,340,(i==s->choice?ROW_SELECTED|ROW_FOCUS:0)|(c==SC_DELETE?ROW_ALERT:0),
                   c==SC_CAPTURE?capture:c>=0&&c<SC_COUNT?choices[c]:"",0);
        }
        label(&d,28,420,13,300,s->message?T_GOLD:T_MUTED,s->message?s->message:"Applied looks keep their settings");
        HINTS({"OK","Select"},{K_UD,"Choose"});
    }else if(s->page==ST_DEST){
        st_section(&d,368,84,"APPLY TO");
        for(int i=0;i<3;i++){
            char row[]="Colour Profile 1";row[15]+=(char)i;
            st_row(&d,352,96+38*i,340,i==s->dest?ROW_SELECTED|ROW_FOCUS:0,row,0);
        }
        label(&d,368,250,13,320,T_MUTED,"The camera changes to that profile");
        label(&d,368,272,13,320,T_MUTED,"and the recipe is applied to it.");
        label(&d,28,420,13,300,s->message?T_GOLD:T_MUTED,s->message?s->message:"Its own settings are replaced");
        HINTS({"OK","Apply"},{K_UD,"Choose"});
    }else if(s->page==ST_MIX_PICK || s->page==ST_MIX){
        int a=s->mix_a>=0&&s->mix_a<v->count?s->mix_a:v->cursor;
        st_section(&d,368,84,s->page==ST_MIX_PICK?"MIX: CHOOSE RECIPE B":"MIX: B'S SHARE");
        label(&d,368,118,13,30,T_MUTED,"A");label(&d,396,118,16,290,T_CREAM,names[a]);
        label(&d,368,148,13,30,T_MUTED,"B");label(&d,396,148,16,290,T_CREAM,names[shown]);
        if(s->page==ST_MIX_PICK){
            label(&d,368,198,13,320,T_MUTED,"A new copy: A blended towards B.");
            label(&d,368,222,13,320,T_MUTED,"Your recipes and built-in looks");
            label(&d,368,246,13,320,T_MUTED,"stay as they are.");
            label(&d,28,420,13,300,s->message?T_GOLD:T_MUTED,s->message?s->message:"Dial to choose B");
            HINTS({"OK","Next"},{"DIAL","Choose B"});
        }else{
            int w=s->mix_share<0?0:s->mix_share>100?100:s->mix_share;
            char pct[]="B 100 %";
            pct[2]=w==100?'1':' ';pct[3]=w>=10?(char)('0'+w/10%10):' ';pct[4]=(char)('0'+w%10);
            label(&d,368,196,21,200,T_GOLD,pct);
            shelf_box(&d,368,210,300,10,4,T_LINE);
            if(w)shelf_box(&d,368,210,300*w/100<8?8:300*w/100,10,4,T_GOLD);
            for(int i=0;i<3;i++)label(&d,368,256+24*i,13,320,T_MUTED,s->mix_text[i]);
            label(&d,28,420,13,300,s->message?T_GOLD:T_MUTED,s->message?s->message:"0 % is A, 100 % is B exactly");
            HINTS({"OK","Inspect"},{K_LR,"10 %"},{"INFO","50 %"});
        }
    }else if(s->page==ST_CONFIRM){
        int y=st_sheet(&d,2,1,"Delete this saved copy?","A profile using it keeps its settings.");
        st_row(&d,160,y,400,0,"Keep (MENU)",0);
        st_row(&d,160,y+38,400,ROW_SELECTED|ROW_FOCUS|ROW_ALERT,"Delete",0);
        if(s->message)label(&d,28,420,13,300,T_GOLD,s->message);
        HINTS({"OK","Delete"},{"MENU","Keep"});
    }else if(s->page==ST_LIBRARY){
        char position[]="01 / 10";
        position[0]='0'+(v->cursor+1)/10; position[1]='0'+(v->cursor+1)%10;
        position[5]='0'+v->count/10; position[6]='0'+v->count%10;
        label(&d,28,200,13,95,T_MUTED,position);
        st_section(&d,368,84,s->applied_gone?"APPLIED (DELETED COPY)":"APPLIED");
        st_dot(&d,374,107,4,T_GOLD);
        label(&d,388,112,16,300,T_CREAM,applied);
        if(s->message)label(&d,368,170,13,320,T_GOLD,s->message);
        else if(s->summary)label(&d,368,170,13,320,T_MUTED,s->summary);
        HINTS({"OK",s->no_dest?"Apply to":"Apply"},{K_UD,"Favourite"},
              {"INFO",s->mono&&!s->is_copy?"Edit copy":s->mono?"Manage":"Actions"});
    }else if(s->page==ST_EDITOR && s->mono && s->mono_draft){
        for(int i=0;i<MC_COUNT;i++){
            char number[8];
            st_row(&d,28,54+36*i,330,i==s->mono_row?ROW_SELECTED|ROW_FOCUS:0,mono_label(i),
                   mono_text(i,s->mono_draft->v[i],number));
        }
        char number[8];
        shelf_box(&d,372,60,1,370,0,T_LINE);
        st_section(&d,392,90,"MONO COPY");
        label(&d,392,130,21,290,T_CREAM,mono_label(s->mono_row));
        label(&d,392,176,21,290,T_GOLD,mono_text(s->mono_row,s->mono_draft->v[s->mono_row],number));
        label(&d,392,230,13,290,T_MUTED,"Native Monochrome Profile");
        label(&d,392,252,13,290,T_MUTED,"setting, written on Apply");
        HINTS({"OK","Name copy"},{K_UD,"Setting"},{"INFO","Reset"});
    }else if(s->page==ST_EDITOR){
        struct editor_canvas canvas={&d,instrument_path,instrument_text};
        if(s->tool<EP_COUNT)edit_instrument(e,&canvas);
        else {
            struct editor_scene scene={0};
            if(s->tool==ST_SAT){
                scene.kind=EDIT_WHEEL;scene.selected=e->lane;
                for(int j=0;j<12;j++)scene.wheel[j]=s->draft.sat[j];
            }else if(s->tool==ST_CONTRAST){scene.kind=EDIT_CONTRAST;scene.value=s->draft.contrast;}
            else if(s->tool==ST_WB){scene.kind=EDIT_WB;scene.ab=s->draft.wb_ab;scene.gm=s->draft.wb_gm;}
            else {
                scene.kind=EDIT_CURVE;
                int anchors[]={0,48+4*s->draft.shadows,96+4*s->draft.midtones,144+4*s->draft.highlights,192};
                for(int j=0;j<48;j++)scene.curve[j]=(anchors[j/12]*(12-j%12)+anchors[j/12+1]*(j%12))/12;
                scene.curve[48]=192;
            }
            editor_draw(&canvas,&scene);
        }
        shelf_box(&d,372,60,1,370,0,T_LINE);
        st_section(&d,392,90,s->editing>=0?"SAVED COPY":"NEW COPY");
        label(&d,392,130,21,290,T_CREAM,pages[s->tool]);
        st_section(&d,392,180,"FRONT DIAL"); label(&d,392,204,15,290,T_CREAM,front[s->tool]);
        st_section(&d,392,244,"REAR DIAL"); label(&d,392,268,15,290,T_CREAM,rear[s->tool]);
        if(s->tool==ST_TONE){
            const char *const band[]={"Shadows","Midtones","Highlights"};
            int value=e->lane==0?s->draft.shadows:e->lane==1?s->draft.midtones:s->draft.highlights;
            char number[]={value<0?'-':'+',(char)('0'+(value<0?-value:value)),0};
            st_row(&d,380,300,312,ROW_SELECTED|ROW_FOCUS,band[e->lane],number);
        }
        HINTS({"OK",s->editing>=0?"Save":"Name copy"},{K_UD,"Page"},{"INFO","Reset"});
    }else{
        label(&d,54,120,10,300,T_MUTED,s->renaming?"RENAME COPY":"SAVE NEW RECIPE");
        for(int i=0;i<12;i++){
            char ch[]={s->draft_name[i],0};int x=54+51*i;
            shelf_box(&d,x,145,45,60,5,i==s->letter?T_RAISED:T_SURFACE);
            if(i==s->letter)shelf_box(&d,x,201,45,4,1,T_GOLD);
            display_type(&d,x+22,188,24,38,1,rgba(T_CREAM),ch);
        }
        label(&d,54,260,15,600,s->message?T_GOLD:T_MUTED,s->message?s->message:"Turn a dial to choose a character");
        HINTS({"OK",s->renaming?"Rename":"Save copy"},{K_LR,"Position"});
    }
    return display_finish(&d);
}
