/* The other cameras' look files: see lookbank.h. The layouts are those of caduceus-om3's docs/FORMATS.md and of
 * caduceus-ep7's tools/ep7_looks_bin.py and docs/LOOK_FORMAT_V4.md */
#include "lookbank.h"
#include "photonote.h"

#define OM3_LEN 1632
#define OM3_LOOKS 20
#define OM3_NAMES 1312

static u32 lb16(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8; }
static u32 lb32(const u8 *p) { return lb16(p) | lb16(p + 2) << 16; }
static int lb_s8(u8 b) { return b > 127 ? (int)b - 256 : b; }
static int lb_nib(u32 n) { return n > 7 ? (int)n - 16 : (int)n; }
static int lb_in(int v, int lim) { return v >= -lim && v <= lim; }
static int lb_hold(int v, int lim) { return v < -lim ? -lim : v > lim ? lim : v; }
static int lb_magic(const u8 *b, const char *m) { return b[0] == m[0] && b[1] == m[1] && b[2] == m[2] && b[3] == m[3]; }

/* The CRC-32 of a then b, as one run of bytes */
static u32 lb_crc2(const u8 *a, u32 na, const u8 *b, u32 nb)
{
    u32 c = 0xffffffffu, k;

    for (u32 i = 0; i < na + nb; i++) {
        c ^= i < na ? a[i] : b[i - na];
        for (k = 0; k < 8; k++)
            c = c & 1 ? (c >> 1) ^ 0xedb88320u : c >> 1;
    }
    return ~c;
}

/* RECIPES.TXT: a first line that is a remark or one of ours (after a text editor's byte order mark) */
static int lb_text(const u8 *b, u32 len)
{
    u32 at = b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf ? 3 : 0;

    return len >= at + sizeof(PN_TAG) && (b[at] == '#' || pn_ours(b + at));
}

int bank_kind(const u8 *b, u32 len)
{
    if (!b || len < 4)
        return BANK_UNKNOWN;
    return lb_magic(b, "OM5F") ? BANK_OM5 : lb_magic(b, "OM3P") ? BANK_OM3 : lb_magic(b, "EP7B") ? BANK_EP7 :
           lb_text(b, len) ? BANK_NOTES : BANK_UNKNOWN;
}

/* n bytes read and dropped (the API has no seek). 1 - all there */
static int lb_skip(const omk_api *api, omk_file *f, u32 n)
{
    u8 drop[256];

    while (n) {
        u32 want = n < sizeof(drop) ? n : (u32)sizeof(drop);
        if (api->file_read(f, drop, want) != want)
            return 0;
        n -= want;
    }
    return 1;
}

static const omk_cardread *cards;

void bank_cards_use(const omk_cardread *svc)
{
    cards = svc;
}

omk_file *bank_open(const omk_api *api, omk_mod *m, const char *path)
{
    char dir[9];
    u32 n = 0, i;

    while (path[n] && path[n] != '\\')
        n++;
    if (!path[n])
        return api->file_open(m, path, "r");
    if (!cards || n >= sizeof(dir))
        return 0;
    for (i = 0; i < n; i++)
        dir[i] = path[i];
    dir[n] = 0;
    return cards->open(m, dir, path + n + 1);
}

u32 bank_file(const omk_api *api, omk_mod *m, const char *path, const char *part, u8 *buf, u32 cap)
{
    omk_file *f = bank_open(api, m, path);
    u8 head[8], entry[20], extra;
    u32 got, n, size = 0, off = 0, at;

    if (!f)
        return 0;
    got = api->file_read(f, head, sizeof(head));
    if (got == sizeof(head) && lb_magic(head, "OMFS")) {
        n = lb16(head + 4) == 1 ? lb16(head + 6) : 0;
        if (n > 16)
            n = 0;
        at = 8 + 20 * n;
        for (u32 i = 0; i < n; i++) {
            u32 k = 0;
            if (api->file_read(f, entry, sizeof(entry)) != sizeof(entry)) {
                size = 0;
                break;
            }
            while (k < 11 && part[k] && entry[k] == (u8)part[k])
                k++;
            if (!size && !part[k] && !entry[k] && lb32(entry + 12) >= at) {
                off = lb32(entry + 12);
                size = lb32(entry + 16);
            }
        }
        if (!size || size > cap || off > 0x100000 || !lb_skip(api, f, off - at) || api->file_read(f, buf, size) != size)
            size = 0;
    } else if (got <= cap) {
        for (u32 i = 0; i < got; i++)
            buf[i] = head[i];
        size = got + (got == sizeof(head) ? api->file_read(f, buf + got, cap - got) : 0);
        if (size == cap && api->file_read(f, &extra, 1))
            size = 0;
    }
    api->file_close(f);
    return size;
}

/* A name of up to 15 characters as one of LOOK_NAME: "Kodachrome 64" Kodachrome64, "Ektachrome E100" Ektachr E100.
 * LookLab shortens the same way (looklab/bank.js shortName) */
static int lb_name(char out[LOOK_NAME + 1], const u8 *in, u32 room)
{
    char s[16];
    int n = 0, sp = -1, i;

    while (n < 15 && (u32)n < room && in[n]) {
        if (in[n] < 32 || in[n] > 126)
            return -1;
        s[n] = in[n] == '@' ? '?' : (char)in[n];   /* @ is a display command on the camera */
        n++;
    }
    while (n && s[n - 1] == ' ')
        n--;
    for (i = 0; i < n; i++)
        if (s[i] == ' ')
            sp = i;
    if (n > LOOK_NAME && sp > 0) {
        int tail = n - sp - 1, head = LOOK_NAME - 1 - tail;
        if (n - 1 <= LOOK_NAME) {                   /* the last space gives enough */
            for (i = sp; i + 1 < n; i++)
                s[i] = s[i + 1];
            n--;
        } else if (head > 0) {                      /* the last word stays whole */
            while (head > 1 && s[head - 1] == ' ')
                head--;
            for (i = 0; i <= tail; i++)
                s[head + i] = s[sp + i];
            n = head + 1 + tail;
        }
    }
    if (n > LOOK_NAME)
        n = LOOK_NAME;
    for (i = 0; i <= LOOK_NAME; i++)
        out[i] = i < n ? s[i] : 0;
    return n;
}

static void lb_clear(struct recipe *r)
{
    for (u32 i = 0; i < sizeof(*r); i++)
        ((u8 *)r)[i] = 0;
}

/* The settings that are both the look's and CADCOLOR's own */
static void lb_close(struct recipe *r)
{
    for (int i = 0; i < 12; i++) {
        r->v[EV_HUE + i] = r->look.hue[i];
        r->v[EV_LIGHT + i] = r->look.light[i];
    }
    r->look.sharpness = (signed char)(r->v[EV_SHARP] < -2 ? -2 : r->v[EV_SHARP]);
}

/* A tint: strength s in half steps 0..10; below 0 the opposite colour's */
static void lb_tint(struct recipe *r, int zone, int colour, int s)
{
    if (s < 0) {
        s = -s;
        colour = (colour + 6) % 12;
    }
    r->v[EV_TINTS + 2 * zone] = (signed char)(s ? colour : 0);
    r->v[EV_TINTS + 2 * zone + 1] = (signed char)s;
}

/* The OM-3's 13 WB modes in its order (0 Auto); those Studio has no name for by OM's stated temperature. 0 done */
static int lb_wb(struct recipe *r, int mode, int kelvin)
{
    static const signed char wb[13] = {RXW_AUTO, RXW_DAYLIGHT, RXW_SHADE, RXW_CLOUDY, RXW_KELVIN, RXW_KELVIN, RXW_AUTO,
                                       RXW_KELVIN, RXW_AUTO, RXW_AUTO, RXW_AUTO, RXW_AUTO, RXW_KELVIN};

    if (mode < 0 || mode > 12 || (mode == 12 && (kelvin < 2000 || kelvin > 14000)))
        return -1;
    r->x[RX_WB] = wb[mode];
    if (wb[mode] == RXW_KELVIN)
        r->x[RX_KELVIN] = (signed char)rx_kelvin_step(mode == 4 ? 3000 : mode == 5 ? 4000 : mode == 7 ? 5500 : kelvin);
    return 0;
}

static int om3_look(const u8 *b, struct recipe *r)
{
    int i, s = lb_s8(b[52]), sh = lb_s8(b[54]), hl = lb_s8(b[56]), fx = lb_s8(b[47]);

    for (i = 0; i < 12; i++) {
        r->look.hue[i] = (signed char)lb_s8(b[i]);
        r->look.light[i] = (signed char)lb_s8(b[12 + i]);
        r->look.sat[i] = (signed char)lb_s8(b[24 + i]);
        if (!lb_in(r->look.hue[i], 7) || !lb_in(r->look.light[i], 7) || !lb_in(r->look.sat[i], 5))
            return -1;
    }
    if (b[36] > 1 || !lb_in(lb_s8(b[37]), 7) || !lb_in(lb_s8(b[38]), 7) || !lb_in(lb_s8(b[39]), 7) ||
        !lb_in(lb_s8(b[40]), 7) || !lb_in(lb_s8(b[41]), 2) || !lb_in(lb_s8(b[42]), 2) || !lb_in(lb_s8(b[43]), 5) ||
        !lb_in(lb_s8(b[44]), 7) || !lb_in(lb_s8(b[45]), 7) || !lb_in(lb_s8(b[46]), 7) || !lb_in(fx, 5) || b[51] > 3 ||
        s < -5 || s > 2 || b[53] > 11 || !lb_in(sh, 5) || b[55] > 11 || !lb_in(hl, 5) || !lb_in(lb_s8(b[57]), 5) ||
        !lb_in(lb_s8(b[58]), 5))
        return -1;
    r->look.wb_on = (signed char)b[36];
    r->look.wb_ab = (signed char)lb_s8(b[37]);
    r->look.wb_gm = (signed char)lb_s8(b[38]);
    r->v[EV_BLACKS] = (signed char)lb_s8(b[39]);
    r->v[EV_WHITES] = (signed char)lb_s8(b[40]);
    r->look.contrast = (signed char)lb_s8(b[41]);
    r->v[EV_SHARP] = (signed char)(s ? s : lb_s8(b[42]));       /* Sharp from v0.22, before it the stock one */
    r->look.shading = r->x[RX_SHADING] = (signed char)lb_s8(b[43]);
    r->look.shadows = (signed char)lb_s8(b[44]);
    r->look.midtones = (signed char)lb_s8(b[45]);
    r->look.highlights = (signed char)lb_s8(b[46]);
    r->x[RX_GLOW] = (signed char)(fx < 0 ? -fx : 0);
    r->x[RX_CLARITY] = (signed char)(fx > 0 ? fx : 0);
    r->x[RX_GRAIN] = (signed char)b[51];
    lb_tint(r, 0, b[53], sh < 0 ? -2 * sh - 1 : 2 * sh);        /* v0.28's code for 0..10 */
    lb_tint(r, 2, b[55], hl < 0 ? -2 * hl - 1 : 2 * hl);
    r->x[RX_HALATION] = (signed char)(lb_s8(b[57]) > 0 ? lb_s8(b[57]) : 0);
    r->v[EV_BALANCE] = (signed char)lb_s8(b[58]);
    return lb_wb(r, lb_s8(b[61]) + 11 * lb_s8(b[62]), 2000 + 100 * (lb_s8(b[59]) + 11 * lb_s8(b[60]) + 60));
}

/* CURVES.BIN's checks, as the OM-3's */
static int om3_curves_ok(const u8 *b, u32 len)
{
    if (!b || len != BANK_CURVES || !lb_magic(b, "OM3K") || (lb16(b + 4) != 1 && lb16(b + 4) != 2) ||
        lb16(b + 6) != BANK_CURVES || lb16(b + 12) != OM3_LOOKS || lb32(b + 8) != looks_crc32(b + 12, BANK_CURVES - 12))
        return 0;
    for (u32 j = 0; j < OM3_LOOKS; j++) {
        const u8 *e = b + 32 + 20 * j;
        for (u32 i = 0; i < 16; i++)
            if (((e[4 + i / 2] >> (i & 1 ? 4 : 0)) & 15) == 8)
                return 0;
        for (u32 i = 0; i < 6; i++)
            if (!lb_in(lb_s8(e[12 + i]), 7))
                return 0;
        /* +18 grain, size and radius: bit 7 set when any is. +19 Color Channels: a swap 1..5; black and white 6..14 with
         * its filter's level in bits 4 and 5 (v0.42) */
        if (e[11] >> 4 || (lb16(b + 4) == 1 && (e[18] || e[19])) ||
            (e[18] && (!(e[18] & 0x80) || (e[18] & 7) > 5 || (e[18] & 0x18) == 0x18)) ||
            (e[19] > 5 && (e[19] >= 0x40 || (e[19] & 15) < 6 || (e[19] & 15) == 15)))
            return 0;
    }
    return 1;
}

/* Look j's entry onto it, while it was made for this record. 1 - the look has a Channel Swap or is black and white (Color Channels) */
static int om3_curve(const u8 *e, const u8 *record, struct recipe *r)
{
    static const signed char radius[4] = {0, -1, 0, 1};         /* Bloom, Tight, Medium, Wide: near enough */

    if (lb32(e) != looks_crc32(record, 64))
        return 0;
    for (u32 i = 0; i < RX_RGB_N; i++)      /* the OM-3's step is two of ours (48 and 24 of 4095) */
        r->x[RX_RGB + i] = (signed char)lb_hold(2 * lb_nib((e[4 + i / 2] >> (i & 1 ? 4 : 0)) & 15), RX_RGB_MAX);
    for (u32 i = 0; i < 6; i++)
        r->v[EV_MIX + i] = (signed char)lb_s8(e[12 + i]);
    if (r->x[RX_HALATION] && e[18] & 0x80)
        r->x[RX_HALATION + 1] = radius[(e[18] >> 5) & 3];
    return e[19] != 0;
}

/* D234: FILMISO.BIN's checks: those of the OM-3 but the values', which rx_iso_from holds to this camera's list */
static int om3_iso_ok(const u8 *b, u32 len)
{
    if (!b || len != BANK_ISO || !lb_magic(b, "OMPI") || lb16(b + 4) != 1 || lb16(b + 6) != BANK_ISO ||
        lb16(b + 12) != OM3_LOOKS || lb16(b + 14) || lb32(b + 8) != looks_crc32(b + 12, BANK_ISO - 12))
        return 0;
    for (u32 j = 0; j < OM3_LOOKS; j++)
        if (lb16(b + 16 + 8 * j + 4) > 3840 || lb16(b + 16 + 8 * j + 6))   /* 3840: 102400, the OM-3's highest */
            return 0;
    return 1;
}

static int om3_parse(const u8 *b, u32 len, const u8 *curves, u32 curves_len, const u8 *iso, u32 iso_len, struct recipe *out,
                     int *skipped)
{
    int n = 0, use, isos;

    if (len != OM3_LEN || lb32(b + 4) != OM3_LEN || lb16(b + 12) != 1 || lb16(b + 14) != OM3_LOOKS ||
        lb32(b + 8) != looks_crc32(b + 12, OM3_LEN - 12))
        return -1;
    use = om3_curves_ok(curves, curves_len);
    isos = om3_iso_ok(iso, iso_len);
    for (int j = 0; j < OM3_LOOKS; j++) {
        const u8 *rec = b + 32 + 64 * j, *name = b + OM3_NAMES + 16 * j;
        struct recipe *r = out + n;
        int any = 0, got;

        for (u32 i = 0; i < 57 && !any; i++)
            any = rec[i] != 0 && i != 50;                       /* +50: VigFix, 1 in an empty place too */
        if (!any && !name[0])
            continue;
        lb_clear(r);
        got = lb_name(r->look.name, name, 16);
        if (got < 0 || om3_look(rec, r))
            return -1;
        if (!got) {                                             /* made on the camera: "Look 7" */
            const char *s = "Look ";
            for (got = 0; s[got]; got++)
                r->look.name[got] = s[got];
            if (j > 8)
                r->look.name[got++] = (char)('0' + (j + 1) / 10);
            r->look.name[got] = (char)('0' + (j + 1) % 10);
        }
        if (use && om3_curve(curves + 32 + 20 * j, rec, r)) {
            ++*skipped;
            continue;
        }
        if (isos && lb32(iso + 16 + 8 * j) == looks_crc32(rec, 64))    /* made for this look, as on the OM-3 */
            r->x[RX_ISO] = (signed char)rx_iso_from((int)lb16(iso + 16 + 8 * j + 4));
        lb_close(r);
        n++;
    }
    return n;
}

/* 1 good, 0 monochrome, -1 out of range. ext: its 16 bytes of version 4, or 0 */
static int ep7_look(const u8 *b, const u8 *ext, struct recipe *r)
{
    int i, strength = b[29], mask = b[46] & ~4;

    if (b[45] == 1)
        return b[46] == 2 ? 0 : -1;
    if (b[45] || (mask != 1 && mask != 3) || b[25] > 1 || !lb_in(lb_s8(b[26]), 7) || !lb_in(lb_s8(b[27]), 7) || b[28] > 3 ||
        strength > 5 || !lb_in(lb_s8(b[30]), 5) || b[32] > 1 || b[47] > 4)
        return -1;
    for (i = 0; i < 12; i++) {
        /* + turns a hue the other way round there (caduceus-ep7 docs/OM3_NOTES.md "Hue direction") */
        r->look.hue[i] = (signed char)-lb_s8(b[i]);
        r->look.light[i] = (signed char)lb_s8(b[12 + i]);
        r->look.sat[i] = (signed char)(!b[32] ? lb_s8(b[33 + i]) :
                                       b[44] == 1 ? lb_nib((b[38 + i / 2] >> (i & 1 ? 4 : 0)) & 15) : 0);
        if (!lb_in(r->look.hue[i], 7) || !lb_in(r->look.light[i], 7) || !lb_in(r->look.sat[i], 5))
            return -1;
    }
    r->look.wb_on = (signed char)b[25];
    r->look.wb_ab = (signed char)lb_s8(b[26]);
    r->look.wb_gm = (signed char)lb_s8(b[27]);
    r->x[RX_WB] = RXW_DAYLIGHT;                                 /* the file names no WB: a look's own is Daylight */
    if (b[28] == 3)
        r->x[RX_CLARITY] = (signed char)strength;
    else if (b[28] == 2)
        r->x[RX_HALATION] = (signed char)strength;
    else if (b[28] == 1) {
        r->x[RX_GLOW] = (signed char)strength;
        if (b[47] == 1 || b[47] == 2)                           /* a red or amber glow is the E-P7's halo */
            r->x[RX_HALATION] = (signed char)strength;
    }
    r->look.shading = r->x[RX_SHADING] = (signed char)lb_s8(b[30]);
    if (b[32]) {
        if (!lb_in(lb_s8(b[33]), 5) || !lb_in(lb_s8(b[34]), 5) || !lb_in(lb_s8(b[35]), 7) || !lb_in(lb_s8(b[36]), 7) ||
            !lb_in(lb_s8(b[37]), 7))
            return -1;
        r->v[EV_BLACKS] = (signed char)lb_s8(b[33]);
        r->v[EV_WHITES] = (signed char)lb_s8(b[34]);
        r->look.highlights = (signed char)lb_s8(b[35]);
        r->look.midtones = (signed char)lb_s8(b[36]);
        r->look.shadows = (signed char)lb_s8(b[37]);
    }
    if (!b[60] && (b[61] || b[62])) {                           /* split toning in the name's tail */
        for (i = 0; i < 2; i++) {
            int c = b[61 + i] & 15, s = lb_nib(b[61 + i] >> 4);
            if (c > 11 || !lb_in(s, 5))
                return -1;
            lb_tint(r, 2 * i, c, 2 * s);
        }
    }
    if (ext) {
        if (ext[0] > 7)
            return -1;
        for (i = 0; i < 6; i++)
            if (!lb_in(lb_s8(ext[1 + i]), 64))
                return -1;
        /* The matrix's off-diagonals m01 m02 m10 m12 m20 m21 in 1/128 as Colour Mix, a column a colour: with a the next
         * row's entry and b the one before's, 4 (h - s) and 4 (-h - s) of 1/128: h = (a - b) / 8, s = -(a + b) / 8 */
        for (i = 0; i < 3; i++) {
            static const u8 next[3] = {3, 6, 2}, prev[3] = {5, 1, 4};
            int a = lb_s8(ext[next[i]]), p = lb_s8(ext[prev[i]]), h = a - p, s = -(a + p);
            r->v[EV_MIX + 2 * i] = (signed char)lb_hold((h + (h < 0 ? -4 : 4)) / 8, 7);
            r->v[EV_MIX + 2 * i + 1] = (signed char)lb_hold((s + (s < 0 ? -4 : 4)) / 8, 7);
        }
    }
    return 1;
}

static int ep7_parse(const u8 *b, u32 len, struct recipe *out, int *skipped)
{
    u32 version, count, base;
    int n = 0;

    if (len < 128 || lb16(b + 6) != 64 || lb16(b + 26) != 64)
        return -1;
    version = lb16(b + 4);
    count = lb16(b + 24);
    base = 64 + 64 * count;
    if ((version != 3 && version != 4) || !count || count > BANK_EP7_LOOKS || lb32(b + 12) != 64 * count ||
        len != base + (version == 4 ? 16 * count : 0) || lb32(b + 16) != lb_crc2(b, 16, b + 20, base - 20) ||
        (version == 4 && (lb16(b + 36) != 16 || lb32(b + 32) != looks_crc32(b + base, 16 * count))))
        return -1;
    for (u32 j = 0; j < count; j++) {
        const u8 *rec = b + 64 + 64 * j;
        struct recipe *r = out + n;
        int got;

        lb_clear(r);
        got = ep7_look(rec, version == 4 ? b + base + 16 * j : 0, r);
        if (got < 0 || lb_name(r->look.name, rec + 48, !rec[60] ? 12 : 15) <= 0)
            return -1;
        if (!got) {
            ++*skipped;
            continue;
        }
        lb_close(r);
        n++;
    }
    return n;
}

static int notes_parse(const u8 *b, u32 len, struct recipe *out, int *skipped)
{
    static struct pn_note note;             /* static: the core task's stack */
    u32 at = b[0] == 0xef ? 3 : 0, end;
    int n = 0;

    for (; at < len; at = end + 1) {
        for (end = at; end < len && b[end] != '\n' && b[end] != '\r'; end++)
            ;
        if (end == at || b[at] == '#')
            continue;
        if (n == LOOK_MAX || end - at > PN_LINE || !pn_read((const char *)b + at, end - at, &note) || !note.name[0]) {
            ++*skipped;
            continue;
        }
        pn_recipe(&note, out + n);
        for (u32 i = 0; i < LOOK_NAME; i++)
            if (out[n].look.name[i] == '@')         /* a display command on the camera */
                out[n].look.name[i] = '?';
        if (recipe_check(out + n))
            ++*skipped;
        else
            n++;
    }
    return n;
}

int bank_parse(const u8 *buf, u32 len, const u8 *curves, u32 curves_len, const u8 *iso, u32 iso_len,
               struct recipe *out, int *skipped)
{
    int kind = bank_kind(buf, len), n;

    *skipped = 0;
    n = kind == BANK_OM3 ? om3_parse(buf, len, curves, curves_len, iso, iso_len, out, skipped) :
        kind == BANK_EP7 ? ep7_parse(buf, len, out, skipped) :
        kind == BANK_NOTES ? notes_parse(buf, len, out, skipped) : -1;
    for (int i = 0; i < n; i++)
        if (recipe_check(out + i))
            return -1;
    return n;
}
