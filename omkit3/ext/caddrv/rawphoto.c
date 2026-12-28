/* CADDRV: a photo's RAW developed while the camera is in its shooting mode, for a picture under Studio (service version 6:
 * raw_photo_*). The camera does all of it, as for RAW Data Edit in Play: its playback task reads the RAW from the card, fills
 * the shooting parameters S (raw.c puts the look in there) and has the still development make the picture.
 *
 * Nothing of the shooting's memory is written over, by the camera's own books: that kind of playback memory (PLAY_KIND)
 * comes whole from the allocators the stills take theirs from - a frame of the RAW pool with a take's slot, the reading's buffers
 * from the pool of the files being written, the development from the image heap - and goes back to them. What is ours to see
 * to is the image heap's layout: its change while memory is in use would bar the heap to everyone (core.photo's large()), so
 * it is asked for first, taken from once it is in force, and let go last.
 *
 * The playback task is spoken to directly, as the camera's own WiFi service does it (0x61430422): a message to its mailbox with
 * our own to answer to. The development stands in the same queue as the stills', so a photo taken meanwhile is captured
 * as always and developed after it; it cannot be cut short, the reading can.
 *
 * Core task alone (CPU 0). Research: research/OM5II-RAW-PREVIEW-IN-STUDIO-2026-12-27.md. Not camera-tested. */
#include "cad.h"
#include "omk_photo.h"

#define PLAY_KIND 0x500                     /* RAW Data Edit's memory */
#define PLAY_MAILBOX 0x60041872u            /* s16: the playback task's */
#define PLAY_LOAD 0                         /* its functions: read a file, make a picture */
#define PLAY_EDIT 2
#define LOAD_RAW 6
#define EDIT_CURRENT 0x92                   /* RAW Data Edit's preview with "Current" */
#define STOP_LOAD 1
#define RAW_FRAME 0x1f47600u                /* a RAW of one shot is read into so much; a High Res Shot's is larger */
#define FILE_BYTES (15360000u + 66560u + RAW_FRAME)          /* what it takes of the files' pool, at most at one time */
#define FULL_W 5184
#define FULL_H 3888
#define ROW(w) (2u * (((w) + 31) & ~31u))   /* bytes a row of the camera's 2-byte pictures */
/* The pools as the camera keeps them: +8 a block's bytes, u16 +16 the blocks, u16 +80 the free ones */
#define POOL_FILES 0xa263fd2cu
#define POOL_IMAGE 0xa263fbdcu              /* the large layout's image heap */
#define POOL_BLOCK 8
#define POOL_FREE 80
#define IMAGE_NEED 2053u                    /* its blocks (72064 bytes) free before we take 560: what the longest still
                                               route needs beside them (OMKit fxlease.h, FX_RESERVE_BLOCKS) */
#define NODE_BYTES 0x60                     /* a record of the card's list: +8 its folder's (u16 +22 its number), u16 +38 the */
#define NODE_FOLDER 8                       /* file's number, +64 the RAW's bytes */
#define NODE_NUMBER 38
#define NODE_RAW 64
#define FOLDER_NUMBER 22

#ifdef CAD_RAWPH_HOST                       /* the host test's memory */
u32 rawph_read(u32 at, u32 bytes);
#define RD16(a) rawph_read((a), 2)
#define RD32(a) rawph_read((a), 4)
#define SHARED(p) (p)
#define ADDRESS(p) rawph_address(p)
u32 rawph_address(const volatile void *p);
#else
#define RD16(a) ((u32)*(const volatile u16 *)(a))
#define RD32(a) (*(const volatile u32 *)(a))
#define SHARED(p) ((__typeof__(p))((u32)(p) + UNCACHED))
#define ADDRESS(p) ((u32)(p))
#endif

typedef struct {
    u32 reply, serial, what, arg;
} play_msg;
typedef struct {
    u32 status, serial, arg;
} play_answer;
typedef struct {
    u32 at, bytes;
} mbx_buf;

/* What the playback task reads through the message: its own block for each function, past the cache */
static struct {
    u32 load[8];
    u32 edit[32];
    u32 node[NODE_BYTES / 4];
} block __attribute__((aligned(32)));

static const omk_photo *photo;              /* core.photo, version 2 */
static struct {
    omk_mod *who;
    u32 state, why, code, handle;
    int mailbox, waits;                     /* ours; an answer is due */
    int layout;                             /* the layout is asked for and not there: cad_rawph_gui */
    int over;                               /* to be given back as soon as nothing is under way */
    u32 serial, t0, load_ms, make_ms;
    u32 want, sent, made;                   /* the looks: the newest given, the one under way, the one the picture has */
    u32 folder, number, said;
    char path[32], name[13];
} rp = {.mailbox = -1};

static int tell_play(u32 what, const volatile void *arg)
{
    play_msg m = {(u32)rp.mailbox, ++rp.serial, what, ADDRESS(arg)};
    mbx_buf b = {ADDRESS(&m), sizeof(m)};

    if (cad_mbx_send((s16)RD16(PLAY_MAILBOX), &b))
        return -1;
    rp.waits = 1;
    rp.t0 = api->ms();
    return 0;
}

/* The answer to the last message: -1 not there yet, else the task's status (0 good) */
static int answered(u32 *status)
{
    play_answer a = {0, 0, 0};
    mbx_buf b = {ADDRESS(&a), sizeof(a)};

    while (!cad_mbx_get(rp.mailbox, &b)) {
        if (a.serial != rp.serial)
            continue;                       /* an earlier one's */
        rp.waits = 0;
        *status = a.status & 0xffff;
        return 0;
    }
    return -1;
}

/* Wanted no more. The look goes at once: a photo taken while the camera still develops has its own profile's effects */
static void leave(void)
{
    rp.over = 1;
    cad_raw_studio(0);
}

static void failed(u32 why, u32 code)
{
    static const char *const words[] = {"", "not in the camera's list", "a High Res Shot", "no memory", "not read", "not developed"};

    if (why == OMK_RAWPH_LARGE)
        LOG(OMK_LOG_INFO, "raw photo: %s: %s, its JPEG alone", rp.name, words[why]);
    else
        LOG(OMK_LOG_WARN, "raw photo: %s: %s (%x)", rp.name, words[why], code);
    rp.why = why;
    rp.code = code;
    leave();                                /* its memory back at once; the reason stays until the next photo */
}

/* What the photo waits for, 0 nothing: the layout in force, the card at rest, and so much free that a still being made has all
 * it needs beside ours. That is the state of the camera's books, not a time. The takes are no sign: the camera may keep one
 * ready for the next shot (CapBuf_TakeBuff, PREPARES_TAKE_PIC) */
static u32 waits_for(void)
{
    rp.layout = photo->large(self, 1) != 1;
    if (rp.layout)
        return 1;
    if (api->card_busy())
        return 2;
    if (RD16(POOL_IMAGE + POOL_FREE) < IMAGE_NEED)
        return 3;
    return RD16(POOL_FILES + POOL_FREE) * (RD32(POOL_FILES + POOL_BLOCK) / 1024) < FILE_BYTES / 1024 ? 4 : 0;
}

/* The camera's record of the file: 0, or why not. The camera has one place for the last record asked for by anyone; the
 * reading takes a while, so ours is a copy */
static u32 file_record(void)
{
    u32 at = cad_dcf_index(rp.path), node, i, folder;
    volatile u32 *to = SHARED(&block)->node;

    node = at ? cad_dcf_node(at) : 0;
    if (!node || cad_dcf_check(node))
        return OMK_RAWPH_NO_FILE;
    for (i = 0; i < NODE_BYTES / 4; i++)
        to[i] = RD32(node + 4 * i);
    folder = to[NODE_FOLDER / 4];
    if (!folder || RD16(folder + FOLDER_NUMBER) != rp.folder || (to[NODE_NUMBER / 4] >> 16) != rp.number || !to[NODE_RAW / 4])
        return OMK_RAWPH_NO_FILE;
    return to[NODE_RAW / 4] > RAW_FRAME ? OMK_RAWPH_LARGE : 0;
}

static void begin(void)
{
    volatile u32 *a = SHARED(&block)->load;
    static const char *const what[] = {"", "the image memory's layout", "the card", "the image memory", "the files' memory"};
    u32 i, why = waits_for();

    if (why) {
        if (!(rp.said >> why & 1))
            LOG(OMK_LOG_INFO, "raw photo: %s waits for %s", rp.name, what[why]);
        rp.said |= 1u << why;               /* each once a photo */
        return;
    }
    if (rp.mailbox < 0)
        rp.mailbox = cad_mbx_make("CADDRV_RAWPHOTO");
    if (rp.mailbox < 0) {
        failed(OMK_RAWPH_MEMORY, 1);
        return;
    }
    why = file_record();
    if (why) {
        failed(why, 0);
        return;
    }
    rp.handle = cad_play_take(PLAY_KIND);
    if (!rp.handle) {
        failed(OMK_RAWPH_MEMORY, 2);
        return;
    }
    for (i = 0; i < sizeof(block.load) / 4; i++)
        a[i] = 0;
    a[0] = ADDRESS(SHARED(&block)->node);
    a[1] = LOAD_RAW;
    a[2] = rp.handle;
    if (!tell_play(PLAY_LOAD, a))
        rp.state = OMK_RAWPH_LOAD;
    else
        failed(OMK_RAWPH_READ, 1);
}

static void make(void)
{
    volatile u32 *a = SHARED(&block)->edit;
    u32 i;

    if (!cad_raw_is_ready(rp.want))
        return;
    for (i = 0; i < sizeof(block.edit) / 4; i++)
        a[i] = 0;
    a[1] = EDIT_CURRENT << 16;
    a[2] = rp.handle;
    rp.sent = rp.want;
    if (tell_play(PLAY_EDIT, a))
        rp.sent = 0;                        /* its mailbox is full: again */
}

static void give_back(void)
{
    if (rp.handle)
        cad_play_give(rp.handle);
    rp.handle = 0;
    rp.made = rp.want = rp.sent = 0;
    photo->large(self, 0);
    rp.state = rp.why ? OMK_RAWPH_FAILED : OMK_RAWPH_NONE;
    rp.over = 0;
}

void cad_rawph_service(void)
{
    u32 status = 0;

    if (rp.state == OMK_RAWPH_NONE || rp.state == OMK_RAWPH_FAILED)
        return;
    if (rp.waits) {
        if (answered(&status)) {
            if (rp.over && rp.state == OMK_RAWPH_LOAD)
                cad_play_stop(STOP_LOAD);   /* the task clears it as it takes a message, which may be only now */
            return;
        }
        if (rp.state == OMK_RAWPH_LOAD) {
            rp.load_ms = api->ms() - rp.t0;
            if (!rp.over && status) {
                failed(OMK_RAWPH_READ, status);
            } else if (!rp.over) {
                rp.state = OMK_RAWPH_HELD;
                LOG(OMK_LOG_INFO, "raw photo: %s read in %u.%02u s", rp.name, rp.load_ms / 1000, rp.load_ms / 10 % 100);
            }
        } else {
            rp.make_ms = api->ms() - rp.t0;
            if (!status && !rp.over && !cad_raw_made(rp.sent))
                status = 0xffff;            /* a picture, but without the look (raw.c has said why) */
            LOG(status ? OMK_LOG_WARN : OMK_LOG_INFO, "raw photo: %s look %u developed in %u.%02u s%s (%x)", rp.name, rp.sent,
                rp.make_ms / 1000, rp.make_ms / 10 % 100, rp.over ? ", left" : rp.sent != rp.want ? ", a newer one waits" : "", status);
            if (!rp.over && status && rp.sent == rp.want) {
                failed(OMK_RAWPH_DEVELOP, status);
            } else if (!rp.over && rp.sent == rp.want) {
                rp.made = rp.sent;
                rp.state = OMK_RAWPH_HELD;
            }
            rp.sent = 0;
        }
    }
    if (rp.over)
        give_back();
    else if (rp.state == OMK_RAWPH_WAIT)
        begin();
    else if (rp.state == OMK_RAWPH_MAKE)
        make();
}

/* Core changes the layout as the UI reads the picture mode, and only while no image memory is in use. Nothing in Studio
 * reads it while a photo just stands there */
void cad_rawph_gui(void)
{
    if (rp.state == OMK_RAWPH_WAIT && rp.layout && !rp.over)
        cad_pm_read();
}

int cad_rawph_open(omk_mod *m, const char *folder, const char *name)
{
    static const char root[] = "C:\\DCIM\\";
    const void *t = 0;
    u32 size = 0, n = 0, i, digits = 0;

    if (!m || !folder || !name || x->cpu() != 0)
        return -1;
    if (rp.state != OMK_RAWPH_NONE && rp.state != OMK_RAWPH_FAILED)
        return -2;
    if (!photo && !api->svc_find(self, OMK_PHOTO_SVC, 2, &t, &size) && size >= sizeof(omk_photo))
        photo = t;
    if (!photo)
        return -3;
    for (i = 0; root[i]; i++)
        rp.path[n++] = root[i];
    rp.folder = 0;
    for (i = 0; folder[i] && i < 8; i++) {
        if (i < 3)
            rp.folder = 10 * rp.folder + (u32)(folder[i] - '0');
        rp.path[n++] = folder[i];
    }
    rp.path[n++] = '\\';
    rp.number = 0;
    for (i = 0; name[i] && i < 12; i++) {
        if (i >= 4 && i < 8 && name[i] >= '0' && name[i] <= '9') {
            rp.number = 10 * rp.number + (u32)(name[i] - '0');
            digits++;
        }
        rp.name[i] = rp.path[n++] = name[i];
    }
    rp.name[i] = rp.path[n] = 0;
    if (i != 12 || digits != 4 || rp.folder < 100 || rp.folder > 999)
        return -1;
    if (cad_raw_studio(1))
        return -2;
    rp.who = m;
    rp.layout = 0;
    rp.said = rp.why = rp.code = rp.want = rp.sent = rp.made = 0;
    rp.over = 0;
    rp.state = OMK_RAWPH_WAIT;
    return 0;
}

u32 cad_rawph_look(omk_mod *m, const caddrv_raw *r)
{
    u32 n;

    if (!m || m != rp.who || !r || rp.over || (rp.state != OMK_RAWPH_HELD && rp.state != OMK_RAWPH_MAKE))
        return 0;
    n = cad_raw_studio_look(r);
    if (n) {
        rp.want = n;
        rp.made = 0;                        /* the picture is written over */
        rp.state = OMK_RAWPH_MAKE;
    }
    return n;
}

int cad_rawph_state(omk_mod *m, caddrv_raw_photo *s)
{
    u32 i, p;

    for (i = 0; i < sizeof(*s); i++)
        ((u8 *)s)[i] = 0;
    if (!m || m != rp.who)
        return -1;
    cad_rawph_service();
    s->state = rp.over ? OMK_RAWPH_END : rp.state;
    s->why = rp.why;
    s->code = rp.code;
    s->load_ms = rp.load_ms;
    s->make_ms = rp.make_ms;
    if (rp.state != OMK_RAWPH_HELD || rp.over || !rp.made)
        return 0;
    s->look = rp.made;                      /* also when no picture is found below (at 0): it would be asked for again for ever */
    p = cad_play_size(rp.handle);
    s->at = cad_buf_address(cad_play_yc(rp.handle));
    if (!p || !s->at)
        return 0;
    s->w = (u16)RD16(p);
    s->h = (u16)RD16(p + 2);
    s->pitch = ROW(s->w);
    p = cad_play_full(rp.handle);
    if (p && RD32(p))
        s->full_at = cad_buf_address(RD32(p) & 0xffff);
    s->full_w = FULL_W;
    s->full_h = FULL_H;
    s->full_pitch = ROW(FULL_W);
    return 0;
}

void cad_rawph_close(omk_mod *m)
{
    if (!m || (m != rp.who && m != self))
        return;
    if (rp.state == OMK_RAWPH_FAILED)
        rp.state = OMK_RAWPH_NONE;
    if (rp.state == OMK_RAWPH_NONE)
        return;
    rp.why = 0;
    if (!rp.over)
        leave();
    cad_rawph_service();
}
