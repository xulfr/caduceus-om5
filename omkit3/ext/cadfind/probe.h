/* The engine asked one small question at a time before a detector's first run on a camera (D276): what the CPU writes for
 * PROBE.DSP and how it reads the answers. The steps and their answers: tools/nn/probe.py. Types: omk_types.h */
#ifndef PROBE_H
#define PROBE_H
#include "probe_at.h"

#define PROBE_PAR_WORDS 3u
#define PROBE_SEED 1u

/* tools/nn/probe.py: source() */
static inline void probe_fill(volatile u8 *block)
{
    volatile u32 *w = (volatile u32 *)block;
    u32 i, a, b;

    for (i = 0; i < PROBE_SOURCE / 2u; i += 2) {
        a = (i * 1103u + PROBE_SEED * 77u + 5u) % 16001u - 8000u;
        b = ((i + 1) * 1103u + PROBE_SEED * 77u + 5u) % 16001u - 8000u;
        w[i / 2] = (a & 0xffffu) | b << 16;
    }
    for (i = 0; i < 0x80u; i++)
        w[PROBE_OUT / 4u + i] = 0;
}

/* The answers that are wrong: a bit a result word, a bit a vector from 16 on */
static inline u32 probe_wrong(const probe_step *s, const u32 *words, const volatile u8 *block)
{
    const volatile u32 *out = (const volatile u32 *)(block + PROBE_OUT);
    u32 bad = 0, i, k, h;

    for (i = 0; i < 9; i++)
        if ((s->ask >> i & 1) && words[i] != s->word[i])
            bad |= 1u << i;
    for (i = 0; i < s->vectors; i++) {
        h = 0x811c9dc5u;
        for (k = 0; k < 16; k++)
            h = (h ^ out[i * 16 + k]) * 0x01000193u;
        if (h != s->hash[i])
            bad |= 0x10000u << i;
    }
    return bad;
}
#endif
