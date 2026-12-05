/* Browser adapter for the portable editor gallery. Each draw receives one
 * resolved snapshot. The nine controls change example values in memory. */
#include "editor.h"

#include "frames.h"
#include "draw.h"

void editor_preview(int example,int value)
{
    frame_begin();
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
    editor_draw(&outline_canvas,&s);
}

/* Preview controls address logical fields in this array. The first 47 use
 * OM5F's documented fields; the remaining controls are local draft values. */
static signed char settings[80];

signed char *editor_settings(void) { return settings; }

/* Monochrome samples use the same primitive encoder as the compact shelf. */
static void mono_sample(int kind)
{
    static const unsigned colours[]={0x82877f,0xd9c856,0xde924c,0xcf6559,0xb76997,0x788ad1,0x6fb7ba,0x7aa67d,0xabb772};
    static const char *const filters[]={"None","Yellow","Orange","Red","Magenta","Blue","Cyan","Green","Yellow-green"};
    static const char *const grain[]={"Off","Low","Standard","High"}, *const tones[]={"Neutral","Warm","Cool"};
    const char *label;
    shelf_box(&frame,0,0,256,256,6,0x171c19);
    if (kind==8) {
        static const int x[]={128,180,201,180,128,76,55,76}, y[]={40,61,113,165,186,165,113,61};
        int filter=settings[67];
        if (filter<0 || filter>8) return;
        for (int i=0;i<8;i++) {
            if (filter==i+1) shelf_oval(&frame,x[i]-14,y[i]-14,28,28,0xfff5de);
            shelf_oval(&frame,x[i]-10,y[i]-10,20,20,colours[i+1]);
        }
        shelf_box(&frame,110,95,36,36,4,colours[filter]);
        for (int i=0;i<4;i++) shelf_box(&frame,98+16*i,229,11,3,0,i<=settings[68]?0xe1dac9:0x424840);
        label=filters[filter];
    } else {
        int tone=kind==10?settings[70]:0, level=kind==9?settings[69]:0;
        if (tone<0 || tone>2 || level<0 || level>3) return;
        static const unsigned dark[]={0x242824,0x383029,0x252e36}, light[]={0xccd0c9,0xe5cfae,0xc2d1e1};
        shelf_fade(&frame,22,62,212,102,dark[tone],light[tone]);
        /* Fixed sample density; group specks with the same ink into one path. */
        unsigned seed=17;
        for (int layer=0;layer<2 && level;layer++) {
            unsigned char ops[320]; short xy[512];
            for (int i=0;i<20*level;i++) {
                seed=1664525*seed+1013904223;
                int x=(22+seed%210)*4,y=(256-64-(seed>>16)%98)*4;
                unsigned char *seg=ops+5*i;short *p=xy+8*i;
                seg[0]=2;seg[1]=seg[2]=seg[3]=4;seg[4]=0;
                p[0]=p[6]=x;p[2]=p[4]=x+6;p[1]=p[3]=y;p[5]=p[7]=y+6;
            }
            display_path(&frame,ops,xy,100*level,80*level,layer?0xffffff70:0x00000065,0);
        }
        label=kind==9?grain[level]:tones[tone];
    }
    display_type(&frame,128,211,17,212,1,0xeeeadeff,label);
}

void render_profile(int kind, int axis, int selected, int reset)
{
    frame_begin();
    if (kind>=8 && kind<=10) { mono_sample(kind); return; }
    struct editor_scene scene = {.kind=kind, .axis=axis, .selected=selected, .reset=reset};
    if (kind == EDIT_WHEEL) {
        int start = axis == 0 ? 24 : axis == 1 ? 0 : 12;
        for (int i=0; i<12; i++) scene.wheel[i] = settings[start+i];
    } else if (kind == EDIT_CURVE) {
        if (selected < 0 || selected > 3) return;
        const signed char *band = settings + (selected ? 47+3*(selected-1) : 44);
        /* Piecewise response for display only. All three bands contribute. */
        int black = selected ? 0 : 4*settings[71];
        int white = selected ? 192 : 192+4*settings[72];
        int anchor[] = {black, 48+4*band[0], 96+4*band[1], 144+4*band[2], white};
        for (int i=0; i<48; i++) {
            int n = i/12, t = i%12;
            int y = (anchor[n]*(12-t)+anchor[n+1]*t)/12;
            scene.curve[i] = y<0 ? 0 : y>192 ? 192 : y;
        }
        scene.curve[48] = white>192 ? 192 : white;
    } else if (kind == EDIT_MIX) {
        for (int i=0; i<3; i++) {
            scene.mix_hue[i] = settings[56+i];
            scene.mix_strength[i] = settings[59+i];
        }
    } else if (kind == EDIT_SPLIT) {
        for (int i=0; i<2; i++) {
            scene.tint_hue[i] = settings[62+i];
            scene.tint_strength[i] = settings[64+i];
        }
        scene.selected = scene.tint_hue[axis == EDIT_HIGHLIGHTS];
        scene.balance = settings[66];
    } else if (kind == EDIT_WB) {
        scene.ab = settings[37];
        scene.gm = settings[38];
    } else if (kind >= EDIT_SHADING && kind <= EDIT_CONTRAST) {
        scene.value = settings[43-(kind-EDIT_SHADING)];
    } else return;
    editor_draw(&outline_canvas,&scene);
}
