/* Caduceus editor drawings derived from OMKit editor.c and edtrig.h (cc55893).
 * Copyright 2026 The OMKit Authors. Apache License 2.0.
 * The adapter submits paths and text. All input is one immutable UI snapshot. */
#include "editor.h"
typedef unsigned int u32;
typedef int s32;
typedef unsigned char u8;
typedef signed short s16;
#define CURVE_N 49
#define F_1 4
#define F_1_5 6
#define F_2 8
#define F_2_5 10
#define F_4 16
#define VG_MOVE_TO_ABS 2
#define VG_LINE_TO_ABS 4
#define VG_CLOSE_PATH 0
#define PANEL_BASE  0x151a16ffu
#define PANEL_RIM   0x444a40ffu
#define PANEL_GRID  0x53594effu
#define PANEL_TEXT  0xf7edd7ffu
#define PANEL_FOCUS 0xf2b967ffu
#define PANEL_SHADE 0x101310ffu

#define HUES 12
#define MAX_PTS 320                         /* points per path (one fill) */
#define MAX_SEG 352                         /* segments: the points and the closes of the subpaths */
#define STEPS 144                           /* angle unit: 2.5 degrees, clockwise from the top */
#define QUARTER (STEPS / 4)
#define SIN_N (QUARTER + 1)
#define Q 4                                 /* path coordinates in quarter pixels */

#define V_R0 (22 * Q)                       /* radius of value -7; a step 5.75 px: -5 at 33.5, 0 at 62, +5 at 91, +7 at 102.5 */
#define V_STEP 23
#define V_FRAME_IN (104 * Q)                /* the frame 12-gon */
#define V_FRAME_OUT (112 * Q)

/* sin(2.5 * i degrees) in Q14, i = 0..36 (OMKit edtrig.h) */
static const s16 sin_q[SIN_N] = {
    0, 715, 1428, 2139, 2845, 3546, 4240, 4927, 5604, 6270, 6924, 7565,
    8192, 8803, 9397, 9974, 10531, 11069, 11585, 12080, 12551, 12998, 13421, 13818,
    14189, 14533, 14849, 15137, 15396, 15626, 15826, 15996, 16135, 16244, 16322, 16368,
    16384,
};

/* The 12 colours at 30 degrees each from the top, clockwise, Yellow first (OMKit's Color/Vivid hues, RGBA) */
static const u32 hue_tab[HUES] = {
    0xe8d42cffu, 0xe8962cffu, 0xe65032ffu, 0xe03246ffu, 0xd8327affu, 0xc437aaffu,
    0x8c46c8ffu, 0x465ad7ffu, 0x3282d7ffu, 0x28afc8ffu, 0x32b982ffu, 0x50b93cffu,
};

typedef struct {
    const struct editor_canvas *canvas;
    u8 seg[MAX_SEG];
    s16 xy[2*MAX_PTS];
    u32 ns, np, start;
    s32 cx,cy;
} pen;
static u32 wrap(u32 a)
{
    if (a >= 4 * STEPS)
        a %= STEPS;
    while (a >= STEPS)
        a -= STEPS;
    return a;
}

static s32 sin_at(const pen *p, u32 a)
{
    (void)p;
    a = wrap(a);
    if (a <= QUARTER)
        return sin_q[a];
    if (a <= 2 * QUARTER)
        return sin_q[2 * QUARTER - a];
    if (a <= 3 * QUARTER)
        return -sin_q[a - 2 * QUARTER];
    return -sin_q[STEPS - a];
}

static s32 cos_at(const pen *p, u32 a)
{
    return sin_at(p, a + QUARTER);
}

static void put(pen *p, s32 x, s32 y)
{
    if (p->np >= MAX_PTS || p->ns >= MAX_SEG - 1)
        return;                             /* a shape too long for one path: never with these drawings */
    p->seg[p->ns++] = p->start ? VG_MOVE_TO_ABS : VG_LINE_TO_ABS;
    p->start = 0;
    p->xy[2 * p->np] = (s16)x;
    p->xy[2 * p->np + 1] = (s16)y;
    p->np++;
}

/* The end of a subpath: shapes of one colour go into one path, filled once (non-zero: overlaps are one area) */
static void end_sub(pen *p)
{
    if (!p->start && p->ns < MAX_SEG)
        p->seg[p->ns++] = VG_CLOSE_PATH;
    p->start = 1;
}

static s32 at_x(const pen *p, s32 r, u32 a)
{
    return p->cx + ((r * sin_at(p, a)) >> 14);
}

static s32 at_y(const pen *p, s32 r, u32 a)
{
    return p->cy + ((r * cos_at(p, a)) >> 14);  /* y is up in OpenVG */
}

static void polar(pen *p, s32 r, u32 a)
{
    put(p, at_x(p, r, a), at_y(p, r, a));
}

static void paint(pen *p, u32 rgba, u32 width)
{
    if (p->np >= (width ? 2u : 3u))
        p->canvas->path(p->canvas->ctx,p->seg,p->xy,p->ns,p->np,rgba,width);
    p->ns=p->np=0;
    p->start=1;
}
static void stroke_open(pen *p,u32 rgba,u32 width) { paint(p,rgba,width); }
static void fill(pen *p,u32 rgba) { end_sub(p); paint(p,rgba,0); }
static void stroke(pen *p,u32 rgba,u32 width) { end_sub(p); paint(p,rgba,width); }

/* A small 12-gon round (x, y) */
static void dot(pen *p, s32 x, s32 y, s32 r)
{
    u32 a;

    for (a = 0; a < STEPS; a += 12)
        put(p, x + ((r * sin_at(p, a)) >> 14), y + ((r * cos_at(p, a)) >> 14));
    end_sub(p);
}

/* The 12-gon with its corners at the colours, radius r */
static void hue_gon(pen *p, s32 r)
{
    u32 i;

    for (i = 0; i < HUES; i++)
        polar(p, r, 12 * i);
    end_sub(p);
}

static void rect(pen *p, s32 x0, s32 y0, s32 x1, s32 y1)
{
    put(p, x0, y0);
    put(p, x1, y0);
    put(p, x1, y1);
    put(p, x0, y1);
    end_sub(p);
}

static u32 dim(u32 rgba, u32 k)             /* RGB * k / 256, alpha kept */
{
    return (((rgba >> 24) * k >> 8) << 24) | ((((rgba >> 16) & 0xff) * k >> 8) << 16) |
           ((((rgba >> 8) & 0xff) * k >> 8) << 8) | (rgba & 0xff);
}

static u32 mix(u32 a, u32 b)                 /* 3/4 a + 1/4 b, opaque */
{
    u32 c = 0, sh;

    for (sh = 8; sh < 32; sh += 8)
        c |= ((((a >> sh) & 0xff) * 3 + ((b >> sh) & 0xff)) >> 2) << sh;
    return c | 0xff;
}

static s32 radius(u32 v)                    /* v = value + 7, 0..14 */
{
    return V_R0 + V_STEP * (s32)v;
}

/* OMKit's Color/Vivid: the 12-gon frame of the colours, the scale (-5, 0, +5), the polygon of the 12 values, the dots
 * of the colours on it; the selected colour a large dot and its spoke of steps; all colours: the polygon outlined in
 * yellow. About 60 fills and strokes */
static void draw_wheel(pen *p, const u8 *v, u32 cur, u32 all)
{
    const u32 *hue = hue_tab;
    u32 i, n, b;
    s32 r, x0, y0, x1, y1;

    hue_gon(p, V_FRAME_OUT);                /* the frame's base and the dark inside */
    fill(p, 0x505050ffu);
    for (i = 0; i < HUES; i++) {            /* the frame: two halves an edge, each in the colour of its corner */
        n = i + 1 < HUES ? i + 1 : 0;
        x0 = (at_x(p, V_FRAME_OUT, 12 * i) + at_x(p, V_FRAME_OUT, 12 * n)) / 2;
        y0 = (at_y(p, V_FRAME_OUT, 12 * i) + at_y(p, V_FRAME_OUT, 12 * n)) / 2;
        x1 = (at_x(p, V_FRAME_IN, 12 * i) + at_x(p, V_FRAME_IN, 12 * n)) / 2;
        y1 = (at_y(p, V_FRAME_IN, 12 * i) + at_y(p, V_FRAME_IN, 12 * n)) / 2;
        polar(p, V_FRAME_OUT, 12 * i);
        put(p, x0, y0);
        put(p, x1, y1);
        polar(p, V_FRAME_IN, 12 * i);
        end_sub(p);
        fill(p, mix(hue[i], hue[n]));
        polar(p, V_FRAME_OUT, 12 * n);
        polar(p, V_FRAME_IN, 12 * n);
        put(p, x1, y1);
        put(p, x0, y0);
        end_sub(p);
        fill(p, mix(hue[n], hue[i]));
    }
    hue_gon(p, V_FRAME_IN);
    fill(p, 0x202020ffu);
    for (i = 0; i < HUES; i++) {            /* the inside: the colours, dimmed, a wedge each */
        n = i + 1 < HUES ? i + 1 : 0;
        put(p, p->cx, p->cy);
        put(p, (at_x(p, V_FRAME_IN, 12 * i + 12 * HUES - 12) + at_x(p, V_FRAME_IN, 12 * i)) / 2,
            (at_y(p, V_FRAME_IN, 12 * i + 12 * HUES - 12) + at_y(p, V_FRAME_IN, 12 * i)) / 2);
        polar(p, V_FRAME_IN, 12 * i);
        put(p, (at_x(p, V_FRAME_IN, 12 * i) + at_x(p, V_FRAME_IN, 12 * n)) / 2,
            (at_y(p, V_FRAME_IN, 12 * i) + at_y(p, V_FRAME_IN, 12 * n)) / 2);
        end_sub(p);
        fill(p, (dim(hue[i], 120) & 0xffffff00u) | 0xd0);
    }
    for (i = 6; i > 0; i--) {               /* darker to the centre */
        hue_gon(p, V_FRAME_IN / 6 * i);
        fill(p, 0x1a1a1828u);
    }
    hue_gon(p, radius(2));                  /* the centre: -5 and below */
    fill(p, 0x40473dffu);
    hue_gon(p, radius(2));                  /* the scale: -5, 0, +5 */
    hue_gon(p, radius(7));
    hue_gon(p, radius(12));
    stroke(p, 0xffffff40u, F_1);
    for (i = 0; i < HUES; i++)              /* the values */
        polar(p, radius(v[i]), 12 * i);
    end_sub(p);
    fill(p, 0xf7edd745u);
    for (i = 0; i < HUES; i++)
        polar(p, radius(v[i]), 12 * i);
    stroke(p, all ? PANEL_FOCUS : PANEL_TEXT, all ? F_2_5 : F_1_5);
    if (!all && cur < HUES) {               /* the spoke of the selected colour: a dot per step, -7..+7 */
        for (b = 0; b <= 14; b++)
            dot(p, at_x(p, radius(b), 12 * cur), at_y(p, radius(b), 12 * cur), 3 * Q / 4);
        fill(p, 0xe0e0e0ffu);
    }
    for (i = 0; i < HUES; i++) {            /* the dots of the colours */
        r = radius(v[i]);
        dot(p, at_x(p, r, 12 * i), at_y(p, r, 12 * i), 4 * Q);
    }
    fill(p, 0x101010ffu);
    for (i = 0; i < HUES; i++) {
        r = radius(v[i]);
        dot(p, at_x(p, r, 12 * i), at_y(p, r, 12 * i), 3 * Q);
        fill(p, hue[i]);
    }
    if (!all && cur < HUES) {               /* the selected colour: a large dot in an amber ring */
        r = radius(v[cur]);
        x0 = at_x(p, r, 12 * cur);
        y0 = at_y(p, r, 12 * cur);
        dot(p, x0, y0, 8 * Q);
        fill(p, PANEL_FOCUS);
        dot(p, x0, y0, 6 * Q);
        fill(p, 0x101010ffu);
        dot(p, x0, y0, 5 * Q);
        fill(p, hue[cur]);
    }
}


#define T_HALF (96 * Q)
static void draw_curve(pen *p, const u8 *h, u32 channel)   /* channel: 0 tone, 1..3 RGB row R, G, B */
{
    s32 x0 = p->cx - T_HALF, y0 = p->cy - T_HALF, x1 = p->cx + T_HALF, y1 = p->cy + T_HALF;
    u32 c, k;

    rect(p, x0 - 10 * Q, y0 - 10 * Q, x1 + 10 * Q, y1 + 10 * Q);
    fill(p, PANEL_BASE);
    rect(p, x0, y0, x1, y1);
    stroke(p, PANEL_RIM, F_1_5);
    for (k = 1; k < 4; k++) {               /* the grid at the quarters */
        rect(p, x0 + (s32)k * (T_HALF / 2), y0, x0 + (s32)k * (T_HALF / 2), y1);
        rect(p, x0, y0 + (s32)k * (T_HALF / 2), x1, y0 + (s32)k * (T_HALF / 2));
    }
    stroke(p, PANEL_GRID, F_1);
    put(p, x0, y0);                         /* the straight line */
    put(p, x1, y1);
    stroke_open(p, 0xffffff40u, F_1);
    for (c = 0; c < CURVE_N; c++)
        put(p, x0 + (s32)c * 4 * Q, y0 + (s32)h[c] * Q);
    stroke_open(p, channel == 1 ? 0xf05050ffu : channel == 2 ? 0x50d060ffu : channel == 3 ? 0x5090ffffu : 0xf0f0f0ffu, F_2_5);
    for (k = 0; k < 5; k++)                 /* the points: Black, Sh, Mid, Hi, White */
        dot(p, x0 + (s32)k * 48 * Q, y0 + (s32)h[12 * k] * Q, 5 * Q);
    fill(p, 0x101010ffu);
    for (k = 0; k < 5; k++)
        dot(p, x0 + (s32)k * 48 * Q, y0 + (s32)h[12 * k] * Q, 4 * Q);
    fill(p, 0xf0f0f0ffu);
}


static void draw_mix(pen *p, const struct editor_scene *scene, u32 sel)
{
    static const u32 col[3] = {0xf0a040ffu, 0x60d060ffu, 0x40a8f0ffu};
    const u32 *c = col;
    s32 x0 = p->cx - T_HALF, y0 = p->cy - T_HALF, x1 = p->cx + T_HALF, y1 = p->cy + T_HALF, r, h, s;
    u32 a, j;

    rect(p, x0 - 10 * Q, y0 - 10 * Q, x1 + 10 * Q, y1 + 10 * Q);
    fill(p, PANEL_BASE);
    rect(p, x0, y0, x1, y1);
    stroke(p, PANEL_RIM, F_1_5);
    rect(p, p->cx, y0, p->cx, y1);          /* the grid, 2 x 2 */
    rect(p, x0, p->cy, x1, p->cy);
    stroke(p, PANEL_GRID, F_1);
    for (a = 0; a < STEPS; a += 3)          /* the circle: strength 0 */
        polar(p, 64 * Q, a);
    stroke(p, 0xe0e0e0ffu, F_2);
    for (j = 0; j < 3; j++) {
        h = scene->mix_hue[j];
        s = scene->mix_strength[j];
        a = (u32)(48 * (s32)j + 2 * h + STEPS);
        r = (64 + 5 * s) * Q;
        put(p, p->cx, p->cy);
        put(p, at_x(p, r, a), at_y(p, r, a));
        stroke_open(p, c[j], F_2);
        dot(p, at_x(p, r, a), at_y(p, r, a), (j == sel ? 9 : 5) * Q);
        fill(p, j == sel ? 0xffffffffu : c[j]);
    }
}


#define S_R (92 * Q)
#define S_BANDS 8                           /* a power of two: no division */
#define S_LETTER (2 * Q)                    /* the labels' unit: letters 4 x 6 units, 6 apart */
#define S_UP 0xff                           /* label strokes: pen up */
#define S_END 0xfe

static void label(pen *p, const u8 *str, s32 x0, s32 y0)
{
    const u8 *c = str;
    u32 i;

    p->start = 1;
    for (i = 0; c[i] != S_END; i += 2) {
        if (c[i] == S_UP)
            p->start = 1;                   /* a new stroke, not closed */
        else
            put(p, x0 + (s32)c[i] * S_LETTER, y0 + (s32)c[i + 1] * S_LETTER);
    }
    stroke_open(p, 0xe0e0e0ffu, F_1_5);
}

static u32 to_white(u32 rgba, u32 k)        /* k / 256 of the colour, the rest white; opaque */
{
    u32 c = 0, sh;

    for (sh = 8; sh < 32; sh += 8)
        c |= ((((rgba >> sh) & 0xff) * k + 255 * (256 - k)) >> 8) << sh;
    return c | 0xff;
}

static void s_band(pen *p, u32 i, s32 r0, s32 r1)  /* wedge i (its corner at the colour) between two scales */
{
    s32 m0 = (r0 * 15826) >> 14, m1 = (r1 * 15826) >> 14;   /* the edges' middles: cos 15 degrees */

    polar(p, m0, 12 * i + STEPS - 6);
    polar(p, r0, 12 * i);
    polar(p, m0, 12 * i + 6);
    polar(p, m1, 12 * i + 6);
    polar(p, r1, 12 * i);
    polar(p, m1, 12 * i + STEPS - 6);
    end_sub(p);
}

static void tint_point(pen *p, u32 cell, s32 big)
{
    const u32 *hue = hue_tab;
    u32 c = cell & 15, st = cell >> 4;
    s32 r = 0, x, y;

    if (c >= HUES || st > 10)
        c = HUES, st = 0;                   /* none: the middle, white */
    if (st)
        r = (S_R * (s32)st * 6554) >> 16;   /* st / 10 of the way */
    x = at_x(p, r, 12 * (c < HUES ? c : 0));
    y = at_y(p, r, 12 * (c < HUES ? c : 0));
    dot(p, x, y, (big + 2) * Q);
    fill(p, 0x101010ffu);
    dot(p, x, y, big * Q);
    fill(p, st ? to_white(hue[c], 224) : 0xffffffffu);
}

static void draw_split(pen *p, const struct editor_scene *scene)
{
    const u32 *hue = hue_tab;
    u32 axis = scene->axis, k = scene->selected, i, b;
    u32 sh = scene->tint_hue[0] | (u32)scene->tint_strength[0]<<4;
    u32 hi = scene->tint_hue[1] | (u32)scene->tint_strength[1]<<4;

    rect(p, p->cx - 112 * Q, p->cy - 124 * Q, p->cx + 112 * Q, p->cy + 124 * Q);
    fill(p, PANEL_BASE);
    for (i = 0; i < HUES; i++)
        for (b = 0; b < S_BANDS; b++) {
            s_band(p, i, S_R * (s32)b / S_BANDS, S_R * (s32)(b + 1) / S_BANDS);
            fill(p, to_white(hue[i], (b + 1) * (256 / S_BANDS)));
        }
    hue_gon(p, S_R);
    stroke(p, PANEL_RIM, F_1);
    if ((axis == EDIT_SHADOWS || axis == EDIT_HIGHLIGHTS || axis == EDIT_MIDTONES) && k < HUES) {   /* the cursor: a wedge pointing in at its corner */
        polar(p, S_R + 3 * Q, 12 * k);
        polar(p, S_R + 11 * Q, 12 * k + 3);
        polar(p, S_R + 11 * Q, 12 * k + STEPS - 3);
        end_sub(p);
        fill(p, 0xffffffffu);
    }
    if (axis == EDIT_HIGHLIGHTS) {
        tint_point(p, sh, 3);
        tint_point(p, hi, 7);
    } else if (axis == EDIT_BALANCE) {
        tint_point(p, sh, 5);
        tint_point(p, hi, 5);
    } else {
        tint_point(p, hi, 3);
        tint_point(p, sh, 7);
    }
}


#define W_CELL (12 * Q)                     /* 15 cells of 12 px: 180 px */
#define W_HALF (90 * Q)

static const u8 s_g[] = { 4, 5, 3, 6, 1, 6, 0, 5, 0, 1, 1, 0, 3, 0, 4, 1, 4, 3, 2, 3, S_END, 0 };
static const u8 s_m[] = { 0, 0, 0, 6, 2, 3, 4, 6, 4, 0, S_END, 0 };
static const u8 s_b[] = { 0, 0, 0, 6, 3, 6, 4, 5, 4, 4, 3, 3, 0, 3, S_UP, 0, 3, 3, 4, 2, 4, 1, 3, 0, 0, 0, S_END, 0 };
static const u8 s_a[] = { 0, 0, 2, 6, 4, 0, S_UP, 0, 1, 2, 3, 2, S_END, 0 };

static s32 toward(s32 a, s32 b, s32 t)      /* t 0..7 of the way from a to b */
{
    s32 k = t >= 7 ? 256 : (t * 73) >> 1;

    return a + (((b - a) * k) >> 8);
}

static u32 wb_colour(s32 ab, s32 gm)        /* -7..7 each: amber, blue, green, magenta from a grey middle */
{
    s32 r = 112, g = 112, b = 112;

    if (ab > 0)
        r = toward(r, 240, ab), g = toward(g, 150, ab), b = toward(b, 30, ab);
    else if (ab < 0)
        r = toward(r, 40, -ab), g = toward(g, 110, -ab), b = toward(b, 240, -ab);
    if (gm > 0)
        r = toward(r, 50, gm), g = toward(g, 200, gm), b = toward(b, 70, gm);
    else if (gm < 0)
        r = toward(r, 220, -gm), g = toward(g, 60, -gm), b = toward(b, 190, -gm);
    return (u32)r << 24 | (u32)g << 16 | (u32)b << 8 | 0xffu;
}

static void draw_wb(pen *p, s32 ab, s32 gm)
{
    s32 x0 = p->cx - W_HALF, y0 = p->cy - W_HALF;
    s32 c, r, x, y;

    if (ab < -7 || ab > 7)
        ab = 0;
    if (gm < -7 || gm > 7)
        gm = 0;
    rect(p, p->cx - 124 * Q, p->cy - 124 * Q, p->cx + 124 * Q, p->cy + 124 * Q);
    fill(p, PANEL_BASE);
    for (r = 0; r < 15; r++)                /* y is up: row 0 is M's edge */
        for (c = 0; c < 15; c++) {
            rect(p, x0 + c * W_CELL, y0 + r * W_CELL, x0 + (c + 1) * W_CELL, y0 + (r + 1) * W_CELL);
            fill(p, wb_colour(c - 7, r - 7));
        }
    for (c = 0; c <= 15; c++) {             /* the cells' edges */
        rect(p, x0 + c * W_CELL, y0, x0 + c * W_CELL, y0 + 2 * W_HALF);
        rect(p, x0, y0 + c * W_CELL, x0 + 2 * W_HALF, y0 + c * W_CELL);
    }
    stroke(p, 0x10101080u, F_1);
    rect(p, p->cx, y0, p->cx, y0 + 2 * W_HALF);  /* the centre cross */
    rect(p, x0, p->cy, x0 + 2 * W_HALF, p->cy);
    stroke(p, 0xe0e0e0a0u, F_1);
    x = x0 + (ab + 7) * W_CELL;             /* the shift's cell: black, then white round it */
    y = y0 + (gm + 7) * W_CELL;
    rect(p, x - 2 * Q, y - 2 * Q, x + W_CELL + 2 * Q, y + W_CELL + 2 * Q);
    stroke(p, 0x000000ffu, F_4);
    rect(p, x - Q, y - Q, x + W_CELL + Q, y + W_CELL + Q);
    stroke(p, 0xffffffffu, F_2);
    dot(p, x + W_CELL / 2, y + W_CELL / 2, 2 * Q);
    fill(p, 0xffffffffu);
    label(p, s_g, p->cx - 2 * S_LETTER, p->cy + 96 * Q);
    label(p, s_m, p->cx - 2 * S_LETTER, p->cy - 108 * Q);
    label(p, s_b, p->cx - 106 * Q, p->cy - 3 * S_LETTER);
    label(p, s_a, p->cx + 98 * Q, p->cy - 3 * S_LETTER);
}

typedef struct {
    s32 ox, oy;                             /* the surface's top left, quarter pixels (y up) */
} roll;

#define RX(r, x) ((r)->ox + (s32)(x) * Q)
#define RY(r, y) ((r)->oy - (s32)(y) * Q)

static void rrect(pen *p, const roll *r, s32 x0, s32 y0, s32 x1, s32 y1)
{
    rect(p, RX(r, x0), RY(r, y1), RX(r, x1), RY(r, y0));
}

static void rpill(pen *p, const roll *r, s32 x0, s32 y0, s32 x1, s32 y1, s32 rad)   /* corners cut at 45 degrees */
{
    put(p, RX(r, x0 + rad), RY(r, y0));
    put(p, RX(r, x1 - rad), RY(r, y0));
    put(p, RX(r, x1), RY(r, y0 + rad));
    put(p, RX(r, x1), RY(r, y1 - rad));
    put(p, RX(r, x1 - rad), RY(r, y1));
    put(p, RX(r, x0 + rad), RY(r, y1));
    put(p, RX(r, x0), RY(r, y1 - rad));
    put(p, RX(r, x0), RY(r, y0 + rad));
    end_sub(p);
}

static void panel_label(pen *p,const roll *r,const char *label,int x,int y,int cap,u32 colour)
{
    (void)r;
    p->canvas->text(p->canvas->ctx,x,y,cap,colour,label);
}

static void value_at(pen *p, const roll *r, int x, int y, int value, int cap, u32 ink)
{
    char digits[5];
    u32 n = 0;
    if (value != 0) {
        digits[n++] = value < 0 ? '-' : '+';
        if (value < 0)
            value = -value;
    }
    if (value >= 10) digits[n++] = '0' + value/10;
    digits[n++] = '0' + value % 10;
    digits[n] = 0;
    panel_label(p,r,digits,x,y,cap,ink);
}

static void panel_value(pen *p, const roll *r, int x, int y, int value)
{
    value_at(p,r,x,y,value,10,PANEL_FOCUS);
}

/* A solid pointer tracks the live slider. The hollow mark below the scale
 * is the actual value that the camera's hold-OK reset would restore. */
static void scalar_panel(pen *p, const roll *r, enum editor_kind kind, int live, int reset)
{
    int limit = kind == EDIT_SHADING ? 5 : 2;
    int lo = kind == EDIT_SHARPNESS ? -5 : -limit;    /* Sharpness -5..+2: below -2 a virtual setting (stills only) */
    if (live < lo || live > limit || reset < lo || reset > limit)
        return;
    rpill(p,r,4,32,252,220,6);
    fill(p,PANEL_BASE);
    rrect(p,r,15,45,18,58);
    fill(p,PANEL_FOCUS);
    panel_label(p,r,kind == EDIT_SHADING ? "Shading" : kind == EDIT_SHARPNESS ? "Sharpness" : "Contrast",24,58,11,PANEL_TEXT);
    value_at(p,r,24,112,live,33,PANEL_TEXT);
#define SCALE_X(v) (28+((v)-lo)*200/(limit-lo))
    for (int i=lo; i<=limit; i++) {
        int x = SCALE_X(i);
        rrect(p,r,x-1,139,x+1,i == 0 ? 156 : 149);
    }
    rrect(p,r,28,137,229,139);
    fill(p,PANEL_GRID);
    int x = SCALE_X(live);
    put(p,RX(r,x-5),RY(r,125)); put(p,RX(r,x+5),RY(r,125)); put(p,RX(r,x),RY(r,135));
    fill(p,PANEL_FOCUS);
    x = SCALE_X(reset);
    put(p,RX(r,x),RY(r,155)); put(p,RX(r,x+4),RY(r,160));
    put(p,RX(r,x),RY(r,165)); put(p,RX(r,x-4),RY(r,160));
    stroke(p,PANEL_TEXT,F_1_5);
    value_at(p,r,20,182,lo,8,PANEL_TEXT);
    value_at(p,r,217,182,limit,8,PANEL_TEXT);
    rrect(p,r,15,190,241,191);
    fill(p,PANEL_RIM);
    panel_label(p,r,"Reset value",17,210,9,PANEL_TEXT);
    panel_value(p,r,215,210,reset);
}

void editor_draw(const struct editor_canvas *canvas, const struct editor_scene *scene)
{
    static pen storage;                     /* 1.7 KB off the GUI task's stack (one drawer) */
    pen *p = &storage;
    p->canvas=canvas;
    p->np=p->ns=0;
    p->start=1;
    p->cx=p->cy=128*Q;
    roll r={0,256*Q};
    u32 i, sel=scene->selected, axis=scene->axis;
    u8 points[CURVE_N];
    const char *title;
    if (scene->kind >= EDIT_SHADING && scene->kind <= EDIT_CONTRAST) {
        scalar_panel(p,&r,scene->kind,scene->value,scene->reset);
        return;
    }
    rpill(p, &r, 3, 3, 253, 253, 6);
    fill(p, PANEL_BASE);
    if (scene->kind == EDIT_WHEEL) {
        for (i = 0; i < HUES; i++) {
            int value = scene->wheel[i];
            points[i] = value < -7 ? 0 : value > 7 ? 14 : value+7;
        }
        draw_wheel(p, points, sel, sel == 255);
        title = axis == 1 ? "Hue" : axis == 2 ? "Lightness" : "Saturation";
        if (sel < HUES) {
            static const char sectors[HUES][13] = {"Yellow","Orange","Orange-red","Red","Magenta","Violet",
                "Blue","Blue-cyan","Cyan","Green-cyan","Green","Yellow-green"};
            panel_label(p,&r,sectors[sel],14,245,9,PANEL_TEXT);
            panel_value(p,&r,221,245,(int)points[sel] - 7);
        } else {
            panel_label(p,&r,sel == 255 ? "All colours" : "Select colour",14,245,9,PANEL_TEXT);
        }
    } else if (scene->kind == EDIT_CURVE) {
        for (i = 0; i < CURVE_N; i++) {
            u32 height = scene->curve[i];
            points[i] = height > 192 ? 192 : height;
        }
        draw_curve(p,points,sel);
        title = sel == 1 ? "Red curve" : sel == 2 ? "Green curve" : sel == 3 ? "Blue curve" : "Tone curve";
        /* A small input-luminance scale, aligned to the actual graph endpoints. */
        for (i = 0; i < 16; i++) {
            u32 level = 23 + 14*i;
            rrect(p,&r,32+i*12,236,44+i*12,241);
            fill(p,(level << 24) | (level << 16) | (level << 8) | 255);
        }
    } else if (scene->kind == EDIT_MIX) {
        draw_mix(p,scene,sel);
        title = sel == 0 ? "Red mix" : sel == 1 ? "Green mix" : sel == 2 ? "Blue mix" : "Colour mix";
        if (sel < 3) {
            panel_label(p,&r,"Hue",16,245,9,PANEL_TEXT);
            panel_value(p,&r,55,245,scene->mix_hue[sel]);
            panel_label(p,&r,"Strength",136,245,9,PANEL_TEXT);
            panel_value(p,&r,213,245,scene->mix_strength[sel]);
        }
    } else if (scene->kind == EDIT_SPLIT) {
        draw_split(p,scene);
        title = "Split toning";
        panel_label(p,&r,axis == EDIT_HIGHLIGHTS ? "Highlights" : axis == EDIT_BALANCE ? "Balance" : axis == EDIT_MIDTONES ? "Midtones" : "Shadows",16,245,10,PANEL_TEXT);
        int balance = scene->balance;
        int strength = scene->tint_strength[axis == EDIT_HIGHLIGHTS];
        panel_value(p,&r,219,245,axis == EDIT_BALANCE ? (balance < -5 || balance > 5 ? 0 : balance) : (strength > 10 ? 0 : strength));
    } else {
        draw_wb(p,scene->ab,scene->gm);
        title = "White balance";
        panel_label(p,&r,"A-B",16,245,9,PANEL_TEXT);
        panel_label(p,&r,"G-M",146,245,9,PANEL_TEXT);
        panel_value(p,&r,60,245,scene->ab);
        panel_value(p,&r,190,245,scene->gm);
    }
    rrect(p,&r,13,11,16,22);
    fill(p,PANEL_FOCUS);
    panel_label(p,&r,title,22,22,10,PANEL_TEXT);
}
