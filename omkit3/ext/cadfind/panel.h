/* The subject in the camera's own controls: the values, the last one kept, the pictures. Plain C: the host test runs it as it
 * is. The firmware has the controls of its setting 1712 "Subject Detection" (values 0 Off, 1 Motorsports, 2 Airplanes, 3
 * Trains, 4 Birds, 5 Dogs & Cats, 6 On), but this camera does not use them and has no pictures for them */
#ifndef PANEL_H
#define PANEL_H

#include "omk_types.h"
#include "model.h"
#include "icons.h"

#define PANEL_KINDS 6u                      /* 1..6, icons[] in the same order after its first, 6 the first one */
#define PANEL_ANY 6u
#define PANEL_MAX 4u                        /* the control panel's cell has five states, one is Off */

typedef struct {
    u32 n;
    u8 code[1 + PANEL_MAX];                 /* what the controls offer, code[0] = 0 */
    u8 model[1 + PANEL_MAX];                /* the detector (1..) each one means */
} panel_list;

static inline u32 panel_code(const model_name *m)
{
    static const struct { char file[7]; u8 code; } known[] = {
        {"MOTOR", 1}, {"CAR", 1}, {"PLANE", 2}, {"TRAIN", 3}, {"BIRD", 4}, {"ANIMAL", 5}, {"DOG", 5}, {"CAT", 5}};
    u32 i;

    for (i = 0; i < sizeof(known) / sizeof(known[0]); i++)
        if (model_same(known[i].file, m->file))
            return known[i].code;
    return PANEL_ANY;
}

/* The first four kinds of the card's detectors, one of a kind */
static inline void panel_make(panel_list *l, const model_name *m, u32 n)
{
    u32 i, k, c;

    l->n = 1;
    l->code[0] = l->model[0] = 0;
    for (i = 0; i < n && l->n <= PANEL_MAX; i++) {
        c = panel_code(&m[i]);
        for (k = 1; k < l->n && l->code[k] != c; k++)
            ;
        if (k == l->n) {
            l->code[k] = (u8)c;
            l->model[k] = (u8)(i + 1);
            l->n++;
        }
    }
}

/* The value the controls show for a detector (0 off); one that is not offered itself: its kind's */
static inline u32 panel_value(const model_name *m, u32 choice)
{
    return choice ? panel_code(&m[choice - 1]) : 0;
}

static inline u32 panel_index(const panel_list *l, u32 value)
{
    u32 i;

    for (i = 0; i < l->n && l->code[i] != value; i++)
        ;
    return i < l->n ? i : 0;
}

static inline u32 panel_choice(const panel_list *l, u32 value)
{
    return l->model[panel_index(l, value)];
}

/* The button: off, or the last subject again (last: a detector, 0 none yet - the first offered) */
static inline u32 panel_toggle(const panel_list *l, const model_name *m, u32 choice, u32 last)
{
    if (choice)
        return 0;
    return last ? panel_value(m, last) : l->code[l->n > 1];
}

/* A dial's step round the list, as the camera's cells do */
static inline u32 panel_step(const panel_list *l, u32 value, int up)
{
    u32 i = panel_index(l, value);

    return l->code[(i + (up ? 1 : l->n - 1)) % l->n];
}

/* Pictures: a canvas of palette numbers, a byte a pixel. ink: the palette of full, two thirds, a third */
static inline void panel_paint(u8 *cv, u32 w, u32 x0, u32 y0, const u8 *p, const u8 *ink)
{
    u32 x, y, v;

    for (y = 0; y < ICON_H_; y++)
        for (x = 0; x < ICON_W; x++) {
            v = p[(y * ICON_W + x) / 4] >> 2 * (x % 4) & 3;
            if (v)
                cv[(y0 + y) * w + x0 + x] = ink[3 - v];
        }
}

static inline void panel_icon(u8 *cv, u32 w, u32 x0, u32 y0, u32 value, const u8 *ink)
{
    panel_paint(cv, w, x0, y0, icons[value % PANEL_KINDS], ink);
}

/* The same smaller, in a frame's four corners: the shooting screen's, as the OM-3 has it */
static inline void panel_sign(u8 *cv, u32 w, u32 x0, u32 y0, u32 value, const u8 *ink)
{
    panel_paint(cv, w, x0, y0, value % PANEL_KINDS ? signs_framed[value % PANEL_KINDS - 1] : icons[0], ink);
}

/* A closed padlock, 11 x 13 from x0, y0, over what is there: with two empty pixels round it */
static inline void panel_lock(u8 *cv, u32 w, u32 x0, u32 y0, u8 ink)
{
    int x, y, on;

    for (y = -2; y < 15; y++)
        for (x = -2; x < 13; x++) {
            on = x >= 0 && x < 11 && y >= 0 && y < 13 &&
                 (y >= 5 || ((x == 2 || x == 3 || x == 7 || x == 8) && y > 0) || (y < 2 && x > 2 && x < 8));
            cv[((int)y0 + y) * (int)w + (int)x0 + x] = on ? ink : 0;
        }
}

/* Around the sign as the camera's: 7 up to the squared distance near, 9 beyond it up to far (0 none) */
static inline void panel_outline(u8 *cv, u32 w, u32 h, int near, int far)
{
    int x, y, dx, dy, d;
    u8 *p;

    for (y = 0; y < (int)h; y++)
        for (x = 0; x < (int)w; x++) {
            if (cv[y * (int)w + x] < 10)
                continue;
            for (dy = -2; dy <= 2; dy++)
                for (dx = -2; dx <= 2; dx++) {
                    if (y + dy < 0 || y + dy >= (int)h || x + dx < 0 || x + dx >= (int)w)
                        continue;
                    p = &cv[(y + dy) * (int)w + x + dx];
                    d = dx * dx + dy * dy;
                    if (*p < 10 && d <= near)
                        *p = 7;
                    else if (!*p && d <= far)
                        *p = 9;
                }
        }
}

/* The firmware's bitmap 0x0B: 12-bit codes {palette, repeat - 1}, five to a 64-bit word, none across a row. The codes'
 * number; out 0: counted only. Its bytes: panel_bytes */
static inline u32 panel_bytes(u32 codes)
{
    return 4 + (codes + 4) / 5 * 8;
}

static inline u32 panel_encode(const u8 *cv, u32 w, u32 h, volatile u8 *out)
{
    u32 x, y, n = 0, run, code, bit, at, i, size;

    if (out) {
        size = panel_bytes(panel_encode(cv, w, h, 0));      /* once: it goes over the whole picture */
        code = (h - 1) | (w - 1) << 12 | 0x0bu << 24;
        for (i = 0; i < 4; i++)
            out[i] = (u8)(code >> 8 * i);
        for (i = 4; i < size; i++)
            out[i] = 0;
    }
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x += run, n++) {
            for (run = 1; x + run < w && run < 16 && cv[y * w + x + run] == cv[y * w + x]; run++)
                ;
            if (!out)
                continue;
            code = (u32)cv[y * w + x] << 4 | (run - 1);
            bit = 12 * (n % 5);
            at = 4 + n / 5 * 8 + bit / 8;
            code <<= bit % 8;
            out[at] = (u8)(out[at] | code);
            out[at + 1] = (u8)(out[at + 1] | code >> 8);
        }
    return n;
}

/* One of the camera's own pictures into cv, w x h. 0; -1 not what is expected */
static inline int panel_decode(const volatile u8 *in, u32 size, u8 *cv, u32 w, u32 h)
{
    u32 i, k, n = 0, at, code, run, x = 0;

    if (size < 12 || (u32)(in[0] | in[1] << 8 | in[2] << 16 | (u32)in[3] << 24) != ((h - 1) | (w - 1) << 12 | 0x0bu << 24))
        return -1;
    for (i = 4; n < w * h; i += 8)
        for (k = 0; k < 5 && n < w * h; k++) {
            at = i + 12 * k / 8;            /* the last word may stop after its last code */
            if (at + 2 > size)
                return -1;
            code = (u32)(in[at] | in[at + 1] << 8) >> 12 * k % 8 & 0xfff;
            run = (code & 15) + 1;
            if (x + run > w)
                return -1;
            x = (x + run) % w;
            while (run--)
                cv[n++] = (u8)(code >> 4);
        }
    return n == w * h ? 0 : -1;
}

#endif
