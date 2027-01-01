/* Films that recipes bring with them (../film.c film_carry, D410), against LookLab: film_lines.h has a film as LookLab packs it and
 * recipes on it and without it, with the check sum of the tables LookLab shows for each (looklab/tables.js). The same lines through
 * the camera's own code must give the same bytes, or LookLab shows a picture the camera does not take. Prints "ok" */
#include <stdio.h>
#include <string.h>

#include "../colmap.c"
#include "../looks.c"
#include "../film.c"
#include "../recipemix.c"
#include "../photonote.c"
#include "../filmfit.c"
#include "film_lines.h"

static int failed;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)
static u8 stock[OMK_ISPB_SIZE], own[OMK_ISPB_SIZE], block[OMK_ISPB_SIZE], code[2 + FILM_PACKED + 4];

static u32 unpacked(const char *line)       /* a line's packed bytes, in code + 2 */
{
    const char *c = strrchr(line, ' ') + 1;
    u32 n = pn_unz85(c, (u32)strlen(c), code, sizeof(code));

    CHECK(n > 2 && !memcmp(line, "# Film ", 7) && pn_sum(line + 7, (u32)(c - 2 - line - 7), code, n) == ((u32)code[0] << 8 | code[1]));
    return n - 2;
}
static u32 id_of(u32 n) { struct film f; struct film_values v; return bag_head(&bag, code + 2, n, &f, &v) ? f.id : 0; }

/* cadcolor.c publish_tables with film_put, over `stock` for what it asks the camera for */
static u32 tables(const struct pn_note *n, const struct recipe *r, int with)
{
    static const signed char up[12] = {45, 45, 45, 46, 56, 48, 45, 48, 40, 46, 75, 80}, down[12] = {72, 74, 62, 47, 74, 48, 72, 92, 48, 47, 48, 48};
    static s16 d[3][256];
    u16 gamma[768], tone[256], nodes[256], g[2];
    signed char cells[FILM_CELLS];
    int parts = with ? r->x[RX_PARTS] : FILM_P_ALL, any = 0;
    s16 m[9];

    memcpy(cells, n->cells, sizeof(cells));
    memset(block, 0, sizeof(block));
    any = col_put_mix_wb_k(block, n->mix, 0, 0, 128, 128);
    for (u32 i = 0; i < 9; i++)
        m[i] = (s16)omk_ispb_u16(block, OMK_ISPB_MATRIX + 2 * i);
    memcpy(block, stock, sizeof(block));
    if (with)
        film_keep(block, own, parts);
    if (parts & FILM_P_COLOUR)
        for (u32 i = 0; i < 9; i++)
            isp_put16(block + OMK_ISPB_MATRIX + 2 * i, any ? m[i] : i % 4 ? 0 : 128);
    else if (any)
        film_matrix(block, m);
    for (u32 i = 0; i < 2 && n->sat; i++) {
        u32 v = (omk_ispb_u16(block, OMK_ISPB_CB + 2 * i) * (u32)(20 + n->sat) + 10) / 20;
        isp_put16(block + OMK_ISPB_CB + 2 * i, v > 1023 ? 1023 : (s32)v);
    }
    (void)g;
    if (parts & FILM_P_SHIFTS) {
        for (u32 k = 0; k < 12; k++) {
            u32 c = col_record_colour(k);
            u8 *rec = block + OMK_ISPB_SECTORS + 24 * k;
            isp_put16(rec + OMK_ISPB_REC_HUE, col_hue_field(n->hue[c]));
            isp_put16(rec + OMK_ISPB_REC_LUMA, col_light_field(n->light[c]));
            isp_put16(rec + OMK_ISPB_REC_CHROMA, cells[c] * (cells[c] > 0 ? up : down)[k]);
        }
    } else
        film_sectors(block, n->hue, n->light, cells);
    film_tone(block, cells);
    if (n->curve.n && !rc_check(&n->curve)) {
        film_tone_get(block, tone);
        rc_nodes(&n->curve, tone, nodes);
        col_put_tone(block, nodes);
    }
    memset(d, 0, sizeof(d));
    any = col_tone_deltas(n->tints, n->grade, n->blacks, n->whites, n->balance, d);
    any |= col_rgb_deltas(n->rgb, d);
    if (any) {
        film_gamma_get(block, gamma);
        col_put_gamma(block, gamma, (const s16 (*)[256])d);
    }
    return looks_crc32(block, sizeof(block));
}

int main(void)
{
    static struct pn_note n;
    static struct recipe r;
    const u8 *packed;
    u32 len = unpacked(stock_line), id = id_of(len), at;

    film_carry_none();
    CHECK(film_carry("Stock", 5, code + 2, len) == 1 && film_carried_block(id, stock) && !ff_has(id));
    film_carry_none();
    CHECK(!film_carried(0, &packed, &len) && !film_carried_find(id) && !film_carried_block(id, own));
    len = unpacked(film_line);
    id = id_of(len);
    CHECK(film_carry("Made up", 7, code + 2, len) == 1 && film_carry("Made up", 7, code + 2, len) == 1);    /* once */
    CHECK(film_carried(0, &packed, &at) && at == len && !memcmp(packed, code + 2, len) && !film_carried(1, &packed, &at));
    CHECK(!strcmp(film_carried_find(id)->name, "Made up") && film_carried_find(id)->rgb == 0x3366cc && !film_is_mono(id));
    CHECK(film_carried_block(id, own) && looks_crc32(own, sizeof(own)) == id && ff_has(id));
    for (u32 k = 0; k < sizeof(film_recipes) / sizeof(film_recipes[0]); k++) {
        u32 crc;

        CHECK(pn_read(film_recipes[k].line, (u32)strlen(film_recipes[k].line), &n));
        pn_recipe(&n, &r);
        CHECK(!n.film || n.film == id);
        crc = tables(&n, &r, n.film != 0);
        if (crc != film_recipes[k].crc)
            fprintf(stderr, "recipe %u: other tables than LookLab's\n", k), failed++;
    }
    /* a film damaged anywhere is refused or has other tables than its id: never used */
    for (u32 k = 0; k < len; k += 7) {
        u32 other;

        film_carry_none();
        code[2 + k] ^= 0x10;
        other = id_of(len);
        CHECK(film_carry("X", 1, code + 2, len) != 1 || !film_carried_block(other, own) || (k < 64 && looks_crc32(own, sizeof(own)) == other));
        code[2 + k] ^= 0x10;
    }
    film_carry_none();                      /* cut short; no room */
    CHECK(film_carry("X", 1, code + 2, len / 2) != 1 || !film_carried_block(id, own));
    film_carry_none();
    for (at = 0; at < 99; at++) {           /* another id each: bytes 4 to 7 hold most of it */
        code[2 + 5] = (u8)at;
        if (film_carry("X", 1, code + 2, len) != 1)
            break;
    }
    CHECK(at == FILM_CARRY || at == FILM_POOL / len);
    CHECK(film_carry("X", 1, code + 2, len) == -1);
    if (!failed)
        puts("ok");
    return failed != 0;
}
