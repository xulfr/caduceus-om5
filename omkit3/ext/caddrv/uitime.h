/* Screen timeouts of E148 1.100 (drv.c, drv_ui_timeout): the picture mode screen closes 8 s after its last input. Its
 * handlers arm the software timer 0x60f10fd2 (d0 event id 500, d1 the time in ms) from nine places, each
 *     2c f4 01      mov 500,d0
 *     2d lo hi      mov ms,d1      <- the site: a signed 16-bit immediate, so 32767 ms at most
 *     dd rel32      call 0x60f10fd2
 * (static analysis and OM-Emu traces of the Caduceus project, firmware/om5ii/pm_timeout.py: opening the screen, up,
 * down, left, right, both dials, the sidebar's row items and a tap; the super control panel, the direct WB screen and
 * the menus arm the same event elsewhere and keep 8 s). Plain C over the image's bytes, also run by the host tests
 * (tests/host/test_uitime.c). The bytes are code: an instruction cache line already holding a site keeps the old time
 * until it is evicted (no run-time invalidation on this firmware); both values are valid, so that is a delay only */
#ifndef UITIME_H
#define UITIME_H

#include "omk_types.h"

#define UT_TIMER 0x60f10fd2
#define UT_EVENT 500
#define UT_STOCK_MS 8000
#define UT_PM_SITES 9

static const u32 ut_pm_sites[UT_PM_SITES] = {
    0x60e3c4f8, 0x60e3c567, 0x60e3c5ea, 0x60e3c6df, 0x60e3c7db, 0x60e3c8de, 0x60e3c9d6, 0x60e3ca98, 0x60e3daca,
};

/* The time a site arms now, in ms; -1 - the site is not `mov 500,d0; mov imm16,d1; call UT_TIMER`. delta: what turns a
 * firmware address into a pointer to its byte (the uncached alias on the camera, a buffer in the host tests) */
static inline s32 ut_site_ms(uptr delta, u32 site)
{
    volatile const u8 *p = (volatile const u8 *)((uptr)site + delta);
    u32 rel;

    if (p[-3] != 0x2c || p[-2] != (UT_EVENT & 0xff) || p[-1] != (UT_EVENT >> 8) || p[0] != 0x2d || p[3] != 0xdd)
        return -1;
    rel = p[4] | (u32)p[5] << 8 | (u32)p[6] << 16 | (u32)p[7] << 24;
    if (site + 3 + rel != UT_TIMER)
        return -1;
    return (s16)(p[1] | p[2] << 8);
}

/* Every site holds the stock time or `cur`, the time written last: 0; else -2 and nothing may be written (another
 * firmware, or someone else's patch) */
static inline int ut_check(uptr delta, const u32 *sites, u32 n, s32 cur)
{
    u32 i;
    s32 v;

    for (i = 0; i < n; i++) {
        v = ut_site_ms(delta, sites[i]);
        if (v != UT_STOCK_MS && v != cur)
            return -2;
    }
    return 0;
}

/* The aligned word at addr as it is with every site's immediate set to ms: its stock with the immediate's bytes that
 * fall in it replaced (visit.c: what the broker's word_set writes; the opcode bytes stay) */
static inline u32 ut_word(u32 addr, u32 stock, const u32 *sites, u32 n, u32 ms)
{
    u32 i, k, at, v = stock;

    for (i = 0; i < n; i++)
        for (k = 1; k <= 2; k++)
            if (((sites[i] + k) & ~3u) == addr) {
                at = (sites[i] + k) & 3;
                v = (v & ~(0xffu << (8 * at))) | (((k == 1 ? ms : ms >> 8) & 0xffu) << (8 * at));   /* little-endian */
            }
    return v;
}

#endif
