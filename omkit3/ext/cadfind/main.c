/* CADFIND: a detector run on the Live View picture, OM-5 Mark II 1.1 (OMKIT\EXT\CADFIND.OMX). A task of its own takes each new
 * picture on the screen (view.h), has the image engine make the detector's 512 x 384 picture of it (FRONT.DSP, front.h) and run
 * the network (NAME.DSP and .BIN), turns the maps into boxes and follows one (find.h). The subject goes to the autofocus
 * through CADBIRD's service and onto the shooting screen as a frame of the camera's own AF frame layer. Which subject: cadfind.h.
 *
 * Settings: detect = on (default off: nothing runs); subject = BIRD the first choice, before one was made; box = off no
 * frame; test = on without a detector a stand-in box goes round, to see the frames; save = N the first N pictures the
 * detector gets, as SEENn.BMP (0..9); controls = off nothing changed in the camera's own controls (controls.c: the function
 * buttons, the Super Control Panel); panel = off the Super Control Panel left as it is. NOT camera-tested. */
#include "omk_ext.h"
#include "omk_om5m2.h"
#include "omk_engine.h"
#include "view.h"
#include "find.h"
#define FRAMES (FIND_BOXES + 1u)            /* the subject, its eye, the others (the subject is none) */
#include "frames.h"
#include "label.h"
#include "marks.h"
#include "model.h"
#include "probe.h"
#include "cadbird.h"
#include "controls.h"

#define LOG(level, ...) api->log(self, level, __VA_ARGS__)
#define TICK_MS 250
#define WAIT_MS 1000000u                    /* as long as core can wait: the firmware answers every request. Ours stands behind the
                                             * camera's own jobs, which may take 4 s each; its 100 ms count from its start */
#define PASS_US 33000u                      /* at most 30 passes a second */
#define POLL_MS 5u                          /* between looks for a new picture */
#define REST_MS 60u                         /* between looks when there is nothing to do */
#define KEEP_MS 300u                        /* the autofocus goes on with a box without a new one */
#define HELD_MS 1000u                       /* the same while it is at work: a bird behind a branch is not the background */
#define PART_PASSES 10u                     /* an eye or a head stays so long without a new one: no going to the body and back */
#define EYE_PASSES 3u                       /* but an eye gives way to a head after the last that shows it and two without */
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
#define KEY_ENDED 4
#define TRIAL "TRIAL.TXT"

#define AF_POINT 0xa2751110u                /* the AF point in force: its kind, 0 the photographer's own; +0x10 x, +0x14 y, 640 x 480 */
#define FRAMES_LIST 0xa264354au             /* the frames to be drawn, as find_frames gave them, and their number */
#define FRAMES_N 0xa2643912u
#define FRAMES_DRAW 0x60cc24b0u             /* where the display's task draws them */
#define FRAMES_ERASE 0x60cc1e28u           /* and takes away those drawn last on the same surface, in colour 0 */
#define POINTS_CALL 0x606ddbdau              /* where the camera gives it its own AF points */
#define POINTS_AWAY 0x606dd655u              /* and takes them away */
#define FRAME_BYTES 12u                     /* one, ready to draw; +9 its colour, of the camera's own eight: */
#define FRAME_COLOUR 9u
#define GREY 3u
#define WHITE 4u
#define GUI_GROUP 0xa234f838u               /* 1: the shooting screen's states */
#define APP_SHOOT 0x5100u
#define APP_HALF 0x5101u
#define APP_SELECT 0x5922u                  /* the subject selection button is down (the camera's own for Face Selection) */
#define APP_MENUS 0x57u                     /* 0x57xx: the menus and the Super Control Panel */
#define PLANE_ROW 448                       /* the AF frames' surface: bytes a row, rows, and the part in use */
#define PLANE_ROWS 240
#define PLANE_W 0x621b8790u
#define PLANE_H 0x621b8792u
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
void find_draw_frame(u32 surface, u8 *record);
u32 find_surface(u32 surface);
void find_tramp_draw(void);
void find_tramp_points(void);
void find_tramp_away(void);
void find_tramp_erase(void);

static const omk_api *api;
static omk_mod *self;
static const omk_ext_api *x;
static const omk_engine *eng;
static const cadbird_subject *focus;
static const om5m2_crop *crop;
static omk_store *store;
static model_name models[MODELS];
static u32 model_n, saves;
static int show, test;

/* Core task alone */
static model_trial trial;                   /* as TRIAL.TXT has it */
static u32 trial_from;                      /* the passes before the detector in memory */
static u32 ended;                           /* the number of the last trial that a power-off ended, in the store */
static omk_engine_prog front, net, probe;
static u32 worked;                          /* the detector in memory has passed on this camera, in this run or before */
static u32 loaded, told;                    /* the detector in memory (1..), 0 none; the choice a refusal was logged for */
static void *net_memory;                    /* taken once, for the largest detector of the card: effects and photos fill the rest */
static u32 net_room;

/* What the task runs: set by the core task while the task rests */
static find_head head;
static find_layer layers[FIND_LAYERS];
static u32 layer_n;
static u32 *front_par, *net_par, *probe_par;
static u8 *list, *zoom_list, *picture, *maps;   /* maps: 0 without a detector */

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
    u32 pictures, passes, seen, eyes, beaks, zooms, held, far, others, busy, bad, no_view;
    u32 front_us, net_us, cpu_us, outcome, result;
    u32 longest_us;                         /* our longest run since the last report */
    u32 queue_us;                           /* the longest a request stood behind the camera's own jobs, since the last report */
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
static find_zoom zoom;                      /* all_w 0: no closer look at a picture of this shape */
static find_pool pool;
static find_subject subject;
static s32 eye_x, eye_y;
static u32 eye_on;                          /* the subject's eye: passes it still stands for, 0 none */
static find_box beak;
static u32 beak_on;                         /* its head, the same way: aimed at when there is no eye */
static find_heads heads;                    /* the others' */
static s32 point_x = 256 * 16, point_y = 192 * 16;      /* where the photographer points, in the detector's picture */
static int held;                            /* the camera focuses now, or the shutter button is half down */
static int close_up;                        /* the last pass was a closer look */
static volatile frames_shared *shown;       /* what we last gave the display's task, and in which colours (arena: past the cache) */
static find_frame next[FRAMES];             /* the same, being made */
static u8 next_colour[FRAMES];
static volatile u32 lock_shown;             /* the frames on the screen are a locked subject's */
#define ASKS 16u                            /* what the selection button did (SELECT_*), and the arrow pad: the task takes */
static volatile struct {
    u32 in, out;
    u8 what[ASKS];
} asks[2];                                  /* one for each task that puts: the GUI's, the keys' */
static u32 lock_waits, was_locked;          /* the button is down and there is nothing yet to lock; it was locked before */
static u32 paused;                          /* no pictures: the frames are away, a locked subject stays */
static u32 last_picture, last_pass, drawn, mask_ours, bad_row;

static void frame_clear(void)
{
    u32 m = *(const volatile u8 *)FRAMES_MASK;

    shown->on = 0;
    if (drawn && (m & FRAMES_AF))
        find_frames(0, (const find_frame *)&geom);          /* no frames: the address is not read */
    if (mask_ours && (m & FRAMES_AF))
        find_frames_mask(m & ~FRAMES_AF);
    drawn = mask_ours = lock_shown = 0;
}

/* 1 - the camera shows its own AF points in this list now */
static int frame_taken(void)
{
    u32 p = *(const volatile u32 *)CLUSTER;

    return p >= 0x60000000u && p < 0xb0000000u && *(const volatile u8 *)(p + 5) == 1;
}

/* What we drew straight into a surface beside its frames. The camera does not clear a surface: it draws the last frames again in
 * colour 0, and we do the same with ours just before (find_erase). The display's task alone */
typedef struct {
    u32 plane;
    u16 w, h;                               /* its part in use */
    u16 x, y, fw, fh;                       /* the frame with marks at its corners; fw 0 none */
    u16 word, word_x, word_y;               /* "Lock" is over a frame here */
} beside;
static beside drew[4];                      /* two surfaces take turns, on either screen */

static void draw_beside(const beside *d, u8 marks, u8 word, u8 edge)
{
    if (d->fw)
        marks_draw((u8 *)d->plane, PLANE_ROW, d->w, d->h, d->x, d->y, d->fw, d->fh, marks);
    if (d->word)
        label_draw((u8 *)d->plane, PLANE_ROW, d->w, d->h, d->word_x, d->word_y, word, edge);
}

/* The corner marks of the subject's frame, and "Lock" over it, or over the highest of the camera's own points, in their colour */
static void draw_more(u32 surface, u32 n, const u8 *records, int marks, int lock, int ours)
{
    static u32 turn;
    const u16 *f = (const u16 *)records, *r;
    u32 plane = find_surface(surface), i, w = *(const volatile u16 *)PLANE_W, h = *(const volatile u16 *)PLANE_H;
    beside *d;
    u8 c;

    if (!plane)
        return;
    for (i = 0; i < 4 && drew[i].plane != plane; i++)
        ;
    d = &drew[i < 4 ? i : turn++ % 4];
    d->plane = plane;
    d->w = (u16)(w && w < PLANE_ROW ? w : PLANE_ROW);
    d->h = (u16)(h && h < PLANE_ROWS ? h : PLANE_ROWS);
    for (i = 1; i < n && !ours; i++) {
        r = (const u16 *)(records + i * FRAME_BYTES);
        if (r[1] < f[1])
            f = r;
    }
    d->x = d->word_x = f[0], d->y = d->word_y = f[1];
    d->fw = marks ? f[2] : 0, d->fh = f[3];
    d->word = (u16)lock;
    if (marks)
        d->word_y = f[1] > MARKS_THICK ? f[1] - MARKS_THICK : 0;
    c = ((const u8 *)f)[FRAME_COLOUR];
    draw_beside(d, c, c, LABEL_BLACK);
}

/* Just before the camera takes away the frames it drew last on this surface */
void find_erase(u32 surface)
{
    u32 plane = find_surface(surface), i;

    for (i = 0; i < 4; i++)
        if (plane && drew[i].plane == plane) {
            draw_beside(&drew[i], 0, 0, 0);
            drew[i].plane = 0;
        }
}

/* In place of the display's own call that draws the AF frames, all green: ours in their colours. The display's task, on our
 * CPU. A list that is not one of ours is the camera's and stays as it is */
void find_draw_list(u32 surface, u32 n, u8 *records)
{
    const volatile frames_set *ours;
    u32 i;
    int marks, lock;

    n &= 0xffffu;
    ours = *(const volatile u16 *)FRAMES_N == n ? frames_of(shown, (const volatile find_frame *)FRAMES_LIST, n) : 0;
    for (i = 0; i < n; i++, records += FRAME_BYTES) {
        if (ours && i < ours->n)
            records[FRAME_COLOUR] = (u8)ours->colour[i];
        find_draw_frame(surface, records);
    }
    marks = ours && ours->marks;
    lock = lock_shown && (ours || (focus && focus->running()));     /* over the camera's own points: only while it focuses on ours */
    if (n && (marks || lock))
        draw_more(surface, n, records - n * FRAME_BYTES, marks, lock, ours != 0);
}

/* In place of the camera's two calls that give the display its own AF points, n 0 to take them away: while the autofocus has our
 * subject, its frames stay and one point is green. The focus task, or a timer's; any CPU */
void find_points(u32 n, const find_frame *f)
{
    find_frame all[FRAMES + 1];

    n &= 0xffffu;
    if (!frames_points(shown, n, f)) {
        find_frames(n, f);
        return;
    }
    n = frames_list(shown, all);
    find_frames(n, all);
}

/* next, n of them. holds: the autofocus was given the place x, y for the subject, which is the first */
static void frame_draw(u32 n, int holds, s32 x, s32 y)
{
    u32 m = *(const volatile u8 *)FRAMES_MASK;
    find_frame all[FRAMES + 1];

    if (!show || *(const volatile u8 *)GUI_GROUP != 1 || (!holds && frame_taken())) {
        drawn = shown->on = 0;              /* the list is the camera's now */
        return;
    }
    if (!(m & FRAMES_AF)) {
        find_frames_mask(m | FRAMES_AF);
        mask_ours = 1;
    }
    frames_put(shown, n, next, next_colour, holds, holds, x, y);   /* before the list: the display's task may draw at once */
    n = frames_list(shown, all);
    find_frames(n, all);
    drawn = 1;
}

/* No frames and nothing for the autofocus. A locked subject is looked for again after a pause, unless it is let go */
static void lose(int let_go)
{
    if (let_go) {
        subject.locked = lock_waits = paused = 0;
        asks[0].out = asks[0].in, asks[1].out = asks[1].in;
    }
    if (drawn || (subject.on && !paused)) {
        find_pause(&subject);
        eye_on = beak_on = 0;
        if (focus)
            focus->clear();
        frame_clear();
    }
    paused = !let_go;
}

/* What the subject selection button did since the last pass, as on the OM-3: a press locks the subject, a dial turned while it
 * is down goes to the next one, a press on a locked one lets it go; the arrow pad goes from one to the next while one is
 * locked, and OK lets it go. 1 - another subject, or another state of its lock */
static int select_step(void)
{
    u32 on = subject.on, locked = subject.locked, k = 0, what;
    const find_box *b;
    int other = 0;

    while (k < 2) {
        if (asks[k].out == asks[k].in) {
            k++;
            continue;
        }
        what = asks[k].what[asks[k].out % ASKS];
        asks[k].out++;
        if (k && !subject.locked)           /* let go between the key and here */
            continue;
        switch (what) {
        case SELECT_DOWN:
            was_locked = subject.locked;
            lock_waits = 1;
            break;
        case SELECT_UP:                     /* without a dial */
            if (was_locked)
                subject.locked = 0;
            break;
        case SELECT_NEXT:
        case SELECT_BACK:
            other |= find_step(&subject, point_x, point_y, what == SELECT_NEXT, 0);
            break;
        case SELECT_UPWARD:
        case SELECT_DOWNWARD:
            other |= find_step(&subject, point_x, point_y, what == SELECT_DOWNWARD, 1);
            break;
        case SELECT_FREE:
            subject.locked = 0;
            break;
        case SELECT_END:                    /* always last. A press between two passes locks too */
            if (lock_waits && !was_locked)
                find_lock(&subject, point_x, point_y);
            lock_waits = 0;
            break;
        }
    }
    if (lock_waits && !was_locked && find_lock(&subject, point_x, point_y))
        lock_waits = 0;                     /* once: one that is lost is not followed by another while the button is down */
    if (other || !on) {
        eye_on = beak_on = 0;
        b = subject.on ? find_known_head(&heads, &subject.box) : 0;
        if (b) {
            beak = *b;
            beak_on = PART_PASSES;
        }
    }
    return other || subject.on != on || subject.locked != locked;
}

static void ask(u32 k, u32 what)
{
    u32 in = asks[k].in;

    if (in - asks[k].out < ASKS) {
        asks[k].what[in % ASKS] = (u8)what;
        asks[k].in = in + 1;
    }
}

/* From controls.c: in the GUI task, and in that of the keys' events */
void find_select(u32 what)
{
    ask(0, what);
}

void find_select_key(u32 what)
{
    ask(1, what);
}

int find_locked(void)
{
    return subject.locked != 0;
}

static void frame_put(u32 *n, find_frame f, u32 c)
{
    next[*n] = f;
    next_colour[(*n)++] = (u8)c;
}

/* The OM-3's scheme: a subject's frame is its head's, or its eye's without a head, and the body's only without either. White the
 * one the camera focuses on, with marks at its corners, and its eye; grey the others, and one out of the autofocus's reach. They stay while the camera focuses on a white one, and one small green
 * frame more is where it is in focus (frames.h) */
static void subject_out(int seen)
{
    find_frame f, e, aim;
    find_box a, r;
    cadbird_box b;
    u32 n = 0, i, c = WHITE;
    int holds = 0, eye = eye_on && (eye_on + EYE_PASSES > PART_PASSES || !beak_on);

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
    lock_shown = subject.locked;
    f = find_to_frame(&subject.box);
    e = find_eye_frame(&subject.box, eye_x, eye_y);
    aim = eye ? e : beak_on ? find_to_frame(&beak) : f;
    did.x = f.x, did.y = f.y, did.w = f.w, did.h = f.h;
    if (focus) {
        a.x = f.x, a.y = f.y, a.w = f.w, a.h = f.h;
        r.x = aim.x, r.y = aim.y;
        if (find_reach(&a, CADBIRD_X0, CADBIRD_X1, CADBIRD_Y0, CADBIRD_Y1, &r.x, &r.y)) {
            b.x = (s16)r.x, b.y = (s16)r.y, b.w = (u16)aim.w, b.h = (u16)aim.h, b.keep_ms = held ? HELD_MS : KEEP_MS;
            focus->offer(&b);
            holds = 1;
        } else {
            focus->clear();
            c = GREY;
            did.far++;
        }
    }
    frame_put(&n, beak_on ? find_to_frame(&beak) : aim, c);
    if (beak_on && eye)
        frame_put(&n, e, c);
    for (i = 0; i < subject.others && n < FRAMES; i++)
        frame_put(&n, find_to_frame(heads.of[i].on ? &heads.of[i].head : &subject.other[i]), GREY);
    did.others += subject.others;
    frame_draw(n, holds, holds ? r.x : 0, holds ? r.y : 0);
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
    if (r.start_us > did.queue_us)
        did.queue_us = r.start_us;
    if (r.outcome == OMK_ENGINE_OK && r.words[0] == done) {
        *us = r.done_us - r.start_us;
        did.longest_us = *us > did.longest_us ? *us : did.longest_us;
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

static int wanted(void);

/* The network, as engine(). The camera's own jobs take the engine in turn with ours, and every Live View picture waits for one
 * of them: so each piece of the network is a run of its own, and what waits goes between two (D360). `end`: no piece that begins
 * after this place in the list. A photo, or the memory asked for, ends it between two pieces */
static int net_run(u32 end)
{
    u32 k, us = 0, sum = 0;
    int rc;

    for (k = 0; k < find_runs(&head) && find_run_at(&head, k) <= end; k++) {
        if (k && wanted() <= 0)
            return 1;
        net_par[1] = find_run_at(&head, k);
        rc = engine(&net, net_par, FIND_DONE, (volatile u32 *)&us);
        if (rc)
            return rc;
        sum += us;
    }
    did.net_us = sum;
    return 0;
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
    if (net_run(head.blob))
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
    u32 was[FIND_CUT];
    int rc;

    if (did.layer < layer_n) {
        find_check_picture((volatile u32 *)picture, FRONT_W * FRONT_H_, head.check.seed);
        find_layer_cut(l, maps, was, 0);
        rc = net_run(l->at);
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

/* What a crop in force leaves out of the photo is no subject. How many are left */
static u32 in_crop(find_box *b, u32 n)
{
    u32 w, h;

    return crop && crop->now(&w, &h) ? find_in_crop(b, n, w, h) : n;
}

/* Without a detector: a box going round, with a head and an eye, and one that stays, a quarter turn of a diamond in 2 s */
static int stand_in(void)
{
    u32 t = api->ms() % 8000u, k = t % 2000u * 60u / 2000u;
    find_box b[2];
    static const signed char way[4][4] = {{0, 1, -1, 0}, {1, 0, 0, 1}, {0, -1, 1, 0}, {-1, 0, 0, -1}};
    const signed char *w = way[t / 2000u];
    s32 p = 60 - (s32)k, q = (s32)k;

    b[0].score = 3 << 15;
    b[0].x = (256 + 2 * (w[0] * p + w[1] * q)) * 16;
    b[0].y = (192 + 2 * (w[2] * p + w[3] * q)) * 16;
    b[0].w = 72 * 16, b[0].h = 54 * 16;
    b[1].score = 7 << 13;                   /* another one, grey */
    b[1].x = 100 * 16, b[1].y = 90 * 16;
    b[1].w = 80 * 16, b[1].h = 60 * 16;
    pool.eyes = pool.beaks = 1;
    pool.beak[0] = b[0];
    pool.beak[0].x += 20 * 16, pool.beak[0].y -= 12 * 16;
    pool.beak[0].w = 32 * 16, pool.beak[0].h = 26 * 16;
    pool.eye[0].x = pool.beak[0].x + 4 * 16, pool.eye[0].y = pool.beak[0].y - 3 * 16;
    pool.eye[0].score = b[0].score;
    return find_follow(&subject, b, in_crop(b, 2), point_x, point_y, 0, 1);
}

/* The closer look's list for a picture of this shape. It is the same for every place: the place is in the source's address */
static void zoom_build(void)
{
    front_geom g = geom;

    zoom.all_w = 0;
    g.w = geom.w / 2u & ~1u;
    g.h = geom.h / 2u;
    if (!zoom_list || front_fit(&g) || front_build(&g, zoom_list, FRONT_H_))
        return;
    zoom.lead_x = (s32)geom.to_x * 16, zoom.lead_y = (s32)geom.to_y * 16;
    zoom.all_h = (s32)geom.to_h * 16;
    zoom.all_w = (s32)geom.to_w * 16;
}

/* The closer look about a place of the whole picture. The source's address for it: whole vectors across */
static u32 zoom_to(u32 base, s32 x, s32 y)
{
    s32 w = (s32)geom.w, h = (s32)geom.h;
    s32 dx = (x - zoom.lead_x) * w / zoom.all_w - w / 4, dy = (y - zoom.lead_y) * h / zoom.all_h - h / 4;

    dx = find_high(find_low(dx, w - w / 2), 0) & ~31;
    dy = find_high(find_low(dy, h - h / 2), 0);
    zoom.at_x = dx * zoom.all_w / w;
    zoom.at_y = dy * zoom.all_h / h;
    return base + (u32)dy * geom.stride + (u32)dx * 2u;
}

/* Every other pass looks closer: at a subject that is small, or, without one, where the photographer points */
static int zoom_due(void)
{
    if (!zoom.all_w || close_up)
        return 0;
    return !subject.on || (subject.box.w < zoom.all_w / 4 && subject.box.h < zoom.all_h / 4);
}

/* Where the photographer points: the AF target while the camera does not focus (then the point is where it focuses). With all
 * targets it is the middle */
static void point_read(void)
{
    const volatile u32 *p = (const volatile u32 *)AF_POINT;
    u32 px, py, app = 0, keys;

    held = (focus && focus->running()) || (x->ui_state(&app, &keys) >= 0 && app == APP_HALF);
    if (held || *(const volatile u8 *)AF_POINT || (focus && focus->lent()))      /* lent: the last S-AF left our own place there */
        return;
    px = p[4], py = p[5];
    if (px < 640 && py < 480) {
        point_x = (s32)px * 64 / 5;
        point_y = (s32)py * 64 / 5;
    }
}

/* The subject's head and eye in this pass; some without them are no reason to go to the body and back */
static void beak_find(int seen, const find_box *was)
{
    const find_box *b = seen ? find_best_beak(&pool, &subject.box) : 0;

    if (b) {
        beak = *b;
        beak_on = PART_PASSES;
        did.beaks++;
        return;
    }
    if (!beak_on || !seen)
        return;
    beak.x += subject.box.x - was->x, beak.y += subject.box.y - was->y;
    beak_on = find_inside(&beak, &subject.box) ? beak_on - 1 : 0;
}

static void eye_find(int seen, const find_box *was)
{
    const find_spot *e = seen ? find_best_eye(&pool, &subject.box, FIND_EYE_LEAST) : 0;
    find_box at;

    beak_find(seen, was);

    if (e) {
        eye_x = e->x, eye_y = e->y;
        eye_on = PART_PASSES;
        did.eyes++;
        return;
    }
    if (!eye_on || !seen)
        return;
    eye_x += subject.box.x - was->x, eye_y += subject.box.y - was->y;
    at.x = eye_x, at.y = eye_y;
    eye_on = find_inside(&at, &subject.box) ? eye_on - 1 : 0;
}

/* A pass found its boxes, the subject's among them or not: what the photographer asked for, heads and eyes, then all of it goes
 * out. was: the subject's box before */
static int found(int seen, find_box was, int whole)
{
    paused = 0;
    if (select_step()) {
        was = subject.box;
        seen = subject.on != 0;
    }
    eye_find(seen, &was);
    find_other_heads(&heads, &pool, subject.other, subject.on ? subject.others : 0, whole);
    subject_out(seen);
    return seen;
}

/* One picture. 1 - there was a new one */
static int pass(void)
{
    find_box boxes[FIND_BOXES], was;
    front_geom g;
    u32 now = view_picture(), base, t, n, i;
    s32 top;
    int seen;

    if (((x->ticks() - last_pass) & TICKS) < PASS_US)
        return 0;
    if (!maps && !picture) {                /* [CADFIND] test: no engine, no picture */
        last_pass = x->ticks();
        was = subject.box;
        found(stand_in(), was, 1);
        return 1;
    }
    if (!now || now == last_picture)
        return 0;
    if (view_geometry(now, &g, &base)) {
        did.no_view++;
        last_picture = now;
        return 0;
    }
    last_picture = now;
    last_pass = x->ticks();
    did.pictures++;
    if (!view_same(&g, &geom)) {
        geom.w = 0;
        if (front_build(&g, list, FRONT_H_)) {
            did.no_view++;
            return 0;
        }
        geom = g;
        zoom_build();
    }
    point_read();
    close_up = maps && zoom_due();
    front_par[0] = (u32)(uptr)(close_up ? zoom_list : list);
    front_par[2] = !close_up ? base : subject.on ? zoom_to(base, subject.box.x, subject.box.y) : zoom_to(base, point_x, point_y);
    if (engine(&front, front_par, FIND_DONE, &did.front_us))
        return 1;
    if (save_ask && !save_ready && !close_up) {     /* the core task writes it; the network would write over it */
        save_ready = 1;
        return 1;
    }
    if (!maps)
        return 1;
    if (net_run(head.blob))
        return 1;
    t = x->ticks();
    n = find_boxes(&head, maps, FIND_KEEP, &pool, boxes, &top);
    find_collect_beaks(&head, maps, &pool);
    if (close_up) {
        n = find_zoomed(&zoom, boxes, n);
        for (i = 0; i < pool.eyes; i++)
            find_out(&zoom, &pool.eye[i].x, &pool.eye[i].y);
        for (i = 0; i < pool.beaks; i++) {
            find_out(&zoom, &pool.beak[i].x, &pool.beak[i].y);
            pool.beak[i].w /= 2, pool.beak[i].h /= 2;
        }
        did.zooms++;
    }
    n = in_crop(boxes, n);
    was = subject.box;
    seen = find_follow(&subject, boxes, n, point_x, point_y, held, !close_up);
    seen = found(seen, was, !close_up);
    did.top = top;
    did.passes++;
    did.seen += seen;
    did.held += held;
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

/* 1; 0 - not now, as while a photo is taken; -1 - somewhere else: the menus, Play */
static int shooting(void)
{
    u32 app, keys;

    if (x->ui_state(&app, &keys) < 0)
        return 0;
    if (app == APP_SHOOT || app == APP_HALF || app == APP_SELECT)
        return 1;
    return app >> 12 == APP_SHOOT >> 12 && app >> 8 != APP_MENUS ? 0 : -1;
}

/* 1 - a pass is wanted; 0, -1 - as shooting() */
static int wanted(void)
{
    return !go || lent || stop || !power || !photos ? -1 : shooting();
}

static void task(void)
{
    int on;

    for (;;) {
        on = wanted();
        if (on <= 0) {
            lose(on < 0);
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
        if (subject.on && !test && ((x->ticks() - last_pass) & TICKS) > (held ? HELD_MS : KEEP_MS) * 1000u)
            lose(0);                        /* no pictures: a photo is being taken */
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
    front_par[3] = (u32)(uptr)picture;
    check = !find_has_check(&head) ? CHECK_NONE : probe.block && !trial_passed(&trial, head.crc) ? CHECK_PROBE : CHECK_ASK;
    probe_go = probe_done = 0;
    return 0;
}

/* TRIAL.TXT: which detectors have passed their check and first pictures on this camera. The line is on the card before one's
 * program runs the first time, so that a start after a freeze or a restart in it finds "trying" and leaves the subject off
 * (D275). A camera switched off in the meantime is no such thing: on_power keeps the trial's number (D313) */

/* 0; -1 the card is busy: ask again. A card that takes no files (its lock) is no reason to wait */
static int trial_write(void)
{
    char text[TRIAL_BYTES];
    omk_file *f;
    u32 n = trial_text(&trial, text), done = 0;

    if (api->card_busy())
        return -1;
    f = api->file_open(self, TRIAL, "w");
    if (f) {
        done = api->file_write(f, text, n);
        api->file_close(f);
    }
    if (done != n)
        LOG(OMK_LOG_WARN, TRIAL " not written");
    return 0;
}

/* The detector in memory is tried from now, or (0) none is. As trial_write */
static int trial_try(int on)
{
    model_trial was = trial;

    if (!on && !trial.trying)
        return 0;
    trial.trying = (u32)on;
    trial.crc = head.crc;
    if (on)
        trial.number = (trial.number > ended ? trial.number : ended) + 1;
    if (!trial_write())
        return 0;
    trial = was;
    return -1;
}

/* 1 - the run before ended by itself while a detector was tried */
static int trial_read(void)
{
    char text[TRIAL_BYTES];
    omk_file *f = api->file_open(self, TRIAL, "r");
    u32 n;

    if (store && api->store_get(store, KEY_ENDED, &ended, sizeof(ended)) != sizeof(ended))
        ended = 0;
    if (!f)
        return 0;
    n = api->file_read(f, text, sizeof(text));
    api->file_close(f);
    trial_parse(&trial, text, n <= sizeof(text) ? n : 0);
    return trial_went_down(&trial, ended);
}

/* The check's result to the file, when the card is free. Core task */
static void trial_step(void)
{
    model_trial was = trial;
    int right = check == CHECK_RIGHT && !stop && did.passes - trial_from >= PASSES_GOOD, had = trial_passed(&trial, head.crc);

    worked = loaded && (had || right || worked);
    if (!loaded || (right ? had : !stop || !had))
        return;
    trial_pass(&trial, head.crc, right);
    trial.trying = !right;                  /* it passed before, and failed now */
    trial.crc = head.crc;
    if (!right)
        trial.number = (trial.number > ended ? trial.number : ended) + 1;
    if (trial_write())
        trial = was;
}

/* 0 - the last detector's program is given back; -7 not yet */
static int net_drop(void)
{
    check = CHECK_NONE;
    eye_on = beak_on = 0;
    maps = 0;
    picture = 0;
    if (net.block && eng->free(self, net.block))
        return -7;
    net.block = 0;
    loaded = worked = 0;
    return 0;
}

static void change(void)
{
    const char *why;
    u32 want = choice;

    go = 0;
    if (!resting || (want && api->card_busy()) || net_drop() || trial_try(0))
        return;                             /* the next step asks again */
    if (want) {
        why = net_load(&models[want - 1]);
        if (why) {
            LOG(OMK_LOG_WARN, "%s: %s: not used", models[want - 1].file, why);
            told = want;
            net_drop();
        } else if (check != CHECK_NONE && !trial_passed(&trial, head.crc) && trial_try(1)) {
            net_drop();
            return;                         /* the card is busy: the next step asks again */
        } else {
            loaded = want;
            trial_from = did.passes;
            LOG(OMK_LOG_INFO, "looking for %s%s%s: %u KB, %u maps, the program's estimate %u us", models[want - 1].label,
                find_has_eyes(&head) ? " and their eyes" : "", find_has_beaks(&head) ? " and heads" : "", head.memory >> 10, (u32)head.heads, net.est_us);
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
    static u32 last, pictures, passes, seen, eyes, beaks, zooms, helds, fars, others, ends, checked;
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
    if (did.pictures != pictures)
        LOG(OMK_LOG_INFO, "%u closer looks, focusing in %u passes, out of its reach in %u, others %u, its head in %u; pointing at %d,%d", did.zooms - zooms,
            did.held - helds, did.far - fars, did.others - others, did.beaks - beaks, (int)(point_x * 5 / 64), (int)(point_y * 5 / 64));
    if (did.pictures != pictures)
        LOG(OMK_LOG_INFO, "the network in %u runs; our longest on the engine %u us, the longest wait for the camera's own %u us", find_runs(&head),
            did.longest_us, did.queue_us);
    did.longest_us = did.queue_us = 0;
    zooms = did.zooms;
    helds = did.held;
    fars = did.far;
    others = did.others;
    last = now;
    pictures = did.pictures;
    passes = did.passes;
    seen = did.seen;
    eyes = did.eyes;
    beaks = did.beaks;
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
    if (!stop && !lent && (choice != loaded || (!go && (choice || test || (saves && !model_n)))) && (!choice || choice != told))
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
    u32 n = event == OMK_POWER_RESUME || event == OMK_POWER_WAKE ? 0 : trial_ended(&trial, stop, worked);

    (void)ctx;
    if (store && n != ended && !api->store_set(store, KEY_ENDED, &n, sizeof(n), OMK_STORE_PERSIST))
        ended = n;                          /* switched off, not gone down, while a detector was tried */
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

int find_on(void)
{
    return choice && (choice != told || test) && photos && !stop;
}

int find_works(void)
{
    return go && !stop && show;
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

/* The colours of our frames: one call of the display's task. 0; else they stay green */
static int colours_start(void)
{
    static const u8 stock[] = {0xdd, 0xc2, 0x81, 0x00, 0x00, 0xf0, 0x18};
    static const u8 give[] = {0xdd, 0x45, 0x8e, 0x96, 0xff, 0xf0, 0x14}, away[] = {0xdd, 0xca, 0x93, 0x96, 0xff, 0xf0, 0x14};
    static const u8 erase[] = {0xdd, 0x4a, 0x88, 0x00, 0x00, 0xf0, 0x18};
    int c = x->hook_begin(self);

    if (c < 0)
        return -1;
    if (!x->hook_jump(c, FRAMES_ERASE, erase, sizeof(erase), (void *)find_tramp_erase) &&
        !x->hook_jump(c, FRAMES_DRAW, stock, sizeof(stock), (void *)find_tramp_draw) &&
        !x->hook_jump(c, POINTS_CALL, give, sizeof(give), (void *)find_tramp_points) &&
        !x->hook_jump(c, POINTS_AWAY, away, sizeof(away), (void *)find_tramp_away) && !x->hook_commit(c))
        return 0;
    x->hook_release(c);
    return -1;
}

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
    store = api->store_open(self, 96);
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
        zoom_list = (u8 *)eng->memory(self, FRONT_BYTES);
        front_par = (u32 *)eng->memory(self, 64);
        net_par = (u32 *)eng->memory(self, 64);
        if (!list || !front_par || !net_par || !probe_par)
            return 2;
        if (net_reserve())
            LOG(OMK_LOG_WARN, "no memory for a detector: %u bytes", net_room);
        if (!zoom_list)
            LOG(OMK_LOG_WARN, "no memory for the closer look: small subjects are harder to find");
        front_par[0] = (u32)(uptr)list;
        front_par[1] = 0;
    } else if (!test) {
        LOG(OMK_LOG_INFO, "no detector on the card: nothing runs");
        return 0;
    }
    p = 0;
    if (!api->svc_find(self, CADBIRD_SVC, CADBIRD_SVC_VERSION, &p, 0))
        focus = (const cadbird_subject *)p;
    if (!api->svc_find(self, OM5M2_CROP_SVC, OM5M2_CROP_VERSION, &p, 0))
        crop = (const om5m2_crop *)p;
    shown = (volatile frames_shared *)api->alloc(self, sizeof(*shown));
    if (!shown)
        return 2;
    shown->on = shown->last = shown->green = 0;
    if (api->on_power(self, on_power, 0) || api->every(self, TICK_MS, tick, 0) ||
        api->svc_offer(self, CADFIND_SVC, CADFIND_SVC_VERSION, &table, sizeof(table)))
        return 3;
    if (show && colours_start())
        LOG(OMK_LOG_WARN, "the frames stay green, and the camera's own take their place at half-press");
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
