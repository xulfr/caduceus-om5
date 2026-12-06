/* CADCOLOR's profile editor (editui.h): the draft, its keys, and its frame through Codex's editor_draw */
#include "editui.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/editor.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/draw.h"
#include "../../../firmware/om5ii/cardblock/c/shelf/display.h"

#define INK_TEXT 0xf7edd7u
#define INK_DIM 0x53594eu
#define INK_FOCUS 0xf2b967u

static const signed char lo[EV_COUNT] = {
    -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7,
    -7, -7, -7, -7, -7, -7, 0, 0, 0, 0, 0, 0, -5, -7, -7, -5,
};
static const signed char hi[EV_COUNT] = {
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 11, 10, 11, 10, 11, 10, 5, 7, 7, 2,
};

int edit_check(const signed char v[EV_COUNT])
{
    int i;

    for (i = 0; i < EV_COUNT; i++)
        if (v[i] < lo[i] || v[i] > hi[i])
            return i + 1;
    return 0;
}

void edit_open(struct edit *e, const signed char v[EV_COUNT], const signed char tone[3])
{
    int i;

    for (i = 0; i < EV_COUNT; i++)
        e->v[i] = v[i] < lo[i] ? lo[i] : v[i] > hi[i] ? hi[i] : v[i];
    for (i = 0; i < 3; i++)
        e->tone[i] = tone[i];
    e->page = EP_HUE;
    e->lane = 0;
    e->open = 1;
}

static int lanes(int page)
{
    return page == EP_HUE || page == EP_LIGHT ? 12 : page == EP_MIX ? 3 : 1;
}

/* Value i turned by steps: clamped, a tint's colour wraps */
static void turn(struct edit *e, int i, int steps)
{
    /* Keep accelerated dial events inside the signed arithmetic range. */
    if(i==EV_TINTS || i==EV_TINTS+2 || i==EV_TINTS+4)steps%=12;
    else steps=steps>32?32:steps < -32?-32:steps;
    int v = e->v[i] + steps;

    if (i == EV_TINTS || i == EV_TINTS + 2 || i == EV_TINTS + 4) {
        v %= 12;
        if (v < 0)
            v += 12;
    }
    e->v[i] = (signed char)(v < lo[i] ? lo[i] : v > hi[i] ? hi[i] : v);
}

/* The value a dial turns on this page and lane */
static int dial_value(const struct edit *e, int rear)
{
    switch (e->page) {
    case EP_HUE:
        return EV_HUE + e->lane;
    case EP_LIGHT:
        return EV_LIGHT + e->lane;
    case EP_MIX:
        return EV_MIX + 2 * e->lane + rear;
    case EP_SHADOWS:
        return EV_TINTS + rear;
    case EP_MIDTONES:
        return EV_TINTS + 2 + rear;
    case EP_HIGHLIGHTS:
        return EV_TINTS + 4 + rear;
    case EP_BALANCE:
        return EV_BALANCE;
    case EP_SHARP:
        return EV_SHARP;
    default:
        return rear ? EV_WHITES : EV_BLACKS;
    }
}

enum edit_result edit_key(struct edit *e, enum edit_key key, int steps)
{
    int n, old[2], i;

    if (!e->open)
        return ER_NONE;
    n = lanes(e->page);
    switch (key) {
    case EK_UP:
    case EK_DOWN:
        e->page = (e->page + (key == EK_UP ? EP_COUNT - 1 : 1)) % EP_COUNT;
        e->lane = 0;
        return ER_REDRAW;
    case EK_LEFT:
    case EK_RIGHT:
        if (e->page == EP_SHADOWS || e->page == EP_MIDTONES || e->page == EP_HIGHLIGHTS) {
            turn(e, dial_value(e, 0), key == EK_LEFT ? -1 : 1);
            return ER_REDRAW;
        }
        if (n == 1)
            return ER_NONE;
        e->lane = (e->lane + (key == EK_LEFT ? n - 1 : 1)) % n;
        return ER_REDRAW;
    case EK_FRONT:
    case EK_REAR:
        i = dial_value(e, key == EK_REAR);
        old[0] = e->v[i];
        turn(e, i, steps);
        return e->v[i] != old[0] ? ER_REDRAW : ER_NONE;
    case EK_INFO:
        old[0] = dial_value(e, 0);
        old[1] = dial_value(e, 1);
        if (e->page == EP_SHADOWS || e->page == EP_MIDTONES || e->page == EP_HIGHLIGHTS)
            old[0] = old[1];                /* the strength; the colour stays */
        e->v[old[0]] = 0;
        e->v[old[1]] = 0;
        return ER_REDRAW;
    case EK_OK:
        e->open = 0;
        return ER_SAVE;
    case EK_MENU:
        e->open = 0;
        return ER_CANCEL;
    }
    return ER_NONE;
}

static void scene_of(const struct edit *e, struct editor_scene *s)
{
    const signed char *v = e->v;
    int i, n, t, y, anchor[5];

    for (i = 0; i < (int)sizeof(*s); i++)
        ((unsigned char *)s)[i] = 0;
    switch (e->page) {
    case EP_HUE:
    case EP_LIGHT:
        s->kind = EDIT_WHEEL;
        s->axis = e->page == EP_HUE ? 1 : 2;
        s->selected = (unsigned char)e->lane;
        for (i = 0; i < 12; i++)
            s->wheel[i] = v[(e->page == EP_HUE ? EV_HUE : EV_LIGHT) + i];
        break;
    case EP_MIX:
        s->kind = EDIT_MIX;
        s->selected = (unsigned char)e->lane;
        for (i = 0; i < 3; i++) {
            s->mix_hue[i] = v[EV_MIX + 2 * i];
            s->mix_strength[i] = v[EV_MIX + 2 * i + 1];
        }
        break;
    case EP_SHADOWS:
    case EP_MIDTONES:
    case EP_HIGHLIGHTS:
    case EP_BALANCE:
        s->kind = EDIT_SPLIT;
        s->axis = e->page == EP_SHADOWS ? EDIT_SHADOWS : e->page == EP_MIDTONES ? EDIT_MIDTONES :
                  e->page == EP_HIGHLIGHTS ? EDIT_HIGHLIGHTS : EDIT_BALANCE;
        s->tint_hue[0] = (unsigned char)v[EV_TINTS + (e->page == EP_MIDTONES ? 2 : 0)];   /* the midtone tint in the */
        s->tint_strength[0] = (unsigned char)v[EV_TINTS + (e->page == EP_MIDTONES ? 3 : 1)]; /* shadow tint's place */
        s->tint_hue[1] = (unsigned char)v[EV_TINTS + 4];
        s->tint_strength[1] = (unsigned char)v[EV_TINTS + 5];
        s->selected = s->tint_hue[s->axis == EDIT_HIGHLIGHTS];
        s->balance = v[EV_BALANCE];
        break;
    case EP_SHARP:
        s->kind = EDIT_SHARPNESS;
        s->value = v[EV_SHARP];
        s->reset = 0;
        break;
    default:                                /* the luminance curve, as tools/shelf/editors.c sketches it: display only */
        s->kind = EDIT_CURVE;
        anchor[0] = 4 * v[EV_BLACKS];
        anchor[1] = 48 + 4 * e->tone[0];
        anchor[2] = 96 + 4 * e->tone[1];
        anchor[3] = 144 + 4 * e->tone[2];
        anchor[4] = 192 + 4 * v[EV_WHITES];
        for (i = 0; i < 49; i++) {
            n = i / 12;
            t = i % 12;
            y = n < 4 ? (anchor[n] * (12 - t) + anchor[n + 1] * t) / 12 : anchor[4];
            s->curve[i] = (unsigned char)(y < 0 ? 0 : y > 192 ? 192 : y);
        }
        break;
    }
}

/* "-7".."+11" */
static void edit_number(char *out, const char *label, int v)
{
    int i = 0, j;

    for (j = 0; label[j]; j++)
        out[i++] = label[j];
    out[i++] = v < 0 ? '-' : v > 0 ? '+' : ' ';
    if (v < 0)
        v = -v;
    if (v >= 10)
        out[i++] = (char)('0' + v / 10);
    out[i++] = (char)('0' + v % 10);
    out[i] = 0;
}

void edit_instrument(const struct edit *e,const struct editor_canvas *canvas)
{
    struct editor_scene scene;
    scene_of(e,&scene);
    editor_draw(canvas,&scene);
}

u32 edit_frame(u8 *buf, u32 cap, const struct edit *e)
{
    struct display_list d;
    struct editor_canvas c;
    struct editor_scene s;
    char text[16];
    int i;

    if (!e->open)
        return 0;
    scene_of(e, &s);
    display_begin(&d, buf, cap);
    c.ctx = &d;
    c.path = display_path;
    c.text = display_label;
    editor_draw(&c, &s);
    for (i = 0; i < EP_COUNT; i++)          /* the page: a row of dots, top right */
        shelf_box(&d, 194 + 7 * i, 13, 5, 5, 2, i == e->page ? INK_FOCUS : INK_DIM);
    if (e->page == EP_TONE) {
        edit_number(text, "Blacks ", e->v[EV_BLACKS]);
        display_type(&d, 112, 22, 7, 40, 0, INK_TEXT << 8 | 255, text);
        edit_number(text, "Whites ", e->v[EV_WHITES]);
        display_type(&d, 152, 22, 7, 40, 0, INK_TEXT << 8 | 255, text);
    }
    return display_finish(&d);
}
