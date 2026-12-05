#include "studioui.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/editor.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/draw.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/display.h"

#define BASE 0x121712u
#define PAPER 0xf3eddbu
#define MUTED 0xb5bdafu
#define GOLD 0xedbd76u
#define LINE 0x455044u
#define rgba(c) ((c)<<8|255u)
static void label(struct display_list *d,int x,int y,int cap,int width,unsigned colour,const char *s)
{
    display_type(d,x,y,cap,width,0,rgba(colour),s);
}
static void hint(struct display_list *d,int x,int y,const char *key,const char *action)
{
    shelf_box(d,x,y-17,52,23,4,LINE);
    display_type(d,x+26,y,11,45,1,rgba(PAPER),key);
    label(d,x+60,y,12,110,MUTED,action);
}
static const char *const pages[ST_TOOLS]={"Hue","Lightness","Colour mix","Shadow tint","Highlight tint","Tint balance","Black / white","Sharpness","Saturation","Tone curve","Contrast","White balance"};
static const char *const front[ST_TOOLS]={"Hue","Lightness","Hue","Colour","Colour","Balance","Black point","Sharpness","Saturation","Value","Contrast","Amber / blue"};
static const char *const rear[ST_TOOLS]={"Hue","Lightness","Strength","Strength","Strength","Balance","White point","Sharpness","Saturation","Value","Contrast","Green / magenta"};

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
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *v,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *s,const struct edit *e)
{
    if (!v->open || v->count<1 || v->cursor<0 || v->cursor>=v->count) return 0;
    struct display_list d;
    display_begin_full(&d,buf,cap);
    shelf_box(&d,0,0,720,480,0,BASE);
    label(&d,36,34,15,160,GOLD,"CADUCEUS");
    label(&d,186,34,14,210,MUTED,s->page==ST_LIBRARY?(s->mono?"Mono library":"Profile library"):
          s->page==ST_MANAGE||s->page==ST_CONFIRM||s->renaming?"Manage copy":"Recipe editor");
    char cp[]="COLOUR 1", mp[]="MONO 1"; cp[7]+=(char)v->slot; mp[5]+=(char)v->slot;
    label(&d,529,34,12,100,PAPER,s->mono?mp:cp);
    shelf_box(&d,36,51,591,2,0,LINE);
    struct shelf_look look;
    for(int i=0;i<=SHELF_NAME;i++)look.name[i]=names[v->cursor][i];
    look.colour=s->mono?0x8e8f88u:shelf_jacket(look.name);
    if(s->page==ST_LIBRARY || s->page==ST_MANAGE || s->page==ST_CONFIRM){
        shelf_box(&d,36,75,253,291,8,0x222a22);
        shelf_oval(&d,70,317,187,21,0x141914);
        shelf_cassette(&d,83,92,122,0,&look,v->cursor);
    }
    if(s->page==ST_MANAGE){
        static const char *const choices[SC_COUNT]={"Edit as new copy","Rename","Delete from card"};
        label(&d,313,111,14,297,MUTED,"MANAGE SAVED COPY");
        label(&d,311,160,27,309,PAPER,look.name);
        for(int i=0;i<SC_COUNT;i++){
            int y=196+44*i,on=i==s->choice;
            shelf_box(&d,311,y,300,36,6,on?GOLD:LINE);
            label(&d,327,y+25,15,270,on?BASE:PAPER,choices[i]);
        }
        label(&d,313,362,14,297,GOLD,s->message?s->message:"Favourites and applied looks are kept");
        hint(&d,36,415,"UP/DN","Choose"); hint(&d,232,415,"OK","Select"); hint(&d,432,415,"MENU","Back");
    }else if(s->page==ST_CONFIRM){
        label(&d,313,111,14,297,GOLD,"DELETE SAVED COPY?");
        label(&d,311,182,40,309,PAPER,look.name);
        shelf_box(&d,313,206,300,3,0,look.colour);
        label(&d,313,249,14,297,MUTED,"Removed from this card's library.");
        label(&d,313,273,14,297,MUTED,"A profile using it keeps its");
        label(&d,313,297,14,297,MUTED,"settings until you apply another.");
        label(&d,313,345,14,297,GOLD,s->message?s->message:"This cannot be undone on the camera");
        hint(&d,36,415,"OK","Delete"); hint(&d,232,415,"MENU","Keep");
    }else if(s->page==ST_LIBRARY){
        char position[]="01 / 10";
        position[0]='0'+(v->cursor+1)/10; position[1]='0'+(v->cursor+1)%10;
        position[5]='0'+v->count/10; position[6]='0'+v->count%10;
        label(&d,312,111,15,95,GOLD,position);
        if(s->starred)label(&d,434,111,14,170,GOLD,"FAVOURITE");
        label(&d,311,182,40,309,PAPER,look.name);
        shelf_box(&d,313,206,300,3,0,look.colour);
        label(&d,313,249,14,297,MUTED,s->applied_gone?"Currently applied - deleted copy":"Currently applied");
        label(&d,313,281,20,296,PAPER,applied);
        if(s->message || !s->summary)label(&d,313,335,14,297,GOLD,s->message?s->message:"Dial to browse");
        else label(&d,313,335,13,297,MUTED,s->summary);
        hint(&d,36,415,"OK","Apply"); hint(&d,232,415,"INFO",s->is_copy?"Manage":"Edit copy"); hint(&d,432,415,"UP","Favourite");
        hint(&d,36,454,"MENU","Stock modes"); hint(&d,232,454,"DOWN","Next favourite");
    }else if(s->page==ST_EDITOR && s->mono && s->mono_draft){
        for(int i=0;i<MC_COUNT;i++){
            int y=74+30*i,on=i==s->mono_row;
            char number[8];
            if(on)shelf_box(&d,36,y,330,27,5,GOLD);
            label(&d,50,y+20,14,170,on?BASE:PAPER,mono_label(i));
            label(&d,226,y+20,14,130,on?BASE:GOLD,mono_text(i,s->mono_draft->v[i],number));
        }
        char number[8];
        label(&d,392,108,14,230,MUTED,"EDITING MONO COPY");
        label(&d,392,153,24,230,PAPER,mono_label(s->mono_row));
        label(&d,392,205,13,230,MUTED,"Setting");
        label(&d,392,244,26,230,GOLD,mono_text(s->mono_row,s->mono_draft->v[s->mono_row],number));
        label(&d,392,296,13,230,MUTED,"Native Monochrome Profile");
        label(&d,392,320,13,230,MUTED,"setting, written on Apply");
        hint(&d,36,415,"UP/DN","Setting"); hint(&d,230,415,"DIAL","Change"); hint(&d,432,415,"INFO","Reset");
        hint(&d,36,454,"OK","Name copy"); hint(&d,230,454,"MENU","Discard");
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
        label(&d,378,108,14,247,MUTED,"EDITING COPY");
        label(&d,378,153,27,247,PAPER,pages[s->tool]);
        label(&d,378,205,13,96,MUTED,"Front dial"); label(&d,378,238,21,245,GOLD,front[s->tool]);
        label(&d,378,285,13,96,MUTED,"Rear dial"); label(&d,378,318,21,245,GOLD,rear[s->tool]);
        if(s->tool==ST_TONE){
            const char *const band[]={"Shadows","Midtones","Highlights"};
            int value=e->lane==0?s->draft.shadows:e->lane==1?s->draft.midtones:s->draft.highlights;
            char number[]={value<0?'-':'+',(char)('0'+(value<0?-value:value)),0};
            label(&d,378,357,15,150,PAPER,band[e->lane]);label(&d,546,357,16,65,GOLD,number);
        }
        hint(&d,36,415,"UP/DN","Page"); hint(&d,230,415,"L / R","Channel"); hint(&d,432,415,"INFO","Reset");
        hint(&d,36,454,"OK","Name copy"); hint(&d,230,454,"MENU","Discard");
    }else{
        label(&d,54,120,17,300,MUTED,s->renaming?"RENAME COPY":"SAVE NEW RECIPE");
        for(int i=0;i<12;i++){
            char ch[]={s->draft_name[i],0};int x=54+47*i;
            shelf_box(&d,x,155,41,60,5,i==s->letter?GOLD:LINE);
            display_type(&d,x+20,198,24,36,1,rgba(i==s->letter?BASE:PAPER),ch);
        }
        label(&d,54,280,17,555,PAPER,s->message?s->message:"Turn a dial to choose a character");
        hint(&d,36,415,"L / R","Position"); hint(&d,232,415,"OK",s->renaming?"Rename":"Save copy"); hint(&d,432,415,"MENU","Back");
    }
    return display_finish(&d);
}
