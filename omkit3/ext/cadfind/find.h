/* What a detector's pass gives, to one subject: the network's three maps to boxes, the best boxes, and which of them is the
 * subject from pass to pass. Plain C in whole numbers, no firmware: host-tested (tests/test_find.c). The includer has
 * omk_types.h. The files' layout is tools/nn/package.py's, the decoding tools/nn/train/model.py's `decode`. */
#ifndef FIND_H
#define FIND_H

#define FIND_HEADS 4u
#define FIND_BOXES 8u                       /* kept of a pass */
#define FIND_DONE 0x4e4e4f4bu               /* the program's result: it ran to its end */
#define FIND_EARLY 0x4e4e4557u              /* its list was not there after the first wait: it ended before it did anything */
#define FIND_HEAD_BYTES 256u
#define FIND_PIECES 12u                     /* of the network, after the first */
#define FIND_MEMORY_MAX 0x200000u
#define FIND_START -5243                    /* a new subject's least value (find_value), 16.16 before the sigmoid: -0.08 (D339) */
#define FIND_KEEP (-39322)                  /* the present one's: -0.60 */
#define FIND_CELL_LEAST (-163840)           /* a cell of the maps that takes part in a box: -2.5 */
#define FIND_EYE_LEAST (-55525)             /* an eye that is shown: 30 % */
#define FIND_EYE_FAINT (-229376)            /* an eye that speaks for its box: -3.5; what it adds: a fifth of what it has over that, */
#define FIND_EYE_ADDS 58982                 /* at most 0.9 */
#define FIND_EYE_SCORE 5u                   /* its channels in its map: the score, then the place */
#define FIND_HEAD_LEAST (-55525)            /* a head: 30 % */
#define FIND_HEAD_SCORE 8u                  /* its channels: the score, the place, the side */
#define FIND_CELLS 256u                     /* the cells and eyes of a pass that are looked at: the best */
#define FIND_EYES 64u
#define FIND_HEADS_SEEN 32u
#define FIND_AGREE 2u                       /* passes that must show a new subject in the same place */
#define FIND_AGREE_IN 3u                    /* passes from one of them to the next */
#define FIND_SWITCH 3u                      /* passes in which another box must be better than the subject's */
#define FIND_BETTER 32768                   /* by this: 0.5 */
#define FIND_LOST_PASSES 6u                 /* passes without it until it is gone */
#define FIND_HELD_PASSES 23u                /* the same while the camera focuses on it: a second */

/* A map of the network, as the file's head has it */
typedef struct {
    u32 at;                                 /* in the network's memory */
    u16 cols, rows, cell, channels, vectors, zero;
    s32 unit[5];                            /* 2^24 / scale of score, dx, dy, w, h */
} find_map;

/* The map that also has the eyes. No "EYE1": a detector without */
typedef struct {
    char magic[4];
    u32 map;
    s32 unit[3];                            /* 2^24 / scale of the eye's score, and of its place from the cell's middle in cells */
} find_eyes;

/* The map that also has the heads, each a square. No "HED1": a detector without */
typedef struct {
    char magic[4];
    u32 map;
    s32 unit[4];                            /* 2^24 / scale of the head's score, its place as an eye's, and its side as a box's */
} find_beaks;

/* What the maps of a picture made from `seed` must come out as. No "CHK1": a file made without */
typedef struct {
    char magic[4];
    u32 seed, hash;
} find_check;

typedef struct {
    char magic[4];
    u16 version, heads;
    u32 blob, memory, picture;
    u16 width, height;
    u32 crc;
    u32 zero;
    find_map map[FIND_HEADS];
    find_eyes eyes;
    find_check check;
    char layers_magic[4];                   /* "LAY1": that many find_layer after the blob */
    u32 layers;
    find_beaks beaks;
    char pieces_magic[4];                   /* "SEG1", in version 2: the network in pieces, each a run of the program (D360) */
    u8 piece[FIND_PIECES];                  /* where the list of each after the first begins, KB from the blob's start; 0: no more */
} find_head;

#define FIND_LAYERS 32u
#define FIND_CUT 4u

/* A layer of the network for a check that came out wrong: the list ended after it, and its map (tools/nn/package.py) */
typedef struct {
    u32 at, cut[FIND_CUT];                  /* the place in the list, the words that end it there; 0: no more */
    u32 map;
    u16 cols, vectors;
    u32 lines, hash;
    char name[4];
} find_layer;

/* A box in the detector's picture, 1/16 pixels: centre and size. score: 16.16, before the sigmoid */
typedef struct {
    s32 score, x, y, w, h;
} find_box;

/* An eye in the detector's picture, 1/16 pixels */
typedef struct {
    s32 score, x, y;
} find_spot;

/* What a pass's maps hold, before it is boxes: too much for a task's stack */
typedef struct {
    find_box cell[FIND_CELLS];
    find_spot eye[FIND_EYES];
    find_box beak[FIND_HEADS_SEEN];         /* the heads */
    u32 cells, eyes, beaks;
    u8 used[FIND_CELLS];
} find_pool;

typedef struct {
    find_box box;                           /* the subject; its score: the best of the last passes */
    u32 on, lost;                           /* 1 - there is one; passes since it was last seen */
    find_box want;                          /* the box that may become the subject */
    u32 want_n, want_age;                   /* passes that showed it; since the last of them */
    find_box other[FIND_BOXES], last[FIND_BOXES];   /* further subjects, and the boxes of the last whole picture */
    u32 others, lasts;
    u32 locked;                             /* the photographer's own choice: no other one takes over, until it is gone */
} find_subject;

static inline int find_tag(const char *a, const char *b)
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

static inline int find_has_eyes(const find_head *h)
{
    return find_tag(h->eyes.magic, "EYE1");
}

static inline int find_has_beaks(const find_head *h)
{
    return find_tag(h->beaks.magic, "HED1");
}

static inline int find_has_check(const find_head *h)
{
    return find_tag(h->check.magic, "CHK1");
}

/* How many runs of the program the network takes, and the program's second parameter for run k */
static inline u32 find_runs(const find_head *h)
{
    u32 n = 0;

    while (h->version >= 2 && n < FIND_PIECES && h->piece[n])
        n++;
    return n + 1;
}

static inline u32 find_run_at(const find_head *h, u32 k)
{
    return k ? (u32)h->piece[k - 1] << 10 : 0;
}

/* 0, or why the file is not one this can run */
static inline const char *find_head_bad(const find_head *h, u32 width, u32 height)
{
    u32 i;

    if (!find_tag(h->magic, "BIRD") || (h->version != 1 && h->version != 2))
        return "not a detector's file";
    if (h->width != width || h->height != height)
        return "another picture size";
    if (!h->heads || h->heads > FIND_HEADS || h->memory > FIND_MEMORY_MAX || (h->memory & 63) || (h->blob & 3) ||
        h->blob > h->memory || (h->picture & 63) || h->picture > h->memory || h->memory - h->picture < width * height * 4u)
        return "sizes that do not fit";
    if (h->version == 2 && !find_tag(h->pieces_magic, "SEG1"))
        return "a version 2 without its pieces";
    for (i = 1; i < find_runs(h); i++)
        if (find_run_at(h, i) <= find_run_at(h, i - 1) || find_run_at(h, i) >= h->blob)
            return "pieces out of order";
    for (i = 0; i < h->heads; i++) {
        const find_map *m = &h->map[i];
        u32 k;

        if (!m->cell || m->cell > 64 || !m->cols || m->cols > 64 || !m->rows || m->rows > 64 || m->channels < 5 ||
            m->channels > 16 || !m->vectors || m->vectors > 4 || m->cols > m->vectors * 32u || (m->at & 63) ||
            m->at > h->memory || (u32)m->rows * m->channels * m->vectors * 64u > h->memory - m->at)
            return "a map that does not fit";
        for (k = 0; k < 5; k++)
            if (m->unit[k] < 1 || m->unit[k] >= 1 << 23)
                return "a scale out of range";
    }
    if (find_has_eyes(h)) {
        if (h->eyes.map >= h->heads || h->map[h->eyes.map].channels < FIND_EYE_SCORE + 3)
            return "eyes in a map that has none";
        for (i = 0; i < 3; i++)
            if (h->eyes.unit[i] < 1 || h->eyes.unit[i] >= 1 << 23)
                return "a scale out of range";
    }
    if (find_has_beaks(h)) {
        if (h->beaks.map >= h->heads || h->map[h->beaks.map].channels < FIND_HEAD_SCORE + 4)
            return "heads in a map that has none";
        for (i = 0; i < 4; i++)
            if (h->beaks.unit[i] < 1 || h->beaks.unit[i] >= 1 << 23)
                return "a scale out of range";
    }
    return 0;
}

/* v / scale as 16.16 (unit: 2^24 / scale, under 2^23), kept in the range of the sum */
static inline s32 find_real(s32 v, s32 unit)
{
    s32 high = v * (unit >> 8), low = (v * (unit & 255)) >> 8;

    return high > 0x3fffffff ? 0x3fffffff : high < -0x3fffffff ? -0x3fffffff : high + low;
}

static inline s32 find_clamp(s32 v, s32 lim)
{
    return v > lim ? lim : v < -lim ? -lim : v;
}

static inline s32 find_side(s32 v, u32 cell)
{
    s32 r = find_clamp(v, 12 << 16) >> 8;   /* 8 bits after the point; at most 12 */

    return (s32)(((u32)(r * r) >> 4) * cell) >> 8;  /* squared: 16 bits, 12 of them kept; then to 4 */
}

static inline find_box find_cell(const find_map *m, const volatile s16 *maps, u32 x, u32 y, s32 score)
{
    const volatile s16 *p = maps + (y * m->channels) * m->vectors * 32u + x;
    u32 step = m->vectors * 32u;
    find_box b;

    b.score = score;
    b.x = ((s32)(x << 16) + 0x8000 + find_clamp(find_real(p[step], m->unit[1]), 16 << 16)) * (s32)m->cell / 4096;
    b.y = ((s32)(y << 16) + 0x8000 + find_clamp(find_real(p[2 * step], m->unit[2]), 16 << 16)) * (s32)m->cell / 4096;
    b.w = find_side(find_real(p[3 * step], m->unit[3]), m->cell);
    b.h = find_side(find_real(p[4 * step], m->unit[4]), m->cell);
    return b;
}

static inline s32 find_low(s32 a, s32 b)
{
    return a < b ? a : b;
}

static inline s32 find_high(s32 a, s32 b)
{
    return a > b ? a : b;
}

/* What two boxes have in common and what they cover together, in whole pixels */
static inline u32 find_common(const find_box *a, const find_box *b, u32 *all)
{
    s32 w = find_low(a->x + a->w / 2, b->x + b->w / 2) - find_high(a->x - a->w / 2, b->x - b->w / 2);
    s32 h = find_low(a->y + a->h / 2, b->y + b->h / 2) - find_high(a->y - a->h / 2, b->y - b->h / 2);
    u32 both = w <= 0 || h <= 0 ? 0 : ((u32)w >> 4) * ((u32)h >> 4);

    *all = ((u32)a->w >> 4) * ((u32)a->h >> 4) + ((u32)b->w >> 4) * ((u32)b->h >> 4) - both;
    return both;
}

/* 1 - the common part is at least part/256 of the whole (a side is at most FIND_SIDE: no overflow) */
#define FIND_SIDE 16384
static inline int find_shares(const find_box *a, const find_box *b, u32 part)
{
    u32 all, both = find_common(a, b, &all);

    return both && both * 256u >= all * part;
}

/* A cell or an eye into a list of the best n: at its end, or in the place of the weakest; `least` is then the score that a
 * further one must have. Both begin with their score */
static inline u32 find_place(const void *list, u32 size, u32 n, u32 room, s32 score, s32 *least)
{
    const u8 *p = (const u8 *)list;
    u32 i, low = 0;

    if (n < room)
        return n;
    for (i = 1; i < n; i++)
        if (*(const s32 *)(p + i * size) < *(const s32 *)(p + low * size))
            low = i;
    *least = *(const s32 *)(p + low * size);
    return score > *least ? low : room;
}

/* The maps' cells that say anything, and the eyes. mem: the network's memory after the pass. The scores are read two at a
 * time: the memory is past the cache */
static inline void find_collect(const find_head *h, const volatile u8 *mem, find_pool *pool)
{
    u32 i, x, y, k, layer;
    s32 cell_least = FIND_CELL_LEAST, eye_least = FIND_EYE_FAINT;

    pool->cells = pool->eyes = 0;
    for (i = 0; i < h->heads; i++) {
        const find_map *m = &h->map[i];
        const volatile s16 *maps = (const volatile s16 *)(mem + m->at);
        u32 step = m->vectors * 32u;

        for (layer = 0; layer < (find_has_eyes(h) && h->eyes.map == i ? 2u : 1u); layer++) {
            s32 raw = -32768, unit = layer ? h->eyes.unit[0] : m->unit[0];

            for (y = 0; y < m->rows; y++) {
                const volatile s16 *row = maps + (y * m->channels + (layer ? FIND_EYE_SCORE : 0)) * step;
                u32 pair = 0;

                for (x = 0; x < m->cols; x++) {
                    s32 v, score;

                    if (!(x & 1))
                        pair = ((const volatile u32 *)row)[x >> 1];
                    v = (s16)(x & 1 ? pair >> 16 : pair);
                    if (v <= raw)           /* no better than a value already known to be too low */
                        continue;
                    score = find_real(v, unit);
                    if (score < (layer ? eye_least : cell_least)) {
                        raw = v;
                        continue;
                    }
                    if (layer) {
                        find_spot e;

                        k = find_place(pool->eye, sizeof(e), pool->eyes, FIND_EYES, score, &eye_least);
                        if (k == FIND_EYES)
                            continue;
                        e.score = score;
                        e.x = ((s32)(x << 16) + 0x8000 + find_clamp(find_real(row[step + x], h->eyes.unit[1]), 16 << 16)) *
                              (s32)m->cell / 4096;
                        e.y = ((s32)(y << 16) + 0x8000 + find_clamp(find_real(row[2 * step + x], h->eyes.unit[2]), 16 << 16)) *
                              (s32)m->cell / 4096;
                        pool->eye[k] = e;
                        pool->eyes += k == pool->eyes;
                    } else {
                        find_box b;

                        k = find_place(pool->cell, sizeof(b), pool->cells, FIND_CELLS, score, &cell_least);
                        if (k == FIND_CELLS)
                            continue;
                        b = find_cell(m, maps, x, y, score);
                        if (b.w < 16 || b.h < 16)
                            continue;
                        b.w = find_low(b.w, FIND_SIDE);
                        b.h = find_low(b.h, FIND_SIDE);
                        pool->cell[k] = b;
                        pool->cells += k == pool->cells;
                    }
                }
            }
        }
    }
}

/* The heads of a detector that has them. Few cells reach the least, so each value is read by itself */
static inline void find_collect_beaks(const find_head *h, const volatile u8 *mem, find_pool *pool)
{
    const find_map *m = &h->map[find_has_beaks(h) ? h->beaks.map : 0];
    const volatile s16 *maps = (const volatile s16 *)(mem + m->at);
    u32 x, y, k, step = m->vectors * 32u;
    s32 least = FIND_HEAD_LEAST;

    pool->beaks = 0;
    if (!find_has_beaks(h))
        return;
    for (y = 0; y < m->rows; y++) {
        const volatile s16 *row = maps + (y * m->channels + FIND_HEAD_SCORE) * step;
        u32 pair = 0;

        for (x = 0; x < m->cols; x++) {
            find_box b;

            if (!(x & 1))
                pair = ((const volatile u32 *)row)[x >> 1];
            b.score = find_real((s16)(x & 1 ? pair >> 16 : pair), h->beaks.unit[0]);
            if (b.score < least)
                continue;
            k = find_place(pool->beak, sizeof(b), pool->beaks, FIND_HEADS_SEEN, b.score, &least);
            if (k == FIND_HEADS_SEEN)
                continue;
            b.x = ((s32)(x << 16) + 0x8000 + find_clamp(find_real(row[step + x], h->beaks.unit[1]), 16 << 16)) * (s32)m->cell / 4096;
            b.y = ((s32)(y << 16) + 0x8000 + find_clamp(find_real(row[2 * step + x], h->beaks.unit[2]), 16 << 16)) * (s32)m->cell / 4096;
            b.w = b.h = find_side(find_real(row[3 * step + x], h->beaks.unit[3]), m->cell);
            pool->beak[k] = b;
            pool->beaks += k == pool->beaks;
        }
    }
}

/* The best eye whose place is in the box; 0 - none that good */
static inline const find_spot *find_best_eye(const find_pool *p, const find_box *b, s32 least)
{
    const find_spot *best = 0;
    u32 i;

    for (i = 0; i < p->eyes; i++) {
        const find_spot *e = &p->eye[i];
        s32 dx = e->x - b->x, dy = e->y - b->y;

        if (e->score >= least && (!best || e->score > best->score) && find_high(dx, -dx) * 2 <= b->w && find_high(dy, -dy) * 2 <= b->h)
            best = e;
    }
    return best;
}

/* The best head whose middle is in the box; 0 - none */
static inline int find_inside(const find_box *a, const find_box *b);
static inline const find_box *find_best_beak(const find_pool *p, const find_box *b)
{
    const find_box *best = 0;
    u32 i;

    for (i = 0; i < p->beaks; i++)
        if ((!best || p->beak[i].score > best->score) && find_inside(&p->beak[i], b))
            best = &p->beak[i];
    return best;
}

/* A cell's weight in a box, by its score from -2.5 in steps of 0.25: its probability squared, 1/256 */
static inline s32 find_weight(s32 score)
{
    static const u8 w[] = {1, 2, 3, 6, 9, 13, 18, 26, 37, 49, 64, 80, 99, 118, 137, 155, 171, 186, 199, 209, 218, 225, 231};
    s32 i = (score - FIND_CELL_LEAST) >> 14;

    return w[i < 0 ? 0 : i > 22 ? 22 : i];
}

/* The boxes of a pass scoring at least `least`, the best first. A box is the cells that agree on it (half in common), by
 * weight; its score is the best cell's, and what an eye in it adds */
static inline u32 find_boxes(const find_head *h, const volatile u8 *mem, s32 least, find_pool *p, find_box *out, s32 *top)
{
    u32 n = 0, k, i;

    find_collect(h, mem, p);
    *top = -0x7fffffff;
    for (i = 0; i < p->cells; i++)
        p->used[i] = 0;
    for (k = 0; k < 2 * FIND_BOXES && n < FIND_BOXES; k++) {
        const find_box *seed = 0;
        const find_spot *eye;
        s32 sum = 0, x = 0, y = 0, w = 0, t = 0;
        find_box b;

        for (i = 0; i < p->cells; i++)
            if (!p->used[i] && (!seed || p->cell[i].score > seed->score))
                seed = &p->cell[i];
        if (!seed || seed->score < least - FIND_EYE_ADDS)
            break;
        for (i = 0; i < p->cells; i++) {
            const find_box *c = &p->cell[i];
            s32 g;

            if (!find_shares(seed, c, 115))     /* 45 %: the same one, no box of its own */
                continue;
            p->used[i] = 1;
            if (!find_shares(seed, c, 128))
                continue;
            g = find_weight(c->score);
            sum += g;
            x += (c->x - seed->x) * g;
            y += (c->y - seed->y) * g;
            w += (c->w - seed->w) * g;
            t += (c->h - seed->h) * g;
        }
        p->used[seed - p->cell] = 1;            /* one too thin for a pixel's share */
        sum = sum ? sum : 1;
        b.score = seed->score;
        b.x = seed->x + x / sum;
        b.y = seed->y + y / sum;
        b.w = seed->w + w / sum;
        b.h = seed->h + t / sum;
        for (i = 0; i < n && !find_shares(&out[i], &b, 115); i++)
            ;
        if (i < n)                              /* its cells made it the same as one that is there */
            continue;
        eye = find_best_eye(p, &b, FIND_EYE_FAINT);
        if (eye)
            b.score += find_low((eye->score - FIND_EYE_FAINT) / 5, FIND_EYE_ADDS);
        *top = find_high(*top, b.score);
        if (b.score < least)
            continue;
        for (i = n++; i && out[i - 1].score < b.score; i--)
            out[i] = out[i - 1];
        out[i] = b;
    }
    return n;
}

/* The closer look: a half of the picture across and down, `at` its corner in the whole picture (1/16 pixels) and `lead` where
 * the picture begins in both (black beside it). Its boxes as the whole picture's; those its edges cut go, for they are parts:
 * all, the size of the whole picture in it. Their score a little less: more is seen, and more of what is none */
#define FIND_ZOOM_LESS 9830                 /* 0.15 */
typedef struct {
    s32 at_x, at_y, lead_x, lead_y, all_w, all_h;
} find_zoom;

static inline void find_out(const find_zoom *z, s32 *x, s32 *y)
{
    *x = z->lead_x + z->at_x + (*x - z->lead_x) / 2;
    *y = z->lead_y + z->at_y + (*y - z->lead_y) / 2;
}

static inline u32 find_zoomed(const find_zoom *z, find_box *b, u32 n)
{
    u32 i, k = 0;
    const s32 near = 5 * 16;

    for (i = 0; i < n; i++) {
        find_box c = b[i];
        s32 x0, x1, y0, y1;

        find_out(z, &c.x, &c.y);
        c.w /= 2;
        c.h /= 2;
        c.score -= FIND_ZOOM_LESS;
        x0 = c.x - c.w / 2 - z->lead_x, x1 = x0 + c.w, y0 = c.y - c.h / 2 - z->lead_y, y1 = y0 + c.h;
        if ((z->at_x > 0 && x0 < z->at_x + near) || (z->at_y > 0 && y0 < z->at_y + near) ||
            (z->at_x + z->all_w / 2 < z->all_w - near && x1 > z->at_x + z->all_w / 2 - near) ||
            (z->at_y + z->all_h / 2 < z->all_h - near && y1 > z->at_y + z->all_h / 2 - near))
            continue;
        b[k++] = c;
    }
    return k;
}

/* How good a box is as the subject: its score, less with its distance from the place the photographer points at (the AF
 * target, or the middle): 2 for half the picture's width */
static inline s32 find_apart(const find_box *b, s32 fx, s32 fy)     /* from the box's edge, 1/16 pixels; 0 in it */
{
    s32 dx = b->x - fx, dy = b->y - fy;

    dx = find_high(find_high(dx, -dx) - b->w / 2, 0);
    dy = find_high(find_high(dy, -dy) - b->h / 2, 0);
    return find_high(dx, dy) + find_low(dx, dy) / 2;
}

static inline s32 find_value(const find_box *b, s32 fx, s32 fy)
{
    return b->score - 32 * find_apart(b, fx, fy);
}

static inline int find_inside(const find_box *a, const find_box *b)     /* a's middle in b */
{
    s32 dx = a->x - b->x, dy = a->y - b->y;

    return find_high(dx, -dx) * 2 < b->w && find_high(dy, -dy) * 2 < b->h;
}

/* A part of the other, or the other round it */
static inline int find_nested(const find_box *a, const find_box *b)
{
    return find_inside(a, b) || find_inside(b, a);
}

static inline int find_alike(s32 a, s32 b)
{
    return a < b * 3 && b < a * 3;
}

/* What two boxes have in common of what they cover together, 16.16 */
static inline s32 find_part(const find_box *a, const find_box *b)
{
    u32 all, both = find_common(a, b, &all);

    return !both ? 0 : (s32)(all < 0x10000u ? (both << 16) / all : both / (all >> 8) << 8);
}

/* 1 - a box that goes on from another one of the last whole picture rather than from the subject */
static inline int find_theirs(const find_subject *s, const find_box *b)
{
    s32 ours = find_part(&s->box, b);
    u32 i;

    for (i = 0; i < s->others; i++)
        if (find_part(&s->other[i], b) > find_high(ours, 0x4ccc))       /* and 0.3 at least */
            return 1;
    return 0;
}

/* The box that goes on from the subject's: a fifth in common, the better its score and the more in common the better; else
 * one near by of about its size, looked for further out the longer it is gone. n: none. A locked one is its place far more
 * than its score, the nearest of those near by, and never what another one was */
static inline u32 find_same(const find_subject *s, const find_box *b, u32 n)
{
    u32 i, best = n;
    s32 most = 0;

    for (i = 0; i < n; i++) {
        u32 all, both = find_common(&s->box, &b[i], &all);
        s32 v;

        if (!both || both * 256u < all * 51u || (s->locked && find_theirs(s, &b[i])))
            continue;
        v = b[i].score + find_part(&s->box, &b[i]) * (s->locked ? 16 : 2);
        if (best == n || v > most) {
            most = v;
            best = i;
        }
    }
    if (best < n)
        return best;
    for (i = 0; i < n; i++) {
        s32 dx = b[i].x - s->box.x, dy = b[i].y - s->box.y, w = find_high(b[i].w, s->box.w), t = find_high(b[i].h, s->box.h), v;

        w += w * (s32)s->lost / 8;
        t += t * (s32)s->lost / 8;
        if (!find_alike(b[i].w, s->box.w) || !find_alike(b[i].h, s->box.h) || find_high(dx, -dx) * 2 >= w || find_high(dy, -dy) * 2 >= t)
            continue;
        if (!s->locked)
            return i;
        v = find_high(dx, -dx) + find_high(dy, -dy);
        if (!find_theirs(s, &b[i]) && (best == n || v < most)) {
            most = v;
            best = i;
        }
    }
    return best;
}

/* A new value of a place: a small step settles, a real move is followed at once */
static inline s32 find_settle(s32 was, s32 is, s32 size)
{
    return find_high(is - was, was - is) * 8 < size ? (was + is + 1) / 2 : is;
}

/* 1 - `b` is the same box as in the passes before, often enough */
static inline int find_agreed(find_subject *s, const find_box *b, u32 passes)
{
    if (s->want_n && s->want_age <= FIND_AGREE_IN && find_shares(&s->want, b, 77))
        s->want_n++;
    else
        s->want_n = 1;
    s->want = *b;
    s->want_age = 0;
    return s->want_n >= passes;
}

/* The photographer's lock: on the subject, or, without one, on the nearest of the others to where they point. 1 - locked */
static inline int find_lock(find_subject *s, s32 fx, s32 fy)
{
    u32 i, k = 0;

    if (!s->on) {
        if (!s->others)
            return 0;
        for (i = 1; i < s->others; i++)
            if (find_apart(&s->other[i], fx, fy) < find_apart(&s->other[k], fx, fy))
                k = i;
        s->box = s->other[k];
        s->other[k] = s->other[--s->others];
        s->on = 1;
        s->lost = s->want_n = 0;
    }
    s->locked = 1;
    return 1;
}

/* In the order of a dial: from the left, then from the top. down: from the top first, as Up and Down go */
static inline int find_before(const find_box *a, const find_box *b, int down)
{
    s32 x = a->x - b->x, y = a->y - b->y;

    return down ? y < 0 || (!y && x < 0) : x < 0 || (!x && y < 0);
}

/* The next subject to the right (up), or to the left, and round; it is locked. down: the next one below (up), or above. 1 -
 * another one than before */
static inline int find_step(find_subject *s, s32 fx, s32 fy, int up, int down)
{
    u32 i, next = FIND_BOXES, end = FIND_BOXES;
    find_box was = s->box;

    if (!s->on)
        return find_lock(s, fx, fy);
    s->locked = 1;
    for (i = 0; i < s->others; i++) {
        const find_box *b = &s->other[i];

        if (end == FIND_BOXES || (up ? find_before(b, &s->other[end], down) : find_before(&s->other[end], b, down)))
            end = i;                        /* where it goes on after the last one */
        if ((up ? find_before(&was, b, down) : find_before(b, &was, down)) &&
            (next == FIND_BOXES || (up ? find_before(b, &s->other[next], down) : find_before(&s->other[next], b, down))))
            next = i;
    }
    if (next == FIND_BOXES)
        next = end;
    if (next == FIND_BOXES)
        return 0;
    s->box = s->other[next];
    s->other[next] = was;
    s->lost = s->want_n = 0;
    return 1;
}

/* No pictures for a while (a photo is being taken): nothing stays but a locked subject, looked for further out afterwards */
static inline void find_pause(find_subject *s)
{
    s->others = s->lasts = s->want_n = 0;
    if (s->on && s->locked) {
        if (s->lost < FIND_HELD_PASSES / 2)
            s->lost = FIND_HELD_PASSES / 2;
    } else {
        s->on = s->locked = 0;
    }
}

/* The boxes whose middle is in a photo of the shape w : h, which the camera cuts from the middle of the 512 x 384 picture at its
 * full width or height. How many: they come first, in their order */
static inline u32 find_in_crop(find_box *b, u32 n, u32 w, u32 h)
{
    s32 x = 256 * 16, y = 192 * 16, dx, dy;
    u32 i, k = 0;

    if (w * 3 >= h * 4)
        y = (s32)(256 * 16 * h / w);
    else
        x = (s32)(192 * 16 * w / h);
    for (i = 0; i < n; i++) {
        dx = b[i].x - 256 * 16, dy = b[i].y - 192 * 16;
        if (dx >= -x && dx <= x && dy >= -y && dy <= y)
            b[k++] = b[i];
    }
    return k;
}

/* The subject after a pass. fx, fy: where the photographer points, 1/16 pixels; held: the camera focuses on it now, so it
 * stays the same one, and longer unseen, as a locked one always is; whole: a pass on the whole picture, which alone tells who else is there. 1 - seen
 * in this pass */
static inline int find_follow(find_subject *s, const find_box *b, u32 n, s32 fx, s32 fy, int held, int whole)
{
    u32 i, k, best = n, same = n;
    s32 v, most = 0;
    int seen = 0;

    s->want_age++;
    if (s->on) {
        same = find_same(s, b, n);
        if (same < n) {
            s->box.score = find_high(b[same].score, s->box.score - 16384);      /* a quarter less a pass: one look sees less */
            s->box.x = find_settle(s->box.x, b[same].x, s->box.w);
            s->box.y = find_settle(s->box.y, b[same].y, s->box.h);
            s->box.w = (s->box.w + b[same].w + 1) / 2;
            s->box.h = (s->box.h + b[same].h + 1) / 2;
            s->lost = 0;
            seen = 1;
        } else if (++s->lost >= (held || s->locked ? FIND_HELD_PASSES : FIND_LOST_PASSES)) {
            s->on = s->locked = 0;
        }
    }
    for (i = 0; i < n; i++) {               /* another: a better box of the same one, or, not while held, a better subject */
        if (i == same || (s->on && (held || s->locked) && !find_nested(&b[i], &s->box)) ||
            (s->locked && !find_shares(&b[i], &s->box, 77)))
            continue;
        v = find_value(&b[i], fx, fy);
        if (v < FIND_START)
            continue;
        if (best == n || v > most) {
            most = v;
            best = i;
        }
    }
    if (best < n && (!s->on || most > find_value(&s->box, fx, fy) + FIND_BETTER) &&
        find_agreed(s, &b[best], s->on ? FIND_SWITCH : FIND_AGREE)) {
        s->box = b[best];
        s->on = 1;
        s->lost = s->want_n = 0;
        seen = 1;
    }
    if (whole) {                            /* the others: in this one and the last, and no part of the subject */
        for (i = 0, k = 0; i < n; i++) {
            u32 j;

            if (b[i].score < FIND_START || (s->on && find_nested(&b[i], &s->box)))
                continue;
            for (j = 0; j < s->lasts && !find_shares(&b[i], &s->last[j], 77); j++)
                ;
            if (j < s->lasts)
                s->other[k++] = b[i];
        }
        s->others = k;
        for (i = 0; i < n; i++)
            s->last[i] = b[i];
        s->lasts = n;
    }
    return seen;
}

/* The place to focus on: the wanted one, or the nearest to it that the autofocus reaches (x0..x1, y0..y1) and that is still
 * on the subject, an eighth inside its box. All in the box's units. 0 - none */
static inline int find_reach(const find_box *b, s32 x0, s32 x1, s32 y0, s32 y1, s32 *x, s32 *y)
{
    s32 w = b->w * 3 / 8, h = b->h * 3 / 8;

    if (*x >= x0 && *x <= x1 && *y >= y0 && *y <= y1)
        return 1;
    x0 = find_high(x0, b->x - w), x1 = find_low(x1, b->x + w);
    y0 = find_high(y0, b->y - h), y1 = find_low(y1, b->y + h);
    if (x0 > x1 || y0 > y1)
        return 0;
    *x = find_low(find_high(*x, x0), x1);
    *y = find_low(find_high(*y, y0), y1);
    return 1;
}

/* The network on a picture made from a seed (camera_test.py's `picture`), as one number over the maps' columns */
static inline void find_check_picture(volatile u32 *p, u32 pixels, u32 seed)
{
    while (pixels--) {
        seed = seed * 1103515245u + 12345u;
        *p++ = seed >> 8;
    }
}

#define FIND_HASH 2166136261u

static inline u32 find_hash(u32 sum, const volatile u8 *map, u32 lines, u32 cols, u32 vectors)
{
    u32 k;

    for (; lines--; map += vectors * 64u)
        for (k = 0; k < cols / 2u; k++)
            sum = ((sum << 5 | sum >> 27) ^ ((const volatile u32 *)map)[k]) * 0x9e3779b1u;
    return sum;
}

static inline u32 find_check_hash(const find_head *h, const volatile u8 *mem)
{
    u32 sum = FIND_HASH, i;

    for (i = 0; i < h->heads; i++) {
        const find_map *m = &h->map[i];

        sum = find_hash(sum, mem + m->at, (u32)m->rows * m->channels, m->cols, m->vectors);
    }
    return sum;
}

/* 1 - a layer's record stays inside the blob and the memory */
static inline int find_layer_good(const find_head *h, const find_layer *l)
{
    return !(l->at & 3) && l->at <= h->blob && h->blob - l->at >= sizeof(l->cut) && l->cut[0] && !(l->map & 63) && l->cols <= 512 &&
           l->vectors && l->vectors <= 16 && l->cols <= l->vectors * 32u && l->lines <= h->memory / 64u && l->map <= h->memory &&
           l->lines * l->vectors * 64u <= h->memory - l->map;
}

/* The list ended after a layer; `back`: the list's own words again. was: FIND_CUT words of the caller's between the two */
static inline void find_layer_cut(const find_layer *l, volatile u8 *mem, u32 *was, int back)
{
    volatile u32 *w = (volatile u32 *)(mem + l->at);
    u32 i;

    for (i = 0; i < FIND_CUT && l->cut[i]; i++) {
        if (!back)
            was[i] = w[i];
        w[i] = back ? was[i] : l->cut[i];
    }
}

/* The subject in the firmware's frame of 640 x 480 over the whole picture, kept inside it: the detector's picture is the
 * same picture, 512 x 384. x, y: the centre */
typedef struct {
    s16 x, y, w, h;
} find_frame;

static inline find_frame find_to_frame(const find_box *b)
{
    s32 x0 = find_high((b->x - b->w / 2) * 5 / 64, 4), x1 = find_low((b->x + b->w / 2) * 5 / 64, 635);
    s32 y0 = find_high((b->y - b->h / 2) * 5 / 64, 4), y1 = find_low((b->y + b->h / 2) * 5 / 64, 475);
    find_frame f;

    if (x1 < x0 + 16) {                     /* a sliver at the edge, or tiny: still a box one can see */
        x0 = find_high(4, find_low((x0 + x1) / 2 - 8, 619));
        x1 = x0 + 16;
    }
    if (y1 < y0 + 16) {
        y0 = find_high(4, find_low((y0 + y1) / 2 - 8, 459));
        y1 = y0 + 16;
    }
    f.x = (s16)((x0 + x1) / 2);
    f.y = (s16)((y0 + y1) / 2);
    f.w = (s16)(x1 - x0);
    f.h = (s16)(y1 - y0);
    return f;
}

/* The heads of the other subjects, for their frames: one that is not found for a few whole pictures goes on with its body */
#define FIND_HEAD_PASSES 10u
typedef struct {
    u32 n;
    struct {
        find_box body, head;
        u32 on;                             /* passes it still stands for, 0 none */
    } of[FIND_BOXES];
} find_heads;

static inline void find_other_heads(find_heads *h, const find_pool *p, const find_box *other, u32 n, int whole)
{
    find_heads was = *h;
    const find_box *b;
    u32 i, k;

    h->n = n = n < FIND_BOXES ? n : FIND_BOXES;
    for (i = 0; i < n; i++) {
        h->of[i].body = other[i];
        h->of[i].on = 0;
        b = whole ? find_best_beak(p, &other[i]) : 0;
        if (b) {
            h->of[i].head = *b;
            h->of[i].on = FIND_HEAD_PASSES;
            continue;
        }
        for (k = 0; k < was.n && !(was.of[k].on && find_inside(&was.of[k].body, &other[i]) && find_inside(&other[i], &was.of[k].body)); k++)
            ;
        if (k == was.n)
            continue;
        h->of[i].head = was.of[k].head;
        h->of[i].head.x += other[i].x - was.of[k].body.x, h->of[i].head.y += other[i].y - was.of[k].body.y;
        h->of[i].on = was.of[k].on - (u32)(whole != 0);
        was.of[k].on = 0;
    }
}

/* The one of a subject that was among the others */
static inline const find_box *find_known_head(const find_heads *h, const find_box *body)
{
    u32 i;

    for (i = 0; i < h->n; i++)
        if (h->of[i].on && find_inside(&h->of[i].body, body) && find_inside(body, &h->of[i].body))
            return &h->of[i].head;
    return 0;
}

/* The eye's own small frame: a sixth of the subject's, from 16 to 40 */
static inline find_frame find_eye_frame(const find_box *b, s32 x, s32 y)
{
    find_box e;

    e.score = 0;
    e.x = x;
    e.y = y;
    e.w = e.h = find_low(find_high(find_high(b->w, b->h) / 6, 13 * 16), 32 * 16);
    return find_to_frame(&e);
}

#endif
