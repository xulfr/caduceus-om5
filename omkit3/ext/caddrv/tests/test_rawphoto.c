/* CADDRV host test: rawphoto.c against a stand-in of the camera's playback task, its memory and its card list. The order of it
 * all: the image heap's large layout in force, the card at rest and enough memory free before any memory is taken; one message at a time, its
 * answer known by its number; the newest look alone counts; memory given back once and before the layout, never while the camera
 * still works with it; every reason it can fail for. Run by omkit3/build.py --test. Prints "ok" */
#include <stdio.h>
#include <string.h>
#define CAD_RAWPH_HOST
#include "../rawphoto.c"

static int bad;
#define CHECK(c)                                                                \
    do {                                                                        \
        if (!(c)) {                                                             \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #c);                     \
            bad++;                                                              \
        }                                                                       \
    } while (0)

static long me_buf[16], other_buf[16];
#define me ((omk_mod *)me_buf)
#define other ((omk_mod *)other_buf)
omk_mod *self = (omk_mod *)me_buf;
const omk_ext_api *x;
const omk_api *api;

/* addresses for the host's pointers: a number each */
static const volatile void *known[64];
u32 rawph_address(const volatile void *p)
{
    u32 i;

    for (i = 1; i < 64; i++)
        if (!known[i] || known[i] == p) {
            known[i] = p;
            return i;
        }
    CHECK(!"addresses");
    return 0;
}
static void *of(u32 a)
{
    CHECK(a && a < 64 && known[a]);
    return (void *)known[a];
}

/* The camera */
#define NODE 0x62100000u
#define FOLDER 0x62200000u
#define SIZE_AT 0x62300000u
#define FULL_AT 0x62300010u
static u32 now, free_images, free_files, raw_bytes, in_list, folder_number, file_number;
static int busy, layout, layout_wants, taken, given_back, refuse_take, box, sent, stops, mode_on, mode_refused, box_full;
static play_msg last;
static u32 order[8], orders, answer_ready, answer_status, stale;
static u32 look_number, look_ready, look_made;

u32 rawph_read(u32 at, u32 bytes)
{
    if (at == PLAY_MAILBOX)
        return 0x77;
    if (at == POOL_IMAGE + POOL_FREE)
        return free_images;
    if (at == POOL_FILES + POOL_FREE)
        return free_files;
    if (at == POOL_FILES + POOL_BLOCK)
        return 2048;
    if (at == NODE + NODE_FOLDER)
        return FOLDER;
    if (at == FOLDER + FOLDER_NUMBER)
        return folder_number;
    if (at == NODE + (NODE_NUMBER & ~3u))
        return file_number << 16 | 5;
    if (at == NODE + NODE_RAW)
        return raw_bytes;
    if (at >= NODE && at < NODE + NODE_BYTES)
        return 0;
    if (at == SIZE_AT || at == SIZE_AT + 2)
        return at == SIZE_AT ? 1920 : 1440;
    if (at == FULL_AT)
        return 0x45;
    printf("read of %x, %u\n", (unsigned)at, (unsigned)bytes);
    bad++;
    return 0;
}
int cad_mbx_make(const char *n) { CHECK(n && !box); return box = 0x31; }
int cad_mbx_send(int id, const void *what)
{
    const mbx_buf *b = what;

    CHECK(id == 0x77 && b->bytes == sizeof(play_msg));
    if (box_full)
        return -1;
    CHECK(!answer_ready);                   /* one at a time */
    last = *(play_msg *)of(b->at);
    CHECK(last.reply == 0x31);
    sent++;
    return 0;
}
int cad_mbx_get(int id, const void *where)
{
    const mbx_buf *b = where;
    play_answer *a = of(b->at);

    CHECK(id == 0x31 && b->bytes == sizeof(play_answer));
    if (stale) {
        a->serial = stale;
        a->status = 0;
        stale = 0;
        return 0;
    }
    if (!answer_ready)
        return -2;
    a->serial = last.serial;
    a->status = answer_status;
    answer_ready = 0;
    return 0;
}
u32 cad_play_take(u32 kind)
{
    CHECK(kind == PLAY_KIND && layout == 1 && !busy && free_images >= IMAGE_NEED && taken == given_back);
    if (refuse_take)
        return 0;
    taken++;
    return 0x500 + (u32)taken;
}
void cad_play_give(u32 h) { CHECK(h == 0x500 + (u32)taken && layout == 1); given_back++; order[orders++ & 7] = 1; }
void cad_play_stop(u32 what) { CHECK(what == STOP_LOAD); stops++; }
u32 cad_play_yc(u32 h) { CHECK(h == 0x500 + (u32)taken); return 0x44; }
u32 cad_play_size(u32 h) { CHECK(h == 0x500 + (u32)taken); return SIZE_AT; }
u32 cad_play_full(u32 h) { CHECK(h == 0x500 + (u32)taken); return FULL_AT; }
static int no_picture;                      /* the camera has no address for what it made */
u32 cad_buf_address(u32 id) { return id == 0x44 ? (no_picture ? 0 : 0xb1000000u) : id == 0x45 ? 0xb4000000u : 0; }
static char path_was[32];
u32 cad_dcf_index(const char *p) { strcpy(path_was, p); return in_list ? 9 : 0; }
u32 cad_dcf_node(u32 i) { CHECK(i == 9); return NODE; }
u32 cad_dcf_check(u32 n) { CHECK(n == NODE); return 0; }
static int reads;
void cad_pm_read(void) { reads++; }
int cad_raw_studio(int on) { if (on && mode_refused) return -1; mode_on = on; look_ready = 0; return 0; }
u32 cad_raw_studio_look(const caddrv_raw *r) { return r->prof == OMK_PROF_CC ? 0 : ++look_number; }
int cad_raw_is_ready(u32 gen) { return gen == look_ready; }
int cad_raw_made(u32 gen) { return gen == look_made; }

static int large(omk_mod *m, int on)
{
    CHECK(m == me);
    layout_wants = on;
    if (!on) {
        CHECK(taken == given_back);
        order[orders++ & 7] = 2;
        layout = 0;
    }
    return layout;
}
static int find_svc(omk_mod *m, const char *n, u32 v, const void **t, u32 *size)
{
    static omk_photo svc;

    (void)m;
    CHECK(!strcmp(n, OMK_PHOTO_SVC) && v == 2);
    svc.version = 2;
    svc.size = sizeof(svc);
    svc.large = large;
    *t = &svc;
    *size = sizeof(svc);
    return 0;
}
static u32 ms(void) { return now; }
static int card(void) { return busy; }
static u32 cpu(void) { return 0; }
static void quiet(omk_mod *m, int l, const char *f, ...) { (void)m; (void)l; (void)f; }

static caddrv_raw_photo s;
static u32 state(void) { CHECK(!cad_rawph_state(me, &s)); return s.state; }
static void answer(u32 status) { answer_ready = 1; answer_status = status; now += 1230; cad_rawph_service(); }
static void loaded(void)
{
    CHECK(!cad_rawph_open(me, "103MINE1", "PC260112.ORF"));
    layout = 1;
    cad_rawph_service();
    CHECK(state() == OMK_RAWPH_LOAD);
    answer(0);
    CHECK(state() == OMK_RAWPH_HELD);
}
static void all_back(void) { CHECK(taken == given_back && !layout_wants && !layout && !mode_on && !rp.handle); }

int main(void)
{
    static omk_api a;
    static omk_ext_api e;
    static caddrv_raw r;
    u32 g, k, n;

    a.svc_find = find_svc;
    a.ms = ms;
    a.card_busy = card;
    a.log = quiet;
    e.cpu = cpu;
    api = &a;
    x = &e;
    free_images = 4096;
    free_files = 60000;
    raw_bytes = 20000000;
    in_list = 1;
    folder_number = 103;
    file_number = 112;

    /* names that are no photo's; an edit in Play has the look */
    CHECK(cad_rawph_open(me, "103MINE1", "PC26011.ORF") == -1 && cad_rawph_open(me, "ABCMINE1", "PC260112.ORF") == -1);
    mode_refused = 1;
    CHECK(cad_rawph_open(me, "103MINE1", "PC260112.ORF") == -2);
    mode_refused = 0;

    /* nothing is taken until the layout is in force, the card at rest and the memory there */
    CHECK(!cad_rawph_open(me, "103MINE1", "PC260112.ORF"));
    CHECK(cad_rawph_open(me, "103MINE1", "PC260112.ORF") == -2);
    cad_rawph_service();
    CHECK(layout_wants && !taken && state() == OMK_RAWPH_WAIT);
    cad_rawph_gui();                        /* the UI's read, at which core changes it */
    CHECK(reads == 1);
    layout = 1;
    busy = 1; cad_rawph_service(); busy = 0;
    free_images = IMAGE_NEED - 1; cad_rawph_service(); free_images = 4096;
    free_files = FILE_BYTES / 2048 - 1; cad_rawph_service(); free_files = 60000;
    CHECK(!taken && state() == OMK_RAWPH_LOAD && taken == 1 && sent == 1);
    cad_rawph_gui();
    CHECK(reads == 1);
    CHECK(!strcmp(path_was, "C:\\DCIM\\103MINE1\\PC260112.ORF"));
    CHECK(last.what == PLAY_LOAD);
    {
        u32 *p = of(last.arg), *node = of(p[0]);
        CHECK(p[1] == LOAD_RAW && p[2] == 0x501 && node[NODE_RAW / 4] == 20000000);
    }
    CHECK(!cad_rawph_look(me, &r));         /* not read yet */
    stale = last.serial - 1;                /* another message's answer */
    cad_rawph_service();
    CHECK(state() == OMK_RAWPH_LOAD);
    answer(0);
    CHECK(state() == OMK_RAWPH_HELD && s.load_ms == 1230 && !s.at && !s.look);
    CHECK(cad_rawph_state(other, &s) == -1 && !cad_rawph_look(other, &r));

    /* a look: not sent before its tables are in force; the picture */
    g = cad_rawph_look(me, &r);
    CHECK(g && state() == OMK_RAWPH_MAKE && sent == 1);
    look_ready = g;
    box_full = 1; cad_rawph_service(); box_full = 0;
    CHECK(sent == 1 && state() == OMK_RAWPH_MAKE && sent == 2 && last.what == PLAY_EDIT);
    {
        u32 *p = of(last.arg);
        CHECK(p[1] == 0x920000 && p[2] == 0x501);
    }
    look_made = g;
    answer(0);
    CHECK(state() == OMK_RAWPH_HELD && s.look == g && s.make_ms == 1230 && s.at == 0xb1000000u && s.w == 1920 && s.h == 1440 &&
          s.pitch == 3840 && s.full_at == 0xb4000000u && s.full_pitch == 10368);

    /* a newer look while one is made: no second message before the answer, and the first picture is nobody's */
    g = cad_rawph_look(me, &r);
    look_ready = g;
    CHECK(state() == OMK_RAWPH_MAKE && !s.at && sent == 3);
    k = cad_rawph_look(me, &r);
    look_ready = k;
    cad_rawph_service();
    CHECK(sent == 3);
    look_made = g;
    answer(0);
    CHECK(sent == 4 && state() == OMK_RAWPH_MAKE);
    look_made = k;
    answer(0);
    CHECK(state() == OMK_RAWPH_HELD && s.look == k);

    /* left while it develops: the look goes at once, the memory only with the answer, before the layout */
    g = cad_rawph_look(me, &r);
    look_ready = g;
    cad_rawph_service();
    orders = 0;
    cad_rawph_close(me);
    CHECK(!mode_on && !given_back && layout_wants && state() == OMK_RAWPH_END);
    CHECK(cad_rawph_open(me, "103MINE1", "PC260112.ORF") == -2 && !cad_rawph_look(me, &r));
    cad_rawph_close(me);
    answer(0);
    CHECK(orders == 2 && order[0] == 1 && order[1] == 2 && state() == OMK_RAWPH_NONE);
    all_back();
    cad_rawph_close(me);
    CHECK(taken == 1 && given_back == 1);

    /* left at rest, before the memory, and while it reads: that is stopped */
    loaded();
    cad_rawph_close(me);
    CHECK(state() == OMK_RAWPH_NONE);
    all_back();
    CHECK(!cad_rawph_open(me, "103MINE1", "PC260112.ORF"));
    cad_rawph_service();
    cad_rawph_close(me);
    CHECK(state() == OMK_RAWPH_NONE);
    all_back();
    CHECK(!cad_rawph_open(me, "103MINE1", "PC260112.ORF"));
    layout = 1;
    cad_rawph_service();
    cad_rawph_close(other);
    CHECK(!stops && state() == OMK_RAWPH_LOAD);
    cad_rawph_close(me);
    CHECK(stops && given_back == taken - 1);
    answer(0x3902);
    CHECK(state() == OMK_RAWPH_NONE);
    all_back();

    /* what can go wrong: all given back, the reason kept until the next photo */
    for (n = 0; n < 7; n++) {
        static const u32 why[] = {OMK_RAWPH_NO_FILE, OMK_RAWPH_NO_FILE, OMK_RAWPH_NO_FILE, OMK_RAWPH_LARGE, OMK_RAWPH_MEMORY,
                                  OMK_RAWPH_READ, OMK_RAWPH_READ};

        in_list = n != 0;
        folder_number = n == 1 ? 102 : 103;
        file_number = n == 2 ? 111 : 112;
        raw_bytes = n == 3 ? RAW_FRAME + 1 : 20000000;
        refuse_take = n == 4;
        box_full = n == 5;
        CHECK(!cad_rawph_open(me, "103MINE1", "PC260112.ORF"));
        layout = 1;
        cad_rawph_service();
        if (n == 6)
            answer(5);
        cad_rawph_service();
        CHECK(state() == OMK_RAWPH_FAILED && s.why == why[n] && (n != 6 || s.code == 5));
        all_back();
    }
    in_list = 1;
    box_full = 0;
    cad_rawph_close(me);
    CHECK(state() == OMK_RAWPH_NONE);

    /* the development's own error, and a picture the look did not get into */
    for (n = 0; n < 2; n++) {
        loaded();
        g = cad_rawph_look(me, &r);
        look_ready = g;
        look_made = n ? 0 : g;
        cad_rawph_service();
        answer(n ? 0 : 0x3902);
        cad_rawph_service();
        CHECK(state() == OMK_RAWPH_FAILED && s.why == OMK_RAWPH_DEVELOP);
        all_back();
    }
    /* made, by the camera's word, and nowhere to be seen: said with its look and no address, so that it is not asked for again */
    loaded();
    g = cad_rawph_look(me, &r);
    look_ready = look_made = g;
    cad_rawph_service();
    no_picture = 1;
    answer(0);
    CHECK(state() == OMK_RAWPH_HELD && s.look == g && !s.at);
    no_picture = 0;
    cad_rawph_close(self);
    all_back();
    r.prof = OMK_PROF_CC;                   /* a refused look leaves the picture there */
    loaded();
    CHECK(!cad_rawph_look(me, &r) && state() == OMK_RAWPH_HELD);
    cad_rawph_close(self);
    all_back();
    if (!bad)
        puts("ok");
    return bad != 0;
}
