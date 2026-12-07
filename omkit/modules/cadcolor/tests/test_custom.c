/* C1..C4 recall (custom.h): the poll's decisions over dial sequences, and CUSTOM.DAT round trip and refusals. Host only */
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "../custom.c"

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
    CHECK(n == CM_FILE_MAX);
    CHECK(cm_parse(buf, n, 3, b) == 0 && !memcmp(a, b, sizeof(a)));
    CHECK(cm_parse(buf, n - 1, 3, b) == -1 && !b[1].used);  /* torn */
    buf[0] = 'X';
    CHECK(cm_parse(buf, n, 3, b) == -1);
    buf[0] = 'C';
    CHECK(cm_parse(buf, n, 2, b) == 0 && b[1].used && !b[3].used);   /* k 2 over max_k 2: dropped */
    buf[8 + 1 * sizeof(struct cm_state) + offsetof(struct cm_state, curve)] = RC_POINTS + 1;
    CHECK(cm_parse(buf, n, 3, b) == 0 && !b[1].used && b[3].used);
}

int main(void)
{
    decisions();
    file();
    if (fails)
        return 1;
    printf("ok\n");
    return 0;
}
