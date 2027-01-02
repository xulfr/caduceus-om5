/* CADDRV: a picture profile on a RAW in Play (service version 5: raw_look, raw_ready; 6: raw_note; the event "caddrv.raw_edit").
 * The camera's own RAW Data Edit makes a new JPEG from a RAW "with the camera's current settings": it fills the shooting
 * parameters S from them (0x614ce7d9) and runs the normal still development. A profile is stored as Natural, so the
 * camera's JPEG was plain Natural. Here:
 * - S gets the profile's fields once it is filled (cad_raw_shot, rawshot.h): the profile in force, or the look a module
 *   gives. The job then has a profile's key, so the colour tables and the still effects of that key apply as on a photo;
 * - the dials on its Yes / No preview go to the module (cad_hook_raw_key), and the preview is asked for again, the calls
 *   the screen makes when it opens (0x60f4f9f3). The look's name is the screen's heading;
 * - nothing of the camera's settings is written;
 * - a module's visit (visit.c, OMK_UI_RAWEDIT) may take that screen over: every key goes to it, its drawing is in the place
 *   of the Yes / No, which comes back when it ends (cad_raw_dress, cad_raw_undress).
 * Only the edit "Current" (kind 0): Custom 1 / 2 and ART bracketing stay the camera's. Research:
 * research/OM5II-RAW-EDIT-PROFILES-2026-12-27.md. Not camera-tested.
 *
 * The GUI task (CPU 0) keeps the look; S is filled in the play task, on any CPU, so what it reads is one block (sb)
 * through the uncached alias, written before its number (gen). It waits there, before the job exists, until the core task
 * says that the tables and the effects of that number are in force (as core.stills_ready lets a still wait). */
#include "cad.h"
#include "pmkey.h"
#include "rawshot.h"
#include "omk_om5m2.h"
#include "omk_stillready.h"

#define KEY_WORD 0x612a162c                 /* the class of the Yes / No over the preview, its method +16: d0 the dial, d1 its steps; 0 nothing to do */
#define KEY_STOCK 0x60f17b99
#define PRESS_WORD 0x612a1628               /* ... its method +12: d0 the key (key_of); 1 - the screen's caller goes on */
#define PRESS_STOCK 0x60f3d463
#define REC_WORD 0x61237d40                 /* the action of event 0x9012 in the GUI's state of that screen (descriptor 0x61238404), which other
                                               screens share */
#define REC_STOCK 0x60edbb45
#define TOUCH_WORD 0x61237e04               /* ... and that of its release, 0x9013 (RAW_TOUCH_EVENT): nothing, and no other state's (0x60ede8c9 clears d0) */
#define TOUCH_STOCK 0x60ede8c9
#define PLAY_WORD 0x61237d0c                /* ... that of the Play button's press, 0x9010: nothing (0x60edb5a7 clears d0), and for other events of that state too */
#define PLAY_STOCK 0x60edb5a7
#define PLAY_UP_WORD 0x61237f2c             /* ... and of its release, 0x9011, which leaves Play for shooting */
#define PLAY_UP_STOCK 0x60ee0df6
#define SCREEN_NOW 0x61e595e8               /* the object of the Yes / No that is up */
#define END_WORD 0x60bb5d78                 /* the edit object's methods: +8 the end ... */
#define END_STOCK 0x608e3130
#define START_WORD 0x60bb5d90               /* ... +32 the start of "Current" */
#define START_STOCK 0x608e35bb
#define TOLD_STOCK 0x60d5f4c9               /* the edit's observer (the start's a1): d0 47 the edit, d1 3 a preview or a save is being made, 164 it is over */
#define TOLD_EDIT 47
#define TOLD_MAKING 3
#define TOLD_OVER 164
#define PREVIEW_AT 16                       /* ... +16 its preview: d0, a1 the two areas on the screen */
#define SHOT_SITE 0x614ce874
#define GUI_REQ_PREVIEW 26                  /* the GUI's common object: +104 the request under way, +108 */
#define HEAD_DATA 202                       /* the heading's shared data: u16 +0 how the first item is given (4 the number of a
                                               text, 5 the text itself, from +12), +4 the number */
#define HEAD_SIZE 448
#define HEAD_KIND 220                       /* u16 +440: the C3D background under the screen (0x60f1175d) ... */
#define KIND_NONE 0xffff
#define KIND_CC 0xfff8                      /* ... the Color Creator's, as in the camera's own RAW Data Edit, Custom */
#define ITEMS_DATA 220                      /* the Yes / No itself: its two texts and which is picked */
#define ITEMS_SIZE 788
#define ITEMS_LEFT 480                      /* the picture's side of it, of 720 */
#define HEAD_NUMBER 4
#define HEAD_TEXT 5
#define HEAD_CHARS 40                       /* the next item is at +116 */
#define TEXT_RAW_EDIT 569                   /* "RAW Data Edit" in the camera's language */
#define AREA_D0 0x61e542a8
#define AREA_A1 0x61e542a4
#define SCREEN_ID 200                       /* u16 in the screen's object: 223 over the preview of "Current" (224 Custom) */
#define SCREEN_CURRENT 223
#define DIAL_REAR 11
#define DIAL_FRONT 12
#define STATE_SHOOTING 0x108
#define ALLOC_MODE 0xa263fbd4u              /* uncached u16: 1 the image allocator's large layout (OMKit pictprof.c) */
#define ALLOC_FLAGS 0xa263fbd8u             /* ... bit 1: the new layout waits until a job gives its memory back */
#define WAIT_STEP_MS 10

/* What the last filling of S did (sb.did) */
enum { DID_NONE, DID_LOOK, DID_CUT, DID_ALLOC, DID_ART, DID_CHANGED };

static struct {
    u32 gen;                                /* the look's number, 0 none: the camera's own */
    u32 ready;                              /* the number whose tables and effects are in force */
    u32 did, did_ms, did_gen, count;
    u32 note_seq, note_n;                   /* the JPEG's comment, note_seq odd while written */
    char note[RS_COMMENT_TEXT], word[RS_COMMENT_WORD];     /* word: how a module's texts start, 0 none given yet */
    u32 large;                              /* 1: the allocator's large layout is ours (alloc_need) */
    caddrv_raw look;
} sb __attribute__((aligned(32)));
#define SB ((volatile __typeof__(sb) *)((u32)&sb + UNCACHED))

static int open_now;                        /* an edit is under way */
static int studio;                          /* the look is a photo's under Studio (rawphoto.c), which is no edit */
static int window;                          /* the event the modules' handlers are in: OMK_RAW_OPEN, DIAL or KEY, else 0 */
static int shown;                           /* OMK_RAW_SHOWN was given in this edit */
static int observed;                        /* this edit's observer is ours (cad_hook_raw_told) */
static int again;                           /* a preview of ours is asked for, over the Yes / No */
static int asked;                           /* a look was given in it */
static int dressed;                         /* a visit's drawing is in the place of the screen's own (cad_raw_dress) */
static u8 kept_head[HEAD_SIZE] __attribute__((aligned(4))), kept_items[ITEMS_SIZE] __attribute__((aligned(4)));
static volatile u32 tapped;                 /* (both tasks on CPU 0) a tap on the photo beside the Yes / No, for cad_hook_raw_touch */
static u32 touch_x, touch_y;                /* the gesture's place, for tell() */
static int given;                           /* the look is a module's, else the profile in force */
static int answers;                         /* a module gave a look in this edit: it says when the profile's own tables are back, too */
static u32 number, mod_ready, said;         /* the last look's number; the module's word; the fillings logged */
static caddrv_raw look;                     /* the GUI task's copy (CPU 0) */

static void put(const caddrv_raw *r)        /* GUI task: look r (0 none) under a new number */
{
    const u8 *a = (const u8 *)r;
    volatile u8 *b = (volatile u8 *)&SB->look;
    u32 i;

    SB->gen = 0;
    if (!r)
        return;
    for (i = 0; i < sizeof(look); i++)
        b[i] = a[i];
    number++;
    SB->gen = number;
}

/* The profile in force as a look: its own cells, the camera's white balance. 0 - none in force */
static int profile_look(caddrv_raw *r)
{
    u32 p = api->prof_get(), n = OMK_PROF_NUM(p), k = n - 1, mono, i, tone;

    if (p == OMK_PROF_NONE || p == OMK_PROF_CC || n < 1 || n > 3)
        return 0;
    for (i = 0; i < sizeof(*r); i++)
        ((u8 *)r)[i] = 0;
    mono = OMK_PROF_IS_MONO(p) != 0;
    r->prof = p;
    r->wb = -1;
    r->fx.tile = -1;
    tone = (mono ? PMK_MONO_TONE : 976) + 3 * k;
    r->high = (s16)cad_setting_read(tone);
    r->mid = (s16)cad_setting_read(tone + 1);
    r->shadow = (s16)cad_setting_read(tone + 2);
    if (mono) {
        r->contrast = (s16)cad_setting_read(PMK_MONO_CONTRAST + k);
        r->sharp = (s16)cad_setting_read(PMK_MONO_SHARP + k);
        r->filter = (s16)cad_setting_read(PMK_MONO_FILTER + k);
        r->toning = (s16)cad_setting_read(PMK_MONO_TONING + k);
        r->level = (s16)cad_setting_read(PMK_MONO_LEVEL + k);
        r->grain = (s16)cad_setting_read(PMK_MONO_GRAIN + k);
        r->shading = (s16)cad_setting_read(PMK_MONO_SHADING + k);
        return 1;
    }
    r->contrast = (s16)cad_setting_read(908 + k);
    r->sharp = (s16)cad_setting_read(904 + k);
    if (cad_prof_sharp_now(n))
        r->sharp = (s16)cad_prof_sharp_now(n);
    for (i = 0; i < 12; i++)
        r->sat[i] = (s16)cad_setting_read(928 + 12 * k + i);
    return 1;
}

static void own_look(void)
{
    given = 0;
    put(profile_look(&look) ? &look : 0);
}

/* A module's look as the shot takes it: the shift the camera keeps for its white balance, unless it brings one. 0 - no
 * such profile */
static int take_look(const caddrv_raw *r)
{
    u32 n = OMK_PROF_NUM(r->prof);
    int i;

    if (r->prof == OMK_PROF_CC || r->prof >= 0x20 || n < 1 || n > 3)
        return 0;
    look = *r;
    i = look.wb >= 0 ? rs_wb_index(look.wb) : -1;
    if (i >= 0 && !look.wb_shift) {
        look.wb_shift = 1;
        look.wb_ab = (s16)cad_setting_get(PMK_WB_AB + (u32)i);
        look.wb_gm = (s16)cad_setting_get(PMK_WB_GM + (u32)i);
    }
    given = 1;
    put(&look);
    return 1;
}

/* Studio's photo (rawphoto.c, core task). An edit in Play that starts takes the look over, whatever is under way */
int cad_raw_studio(int on)
{
    if (open_now)
        return -1;
    studio = on;
    given = 0;
    SB->gen = 0;
    return 0;
}

u32 cad_raw_studio_look(const caddrv_raw *r)
{
    if (!studio || open_now)
        return 0;
    if (r->prof == OMK_PROF_NONE && r->stock >= OMK_BASE_VIVID && r->stock <= OMK_BASE_PORTRAIT) {
        look = *r;
        given = 1;
        put(&look);
    } else if (!take_look(r)) {
        return 0;
    }
    return number;
}

int cad_raw_is_ready(u32 gen)
{
    return gen && SB->gen == gen && SB->ready == gen;
}

int cad_raw_made(u32 gen)
{
    return SB->did_gen == gen && SB->did == DID_LOOK;
}

/* t as the heading in its data; 0 or "" - the camera's text */
static void head_text(u8 *d, const char *t)
{
    u16 *w = (u16 *)d;
    u32 n;

    w[0] = t && t[0] ? HEAD_TEXT : HEAD_NUMBER;
    for (n = 0; t && t[n] && n < HEAD_CHARS; n++)
        w[6 + n] = t[n] >= 32 && t[n] < 127 && t[n] != '@' ? (u8)t[n] : '?';
    w[6 + n] = 0;
}

/* The heading over the preview: the screen's heading data (0x60f4ab94 sets them, the heading's part 0x60df1d74 shows
 * them), its first item as our text in place of the camera's text by number; 0 or "" - the camera's again. 0 - done */
static int heading(const char *t)
{
    static u8 d[HEAD_SIZE] __attribute__((aligned(4)));
    const u16 *w = (const u16 *)d;

    if (dressed) {
        head_text(kept_head, t);
        return 0;
    }
    if (cad_raw_head_get(HEAD_DATA, d, HEAD_SIZE) != 1 || (w[0] != HEAD_NUMBER && w[0] != HEAD_TEXT) || w[2] != TEXT_RAW_EDIT)
        return -1;
    head_text(d, t);
    return cad_raw_head_put(HEAD_DATA, HEAD_SIZE, d) == 1 ? 0 : -1;
}

/* Play's Yes / No screen is up over the preview of "Current" */
static int on_screen(void)
{
    u32 o = *(volatile u32 *)SCREEN_NOW;

    return open_now && ram_ptr(o) && *(volatile u16 *)(o + SCREEN_ID) == SCREEN_CURRENT;
}

int cad_raw_window(void)
{
    return window && window != OMK_RAW_OPEN && on_screen();
}

/* A visit's drawing is published: the screen's own heading, bar and Yes / No away and the Color Creator's background under it,
 * which comes as the drawing (core.draw, go). Every drawing asks for it: that is the frame's order too. 0 - done */
int cad_raw_dress(void)
{
    static u8 none[ITEMS_SIZE] __attribute__((aligned(4)));
    const u16 *w = (const u16 *)kept_head;

    if (!dressed && (cad_raw_head_get(HEAD_DATA, kept_head, HEAD_SIZE) != 1 || w[2] != TEXT_RAW_EDIT || w[HEAD_KIND] != KIND_NONE ||
                     cad_raw_head_get(ITEMS_DATA, kept_items, ITEMS_SIZE) != 1)) {
        LOG(OMK_LOG_WARN, "raw edit: nothing drawn over it: the screen's data are not as expected");
        return -1;
    }
    if (!cad_draw_go()) {
        LOG(OMK_LOG_WARN, "raw edit: nothing drawn over it: another drawing still runs");
        return -1;
    }
    if (!dressed) {
        cad_raw_head_put(ITEMS_DATA, ITEMS_SIZE, none);
        dressed = 1;
    }
    *(u16 *)(none + 2 * HEAD_KIND) = KIND_CC;
    cad_raw_head_put(HEAD_DATA, HEAD_SIZE, none);
    *(u16 *)(none + 2 * HEAD_KIND) = 0;
    return 0;
}

void cad_raw_undress(void)
{
    if (!dressed)
        return;
    dressed = 0;
    cad_raw_head_put(HEAD_DATA, HEAD_SIZE, kept_head);
    cad_raw_head_put(ITEMS_DATA, ITEMS_SIZE, kept_items);
}

u32 cad_raw_look(omk_mod *m, const caddrv_raw *r, const char *title)
{
    if (!m || !window || !open_now || x->cpu() != 0 || (window != OMK_RAW_OPEN && !cad_raw_free()))
        return 0;
    answers = 1;
    if (!r)
        own_look();
    else if (r->prof == OMK_PROF_NONE || !take_look(r))
        return 0;
    asked = 1;
    if (window != OMK_RAW_OPEN && heading(title))
        LOG(OMK_LOG_WARN, "raw edit: the look's name not shown");
    return number;
}

void cad_raw_ready(omk_mod *m, u32 gen)
{
    if (m)
        mod_ready = gen;
}

/* Core task: the text for the JPEGs to come */
void cad_raw_note(omk_mod *m, const char *text)
{
    u32 n = 0, i;

    if (!m)
        return;
    SB->note_seq++;
    for (; text && text[n] && n < RS_COMMENT_TEXT; n++)
        SB->note[n] = text[n] >= 32 && text[n] < 127 ? text[n] : '?';
    SB->note_n = n;
    for (i = 0; i < RS_COMMENT_WORD && n >= RS_COMMENT_WORD; i++)
        SB->word[i] = SB->note[i];
    SB->note_seq++;
}

const omk_prof_fx *cad_raw_fx(u32 *prof)
{
    if ((!open_now && !studio) || !given)
        return 0;
    *prof = look.prof;
    return &look.fx;
}

static void raw_orig(void *data, void *ctx)
{
    (void)data;
    *(int *)ctx = 0;                        /* nobody took it */
}

/* The event to the modules; 1 - one took it */
static int tell(u32 what, u32 key, s32 steps)
{
    omk_ev_raw_edit d;
    int taken = 1;

    d.what = what;
    d.key = key;
    d.steps = steps;
    d.busy = what != OMK_RAW_CLOSE && what != OMK_RAW_OPEN && !cad_raw_free();
    d.x = key == OMK_KEY_TOUCH ? touch_x : 0;
    d.y = key == OMK_KEY_TOUCH ? touch_y : 0;
    asked = 0;
    window = what != OMK_RAW_CLOSE ? (int)what : 0;
    x->ev_raise(self, ev_raw_edit, &d, raw_orig, &taken);
    window = 0;
    return taken;
}

void cad_raw_close(void)
{
    if (!open_now)
        return;
    open_now = 0;
    given = 0;
    SB->gen = 0;
    if (cad_visit_raw())
        cad_visit_revoke(OMK_VISIT_END_LEAVE);
    tell(OMK_RAW_CLOSE, 0, 0);
}

/* The camera makes the preview of "Current" again: 0x60f4f9f3..0x60f4fa4e, as the screen does when it opens */
static int preview_again(void)
{
    cad_regs r;
    u32 o = cad_raw_edit(), vt, fn;

    if (!ram_ptr(o) || !observed)
        return -1;
    vt = *(volatile u32 *)o;
    fn = ram_ptr(vt) ? *(volatile u32 *)(vt + PREVIEW_AT) : 0;
    if (fn < CODE_LO || fn >= CODE_HI)
        return -1;
    r.d0 = *(volatile u32 *)AREA_D0;
    r.d1 = 0;
    r.a0 = o;
    r.a1 = *(volatile u32 *)AREA_A1;
    again = 1;
    if (cad_call_regs(fn, &r)) {
        again = 0;
        return -2;
    }
    o = cad_raw_common();
    if (ram_ptr(o)) {
        *(volatile u32 *)(o + 104) = GUI_REQ_PREVIEW;
        *(volatile u16 *)(o + 108) = 0;
    }
    return 0;
}

/* The event of a dial or key, and the preview again where it brought a look. 1 - taken */
static int give(u32 what, u32 key, s32 steps)
{
    int rc;

    if (!tell(what, key, steps))
        return 0;
    rc = asked && open_now ? preview_again() : 0;
    if (rc)
        LOG(OMK_LOG_WARN, "raw edit: the preview not asked for again (%d)", rc);
    return 1;
}

/* A dial on a Yes / No screen of this class (GUI task). Its result: 0 - the screen stays as it is */
void cad_hook_raw_key(cad_regs *r)
{
    u32 dial = r->d0 & 0xffff;
    int front;

    if (!open_now || x->cpu() != 0 || *(volatile u16 *)(r->a0 + SCREEN_ID) != SCREEN_CURRENT ||
        (dial != DIAL_REAR && dial != DIAL_FRONT)) {
        r->result = cad_call_regs(KEY_STOCK, r);
        return;
    }
    r->result = 0;
    front = dial == DIAL_FRONT;             /* this screen counts the front dial the other way round than the picture mode one */
    if (!give(cad_visit_raw() ? OMK_RAW_KEY : OMK_RAW_DIAL, front ? OMK_KEY_DIAL_FRONT : OMK_KEY_DIAL_REAR,
              front ? -(s16)r->d1 : (s16)r->d1) && !cad_visit_raw())
        r->result = cad_call_regs(KEY_STOCK, r);
}

static u32 key_of(u32 d0)                   /* the method's keys as OMK_KEY_*; 0 the others (30, 31: a finger's) */
{
    static const u8 to[] = {OMK_KEY_UP, OMK_KEY_DOWN, OMK_KEY_LEFT, OMK_KEY_RIGHT, OMK_KEY_OK, OMK_KEY_MENU, OMK_KEY_INFO};

    return d0 < sizeof(to) ? to[d0] : d0 == 0x15 ? OMK_KEY_DELETE : 0;
}

/* What the edit tells the GUI (GUI task). The camera asks for a preview from a page of its own alone, 218: "Busy" comes up
 * over it, and at the preview's end that page moves on to the Yes / No, which takes "Busy" away. The end is nothing to the
 * Yes / No (the table at 0x60fcfac4: 223), so "Busy" over it stays and no key gets through. A preview asked for from there
 * is made without it: its beginning is not told; its end and its errors are, as ever */
void cad_hook_raw_told(cad_regs *r)
{
    if (x->cpu() == 0 && again && r->d0 == TOLD_EDIT) {
        if (r->d1 == TOLD_MAKING) {
            r->result = 0;
            return;
        }
        if (r->d1 == TOLD_OVER)
            again = 0;
    }
    r->result = cad_call_regs(TOLD_STOCK, r);
}

/* A key there. While a preview is made the Yes / No takes none, as under the camera's "Busy". During a visit none reaches the camera, nor any sign of a finger; else only INFO is offered */
void cad_hook_raw_press(cad_regs *r)
{
    u32 key = key_of(r->d0 & 0xffff);

    if (open_now && x->cpu() == 0 && *(volatile u16 *)(r->a0 + SCREEN_ID) == SCREEN_CURRENT &&
        (cad_visit_raw() || key == OMK_KEY_INFO)) {
        r->result = 0;
        if (!key || give(OMK_RAW_KEY, key, 0) || cad_visit_raw())
            return;
    }
    if (open_now && x->cpu() == 0 && *(volatile u16 *)(r->a0 + SCREEN_ID) == SCREEN_CURRENT && !cad_raw_free()) {
        r->result = 0;
        return;
    }
    r->result = cad_call_regs(PRESS_STOCK, r);
}

/* The record button */
void cad_hook_raw_rec(cad_regs *r)
{
    if (x->cpu() == 0 && on_screen()) {
        r->result = 0;
        if (give(OMK_RAW_KEY, OMK_KEY_REC, 0) || cad_visit_raw())
            return;
    }
    r->result = cad_call_regs(REC_STOCK, r);
}

/* The Play button: a visit's, press and release. The camera leaves with the release, so that of a press a visit had is not the camera's
 * either when the visit has ended in between */
static int play_held;

void cad_hook_raw_play(cad_regs *r)
{
    if (x->cpu() == 0 && (r->d0 & 0xffff) == PMK_PLAY) {
        play_held = on_screen() && cad_visit_raw();
        if (play_held) {
            r->result = 0;
            give(OMK_RAW_KEY, OMK_KEY_PLAY, 0);
            return;
        }
    }
    r->result = cad_call_regs(PLAY_STOCK, r);
}

void cad_hook_raw_play_up(cad_regs *r)
{
    int held = play_held;

    if (x->cpu() == 0 && (r->d0 & 0xffff) == PMK_PLAY_UP) {
        play_held = 0;
        if (on_screen() && cad_visit_raw()) {
            r->result = 0;
            give(OMK_RAW_KEY, OMK_KEY_PLAY_UP, 0);
            return;
        }
        if (held) {
            r->result = 0;
            return;
        }
    }
    r->result = cad_call_regs(PLAY_UP_STOCK, r);
}

/* The touch task (CPU 0): a tap on the photo, left of the Yes / No. The camera gets it as well, which has nothing there */
int cad_raw_tap(u32 tx)
{
    if (tx >= ITEMS_LEFT || !on_screen())
        return 0;
    tapped = 1;
    return 1;
}

/* The record button's release, which the camera does nothing with here, and the event cad_touch_seen sends for each gesture it holds
 * back: what the ring has, to the visit. A release finds the ring empty; an event that comes after the visit is a release
 * like any, which the camera gets in every state */
void cad_hook_raw_touch(cad_regs *r)
{
    u32 g, tx, ty, next, nx, ny;
    int more;

    r->result = cad_call_regs(TOUCH_STOCK, r);
    if (x->cpu() != 0 || !on_screen())
        return;
    if (!cad_visit_raw()) {
        if (!shown) {                       /* ... or cad_raw_service's, until the preview is there */
            if (cad_raw_free()) {
                shown = 1;
                tapped = 0;
                give(OMK_RAW_SHOWN, 0, 0);
            }
        } else if (tapped) {
            tapped = 0;
            touch_x = touch_y = 0;
            give(OMK_RAW_KEY, OMK_KEY_TOUCH, OMK_TOUCH_TAP);
        }
        return;
    }
    tapped = 0;
    shown = 1;                              /* a dial was first */
    for (more = cad_touch_next(&g, &tx, &ty); more && cad_visit_raw(); g = next, tx = nx, ty = ny) {
        more = cad_touch_next(&next, &nx, &ny);
        if (more && g == OMK_TOUCH_SLIDE && next == OMK_TOUCH_SLIDE)
            continue;
        touch_x = tx;
        touch_y = ty;
        give(OMK_RAW_KEY, OMK_KEY_TOUCH, (s32)g);
    }
}

/* The start of "Current", before the camera's own (GUI task) */
void cad_hook_raw_start(cad_regs *r)
{
    if (x->cpu() == 0) {
        cad_raw_close();                    /* never two */
        studio = 0;
        open_now = 1;
        answers = shown = again = 0;
        observed = r->a1 == TOLD_STOCK;
        if (observed)
            r->a1 = (u32)cad_tramp_raw_told;
        else
            LOG(OMK_LOG_WARN, "raw edit: another observer (%08x), no second preview", r->a1);
        own_look();
        tell(OMK_RAW_OPEN, 0, 0);
        LOG(OMK_LOG_INFO, "raw edit: starts %s", !SB->gen ? "with no profile" : given ? "with a module's look" :
            "with the profile in force");
    }
    r->result = cad_call_regs(START_STOCK, r);
}

void cad_hook_raw_end(cad_regs *r)
{
    if (x->cpu() == 0 && cad_visit_raw())   /* before the screen goes: its own data and no background of ours */
        cad_visit_revoke(OMK_VISIT_END_LEAVE);
    r->result = cad_call_regs(END_STOCK, r);
    if (x->cpu() == 0) {
        cad_raw_close();
        cad_raw_gui();
    }
}

/* The allocator's layout for the edit's next development. Some looks need the large layout as the ART filters
 * do (large_look); it follows the camera's stored picture mode, which is not the look's. The camera's play task sets it itself
 * for its Image Overlay and RAW to YC (0x614de144, 0x614de2ff), with a RAW loaded, before the job, and has it follow the
 * settings again after it (0x614de2b4, 0x614de364): the same two calls. 1 - there */
static int alloc_need(int large)
{
    if (large && *(volatile u16 *)ALLOC_MODE != 1) {
        SB->large = 1;
        cad_alloc_mode(1);
    } else if (!large && SB->large) {
        SB->large = 0;
        cad_alloc_own();
    }
    return !large || (*(volatile u16 *)ALLOC_MODE == 1 && !(*(volatile u16 *)ALLOC_FLAGS & 2));
}

/* What needs it: a monochrome development, and core's still effects (its textures and the effects in RAW) */
static int large_look(const caddrv_raw *r)
{
    const omk_prof_fx *f = &r->fx;

    return OMK_PROF_IS_MONO(r->prof) || f->grain || f->optics[0] || f->optics[1] || f->clarity || f->shading ||
           f->pinhole || f->white_edge || f->art;
}

/* GUI task: no edit any more - the layout by the settings again */
void cad_raw_gui(void)
{
    if (!open_now && SB->large)
        alloc_need(0);
}

/* The comment of the JPEG that S is for: with - its look is in it */
static void shot_comment(u8 *s, int with)
{
    char t[RS_COMMENT_TEXT], word[RS_COMMENT_WORD];
    u32 seq = SB->note_seq, n = with ? SB->note_n : 0, i;

    for (i = 0; i < RS_COMMENT_WORD; i++)
        word[i] = SB->word[i];
    for (i = 0; i < n && i < RS_COMMENT_TEXT; i++)
        t[i] = SB->note[i];
    if ((seq & 1) || SB->note_seq != seq)   /* being written: none rather than a mix */
        n = 0;
    raw_comment(s, t, n, word);
}

/* The play task, any CPU: S of a RAW edit is filled. No core call here, nothing cached but S */
void cad_raw_shot(u8 *s, u32 kind)
{
    caddrv_raw r;
    const volatile u8 *a = (const volatile u8 *)&SB->look;
    u32 gen = SB->gen, i, ms = 0, did;

    if ((kind & 0xffff) != 0 || !gen) {
        alloc_need(0);
        shot_comment(s, 0);
        return;
    }
    while (SB->ready != gen && SB->gen == gen && ms < OMK_STILLREADY_MAX_MS) {
        cad_sleep(WAIT_STEP_MS);
        ms += WAIT_STEP_MS;
    }
    for (i = 0; i < sizeof(r); i++)
        ((u8 *)&r)[i] = a[i];
    if (SB->gen != gen)
        did = DID_CHANGED;                  /* left meanwhile: the camera's own */
    else if (SB->ready != gen)
        did = DID_CUT;
    else if (s[RS_ART_BKT] == 1)
        did = DID_ART;
    else if (!alloc_need(large_look(&r)) && OMK_PROF_IS_MONO(r.prof))
        did = DID_ALLOC;                    /* a monochrome development would wait for memory for ever */
    else {
        raw_fields(s, &r);
        did = DID_LOOK;
    }
    shot_comment(s, did == DID_LOOK);
    SB->did = did;
    SB->did_ms = ms;
    SB->did_gen = gen;
    SB->count++;
}

/* Core task, every 50 ms: a look whose tables (the module's word) and effects are in force is ready; what the play task
 * did, logged; an edit whose end was not seen is over once the camera shoots */
void cad_raw_service(void)
{
    static const char *const what[] = {"?", "made with the look", "without the look: not ready in time",
                                       "without the look: no memory for a monochrome one", "ART bracketing",
                                       "without the look: the edit was left"};
    u32 gen = SB->gen, app = 0, keys = 0, n = SB->count;

    if (n != said) {
        said = n;
        LOG(SB->did == DID_LOOK ? OMK_LOG_INFO : OMK_LOG_WARN, "raw edit: %s (look %u, waited %u ms)",
            what[SB->did <= DID_CHANGED ? SB->did : 0], SB->did_gen, SB->did_ms);
    }
    if (!open_now && !studio)
        return;
    if (gen && SB->ready != gen && ((!given && !answers) || mod_ready == gen) && !cad_fx_on_its_way())
        SB->ready = gen;
    if (!shown && on_screen() && cad_raw_free())            /* looked at in the GUI task, where a visit can begin */
        cad_gui_post(RAW_TOUCH_EVENT, 0);
    if (open_now && x->ui_state(&app, &keys) >= 0 && app == STATE_SHOOTING) {
        LOG(OMK_LOG_INFO, "raw edit: over (the camera shoots)");
        cad_raw_close();
    }
}

int cad_raw_reserve(void)
{
    static const u8 shot[5] = {0xcd, 0x58, 0x05, 0x00, 0x00};

    return x->hook_word(cad_claim, KEY_WORD, KEY_STOCK, (u32)cad_tramp_raw_key) ||
           x->hook_word(cad_claim, PRESS_WORD, PRESS_STOCK, (u32)cad_tramp_raw_press) ||
           x->hook_word(cad_claim, REC_WORD, REC_STOCK, (u32)cad_tramp_raw_rec) ||
           x->hook_word(cad_claim, PLAY_WORD, PLAY_STOCK, (u32)cad_tramp_raw_play) ||
           x->hook_word(cad_claim, PLAY_UP_WORD, PLAY_UP_STOCK, (u32)cad_tramp_raw_play_up) ||
           x->hook_word(cad_claim, TOUCH_WORD, TOUCH_STOCK, (u32)cad_tramp_raw_touch) ||
           x->hook_word(cad_claim, END_WORD, END_STOCK, (u32)cad_tramp_raw_end) ||
           x->hook_word(cad_claim, START_WORD, START_STOCK, (u32)cad_tramp_raw_start) ||
           cad_jump(SHOT_SITE, shot, cad_tramp_raw_shot);
}
