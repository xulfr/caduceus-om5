/* The recipe archive: see recfile.h */
#include "recfile.h"
#include "looks.h"
#include "mono.h"
#include "studioarchive.h"

#define REC_COLOUR_MAX REC_SIZE(STUDIO_COPIES, STUDIO_RECORD_MAX)   /* each with a blend and format v2 fields */
#define REC_MONO_MAX REC_SIZE(MONO_COPIES, sizeof(struct mono_look))
#define REC_WORDS (((REC_COLOUR_MAX > REC_MONO_MAX ? REC_COLOUR_MAX : REC_MONO_MAX) + 3) / 4)
static u32 rec_buf32[REC_WORDS];
u8 *const rec_buf = (u8 *)rec_buf32;
const u32 REC_BUF_SIZE = sizeof(rec_buf32);

static u32 rf_get16(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8; }
static u32 rf_get32(const u8 *p) { return rf_get16(p) | rf_get16(p + 2) << 16; }
static void rf_put16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void rf_put32(u8 *p, u32 v) { rf_put16(p, v); rf_put16(p + 2, v >> 16); }

int (*rec_absent)(const char *path);

int rec_load(const omk_api *api, omk_mod *m, const char *path, u8 *buf, u32 cap)
{
    omk_file *f;
    u8 extra;

    if (rec_absent && rec_absent(path))
        return 0;
    f = api->file_open(m, path, "r");
    if (!f)
        return 0;
    u32 n = api->file_read(f, buf, cap), tail = api->file_read(f, &extra, 1);
    api->file_close(f);
    return tail || n < REC_HEAD + 4 ? -1 : (int)n;
}

int rec_head_read(const u8 *buf, u32 n, int slot, struct rec_head *h)
{
    if (n < REC_HEAD + 4 || buf[0] != 'C' || buf[1] != 'A' || buf[2] != 'D' || buf[3] != 'R' ||
        rf_get16(buf + 4) < REC_VERSION_MIN || rf_get16(buf + 4) > REC_VERSION || rf_get16(buf + 6) != REC_HEAD ||
        rf_get16(buf + 22))
        return 0;
    h->version = (u16)rf_get16(buf + 4);
    h->generation = rf_get32(buf + 8);
    h->bank = rf_get32(buf + 12);
    h->count = rf_get32(buf + 16);
    h->home = (signed char)buf[20];
    h->kind = buf[21];
    h->builtin_favs = rf_get32(buf + 24);
    h->length = rf_get32(buf + 28);
    if (h->length != n || !h->generation || (int)(h->generation & 1) != slot || h->home < -1 || h->home > 2)
        return 0;
    return looks_crc32(buf, n - 4) == rf_get32(buf + n - 4);
}

int rec_next(const u8 *buf, const struct rec_head *h, u32 *at, const u8 **payload, u32 *length, u32 *flags)
{
    u32 end = h->length - 4;

    if (*at + REC_ENTRY > end)
        return 0;
    *length = rf_get16(buf + *at);
    *flags = buf[*at + 3];
    if (buf[*at + 2] != h->kind || *length > end - *at - REC_ENTRY)
        return 0;
    *payload = buf + *at + REC_ENTRY;
    *at += REC_ENTRY + *length;
    return 1;
}

u32 rec_open(u8 *buf, const struct rec_head *h)
{
    for (u32 i = 0; i < REC_HEAD; i++)
        buf[i] = 0;
    buf[0] = 'C'; buf[1] = 'A'; buf[2] = 'D'; buf[3] = 'R';
    rf_put16(buf + 4, h->version ? h->version : REC_VERSION_MIN);
    rf_put16(buf + 6, REC_HEAD);
    rf_put32(buf + 8, h->generation);
    rf_put32(buf + 12, h->bank);
    rf_put32(buf + 16, h->count);
    buf[20] = (u8)h->home;
    buf[21] = h->kind;
    rf_put32(buf + 24, h->builtin_favs);
    return REC_HEAD;
}

int rec_put(u8 *buf, u32 cap, u32 *at, const void *payload, u32 length, u32 flags, u8 kind)
{
    if (length > 0xffff || *at + REC_ENTRY + length + 4 > cap)
        return 0;
    rf_put16(buf + *at, length);
    buf[*at + 2] = kind;
    buf[*at + 3] = (u8)flags;
    for (u32 i = 0; i < length; i++)
        buf[*at + REC_ENTRY + i] = ((const u8 *)payload)[i];
    *at += REC_ENTRY + length;
    return 1;
}

u32 rec_close(u8 *buf, u32 at, u32 *crc)
{
    rf_put32(buf + 28, at + 4);
    *crc = looks_crc32(buf, at);
    rf_put32(buf + at, *crc);
    return at + 4;
}

int rec_store(const omk_api *api, omk_mod *m, const char *path, const u8 *buf, u32 n)
{
    omk_file *f = api->file_open(m, path, "w");
    static u32 back32[1024];                /* 4 KB at a time (D190); only the core task saves */
    const u8 *back = (const u8 *)back32;

    if (!f)
        return 0;
    u32 w = api->file_write(f, buf, n);
    api->file_close(f);
    if (w != n || !(f = api->file_open(m, path, "r")))
        return 0;
    u32 at = 0, got;
    while ((got = api->file_read(f, back32, sizeof(back32))) > 0) {
        for (u32 i = 0; i < got; i++)
            if (at + i >= n || back[i] != buf[at + i]) {
                api->file_close(f);
                return 0;
            }
        at += got;
    }
    api->file_close(f);
    return at == n;
}
