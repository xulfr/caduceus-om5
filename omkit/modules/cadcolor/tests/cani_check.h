/* The host tests' check of a frame: core/cani.c's checks with ui_draw's limits (API 30: 512 records, 96 KiB; 256 x 256 or 720 x 480), and
 * CHECK. Included by test_shelfui.c and test_editui.c after <stdio.h> and omk_types.h */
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
    u32 count, o, r, i, nseg, npts, pts, s, w, h;

    if (n < 64 || rd16(b) != 1 || rd16(b + 2) != 1)
        return "header";
    w = rd16(b + 4);
    h = rd16(b + 6);
    if (!(w == 256 && h == 256) && !(w == 720 && h == 480))
        return "size";
    count = rd16(b + 8);
    if (!count || count > 512 || rd32(b + 12) > 98304 || n != 64 + rd32(b + 12))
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
            if ((s16)rd16(b + o) < 0 || (s16)rd16(b + o) > (s32)(4 * (i & 1 ? h : w)))
                return "outside";
    }
    return o == n ? 0 : "length";
}

