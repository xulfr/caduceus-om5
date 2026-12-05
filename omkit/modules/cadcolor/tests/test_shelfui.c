/* Host test of CADCOLOR's shelf frame (../shelfui.c over Codex's portable panel and display list builder), built by
 * omkit/build.py --test: frames for 1, 2, 3 and 10 looks, every cursor, the stress names of 12 characters, applied or not,
 * a failed apply; each a CANI drawing core takes (API 28 limits: 320 records, 64 KiB; every record as core's check).
 * Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../shelf_state.c"
#include "../shelf_panel.c"
#include "../shelf_list.c"
#include "../shelfui.c"

static int failed;
static u32 max_records, max_bytes;

#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);             \
            failed++;                                                           \
        }                                                                       \
    } while (0)

static u32 rd16(const u8 *p)
{
    return p[0] | p[1] << 8;
}

static u32 rd32(const u8 *p)
{
    return rd16(p) | rd16(p + 2) << 16;
}

/* core/cani.c's checks with ui_draw's limits: 0 - taken */
static const char *cani(const u8 *b, u32 n)
{
    u32 count, o, r, i, nseg, npts, pts, s;

    if (n < 64 || rd16(b) != 1 || rd16(b + 2) != 1 || rd16(b + 4) != 256 || rd16(b + 6) != 256)
        return "header";
    count = rd16(b + 8);
    if (!count || count > 320 || rd32(b + 12) > 65536 || n != 64 + rd32(b + 12))
        return "limits";
    for (r = 0, o = 64; r < count; r++) {
        if (o + 16 > n || b[o] < 1 || b[o] > 3 || b[o + 1] > 2)
            return "record";
        if (b[o] == 3 && (rd32(b + o + 8) < 0x3c000000u || rd32(b + o + 8) > 0x41800000u))
            return "stroke width";
        nseg = rd16(b + o + 12);
        npts = rd16(b + o + 14);
        if (!nseg || nseg > 352 || npts > 320 || o + 16 + ((nseg + 3) & ~3u) + 4 * npts > n)
            return "segments";
        for (i = 0, pts = 0; i < nseg; i++) {
            s = b[o + 16 + i];
            if (!i && s != 2)
                return "first segment";
            pts += s == 2 || s == 4 ? 1 : s == 10 ? 2 : s == 12 ? 3 : 0;
            if (s && s != 2 && s != 4 && s != 10 && s != 12)
                return "segment";
        }
        if (pts != npts)
            return "points";
        o += 16 + ((nseg + 3) & ~3u);
        for (i = 0; i < 2 * npts; i++, o += 2)
            if ((s16)rd16(b + o) < 0 || (s16)rd16(b + o) > 1024)
                return "outside";
    }
    return o == n ? 0 : "length";
}

static u8 buf[SHELF_FRAME_MAX];
static char names[10][SHELF_NAME + 1];

static void frames(int count, int stress)
{
    static const char *film[10] = {"Portra 400", "Velvia 50", "Gold 200", "Ektar 100", "Kodachrome64", "CineStill800",
                                   "Provia 100F", "Pro 400H", "Superia 400", "Portra 160"};
    struct shelf s;
    int i, applied, fail;
    u32 n;
    const char *why;

    memset(names, 0, sizeof(names));
    for (i = 0; i < count; i++)
        strncpy(names[i], stress ? "WWWWWWWWWWWW" : film[i], SHELF_NAME);
    for (applied = -1; applied < count; applied += count > 2 ? count / 2 + 1 : 1)
        for (fail = 0; fail < 2; fail++) {
            memset(&s, 0, sizeof(s));
            CHECK(shelf_open(&s, 1, count, applied));
            for (i = 0; i < count; i++) {
                s.cursor = i;
                s.apply_failed = fail;
                n = shelfui_frame(buf, sizeof(buf), &s, names, applied >= 0 ? names[applied] : "None");
                why = n ? cani(buf, n) : "no frame";
                if (why)
                    fprintf(stderr, "%d looks, cursor %d, applied %d: %s\n", count, i, applied, why);
                CHECK(!why);
                if (n && rd16(buf + 8) > max_records)
                    max_records = rd16(buf + 8);
                if (n > max_bytes)
                    max_bytes = n;
            }
        }
}

int main(void)
{
    struct shelf closed;

    frames(1, 0);
    frames(2, 0);
    frames(3, 0);
    frames(10, 0);
    frames(10, 1);
    memset(&closed, 0, sizeof(closed));
    CHECK(shelfui_frame(buf, sizeof(buf), &closed, names, "") == 0);   /* no visit: no frame */
    CHECK(max_records <= 320 && max_bytes <= SHELF_FRAME_MAX);
    if (failed)
        return 1;
    printf("ok\n");
    return 0;
}
