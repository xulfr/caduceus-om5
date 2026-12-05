/* Included in the card block's single freestanding C translation unit.
 * UI state is owned by CPU 0. CPU 1 sees only a copied frame under SH_SEQ. */
#include "shelf.c"
#include "bank.c"
#define SHELF_PANEL_ONLY
#include "draw.c"

struct camera_shelf {
    struct shelf visit;
    struct shelf_snapshot loaded[3];
    int release;
};
#define SHELF_OFFSET 1564
/* P+184 = validated OM5F body (films.s FL_BANK + FL_HDR). */
static const struct shelf_record *records_at(const u8 *p)
{
    return (const struct shelf_record *)(p+184);
}

static struct camera_shelf *camera_at(u8 *p)
{
    return (struct camera_shelf *)(p+SHELF_OFFSET);
}
_Static_assert(SHELF_OFFSET + sizeof(struct camera_shelf) == 1840, "hsl.s ST_SIZE");

int cam_begin(u8 *p, int slot)
{
    struct camera_shelf *c = camera_at(p);
    if (slot < 0 || slot >= 3 || p[64] != 1 || !p[65] || p[65] > 10)
        return 0;
    int applied = shelf_find(&c->loaded[slot], records_at(p), p[65]);
    const volatile u32 *shared = (const volatile u32 *)SH_ADDR;
    if ((shared[SH_CUR] >> 16 & 255) != (u32)slot)
        return 0;
    /* An imported or reset slot may have a different native tag. Its retained
     * name can guide the cursor without declaring two recipes equivalent. */
    if ((shared[SH_CUR] & 255) != (u32)applied)
        applied = -1;
    if (!shelf_open(&c->visit,slot,p[65],applied))
        return 0;
    if (applied < 0) {
        int match = -1;
        for (int i = 0; i < p[65]; i++) {
            const char *name = records_at(p)[i].name;
            int k = 0;
            while (k < 12 && (u8)name[k] == (u8)(shared[SH_VALS+k/4] >> (8*(k%4))))
                k++;
            if (k == 12) {
                if (match >= 0)
                    return 1; /* duplicate label: start at first look */
                match = i;
            }
        }
        if (match >= 0) c->visit.cursor = match;
    }
    return 1;
}

/* Called by the existing Picture Mode action before the native handler.
 * 0 forwards, 1 eats, 2 refreshes, 16+index requests the checked slot writer. */
int cam_event(u8 *p, int event, int dial)
{
    struct camera_shelf *c = camera_at(p);
    if (c->release && (event == c->release || (c->release == 0x900d && event == 0xf802))) {
        if (event == c->release)
            c->release = 0;
        return 1;
    }
    if (!c->visit.open)
        return 0;
    switch (event) {
    case 0x9008: shelf_key(&c->visit,SHELF_PREVIOUS); return 2;
    case 0x900a: shelf_key(&c->visit,SHELF_NEXT); return 2;
    case 0x9031: case 0x9032:
        if (!dial) return 1;
        shelf_key(&c->visit,dial < 0 ? SHELF_NEXT : SHELF_PREVIOUS);
        return 2;
    case 0x900c:
        c->release = 0x900d;
        shelf_key(&c->visit,SHELF_OK);
        return 16+c->visit.cursor;
    case 0x900e:
        c->release = 0x900f;
        shelf_key(&c->visit,SHELF_MENU);
        return 2;
    default:
        /* Swallow unrelated editing keys while modal; leave shutter and
         * system events with the native Picture Mode action. */
        if ((event >= 0x9004 && event <= 0x9017) || event == 0xf802)
            return 1;
        return 0;
    }
}

void cam_leave(u8 *p)
{
    camera_at(p)->visit.open = 0;
    camera_at(p)->release = 0;
}

int cam_can_apply(u8 *p, int slot)
{
    struct shelf *s = &camera_at(p)->visit;
    return s->open && s->slot == slot && s->cursor >= 0 && s->cursor < p[65];
}

void cam_applied(u8 *p)
{
    struct camera_shelf *c = camera_at(p);
    if (c->visit.open) {
        shelf_capture(&c->loaded[c->visit.slot], &records_at(p)[c->visit.cursor]);
        shelf_applied(&c->visit);
    }
}

/* SH_VALS retains the actual name from the slot, even if its bank changed.
 * SH_CURVE has space for 3 x 12-byte names; the bank stays on CPU 0. */
void cam_publish(u8 *p, volatile u32 *e)
{
    struct shelf *s = &camera_at(p)->visit;
    u32 native = e[SH_CUR], idx = native & 255;
    if (!s->open)
        return;
    if (s->slot != (int)(native >> 16) || s->count != p[65]) {
        s->open = 0;
        return;
    }
    int prev = s->cursor ? s->cursor-1 : s->count-1;
    int next = s->cursor+1 == s->count ? 0 : s->cursor+1;
    for (int j = 0; j < 3; j++) {
        int pos = j == 0 ? prev : j == 1 ? s->cursor : next;
        const u8 *name = (const u8 *)records_at(p)[pos].name;
        e[SH_CURVE+9+j] = shelf_jacket((const char *)name);
        for (int w = 0; w < 3; w++, name+=4)
            e[SH_CURVE+3*j+w] = name[0] | (u32)name[1]<<8 | (u32)name[2]<<16 | (u32)name[3]<<24;
    }
    /* Legacy tag alone cannot establish recipe identity after replacement. */
    if (s->applied < 0 || idx != (u32)s->applied)
        idx = 255;
    e[SH_CUR] = (native & 0xffff00) | (u32)s->cursor | idx<<24;
    e[SH_MODE] += 2;
}

typedef struct { pen *p; roll r; } panel_pen;
static u32 opaque(u32 rgb) { return rgb<<8 | 255; }

void shelf_box(void *ctx,int x,int y,int w,int h,int radius,u32 rgb)
{
    panel_pen *a = ctx;
    if (w < 1 || h < 1) return;
    if (radius) rpill(a->p,&a->r,x,y,x+w,y+h,radius);
    else rrect(a->p,&a->r,x,y,x+w,y+h);
    fill(a->p,opaque(rgb));
}
void shelf_fade(void *ctx,int x,int y,int w,int h,u32 left,u32 right)
{
    for (int i=0;i<4;i++) {
        int start=w*i/4, end=w*(i+1)/4;
        shelf_box(ctx,x+start,y,end-start,h,0,jacket_mix(left,right,i*33));
    }
}
void shelf_oval(void *ctx,int x,int y,int w,int h,u32 rgb)
{
    panel_pen *a = ctx;
    for (int i=0;i<STEPS;i+=9)
        put(a->p,RX(&a->r,x) + w*Q/2 + ((w*Q/2*sin_at(a->p,i))>>14),
                 RY(&a->r,y) - h*Q/2 + ((h*Q/2*cos_at(a->p,i))>>14));
    fill(a->p,opaque(rgb));
}
void shelf_type(void *ctx,int x,int y,int size,int width,enum shelf_font font,int centre,u32 rgb,const char *str)
{
    panel_pen *a = ctx;
    u8 buf[24];
    u32 n = 0;
    (void)font;
    /* The input is stack text or a literal in the card's code region. */
    const volatile u8 *src = (const volatile u8 *)str;
    if ((u32)src >= 0x63601000u && (u32)src < 0x63700000u)
        src = (const volatile u8 *)((u32)src+UNCACHED);
    while (n < sizeof(buf) && src[n]) { buf[n] = src[n]; n++; }
    if (size >= 5)
        text(a->p,buf,n,RX(&a->r,x),RY(&a->r,y),CAP(size*3/4),width*Q,centre,opaque(rgb));
}

static void camera_panel(pen *p, u32 cur, const u32 names[13], const u32 active[3])
{
    int count = (cur>>8)&255, cursor = cur&255, slot = (cur>>16)&255;
    if (!count || count>10 || cursor>=count || slot>2) return;
    struct shelf s = {1,slot,count,(int)(cur>>24),cursor};
    struct shelf_look looks[10];
    char applied[13];
    for (int j=0;j<3;j++) {
        int i=(cursor+count+j-1)%count;
        for (int k=0;k<12;k++)
            looks[i].name[k] = names[3*j+k/4] >> (8*(k%4));
        looks[i].name[12]=0;
        looks[i].colour=names[9+j];
    }
    for (int i=0;i<12;i++) applied[i]=active[i/4]>>(8*(i%4));
    applied[12]=0;
    panel_pen a={p,{p->cx-128*Q,p->cy+128*Q}};
    shelf_draw_panel(&a,&s,looks,applied[0]?applied:"None");
}
