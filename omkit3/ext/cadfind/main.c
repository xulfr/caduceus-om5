/* CADFIND: a detector run on the Live View picture, OM-5 Mark II 1.1 (OMKIT\EXT\CADFIND.OMX). A task of its own takes each new
 * picture on the screen (view.h), has the image engine make the detector's 512 x 384 picture of it (FRONT.DSP, front.h) and run
 * the network (NAME.DSP and .BIN), turns the maps into boxes and follows one (find.h). The subject goes to the autofocus
 * through CADBIRD's service and onto the shooting screen as a frame of the camera's own AF frame layer. Which subject: cadfind.h.
 *
 * Settings: detect = on (default off: nothing runs); subject = BIRD the first choice, before one was made; box = off no
 * frame; test = on without a detector a stand-in box goes round, to see the frame; save = N the first N pictures the
 * detector gets, as SEENn.BMP (0..9); controls = off nothing changed in the camera's own controls (controls.c: the function
 * button, the Super Control Panel); panel = off the Super Control Panel left as it is. NOT camera-tested. */
#include "omk_ext.h"
#include "omk_om5m2.h"
#include "omk_engine.h"
#include "view.h"
#include "find.h"
#include "model.h"
#include "probe.h"
#include "cadbird.h"
#include "controls.h"

#define LOG(level, ...) api->log(self, level, __VA_ARGS__)
#define TICK_MS 250
#define WAIT_MS 200                         /* past the firmware's deadline of 100 ms */
#define PASS_US 33000u                      /* at most 30 passes a second */
#define POLL_MS 5u                          /* between looks for a new picture */
#define REST_MS 60u                         /* between looks when there is nothing to do */
#define KEEP_MS 300u                        /* the autofocus goes on with a box without a new one */
#define BAD_MAX 3u                          /* requests in a row that the engine never started: no more */
#define PASSES_GOOD 10u                     /* passes on pictures after which a detector counts as tried */
#define REPORT_MS 10000u
#define SAVE_MS 5000u
#define TASK_PRIORITY 66u                   /* core's own; its stack comes from the kernel's pool */
#define TASK_STACK 4096u
#define TICKS 0x3fffffffu
#define TRAIL 10u
#define KEY_CHOICE 1
#define KEY_LAST 2                          /* the last one that was not off: a press of the button brings it back */
#define KEY_BUTTONS 3
#define TRIAL "TRIAL.TXT"

#define GUI_GROUP 0xa234f838u               /* 1: the shooting screen's states */
#define APP_SHOOT 0x5100u
#define APP_HALF 0x5101u
#define ID_CAMERA 26u                       /* MODE_CAMERA, the dial */
#define ID_SCENE_NAV 109u                   /* MODE_SCENE_NAVIGATION */
#define FRAMES_MASK 0xa264353cu             /* which kinds of frames are drawn */
#define FRAMES_AF 4u
#define CLUSTER 0xa27515e4u                 /* -> +5: 1 while the camera draws its own AF points through this list */

int find_task_start(const char *name, void (*entry)(void), u32 priority, u32 stack);    /* thunks.s */
void find_sleep(u32 ms);
void find_frames(u32 n, const find_frame *f);
void find_frames_mask(u32 mask);
u32 find_setting_read(u32 id);

static const omk_api *api;
static omk_mod *self;
static const omk_ext_api *x;
static const omk_engine *eng;
static const cadbird_subject *focus;
static omk_store *store;
static model_name models[MODELS];
static u32 model_n, saves;
static int show, test;

/* Core task alone */
static u32 passed;                          /* the crc of the detector TRIAL.TXT says "passed" for */
static omk_engine_prog front, net, probe;
static u32 loaded, told;                    /* the detector in memory (1..), 0 none; the choice a refusal was logged for */
static void *net_memory;                    /* taken once, for the largest detector of the card: effects and photos fill the rest */
static u32 net_room;

/* What the task runs: set by the core task while the task rests */
static find_head head;
static find_layer layers[FIND_LAYERS];
static u32 layer_n;
static u32 *front_par, *net_par, *probe_par;
static u8 *list, *picture, *maps;           /* maps: 0 without a detector */

/* Between the two, both on CPU 0 */
static volatile u32 choice, last_choice;    /* 0 off; the last one that was not */
static volatile u32 go, resting = 1, power = 1;
static volatile u32 lent;                   /* the network's working memory is a photo's (cadfind.h) */
static volatile u32 photos;                 /* the dial is at a mode for photos */
static volatile u32 stop;                   /* the engine did not answer as it should: nothing until the power goes */
static volatile u32 save_ask, save_ready;
enum { CHECK_NONE, CHECK_PROBE, CHECK_ASK, CHECK_LAYERS, CHECK_RIGHT, CHECK_WRONG };
static volatile u32 check;                  /* the network against its file's own answer, once after it is loaded */
static volatile struct {
    u32 pictures, passes, seen, eyes, busy, bad, no_view;
    u32 front_us, net_us, cpu_us, outcome, result;
    s32 top;
    s16 x, y, w, h;
    u32 trail[TRAIL];                       /* a program that did not end as it should: its result's words (tools/nn/routines.py:
                                             * its result, the entry it was in, the chunk of its list; `early` adds seven) */
    u32 layer, wrong_layer;                 /* a check that is wrong: the layers looked at, the first that is wrong (1..) */
} did;

/* The questions to the engine (probe.h). The core task writes each one's name in the log before the task may ask it, so that the
 * log has the last one if the camera goes down in it */
static volatile u32 probe_go, probe_done;   /* the core task: steps allowed; the task: steps answered */
static volatile u32 probe_bad, probe_us;
static u32 probe_words[9];

/* The task */
static front_geom geom;
static find_subject subject;
static s32 eye_x, eye_y;
static int eye_on;                          /* the subject's eye in this pass */
static u32 last_picture, last_pass, drawn, mask_ours, bad_row;

static void frame_clear(void)
{
    u32 m = *(const volatile u8 *)FRAMES_MASK;

    if (drawn && (m & FRAMES_AF))
        find_frames(0, (const find_frame *)&geom);          /* no frames: the address is not read */
    if (mask_ours && (m & FRAMES_AF))
        find_frames_mask(m & ~FRAMES_AF);
    drawn = mask_ours = 0;
}

/* 1 - the camera shows its own AF points in this list now */
static int frame_taken(void)
{
    u32 p = *(const volatile u32 *)CLUSTER;

    return p >= 0x60000000u && p < 0xb0000000u && *(const volatile u8 *)(p + 5) == 1;
}

static void frame_draw(u32 n, const find_frame *f)
{
    u32 m = *(const volatile u8 *)FRAMES_MASK;

    if (!show || *(const volatile u8 *)GUI_GROUP != 1 || frame_taken()) {
        drawn = 0;                          /* the list is the camera's now */
        return;
    }
    if (!(m & FRAMES_AF)) {
        find_frames_mask(m | FRAMES_AF);
        mask_ours = 1;
    }
    find_frames(n, f);
    drawn = 1;
}

static void lose(void)
{
    if (subject.on || drawn) {
        subject.on = 0;
        if (focus)
            focus->clear();
        frame_clear();
    }
}

static void subject_out(int seen)
{
    find_frame f[2];                        /* the subject, its eye */
    cadbird_box b;
    u32 n = eye_on ? 2 : 1, at = n - 1;

    if (!subject.on) {
        if (drawn) {
            if (focus)
                focus->clear();
            frame_clear();
        }
        return;
    }
    if (!seen)
        return;
    f[0] = find_to_frame(&subject.box);
    if (eye_on)
        f[1] = find_eye_frame(&subject.box, eye_x, eye_y);
    did.x = f[0].x, did.y = f[0].y, did.w = f[0].w, did.h = f[0].h;
    if (focus) {
        b.x = f[at].x, b.y = f[at].y, b.w = (u16)f[at].w, b.h = (u16)f[at].h, b.keep_ms = KEEP_MS;
        focus->offer(&b);
    }
    frame_draw(n, f);
}

/* What a program that did not end as it should left where its result goes (tools/nn/routines.py, MARKS): core reads it at the deadline too */
static void trail_keep(const omk_engine_res *r)
{
    u32 i;

    for (i = 0; i < TRAIL; i++)
        did.trail[i] = r->words[i];
}

/* 0 - it ran to its end; 1 - not this time; -1 - never again */
static int engine(const omk_engine_prog *p, const u32 *par, u32 done, volatile u32 *us)
{
    omk_engine_res r;

    if (eng->run(self, p, par, WAIT_MS, &r)) {
        did.busy++;
        return 1;
    }
    if (r.outcome == OMK_ENGINE_OK && r.words[0] == done) {
        *us = r.done_us - r.start_us;
        bad_row = 0;
        return 0;
    }
    did.bad++;
    did.outcome = r.outcome;
    did.result = r.outcome == OMK_ENGINE_OK ? r.words[0] : r.result;
    trail_keep(&r);
    /* A program that ran and did not end as it should is not run again. The firmware resets the engine at its deadline, but
     * the camera's own jobs then stood still: three tries in a row froze it or made it restart (the log of 31 December, D275) */
    if ((r.outcome != OMK_ENGINE_REJECTED && r.outcome != OMK_ENGINE_REFUSED) || ++bad_row >= BAD_MAX) {
        stop = 1;
        return -1;
    }
    return 1;
}

/* One question. The task */
static void probe_run(void)
{
    const probe_step *s;
    omk_engine_res r;
    u32 i;

    if (probe_done >= probe_go)
        return;                             /* its name is not in the log yet */
    s = &probe_at[probe_done];
    probe_fill(picture);
    probe_par[0] = (u32)(uptr)picture;
    probe_par[1] = s->at;
    probe_par[2] = PROBE_SEED;
    if (eng->run(self, &probe, probe_par, WAIT_MS, &r)) {
        did.busy++;
        return;
    }
    if (r.outcome != OMK_ENGINE_OK) {
        did.bad++;
        did.outcome = r.outcome;
        did.result = r.result;
        trail_keep(&r);
        if ((r.outcome != OMK_ENGINE_REJECTED && r.outcome != OMK_ENGINE_REFUSED) || ++bad_row >= BAD_MAX)
            stop = 1;
        return;
    }
    bad_row = 0;
    for (i = 0; i < 9; i++)
        probe_words[i] = r.words[i];
    probe_bad = probe_wrong(s, probe_words, picture);
    probe_us = r.done_us - r.start_us;
    if (probe_bad & s->need) {
        check = CHECK_WRONG;
        stop = 1;
    }
    probe_done++;                           /* last: the core task writes the answer, then allows the next */
}

/* The whole network once on a picture whose answer its file has: whether this camera's engine works it out exactly */
static void self_check(void)
{
    find_check_picture((volatile u32 *)picture, FRONT_W * FRONT_H_, head.check.seed);
    if (engine(&net, net_par, FIND_DONE, &did.net_us))
        return;                             /* the next round asks again, or `stop` */
    did.result = find_check_hash(&head, maps);
    if (did.result == head.check.hash) {
        check = CHECK_RIGHT;
    } else if (layer_n) {
        check = CHECK_LAYERS;
    } else {
        check = CHECK_WRONG;
        stop = 1;
    }
}

/* The check was wrong: the same picture again with the list ended after one layer more each time, until a map is not what it
 * should be. The next log then names the layer, and with it the routine. The task, a layer a round */
static void layer_check(void)
{
    const find_layer *l = &layers[did.layer];
    u32 was[FIND_CUT], us;
    int rc;

    if (did.layer < layer_n) {
        find_check_picture((volatile u32 *)picture, FRONT_W * FRONT_H_, head.check.seed);
        find_layer_cut(l, maps, was, 0);
        rc = engine(&net, net_par, FIND_DONE, (volatile u32 *)&us);
        find_layer_cut(l, maps, was, 1);
        if (rc > 0)
            return;
        did.layer++;
        if (rc < 0 || find_hash(FIND_HASH, maps + l->map, l->lines, l->cols, l->vectors) != l->hash)
            did.wrong_layer = did.layer;
        else if (did.layer < layer_n)
            return;
    }
    check = CHECK_WRONG;
    stop = 1;
}

/* Without a detector: a box going round, a quarter turn of a diamond in 2 s */
static void stand_in(void)
{
    u32 t = api->ms() % 8000u, k = t % 2000u * 60u / 2000u;
    static const signed char way[4][4] = {{0, 1, -1, 0}, {1, 0, 0, -1}, {0, -1, 1, 0}, {-1, 0, 0, 1}};
    const signed char *w = way[t / 2000u];
    s32 a = 60 - (s32)k, b = (s32)k;

    subject.box.x = (256 + 2 * (w[0] * a + w[1] * b)) * 16;
    subject.box.y = (192 + 2 * (w[2] * a + w[3] * b)) * 16;
    subject.box.w = 72 * 16;
    subject.box.h = 54 * 16;
    subject.on = 1;
    subject.lost = 0;
}

/* One picture. 1 - there was a new one */
static int pass(void)
{
    find_box boxes[FIND_BOXES];
    front_geom g;
    u32 now = view_picture(), base, t;
    s32 top;
    int seen;

    if (!now || now == last_picture || ((x->ticks() - last_pass) & TICKS) < PASS_US)
        return 0;
    if (view_geometry(now, &g, &base)) {
        did.no_view++;
        last_picture = now;
        return 0;
    }
    last_picture = now;
    last_pass = x->ticks();
    did.pictures++;
    if (picture) {
        if (!view_same(&g, &geom)) {
            geom.w = 0;
            if (front_build(&g, list, FRONT_H_)) {
                did.no_view++;
                return 0;
            }
            geom = g;
        }
        front_par[2] = base;
        if (engine(&front, front_par, FIND_DONE, &did.front_us))
            return 1;
        if (save_ask && !save_ready) {      /* the core task writes it; the network would write over it */
            save_ready = 1;
            return 1;
        }
    }
    if (!maps) {
        if (test) {
            stand_in();
            subject_out(1);
        }
        return 1;
    }
    if (engine(&net, net_par, FIND_DONE, &did.net_us))
        return 1;
    t = x->ticks();
    seen = find_follow(&subject, boxes, find_boxes(&head, maps, FIND_KEEP, boxes, &top));
    eye_on = seen && find_eye(&head, maps, &subject.box, &eye_x, &eye_y);
    did.eyes += (u32)eye_on;
    did.top = top;
    did.passes++;
    did.seen += seen;
    subject_out(seen);
    did.cpu_us = (x->ticks() - t) & TICKS;
    return 1;
}

/* The dial at a mode for photos: core's list (pictprof.c, still_variant_now). Nothing is known yet of the engine's time and the
 * memory's while a movie is made. Core task */
static int photo_mode(void)
{
    static const u8 cams[] = {3, 4, 5, 6, 34, 59, 76, 77, 89, 90, 99, 100};
    u32 cam = find_setting_read(ID_CAMERA), i;

    if (find_setting_read(ID_SCENE_NAV))
        return 0;
    for (i = 0; i < sizeof(cams); i++)
        if (cam == cams[i])
            return 1;
    return 0;
}

static int shooting(void)
{
    u32 app, keys;

    return x->ui_state(&app, &keys) >= 0 && (app == APP_SHOOT || app == APP_HALF);
}

static void task(void)
{
    for (;;) {
        if (!go || lent || stop || !power || !photos || !shooting()) {
            lose();
            last_picture = 0;
            resting = 1;
            find_sleep(REST_MS);
            continue;
        }
        resting = 0;
        if (!go || lent)                    /* the core task saw it at rest just before */
            continue;
        if (save_ready) {
            find_sleep(REST_MS);
            continue;
        }
        if (check == CHECK_PROBE)
            probe_run();
        else if (check == CHECK_ASK)
            self_check();
        else if (check == CHECK_LAYERS)
            layer_check();
        else
            pass();
        if (subject.on && !test && ((x->ticks() - last_pass) & TICKS) > KEEP_MS * 1000u)
            lose();                         /* no pictures: a photo is being taken */
        find_sleep(POLL_MS);
    }
}

/* From here: the core task */
static void file_name(char *out, const char *name, const char *ext)
{
    u32 i, k;

    for (i = 0; name[i] && i < 8; i++)
        out[i] = name[i];
    for (k = 0; k < 5; k++)
        out[i + k] = ext[k];
}

static const char *net_load(const model_name *m)
{
    char name[13];
    omk_file *f;
    const char *why = 0;
    u8 top[FIND_HEAD_BYTES];
    u32 i;
    int rc;

    file_name(name, m->file, ".BIN");
    f = api->file_open(self, name, "r");
    if (!f)
        return "no file";
    if (api->file_read(f, top, sizeof(top)) != sizeof(top)) {
        why = "a file too short";
    } else {
        for (i = 0; i < sizeof(head); i++)
            ((u8 *)&head)[i] = top[i];
        why = find_head_bad(&head, FRONT_W, FRONT_H_);
    }
    if (!why && (!net_memory || head.memory > net_room))
        why = "no memory";
    if (!why && api->file_read(f, net_memory, head.blob) != head.blob)
        why = "a file too short";
    layer_n = 0;
    if (!why && find_tag(head.layers_magic, "LAY1") && head.layers <= FIND_LAYERS &&
        api->file_read(f, layers, head.layers * sizeof(layers[0])) == head.layers * sizeof(layers[0]))
        for (layer_n = head.layers, i = 0; i < head.layers; i++)
            if (!find_layer_good(&head, &layers[i]))
                layer_n = 0;
    did.layer = did.wrong_layer = 0;
    api->file_close(f);
    if (!why && model_crc((const volatile u32 *)net_memory, head.blob / 4) != head.crc)
        why = "a damaged file";
    if (!why) {
        file_name(name, m->file, ".DSP");
        rc = eng->load(self, name, 8, TRAIL * 4u, &net);
        if (rc) {
            LOG(OMK_LOG_WARN, "%s: %d", name, rc);
            why = "its program does not load";
        }
    }
    if (why)
        return why;
    maps = (u8 *)net_memory;
    picture = maps + head.picture;
    net_par[0] = (u32)(uptr)net_memory;
    net_par[1] = 0;
    front_par[3] = (u32)(uptr)picture;
    check = !find_has_check(&head) ? CHECK_NONE : probe.block && passed != head.crc ? CHECK_PROBE : CHECK_ASK;
    probe_go = probe_done = 0;
    return 0;
}

/* TRIAL.TXT: whether a detector has passed its check and its first pictures on this camera. The line is on the card before its program runs the
 * first time, so that a start after a freeze or a restart in it finds "trying" and leaves the subject off (D275) */

/* 0; -1 the card is busy: ask again. A card that takes no files (its lock) is no reason to wait */
static int trial_write(const char *word, u32 crc)
{
    char line[TRIAL_BYTES];
    omk_file *f;
    u32 n = 0;

    if (api->card_busy())
        return -1;
    trial_line(line, word, crc);
    f = api->file_open(self, TRIAL, "w");
    if (f) {
        n = api->file_write(f, line, sizeof(line));
        api->file_close(f);
    }
    if (n != sizeof(line))
        LOG(OMK_LOG_WARN, TRIAL " not written");
    return 0;
}

/* 1 - the run before ended while a detector was tried */
static int trial_read(void)
{
    char line[TRIAL_BYTES];
    omk_file *f = api->file_open(self, TRIAL, "r");
    u32 n;

    if (!f)
        return 0;
    n = api->file_read(f, line, sizeof(line));
    api->file_close(f);
    if (n != sizeof(line))
        return 0;
    if (trial_is(line, "passed", &passed))
        return 0;
    return trial_is(line, "trying", 0);
}

/* The check's result to the file, when the card is free. Core task */
static void trial_step(void)
{
    if (check == CHECK_RIGHT && !stop && did.passes >= PASSES_GOOD && passed != head.crc && !trial_write("passed", head.crc))
        passed = head.crc;
    else if (stop && passed && !trial_write("trying", head.crc))       /* it passed before, and failed now */
        passed = 0;
}

/* 0 - the last detector's program is given back; -7 not yet */
static int net_drop(void)
{
    check = CHECK_NONE;
    eye_on = 0;
    maps = 0;
    picture = 0;
    if (net.block && eng->free(self, net.block))
        return -7;
    net.block = 0;
    loaded = 0;
    return 0;
}

static void change(void)
{
    const char *why;
    u32 want = choice;

    go = 0;
    if (!resting || (want && api->card_busy()) || net_drop())
        return;                             /* the next step asks again */
    if (want) {
        why = net_load(&models[want - 1]);
        if (why) {
            LOG(OMK_LOG_WARN, "%s: %s: not used", models[want - 1].file, why);
            told = want;
            net_drop();
        } else if (check != CHECK_NONE && passed != head.crc && trial_write("trying", head.crc)) {
            net_drop();
            return;                         /* the card is busy: the next step asks again */
        } else {
            loaded = want;
            LOG(OMK_LOG_INFO, "looking for %s%s: %u KB, %u maps, the program's estimate %u us", models[want - 1].label,
                find_has_eyes(&head) ? " and their eyes" : "", head.memory >> 10, (u32)head.heads, net.est_us);
        }
    }
    if (!picture && !model_n && saves && net_memory) {      /* without a detector: the pictures alone */
        picture = net_memory;
        front_par[3] = (u32)(uptr)picture;
    }
    go = maps || test || picture;
}

static void save(void)
{
    static const u32 size = FRONT_W * FRONT_H_ * 4u;
    static u32 n;
    static u32 bmp[17] = {0, 0, 0, 0, 40, FRONT_W, 0u - FRONT_H_, 0x200001, 3, 0, 0, 0, 0, 0, 0xff, 0xff00, 0xff0000};
    char name[10] = "SEEN0.BMP";
    omk_file *f;

    name[4] = (char)('0' + n);
    bmp[0] = 0x4d420000u;                   /* two bytes to skip, then "BM" */
    bmp[1] = 66 + size;
    bmp[3] = 66;
    f = api->file_open(self, name, "w");
    if (f) {
        api->file_write(f, (const u8 *)bmp + 2, 66);
        api->file_write(f, picture, size);
        api->file_close(f);
        LOG(OMK_LOG_INFO, "%s: %u x %u at %u, %u of the picture to %u x %u", name, geom.w, geom.h, geom.to_x, geom.to_y,
            geom.to_w, geom.to_h);
        n++;
    }
    saves--;
}

/* The answers to the log, and the next question allowed. Core task */
static void probe_step_log(void)
{
    static u32 told_done;
    const probe_step *s;
    u32 i;

    if (check != CHECK_PROBE && told_done >= probe_done)
        return;
    if (!probe_go)
        told_done = 0;
    if (told_done < probe_done) {
        s = &probe_at[told_done++];
        LOG(probe_bad & s->need ? OMK_LOG_ERROR : probe_bad ? OMK_LOG_WARN : OMK_LOG_INFO, "engine test %u, %s: %s (%x), %u us", told_done,
            s->name, !probe_bad ? "right" : probe_bad & s->need ? "WRONG" : "partly wrong", probe_bad, probe_us);
        for (i = 0; i < 9; i++)
            if (probe_bad >> i & 1)
                LOG(OMK_LOG_WARN, "word %u: %x, not %x", i, probe_words[i], s->word[i]);
        if (!stop && told_done == PROBE_STEPS) {
            LOG(OMK_LOG_INFO, "engine tests done: the network is asked");
            check = CHECK_ASK;
        }
    }
    if (check == CHECK_PROBE && !stop && go && probe_go == probe_done && probe_go < PROBE_STEPS) {
        LOG(OMK_LOG_INFO, "engine test %u of %u, %s: asked", probe_go + 1, PROBE_STEPS, probe_at[probe_go].name);
        probe_go++;
    }
}

static const char *layer_name(u32 i)
{
    static char name[5];
    u32 k;

    for (k = 0; k < 4; k++)
        name[k] = layers[i].name[k];
    return name;
}

static void report(u32 now)
{
    static u32 last, pictures, passes, seen, eyes, ends, checked;
    u32 ms = now - last, p = did.passes - passes;

    if (stop && !ends) {
        ends = 1;
        if (did.bad)
            LOG(OMK_LOG_ERROR, "its words: %x; entry %x, chunk %u; %x %x %x %x %x; %x %x", did.trail[0], did.trail[1], did.trail[2],
                did.trail[3], did.trail[4], did.trail[5], did.trail[6], did.trail[7], did.trail[8], did.trail[9]);
        if (did.wrong_layer)
            LOG(OMK_LOG_ERROR, "the first wrong layer: %u of %u, %s", did.wrong_layer, layer_n, layer_name(did.wrong_layer - 1));
        else if (did.layer)
            LOG(OMK_LOG_ERROR, "each of %u layers right by itself", did.layer);
        if (check == CHECK_WRONG && probe_go && probe_done < PROBE_STEPS)
            LOG(OMK_LOG_ERROR, "an engine test is wrong: nothing until the next start");
        else if (check == CHECK_WRONG)
            LOG(OMK_LOG_ERROR, "engine check WRONG: %x, not %x: nothing until the next start", did.result, head.check.hash);
        else if (did.outcome == OMK_ENGINE_OK && did.result == FIND_EARLY)
            LOG(OMK_LOG_ERROR, "the network's list was not there after the first load: nothing until the next start");
        else
            LOG(OMK_LOG_ERROR, "the engine's outcome %u, result %x: nothing until the next start", did.outcome, did.result);
    }
    if (check != checked) {
        checked = check;
        if (check == CHECK_RIGHT)
            LOG(OMK_LOG_INFO, "engine check right, the network in %u us", did.net_us);
    }
    if (ms < REPORT_MS)
        return;
    if (did.pictures != pictures)
        LOG(OMK_LOG_INFO, "%u passes in %u ms (%u pictures), seen in %u, its eye in %u; best score %d/65536; at %d,%d %dx%d; engine %u + %u us, "
            "the rest %u us; busy %u, failed %u, no picture %u", p, ms, did.pictures - pictures, did.seen - seen, did.eyes - eyes, did.top,
            (int)did.x, (int)did.y, (int)did.w, (int)did.h, did.front_us, did.net_us, did.cpu_us, did.busy, did.bad, did.no_view);
    last = now;
    pictures = did.pictures;
    passes = did.passes;
    seen = did.seen;
    eyes = did.eyes;
}

static u32 stored, stored_last, stored_buttons;     /* what the store holds */

static void keep(void)
{
    u32 b = controls_buttons();

    if (choice != stored) {
        stored = choice;
        api->store_set(store, KEY_CHOICE, stored ? models[stored - 1].file : "-", stored ? 9 : 2, OMK_STORE_PERSIST);
    }
    if (last_choice != stored_last) {
        stored_last = last_choice;
        api->store_set(store, KEY_LAST, models[stored_last - 1].file, 9, OMK_STORE_PERSIST);
    }
    if (b != stored_buttons) {
        stored_buttons = b;
        api->store_set(store, KEY_BUTTONS, &b, sizeof(b), OMK_STORE_PERSIST);
    }
}

/* The memory of the largest detector of the card. 0 - its heads are read and it is there */
static int net_reserve(void)
{
    char name[13];
    find_head h;
    omk_file *f;
    u32 i;

    net_room = model_n ? 0 : FRONT_W * FRONT_H_ * 4u;
    for (i = 0; i < model_n; i++) {
        file_name(name, models[i].file, ".BIN");
        f = api->file_open(self, name, "r");
        if (!f)
            continue;
        if (api->file_read(f, &h, sizeof(h)) == sizeof(h) && !find_head_bad(&h, FRONT_W, FRONT_H_) && h.memory > net_room)
            net_room = h.memory;
        api->file_close(f);
    }
    if (net_room && !(net_memory = eng->large(self, net_room)))
        return -1;
    return 0;
}

static void tick(void *ctx)
{
    static u32 last_save;
    u32 now = api->ms();

    (void)ctx;
    if (store)
        keep();
    controls_tick(now);
    photos = photo_mode();
    if (!stop && !lent && (choice != loaded || !go) && choice != told)
        change();
    if (save_ready && !api->card_busy()) {
        save();
        last_save = now;
        save_ask = save_ready = 0;
    } else if (saves && !save_ask && now - last_save > SAVE_MS) {
        save_ask = 1;
    }
    if (net_memory && !stop && !eng->good(self, net_memory)) {
        stop = 1;
        LOG(OMK_LOG_ERROR, "somebody else writes in the detector's memory");
    }
    trial_step();
    probe_step_log();
    report(now);
}

static void on_power(u32 event, void *ctx)
{
    (void)ctx;
    power = event == OMK_POWER_RESUME || event == OMK_POWER_WAKE;
}

u32 find_choice(void)
{
    return choice;
}

u32 find_last(void)
{
    return last_choice;
}

void find_choose(u32 c)
{
    told = 0;
    if (c)
        last_choice = c;
    choice = c;
}

static u32 svc_count(void)
{
    return model_n;
}

static const char *svc_name(u32 c)
{
    return !c ? "Off" : c <= model_n ? models[c - 1].label : 0;
}

static u32 svc_get(void)
{
    return choice;
}

static int svc_set(u32 c)
{
    if (c > model_n)
        return -1;
    find_choose(c);
    return 0;
}

/* The end of the memory: the network's picture and maps, made again in every pass, whichever detector is in front of them */
static int svc_lend(void **p)
{
    if (!net_memory || net_room < CADFIND_LEND || stop)     /* stop: the engine may still have it, or somebody else */
        return -1;
    if (!resting || save_ready || lent)
        return 1;
    lent = 1;
    *p = (u8 *)net_memory + net_room - CADFIND_LEND;
    return 0;
}

static void svc_give_back(void)
{
    lent = 0;
}

static const cadfind_subject table = {CADFIND_SVC_VERSION, sizeof(cadfind_subject), svc_count, svc_name, svc_get, svc_set,
                                      svc_lend, svc_give_back};

static void find_models(void)
{
    char names[MODELS][13], kept[9];
    u32 n = api->file_list(self, "*.BIN", names, MODELS), i;

    for (i = 0; i < n && i < MODELS; i++)
        model_n += !model_label(names[i], &models[model_n]);
    if (store && api->store_get(store, KEY_CHOICE, kept, sizeof(kept)) > 0) {
        kept[8] = 0;
        choice = model_find(models, model_n, kept);
    } else {
        choice = model_find(models, model_n, api->cfg_str(self, "subject", "BIRD"));
    }
    if (store && api->store_get(store, KEY_LAST, kept, sizeof(kept)) > 0) {
        kept[8] = 0;
        last_choice = model_find(models, model_n, kept);
    }
    if (store && api->store_get(store, KEY_BUTTONS, &stored_buttons, sizeof(stored_buttons)) != sizeof(stored_buttons))
        stored_buttons = 0;
    stored = choice;
    stored_last = last_choice;
    if (choice)
        last_choice = choice;
    if (trial_read() && choice) {
        choice = 0;                         /* the button or the panel tries it again */
        LOG(OMK_LOG_WARN, "the run before ended while %s was tried: off now", models[last_choice - 1].file);
    }
}

int ext_init(const omk_api *a, omk_mod *m, const omk_ext_api *t)
{
    const void *p = 0;
    int rc;

    if (!a || !t || a->version < 25 || a->size < sizeof(*a) || t->version < OM5M2_EXT_LEVEL || t->size < sizeof(*t))
        return 1;
    api = a;
    self = m;
    x = t;
    OMK_MODULE_KIND(api, self);
    if (!api->cfg_bool(self, "detect", 0)) {
        LOG(OMK_LOG_INFO, "detect = off: nothing runs");
        return 0;
    }
    show = api->cfg_bool(self, "box", 1);
    test = api->cfg_bool(self, "test", 0);
    saves = (u32)api->cfg_int(self, "save", 0);
    saves = saves > 9 ? 0 : saves;
    store = api->store_open(self, 64);
    find_models();
    if (model_n || saves) {
        if (api->svc_find(self, OMK_ENGINE_SVC, OMK_ENGINE_VERSION, &p, 0) || !p) {
            LOG(OMK_LOG_WARN, "core has no engine service: nothing runs");
            return 0;
        }
        eng = (const omk_engine *)p;
        rc = eng->load(self, "FRONT.DSP", FRONT_PAR_WORDS * 4u, TRAIL * 4u, &front);
        if (rc) {
            LOG(OMK_LOG_WARN, "FRONT.DSP: not loaded (%d): nothing runs", rc);
            return 0;
        }
        rc = eng->load(self, "PROBE.DSP", PROBE_PAR_WORDS * 4u, 64, &probe);
        if (rc)
            LOG(OMK_LOG_WARN, "PROBE.DSP: not loaded (%d): the engine is not tested first", rc);
        probe_par = (u32 *)eng->memory(self, 64);
        list = (u8 *)eng->memory(self, FRONT_BYTES);
        front_par = (u32 *)eng->memory(self, 64);
        net_par = (u32 *)eng->memory(self, 64);
        if (!list || !front_par || !net_par || !probe_par)
            return 2;
        if (net_reserve())
            LOG(OMK_LOG_WARN, "no memory for a detector: %u bytes", net_room);
        front_par[0] = (u32)(uptr)list;
        front_par[1] = 0;
    } else if (!test) {
        LOG(OMK_LOG_INFO, "no detector on the card: nothing runs");
        return 0;
    }
    p = 0;
    if (!api->svc_find(self, CADBIRD_SVC, CADBIRD_SVC_VERSION, &p, 0))
        focus = (const cadbird_subject *)p;
    if (api->on_power(self, on_power, 0) || api->every(self, TICK_MS, tick, 0) ||
        api->svc_offer(self, CADFIND_SVC, CADFIND_SVC_VERSION, &table, sizeof(table)))
        return 3;
    rc = find_task_start("CADFIND", task, TASK_PRIORITY, TASK_STACK);
    if (rc < 1) {
        LOG(OMK_LOG_WARN, "no task (%d): nothing runs", rc);
        return 0;
    }
    LOG(OMK_LOG_INFO, "%u detectors, %s chosen; autofocus %s, frame %s", model_n, svc_name(choice), focus ? "steered" : "not steered",
        show ? "drawn" : "not drawn");
    if (model_n && api->cfg_bool(self, "controls", 1) &&
        !controls_start(api, self, x, eng, models, model_n, stored_buttons, api->cfg_bool(self, "panel", 1)))
        LOG(OMK_LOG_INFO, "in the camera's own controls: the button function Subject Detection%s",
            api->cfg_bool(self, "panel", 1) ? " and the Super Control Panel" : "");
    return 0;
}
