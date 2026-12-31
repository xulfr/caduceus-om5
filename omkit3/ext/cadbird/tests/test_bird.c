/* CADBIRD host test: the offer's rules, the gate's answer, the body slot and the AF point block against what the firmware's
 * readers and setters take (Ghidra, OM-5 Mark II 1.1), and res/claims.txt against the layout. Prints "ok" */
#include <stdio.h>
#include <string.h>
#include "omk_types.h"

static u8 ram[0x40000];                     /* 0xa2740000.. */
static u32 caf, stamp;
static u8 track[128];
#define TRACK_AT 0xa2780000u                /* an address the pointer cell can hold */
static u8 *model(u32 a)
{
    if (a == 0x6215e55cu)
        return (u8 *)&caf;
    if (a == 0x62151f3cu)
        return (u8 *)&stamp;
    if (a >= TRACK_AT && a < TRACK_AT + sizeof(track))
        return track + (a - TRACK_AT);
    if (a >= 0xa2740000u && a < 0xa2780000u)
        return ram + (a - 0xa2740000u);
    printf("address %x outside the model\n", a);
    return ram;
}
#define FW(a) model(a)
#include "../bird.h"

static int failed, scaled;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failed++; } } while (0)

void bird_scale(bird_scale_args *a)
{
    scaled++;
    CHECK(a->frame_w == 640 && a->frame_h == 480);
    a->out_x = (s16)(a->x + 1);
    a->out_y = (s16)(a->y + 2);
}
s32 bird_unflip(s32 v, u32 frame)
{
    CHECK(frame == 640 || frame == 480);
    return v + 10;
}
s32 bird_index(s32 x, s32 y)
{
    return x / 64 + y / 48 * 11;
}

static void test_offer(void)
{
    cadbird_box b = {320, 240, 100, 80, 300};
    bird_shared s;
    bird_target t;

    memset(&s, 0, sizeof(s));
    CHECK(!bird_get(&s, 0, &t));
    CHECK(bird_box_ok(&b));
    bird_put(&s, &b, 1000);
    CHECK(bird_get(&s, 1000, &t) && t.x == 320 && t.y == 240);
    CHECK(bird_get(&s, 301000, &t));
    CHECK(!bird_get(&s, 301001, &t));       /* stale: the camera's own area again */
    s.seq++;
    CHECK(!bird_get(&s, 1000, &t));         /* half written */
    s.seq++;
    bird_put(&s, &b, 0x3fffff00u);          /* the clock wraps at 30 bits */
    CHECK(bird_get(&s, 0x100, &t));
    bird_put(&s, 0, 0);
    CHECK(!bird_get(&s, 1, &t));
    b.x = 640; CHECK(!bird_box_ok(&b));
    b.x = -1; CHECK(!bird_box_ok(&b));
    b.x = 0; b.keep_ms = 0; CHECK(!bird_box_ok(&b));
    b.keep_ms = 1001; CHECK(!bird_box_ok(&b));
    b.keep_ms = 300;
    b.x = 61; bird_put(&s, &b, 0); CHECK(!bird_get(&s, 0, &t));
    b.x = 62; bird_put(&s, &b, 0); CHECK(bird_get(&s, 0, &t));
    b.x = 579; bird_put(&s, &b, 0); CHECK(!bird_get(&s, 0, &t));
    b.x = 300; b.y = 421; bird_put(&s, &b, 0); CHECK(!bird_get(&s, 0, &t));
}

static void test_gate_and_set(void)
{
    cadbird_box b = {160, 240, 100, 80, 300};
    bird_shared s;
    u8 before[AF_POINT_BYTES];

    memset(&s, 0, sizeof(s));
    memset(ram, 0x5a, sizeof(ram));
    R32(TRACK_PTR) = TRACK_AT;
    track[TRACK_MODE] = 2;
    CHECK(!bird_gate_answer(&s, 0) && !R8(SLOT_BODY + 1) && !R8(SLOT_BODY + 25) && !R8(SLOT_BODY + 49));
    memcpy(before, model(AF_POINT), sizeof(before));
    caf = 1;
    bird_set_point(&s);                     /* no valid body: the point stays */
    CHECK(!memcmp(before, model(AF_POINT), sizeof(before)) && !s.set);

    bird_put(&s, &b, 0);
    CHECK(bird_gate_answer(&s, 5) == 1);
    CHECK(R8(SLOT_BODY + 1) == 1 && R32(SLOT_BODY + 12) == 160 && R32(SLOT_BODY + 16) == 240 &&
          R16(SLOT_BODY + 20) == 47 && R16(SLOT_BODY + 22) == 33);
    CHECK(R8(SLOT_BODY + 25) == 0 && R8(SLOT_BODY + 49) == 0);     /* no head, no eye: "body_OK_parts_NG" -> part 0 */
    CHECK(ram[0x11007] == 0x5a && ram[0x11008 + 72] == 0x5a);       /* nothing beside the slots */
    caf = 5;
    bird_set_point(&s);
    CHECK(!s.set);
    caf = 4;
    bird_set_point(&s);
    CHECK(s.set == 1 && scaled == 1 && R8(AF_POINT) == 10 && R8(AF_POINT + 4) == 0xff && !R8(AF_POINT + 5));
    CHECK(R32(AF_POINT + 0x10) == 160 && R32(AF_POINT + 0x14) == 240 && R32(AF_POINT + 0x24) == 171 &&
          R32(AF_POINT + 0x28) == 252 && R16(AF_POINT + 0x18) == 47 && R16(AF_POINT + 0x1a) == 33);
    CHECK(R16(AF_POINT + 2) == 160 / 64 + 5 * 11 && !R32(AF_POINT + 0x30));
    CHECK(ram[0x11110 - 1] == 0x5a && ram[0x11110 + 0x34] == 0x5a);
    bird_set_point(&s);
    CHECK(scaled == 1 && s.set == 2);       /* the same place: not converted again, as stock */

    track[TRACK_MODE] = 1;                  /* C-AF+TR */
    CHECK(bird_tracking() && bird_gate_answer(&s, 5) && R8(SLOT_BODY + 1));     /* a subject goes before it */
    CHECK(bird_running(&s, 5 + RUN_US - 1) && !bird_running(&s, 5 + RUN_US));
    caf = 0;
    CHECK(bird_gate_answer(&s, RUN_US) && !bird_running(&s, RUN_US + 5));        /* asked, and the C-AF does not run */
    bird_put(&s, 0, 0);
    CHECK(!bird_gate_answer(&s, 5) && !R8(SLOT_BODY + 1));                      /* none: the tracker's again */
    memset(&s, 0, sizeof(s));
    CHECK(!bird_running(&s, 5));
}

/* What the firmware's reader leaves: number 7, a group of 5 x 3, the small size */
static void reread(void)
{
    static const u8 own[TARGET_BYTES] = {7, 0, 3, 1, 5, 0, 3, 0, 1, 1};

    memcpy(model(TARGET), own, sizeof(own));
}

static void test_single(void)
{
    static const u8 mine[TARGET_BYTES] = {160 / 64 + 5 * 11, 0, 0, 0, 1, 0, 1, 0, 0, 1};
    cadbird_box b = {160, 240, 100, 80, 300};
    bird_shared s;

    memset(&s, 0, sizeof(s));
    memset(ram, 0x5a, sizeof(ram));
    stamp = 0;
    bird_put(&s, &b, 0);
    R16(FOCUS_CODE) = 0x5100;               /* half press */
    reread(); bird_single_new(&s); bird_single(&s, 1);
    CHECK(!s.lent && R16(TARGET) == 7);
    R16(FOCUS_CODE) = 0x1200;               /* C-AF: the photographer's; the subject has its own way there */
    stamp = 1000;
    reread(); bird_single(&s, 1);
    CHECK(!s.lent && R16(TARGET) == 7 && R8(TARGET + 2) == 3);
    R16(FOCUS_CODE) = CODE_SINGLE;
    reread(); bird_single(&s, 1);
    CHECK(s.lent && !memcmp(model(TARGET), mine, sizeof(mine)));
    CHECK(R8(TARGET - 1) == 0x5a && R8(TARGET + TARGET_BYTES) == 0x5a);
    b.x = 480; bird_put(&s, &b, 2);         /* it moves, or goes: the run keeps its place, over an end's 0 too */
    reread(); bird_single(&s, 3);
    CHECK(!memcmp(model(TARGET), mine, sizeof(mine)));
    bird_put(&s, 0, 0);
    stamp = 0;
    reread(); bird_single(&s, 4);
    CHECK(s.lent && !memcmp(model(TARGET), mine, sizeof(mine)) && s.singles == 1);
    stamp = 2000;                           /* the next run, without a subject; one that comes late changes nothing */
    reread(); bird_single(&s, 5);
    CHECK(!s.lent && R16(TARGET) == 7);
    bird_put(&s, &b, 6);
    reread(); bird_single(&s, 6);
    CHECK(!s.lent && R16(TARGET) == 7);
    bird_single_new(&s);                    /* another half press at the same stamp */
    reread(); R8(TARGET + 2) = 0; bird_single(&s, 7);
    CHECK(s.lent && R16(TARGET) == 480 / 64 + 5 * 11 && R8(TARGET + 3) == 1);     /* a single small target stays small */
    bird_single_new(&s);
    reread(); bird_single(&s, 6 + 300001);  /* an old offer */
    CHECK(!s.lent && R16(TARGET) == 7);
}

static void test_test_box(void)
{
    cadbird_box b;
    u32 ms;

    CHECK(!bird_test_box(TEST_OFF, 0, &b));
    CHECK(bird_test_box(TEST_LEFT, 7, &b) && b.x == 160 && bird_test_box(TEST_RIGHT, 7, &b) && b.x == 480);
    for (ms = 0; ms < 20000; ms += 50)
        CHECK(bird_test_box(TEST_SWEEP, ms, &b) && bird_box_ok(&b) && b.x >= 160 && b.x <= 480);
}

static void test_claims(void)
{
    char line[256];
    FILE *f = fopen(CLAIMS, "r");
    u32 a, n, slots = 0, point = 0, target = 0;

    CHECK(f != 0);
    while (f && fgets(line, sizeof(line), f))
        if (sscanf(line, "region %x %u", &a, &n) == 2) {
            slots |= a + 0x40000000u == SLOT_BODY && n == SLOTS * SLOT_BYTES;
            point |= a + 0x40000000u == AF_POINT && n == AF_POINT_BYTES;
            target |= a + 0x40000000u == TARGET && n == TARGET_BYTES;
        }
    if (f)
        fclose(f);
    CHECK(slots && point && target);
}

int main(void)
{
    test_offer();
    test_gate_and_set();
    test_single();
    test_test_box();
    test_claims();
    if (!failed)
        printf("ok\n");
    return failed != 0;
}
