/* The camera's colour stage as arithmetic: photocol.h */
#include "photocol.h"

static s32 ps16(const u8 *b, u32 at)
{
    return (s16)omk_ispb_u16(b, at);
}

void pc_load(struct pc_look *l, const u8 *b)
{
    u32 i, k, n;

    for (i = 0; i < 9; i++)
        l->m[i] = ps16(b, OMK_ISPB_MATRIX + 2 * i);
    for (i = 0; i < 3; i++)
        for (k = 0; k < 256; k++)
            l->gamma[i][k] = (u16)omk_ispb_u16(b, OMK_ISPB_GAMMA + 512 * i + 2 * k);
    for (k = 0; k < 256; k++)
        l->tone[k] = (u16)omk_ispb_u16(b, OMK_ISPB_TONE + 2 * k);
    l->cb = (s32)omk_ispb_u16(b, OMK_ISPB_CB);
    l->cr = (s32)omk_ispb_u16(b, OMK_ISPB_CR);
    l->mask = omk_ispb_u16(b, OMK_ISPB_SECTOR_MASK);
    for (i = 0; i < 12; i++) {
        u32 r = OMK_ISPB_SECTORS + OMK_ISPB_REC_SIZE * i;

        l->sec[i].hs = (u16)omk_ispb_u16(b, r);
        l->sec[i].hw = (u16)omk_ispb_u16(b, r + 2);
        l->sec[i].cs = (u16)omk_ispb_u16(b, r + 4);
        l->sec[i].cw = (u16)omk_ispb_u16(b, r + 6);
        l->sec[i].ls = (u16)omk_ispb_u16(b, r + 8);
        l->sec[i].lw = (u16)omk_ispb_u16(b, r + 10);
        l->sec[i].hue = (s16)ps16(b, r + OMK_ISPB_REC_HUE);
        l->sec[i].chroma = (s16)ps16(b, r + OMK_ISPB_REC_CHROMA);
        l->sec[i].luma = (s16)ps16(b, r + OMK_ISPB_REC_LUMA);
        l->sec[i].any = l->sec[i].hue || l->sec[i].chroma || l->sec[i].luma;
        for (k = 0; k < 7; k++)
            for (n = 0; n < 16; n++)
                l->sec[i].prof[k][n] = (s16)ps16(b, OMK_ISPB_PROFILES + 224 * i + 32 * k + 2 * n);
    }
}

/* atan(2^-i) in 1/16 of the camera's angle unit (32768 a turn) */
#define TURN 524288
static const s32 angles[15] = {65536, 38688, 20442, 10377, 5208, 2607, 1304, 652, 326, 163, 81, 41, 20, 10, 5};

/* Length and angle of (x, y), and back: CORDIC. |x|, |y| to 2^14 */
static u32 polar(s32 x, s32 y, s32 *angle)
{
    s32 a = 0, t;

    x *= 16;
    y *= 16;
    if (x < 0) {
        x = -x;
        y = -y;
        a = TURN / 2;
    }
    for (int i = 0; i < 15; i++) {
        t = x;
        if (y > 0) {
            x += y >> i;
            y -= t >> i;
            a += angles[i];
        } else {
            x -= y >> i;
            y += t >> i;
            a -= angles[i];
        }
    }
    *angle = a & (TURN - 1);
    return (u32)(((x >> 4) * 4974 + 4096) >> 13);   /* the gain, 1.6468, out again */
}

static void from_polar(s32 c, s32 a, s32 *cb, s32 *cr)
{
    s32 x = (c * 4974) >> 9, y = 0, t;      /* Q4 more */

    a &= TURN - 1;
    if (a > TURN / 4 && a <= 3 * TURN / 4) {
        a -= TURN / 2;
        x = -x;
    } else if (a > 3 * TURN / 4) {
        a -= TURN;
    }
    for (int i = 0; i < 15; i++) {
        t = x;
        if (a > 0) {
            x -= y >> i;
            y += t >> i;
            a -= angles[i];
        } else {
            x += y >> i;
            y -= t >> i;
            a += angles[i];
        }
    }
    *cb = (x + 8) >> 4;
    *cr = (y + 8) >> 4;
}

/* A profile's weight (Q14) at place p (Q8, 16 parts of the window) */
static s32 weight(const s16 v[16], u32 p, int round)
{
    u32 i = p >> 8;
    s32 a, b;

    if (i > 15)
        i = 15;
    a = v[i];
    b = i < 15 ? v[i + 1] : round ? v[0] : 0;
    return a + (((b - a) * (s32)(p & 255)) >> 8);
}

/* The sectors on Y, Cb, Cr (Q4) */
static void sectors(const struct pc_look *l, s32 v[3])
{
    s32 ang, dc = 0, dh = 0, dy = 0, y10 = v[0] >> 4;
    u32 c = polar(v[1], v[2], &ang), h = (u32)ang >> 4;

    for (u32 bank = 0; bank < 12; bank += 6)
        for (u32 i = bank; i < bank + 6; i++) {
            u32 at, ph, pc;
            s32 wl = 16384;

            if (!(l->mask >> i & 1) || !l->sec[i].hw || !l->sec[i].cw)
                continue;
            at = (h - l->sec[i].hs) & 32767;
            if (at >= l->sec[i].hw && l->sec[i].hw != 32767)
                continue;
            if (c < (u32)l->sec[i].cs * 16 || c >= ((u32)l->sec[i].cs + l->sec[i].cw) * 16)
                continue;
            if (!l->sec[i].any)
                break;                      /* the bank's sector, and nothing to do */
            ph = at * 4096 / l->sec[i].hw;
            pc = (c - (u32)l->sec[i].cs * 16) * 256 / l->sec[i].cw;
            if (l->sec[i].lw) {
                if (y10 < l->sec[i].ls || y10 >= l->sec[i].ls + l->sec[i].lw)
                    break;
                wl = weight(l->sec[i].prof[6], ((u32)v[0] - (u32)l->sec[i].ls * 16) * 256 / l->sec[i].lw, 0);
            }
            for (u32 op = 0; op < 3; op++) {
                s32 add = op == 0 ? l->sec[i].chroma : op == 1 ? l->sec[i].hue : l->sec[i].luma, w;

                if (!add)
                    continue;
                w = (weight(l->sec[i].prof[2 * op], ph, l->sec[i].hw == 32767) * weight(l->sec[i].prof[2 * op + 1], pc, 0)) >> 14;
                w = (w * wl) >> 14;
                if (op == 0)
                    dc += (add * w) >> 10;
                else if (op == 1)
                    dh += (add * w) >> 10;
                else
                    dy += (add * w) >> 10;
            }
            break;
        }
    if (dc || dh) {
        s32 to = (s32)c + dc;
        from_polar(to < 0 ? 0 : to > 16383 ? 16383 : to, ang + dh, &v[1], &v[2]);
    }
    v[0] += dy;
    v[0] = v[0] < 0 ? 0 : v[0] > 16368 ? 16368 : v[0];
    v[1] = v[1] < -8192 ? -8192 : v[1] > 8191 ? 8191 : v[1];
    v[2] = v[2] < -8192 ? -8192 : v[2] > 8191 ? 8191 : v[2];
}

/* The gamma (light 0..65535 to 0..16380) and the tone (0..16383 to 0..16368), linear between their nodes */
static s32 gamma_at(const u16 g[256], u32 x)
{
    u32 p = x * 255, i = p >> 16, f = p & 65535;
    s32 a = g[i] * 4, b = g[i < 255 ? i + 1 : 255] * 4;

    return a + (((b - a) * (s32)(f >> 2)) >> 14);
}

static s32 tone_at(const u16 t[256], s32 y)
{
    s32 i = y >> 6, a, b, v;

    a = t[i] * 16;
    b = i < 255 ? t[i + 1] * 16 : 2 * a - t[254] * 16;
    v = a + (((b - a) * (y & 63)) >> 6);
    return v > 16368 ? 16368 : v < 0 ? 0 : v;
}

static s32 luma_of(s32 r, s32 g, s32 b)
{
    return (19595 * r + 38470 * g + 7471 * b + 32768) >> 16;
}

void pc_forward(const struct pc_look *l, const u16 scene[3], s32 v[3])
{
    s32 c[3], y;

    for (u32 i = 0; i < 3; i++) {
        s32 a = l->m[3 * i] * (s32)(scene[0] >> 2) + l->m[3 * i + 1] * (s32)(scene[1] >> 2) + l->m[3 * i + 2] * (s32)(scene[2] >> 2);

        a = a == 128 * (s32)(scene[i] >> 2) ? (s32)scene[i] : a >> 5;       /* a matrix of 1: every bit kept */
        c[i] = gamma_at(l->gamma[i], (u32)(a < 0 ? 0 : a > 65535 ? 65535 : a));
    }
    y = luma_of(c[0], c[1], c[2]);
    v[0] = tone_at(l->tone, y > 16383 ? 16383 : y);
    v[1] = ((c[2] - y) * l->cb + 128) >> 8;
    v[2] = ((c[0] - y) * l->cr + 128) >> 8;
    v[1] = v[1] < -8192 ? -8192 : v[1] > 8191 ? 8191 : v[1];
    v[2] = v[2] < -8192 ? -8192 : v[2] > 8191 ? 8191 : v[2];
    sectors(l, v);
}

void pc_back(const struct pc_look *l, const s32 want[3], u16 scene[3])
{
    s32 x[3] = {want[0], want[1], want[2]}, best[3] = {want[0], want[1], want[2]}, least = 0x7fffffff, c[3], lo, hi, y;

    for (int k = 0; k < 24; k++) {          /* what the sectors were given: x + (want - sectors(x)), the best kept */
        s32 v[3] = {x[0], x[1], x[2]}, off = 0;

        sectors(l, v);
        for (int i = 0; i < 3; i++) {
            v[i] = want[i] - v[i];
            off += v[i] < 0 ? -v[i] : v[i];
        }
        if (off < least) {
            least = off;
            for (int i = 0; i < 3; i++)
                best[i] = x[i];
        }
        if (off < 6)
            break;
        for (int i = 0; i < 3; i++) {
            x[i] += k < 8 ? v[i] : v[i] / 2;
            hi = i ? 8191 : 16368;
            lo = i ? -8192 : 0;
            x[i] = x[i] < lo ? lo : x[i] > hi ? hi : x[i];
        }
    }
    lo = 0;
    hi = 16383;                             /* the least place the tone gives as much */
    while (lo < hi) {
        s32 mid = (lo + hi) >> 1;
        if (tone_at(l->tone, mid) < best[0])
            lo = mid + 1;
        else
            hi = mid;
    }
    y = lo;
    c[2] = l->cb ? y + best[1] * 256 / l->cb : y;
    c[0] = l->cr ? y + best[2] * 256 / l->cr : y;
    c[0] = c[0] < 0 ? 0 : c[0] > 16380 ? 16380 : c[0];
    c[2] = c[2] < 0 ? 0 : c[2] > 16380 ? 16380 : c[2];
    c[1] = (y * 1024 - 306 * c[0] - 117 * c[2]) / 601;
    for (int i = 0; i < 3; i++) {
        const u16 *g = l->gamma[i];
        s32 a, b, want4 = c[i] < 0 ? 0 : c[i] > 16380 ? 16380 : c[i];

        lo = 0;
        hi = 255;
        while (lo < hi) {
            s32 mid = (lo + hi) >> 1;
            if (g[mid] * 4 < want4)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (!lo || g[lo] * 4 < want4) {
            scene[i] = (u16)(lo ? 65535 : 0);
            continue;
        }
        a = g[lo - 1] * 4;
        b = g[lo] * 4;
        scene[i] = (u16)((lo - 1) * 257 + (257 * (want4 - a) + (b - a) / 2) / (b - a));
    }
}

void pc_to_ycc(const u32 rgb[3], s32 v[3])
{
    s32 y = luma_of((s32)rgb[0], (s32)rgb[1], (s32)rgb[2]);         /* 0..4080 */

    v[0] = (y * 1023 + 127) / 255;
    v[1] = ((((s32)rgb[2] - y) * 36984 + 8192) >> 14);              /* / 1.772 x 4 */
    v[2] = ((((s32)rgb[0] - y) * 46745 + 8192) >> 14);
}

void pc_to_rgb(const s32 v[3], s32 rgb[3])
{
    s32 y = (v[0] * 255 + 511) / 1023;

    rgb[0] = y + ((v[2] * 5743 + 8192) >> 14);
    rgb[1] = y - ((v[1] * 1410 + v[2] * 2925 + 8192) >> 14);
    rgb[2] = y + ((v[1] * 7258 + 8192) >> 14);
}

static u32 root(u32 v)
{
    u32 r = 0, b = 1u << 30;

    while (b > v)
        b >>= 2;
    for (; b; b >>= 2)
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
    return r;
}

static u32 chroma_of(const s32 v[3])
{
    return root((u32)(v[1] * v[1]) + (u32)(v[2] * v[2]));
}

/* Is place i of that part? */
static int part_has(u32 i, int part)
{
    u32 odd = (i / (PC_SIDE * PC_SIDE) | i / PC_SIDE % PC_SIDE | i % PC_SIDE) & 1;

    return part == PC_ALL || (part == PC_COARSE) == !odd;
}

void pc_photo(struct pc_node *n, const struct pc_look *l, u32 from, u32 to, int part)
{
    for (u32 i = from; i < to && i < PC_NODES; i++) {
        if (!part_has(i, part))
            continue;
        u32 rgb[3] = {255 * (i / (PC_SIDE * PC_SIDE)), 255 * (i / PC_SIDE % PC_SIDE), 255 * (i % PC_SIDE)};
        s32 want[3], got[3];
        u16 scene[3];

        pc_to_ycc(rgb, want);
        pc_back(l, want, scene);
        pc_forward(l, scene, got);
        for (u32 c = 0; c < 3; c++) {
            n[i].scene[c] = scene[c];
            n[i].rest[c] = (s16)(want[c] - got[c]);
        }
        n[i].chroma = (u16)chroma_of(got);
    }
}

void pc_table(struct pc_lut *t, const struct pc_node *n, const struct pc_look *l, u32 from, u32 to, int part)
{
    for (u32 i = from; i < to && i < PC_NODES; i++) {
        if (!part_has(i, part))
            continue;
        u16 scene[3] = {n[i].scene[0], n[i].scene[1], n[i].scene[2]};
        s32 v[3], rgb[3], share = 256;      /* what the model misses of the colour fades with the colour itself */
        u32 was = n[i].chroma, now;

        pc_forward(l, scene, v);
        now = chroma_of(v);
        if (now < was)
            share = (s32)(now * 256 / was);
        v[0] += n[i].rest[0];
        v[1] += (n[i].rest[1] * share) >> 8;
        v[2] += (n[i].rest[2] * share) >> 8;
        pc_to_rgb(v, rgb);
        for (u32 c = 0; c < 3; c++)
            rgb[c] = rgb[c] < 0 ? 0 : rgb[c] > 4080 ? 4080 : rgb[c];
        t[i].rb = (u32)rgb[0] << 16 | (u32)rgb[2];
        t[i].g = (u32)rgb[1];
    }
}

void pc_fill(struct pc_lut *t)
{
    for (u32 i = 0; i < PC_NODES; i++) {    /* between two coarse places, along the greys' way where more than one is odd */
        u32 off = (i / (PC_SIDE * PC_SIDE) & 1) * PC_SIDE * PC_SIDE + (i / PC_SIDE % PC_SIDE & 1) * PC_SIDE + (i % PC_SIDE & 1);

        if (!off)
            continue;
        t[i].rb = (t[i - off].rb + t[i + off].rb) >> 1 & 0x0fff0fffu;
        t[i].g = (t[i - off].g + t[i + off].g) >> 1;
    }
}

void pc_same(struct pc_lut *t)
{
    for (u32 i = 0; i < PC_NODES; i++) {
        t[i].rb = (255 * (i / (PC_SIDE * PC_SIDE))) << 16 | (255 * (i % PC_SIDE));
        t[i].g = 255 * (i / PC_SIDE % PC_SIDE);
    }
}

void pc_paint(u32 *to, const u32 *from, u32 n, const struct pc_lut *t)
{
    u32 last = 1, out = 255;                /* no pixel is 1: its A is 255 */

    while (n--) {
        u32 p = *from++, r, g, b, fr, fg, fb, rb, gg;
        const struct pc_lut *a, *z;
        u32 i1, i2, w1, w2, w3;

        if (!p) {                           /* no photo there: black whatever the tables */
            *to++ = 255;
            continue;
        }
        if (p == last) {
            *to++ = out;
            continue;
        }
        last = p;
        r = p >> 24;
        g = p >> 16 & 255;
        b = p >> 8 & 255;
        r += r >> 7;                        /* 0..256: 16 parts of 16 */
        g += g >> 7;
        b += b >> 7;
        fr = r & 15;
        fg = g & 15;
        fb = b & 15;
        a = t + (r >> 4) * (PC_SIDE * PC_SIDE) + (g >> 4) * PC_SIDE + (b >> 4);
        /* one of the six four-cornered parts of the cell; along the greys all six have one edge */
        if (fr >= fg) {
            if (fg >= fb) { i1 = PC_SIDE * PC_SIDE; i2 = i1 + PC_SIDE; w1 = fr; w2 = fg; w3 = fb; }
            else if (fr >= fb) { i1 = PC_SIDE * PC_SIDE; i2 = i1 + 1; w1 = fr; w2 = fb; w3 = fg; }
            else { i1 = 1; i2 = PC_SIDE * PC_SIDE + 1; w1 = fb; w2 = fr; w3 = fg; }
        } else {
            if (fr >= fb) { i1 = PC_SIDE; i2 = i1 + PC_SIDE * PC_SIDE; w1 = fg; w2 = fr; w3 = fb; }
            else if (fg >= fb) { i1 = PC_SIDE; i2 = i1 + 1; w1 = fg; w2 = fb; w3 = fr; }
            else { i1 = 1; i2 = PC_SIDE + 1; w1 = fb; w2 = fg; w3 = fr; }
        }
        rb = a->rb * (16 - w1);
        gg = a->g * (16 - w1);
        if (w1) {                           /* no reads past the last node */
            rb += a[i1].rb * (w1 - w2);
            gg += a[i1].g * (w1 - w2);
            if (w2) {
                rb += a[i2].rb * (w2 - w3);
                gg += a[i2].g * (w2 - w3);
                if (w3) {
                    z = a + PC_SIDE * PC_SIDE + PC_SIDE + 1;
                    rb += z->rb * w3;
                    gg += z->g * w3;
                }
            }
        }
        rb += 0x00800080u;
        out = (rb & 0xff000000u) | ((gg + 128) & 0xff00u) << 8 | (rb & 0xff00u) | 255u;
        *to++ = out;
    }
}

void pc_put(u32 *packed, u32 i, u32 r, u32 g, u32 b)
{
    u8 *p = (u8 *)packed + 3 * i;

    p[0] = (u8)(r | g | b ? b : 1);         /* black is next to black: 0 is no photo */
    p[1] = (u8)g;
    p[2] = (u8)r;
}

/* Little endian: four pixels of three words */
static void four(const u32 *from, u32 v[4])
{
    u32 a = from[0], b = from[1], c = from[2];

    v[0] = a << 8;
    v[1] = b << 16 | (a >> 24) << 8;
    v[2] = c << 24 | (b >> 16) << 8;
    v[3] = c & 0xffffff00u;
}

void pc_unpack(u32 *to, const u32 *packed, u32 from, u32 n)
{
    for (packed += PC_PACKED(from); n >= 4; n -= 4, packed += 3, to += 4) {
        four(packed, to);
        for (u32 k = 0; k < 4; k++)
            if (to[k])
                to[k] |= 255;
    }
}

void pc_half(u32 *to, const u32 *packed, u32 w, u32 from, u32 to_tile)
{
    u32 tw = w / 16, v[4];

    for (u32 t = from; t < to_tile; t++)
        for (u32 q = 0; q < 4; q++) {       /* a quarter of a tile is a whole one of the large texture; 4 pixels there a square */
            const u32 *p = packed + PC_PACKED((((t / tw) * 2 + (q >> 1)) * (2 * tw) + (t % tw) * 2 + (q & 1)) * 64);

            for (u32 k = 0; k < 16; k++, p += 3) {
                u32 rb = 0, g = 0, n = 0;

                four(p, v);
                for (u32 j = 0; j < 4; j++)
                    if (v[j]) {
                        rb += (v[j] >> 24) << 16 | (v[j] >> 8 & 255);
                        g += v[j] >> 16 & 255;
                        n++;
                    }
                to[t * 64 + q * 16 + k] = !n ? 0 : n == 4 ? PC_PIXEL((rb + 0x20000) >> 18, (g + 2) >> 2, ((rb & 0xffff) + 2) >> 2) :
                                                            PC_PIXEL((rb >> 16) / n, g / n, (rb & 0xffff) / n);
            }
        }
}
