/* Caduceus for OM-5 Mark II (E148 1.1): the colour wheel drawn by the camera's graphics engine (GPU probe g1).
 * NOT tested on a camera. Its GUI half is exercised in OM-Emu; this drawing runs there only on a bench (the OpenVG
 * calls answered by a software stand-in, tests/gpu_vg_standin.mjs).
 *
 * Derived from OMKit's src/platform/om5m2/fw1100/editor.c and edtrig.h (necrostaz/omkit at cc55893),
 * Copyright 2026 The OMKit Authors, licensed under the Apache License, Version 2.0. Changed for Caduceus by xulfr and
 * contributors (2026-11-29): only the Color/Vivid drawing is kept (no Color/Level, tone curve or film look); the values
 * are this project's -7..+7 on the active axis (Saturation, Hue or Lightness) rather than -5..+5 saturations; a
 * calibration overlay is added; the shared block is this project's (cardblock/gpu.s); the code calls the firmware
 * through cardblock/gpu.s's thunks.
 *
 * How it is reached (research/OM5II-GPU-PROBE-G1-2026-11-29.md): the item handler word of 5374 makes the GUI order the
 * Color Creator drawing for our colour page (cardblock/gpu.s gpu_item, CPU 0, GUI task), and the Color Creator
 * renderer's entry on CPU 1 (gpu.s gv_c3d in flash) calls gw_draw. gw_draw returns 1 when it drew the frame, 0 to let
 * the native Color Creator code run.
 *
 * gw_draw runs on CPU 1 in the firmware's C3D_MAIN task. As in OMKit: it reads the shared block only through the
 * uncached alias, its constant tables through the uncached alias of the card block, writes its path data into a
 * fixed buffer in free DRAM (uncached), keeps the sines on its stack, uses no floating point (float parameters are bit
 * patterns), no division but one wrap, and calls nothing but the firmware's OpenVG / EGL entries.
 *
 * Built with GCC 13.3.0 for mn10300-elf: tools/mkgpuwheel.py writes cardblock/gpu_wheel.s, which is committed, so the
 * card block builds with binutils alone. Plain C, no headers. */

typedef unsigned int u32;
typedef int s32;
typedef unsigned short u16;
typedef short s16;
typedef unsigned char u8;
typedef signed char s8;

#ifndef UNCACHED
#define UNCACHED 0x40000000u                /* cached 0x6..., uncached 0xa... */

#endif

/* The shared block (cardblock/gpu.s keeps the same numbers): words, uncached only */
#define SH_ADDR 0xa3710040u
#define SH_MAGIC 0
#define SH_MODE 1                           /* 0 off; 1 / 2 the wheel, 3 / 4 the tone / RGB curve, 5 / 6 Color Mix,
                                             * 7 / 8 Split toning, 9 / 10 WB Compensation, 11 / 12 blank: a Color
                                             * Profile row with no drawing, kept on so the GUI does not end the
                                             * background there (with marks / alone), 13 / 14 the film roll on the
                                             * Picture Mode row (dev13: VALS the look's 12 name bytes, CUR its index,
                                             * 255 none | the bank's count << 8 | the profile << 16) */
#define SH_SEQ 3                            /* odd while the GUI task writes VALS..CUR */
#define SH_VALS 4                           /* 3 words: value + 7 (0..14) of colour i in byte i, Yellow first, clockwise */
#define SH_CUR 7                            /* the selected colour 0..11, 255 all, 254 none | the axis << 16 */
#define SH_DRAWN 8                          /* frames drawn here */
#define SH_FAILED 9                         /* frames left to the native code: no snapshot, no surface, no objects */
#define SH_RENDERS 10                       /* calls with the block valid */
#define SH_GUI 11                           /* the GUI state the last call saw (bytes 0, 1) */
#define SH_CURVE 16                         /* 13 words: the tone curve's height 0..192 at 49 columns, a byte each */
#define CURVE_N 49
#define MAGIC 0x31555047u                   /* "GPU1" */
#define WORK_ADDR 0xa3710100u               /* the path data: MAX_SEG segment bytes, then MAX_PTS points of 2 x s16 */
#define GUI_STATE 0xa234f838u               /* uncached: group, state; 04 18 the direct Picture Mode screen (OMKit) */
#define SURFACE_W 0x625b475cu               /* C3D_MAIN's surface size (its own globals, on CPU 1) */
#define SURFACE_H 0x625b4760u

u32 cb_vg_create_path(void);               /* the firmware's vgCreatePath(0, S_16, 0.25, 0, 352, 640, ALL) */
void cb_vg_clear_path(u32 path, u32 caps);
void cb_vg_append(u32 path, u32 nseg, const u8 *seg, const void *data);
void cb_vg_draw_path(u32 path, u32 modes);
void cb_vg_destroy_path(u32 path);
u32 cb_vg_create_paint(void);
void cb_vg_set_color(u32 paint, u32 rgba);
void cb_vg_set_paint(u32 paint, u32 modes);
void cb_vg_destroy_paint(u32 paint);
void cb_vg_seti(u32 type, u32 value);
void cb_vg_setfv(u32 type, u32 count, const u32 *values);
void cb_vg_setf(u32 type, u32 value);       /* value: the bits of a float */
void cb_vg_load_identity(void);
void cb_vg_clear(u32 x, u32 y, u32 w, u32 h);
void cb_c3d_swap(void);                     /* the renderer's own end: eglSwapBuffers of its display and surface */

#define VG_MATRIX_MODE 0x1100
#define VG_MATRIX_PATH_USER_TO_SURFACE 0x1400
#define VG_FILL_RULE 0x1101
#define VG_NON_ZERO 0x1901
#define VG_BLEND_MODE 0x1104
#define VG_BLEND_SRC_OVER 0x2001
#define VG_MASKING 0x1130
#define VG_SCISSORING 0x1131
#define VG_CLEAR_COLOR 0x1121
#define VG_PATH_CAPABILITY_ALL 0xfff
#define VG_STROKE_PATH 1
#define VG_FILL_PATH 2
#define VG_STROKE_LINE_WIDTH 0x1110
#define VG_STROKE_CAP_STYLE 0x1111
#define VG_CAP_BUTT 0x1700
#define VG_STROKE_JOIN_STYLE 0x1112
#define VG_JOIN_ROUND 0x1801
#define F_1 0x3f800000u                     /* 1.0f, 1.5f, 2.5f: stroke widths in pixels */
#define F_1_5 0x3fc00000u
#define F_2_5 0x40200000u
#define F_2 0x40000000u
#define F_4 0x40800000u
#define VG_MOVE_TO_ABS 2
#define VG_LINE_TO_ABS 4
#define VG_CLOSE_PATH 0

/* Common inks of the cassette library. The channel and tint samples retain
 * their colour meaning inside this frame. */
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
/* Sizes: the camera puts the 256 x 256 surface at about x 420..676, y 112..368 of the 720 x 480 screen, between OM's
 * "Color" label above and "Vivid" below (v0.3.0-dev3 photo); OMKit's 125 px frame touched both, so 112 px */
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
    u32 path, paint, color;                 /* color: the paint's colour now, 0 - not set */
    u8 *seg;
    s16 *xy;
    u32 ns, np, start;                      /* start: the next point begins a subpath */
    s32 cx, cy;                             /* centre, quarter pixels */
    s16 sin[SIN_N];                         /* the frame's own copy of the quarter sine table */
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
    a = wrap(a);
    if (a <= QUARTER)
        return p->sin[a];
    if (a <= 2 * QUARTER)
        return p->sin[2 * QUARTER - a];
    if (a <= 3 * QUARTER)
        return -p->sin[a - 2 * QUARTER];
    return -p->sin[STEPS - a];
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

static void paint(pen *p, u32 rgba, u32 mode, u32 width)
{
    end_sub(p);
    if (p->np >= (mode == VG_FILL_PATH ? 3u : 2u)) {
        cb_vg_clear_path(p->path, VG_PATH_CAPABILITY_ALL);
        cb_vg_append(p->path, p->ns, p->seg, p->xy);
        if (rgba != p->color)
            cb_vg_set_color(p->paint, rgba);
        p->color = rgba;
        if (mode == VG_STROKE_PATH)
            cb_vg_setf(VG_STROKE_LINE_WIDTH, width);
        cb_vg_draw_path(p->path, mode);
    }
    p->ns = p->np = 0;
}

/* An open path stroked (the curve): no closing segment */
static void stroke_open(pen *p, u32 rgba, u32 width)
{
    p->start = 1;
    paint(p, rgba, VG_STROKE_PATH, width);
}

static void fill(pen *p, u32 rgba)
{
    paint(p, rgba, VG_FILL_PATH, 0);
}

static void stroke(pen *p, u32 rgba, u32 width)
{
    paint(p, rgba, VG_STROKE_PATH, width);
}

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
    const volatile u32 *hue = (const volatile u32 *)((u32)hue_tab + UNCACHED);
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
        dot(p, x0, y0, 7 * Q);
        fill(p, PANEL_FOCUS);
        dot(p, x0, y0, 6 * Q);
        fill(p, 0x101010ffu);
        dot(p, x0, y0, 5 * Q);
        fill(p, hue[cur]);
    }
}

/* The tone curve (item 5375 on the tone row), in OMKit's style for its curve item: a dark backing, the frame, the grid
 * at the quarters (as our CPU page), the straight line, the curve and a dot on each of its five points (Black, Shadows,
 * Midtones, Highlights, White). The curve is the CPU page's own: 49 heights from gfx_curve (cardblock/gfx.s), 4 px
 * apart, so both draw the same shape. 192 x 192 round the surface's centre */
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

/* Color Mix (the RGB tone editor's Mix row), as the OM-3's: a circle, and for red, green and blue a spoke from the
 * centre to a handle whose angle follows its hue (toward the next colour, R -> G -> B, 5 degrees a step) and whose
 * distance follows its strength (5 px a step), in the colour's own colour; the selected colour's handle large and
 * white. raw: six 4-bit values h R, s R, h G, s G, h B, s B (two's complement, -7..+7); sel 0..2 */
static s32 nib(u32 raw, u32 k)
{
    s32 v = (s32)((raw >> (4 * k)) & 15);
    return v >= 8 ? v - 16 : v;
}

static void draw_mix(pen *p, u32 raw, u32 sel)
{
    static const u32 col[3] = {0xf0a040ffu, 0x60d060ffu, 0x40a8f0ffu};
    const volatile u32 *c = (const volatile u32 *)((u32)col + UNCACHED);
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
        h = nib(raw, 2 * j);
        s = nib(raw, 2 * j + 1);
        a = (u32)(48 * (s32)j + 2 * h + STEPS);
        r = (64 + 5 * s) * Q;
        put(p, p->cx, p->cy);
        put(p, at_x(p, r, a), at_y(p, r, a));
        stroke_open(p, c[j], F_2);
        dot(p, at_x(p, r, a), at_y(p, r, a), (j == sel ? 9 : 5) * Q);
        fill(p, j == sel ? 0xffffffffu : c[j]);
    }
}

/* Split toning, as the OM-3's: the 12-gon of the colours, each colour fading to white at the centre (S_BANDS flat
 * bands a wedge: the firmware's paints here are flat colours), "Color" above and "Tint" below, and the tint point at
 * its colour's angle and its strength's distance (0 in the middle, 10 at the corner). vals: byte 0 the Shadow tint
 * cell, byte 1 the Highlight one (colour 0..11 in the low nibble, strength 0..10 in the high one; else none), byte 2
 * Tone Balance + 5. cur: the cursor colour 0..11 | the axis << 16 (3 Shadows, 5 Highlights, 6 Balance). The page's
 * own tint is the large point, the other a small one; on Balance both are medium; the cursor colour has a mark
 * outside its corner on the tint pages */
#define S_R (92 * Q)
#define S_BANDS 8                           /* a power of two: no division */
#define S_LETTER (2 * Q)                    /* the labels' unit: letters 4 x 6 units, 6 apart */
#define S_UP 0xff                           /* label strokes: pen up */
#define S_END 0xfe

static void label(pen *p, const u8 *str, s32 x0, s32 y0)
{
    const volatile u8 *c = (const volatile u8 *)((u32)str + UNCACHED);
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
    const volatile u32 *hue = (const volatile u32 *)((u32)hue_tab + UNCACHED);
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

static void draw_split(pen *p, u32 vals, u32 cur)
{
    const volatile u32 *hue = (const volatile u32 *)((u32)hue_tab + UNCACHED);
    u32 axis = cur >> 16, k = cur & 0xff, sh = vals & 0xff, hi = (vals >> 8) & 0xff, i, b;

    rect(p, p->cx - 112 * Q, p->cy - 124 * Q, p->cx + 112 * Q, p->cy + 124 * Q);
    fill(p, PANEL_BASE);
    for (i = 0; i < HUES; i++)
        for (b = 0; b < S_BANDS; b++) {
            s_band(p, i, S_R * (s32)b / S_BANDS, S_R * (s32)(b + 1) / S_BANDS);
            fill(p, to_white(hue[i], (b + 1) * (256 / S_BANDS)));
        }
    hue_gon(p, S_R);
    stroke(p, PANEL_RIM, F_1);
    if ((axis == 3 || axis == 5) && k < HUES) {   /* the cursor: a wedge pointing in at its corner */
        polar(p, S_R + 3 * Q, 12 * k);
        polar(p, S_R + 11 * Q, 12 * k + 3);
        polar(p, S_R + 11 * Q, 12 * k + STEPS - 3);
        end_sub(p);
        fill(p, 0xffffffffu);
    }
    if (axis == 5) {
        tint_point(p, sh, 3);
        tint_point(p, hi, 7);
    } else if (axis == 6) {
        tint_point(p, sh, 5);
        tint_point(p, hi, 5);
    } else {
        tint_point(p, hi, 3);
        tint_point(p, sh, 7);
    }
}

/* WB Compensation (the WB row, dev9), as OM's WB grid editor: 15 x 15 cells coloured from the axes' colours (G green
 * up, M magenta down, B blue left, A amber right, grey in the middle), the centre cross, the shift's cell framed in
 * white, the letters at the edges. vals: byte 0 the A-B shift + 7 (B < 7 < A), byte 1 the G-M shift + 7 (M < 7 < G) */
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

static void draw_wb(pen *p, u32 vals)
{
    s32 ab = (s32)(vals & 0xff) - 7, gm = (s32)((vals >> 8) & 0xff) - 7, x0 = p->cx - W_HALF, y0 = p->cy - W_HALF;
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

/* ---- The film roll on the Picture Mode row (v0.3.0-dev13) ----
 * A Color Profile slot's look as a 35 mm cassette: the cassette upright on the left in the look's colour with its
 * number on a dark badge, the film pulled out of its lip to the right with the look's name printed on it, and under
 * the film "[INFO] Next look": INFO steps the slot to the next look (hsl.s container_info). A slot with no look yet:
 * a grey cassette, "No look" and "[INFO] Load look". The layout is in pixels of the 256 x 256 surface, y down from
 * its top left (RX / RY turn them into quarter pixels, y up); the camera puts the surface at about x 420..676,
 * y 112..368 of the screen (v0.3.0-dev3), so everything stays above y 196 (screen 308), clear of OM's
 * "Reset OK Hold" hint at the bottom right, and the name in the title under it stays OM's. Text: roll_font.h. */
#include "roll_font.h"

#define R_LOOKS 10
static const u32 roll_tab[R_LOOKS] = {      /* cassette colours by look number, as film boxes */
    0xe5b52affu, 0xd2492affu, 0x2f8f5bffu, 0x2f6fb5ffu, 0x8d4fa8ffu,
    0xc8a165ffu, 0x1f9aa0ffu, 0xe07b26ffu, 0xb8b8b0ffu, 0x34343affu,
};
static const u8 r_next[] = "Next look";
static const u8 r_load[] = "Load look";
static const u8 r_none[] = "No look";
static const u8 r_info[] = "INFO";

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

static u32 r_char(u32 c)                    /* what the font has: printable ASCII; '@' and the rest show '?' */
{
    return c >= 32 && c <= 126 && c != 64 ? c : 63;
}

/* The width of n characters at scale s (quarter pixels per font unit, Q8) */
static s32 text_w(const u8 *t, u32 n, s32 s)
{
    const volatile u8 *adv = (const volatile u8 *)((u32)rf_adv + UNCACHED);
    s32 w = 0;
    u32 i;

    for (i = 0; i < n; i++)
        w += adv[r_char(t[i]) - 32];
    return (w * s) >> 8;
}

/* n characters from x (quarter pixels; centred on x when centre), baseline y, at scale s, shrunk to maxw; each
 * glyph's contours filled once, non-zero */
static void text(pen *p, const u8 *t, u32 n, s32 x, s32 y, s32 s, s32 maxw, u32 centre, u32 rgba)
{
    const volatile u8 *adv = (const volatile u8 *)((u32)rf_adv + UNCACHED);
    const volatile u16 *off = (const volatile u16 *)((u32)rf_off + UNCACHED);
    const volatile s8 *d = (const volatile s8 *)((u32)rf_data + UNCACHED);
    u32 i, c, nc, np, k;
    s32 w = text_w(t, n, s), at;

    while (w > maxw && s > 64) {
        s -= s >> 4;
        w = text_w(t, n, s);
    }
    if (centre)
        x -= w >> 1;
    for (i = 0; i < n; i++) {
        c = r_char(t[i]) - 32;
        at = off[c];
        nc = (u8)d[at++];
        for (; nc; nc--) {
            np = (u8)d[at++];
            for (k = 0; k < np; k++, at += 2)
                put(p, x + ((d[at] * s) >> 8), y + ((d[at + 1] * s) >> 8));
            end_sub(p);
        }
        fill(p, rgba);
        x += (adv[c] * s) >> 8;
    }
}

static u32 slen(const u8 *t, u32 max)       /* a string's length up to its 0, at most max */
{
    u32 n = 0;

    while (n < max && t[n])
        n++;
    return n;
}

static u32 light(u32 rgba, u32 k)           /* toward white by k / 256 */
{
    return to_white(rgba, 256 - k);
}

/* Scales: a cap height of h pixels is h * Q * 256 / RF_CAP (constants, worked out by the compiler) */
#define CAP(h) ((s32)((h) * Q * 256 / RF_CAP))

static void draw_roll(pen *p, u32 vals[3], u32 cur)
{
    const volatile u32 *tab = (const volatile u32 *)((u32)roll_tab + UNCACHED);
    const volatile u8 *next = (const volatile u8 *)((u32)r_next + UNCACHED);
    const volatile u8 *load = (const volatile u8 *)((u32)r_load + UNCACHED);
    const volatile u8 *none = (const volatile u8 *)((u32)r_none + UNCACHED);
    const volatile u8 *info = (const volatile u8 *)((u32)r_info + UNCACHED);
    roll r;
    u8 name[12], num[3], hint[10];
    u32 idx = cur & 0xff, i, n, body, ink, have = idx < 255;
    s32 x;

    r.ox = p->cx - 128 * Q;
    r.oy = p->cy + 128 * Q;
    for (i = 0; i < 12; i++)
        name[i] = (u8)(vals[i / 4] >> (8 * (i % 4)));
    n = slen(name, 12);
    if (!have || !n) {                      /* no look, or a look without a name */
        for (i = 0; i < 8; i++)
            name[i] = none[i];
        n = slen(name, 8);
    }
    for (i = 0; i < 10; i++)
        hint[i] = have ? next[i] : load[i];
    body = 0x6a6a6affu;
    if (have) {
        for (i = idx; i >= R_LOOKS; i -= R_LOOKS)
            ;
        body = tab[i];
    }
    ink = ((body >> 24) * 3 + ((body >> 16) & 0xff) * 6 + ((body >> 8) & 0xff)) > 1300 ? 0x141210ffu : 0xf2eee4ffu;

    /* the film: base, the leader's cut end, sprocket holes, the name */
    put(p, RX(&r, 98), RY(&r, 62));
    put(p, RX(&r, 236), RY(&r, 62));
    put(p, RX(&r, 248), RY(&r, 74));
    put(p, RX(&r, 248), RY(&r, 112));
    put(p, RX(&r, 230), RY(&r, 120));
    put(p, RX(&r, 230), RY(&r, 158));
    put(p, RX(&r, 98), RY(&r, 158));
    end_sub(p);
    fill(p, 0x4a3826ffu);
    rrect(p, &r, 98, 62, 236, 64);          /* a lighter edge along the top */
    fill(p, 0x6c5638ffu);
    for (x = 104; x + 6 <= 226; x += 12) {
        rrect(p, &r, x, 67, x + 6, 74);
        rrect(p, &r, x, 146, x + 6, 153);
    }
    fill(p, 0x0b0b0bffu);
    text(p, name, n, RX(&r, 164), RY(&r, 120), CAP(20), 124 * Q, 1, 0xf6e9c8ffu);

    /* the cassette: the lip the film leaves by, the caps, the spool's end, the body with its shading */
    rrect(p, &r, 90, 54, 100, 166);
    fill(p, 0x1a1a1affu);
    rrect(p, &r, 50, 22, 68, 36);
    fill(p, 0x9a9a9affu);
    rpill(p, &r, 18, 33, 98, 47, 4);
    rpill(p, &r, 18, 173, 98, 187, 4);
    fill(p, 0x3c3c3cffu);
    rrect(p, &r, 22, 36, 94, 38);
    rrect(p, &r, 22, 176, 94, 178);
    fill(p, 0x5c5c5cffu);
    rrect(p, &r, 24, 47, 92, 173);
    fill(p, body);
    rrect(p, &r, 24, 47, 32, 173);
    fill(p, dim(body, 170));
    rrect(p, &r, 78, 47, 84, 173);
    fill(p, light(body, 70));

    /* the badge: the look's number (1..), or "-" */
    rpill(p, &r, 36, 88, 80, 132, 13);     /* an octagon */
    fill(p, 0x141210ffu);
    if (have) {
        idx++;
        n = 0;
        if (idx >= 100)
            idx = 99;
        if (idx >= 10) {
            for (i = 0; idx >= 10; idx -= 10)
                i++;
            num[n++] = (u8)('0' + i);
        }
        num[n++] = (u8)('0' + idx);
    } else {
        num[0] = '-';
        n = 1;
    }
    text(p, num, n, RX(&r, 58), RY(&r, 120), CAP(20), 38 * Q, 1,
         !have ? 0xb0b0b0ffu : ink == 0x141210ffu ? body : 0xdcdad2ffu);   /* a dark cassette: a light number */
    if (have) {                             /* "of N" under the badge, in the body's ink */
        idx = (cur >> 8) & 0xff;
        num[0] = 'o';
        num[1] = 'f';
        n = 2;
        text(p, num, n, RX(&r, 47), RY(&r, 154), CAP(9), 20 * Q, 1, ink);
        n = 0;
        if (idx >= 10) {
            for (i = 0; idx >= 10; idx -= 10)
                i++;
            num[n++] = (u8)('0' + i);
        }
        num[n++] = (u8)('0' + idx);
        text(p, num, n, RX(&r, 68), RY(&r, 154), CAP(9), 20 * Q, 1, ink);
    }

    /* the hint under the film: OM's key style, a light box with dark "INFO", then the action */
    rpill(p, &r, 104, 172, 146, 192, 4);
    fill(p, 0xf0f0f0ffu);
    for (i = 0; i < 4; i++)
        name[i] = info[i];
    text(p, name, 4, RX(&r, 125), RY(&r, 187), CAP(11), 38 * Q, 1, 0x101010ffu);
    text(p, hint, slen(hint, 10), RX(&r, 152), RY(&r, 188), CAP(13), 90 * Q, 0, 0xf4f4f4ffu);
}

/* Probe g1's calibration marks, for a photo of the camera's screen: the surface's edge (2 px, white), a cross at its
 * centre and a 12 x 12 square in each corner - top left red, top right green, bottom left blue, bottom right yellow -
 * so the photo shows where the surface lands, its size and whether it is mirrored */
static void draw_marks(pen *p, s32 w, s32 h)
{
    s32 c = 12 * Q;

    rect(p, 0, 0, w, h);
    stroke(p, 0xffffffffu, F_4);            /* half of it is outside the surface: 2 px seen */
    rect(p, p->cx - 10 * Q, p->cy - Q / 2, p->cx + 10 * Q, p->cy + Q / 2);
    rect(p, p->cx - Q / 2, p->cy - 10 * Q, p->cx + Q / 2, p->cy + 10 * Q);
    fill(p, 0xffffffffu);
    rect(p, 2 * Q, h - 2 * Q - c, 2 * Q + c, h - 2 * Q);            /* y is up: top left is (0, h) */
    fill(p, 0xff2020ffu);
    rect(p, w - 2 * Q - c, h - 2 * Q - c, w - 2 * Q, h - 2 * Q);
    fill(p, 0x20e020ffu);
    rect(p, 2 * Q, 2 * Q, 2 * Q + c, 2 * Q + c);
    fill(p, 0x3060ffffu);
    rect(p, w - 2 * Q - c, 2 * Q, w - 2 * Q, 2 * Q + c);
    fill(p, PANEL_FOCUS);
}

/* Literal captions are in card rodata. Copy only their visible bytes through
 * the CPU 1 alias. Dynamic numeric strings are already on the caller's stack. */
static void panel_label(pen *p, const roll *r, const char *literal, int x, int y, int cap, u32 colour)
{
    const volatile u8 *source = (const volatile u8 *)((u32)literal + UNCACHED);
    u8 buf[18];
    u32 n = 0;
    while (n < sizeof(buf) && source[n]) {
        buf[n] = source[n];
        n++;
    }
    text(p, buf, n, RX(r,x), RY(r,y), CAP(cap), 165*Q, 0, colour);
}

static void panel_value(pen *p, const roll *r, int x, int y, int value)
{
    u8 digits[3];
    u32 n = 0;
    if (value != 0) {
        digits[n++] = value < 0 ? '-' : '+';
        if (value < 0)
            value = -value;
    }
    if (value >= 10)
        digits[n++] = '1';
    digits[n++] = '0' + value % 10;
    text(p, digits, n, RX(r,x), RY(r,y), CAP(10), 28*Q, 0, PANEL_FOCUS);
}

static void editor(pen *p, u32 mode, const u32 vals[3], u32 cur, const u32 curve[13])
{
    roll r = {p->cx - 128*Q, p->cy + 128*Q};
    u32 i, sel = cur & 255, axis = cur >> 16;
    u8 points[CURVE_N];
    const char *title;

    rpill(p, &r, 3, 3, 253, 253, 6);
    fill(p, PANEL_BASE);
    if (mode <= 2) {
        for (i = 0; i < HUES; i++) {
            u32 value = (vals[i/4] >> (8*(i%4))) & 255;
            points[i] = value > 14 ? 14 : value;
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
    } else if (mode <= 4) {
        for (i = 0; i < CURVE_N; i++) {
            u32 height = (curve[i/4] >> (8*(i%4))) & 255;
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
    } else if (mode <= 6) {
        draw_mix(p,vals[0],sel-1);
        title = sel == 1 ? "Red mix" : sel == 2 ? "Green mix" : sel == 3 ? "Blue mix" : "Colour mix";
        if (sel >= 1 && sel <= 3) {
            panel_label(p,&r,"Hue",16,245,9,PANEL_TEXT);
            panel_value(p,&r,55,245,nib(vals[0],2*(sel-1)));
            panel_label(p,&r,"Strength",136,245,9,PANEL_TEXT);
            panel_value(p,&r,213,245,nib(vals[0],2*(sel-1)+1));
        }
    } else if (mode <= 8) {
        draw_split(p,vals[0],cur);
        title = "Split toning";
        panel_label(p,&r,axis == 5 ? "Highlights" : axis == 6 ? "Balance" : "Shadows",16,245,10,PANEL_TEXT);
        int balance = (int)((vals[0] >> 16) & 255) - 5;
        int strength = (vals[0] >> (axis == 5 ? 12 : 4)) & 15;
        panel_value(p,&r,219,245,axis == 6 ? (balance < -5 || balance > 5 ? 0 : balance) : (strength > 10 ? 0 : strength));
    } else {
        draw_wb(p,vals[0]);
        title = "White balance";
        panel_label(p,&r,"A-B",16,245,9,PANEL_TEXT);
        panel_label(p,&r,"G-M",146,245,9,PANEL_TEXT);
        u32 ab = vals[0] & 255, gm = (vals[0] >> 8) & 255;
        panel_value(p,&r,60,245,ab > 14 ? 0 : (int)ab-7);
        panel_value(p,&r,190,245,gm > 14 ? 0 : (int)gm-7);
    }
    rrect(p,&r,13,11,16,22);
    fill(p,PANEL_FOCUS);
    panel_label(p,&r,title,22,22,10,PANEL_TEXT);
}

/* CPU 1, from gv_c3d (flash) at the Color Creator renderer's entry. 1: drawn and swapped; 0: the native code */
u32 gw_draw(void)
{
    volatile u32 *e = (volatile u32 *)SH_ADDR;
    const volatile u8 *g = (const volatile u8 *)GUI_STATE;
    const volatile s16 *sq = (const volatile s16 *)((u32)sin_q + UNCACHED);
    u32 s = 0, mode = 0, cur = 0, k, i, w, h, vals[3], curve[13];
    u32 zero[4];
    pen p;

    if (e[SH_MAGIC] != MAGIC)
        return 0;
    e[SH_RENDERS]++;
    e[SH_GUI] = g[0] | (u32)g[1] << 8;
    if (g[0] != 0x04 || g[1] != 0x18)       /* not the Picture Mode screen: the native drawing */
        return 0;
    for (k = 0; k < 3; k++) {
        s = e[SH_SEQ];
        if (s & 1)
            continue;
        mode = e[SH_MODE];
        for (i = 0; i < 3; i++)
            vals[i] = e[SH_VALS + i];
        cur = e[SH_CUR];
        for (i = 0; i < 13; i++)
            curve[i] = e[SH_CURVE + i];
        if (e[SH_SEQ] == s)
            break;
    }
    if (mode < 1 || mode > 14)              /* not ours (also Color Creator's own item): the native ring */
        return 0;
    w = *(volatile u32 *)SURFACE_W;
    h = *(volatile u32 *)SURFACE_H;
    if (k == 3 || w < 256 || h < 256 || w > 1024 || h > 1024) {
        e[SH_FAILED]++;
        return 0;
    }
    p.seg = (u8 *)WORK_ADDR;
    p.xy = (s16 *)(WORK_ADDR + MAX_SEG);
    p.ns = p.np = 0;
    p.start = 1;
    p.color = 0;
    p.cx = (s32)(w * Q / 2);
    p.cy = (s32)(h * Q / 2);
    for (i = 0; i < SIN_N; i++)             /* the sines: once from the block, then from the stack */
        p.sin[i] = sq[i];
    p.path = cb_vg_create_path();
    if (!p.path) {
        e[SH_FAILED]++;
        return 0;
    }
    p.paint = cb_vg_create_paint();
    if (!p.paint) {
        cb_vg_destroy_path(p.path);
        e[SH_FAILED]++;
        return 0;
    }
    for (k = 0; k < 4; k++)
        zero[k] = 0;
    cb_vg_setfv(VG_CLEAR_COLOR, 4, zero);
    cb_vg_clear(0, 0, w, h);
    cb_vg_seti(VG_MATRIX_MODE, VG_MATRIX_PATH_USER_TO_SURFACE);
    cb_vg_load_identity();
    cb_vg_seti(VG_FILL_RULE, VG_NON_ZERO);
    cb_vg_seti(VG_BLEND_MODE, VG_BLEND_SRC_OVER);
    cb_vg_seti(VG_MASKING, 0);
    cb_vg_seti(VG_SCISSORING, 0);
    cb_vg_seti(VG_STROKE_CAP_STYLE, VG_CAP_BUTT);
    cb_vg_seti(VG_STROKE_JOIN_STYLE, VG_JOIN_ROUND);
    cb_vg_set_paint(p.paint, VG_FILL_PATH | VG_STROKE_PATH);
    if (mode >= 13) {
        draw_roll(&p, vals, cur);
    } else if (mode >= 11) {
        /* blank: the cleared surface only */
    } else {
        editor(&p,mode,vals,cur,curve);
    }
    if (mode & 1)
        draw_marks(&p, (s32)(w * Q), (s32)(h * Q));
    cb_vg_destroy_paint(p.paint);
    cb_vg_destroy_path(p.path);
    cb_c3d_swap();
    e[SH_DRAWN]++;
    return 1;
}
