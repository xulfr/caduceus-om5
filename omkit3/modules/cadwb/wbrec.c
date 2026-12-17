/* CADWB's white balance records (wbrec.h) */
#include "wbrec.h"

const u8 wb_order[WB_MODES] = {0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9};

/* The custom WB's steps (the stock descriptor of 1632, static): an INI value goes to the nearest */
static const u16 kelvin[] = {
    2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800, 2900, 3000,
    3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000, 5200, 5400, 5600, 5800,
    6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800, 10000, 11000, 12000, 13000, 14000};

u32 wb_kelvin_step(u32 k)
{
    u32 i, best = kelvin[0];

    for (i = 0; i < sizeof(kelvin) / sizeof(kelvin[0]); i++)
        if ((k > kelvin[i] ? k - kelvin[i] : kelvin[i] - k) < (k > best ? k - best : best - k))
            best = kelvin[i];
    return best;
}

/* The place of a WB mode in wb_order, -1 none */
int wb_place(u32 mode)
{
    int k;

    for (k = 0; k < WB_MODES; k++)
        if (wb_order[k] == mode)
            return k;
    return -1;
}

/* "mode,kelvin,ab,gm" (e.g. "9,5400,-3,2") into r. 0; -1 not four integers, or the mode, Kelvin (2000..14000, taken to
 * the nearest of the camera's steps) or a shift out of range */
int wb_parse(const char *t, wb_rec *r)
{
    s32 v[4];
    u32 n = 0;

    while (t && *t && n < 4) {
        s32 sign = 1, x = 0, digits = 0;

        while (*t == ' ')
            t++;
        if (*t == '-') {
            sign = -1;
            t++;
        }
        while (*t >= '0' && *t <= '9' && digits < 6) {
            x = x * 10 + (*t++ - '0');
            digits++;
        }
        if (!digits)
            return -1;
        v[n++] = sign * x;
        while (*t == ' ')
            t++;
        if (*t == ',')
            t++;
        else if (*t)
            return -1;
    }
    if (n != 4 || (t && *t) || v[0] < 0 || wb_place((u32)v[0]) < 0 || v[1] < 2000 || v[1] > 14000 || v[2] < -7 ||
        v[2] > 7 || v[3] < -7 || v[3] > 7)
        return -1;
    r->valid = 1;
    r->mode = (u8)v[0];
    r->kelvin = (u16)wb_kelvin_step((u32)v[1]);
    r->ab = (signed char)v[2];
    r->gm = (signed char)v[3];
    return 0;
}

/* The settings and values that put r back: 4 pairs, 0 - r is not usable */
u32 wb_cells(const wb_rec *r, u16 *cells, s16 *values)
{
    int k = r->valid ? wb_place(r->mode) : -1;

    if (k < 0)
        return 0;
    cells[0] = WB_MODE, values[0] = r->mode;
    cells[1] = WB_KELVIN, values[1] = (s16)r->kelvin;
    cells[2] = (u16)(WB_AB + k), values[2] = r->ab;
    cells[3] = (u16)(WB_GM + k), values[3] = r->gm;
    return 4;
}

