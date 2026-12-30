/* The work list of FRONT.DSP (tools/nn/front.py): a Live View picture (Y Cb Y Cr, two bytes a pixel) to the 512 x 384
 * picture R G B 0 a detector reads. Plain C, no firmware: tools/nn/front_check.py runs this very code with the program in an
 * emulator of the engine.
 *
 * The list, the lane tables and the places depend on the geometry alone. The addresses of the two pictures are the
 * program's parameters, so a new picture needs no new list. The includer defines u8, u16, u32. */
#ifndef FRONT_H
#define FRONT_H

#include "front_at.h"

#define FRONT_W 512u                        /* the detector's picture */
#define FRONT_H_ 384u
#define FRONT_ROW (FRONT_W * 4u)
#define FRONT_CHUNK 0x400u                  /* the list goes to the engine's local memory in pieces, two at a time there */
#define FRONT_CHUNK_WORDS (FRONT_CHUNK / 4u)
#define FRONT_CHUNKS 60u
#define FRONT_LIST_LOCAL 0x1400u
#define FRONT_TERMS 6u                      /* picks for 32 pixels: three halves of source vectors for each 16 */
#define FRONT_ACROSS (FRONT_W / 32u)

/* The block in main memory, 64-byte aligned */
#define FRONT_PLACES (FRONT_CHUNKS * FRONT_CHUNK)
#define FRONT_PLACES_BYTES (FRONT_ACROSS * FRONT_TERMS * 2u)
#define FRONT_TABLES (FRONT_PLACES + ((FRONT_PLACES_BYTES + 63u) & ~63u))
#define FRONT_TABLE_VECTORS (FRONT_ACROSS * FRONT_TERMS)
#define FRONT_ZEROS (FRONT_TABLES + FRONT_TABLE_VECTORS * 64u)
#define FRONT_BYTES (FRONT_ZEROS + FRONT_ROW)
#define FRONT_PAR_WORDS 4u                  /* the block, 0, the source picture (64-byte aligned), the detector's picture */

/* Lane memory, vectors of 64 bytes */
#define FRONT_L_IN(slot, row) ((slot) * 256u + (row) * 128u)
#define FRONT_L_SAMPLES 512u
#define FRONT_L_TABLES 704u
#define FRONT_L_OUT(slot) (800u + (slot) * 32u)
#define FRONT_L_PLANES 864u
#define FRONT_L_ZEROS 912u

/* The part of the source that is shown, and where it lies in the detector's picture (the rest is black) */
typedef struct {
    u32 stride;                             /* bytes from one source row to the next, a multiple of 64 */
    u32 x, y, w, h;                         /* source pixels; x and w even */
    u32 to_x, to_y, to_w, to_h;             /* front_fit */
} front_geom;

/* The part put into 512 x 384 at its own shape, in the middle. 0; -1 a size this cannot take */
static inline int front_fit(front_geom *g)
{
    u32 lead = (g->x * 2u & 63u) / 4u;

    if (!g->w || !g->h || (g->x & 1) || (g->w & 1) || (g->stride & 63) || (g->x + g->w) * 2u > g->stride || g->w < 64 ||
        lead + g->w / 2u > 1024u || g->h < 48 || g->h > 2048)
        return -1;
    if (g->w * FRONT_H_ >= g->h * FRONT_W) {
        g->to_w = FRONT_W;
        g->to_h = (g->h * FRONT_W + g->w / 2u) / g->w;
    } else {
        g->to_h = FRONT_H_;
        g->to_w = (g->w * FRONT_H_ + g->h / 2u) / g->h;
    }
    if (g->to_w < 32 || g->to_h < 32 || g->w > g->to_w * 4u)
        return -1;
    g->to_x = (FRONT_W - g->to_w) / 2u;
    g->to_y = (FRONT_H_ - g->to_h) / 2u;
    return 0;
}

/* The two source rows of picture row y (0..to_h - 1) */
static inline void front_rows(const front_geom *g, u32 y, u32 *a, u32 *b)
{
    *a = g->y + ((4u * y + 2u) * g->h - g->h) / (4u * g->to_h);
    *b = g->y + ((4u * y + 2u) * g->h + g->h) / (4u * g->to_h);
}

/* The sample of picture column x (0..to_w - 1): sample i is the sum of the pixel pairs i - 1 and i of the part */
static inline u32 front_sample(const front_geom *g, u32 x)
{
    u32 pairs = g->w / 2u, i = ((2u * x + 1u) * pairs + g->to_w) / (2u * g->to_w);

    return i < 1u ? 1u : i > pairs - 1u ? pairs - 1u : i;
}

typedef struct {
    volatile u32 *list;
    u32 chunk, used, issued, waited, bad;
} front_list;

static inline void front_put(front_list *l, u32 w)
{
    if (l->used >= FRONT_CHUNK_WORDS) {
        l->bad = 1;
        return;
    }
    l->list[l->chunk * FRONT_CHUNK_WORDS + l->used++] = w;
}

/* The transfers end in the order they were given: wait until number `n` (from 1) has */
static inline void front_need(front_list *l, u32 n)
{
    static const u32 wait[5] = {0, FRONT_WAIT1, FRONT_WAIT2, FRONT_WAIT3, FRONT_WAIT4};
    u32 k;

    while (n > l->waited) {
        k = n - l->waited < 4u ? n - l->waited : 4u;
        front_put(l, wait[k]);
        l->waited += k;
    }
}

static inline u32 front_transfer(front_list *l, u32 routine, u32 units, u32 bytes, u32 main_at, u32 mem)
{
    front_put(l, routine);
    front_put(l, units);
    front_put(l, bytes / 16u);
    front_put(l, main_at);
    front_put(l, mem);
    return ++l->issued;
}

static inline u32 front_next_chunk(front_list *l)
{
    u32 n = l->chunk + 1u;

    return front_transfer(l, FRONT_LOCAL, FRONT_CHUNK_WORDS, FRONT_CHUNK, n * FRONT_CHUNK,
                          FRONT_LIST_LOCAL + FRONT_CHUNK * (n & 1u));
}

/* The lane tables and the places of the picks. 0; -1 */
static inline int front_tables(const front_geom *g, volatile u8 *block)
{
    volatile u16 *places = (volatile u16 *)(block + FRONT_PLACES), *t = (volatile u16 *)(block + FRONT_TABLES);
    u32 lead = (g->x * 2u & 63u) / 4u, v, half, first, last, x, i, n, col;

    for (i = 0; i < FRONT_TABLE_VECTORS * 32u; i++)
        t[i] = 16;                          /* 16: nothing, 0 */
    for (v = 0; v < FRONT_ACROSS; v++) {
        for (half = 0; half < 2; half++) {
            first = ~0u;
            last = 0;
            for (x = 0; x < 16; x++) {
                col = v * 32u + half * 16u + x;
                if (col < g->to_x || col >= g->to_x + g->to_w)
                    continue;
                i = lead + front_sample(g, col - g->to_x);
                if (first == ~0u)
                    first = i >> 4;
                n = (i >> 4) - first;
                if (n >= FRONT_TERMS / 2u)
                    return -1;
                last = i >> 4;
                n = half * (FRONT_TERMS / 2u) + n;
                t[((v * FRONT_TERMS + n) * 32u) + half * 16u + x] = (u16)(i & 15u);
            }
            for (n = 0; n < FRONT_TERMS / 2u; n++) {
                i = first != ~0u && first + n <= last ? first + n : half;   /* a half of a source vector; a pick
                                                                                without lanes takes the first */
                /* the vector as it is when the half lies where these pixels do, else the one with its halves changed */
                places[v * FRONT_TERMS + half * (FRONT_TERMS / 2u) + n] = (u16)((i >> 1) + ((i & 1u) == half ? 0u : 32u));
            }
        }
    }
    return 0;
}

/* Everything the program reads besides the two pictures. rows: FRONT_H_; a check may ask for the first ones alone. 0; -1 a
 * geometry it cannot do */
static inline int front_build(const front_geom *g, void *mem, u32 rows)
{
    volatile u8 *block = (volatile u8 *)mem;
    front_list l = {(volatile u32 *)mem, 0, 0, 0, 0, 0};
    u32 lead = g->x * 2u & 63u, bytes = (lead + g->w * 2u + 127u) & ~127u, at = g->x * 2u - lead;
    u32 i, y, a, b, next, slot, in[2] = {0, 0}, out[2] = {0, 0}, need;

    if (front_tables(g, block))
        return -1;
    for (i = 0; i < FRONT_ROW / 4u; i++)
        ((volatile u32 *)(block + FRONT_ZEROS))[i] = 0;
    next = front_next_chunk(&l);
    front_put(&l, FRONT_CONSTANTS);
    front_transfer(&l, FRONT_LOCAL, FRONT_PLACES_BYTES / 4u, FRONT_PLACES_BYTES, FRONT_PLACES, 0);
    front_transfer(&l, FRONT_IN16, FRONT_TABLE_VECTORS, FRONT_TABLE_VECTORS * 64u, FRONT_TABLES, FRONT_L_TABLES * 64u);
    front_need(&l, front_transfer(&l, FRONT_IN16, FRONT_ROW / 64u, FRONT_ROW, FRONT_ZEROS, FRONT_L_ZEROS * 64u));
    for (y = 0; y < rows; y++) {
        if (l.used + 38u > FRONT_CHUNK_WORDS) {             /* a row's words, the waits and the way to the next piece */
            front_need(&l, next);
            front_put(&l, FRONT_GOTO);
            front_put(&l, FRONT_LIST_LOCAL + FRONT_CHUNK * ((l.chunk + 1u) & 1u));
            for (; l.used < FRONT_CHUNK_WORDS;)
                front_put(&l, 0);
            if (++l.chunk + 1u >= FRONT_CHUNKS)
                return -1;
            l.used = 0;
            next = front_next_chunk(&l);
        }
        if (y < g->to_y || y >= g->to_y + g->to_h) {
            if (l.issued - l.waited > 4u)
                front_need(&l, l.issued - 2u);
            front_transfer(&l, FRONT_DST16, FRONT_ROW / 64u, FRONT_ROW, y * FRONT_ROW, FRONT_L_ZEROS * 64u);
            continue;
        }
        i = y - g->to_y;
        for (; i < g->to_h; i++) {          /* this row's source rows, at the first one; then the next row's */
            slot = i & 1u;
            if (!in[slot]) {
                front_rows(g, i, &a, &b);
                front_transfer(&l, FRONT_SRC8, bytes / 32u, bytes, a * g->stride + at, FRONT_L_IN(slot, 0) * 64u);
                in[slot] = front_transfer(&l, FRONT_SRC8, bytes / 32u, bytes, b * g->stride + at, FRONT_L_IN(slot, 1) * 64u);
            }
            if (i > y - g->to_y)
                break;
        }
        slot = (y - g->to_y) & 1u;
        need = in[slot] > out[slot] ? in[slot] : out[slot];
        front_need(&l, need);
        front_put(&l, FRONT_SPREAD);
        front_put(&l, bytes / 128u);
        front_put(&l, FRONT_L_IN(slot, 0));
        front_put(&l, FRONT_L_IN(slot, 1));
        front_put(&l, FRONT_L_SAMPLES);
        front_put(&l, FRONT_PICK);
        front_put(&l, FRONT_L_SAMPLES);
        front_put(&l, FRONT_L_TABLES);
        front_put(&l, FRONT_L_PLANES);
        front_put(&l, 0);
        front_put(&l, FRONT_COLOUR);
        front_put(&l, FRONT_L_PLANES);
        front_put(&l, FRONT_L_OUT(slot));
        out[slot] = front_transfer(&l, FRONT_DST16, FRONT_ROW / 64u, FRONT_ROW, y * FRONT_ROW, FRONT_L_OUT(slot) * 64u);
        in[slot] = 0;
    }
    front_need(&l, l.issued);
    front_put(&l, FRONT_STOP);
    return l.bad ? -1 : 0;
}

#endif
