/* Film looks: film.h. The file's checks and the tone edit are OMKit's (src/modules/filmlook/ispfile.c, edits.c,
 * Apache-2.0), so a preset gives here what FILMLOOK gives with it */
#include "omk_ispb.h"
#include "film.h"
#include "colmap.h"

/* The presets OMKit bundles (0.3.0's set of 32), in a look's 12 characters. A file not here shows its own name */
static const struct {
    const char *stem, *name;
    u32 rgb;
    u8 mono;
} known_films[] = {
    {"AEROCLR", "Aerocolor", 0xd9a03cu, 0},
    {"C200", "Fuji C200", 0x3f9a58u, 0},
    {"CPLUS2SC", "ColorPlus", 0xe8b12eu, 0},
    {"E100DAY", "E100 Day", 0x3d7fd0u, 0},
    {"E100NIGHT", "E100 Night", 0x2b4a94u, 0},
    {"EKTAR", "Ektar 100", 0xd8432fu, 0},
    {"ETERNA", "Eterna 500", 0x4f8f8au, 0},
    {"GOLD", "Gold 200", 0xe9b820u, 0},
    {"HP5SC", "HP5 Plus", 0xc9ccd0u, 1},
    {"KCHR50S", "K64 Expired", 0xb8643cu, 0},
    {"KCHRW", "K64 Warm", 0xd2572eu, 0},
    {"KDK5222HC", "Double-X", 0xa8a294u, 1},
    {"NATURA", "Natura 1600", 0x6fae4au, 0},
    {"OLDORTHO", "Old Ortho", 0xb6b0a2u, 1},
    {"OLDORTHOT", "Ortho Toned", 0xb09468u, 1},
    {"OLDORTHOUXP", "Ortho Under", 0x8c887eu, 1},
    {"PORTRA160", "Portra 160", 0xc78fb0u, 0},
    {"PORTRA400", "Portra 400", 0xa874b4u, 0},
    {"PORTRA800", "Portra 800", 0x7f5aa8u, 0},
    {"PRO400H", "Pro 400H", 0x58a878u, 0},
    {"PSYSOLAR", "Solarised", 0xe04fc0u, 0},
    {"SFX200", "SFX 200", 0xb0b4bcu, 1},
    {"SUPERIA", "Superia 200", 0x3fa84au, 0},
    {"TRIX", "Tri-X 400", 0xd8c070u, 1},
    {"TRIXHC", "Tri-X HC", 0xc8a850u, 1},
    {"TRIXSHC", "Tri-X SHC", 0xb89030u, 1},
    {"ULTRAMAX", "UltraMax 400", 0xf0a020u, 0},
    {"VIS3200T", "Vision3 200T", 0x3f78c8u, 0},
    {"VIS3250D", "Vision3 250D", 0xe08838u, 0},
    {"XTRA400", "X-Tra 400", 0x2f9a48u, 0},
    {"XTRA400EXP", "X-Tra Exp", 0x7a8a40u, 0},
    {"XTRA400SCAN", "X-Tra Scan", 0x56b068u, 0},
};
#define KNOWN_FILMS (sizeof(known_films) / sizeof(known_films[0]))

static char upper_case(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 32) : c;
}

/* The length of name without ".ISP", 0 when it does not end so */
static u32 stem_of(const char *name)
{
    u32 n = 0;

    while (n < FILM_FILE_NAME && name[n])
        n++;
    if (n < 5 || n == FILM_FILE_NAME || name[n - 4] != '.' || upper_case(name[n - 3]) != 'I' || upper_case(name[n - 2]) != 'S' ||
        upper_case(name[n - 1]) != 'P')
        return 0;
    return n - 4;
}

static int cmp_name(const char *a, const char *b)
{
    while (*a && upper_case(*a) == upper_case(*b)) {
        a++;
        b++;
    }
    return (u8)upper_case(*a) - (u8)upper_case(*b);
}

int film_list(const char (*names)[FILM_FILE_NAME], u32 n, struct film *out)
{
    int count = 0;

    for (u32 i = 0; i < n && count < FILM_MAX; i++) {
        u32 len = stem_of(names[i]), k;
        u8 upper[FILM_FILE_NAME];
        struct film f;
        int at;

        if (!len)
            continue;
        for (k = 0; k < sizeof(f); k++)
            ((u8 *)&f)[k] = 0;
        for (k = 0; names[i][k]; k++)
            f.file[k] = names[i][k];
        for (k = 0; k < len; k++)
            upper[k] = (u8)upper_case(names[i][k]);
        f.id = looks_crc32(upper, len);
        f.id = f.id ? f.id : 1;
        for (k = 0; k < len && k < LOOK_NAME; k++) {    /* '@' is no character of a look's name */
            char c = names[i][k];
            f.name[k] = c < 33 || c > 126 || c == '@' ? '_' : c;
            c = upper_case(c);
            f.stem[k] = c < 33 || c > 126 || c == '@' ? '_' : c;
        }
        f.rgb = 0x9a9ca4u;
        for (k = 0; k < KNOWN_FILMS; k++)
            if (len <= LOOK_NAME && !cmp_name(f.stem, known_films[k].stem)) {
                for (u32 j = 0; j <= LOOK_NAME; j++)
                    f.name[j] = 0;
                for (u32 j = 0; known_films[k].name[j]; j++)
                    f.name[j] = known_films[k].name[j];
                f.rgb = known_films[k].rgb;
                f.mono = known_films[k].mono;
            }
        for (at = count; at > 0 && cmp_name(out[at - 1].file, f.file) > 0; at--)
            out[at] = out[at - 1];
        out[at] = f;
        count++;
    }
    return count;
}

int film_is_mono(u32 id)
{
    static u32 ids[KNOWN_FILMS];            /* 0 a colour film */
    const struct film *own = film_carried_find(id);

    if (own)
        return own->mono;

    for (u32 k = 0; k < KNOWN_FILMS && id; k++) {
        u32 len = 0;

        if (!known_films[k].mono)
            continue;
        while (known_films[k].stem[len])
            len++;
        if (!ids[k])
            ids[k] = looks_crc32((const u8 *)known_films[k].stem, len);
        if (ids[k] == id)
            return 1;
    }
    return 0;
}

int film_find(const struct film *f, int n, u32 id)
{
    for (int i = 0; i < n && id; i++)
        if (f[i].id == id)
            return i;
    return -1;
}

u32 film_id_get(const signed char *x)
{
    return (u32)(u8)x[0] | (u32)(u8)x[1] << 8 | (u32)(u8)x[2] << 16 | (u32)(u8)x[3] << 24;
}

void film_id_put(signed char *x, u32 id)
{
    for (int i = 0; i < 4; i++)
        x[i] = (signed char)(u8)(id >> 8 * i);
}

void film_cells(const look_t *l, signed char cells[FILM_CELLS])
{
    for (int i = 0; i < 12; i++)
        cells[i] = l->sat[i];
    cells[FILM_CONTRAST] = l->contrast;
    cells[FILM_HIGHLIGHTS] = l->highlights;
    cells[FILM_MIDTONES] = l->midtones;
    cells[FILM_SHADOWS] = l->shadows;
}

static u32 isp_u16(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8;
}

static u32 isp_u32(const u8 *p)
{
    return isp_u16(p) | isp_u16(p + 2) << 16;
}

static void isp_put16(u8 *p, s32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)((u32)v >> 8);
}

static s32 isp_s16(const u8 *p)
{
    return (s16)isp_u16(p);
}

#define ISP_HEAD 64
#define SECTIONS_MAX 16
#define ISP_PARTS (OMK_ISPB_P_MATRIX | OMK_ISPB_P_GAMMA | OMK_ISPB_P_TONE | OMK_ISPB_P_GAINS | OMK_ISPB_P_SECTORS)

const u8 *film_block(const u8 *b, u32 n, const char **why)
{
    static const char tag[5] = "OISP", plat[6] = "OM5M2";
    u8 head[ISP_HEAD + 16 * SECTIONS_MAX];
    const u8 *ispb = 0;
    u32 cnt, dir, i, len = 0;

    *why = "not an .isp file";
    if (n < ISP_HEAD)
        return 0;
    for (i = 0; i < 4; i++)
        if (b[i] != (u8)tag[i])
            return 0;
    *why = "another format version";
    if (isp_u16(b + 4) != 1)
        return 0;
    *why = "for another camera";
    for (i = 0; i < 6; i++)
        if (b[8 + i] != (u8)plat[i])
            return 0;
    cnt = isp_u16(b + 16);
    dir = isp_u32(b + 24);
    *why = "damaged";
    if (isp_u32(b + 20) != n || cnt > SECTIONS_MAX || dir < ISP_HEAD || dir > n || 16 * cnt > n - dir)
        return 0;
    for (i = 0; i < ISP_HEAD; i++)            /* the header's CRC: its own field as 0, then the directory */
        head[i] = i >= 28 && i < 32 ? 0 : b[i];
    for (i = 0; i < 16 * cnt; i++)
        head[ISP_HEAD + i] = b[dir + i];
    if (looks_crc32(head, ISP_HEAD + 16 * cnt) != isp_u32(b + 28))
        return 0;
    for (i = 0; i < cnt; i++) {
        const u8 *e = b + dir + 16 * i;
        u32 off = isp_u32(e + 4), size = isp_u32(e + 8);

        if (off > n || size > n - off || looks_crc32(b + off, size) != isp_u32(e + 12))
            return 0;
        if (e[0] == 'I' && e[1] == 'S' && e[2] == 'P' && e[3] == 'B') {
            ispb = b + off;
            len = size;
        }
    }
    *why = "no colour tables Studio can work on";
    if (!ispb || len != OMK_ISPB_SIZE || isp_u16(ispb + OMK_ISPB_LAYOUT) != 1 ||
        (isp_u16(ispb + OMK_ISPB_PRESENT) & ISP_PARTS) != ISP_PARTS)
        return 0;
    *why = 0;
    return ispb;
}

void film_matrix(u8 *block, const s16 m[9])
{
    s32 f[9], v[3], sum, want;
    u32 r, c, k;

    for (k = 0; k < 9; k++)
        f[k] = isp_s16(block + OMK_ISPB_MATRIX + 2 * k);
    for (r = 0; r < 3; r++) {
        for (c = 0, sum = 0; c < 3; c++) {
            s32 t = f[3 * r] * m[c] + f[3 * r + 1] * m[3 + c] + f[3 * r + 2] * m[6 + c];
            v[c] = t >= 0 ? (t + 64) >> 7 : -((-t + 64) >> 7);
            sum += v[c];
        }
        for (k = 0, want = 0; k < 3; k++)   /* the row's gain on white, exactly: the rounding goes on the diagonal */
            want += f[3 * r + k] * (m[3 * k] + m[3 * k + 1] + m[3 * k + 2]);
        want = want >= 0 ? (want + 64) >> 7 : -((-want + 64) >> 7);
        v[r] += want - sum;
        for (c = 0; c < 3; c++)
            isp_put16(block + OMK_ISPB_MATRIX + 2 * (3 * r + c), v[c]);
    }
}

/* The inputs of the three points: 1/4, 1/2 and 3/4 of a perceptual axis (linear L = u^2.2), as a position on the gamma's
 * input in 1/16 of a node */
static const u16 point_at[3] = {193, 888, 2167};
#define FILM_TONE_STEP 20                        /* 20 of 1023 of the output, about 2 % */
#define CONTRAST_STEPS 3                    /* a step of Contrast: the end points this many steps apart from the middle */

void film_tone(u8 *block, const signed char cells[FILM_CELLS])
{
    const u8 *g = block + OMK_ISPB_GAMMA + 512;
    u8 *t = block + OMK_ISPB_TONE;
    s32 v[3], dy[5], d, prev = 0;
    u32 px[5], n = 1, k, j;

    v[0] = cells[FILM_SHADOWS] - CONTRAST_STEPS * cells[FILM_CONTRAST];
    v[1] = cells[FILM_MIDTONES];
    v[2] = cells[FILM_HIGHLIGHTS] + CONTRAST_STEPS * cells[FILM_CONTRAST];
    if (!v[0] && !v[1] && !v[2])
        return;
    px[0] = 0;
    dy[0] = 0;
    for (k = 0; k < 3; k++) {
        u32 i = point_at[k] >> 4, f = point_at[k] & 15;
        u32 a = (isp_u16(g + 2 * i) * (16 - f) + isp_u16(g + 2 * i + 2) * f) / 16;   /* 0..4095: the tone's input, 16 a node */

        if (a > px[n - 1] && a < 4096) {
            px[n] = a;
            dy[n] = v[k] * FILM_TONE_STEP;
            n++;
        }
    }
    px[n] = 4096;
    dy[n] = 0;
    n++;
    for (j = 0, k = 0; j < 256; j++) {
        u32 x = j * 16, q, s;

        while (k + 2 < n && x >= px[k + 1])
            k++;
        q = (x - px[k]) * 1024 / (px[k + 1] - px[k]);
        s = q * q * (3072 - 2 * q) >> 20;   /* 3q^2 - 2q^3, 0..1024 */
        d = dy[k] + (((dy[k + 1] - dy[k]) * (s32)s) >> 10);
        d += (s32)isp_u16(t + 2 * j);
        d = d < 0 ? 0 : d > 1023 ? 1023 : d;
        d = d < prev ? prev : d;            /* never falling */
        prev = d;
        isp_put16(t + 2 * j, d);
    }
}

/* Where the 12 colours of a Colour Profile sit (the middle of their hue windows, in 1/32768 of a turn): clockwise from
 * Yellow, falling: 155, 134, 112, 89, 62, 24, 356, 318, 292, 265, 221, 196 degrees. A film's sectors keep near them */
static const u16 colour_at[12] = {14108, 12197, 10194, 8101, 5643, 2185, 32404, 28945, 26578, 24121, 20116, 17840};
#define ISP_TURN 32768

/* A setting of the 12 colours (its field values) at hue h, linear between the two colours next to it */
static s32 colour_value(const s16 v[12], u32 h)
{
    u32 at = (colour_at[0] + ISP_TURN - h) % ISP_TURN, a = 0, b;

    for (u32 k = 0; k < 12; k++, a = b) {
        b = k < 11 ? (colour_at[0] + ISP_TURN - colour_at[k + 1]) % ISP_TURN : ISP_TURN;
        if (at < b)
            return v[k] + ((s32)v[(k + 1) % 12] - v[k]) * (s32)(at - a) / (s32)(b - a);
    }
    return v[0];
}

/* An operation of a sector is A x hue profile x chroma profile P[n]. More of it, E with a Colour Profile's chroma weights
 * (n / 16 at node n), is A' P'[n] = A P[n] + E n / 16: the film's hue window, its own share kept. E 0: not touched */
static void add_op(u8 *field, u8 *chroma, s32 e, s32 limit)
{
    s32 a = isp_s16(field), s[16], most = 0, k;
    u32 n;

    if (!e)
        return;
    for (n = 0; n < 16; n++) {
        s[n] = a * isp_s16(chroma + 2 * n) + e * (s32)(1024 * n);
        k = s[n] < 0 ? -s[n] : s[n];
        most = k > most ? k : most;
    }
    k = (most + 16382) / 16383;             /* the smallest amount whose weights fit -1..1 */
    k = k > limit ? limit : k;
    isp_put16(field, k);
    for (n = 0; n < 16; n++) {
        s32 w = k ? s[n] / k : 0;
        isp_put16(chroma + 2 * n, w < -16383 ? -16383 : w > 16383 ? 16383 : w);
    }
}

#define FILM_SAT_STEP 51                         /* a saturation step, 0.05 of the chroma, as the camera's */

void film_sectors(u8 *block, const signed char hue[12], const signed char light[12], const signed char sat[12])
{
    s16 vh[12], vl[12], vs[12];
    u32 k, r;

    if (!col_any(hue, 12) && !col_any(light, 12) && !col_any(sat, 12))
        return;
    for (k = 0; k < 12; k++) {
        vh[k] = col_hue_field(hue[k]);
        vl[k] = col_light_field(light[k]);
        vs[k] = (s16)(FILM_SAT_STEP * sat[k]);
    }
    for (r = 0; r < 12; r++) {
        u8 *rec = block + OMK_ISPB_SECTORS + OMK_ISPB_REC_SIZE * r;
        u8 *prof = block + OMK_ISPB_PROFILES + 224 * r;     /* 7 of 16 nodes: hue, chroma for chroma; for hue; for luma */
        u32 h = (isp_u16(rec) + isp_u16(rec + 2) / 2) % ISP_TURN;

        add_op(rec + OMK_ISPB_REC_CHROMA, prof + 32, colour_value(vs, h), 1023);
        add_op(rec + OMK_ISPB_REC_HUE, prof + 96, colour_value(vh, h), 16383);
        add_op(rec + OMK_ISPB_REC_LUMA, prof + 160, colour_value(vl, h), 1023);
    }
}

/* Where each part is in the block, and its bits */
static const struct { u8 part; u16 bits, at, end; } part_at[] = {
    {FILM_P_COLOUR, OMK_ISPB_P_MATRIX, OMK_ISPB_MATRIX, OMK_ISPB_MATRIX + 18},
    {FILM_P_SAT, OMK_ISPB_P_GAINS, OMK_ISPB_CB, OMK_ISPB_CR + 2},
    {FILM_P_TONE, OMK_ISPB_P_GAMMA | OMK_ISPB_P_TONE, OMK_ISPB_GAMMA, OMK_ISPB_TONE + 512},
    {FILM_P_SHIFTS, OMK_ISPB_P_SECTORS, OMK_ISPB_SECTOR_MASK, OMK_ISPB_SIZE},
};

void film_drop(u8 *block, int parts)
{
    u32 present = isp_u16(block + OMK_ISPB_PRESENT);

    for (u32 k = 0; k < 4; k++)
        if (parts & part_at[k].part) {
            present &= ~(u32)part_at[k].bits;
            for (u32 i = part_at[k].at; i < part_at[k].end; i++)
                block[i] = 0;
        }
    isp_put16(block + OMK_ISPB_PRESENT, (s32)present);
}

void film_keep(u8 *to, const u8 *film, int parts)
{
    for (u32 k = 0; k < 4; k++)
        if (!(parts & part_at[k].part))
            for (u32 i = part_at[k].at; i < part_at[k].end; i++)
                to[i] = film[i];
}

void film_gamma_get(const u8 *block, u16 *gamma)
{
    for (u32 i = 0; i < 3 * 256; i++)
        gamma[i] = (u16)isp_u16(block + OMK_ISPB_GAMMA + 2 * i);
}

void film_tone_get(const u8 *block, u16 *tone)
{
    for (u32 i = 0; i < 256; i++)
        tone[i] = (u16)isp_u16(block + OMK_ISPB_TONE + 2 * i);
}

/* ---- films that recipes bring with them ---- */
static struct carried {
    struct film f;
    struct film_values v;
    u32 at, n;                              /* in the pool */
} carried[FILM_CARRY];
static u8 pool[FILM_POOL];
static u32 carried_n, pool_n;

struct bag {
    const u8 *b;
    u32 at, end;                            /* in bits; past the end: 0, and `bad` */
    int bad;
    s16 last[256];                          /* the row before */
    u32 last_n;
};

static u32 bag_get(struct bag *g, u32 n)
{
    u32 v = 0;

    while (n--) {
        if (g->at >= g->end)
            g->bad = 1;
        else
            v = v << 1 | ((g->b[g->at >> 3] >> (7 - (g->at & 7))) & 1);
        g->at++;
    }
    return v;
}

/* The next row of n values: differences of differences, in unary with k plain bits; or the row before again */
static const s16 *bag_row(struct bag *g, u32 n)
{
    u32 order = bag_get(g, 2), k, i;

    if (order == 3) {
        g->bad |= g->last_n != n;
        return g->last;
    }
    k = bag_get(g, 4);
    g->last_n = n;
    for (i = 0; i < n; i++) {
        u32 q = 0, z;

        while (q < 15 && bag_get(g, 1))
            q++;
        z = q == 15 ? bag_get(g, 17) : q << k | bag_get(g, k);
        g->last[i] = (s16)(z & 1 ? -(s32)(z >> 1) - 1 : (s32)(z >> 1));
    }
    for (; order; order--)
        for (i = 1; i < n; i++)
            g->last[i] = (s16)(g->last[i] + g->last[i - 1]);
    return g->last;
}

#define BAG_VERSION 1
/* The film's head: its id, its colour, black and white or not, the slider values. 1 - read, g stands before the tables */
static int bag_head(struct bag *g, const u8 *b, u32 n, struct film *f, struct film_values *v)
{
    static const u8 rows[8] = {2, 6, 12, 12, 12, 2, 15, 8};
    signed char *to = (signed char *)v;
    u32 has;

    g->b = b;
    g->at = g->last_n = 0;
    g->end = 8 * n;
    g->bad = 0;
    for (u32 i = 0; i < sizeof(*v); i++)
        ((u8 *)v)[i] = 0;
    if (bag_get(g, 4) != BAG_VERSION)
        return 0;
    f->mono = (u8)bag_get(g, 1);
    has = bag_get(g, 1);
    f->rgb = bag_get(g, 24);
    f->id = bag_get(g, 32);
    for (u32 r = 0; r < 8 && has; r++) {
        const s16 *x = bag_row(g, rows[r]);

        for (u32 i = 0; i < rows[r]; i++)
            *to++ = (signed char)x[i];
    }
    if (v->parts > FILM_P_ALL || v->sat < -20 || v->sat > 10)
        return 0;
    for (u32 i = 1; i < 8; i++)             /* a curve never falls */
        if (v->curve[i] < v->curve[i - 1])
            return 0;
    return !g->bad && f->id;
}

static void bag_words(struct bag *g, u8 *block, u32 at, u32 n, u32 step, u32 scale)
{
    const s16 *x = bag_row(g, n);

    for (u32 i = 0; i < n; i++)
        isp_put16(block + 2 * (at + i * step), x[i] * (s32)scale);
}

/* The tables, as 16-bit words: the head, the matrix and the gains; the sectors' mask; gamma and tone; each field of the twelve
 * sectors; the weights, those over the hue first (the three are often one) */
static int bag_tables(struct bag *g, u8 *block)
{
    u32 scale = bag_get(g, 1) ? 256 : 1, i, s;

    bag_words(g, block, 0, 4, 1, 1);
    bag_words(g, block, 4, 12, 1, 1);
    bag_words(g, block, 1040, 4, 1, 1);
    for (i = 0; i < 4; i++)
        bag_words(g, block, 16 + 256 * i, 256, 1, 1);
    for (i = 0; i < 12; i++)
        bag_words(g, block, 1044 + i, 12, 12, 1);
    for (s = 0; s < 12; s++)
        for (i = 0; i < 3; i++)
            bag_words(g, block, 1188 + 112 * s + 32 * i, 16, 1, scale);
    for (i = 0; i < 3; i++)
        for (s = 0; s < 12; s++)
            bag_words(g, block, 1204 + 112 * s + 32 * i, 16, 1, scale);
    for (s = 0; s < 12; s++)
        bag_words(g, block, 1284 + 112 * s, 16, 1, scale);
    return !g->bad;
}

static struct bag bag;                      /* static: the core task's stack */

void film_carry_none(void)
{
    carried_n = pool_n = 0;
}

int film_carry(const char *name, u32 len, const u8 *packed, u32 n)
{
    struct carried *c = carried + carried_n;
    struct carried t;
    u32 i;

    for (i = 0; i < sizeof(t); i++)
        ((u8 *)&t)[i] = 0;
    if (!len || len > LOOK_NAME || n > FILM_PACKED || !bag_head(&bag, packed, n, &t.f, &t.v))
        return 0;
    if (film_carried_find(t.f.id))
        return 1;
    if (carried_n >= FILM_CARRY || n > FILM_POOL - pool_n)
        return -1;
    for (i = 0; i < len; i++)               /* as film_list: no '@' in a name */
        t.f.name[i] = t.f.stem[i] = name[i] < 32 || name[i] > 126 || name[i] == '@' ? '_' : name[i];
    t.at = pool_n;
    t.n = n;
    for (i = 0; i < n; i++)
        pool[pool_n + i] = packed[i];
    pool_n += n;
    *c = t;
    carried_n++;
    return 1;
}

const struct film *film_carried(u32 k, const u8 **packed, u32 *n)
{
    if (k >= carried_n)
        return 0;
    *packed = pool + carried[k].at;
    *n = carried[k].n;
    return &carried[k].f;
}

static const struct carried *carried_of(u32 id)
{
    for (u32 k = 0; k < carried_n && id; k++)
        if (carried[k].f.id == id)
            return carried + k;
    return 0;
}

const struct film *film_carried_find(u32 id)
{
    const struct carried *c = carried_of(id);

    return c ? &c->f : 0;
}

const struct film_values *film_carried_values(u32 id)
{
    const struct carried *c = carried_of(id);

    return c && c->v.parts ? &c->v : 0;
}

int film_carried_block(u32 id, u8 *block)
{
    const struct carried *c = carried_of(id);
    struct film f;
    struct film_values v;
    u32 i;

    if (!c)
        return 0;
    for (i = 0; i < OMK_ISPB_SIZE; i++)
        block[i] = 0;
    return bag_head(&bag, pool + c->at, c->n, &f, &v) && bag_tables(&bag, block) && looks_crc32(block, OMK_ISPB_SIZE) == id &&
           isp_u16(block + OMK_ISPB_LAYOUT) == 1 && (isp_u16(block + OMK_ISPB_PRESENT) & ISP_PARTS) == ISP_PARTS;
}
