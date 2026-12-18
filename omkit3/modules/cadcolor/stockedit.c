/* Stock picture modes' own settings (stockedit.h) */
#include "stockedit.h"

/* Contrast, Sharpness, Saturation, Gradation of the colour modes, by UI number (picture-modes.md 4.5) */
static const struct { u8 mode; u16 c, s, sat, grad; } se_colour[] = {
    {7, 295, 296, 297, 310}, {0, 117, 118, 119, 311}, {1, 120, 121, 122, 312}, {2, 123, 124, 125, 313},
    {5, 181, 182, 183, 314},
};
/* Each ART filter's effect setting and the codes it offers; the monochrome ones' filter and toning (0: none) */
static const struct { u8 mode; u16 effect, set, filter, toning; } se_art[] = {
    {29, 369, 0xff, 0, 0}, {30, 868, 0xff, 0, 0},           /* Pop Art I, II */
    {9, 373, 0x31, 0, 0},                                   /* Soft Focus */
    {31, 374, 0xdf, 0, 0}, {32, 869, 0xdf, 0, 0},           /* Pale & Light Color I, II */
    {11, 377, 0xc9, 0, 0},                                  /* Light Tone */
    {33, 370, 0x1d, 460, 462}, {34, 870, 0x1d, 882, 884},   /* Grainy Film I, II */
    {35, 371, 0x09, 0, 0}, {36, 871, 0x09, 0, 0}, {37, 872, 0x09, 0, 0},   /* Pin Hole I, II, III */
    {38, 378, 0x09, 0, 0}, {39, 873, 0x09, 0, 0},           /* Diorama I, II */
    {40, 375, 0xdd, 0, 0}, {41, 874, 0xdd, 0, 0},           /* Cross Process I, II */
    {16, 376, 0xdf, 0, 0},                                  /* Gentle Sepia */
    {42, 372, 0xfd, 0, 0}, {43, 875, 0xfd, 883, 885},       /* Dramatic Tone I, II (II monochrome) */
    {44, 379, 0x3f, 0, 0}, {45, 876, 0x3f, 0, 0},           /* Key Line I, II */
    {46, 466, 0x1f, 0, 0}, {47, 877, 0x1f, 0, 0},           /* Watercolor I, II */
    {48, 659, 0x3ff, 0, 0}, {49, 878, 0x3ff, 0, 0}, {50, 879, 0x3ff, 0, 0},   /* Vintage I, II, III */
    {51, 661, 0xff, 0, 0}, {52, 880, 0xff, 0, 0}, {53, 881, 0xff, 0, 0},      /* Partial Color I, II, III */
    {61, 1461, 0x3ff, 0, 0}, {62, 1462, 0x3ff, 0, 0},       /* Bleach Bypass I, II */
    {63, 1475, 0x3ff, 0, 0},                                /* Instant Film */
};

static void se_put(struct se_ctl *c, u16 cell, int kind, int what, u16 set)
{
    c->cell = cell;
    c->kind = (u8)kind;
    c->what = (u8)what;
    c->set = set;
}

int se_controls(u32 mode, struct se_ctl *c)
{
    int n = 0;
    u32 i;

    for (i = 0; i < sizeof(se_colour) / sizeof(se_colour[0]); i++)
        if (se_colour[i].mode == mode) {
            if (mode == 7)
                se_put(&c[n++], 298, SE_ENHANCE, 0, 0);
            se_put(&c[n++], se_colour[i].c, SE_SLIDER, 0, 0);
            se_put(&c[n++], se_colour[i].s, SE_SLIDER, 1, 0);
            se_put(&c[n++], se_colour[i].sat, SE_SLIDER, 2, 0);
            se_put(&c[n++], se_colour[i].grad, SE_GRADATION, 0, 0);
            return n;
        }
    if (mode == 3) {                        /* Monotone */
        se_put(&c[n++], 128, SE_FILTER, 0, 0);
        se_put(&c[n++], 129, SE_TONING, 0, 0);
        se_put(&c[n++], 126, SE_SLIDER, 0, 0);
        se_put(&c[n++], 127, SE_SLIDER, 1, 0);
        se_put(&c[n++], 315, SE_GRADATION, 0, 0);
        return n;
    }
    for (i = 0; i < sizeof(se_art) / sizeof(se_art[0]); i++)
        if (se_art[i].mode == mode) {
            se_put(&c[n++], se_art[i].effect, SE_EFFECT, 0, se_art[i].set);
            if (se_art[i].filter) {
                se_put(&c[n++], se_art[i].filter, SE_FILTER, 0, 0);
                se_put(&c[n++], se_art[i].toning, SE_TONING, 0, 0);
            }
            return n;
        }
    return 0;
}

const char *se_name(const struct se_ctl *c)
{
    static const char *const slider[3] = {"Contrast", "Sharpness", "Saturation"};

    switch (c->kind) {
    case SE_SLIDER:
        return slider[c->what % 3];
    case SE_GRADATION:
        return "Gradation";
    case SE_ENHANCE:
        return "Effect";
    case SE_FILTER:
        return "Colour filter";
    case SE_TONING:
        return "Toning";
    default:
        return "Art effect";
    }
}

/* The values as the camera lists them */
static const signed char se_grad_list[4] = {3, 1, 2, 0};
static const signed char se_effect_list[10] = {0, 1, 2, 4, 3, 5, 6, 7, 8, 9};

int se_count(const struct se_ctl *c)
{
    int n = 0;

    switch (c->kind) {
    case SE_SLIDER:
    case SE_FILTER:
    case SE_TONING:
        return 5;
    case SE_GRADATION:
        return 4;
    case SE_ENHANCE:
        return 3;
    default:
        for (int i = 0; i < 10; i++)
            n += c->set >> se_effect_list[i] & 1;
        return n;
    }
}

/* The value at place p (0..se_count-1) */
static s32 se_at(const struct se_ctl *c, int p)
{
    switch (c->kind) {
    case SE_SLIDER:
        return p - 2;
    case SE_GRADATION:
        return se_grad_list[p & 3];
    case SE_ENHANCE:
        return p - 1;
    case SE_FILTER:
    case SE_TONING:
        return p;
    default:
        for (int i = 0; i < 10; i++)
            if (c->set >> se_effect_list[i] & 1) {
                if (!p)
                    return se_effect_list[i];
                p--;
            }
        return 0;
    }
}

int se_place(const struct se_ctl *c, s32 v)
{
    int n = se_count(c);

    for (int p = 0; p < n; p++)
        if (se_at(c, p) == v)
            return p;
    return -1;
}

int se_valid(const struct se_ctl *c, s32 v)
{
    return se_place(c, v) >= 0;
}

s32 se_default(const struct se_ctl *c)
{
    return c->kind == SE_GRADATION ? 1 : 0;
}

s32 se_step(const struct se_ctl *c, s32 v, s32 steps)
{
    int n = se_count(c), p = se_place(c, v);

    if (p < 0)
        p = se_place(c, se_default(c));
    p += steps;
    p = p < 0 ? 0 : p >= n ? n - 1 : p;
    return se_at(c, p);
}

const char *se_text(const struct se_ctl *c, s32 v, char buf[8])
{
    static const char *const grad[4] = {"Low Key", "Normal", "High Key", "Auto"};
    static const char *const enhance[3] = {"Low", "Standard", "High"};
    static const char *const filter[5] = {"None", "Yellow", "Orange", "Red", "Green"};
    static const char *const toning[5] = {"None", "Sepia", "Blue", "Purple", "Green"};
    static const char *const effect[10] = {"Off", "Soft Focus", "Pin Hole", "Frame", "White Edge", "Star Light",
                                           "Blur top & bottom", "Blur left & right", "Shade top & bottom",
                                           "Shade left & right"};

    switch (c->kind) {
    case SE_SLIDER:
        if (v < -2 || v > 2)
            return "?";
        buf[0] = v > 0 ? '+' : v < 0 ? '-' : '0';
        buf[1] = v ? (char)('0' + (v < 0 ? -v : v)) : 0;
        buf[2] = 0;
        return buf;
    case SE_GRADATION:
        return v >= 0 && v <= 3 ? grad[v] : "?";
    case SE_ENHANCE:
        return v >= -1 && v <= 1 ? enhance[v + 1] : "?";
    case SE_FILTER:
        return v >= 0 && v <= 4 ? filter[v] : "?";
    case SE_TONING:
        return v >= 0 && v <= 4 ? toning[v] : "?";
    default:
        return v >= 0 && v <= 9 ? effect[v] : "?";
    }
}
