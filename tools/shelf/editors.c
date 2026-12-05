/* Browser adapter for the portable editor gallery. Each draw receives one
 * resolved snapshot. The nine controls change example values in memory. */
#include "editor.h"

__attribute__((import_module("env"),import_name("path")))
void preview_path(const unsigned char *,const short *,unsigned,int,int);
__attribute__((import_module("env"),import_name("text")))
void preview_text(int,int,int,unsigned,const char *);

static void path(void *ctx,const unsigned char *ops,const short *points,
                 unsigned count,unsigned colour,unsigned width)
{
    (void)ctx;
    preview_path(ops,points,count,colour,width);
}
static void text(void *ctx,int x,int y,int size,unsigned colour,const char *str)
{
    (void)ctx;
    preview_text(x,y,size,colour,str);
}

void editor_preview(int example,int value)
{
    const struct editor_canvas canvas = {0,path,text};
    struct editor_scene s = {0};
    static const unsigned char bump[] = {0,1,2,5,8,12,16,20,24,27,30,31,32,31,30,27,24,20,16,12,8,5,2,1,0};
    switch (example) {
    case 0:
        s.kind=EDIT_WHEEL; s.selected=3; s.wheel[3]=value;
        break;
    case 1: case 2:
        s.kind=EDIT_CURVE; s.selected=example==2 ? 2 : 0;
        for (int i=0;i<49;i++) {
            int delta=i>=12 && i<=36 ? value*bump[i-12] : 0;
            int level=4*i+(delta>>3);
            s.curve[i]=level<0 ? 0 : level>192 ? 192 : level;
        }
        break;
    case 3:
        s.kind=EDIT_MIX; s.selected=1; s.mix_strength[1]=value;
        break;
    case 4:
        s.kind=EDIT_SPLIT; s.axis=EDIT_SHADOWS; s.selected=7;
        s.tint_hue[0]=7; s.tint_strength[0]=value;
        s.tint_hue[1]=1; s.tint_strength[1]=3;
        break;
    case 5: s.kind=EDIT_WB; s.ab=value; s.gm=1; break;
    case 6: s.kind=EDIT_SHADING; s.value=value; s.reset=-1; break;
    case 7: s.kind=EDIT_SHARPNESS; s.value=value; break;
    case 8: s.kind=EDIT_CONTRAST; s.value=value; s.reset=1; break;
    default: return;
    }
    editor_draw(&canvas,&s);
}
