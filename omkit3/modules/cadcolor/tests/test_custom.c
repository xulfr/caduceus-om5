/* C1..C4 recall (custom.h): the poll's decisions over dial sequences, and CUSTOM.DAT round trip and refusals. Host only */
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "../colmap.c"
#include "../looks.c"
#include "../film.c"
#include "../custom.c"

#define FILM_BYTES (RX_FILM_N + FILM_CELLS)  /* version 9: the film and the look's settings on it */

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void decisions(void)
{
    struct cm_track t = {0, 0};

    CHECK(cm_seen(&t, 0, 0) == 0);                          /* P: nothing */
    CHECK(cm_seen(&t, 1, 0) == CM_SAVE_BASE && t.last == 1 && !t.touched);   /* C1 unlinked: base kept only */
    CHECK(cm_seen(&t, 1, 0) == 0);                          /* no change */
    CHECK(cm_seen(&t, 0, 0) == 0 && t.last == 0);           /* back to P: nothing was changed */
    CHECK(cm_seen(&t, 2, 1) == (CM_SAVE_BASE | CM_APPLY) && t.touched);  /* C2 linked */
    CHECK(cm_seen(&t, 3, 0) == CM_RESTORE && !t.touched);  /* C3 unlinked: the base, not C2's */
    CHECK(cm_seen(&t, 4, 1) == CM_APPLY);                   /* C4 linked: no new base inside the custom modes */
    CHECK(cm_seen(&t, 1, 1) == CM_APPLY);                   /* C1 linked */
    CHECK(cm_seen(&t, 0, 0) == CM_RESTORE && t.last == 0);  /* P: the base back */
    CHECK(cm_seen(&t, 9, 1) == 0 && t.last == 0);           /* out of range counts as none */
    t.last = 2;
    t.touched = 1;                                          /* an apply under C2 linked it */
    CHECK(cm_seen(&t, 0, 0) == CM_RESTORE);
}

static void file(void)
{
    struct cm_state a[CM_SLOTS], b[CM_SLOTS];
    u8 buf[CM_FILE_MAX + 4];
    u32 n;

    memset(a, 0, sizeof(a));
    a[1].used = 1;
    a[1].k = 1;
    a[1].on = 1;
    a[1].index = 7;
    memcpy(a[1].name, "Pro 400H abc", LOOK_NAME);           /* fills the name: no end */
    a[1].v[0] = -3;
    a[1].x[RX_GRAIN] = 2;
    a[1].curve.n = 2;
    a[1].curve.pt[3] = 200;
    a[3].used = 1;
    a[3].k = 2;
    a[3].index = 1;
    n = cm_pack(a, buf);
    CHECK(n == 8 + CM_SLOTS * CM_STATE_V9);
    CHECK(cm_parse(buf, n, 3, b) == 0 && !memcmp(a, b, sizeof(a)));
    CHECK(cm_parse(buf, n - 1, 3, b) == -1 && !b[1].used);  /* torn */
    buf[0] = 'X';
    CHECK(cm_parse(buf, n, 3, b) == -1);
    buf[0] = 'C';
    CHECK(cm_parse(buf, n, 2, b) == 0 && b[1].used && !b[3].used);   /* k 2 over max_k 2: dropped */
    buf[8 + 1 * CM_STATE_V9 + offsetof(struct cm_state, curve)] = RC_POINTS + 1;
    CHECK(cm_parse(buf, n, 3, b) == 0 && !b[1].used && b[3].used);
}

/* R5-9: version 2 keeps the mono; a version 1 file (before it) still reads, its records without it */
static void mono_file(void)
{
    struct cm_state a[3], b[3];
    u8 buf[8 + 3 * CM_STATE_V9], v1[8 + 3 * CM_STATE_V1];
    u32 n, i, j;

    memset(a, 0, sizeof(a));
    for (i = 0; i < 3; i++) {
        a[i].used = 1;
        a[i].k = (u8)i;
        a[i].name[0] = (char)('A' + i);
    }
    a[2].mono.on = 1;
    a[2].mono.filter = 3;
    a[2].mono.level = 3;
    a[2].mono.toning = 1;
    n = cm_pack_n(a, 3, CM_KIND_CURRENT, buf);
    CHECK(n == sizeof(buf) && buf[4] == 9);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 3, 3, b) == 0 && b[2].mono.on && b[2].mono.filter == 3 &&
          b[2].mono.level == 3 && b[2].mono.toning == 1 && !b[1].mono.on);
    buf[8 + 2 * CM_STATE_V9 + offsetof(struct cm_state, mono) + 1] = 9;   /* a filter out of range */
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 3, 3, b) == 0 && b[2].used && !b[2].mono.on && !b[2].mono.filter);
    /* version 1: the same records cut before the mono */
    memcpy(v1, buf, 8);
    v1[4] = 1;
    for (i = 0; i < 3; i++)
        for (j = 0; j < CM_STATE_V1; j++)
            v1[8 + i * CM_STATE_V1 + j] = ((u8 *)&a[i])[j];
    CHECK(cm_parse_n(v1, sizeof(v1), CM_KIND_CURRENT, 3, 3, b) == 0 && b[2].used && b[2].name[0] == 'C' &&
          !b[2].mono.on);
    CHECK(cm_parse_n(v1, sizeof(v1) - 1, CM_KIND_CURRENT, 3, 3, b) == -1);
    v1[4] = 5;
    CHECK(cm_parse_n(v1, sizeof(v1), CM_KIND_CURRENT, 3, 3, b) == -1);
}

/* Round 21: version 3 adds the grain type at the record's end; a version 2 file (before it) still reads, type 0 */
static void grain_type_file(void)
{
    struct cm_state a[2], b[2];
    u8 buf[8 + 2 * CM_STATE_V9], v2[8 + 2 * CM_STATE_V2];
    signed char x[RX_COUNT];
    u32 n, i, j;

    memset(a, 0, sizeof(a));
    memset(x, 0, sizeof(x));
    x[RX_GRAIN] = 2;
    x[RX_GRAIN_TYPE] = 7;
    for (i = 0; i < 2; i++) {
        a[i].used = 1;
        a[i].k = (u8)i;
        a[i].mono.on = 1;
        a[i].mono.filter = 2;
        cm_x_set(&a[i], x);
    }
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(n == sizeof(buf) && buf[4] == 9);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_GRAIN] == 2 && x[RX_GRAIN_TYPE] == 7 && b[1].mono.filter == 2);
    buf[8 + CM_STATE_V9 + offsetof(struct cm_state, x_more)] = RX_GRAIN_TYPES;     /* out of range: 0 */
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(x[RX_GRAIN] == 2 && x[RX_GRAIN_TYPE] == 0);
    memcpy(v2, buf, 8);
    v2[4] = 2;
    for (i = 0; i < 2; i++)
        for (j = 0; j < CM_STATE_V2; j++)
            v2[8 + i * CM_STATE_V2 + j] = ((u8 *)&a[i])[j];
    CHECK(cm_parse_n(v2, sizeof(v2), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used && b[1].mono.filter == 2);
    cm_x_get(&b[1], x);
    CHECK(x[RX_GRAIN] == 2 && x[RX_GRAIN_TYPE] == 0);
}

/* R5-25: version 4 adds the camera base at the record's end; a version 3 file (before it) still reads, Natural */
static void base_file(void)
{
    struct cm_state a[2], b[2];
    u8 buf[8 + 2 * CM_STATE_V9], v3[8 + 2 * CM_STATE_V3];
    signed char x[RX_COUNT];
    u32 n, i, j;

    memset(a, 0, sizeof(a));
    memset(x, 0, sizeof(x));
    x[RX_GRAIN_TYPE] = 5;
    x[RX_BASE] = RXB_MUTED;
    x[RX_BASE2] = RXB_VIVID;
    x[RX_BASE_MIX] = 3;
    for (i = 0; i < 2; i++) {
        a[i].used = 1;
        a[i].k = (u8)i;
        cm_x_set(&a[i], x);
    }
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(n == sizeof(buf) && buf[4] == 9 && CM_STATE_V3 + 3 + RX_RGB_N + RX_GRADE_N + 3 + FILM_BYTES == CM_STATE_V9 && CM_STATE_V5 + RX_GRADE_N + 3 + FILM_BYTES == CM_STATE_V9 && CM_STATE_V6 + 3 + FILM_BYTES == CM_STATE_V9 && CM_STATE_V7 + 1 + FILM_BYTES == CM_STATE_V9);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_BASE] == RXB_MUTED && x[RX_BASE2] == RXB_VIVID && x[RX_BASE_MIX] == 3 && x[RX_GRAIN_TYPE] == 5);
    buf[8 + CM_STATE_V9 + offsetof(struct cm_state, x_more) + RX_BASE_MIX - CM_X] = 11;   /* out of range */
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_BASE] && !x[RX_BASE2] && !x[RX_BASE_MIX] && x[RX_GRAIN_TYPE] == 5);
    memcpy(v3, buf, 8);
    v3[4] = 3;
    for (i = 0; i < 2; i++)
        for (j = 0; j < CM_STATE_V3; j++)
            v3[8 + i * CM_STATE_V3 + j] = ((u8 *)&a[i])[j];
    CHECK(cm_parse_n(v3, sizeof(v3), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(x[RX_GRAIN_TYPE] == 5 && !x[RX_BASE] && !x[RX_BASE_MIX]);
    /* version 5: the R G B curves kept; out of range, straight; a version 4 record reads with none */
    x[RX_RGB] = 4;
    x[RX_RGB + 14] = -10;
    cm_x_set(&a[1], x);
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_RGB] == 4 && x[RX_RGB + 14] == -10);
    buf[8 + CM_STATE_V9 + offsetof(struct cm_state, x_more) + RX_RGB - CM_X] = 11;
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_RGB] && x[RX_RGB + 14] == -10);
    {
        static u8 v4[8 + 2 * CM_STATE_V4];
        memcpy(v4, buf, 8);
        v4[4] = 4;
        for (i = 0; i < 2; i++)
            for (j = 0; j < CM_STATE_V4; j++)
                v4[8 + i * CM_STATE_V4 + j] = ((u8 *)&a[i])[j];
        CHECK(cm_parse_n(v4, sizeof(v4), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
        cm_x_get(&b[1], x);
        CHECK(!x[RX_RGB] && !x[RX_RGB + 14] && x[RX_GRAIN_TYPE] == 5);
    }
    /* version 6: the grade kept; a field out of range drops all of it */
    x[RX_GR_HUE] = 30;
    x[RX_GR_SAT] = 4;
    x[RX_GR_FINE + 1] = -1;
    cm_x_set(&a[1], x);
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_GR_HUE] == 30 && x[RX_GR_SAT] == 4 && x[RX_GR_FINE + 1] == -1);
    buf[8 + CM_STATE_V9 + offsetof(struct cm_state, x_more) + RX_GR_FINE - CM_X] = 2;
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_GR_HUE] && !x[RX_GR_SAT] && !x[RX_GR_FINE + 1]);
    /* version 7: Pin Hole and White Edge kept, out of range none; a version 6 record reads with neither */
    x[RX_PINHOLE] = 3;
    x[RX_WHITE_EDGE] = 5;
    cm_x_set(&a[1], x);
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_PINHOLE] == 3 && x[RX_WHITE_EDGE] == 5);
    buf[8 + CM_STATE_V9 + offsetof(struct cm_state, x_more) + RX_PINHOLE - CM_X] = 6;
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_PINHOLE] && x[RX_WHITE_EDGE] == 5);
    {
        static u8 v6[8 + 2 * CM_STATE_V6];
        memcpy(v6, buf, 8);
        v6[4] = 6;
        for (i = 0; i < 2; i++)
            for (j = 0; j < CM_STATE_V6; j++)
                v6[8 + i * CM_STATE_V6 + j] = ((u8 *)&a[i])[j];
        CHECK(cm_parse_n(v6, sizeof(v6), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
        cm_x_get(&b[1], x);
        CHECK(!x[RX_PINHOLE] && !x[RX_WHITE_EDGE] && x[RX_GRAIN_TYPE] == 5);
    }
    /* version 8: the ART effect kept, out of range none; a version 7 record reads with none */
    cm_x_get(&a[1], x);
    x[RX_ART] = RX_ART_EFFECTS;
    cm_x_set(&a[1], x);
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_ART] == RX_ART_EFFECTS && x[RX_WHITE_EDGE] == 5);
    buf[8 + CM_STATE_V9 + offsetof(struct cm_state, x_more) + RX_ART - CM_X] = RX_ART_EFFECTS + 1;
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_ART] && x[RX_WHITE_EDGE] == 5);
    {
        static u8 v7[8 + 2 * CM_STATE_V7];
        memcpy(v7, buf, 8);
        v7[4] = 7;
        for (i = 0; i < 2; i++)
            for (j = 0; j < CM_STATE_V7; j++)
                v7[8 + i * CM_STATE_V7 + j] = ((u8 *)&a[i])[j];
        CHECK(cm_parse_n(v7, sizeof(v7), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
        cm_x_get(&b[1], x);
        CHECK(!x[RX_ART] && x[RX_WHITE_EDGE] == 5);
    }
    /* the film and the look's settings on it (file version 9): kept; a version 8 file has neither */
    cm_x_get(&a[1], x);
    film_id_put(x + RX_FILM, 0x89abcdefu);
    cm_x_set(&a[1], x);
    for (j = 0; j < FILM_CELLS; j++)
        a[1].cells[j] = (signed char)(j - 7);
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, buf);
    CHECK(cm_parse_n(buf, n, CM_KIND_CURRENT, 2, 2, b) == 0 && !memcmp(b[1].cells, a[1].cells, FILM_CELLS));
    cm_x_get(&b[1], x);
    CHECK(film_id_get(x + RX_FILM) == 0x89abcdefu && x[RX_WHITE_EDGE] == 5);
    /* the border (file version 10): only then a new version, which a card from before does not read; out of range, none */
    CHECK(buf[4] == 9 && n == 8 + 2 * CM_STATE_V9);
    x[RX_BORDER] = -4;
    cm_x_set(&a[0], x);
    {
        static u8 v10[8 + 2 * sizeof(struct cm_state)];
        u32 k = cm_pack_n(a, 2, CM_KIND_CURRENT, v10);
        CHECK(k == 8 + 2 * CM_STATE_V10 && v10[4] == 10 && cm_parse_n(v10, k, CM_KIND_CURRENT, 2, 2, b) == 0 && !memcmp(a, b, sizeof(b)));
        cm_x_get(&b[0], x);
        CHECK(x[RX_BORDER] == -4 && film_id_get(x + RX_FILM) == 0x89abcdefu);
        v10[8 + offsetof(struct cm_state, x_end) + RX_BORDER - CM_X_END] = 6;
        CHECK(cm_parse_n(v10, k, CM_KIND_CURRENT, 2, 2, b) == 0 && b[0].used);
        cm_x_get(&b[0], x);
        CHECK(!x[RX_BORDER]);
        a[0].used = 0;                      /* an empty record's does not count */
        CHECK(cm_pack_n(a, 2, CM_KIND_CURRENT, v10) == 8 + 2 * CM_STATE_V9);
        a[0].used = 1;
        cm_x_set(&a[0], x);
    }
    {
        static u8 v8[8 + 2 * CM_STATE_V8];
        memcpy(v8, buf, 8);
        v8[4] = 8;
        for (i = 0; i < 2; i++)
            for (j = 0; j < CM_STATE_V8; j++)
                v8[8 + i * CM_STATE_V8 + j] = ((u8 *)&a[i])[j];
        CHECK(cm_parse_n(v8, sizeof(v8), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
        cm_x_get(&b[1], x);
        CHECK(!film_id_get(x + RX_FILM) && x[RX_WHITE_EDGE] == 5 && !b[1].cells[0]);
    }
    /* D231: version 10 keeps the ISO, out of range none; a version 9 file has none and keeps the rest */
    cm_x_get(&a[1], x);
    x[RX_ISO] = RX_ISO_MAX;
    cm_x_set(&a[1], x);
    static u8 iso_file[8 + 2 * sizeof(struct cm_state)];
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, iso_file);
    CHECK(cm_parse_n(iso_file, n, CM_KIND_CURRENT, 2, 2, b) == 0);
    cm_x_get(&b[1], x);
    CHECK(x[RX_ISO] == RX_ISO_MAX && film_id_get(x + RX_FILM) == 0x89abcdefu);
    iso_file[8 + CM_STATE_V10 + offsetof(struct cm_state, x_end) + RX_ISO - CM_X_END] = RX_ISO_MAX + 1;
    CHECK(cm_parse_n(iso_file, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_ISO] && x[RX_WHITE_EDGE] == 5);
    /* D341: Saturation and a film's parts: version 11, only where one is set; out of range, none */
    x[RX_SAT] = -20;
    x[RX_PARTS] = 5;
    cm_x_set(&a[1], x);
    n = cm_pack_n(a, 2, CM_KIND_CURRENT, iso_file);
    CHECK(iso_file[4] == 11 && n == sizeof(iso_file) && cm_parse_n(iso_file, n, CM_KIND_CURRENT, 2, 2, b) == 0 && !memcmp(a, b, sizeof(b)));
    iso_file[8 + sizeof(struct cm_state) + offsetof(struct cm_state, x_end) + RX_SAT - CM_X_END] = 11;
    iso_file[8 + sizeof(struct cm_state) + offsetof(struct cm_state, x_end) + RX_PARTS - CM_X_END] = 16;
    CHECK(cm_parse_n(iso_file, n, CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
    cm_x_get(&b[1], x);
    CHECK(!x[RX_SAT] && !x[RX_PARTS]);
    cm_x_set(&a[1], x);
    {
        static u8 v9[8 + 2 * CM_STATE_V9];
        memcpy(v9, iso_file, 8);
        v9[4] = 9;
        for (i = 0; i < 2; i++)
            for (j = 0; j < CM_STATE_V9; j++)
                v9[8 + i * CM_STATE_V9 + j] = ((u8 *)&a[i])[j];
        CHECK(cm_parse_n(v9, sizeof(v9), CM_KIND_CURRENT, 2, 2, b) == 0 && b[1].used);
        cm_x_get(&b[1], x);
        CHECK(!x[RX_ISO] && film_id_get(x + RX_FILM) == 0x89abcdefu && !memcmp(b[1].cells, a[1].cells, FILM_CELLS));
    }
}

int main(void)
{
    decisions();
    file();
    mono_file();
    grain_type_file();
    base_file();
    if (fails)
        return 1;
    printf("ok\n");
    return 0;
}
