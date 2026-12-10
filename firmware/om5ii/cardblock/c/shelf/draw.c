#include "draw.h"

#define PAPER 0xf7edd7
#define AMBER 0xf2b967
#define SILVER 0xbdc2ba
#define INK 0x171b19

/* Called on the GUI task. Bank order never changes the jacket. */
unsigned int shelf_jacket(const char *name)
{
    static const struct shelf_look house[] = {
        {"Portra 400",0xa66e38}, {"Portra 160",0x937847}, {"Gold 200",0xcc8e2a},
        {"Ektar 100",0xa43526}, {"Kodachrome64",0x96512d}, {"CineStill800",0x476a75},
        {"Velvia 50",0x62694b}, {"Provia 100F",0x477765}, {"Pro 400H",0x607b69},
        {"Superia 400",0x506944}
    };
    static const unsigned int inks[] = {0xa04b34,0xae7734,0x536f62,0x8d544c,0x536882,0x6c617d,0x92763c};
    unsigned int hash = 0;
    for (int i=0; i<12 && name[i]; i++)
        hash = hash*31 + (unsigned char)name[i];
    for (unsigned int i=0;i<sizeof(house)/sizeof(house[0]);i++) {
        int k=0;
        while (k<12 && name[k] && name[k]==house[i].name[k]) k++;
        if (k==12 || name[k]==house[i].name[k]) return house[i].colour;
    }
    return inks[hash % (sizeof(inks)/sizeof(inks[0]))];
}

static unsigned int jacket_mix(unsigned int a, unsigned int b, int weight)
{
    unsigned int result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        int aa = (a >> shift) & 255, bb = (b >> shift) & 255;
        result |= (unsigned int)((aa * (100 - weight) + bb * weight) / 100) << shift;
    }
    return result;
}

static void number(char out[3], int value)
{
    out[0] = '0' + value / 10;
    out[1] = '0' + value % 10;
    out[2] = 0;
}

/* A 136 x 188 drawing grid shared by all three sizes. Both the
 * foil glints and the shadow on the paper jacket follow the cylinder. */
void shelf_cassette(void *ctx, int x, int y, int scale, int recess, const struct shelf_look *look, int index)
{
    unsigned int jacket = jacket_mix(look->colour, INK, recess);
    unsigned int cream = jacket_mix(PAPER, INK, recess);
    unsigned int metal = jacket_mix(SILVER, INK, recess);
    char id[3];
    number(id, index + 1);
    char wordmark[13];
    int length = 0;
    while (look->name[length])
        length++;
    int split = length;
    while (split && look->name[split-1] >= '0' && look->name[split-1] <= '9')
        split--;
    const char *mark = id;
    int prefix = length;
    if (split && split < length) {
        mark = look->name + split;
        prefix = split;
        while (prefix && look->name[prefix-1] == ' ')
            prefix--;
    }
    for (int i = 0; i < prefix; i++)
        wordmark[i] = look->name[i];
    wordmark[prefix] = 0;
#define S(v) (((v) * scale) / 100)
#define BOX(a,b,w,h,r,c) shelf_box(ctx,x+S(a), y+S(b), S(w), S(h), S(r), c)
#define OVAL(a,b,w,h,c) shelf_oval(ctx,x+S(a), y+S(b), S(w), S(h), c)
#define FADE(a,b,w,h,c,d) shelf_fade(ctx,x+S(a), y+S(b), S(w), S(h), c, d)
#define TYPE(a,b,size,width,font,colour,str) shelf_type(ctx,x+S(a), y+S(b), S(size), S(width), font, 1, colour, str)
    OVAL(-9,181,150,12,0x0c0e0d);
    /* Film leader and perforations, peeking out of the felt light trap. */
    BOX(86,62,43,90,4,0x453c2e);
    BOX(119,80,18,61,4,0x453c2e);
    for (int col = 0; col < 3; col++) {
        BOX(96 + 10*col,66,5,6,1,INK);
        BOX(96 + 10*col,141,5,6,1,INK);
    }
    BOX(87,28,12,147,3,0x111411);
    BOX(15,20,78,160,0,jacket);
    FADE(15,20,22,160,jacket_mix(jacket,INK,55),jacket);
    FADE(69,20,24,160,jacket,jacket_mix(jacket,INK,58));
    /* Off-white paper label wraps right around the body. */
    BOX(15,53,78,78,0,cream);
    FADE(15,53,15,78,jacket_mix(cream,INK,29),cream);
    FADE(70,53,23,78,cream,jacket_mix(cream,INK,48));
    TYPE(53,44,8,66,SERIAL,cream,"CADUCEUS");
    TYPE(53,76,15,70,LABEL,INK,wordmark);
    TYPE(53,116,43,72,TITLE,INK,mark);
    for (int i=0; i<3; i++)
        BOX(15,133+i*5,78,3,0,jacket_mix(cream,jacket,i*25));
    /* The bank position doubles as the small printed roll number. */
    TYPE(52,159,9,64,SERIAL,cream,id);
    /* Rolled steel rims, recessed lid, and winding spindle. */
    OVAL(10,167,88,17,jacket_mix(metal,INK,52));
    BOX(10,168,88,8,1,jacket_mix(metal,INK,24));
    OVAL(10,163,88,13,metal);
    OVAL(13,162,82,10,jacket_mix(jacket,INK,40));
    BOX(10,18,88,9,2,jacket_mix(metal,INK,40));
    OVAL(10,10,88,18,metal);
    OVAL(15,12,78,12,jacket_mix(metal,INK,68));
    BOX(40,5,28,13,2,INK);
    OVAL(40,1,28,9,jacket_mix(metal,INK,31));
    OVAL(46,3,16,5,0x191c1a);
#undef S
#undef TYPE
#undef FADE
#undef OVAL
#undef BOX
}

#ifndef SHELF_PANEL_ONLY
static int lerp(int start, int end, int amount)
{
    return start + (end - start) * amount / 100;
}

/* Positions belong to the shelf, so the jacket follows the dial even across
 * the wrap from the last record to the first. Paint the largest jacket last. */
static void moving_roll(void *ctx, const struct shelf *s, const struct shelf_look *looks,
                        int offset, int direction, int progress)
{
    static const int x[] = {-130,139,300,493,738};
    static const int y[] = {173,145,75,145,173};
    static const int scale[] = {57,72,108,72,57};
    int end = 2 + offset;
    int start = end + direction;
    int index = (s->cursor + offset + s->count) % s->count;
    shelf_cassette(ctx,lerp(x[start], x[end], progress), lerp(y[start], y[end], progress),
             lerp(scale[start], scale[end], progress),
             lerp(start == 2 ? 0 : 42, end == 2 ? 0 : 42, progress), &looks[index], index);
}

void shelf_draw(void *ctx, const struct shelf *s, const struct shelf_look *looks,
                const char *applied_name, int direction, int progress)
{
    if (!s->open)
        return;
    char profile[] = "COLOUR  /  1";
    char position[] = "00 / 00";
    char digits[3];
    profile[11] += s->slot;
    number(position, s->cursor + 1);
    position[2] = ' ';
    number(digits, s->count);
    position[5] = digits[0];
    position[6] = digits[1];

    shelf_box(ctx,0,0,720,480,0,0x141815);
    shelf_box(ctx,0,0,720,53,0,0x101310);
    shelf_box(ctx,24,17,5,19,2,AMBER);
    shelf_type(ctx,40,33,17,164,SERIAL,0,PAPER,"C A D U C E U S");
    shelf_type(ctx,200,33,16,120,LABEL,0,SILVER,"/   Looks");
    shelf_type(ctx,625,33,14,150,SERIAL,1,PAPER,profile);

    /* Light pool behind the selected jacket. A dark lip anchors the rolls. */
    shelf_fade(ctx,0,54,360,227,0x141815,0x343a30);
    shelf_fade(ctx,360,54,360,227,0x343a30,0x141815);
    shelf_box(ctx,0,281,720,2,0,0x525548);
    shelf_box(ctx,0,283,720,7,0,0x222720);
    if (s->count >= 3 && (direction == -1 || direction == 1) && progress >= 0 && progress < 100) {
        moving_roll(ctx,s, looks, -2 * direction, direction, progress);
        moving_roll(ctx,s, looks, direction, direction, progress);
        int front = progress < 50 ? -direction : 0;
        moving_roll(ctx,s, looks, -direction - front, direction, progress);
        moving_roll(ctx,s, looks, front, direction, progress);
    } else {
        if (s->count > 2)
            moving_roll(ctx,s, looks, -1, 0, 100);
        if (s->count > 1)
            moving_roll(ctx,s, looks, 1, 0, 100);
        moving_roll(ctx,s, looks, 0, 0, 100);
    }

    int mark_x = 360 - (s->count * 13 - 5) / 2;
    for (int i=0; i<s->count; i++)
        shelf_box(ctx,mark_x+i*13,302,8,3,1,i==s->cursor ? AMBER : 0x51564e);
    shelf_type(ctx,360,358,46,646,TITLE,1,PAPER,looks[s->cursor].name);
    if (s->apply_failed) {
        shelf_type(ctx,360,389,18,480,LABEL,1,AMBER,"Could not apply this look");
    } else if (s->applied == s->cursor) {
        shelf_type(ctx,360,389,18,480,LABEL,1,AMBER,"Applied to this profile");
    } else {
        shelf_type(ctx,292,389,17,120,LABEL,1,SILVER,"Currently applied");
        shelf_type(ctx,365,389,17,260,LABEL,0,PAPER,applied_name);
    }
    shelf_box(ctx,0,418,720,62,0,0x101310);
    shelf_box(ctx,20,434,47,29,6,0x333a32);
    shelf_type(ctx,44,454,15,41,SERIAL,1,PAPER,"DIAL");
    shelf_type(ctx,78,455,18,96,LABEL,0,PAPER,"Browse");
    shelf_box(ctx,181,434,43,29,6,AMBER);
    shelf_type(ctx,203,454,16,37,SERIAL,1,INK,"OK");
    shelf_type(ctx,235,455,18,105,LABEL,0,PAPER,s->apply_failed ? "Retry" : "Apply");
    shelf_box(ctx,337,434,56,29,6,0x333a32);
    shelf_type(ctx,365,454,15,48,SERIAL,1,PAPER,"MENU");
    shelf_type(ctx,404,455,18,110,LABEL,0,PAPER,"Back");
    shelf_type(ctx,654,454,16,110,SERIAL,1,SILVER,position);
}

#endif

/* For the current Picture Mode surface, only y=0..195 are available above
 * the native reset hint. The stock row already supplies the profile title. */
void shelf_draw_panel(void *ctx, const struct shelf *s, const struct shelf_look *looks, const char *applied_name)
{
    if (!s->open)
        return;
    const char *slot = s->slot == 0 ? "COLOUR 1" : s->slot == 1 ? "COLOUR 2" : "COLOUR 3";
    shelf_box(ctx,0,0,256,196,5,0x151a16);
    shelf_type(ctx,9,17,12,116,SERIAL,0,AMBER,"CADUCEUS");
    shelf_type(ctx,194,17,12,102,SERIAL,1,PAPER,slot);
    int left = s->cursor ? s->cursor - 1 : s->count - 1;
    int right = s->cursor + 1 == s->count ? 0 : s->cursor + 1;
    if (s->count > 2)
        shelf_cassette(ctx,27,65,31,42,&looks[left],left);
    if (s->count > 1)
        shelf_cassette(ctx,192,65,31,42,&looks[right],right);
    shelf_cassette(ctx,96,27,52,0,&looks[s->cursor],s->cursor);
    shelf_box(ctx,8,126,240,1,0,0x444a40);
    shelf_type(ctx,128,149,22,235,TITLE,1,PAPER,looks[s->cursor].name);
    if (s->apply_failed)
        shelf_type(ctx,128,166,12,236,LABEL,1,AMBER,"Could not apply this look");
    else if (s->applied == s->cursor)
        shelf_type(ctx,128,166,12,236,LABEL,1,AMBER,"Applied to this profile");
    else {
        shelf_type(ctx,49,166,12,59,LABEL,0,SILVER,"Applied");
        shelf_type(ctx,103,166,12,144,LABEL,0,PAPER,applied_name);
    }
    shelf_type(ctx,12,189,12,84,LABEL,0,PAPER,"Dial  Browse");
    shelf_type(ctx,101,189,12,75,LABEL,0,AMBER,s->apply_failed ? "OK  Retry" : "OK  Apply");
    shelf_type(ctx,176,189,12,72,LABEL,0,PAPER,"MENU  Back");
}
