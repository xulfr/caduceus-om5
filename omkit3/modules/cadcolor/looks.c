/* A recipe's camera side (looks.h) */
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
