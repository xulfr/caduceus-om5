/* CADBIRD's logic without the hooks: host-tested (tests/test_bird.c). Addresses and layouts: OM-5 Mark II 1.1, read in
 * Ghidra; the names of kinds and slots are nsud-dev's (olympus-firmware-notes, docs/features/subject-tracking.md). */
#ifndef BIRD_H
#define BIRD_H

#include "cadbird.h"

#ifndef FW                                  /* the host test maps these into an array */
#define FW(a) (a)
#endif
#define R8(a) (*(volatile u8 *)FW(a))
#define R16(a) (*(volatile u16 *)FW(a))
#define R32(a) (*(volatile u32 *)FW(a))

/* The three target slots the DL branch of the C-AF chooser reads (getters 0x606d8e15, 0x606d8e1e, 0x606d8e27): body and
 * two parts. Stock has readers only. 24 bytes each, as the tracking slot at 0xa2750f74 */
#define SLOT_BODY 0xa2751008u
#define SLOT_BYTES 24u
#define SLOTS 3u
#define SLOT_KIND 0u
#define SLOT_VALID 1u
#define SLOT_FRAME_W 4u
#define SLOT_FRAME_H 8u
#define SLOT_X 12u
#define SLOT_Y 16u
#define SLOT_W 20u
#define SLOT_H 22u

#define AF_POINT 0xa2751110u                /* the AF point in force, 0x34 bytes (every setter writes it whole) */
#define AF_POINT_BYTES 0x34u
#define KIND_BODY 10u
#define CELL_W 47u                          /* the stock AF cell (0x606d8f9f, grid 0) */
#define CELL_H 33u
#define FRAME_W 640u
#define FRAME_H 480u

/* Where the chooser accepts a target (0x6072394a) */
#define ZONE_X0 CADBIRD_X0
#define ZONE_X1 CADBIRD_X1
#define ZONE_Y0 CADBIRD_Y0
#define ZONE_Y1 CADBIRD_Y1

#define CAF_STATE 0x6215e55cu               /* 1..4: C-AF runs (0x6072035e) */
#define TRACK_PTR 0xa2766058u               /* -> the focus side's tracking state */
#define TRACK_MODE 84u                      /* 1 - C-AF+TR, 2 - plain C-AF (nsud-dev, on camera) */

/* The offer, from the detector's CPU to the focus task's: a sequence lock in memory past the cache */
typedef struct {
    volatile u32 seq;                       /* odd while it is written */
    volatile u32 on;
    volatile s32 x, y;
    volatile u32 at, keep;                  /* us, the platform's 30-bit clock */
    volatile u32 asked, opened, set;        /* the focus task's counts, for the log */
    volatile u32 ran, runs;                 /* when the C-AF last ran, and 1 once it did */
    volatile u32 run, decided, lent;        /* S-AF: the run in hand (the camera's start stamp), 1 once its target is chosen, 1 + the
                                             * target's number while it is the subject's; `lent` is the detector's to read */
    volatile u32 singles;
} bird_shared;

typedef struct {
    s32 x, y;
} bird_target;

#define TICK_MASK 0x3fffffffu

static inline int bird_box_ok(const cadbird_box *b)
{
    return b && b->x >= 0 && b->x < (s32)FRAME_W && b->y >= 0 && b->y < (s32)FRAME_H && b->keep_ms &&
           b->keep_ms <= CADBIRD_KEEP_MAX_MS;
}

/* CPU 0 only (one writer) */
static inline void bird_put(bird_shared *s, const cadbird_box *b, u32 now)
{
    s->seq++;
    s->on = b != 0;
    if (b) {
        s->x = b->x;
        s->y = b->y;
        s->at = now;
        s->keep = b->keep_ms * 1000u;
    }
    s->seq++;
}

/* The subject to focus on now: 1 and *t. No loop: an offer being written counts as none for this one question, and the
 * chooser then keeps the camera's own area */
static inline int bird_get(const bird_shared *s, u32 now, bird_target *t)
{
    u32 seq = s->seq, on = s->on, at = s->at, keep = s->keep;

    t->x = s->x;
    t->y = s->y;
    if ((seq & 1) || s->seq != seq || !on || ((now - at) & TICK_MASK) > keep)
        return 0;
    return t->x >= ZONE_X0 && t->x <= ZONE_X1 && t->y >= ZONE_Y0 && t->y <= ZONE_Y1;
}

/* C-AF+TR. The camera's own tracker goes on beside a subject, and has the focus again when that is gone */
static inline int bird_tracking(void)
{
    u32 p = R32(TRACK_PTR);

    return p < 0xa0000000u || p >= 0xc0000000u || R8(p + TRACK_MODE) == 1;
}

static inline void bird_slots(const bird_target *t)
{
    u32 i;

    for (i = 0; i < SLOTS; i++)             /* invalid first: no reader sees half a target as a valid one */
        R8(SLOT_BODY + i * SLOT_BYTES + SLOT_VALID) = 0;
    if (!t)
        return;
    R8(SLOT_BODY + SLOT_KIND) = KIND_BODY;
    R32(SLOT_BODY + SLOT_FRAME_W) = FRAME_W;
    R32(SLOT_BODY + SLOT_FRAME_H) = FRAME_H;
    R32(SLOT_BODY + SLOT_X) = (u32)t->x;
    R32(SLOT_BODY + SLOT_Y) = (u32)t->y;
    R16(SLOT_BODY + SLOT_W) = CELL_W;
    R16(SLOT_BODY + SLOT_H) = CELL_H;
    R8(SLOT_BODY + SLOT_VALID) = 1;
}

/* The DL gate's answer (stock 0x606d8f97: always 0) */
static inline u32 bird_gate_answer(bird_shared *s, u32 now)
{
    u32 st = R32(CAF_STATE);
    bird_target t;

    s->asked++;
    if (st >= 1 && st <= 4) {
        s->ran = now;
        s->runs = 1;
    }
    if (!bird_get(s, now, &t)) {
        bird_slots(0);
        return 0;
    }
    bird_slots(&t);
    s->opened++;
    return 1;
}

#define RUN_US 300000u                      /* the C-AF asks many times a frame while it runs */
static inline int bird_running(const bird_shared *s, u32 now)
{
    return s->runs && ((now - s->ran) & TICK_MASK) < RUN_US;
}

/* The firmware's own conversions, as its setters use them (thunks.s; the host test has stand-ins) */
typedef struct {
    s32 x, y, frame_w, frame_h;
    s16 out_x, out_y;
} bird_scale_args;
void bird_scale(bird_scale_args *a);        /* 0x606db582 */
s32 bird_unflip(s32 v, u32 frame);          /* 0x606db284, with 1 */
s32 bird_index(s32 x, s32 y);               /* 0x606db18b: the AF point's number there */

/* The body setter (stock 0x606d9d45: returns at once): the tracking setter 0x606d9823 step by step, from the body slot and
 * with kind 10 */
static inline void bird_set_point(bird_shared *s)
{
    u32 st = R32(CAF_STATE), fw, fh, x, y, w, h;

    if (st < 1 || st > 4 || R8(SLOT_BODY + SLOT_VALID) != 1)
        return;
    fw = R32(SLOT_BODY + SLOT_FRAME_W);
    fh = R32(SLOT_BODY + SLOT_FRAME_H);
    x = R32(SLOT_BODY + SLOT_X);
    y = R32(SLOT_BODY + SLOT_Y);
    w = R16(SLOT_BODY + SLOT_W);
    h = R16(SLOT_BODY + SLOT_H);
    R32(AF_POINT + 0x08) = fw;
    R32(AF_POINT + 0x0c) = fh;
    R8(AF_POINT) = KIND_BODY;
    R8(AF_POINT + 4) = 0xff;
    R8(AF_POINT + 5) = 0;
    if (R32(AF_POINT + 0x10) != x || R32(AF_POINT + 0x14) != y) {
        bird_scale_args a;

        a.x = (s16)x;
        a.y = (s16)y;
        a.frame_w = (s16)fw;
        a.frame_h = (s16)fh;
        a.out_x = a.out_y = 0;
        bird_scale(&a);
        R32(AF_POINT + 0x24) = (u32)(s32)(s16)bird_unflip(a.out_x, fw & 0xffffu);
        R32(AF_POINT + 0x28) = (u32)(s32)(s16)bird_unflip(a.out_y, fh & 0xffffu);
        R32(AF_POINT + 0x1c) = fw;
        R32(AF_POINT + 0x20) = fh;
        R16(AF_POINT + 0x2c) = (u16)w;
        R16(AF_POINT + 0x2e) = (u16)h;
    }
    R16(AF_POINT + 2) = (u16)bird_index((s16)x, (s16)y);
    R32(AF_POINT + 0x10) = x;
    R32(AF_POINT + 0x14) = y;
    R16(AF_POINT + 0x18) = (u16)w;
    R16(AF_POINT + 0x1a) = (u16)h;
    R16(AF_POINT + 0x30) = 0;
    R16(AF_POINT + 0x32) = 0;
    s->set++;
}

/* S-AF. It has no question for a subject: its chooser (0x60720b53..) takes the photographer's target from one record, which it
 * reads again from the settings first (0x606d9e0f), and every later step, the green frame too, takes the same record. So the
 * subject's place on the grid of targets goes in there as a single target, the form the firmware's own 0x606db655 gives one */
#define FOCUS_CODE 0xa2750e78u              /* the focus task's command in hand */
#define CODE_SINGLE 0x1100u                 /* FCS_COM_SINGLE_START (the name table at 0x6168f32c); C-AF is 0x1200 */
#define FOCUS_STAMP 0x62151f3cu             /* its clock when the run began (0x606d2e28, before the chooser); 0 after an end */
#define TARGET 0xa2750f1cu
#define TARGET_BYTES 10u
#define TARGETS 121

/* The camera has just made its record anew (0x606d8898): a half press, or a target moved */
static inline void bird_single_new(bird_shared *s)
{
    s->run = s->decided = s->lent = 0;
}

/* It has just read the photographer's target again. Once a run, at its first reading, the subject takes its place or does not;
 * what was chosen stands to the end of the run */
static inline void bird_single(bird_shared *s, u32 now)
{
    u32 stamp = R32(FOCUS_STAMP);
    bird_target t;
    s32 n;

    if (R16(FOCUS_CODE) != CODE_SINGLE) {
        s->lent = 0;
        return;
    }
    if (!s->decided || (stamp && stamp != s->run)) {
        s->run = stamp;
        s->decided = 1;
        s->lent = 0;
        if (bird_get(s, now, &t)) {
            n = bird_index(t.x, t.y);
            if (n >= 0 && n < TARGETS) {
                s->lent = 1 + (u32)n;
                s->singles++;
            }
        }
    }
    if (!s->lent)
        return;
    if (R8(TARGET + 2))                     /* a single target keeps the size the photographer chose, a group gives the usual one */
        R8(TARGET + 3) = 0;
    R16(TARGET) = (u16)(s->lent - 1);
    R8(TARGET + 2) = 0;
    R16(TARGET + 4) = 1;
    R16(TARGET + 6) = 1;
    R8(TARGET + 8) = 0;
}

/* The stand-in for a detector ([CADBIRD] test_box): where its box is, ms after start. 0 - none */
enum { TEST_OFF = 0, TEST_LEFT, TEST_RIGHT, TEST_SWEEP };
static inline int bird_test_box(int mode, u32 ms, cadbird_box *b)
{
    u32 t;

    if (mode <= TEST_OFF || mode > TEST_SWEEP)
        return 0;
    b->y = 240;
    b->w = b->h = 120;
    b->keep_ms = 300;
    t = ms % 8000u;                         /* sweep: 4 s from left to right, 4 s back */
    if (t > 4000u)
        t = 8000u - t;
    b->x = (s16)(mode == TEST_LEFT ? 160 : mode == TEST_RIGHT ? 480 : 160 + (s32)(t * 320u / 4000u));
    return 1;
}

#endif
