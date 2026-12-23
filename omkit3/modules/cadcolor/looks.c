/* LOOKS.BIN for CADCOLOR (looks.h). Writers: card/mklooks.py and LookLab, byte-identical */
#include "looks.h"

u32 looks_crc32(const u8 *p, u32 n)
{
    u32 c = 0xffffffffu, k;

    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8; k++)
            c = c & 1 ? (c >> 1) ^ 0xedb88320u : c >> 1;
    }
    return ~c;
}

static u32 le32(const u8 *p)
{
    return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static int in(signed char v, int lim)
{
    return v >= -lim && v <= lim;
}

static int record(const u8 *r, look_t *l)
{
    const signed char *s = (const signed char *)r;
    u32 i;

    for (i = 0; i < 12; i++) {
        if (!in(s[i], 7) || !in(s[12 + i], 7) || !in(s[24 + i], 5))
            return -1;
        l->hue[i] = s[i];
        l->light[i] = s[12 + i];
        l->sat[i] = s[24 + i];
    }
    if ((s[36] != 0 && s[36] != 1) || !in(s[37], 7) || !in(s[38], 7) || !in(s[41], 2) || !in(s[42], 2) ||
        !in(s[43], 5) || !in(s[44], 7) || !in(s[45], 7) || !in(s[46], 7))
        return -1;
    l->wb_on = s[36];
    l->wb_ab = s[37];
    l->wb_gm = s[38];
    l->contrast = s[41];
    l->sharpness = s[42];
    l->shading = s[43];
    l->shadows = s[44];
    l->midtones = s[45];
    l->highlights = s[46];
    for (i = 0; i < LOOK_NAME; i++) {      /* the name: printable ASCII without @, zero-padded, not empty */
        u8 c = r[64 + i];

        if (!c)
            break;
        if (c < 32 || c > 126 || c == '@')
            return -1;
        l->name[i] = (char)c;
    }
    if (!i)
        return -1;
    for (; i < LOOK_NAME; i++) {
        if (r[64 + i])
            return -1;                      /* a character after the end */
        l->name[i] = 0;
    }
    l->name[LOOK_NAME] = 0;
    return 0;
}

void looks_wb(const u8 *buf, int n, signed char wb[][2])
{
    for (int i = 0; i < n; i++) {
        wb[i][0] = (signed char)buf[32 + 80 * i + 39];
        wb[i][1] = (signed char)buf[32 + 80 * i + 40];
    }
}

int looks_parse(const u8 *buf, u32 len, look_t *out)
{
    u32 n, i;

    if (!buf || len < 32 + 80 || len > LOOK_FILE_MAX || buf[0] != 'O' || buf[1] != 'M' || buf[2] != '5' || buf[3] != 'F')
        return -1;
    n = buf[14] | (u32)buf[15] << 8;
    if (le32(buf + 4) != len || (buf[12] | buf[13] << 8) != 1 || n < 1 || n > LOOK_OM5_MAX || len != 32 + 80 * n)
        return -1;
    if (le32(buf + 8) != looks_crc32(buf + 12, len - 12))
        return -1;
    for (i = 0; i < n; i++)
        if (record(buf + 32 + 80 * i, &out[i]))
            return -1;
    return (int)n;
}

void look_cells(const look_t *l, u32 k, u16 cells[LOOK_CELLS], s16 values[LOOK_CELLS])
{
    u32 i;

    for (i = 0; i < 12; i++) {
        cells[i] = (u16)(928 + 12 * k + i);
        values[i] = l->sat[i];
    }
    cells[12] = (u16)(908 + k);
    values[12] = l->contrast;
    cells[13] = (u16)(904 + k);
    values[13] = l->sharpness;
    cells[14] = (u16)(976 + 3 * k);         /* Highlights, Midtones, Shadows (the tone page's order) */
    values[14] = l->highlights;
    cells[15] = (u16)(977 + 3 * k);
    values[15] = l->midtones;
    cells[16] = (u16)(978 + 3 * k);
    values[16] = l->shadows;
}
