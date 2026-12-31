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
#define FIND_MEMORY_MAX 0x200000u
#define FIND_START (-26573)                 /* a new subject's least score, 16.16 before the sigmoid: 40 % (D265) */
#define FIND_KEEP (-55705)                  /* the present one's: 30 % */
#define FIND_EYE_LEAST (-55525)             /* an eye: 30 % */
#define FIND_EYE_SCORE 5u                   /* its channels in its map: the score, then the place */
#define FIND_LOST_PASSES 6u                 /* passes without it until it is gone */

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

typedef struct {
    find_box box;                           /* the subject */
    u32 on, lost;                           /* 1 - there is one; passes since it was last seen */
} find_subject;

static inline int find_tag(const char *a, const char *b)
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

static inline int find_has_eyes(const find_head *h)
{
    return find_tag(h->eyes.magic, "EYE1");
}

static inline int find_has_check(const find_head *h)
{
    return find_tag(h->check.magic, "CHK1");
}

/* 0, or why the file is not one this can run */
static inline const char *find_head_bad(const find_head *h, u32 width, u32 height)
{
    u32 i;

    if (!find_tag(h->magic, "BIRD") || h->version != 1)
        return "not a detector's file";
    if (h->width != width || h->height != height)
        return "another picture size";
    if (!h->heads || h->heads > FIND_HEADS || h->memory > FIND_MEMORY_MAX || (h->memory & 63) || (h->blob & 3) ||
        h->blob > h->memory || (h->picture & 63) || h->picture > h->memory || h->memory - h->picture < width * height * 4u)
        return "sizes that do not fit";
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

/* The boxes' common part in 1/256 of what they cover together */
static inline u32 find_overlap(const find_box *a, const find_box *b)
{
    s32 w = find_low(a->x + a->w / 2, b->x + b->w / 2) - find_high(a->x - a->w / 2, b->x - b->w / 2);
    s32 h = find_low(a->y + a->h / 2, b->y + b->h / 2) - find_high(a->y - a->h / 2, b->y - b->h / 2);
    u32 both, all;

    if (w <= 0 || h <= 0)
        return 0;
    both = ((u32)w >> 4) * ((u32)h >> 4);   /* whole pixels: a side is at most 144 cells of 32 */
    all = ((u32)a->w >> 4) * ((u32)a->h >> 4) + ((u32)b->w >> 4) * ((u32)b->h >> 4) - both;
    return !all ? 0 : all < 0x1000000u ? both * 256u / all : both / (all >> 8);
}

/* The best boxes of a pass scoring at least `least`, the best first, none much over a better one. mem: the network's
 * memory after the pass. The scores are read two at a time: the memory is past the cache */
static inline u32 find_boxes(const find_head *h, const volatile u8 *mem, s32 least, find_box *out, s32 *top)
{
    u32 n = 0, i, x, y, k;

    *top = -0x7fffffff;
    for (i = 0; i < h->heads; i++) {
        const find_map *m = &h->map[i];
        const volatile s16 *maps = (const volatile s16 *)(mem + m->at);
        s32 raw = -32768;

        for (y = 0; y < m->rows; y++) {
            const volatile u32 *p = (const volatile u32 *)(maps + y * m->channels * m->vectors * 32u);
            u32 pair = 0;

            for (x = 0; x < m->cols; x++) {
                s32 v, score;
                find_box b;

                if (!(x & 1))
                    pair = p[x >> 1];
                v = (s16)(x & 1 ? pair >> 16 : pair);
                if (v <= raw)               /* no better than a value already known to be too low */
                    continue;
                score = find_real(v, m->unit[0]);
                if (score > *top)
                    *top = score;
                if (score < least) {
                    raw = v;
                    continue;
                }
                if (n == FIND_BOXES && score <= out[n - 1].score)
                    continue;
                b = find_cell(m, maps, x, y, score);
                if (b.w < 16 || b.h < 16)
                    continue;
                for (k = 0; k < n && (out[k].score < score || find_overlap(&out[k], &b) < 115); k++)
                    ;
                if (k < n)                  /* a better one is there (45 % in common) */
                    continue;
                for (k = 0; k < n;) {       /* the worse ones it covers go */
                    if (out[k].score < score && find_overlap(&out[k], &b) >= 115) {
                        u32 j;

                        for (j = k + 1; j < n; j++)
                            out[j - 1] = out[j];
                        n--;
                    } else {
                        k++;
                    }
                }
                if (n == FIND_BOXES)
                    n--;
                for (k = n++; k && out[k - 1].score < score; k--)
                    out[k] = out[k - 1];
                out[k] = b;
            }
        }
    }
    return n;
}

/* The subject after a pass: the box that goes on from the present one, else, once that is lost, the best new one. 1 - seen
 * in this pass */
static inline int find_follow(find_subject *s, const find_box *b, u32 n)
{
    u32 i, best = n, most = 0;

    if (s->on) {
        for (i = 0; i < n; i++) {
            u32 o = find_overlap(&s->box, &b[i]);

            if (o >= 51 && o > most) {      /* a fifth in common */
                most = o;
                best = i;
            }
        }
        if (best == n) {                    /* moved further than its size allows for: a centre inside the other */
            for (i = 0; i < n && best == n; i++) {
                s32 dx = b[i].x - s->box.x, dy = b[i].y - s->box.y, w = find_high(b[i].w, s->box.w),
                    t = find_high(b[i].h, s->box.h);

                if (find_high(dx, -dx) * 2 < w && find_high(dy, -dy) * 2 < t)
                    best = i;
            }
        }
        if (best < n) {
            s->box.score = b[best].score;
            s->box.x = b[best].x;
            s->box.y = b[best].y;
            s->box.w = (s->box.w + b[best].w + 1) / 2;      /* the size settles, the place follows at once */
            s->box.h = (s->box.h + b[best].h + 1) / 2;
            s->lost = 0;
            return 1;
        }
        if (++s->lost < FIND_LOST_PASSES)
            return 0;
        s->on = 0;
    }
    if (!n || b[0].score < FIND_START)
        return 0;
    s->box = b[0];
    s->on = 1;
    s->lost = 0;
    return 1;
}

/* The subject's eye: the best eye whose cell and place are in its box. 1 and its place in 1/16 pixels, 0 none good enough.
 * The rule the training measures by: tools/nn/train/model.py, `add_eyes` */
static inline int find_eye(const find_head *h, const volatile u8 *mem, const find_box *b, s32 *ex, s32 *ey)
{
    const find_map *m = &h->map[find_has_eyes(h) ? h->eyes.map : 0];
    const volatile s16 *maps = (const volatile s16 *)(mem + m->at);
    s32 x0 = b->x - b->w / 2, x1 = b->x + b->w / 2, y0 = b->y - b->h / 2, y1 = b->y + b->h / 2;
    s32 side = (s32)m->cell * 16, best = -32769, col, row;
    u32 step = m->vectors * 32u;

    if (!find_has_eyes(h))
        return 0;
    for (row = find_high(y0, 0) / side; row < (s32)m->rows && row * side < y1; row++) {
        const volatile s16 *p = maps + ((u32)row * m->channels + FIND_EYE_SCORE) * step;

        for (col = find_high(x0, 0) / side; col < (s32)m->cols && col * side < x1; col++) {
            s32 v = p[col], x, y;

            if (v <= best || find_real(v, h->eyes.unit[0]) < FIND_EYE_LEAST)
                continue;
            x = (col * 65536 + 0x8000 + find_clamp(find_real(p[step + (u32)col], h->eyes.unit[1]), 16 << 16)) * (s32)m->cell / 4096;
            y = (row * 65536 + 0x8000 + find_clamp(find_real(p[2 * step + (u32)col], h->eyes.unit[2]), 16 << 16)) * (s32)m->cell /
                4096;
            if (x < x0 || x > x1 || y < y0 || y > y1)
                continue;
            best = v;
            *ex = x;
            *ey = y;
        }
    }
    return best >= -32768;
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
