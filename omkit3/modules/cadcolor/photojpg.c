/* A saved photo's JPEG: photojpg.h */
#include "photojpg.h"

/* Byte at of the file through the buffer, 0 past its end */
static u32 pj_at(struct pj_dec *d, u32 at)
{
    if (at - d->buf_at >= d->buf_n || at < d->buf_at) {
        int n;

        if (at >= d->src.size)
            return 0;
        d->buf_at = at;
        n = d->src.read(d->src.ctx, at, d->buf, d->src.size - at < PJ_IO ? d->src.size - at : PJ_IO);
        d->buf_n = n > 0 ? (u32)n : 0;
        if (!d->buf_n)
            return 0;
    }
    return d->buf[at - d->buf_at];
}

static u32 pj_be16(struct pj_dec *d, u32 at)
{
    u32 a = pj_at(d, at);
    return a << 8 | pj_at(d, at + 1);
}

/* The notes and EXIF are little endian ("II") or big ("MM") */
struct tiff {
    struct pj_dec *d;
    u32 base, end;                          /* offsets count from base; nothing is read from end on */
    int big;
};

static u32 t16(const struct tiff *t, u32 off)
{
    u32 a, b;

    if (off >= t->end - t->base || t->end - t->base - off < 2)
        return 0;
    a = pj_at(t->d, t->base + off);
    b = pj_at(t->d, t->base + off + 1);
    return t->big ? a << 8 | b : b << 8 | a;
}

static u32 t32(const struct tiff *t, u32 off)
{
    u32 a = t16(t, off), b = t16(t, off + 2);
    return t->big ? a << 16 | b : b << 16 | a;
}

/* Tag's entry in the directory at off: its place, 0 none */
static u32 tiff_find(const struct tiff *t, u32 off, u32 tag)
{
    u32 n = off ? t16(t, off) : 0;

    if (n > 512)
        return 0;
    for (u32 i = 0; i < n; i++)
        if (t16(t, off + 2 + 12 * i) == tag)
            return off + 2 + 12 * i;
    return 0;
}

/* Where an entry's n values of 2 bytes are: in it, or where it points; 0 it has fewer, or they are not of 2 bytes */
static u32 tiff_shorts(const struct tiff *t, u32 e, u32 n)
{
    u32 type = e ? t16(t, e + 2) : 0;

    if ((type != 3 && type != 8) || t32(t, e + 4) < n)
        return 0;
    return t32(t, e + 4) <= 2 ? e + 8 : t32(t, e + 8);
}

static int s16_of(u32 v)
{
    return v & 0x8000 ? (int)v - 65536 : (int)v;
}

static int starts(struct pj_dec *d, u32 at, const char *s, u32 n)
{
    for (u32 i = 0; i < n; i++)
        if (pj_at(d, at + i) != (u8)s[i])
            return 0;
    return 1;
}

static int is_jpeg(struct pj_dec *d, u32 at)
{
    return at < d->src.size && pj_be16(d, at) == 0xffd8 && pj_at(d, at + 2) == 0xff;
}

/* The maker's notes at mn (in the file), CameraSettings (0x2020): the preview and the picture mode. Their offsets count
 * from the notes' own start; the preview's has been counted from the EXIF's or the file's too: taken where a JPEG is */
static void notes(struct pj_dec *d, u32 mn, u32 end, u32 tiff, struct pj_info *o)
{
    struct tiff t = {d, mn, end, 0};
    u32 dir, e, p, v;

    if (starts(d, mn, "OM SYSTEM", 9))
        dir = 16;
    else if (starts(d, mn, "OLYMPUS", 7))
        dir = 12;
    else
        return;
    t.big = pj_at(d, mn + dir - 4) == 'M';
    e = tiff_find(&t, dir, 0x2020);
    if (!e)
        return;
    dir = t32(&t, e + 8);
    e = tiff_find(&t, dir, 0x101);
    p = tiff_find(&t, dir, 0x102);
    if (e && p) {
        u32 at = t32(&t, e + 8), len = t32(&t, p + 8), base[3];

        base[0] = mn;
        base[1] = tiff;
        base[2] = 0;
        for (u32 i = 0; i < 3 && len > 1024 && len < d->src.size && at < d->src.size; i++)
            if (base[i] + at < d->src.size && d->src.size - base[i] - at >= len && is_jpeg(d, base[i] + at)) {
                o->preview_at = base[i] + at;
                o->preview_len = len;
                break;
            }
    }
    if ((p = tiff_shorts(&t, tiff_find(&t, dir, 0x520), 1)) != 0) {
        o->mode = (u16)t16(&t, p);
        o->has |= PJ_HAS_MODE;
    }
    if ((p = tiff_shorts(&t, tiff_find(&t, dir, 0x523), 1)) != 0) {
        int c = s16_of(t16(&t, p));
        if (c >= -2 && c <= 2) {
            o->contrast = (signed char)c;
            o->has |= PJ_HAS_CONTRAST;
        }
    }
    if ((p = tiff_shorts(&t, tiff_find(&t, dir, 0x52e), 12)) != 0) {     /* fours: which, value, least, most */
        u32 n = t32(&t, tiff_find(&t, dir, 0x52e) + 4) / 4;
        for (u32 i = 0; i < n && i < 7; i++) {
            int c = s16_of(t16(&t, p + 8 * i + 2));
            v = t16(&t, p + 8 * i);
            if (c < -7 || c > 7)
                continue;
            if (v == 0x8301)                /* -31999 */
                o->highlights = (signed char)c;
            else if (v == 0x8302)
                o->shadows = (signed char)c;
            else if (v == 0x8303)
                o->midtones = (signed char)c;
            else
                continue;
            o->has |= PJ_HAS_TONE;
        }
    }
    if ((p = tiff_shorts(&t, tiff_find(&t, dir, 0x539), 14)) != 0) {     /* least, most, then the 12 colours from Yellow */
        u32 i;
        for (i = 0; i < 12; i++) {
            int c = s16_of(t16(&t, p + 4 + 2 * i));
            if (c < -5 || c > 5)
                break;
            o->sat[i] = (signed char)c;
        }
        if (i == 12)
            o->has |= PJ_HAS_SAT;
        else
            for (i = 0; i < 12; i++)
                o->sat[i] = 0;
    }
}

static void exif(struct pj_dec *d, u32 at, u32 end, struct pj_info *o)
{
    struct tiff t = {d, at, end, pj_at(d, at) == 'M'};
    u32 dir, e, v;

    if (t16(&t, 2) != 42)
        return;
    dir = t32(&t, 4);
    if ((e = tiff_find(&t, dir, 0x112)) != 0) {
        v = t16(&t, e + 8);
        o->turn = v == 6 ? 1 : v == 3 ? 2 : v == 8 ? 3 : 0;
    }
    v = t16(&t, dir);                       /* the next directory: the thumbnail's */
    if (v && v <= 512 && (v = t32(&t, dir + 2 + 12 * v)) != 0) {
        u32 a = tiff_find(&t, v, 0x201), b = tiff_find(&t, v, 0x202);

        a = a ? t32(&t, a + 8) : 0;
        b = b ? t32(&t, b + 8) : 0;
        if (a && b > 128 && a < end - at && end - at - a >= b && is_jpeg(d, at + a)) {
            o->thumb_at = at + a;
            o->thumb_len = b;
        }
    }
    if (!(e = tiff_find(&t, dir, 0x8769)))
        return;
    dir = t32(&t, e + 8);
    if ((e = tiff_find(&t, dir, 0x8827)) != 0)
        o->iso = (u16)t16(&t, e + 8);
    if ((e = tiff_find(&t, dir, 0x9286)) != 0 && t16(&t, e + 2) == 7 && (v = t32(&t, e + 4)) > 8) {
        u32 p = t32(&t, e + 8), n = v - 8 < PJ_COMMENT ? v - 8 : PJ_COMMENT;

        if (p < end - at && end - at - p >= n + 8 && starts(d, at + p, "ASCII\0\0", 8)) {
            for (u32 i = 0; i < PJ_COMMENT; i++)
                o->comment[i] = i < n ? (char)pj_at(d, at + p + 8 + i) : ' ';
            o->has |= PJ_HAS_COMMENT;
        }
    }
    if ((e = tiff_find(&t, dir, 0x927c)) != 0 && t32(&t, e + 8) < end - at)
        notes(d, at + t32(&t, e + 8), end, at, o);
}

static void reader(struct pj_dec *d, const struct pj_src *src)
{
    d->src = *src;
    d->buf_at = d->buf_n = 0;
}

static int is_sof(u32 m)
{
    return m >= 0xc0 && m <= 0xcf && m != 0xc4 && m != 0xc8 && m != 0xcc;
}

int pj_scan(struct pj_dec *d, const struct pj_src *src, struct pj_info *o)
{
    u32 at = 2;

    for (u32 i = 0; i < sizeof(*o); i++)
        ((u8 *)o)[i] = 0;
    reader(d, src);
    if (!is_jpeg(d, 0))
        return -1;
    for (u32 k = 0; k < 64; k++) {
        u32 m = pj_be16(d, at), n = pj_be16(d, at + 2);

        if (m < 0xff01 || n < 2 || n > src->size || at > src->size - n)
            return -1;
        m &= 255;
        if (m == 0xe1 && n > 16 && starts(d, at + 4, "Exif", 5))
            exif(d, at + 10, at + 2 + n, o);
        if (is_sof(m)) {
            o->h = (u16)pj_be16(d, at + 5);
            o->w = (u16)pj_be16(d, at + 7);
            return o->w && o->h ? 0 : -1;
        }
        if (m == 0xda || m == 0xd9)
            return -1;
        at += 2 + n;
    }
    return -1;
}

/* ---- the picture ---- */

static const u8 zigzag[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55,
    62, 63};

/* The inverse transform to n = 1, 2, 4, 8 points from the first n frequencies, Q12: a(u) cos((2x + 1) u pi / 2n) with
 * a(0) = 1 / sqrt 8, a(u) = 1 / 2 (the 8 point one's amplitudes: a block's mean stays its mean) */
static const s16 idct1[1] = {1448};
static const s16 idct2[4] = {1448, 1448, 1448, -1448};
static const s16 idct4[16] = {1448, 1892, 1448, 784, 1448, 784, -1448, -1892,
                              1448, -784, -1448, 1892, 1448, -1892, 1448, -784};
static const s16 idct8[64] = {
    1448, 2009, 1892, 1703, 1448, 1138, 784, 400, 1448, 1703, 784, -400, -1448, -2009, -1892, -1138,
    1448, 1138, -784, -2009, -1448, 400, 1892, 1703, 1448, 400, -1892, -1138, 1448, 1703, -784, -2009,
    1448, -400, -1892, 1138, 1448, -1703, -784, 2009, 1448, -1138, -784, 2009, -1448, -400, 1892, -1703,
    1448, -1703, 784, 400, -1448, 2009, -1892, 1138, 1448, -2009, 1892, -1703, 1448, -1138, 784, -400};

static const s16 *idct(u32 n)
{
    return n == 1 ? idct1 : n == 2 ? idct2 : n == 4 ? idct4 : idct8;
}

static int huff_make(struct pj_huff *h, const u8 *count, u32 n)
{
    s32 code = 0;
    u32 k = 0;

    for (u32 i = 0; i < 512; i++)
        h->fast[i] = 0;
    for (u32 len = 1; len <= 16; len++) {
        h->first[len] = (s32)k - code;
        for (u32 i = 0; i < count[len - 1]; i++, k++, code++) {
            if (code >> len || k >= n)
                return -1;
            if (len <= 9)
                for (u32 j = 0; j < 1u << (9 - len); j++)
                    h->fast[((u32)code << (9 - len)) + j] = (u16)(len << 8 | h->sym[k]);
        }
        h->last[len] = count[len - 1] ? code - 1 : -1;
        code <<= 1;
    }
    return 0;
}

static u32 next_byte(struct pj_dec *d)
{
    u32 i = d->at - d->buf_at, b;

    if (d->marker || d->at >= d->end) {
        d->marker = 1;
        return 0;
    }
    if (i < d->buf_n) {
        b = d->buf[i];
    } else {
        b = pj_at(d, d->at);
        if (!d->buf_n)
            d->marker = 1;
    }
    if (b == 0xff) {
        if (pj_at(d, d->at + 1)) {          /* a marker: the reader waits before it */
            d->marker = 1;
            return 0;
        }
        d->at++;
    }
    d->at++;
    return b;
}

static void fill(struct pj_dec *d)          /* 25 bits at least */
{
    while (d->have <= 24) {
        d->bits |= next_byte(d) << (24 - d->have);
        d->have += 8;
    }
}

static u32 symbol(struct pj_dec *d, const struct pj_huff *h)
{
    u32 f, len;

    if (d->have < 16)
        fill(d);
    f = h->fast[d->bits >> 23];
    if (f) {
        d->bits <<= f >> 8;
        d->have -= f >> 8;
        return f & 255;
    }
    for (len = 10; len <= 16; len++) {
        s32 code = (s32)(d->bits >> (32 - len));
        if (code <= h->last[len]) {
            s32 k = code + h->first[len];
            d->bits <<= len;
            d->have -= len;
            return k >= 0 && k < 256 ? h->sym[k] : 0;
        }
    }
    d->bits <<= 16;                         /* damage */
    d->have -= 16;
    return 0;
}

static s32 number(struct pj_dec *d, u32 n)  /* n bits, 1..15, as JPEG signs them */
{
    s32 v;

    if (d->have < n)
        fill(d);
    v = (s32)(d->bits >> (32 - n));
    d->bits <<= n;
    d->have -= n;
    return v >> (n - 1) ? v : v - (s32)(1u << n) + 1;
}

/* Part c's next block into to, nx x ny pixels */
static void block_in(struct pj_dec *d, u32 c, u8 *to, u32 stride)
{
    s32 k[64], mid[64];
    const struct pj_huff *ac = &d->huff[2 + d->part[c].ac];
    const u16 *q = d->quant[d->part[c].q];
    u32 nx = d->part[c].nx, ny = d->part[c].ny, i, s, most = 0;
    const s16 *mx = idct(nx), *my = idct(ny);

    for (i = 0; i < 8 * ny; i++)
        k[i] = 0;
    s = symbol(d, &d->huff[d->part[c].dc]) & 15;
    if (s)
        d->part[c].pred += number(d, s);
    if (d->part[c].pred < -32768 || d->part[c].pred > 32767)
        d->part[c].pred = 0;
    k[0] = (d->part[c].pred > 2047 ? 2047 : d->part[c].pred < -2048 ? -2048 : d->part[c].pred) * q[0];
    for (i = 1; i < 64; i++) {
        u32 z;

        s = symbol(d, ac);
        if (!(s & 15)) {
            if (s != 0xf0)
                break;
            i += 15;
            continue;
        }
        i += s >> 4;
        if (i > 63)
            break;
        z = zigzag[i];
        if ((z >> 3) < ny && (z & 7) < nx) {
            s32 v = number(d, s & 15) * q[i];
            k[z] = v < -2048 ? -2048 : v > 2047 ? 2047 : v;
            most = most > (z >> 3) ? most : z >> 3;
        } else {
            u32 n = s & 15;
            if (d->have < n)
                fill(d);
            d->bits <<= n;
            d->have -= n;
        }
    }
    k[0] = k[0] < -2048 ? -2048 : k[0] > 2047 ? 2047 : k[0];
    for (u32 v = 0; v <= most; v++)         /* along the rows: Q12 to Q3 */
        for (u32 x = 0; x < nx; x++) {
            s32 a = 0;
            for (u32 u = 0; u < nx; u++)
                a += k[8 * v + u] * mx[nx * x + u];
            mid[8 * v + x] = (a + 256) >> 9;
        }
    for (u32 y = 0; y < ny; y++)
        for (u32 x = 0; x < nx; x++) {
            s32 a = 0;
            for (u32 v = 0; v <= most; v++)
                a += mid[8 * v + x] * my[ny * y + v];
            a = ((a + 16384) >> 15) + 128;
            to[stride * y + x] = (u8)(a < 0 ? 0 : a > 255 ? 255 : a);
        }
}

int pj_open(struct pj_dec *d, const struct pj_src *src, u32 start, u32 len, u32 boxw, u32 boxh, u32 w, u32 h)
{
    u32 at = start + 2, end = start + len, seen = 0, i;

    reader(d, src);
    if (len < 128 || len > src->size || start > src->size - len || !is_jpeg(d, start))
        return -1;
    d->parts = d->restart = 0;
    for (u32 k = 0; k < 64; k++) {
        u32 m = pj_be16(d, at), n = pj_be16(d, at + 2), p = at + 4, stop = at + 2 + n;

        if (m < 0xff01 || n < 2 || n > len || at > end - n)
            return -1;
        m &= 255;
        at = stop;
        if (m == 0xdb) {
            while (p < stop) {
                u32 t = pj_at(d, p++), wide = t >> 4;

                if ((t & 15) > 3 || wide > 1 || stop - p < 64u << wide)
                    return -1;
                for (i = 0; i < 64; i++, p += 1 + wide)
                    d->quant[t & 15][i] = (u16)(wide ? pj_be16(d, p) : pj_at(d, p));
                seen |= 1u << (t & 15);
            }
        } else if (m == 0xc4) {
            while (p < stop) {
                u32 t = pj_at(d, p++), all = 0;
                struct pj_huff *hf;
                u8 count[16];

                if ((t & 0xee) || stop - p < 16)
                    return -1;
                hf = &d->huff[(t >> 4) * 2 + (t & 1)];
                for (i = 0; i < 16; i++)
                    all += count[i] = (u8)pj_at(d, p++);
                if (all > 256 || stop - p < all)
                    return -1;
                for (i = 0; i < 256; i++)
                    hf->sym[i] = (u8)(i < all ? pj_at(d, p + i) : 0);
                p += all;
                if (huff_make(hf, count, all))
                    return -1;
                seen |= 16u << ((t >> 4) * 2 + (t & 1));
            }
        } else if (m == 0xdd) {
            d->restart = pj_be16(d, p);
        } else if (is_sof(m)) {
            if (m > 0xc1 || pj_at(d, p) != 8 || n < 11)
                return -1;                  /* progressive, 12 bits */
            d->h = pj_be16(d, p + 1);
            d->w = pj_be16(d, p + 3);
            d->parts = pj_at(d, p + 5);
            if (!d->w || !d->h || (d->parts != 1 && d->parts != 3) || n < 8 + 3 * d->parts)
                return -1;
            d->hmax = d->vmax = 1;
            for (i = 0; i < d->parts; i++) {
                u32 s = pj_at(d, p + 7 + 3 * i), a = s >> 4, b = s & 15;

                d->part[i].h = (u8)(d->parts == 1 ? 1 : a);
                d->part[i].v = (u8)(d->parts == 1 ? 1 : b);
                d->part[i].q = (u8)(pj_at(d, p + 8 + 3 * i) & 3);
                if (d->parts == 3 && (a < 1 || a > 2 || b < 1 || b > 2))
                    return -1;
                d->hmax = d->part[i].h > d->hmax ? d->part[i].h : d->hmax;
                d->vmax = d->part[i].v > d->vmax ? d->part[i].v : d->vmax;
            }
            seen |= 256;
        } else if (m == 0xda) {
            if (!(seen & 256) || pj_at(d, p) != d->parts)
                return -1;
            for (i = 0; i < d->parts; i++) {
                u32 t = pj_at(d, p + 2 + 2 * i);

                d->part[i].dc = (u8)(t >> 4 & 1);
                d->part[i].ac = (u8)(t & 1);
                d->part[i].pred = 0;
                if (!(seen >> d->part[i].q & 1) || !(seen >> (4 + d->part[i].dc) & 1) || !(seen >> (6 + d->part[i].ac) & 1))
                    return -1;
            }
            break;
        } else if (m == 0xd9) {
            return -1;
        }
        if (k == 63)
            return -1;
    }
    if (w && h) {                           /* within 2 % of the shape asked for */
        u32 a = d->w * h, b = w * d->h, diff = a > b ? a - b : b - a;
        if (diff > (b >> 5) - (b >> 7))
            return -2;
    }
    boxw = boxw > PJ_OUT ? PJ_OUT : boxw;
    if (d->w * boxh > d->h * boxw) {        /* the picture in the box, its shape kept */
        d->ow = boxw;
        d->oh = (d->h * boxw + d->w / 2) / d->w;
    } else {
        d->oh = boxh;
        d->ow = (d->w * boxh + d->h / 2) / d->h;
    }
    if (d->ow < 8 || d->oh < 8)
        return -1;
    for (d->n = 1; d->n < 8 && (d->w * d->n / 8 < d->ow || d->h * d->n / 8 < d->oh); d->n *= 2)
        ;
    d->lw = (d->w * d->n + 7) / 8;
    d->lh = (d->h * d->n + 7) / 8;
    d->mcux = (d->w + 8 * d->hmax - 1) / (8 * d->hmax);
    d->mcuy = (d->h + 8 * d->vmax - 1) / (8 * d->vmax);
    if (d->mcux * d->hmax * d->n * d->vmax * d->n > PJ_BAND || d->lw > 0xffff)
        return -1;
    for (i = 0; i < d->parts; i++) {        /* a chroma part of half the size: twice the points, where there are more */
        u32 nx = d->n * d->hmax / d->part[i].h, ny = d->n * d->vmax / d->part[i].v;
        d->part[i].nx = (u8)(nx > 8 ? 8 : nx);
        d->part[i].ny = (u8)(ny > 8 ? 8 : ny);
    }
    d->at = at;
    d->end = end;
    d->bits = d->have = 0;
    d->marker = 0;
    d->row = d->line = d->oy = 0;
    d->left = d->restart;
    for (i = 0; i < PJ_OUT; i++)
        d->sum[i][0] = d->sum[i][1] = d->sum[i][2] = 0;
    return 0;
}

static void restart_in(struct pj_dec *d)
{
    d->bits = d->have = 0;
    d->marker = 0;
    while (d->at < d->end && !(pj_at(d, d->at) == 0xff && (pj_at(d, d->at + 1) & 0xf8) == 0xd0)) {
        if (pj_at(d, d->at) == 0xff && pj_at(d, d->at + 1) == 0xd9) {
            d->marker = 1;
            return;
        }
        if (!d->buf_n) {
            d->marker = 1;
            return;
        }
        d->at++;
    }
    d->at += 2;
    for (u32 i = 0; i < d->parts; i++)
        d->part[i].pred = 0;
    d->left = d->restart;
}

static u8 clip8(s32 v)
{
    return (u8)(v < 0 ? 0 : v > 255 ? 255 : v);
}

/* A line of the decoded band into the picture asked for: each of its pixels to the output pixels it covers, by how much */
static void line_out(struct pj_dec *d, u32 y)
{
    u32 stride = d->mcux * d->hmax * d->n, lw = d->lw, ow = d->ow, x = 0, room = lw, a[3] = {0, 0, 0};
    u32 top, w0, w1;
    static u16 row[PJ_OUT][3];              /* static: the core task's stack */
    const u8 *py = d->band[0] + stride * y;
    for (u32 i = 0; i < lw; i++) {
        s32 l = py[i], cb = d->parts == 3 ? d->band[1][stride * y + i] - 128 : 0,
            cr = d->parts == 3 ? d->band[2][stride * y + i] - 128 : 0;
        u32 rgb[3], left = ow;

        rgb[0] = clip8(l + ((91881 * cr + 32768) >> 16));
        rgb[1] = clip8(l - ((22554 * cb + 46802 * cr + 32768) >> 16));
        rgb[2] = clip8(l + ((116130 * cb + 32768) >> 16));
        while (left) {
            u32 take = left < room ? left : room;

            for (u32 c = 0; c < 3; c++)
                a[c] += rgb[c] * take;
            left -= take;
            room -= take;
            if (!room) {
                if (x < ow) {
                    for (u32 c = 0; c < 3; c++)
                        row[x][c] = (u16)((a[c] * 16 + lw / 2) / lw);
                    x++;
                }
                a[0] = a[1] = a[2] = 0;
                room = lw;
            }
        }
    }
    top = d->line * d->oh;                  /* the line is top..top + oh in 1 / lh of an output line */
    w1 = d->oh;
    while (w1 && d->oy < d->oh) {
        u32 edge = (d->oy + 1) * d->lh;

        w0 = edge - top < w1 ? edge - top : w1;
        for (u32 i = 0; i < ow; i++)
            for (u32 c = 0; c < 3; c++)
                d->sum[i][c] += row[i][c] * w0;
        top += w0;
        w1 -= w0;
        if (top == edge) {
            for (u32 i = 0; i < ow; i++)
                for (u32 c = 0; c < 3; c++) {
                    u32 v = (d->sum[i][c] / d->lh + 8) >> 4;
                    d->done[3 * i + c] = (u8)(v > 255 ? 255 : v);
                    d->sum[i][c] = 0;
                }
            d->out(d->out_ctx, d->oy++, d->done, ow);
        }
    }
    d->line++;
}

int pj_step(struct pj_dec *d)
{
    u32 stride = d->mcux * d->hmax * d->n, lines = d->vmax * d->n, c, bx, by;

    if (d->row >= d->mcuy || d->line >= d->lh)
        return 1;
    for (u32 m = 0; m < d->mcux; m++) {
        if (d->restart && !d->left)
            restart_in(d);
        d->left--;
        for (c = 0; c < d->parts; c++)
            for (by = 0; by < d->part[c].v; by++)
                for (bx = 0; bx < d->part[c].h; bx++)
                    block_in(d, c, d->band[c] + stride * by * d->part[c].ny + m * d->hmax * d->n + bx * d->part[c].nx, stride);
    }
    for (c = 1; c < d->parts; c++) {        /* a half size part at whole size: its points doubled */
        u32 fx = d->hmax * d->n / (d->part[c].h * d->part[c].nx), fy = lines / (d->part[c].v * d->part[c].ny);
        u32 step = d->hmax * d->n;

        if (fx > 1)
            for (u32 y = 0; y < lines / fy; y++)
                for (u32 m = 0; m < d->mcux; m++) {
                    u8 *p = d->band[c] + stride * y + m * step;
                    for (u32 i = step; i-- > 0;)
                        p[i] = p[i / fx];
                }
        if (fy > 1)
            for (u32 y = lines; y-- > 0;)
                for (u32 i = 0; i < stride; i++)
                    d->band[c][stride * y + i] = d->band[c][stride * (y / fy) + i];
    }
    for (u32 y = 0; y < lines && d->line < d->lh; y++)
        line_out(d, y);
    d->row++;
    return d->row >= d->mcuy || d->line >= d->lh;
}
