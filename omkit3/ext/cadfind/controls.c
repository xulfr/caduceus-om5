/* CADFIND: the subject chosen with the camera's own controls. The firmware has them all for its setting 1712 "Subject
 * Detection": a button function (a press - on with the last subject, or off; held with a dial - which subject), its place in
 * Button Settings with title and help, a cell of the Super Control Panel. This camera leaves them out of its lists and has no
 * pictures for them. So: the lists get it, core keeps the values (om5m2.ui_value), the pictures are ours (panel.h).
 *
 * The camera's settings never hold any of it: 1712 stays 0, a button given Subject Detection keeps in the camera the function
 * it had before, and does that again when the card is out. The Super Control Panel's cell takes the place of Face & Eye
 * Detection's, which stays in the menus and as a button function (panel = off leaves the cell alone).
 *
 * Subject Selection (3450, "Select and lock on a subject close to the selected AF target position") is the same case: title,
 * help and a place in the menus, in no list. A button with it goes the way of the camera's Face Selection, function 113, which
 * has press, dial and release; at its two ends, the check that Face Detection is on and the call that selects a face, ours is
 * told from the camera's by the function its button has.
 *
 * While a subject is locked the arrow pad goes from one to the next and OK lets it go, as on the OM-3: their events are taken
 * where the camera makes a message of a key's event, once each. And the shooting screen's Face & Eye sign, under the AF mode's,
 * has a list of pictures by state: the one it has no use for is ours.
 *
 * All addresses: E148 1.1, read from the firmware and seen working in the emulator (docs: research note). NOT camera-tested */
#include "controls.h"
#include "omk_om5m2.h"
#include "panel.h"

#define ID_SUBJECT 1712u
#define ID_FACE 241u
#define ID_SELECT 3450u
#define FACE_SELECT 113u                    /* the function of 3431, Face Selection */
#define ROLE_ROW 0x60f68184u                /* what a button's setting does: {setting, function, setting, 0}. This row is Live GND's, */
#define ROLE_ROW_ID 2166u                   /* which this camera has in no list */
#define FACE_CHECK 0x60f6fc6cu              /* one of function 113's conditions: a function, used by it alone */
#define FACE_CHECK_FN 0x60d054bcu
#define FACE_CALL 0x60bb70a8u               /* the shooting object's selectFace */
#define FACE_CALL_FN 0x608f5b7au

#define KEY_EVENT 0x60d3c1d5u               /* a key's event on its way to the screens */
#define KEY_FIRST 0x0100000au               /* Up, Down, Left, Right, OK: four events each, the first a press, the second a release */
#define KEY_KEYS 5u
#define APP_SHOOT 0x5100u
#define APP_HALF 0x5101u
#define APP_SELECT 0x5922u

/* The sign's list: five pictures {65535, 7, 7, number}, for its states 2 to 6. The last one ("Off") is for no value of 241: it
 * is ours. The list cannot be longer, as a screen keeps the number of states it was made with, and the first one is made
 * before we are here */
#define SIGN_PICTURE 0x610e840cu            /* the last one's number */
#define SIGN_OFF 11110u
#define SIGN_STATE 6u
#define SIGN_READ 0x60ebac74u               /* the screen has read 241 for it, where the sign may be */
#define SIGN_NONE 0xffu                     /* no value of 241: the camera leaves the state as we put it */
#define SIGN_W 45u                          /* as the camera's */
#define SIGN_H 36u

/* The range records: {u16 id, flags; u32 values; u32 0; u16 bytes, u16 size of one} */
#define REC_SUBJECT 0x60514884u
#define STOCK_VALUES 0x6050d49fu
#define BUTTONS 8u
#define ROLES 49u                           /* the most functions a button's list has */

/* The bar while a button is held or the cell is open: {u16, u16 count; u32 entries} */
#define BAR 0x611b3f04u
#define BAR_ENTRIES 0x611b3748u
#define BAR_N 44u
#define BAR_KEY 0x59u                       /* Subject Detection: the one the stock entries lack */
#define BAR_ROW 0x611b117cu                 /* the method every row has */
#define ROW_PICTURE 3u
#define ROW_STRING 4u
#define PIC_OFF 358u                        /* the bar's own "Off" */

/* The Super Control Panel: the cell's setting in the photo and the movie layout, in its drawing, the title, which state a
 * value is, and the states' pictures for both screens */
#define STATES 0x611ba78cu                  /* {value, state} five times */
#define TITLE_SUBJECT 4384u
#define TITLE_FACE 4195u

/* The picture table, read here: u32 objects, unused numbers at one stub (OMKit's nddrv.c has the format) */
#define IMG_RECORD0 0xa3091004u
#define IMG_TABLE 0xa3435cccu
#define IMG_STUB 0xa3435cb8u
#define PIC_LABEL 14144u                    /* Subject Detection in the button menu's lists */
#define PIC_SELECT 14145u                   /* Subject Selection */
#define PIC_SIGN 14146u                     /* the shooting screen's, one for each kind: to 14149 */
#define PIC_CELL_FACE_OFF 5942u             /* the camera's "Off", taken from its own picture */
#define OFF_FROM 56u                        /* its letters from this column */

typedef struct { u32 key, pics, pics_n, more[4], titles, titles_n, last[2]; } bar_entry;
typedef struct { u32 value; u16 kind, number; u32 row; } bar_row;

static const struct { u16 id; u32 rec, values, n; } button[BUTTONS] = {
    {47, 0x6050ed80, 0x6050b652, 48},   {49, 0x6050ed94, 0x6050b6b2, 48},   {48, 0x6050eda8, 0x6050b712, 48},
    {572, 0x6050edbc, 0x6050b772, 48},  {571, 0x6050edd0, 0x6050b7d2, 48},  {1292, 0x6050ede4, 0x6050b832, 48},
    {1964, 0x6050edf8, 0x6050b892, 48}, {56, 0x6050ee0c, 0x6050b8f2, 49},
};
static const u16 owned[1 + BUTTONS] = {ID_SUBJECT, 47, 49, 48, 572, 571, 1292, 1964, 56};
static const u16 bar_pic[1 + PANEL_KINDS] = {PIC_OFF, 9186, 9187, 9188, 10718, 12309, 14191};
static const u16 titles[1 + PANEL_KINDS] = {4386, 3515, 3516, 3517, 3934, 4385, TITLE_SUBJECT};
static const u16 cell_pic[1 + PANEL_MAX] = {14197, 14198, 14199, 14193, 14194};  /* free: nothing uses them */
/* the cell's pictures by state 0..4 (values 0..4 of Face & Eye Detection), rear screen and viewfinder */
static const struct { u32 rear, finder; u16 stock; } cell_state[1 + PANEL_MAX] = {
    {0x610ee520, 0x610f3a94, 5942}, {0x610ee510, 0x610f3a84, 5943}, {0x610ee550, 0x610f3ac4, 5939},
    {0x610ee540, 0x610f3ab4, 5940}, {0x610ee530, 0x610f3aa4, 5941},
};

static const omk_api *api;
static const omk_ext_api *x;
static omk_mod *self;
static const omk_engine *eng;
static const om5m2_ui_value *svc;
static const model_name *models;
static panel_list list;
static volatile u32 buttons;                /* a bit for each button that has the function, and from SELECTS on for selection */
#define SELECTS BUTTONS
static u32 role, ours;                      /* GUI task: what the last button asked about has; the selection under way is ours */
void find_tramp_check(void);                /* thunks.s */
void find_tramp_face(void);
void find_tramp_key(void);
void find_tramp_sign(void);
static int claim = -1, cell;

#define MORE 2u                             /* what each list gets */
static u16 roles[BUTTONS][ROLES + MORE];
static u8 values[1 + PANEL_MAX];
static int signs = -1;                      /* the claim that has the sign, -1 none */
static bar_entry bar[BAR_N + 1];
static bar_row bar_pics[1 + PANEL_MAX], bar_titles[1 + PANEL_MAX];

/* The pictures, all made in the core task's first step with the camera's picture table there */
#define PICS (3 + 3 * PANEL_MAX)
static u16 pic_number[PICS];
static u32 pic_n, pic_made;

static u32 button_of(u32 id)
{
    u32 i;

    for (i = 0; i < BUTTONS && button[i].id != id; i++)
        ;
    return i;
}

/* In the GUI task (om5m2.ui_value) */
static u32 ui_read(u32 id, u32 stored)
{
    u32 b;

    if (id == ID_SUBJECT)
        return panel_value(models, find_choice());
    b = buttons >> button_of(id);
    return role = b & 1 ? ID_SUBJECT : b >> SELECTS & 1 ? ID_SELECT : stored;
}

static u32 ui_write(u32 id, u32 value, u32 stored)
{
    u32 bit;

    if (id == ID_SUBJECT) {
        if (value != panel_value(models, find_choice()))
            find_choose(panel_choice(&list, value));
        return 0;
    }
    bit = 1u << button_of(id);
    if (value == ID_SUBJECT || value == ID_SELECT) {
        buttons = (buttons & ~(bit | bit << SELECTS)) | (value == ID_SELECT ? bit << SELECTS : bit);
        return stored;
    }
    buttons &= ~(bit | bit << SELECTS);
    return value;
}

static u32 ui_step(u32 id, u32 kind, u32 stored)
{
    u32 v = ui_read(id, stored);

    if (id != ID_SUBJECT)
        return v;
    if (kind == OM5M2_UI_TOGGLE)
        return panel_toggle(&list, models, find_choice(), find_last());
    return kind == OM5M2_UI_NEXT || kind == OM5M2_UI_PREV ? panel_step(&list, v, kind == OM5M2_UI_NEXT) : v;
}

/* Whether function 113 may start, asked after the button's function was read: -1 the camera's own to answer */
int controls_check(void)
{
    return role == ID_SELECT ? find_works() : -1;
}

/* The camera's selectFace(what), -> 1 ours. SELECT_DOWN is the first of a press, SELECT_END the last */
int controls_face(u32 what)
{
    if (what == SELECT_DOWN)
        ours = role == ID_SELECT;
    if (ours)
        find_select(what);
    return ours != 0;
}

/* A key's event (the task that makes messages of them): 1 - it was for a locked subject, and the camera does not get it. A press
 * that was ours has its release taken too */
int controls_key(u32 event)
{
    static const u8 what[KEY_KEYS] = {SELECT_UPWARD, SELECT_DOWNWARD, SELECT_BACK, SELECT_NEXT, SELECT_FREE};
    static u32 taken;
    u32 key = (event - KEY_FIRST) / 4u, app = 0, keys;

    if (event < KEY_FIRST || key >= KEY_KEYS)
        return 0;
    if ((event - KEY_FIRST) % 4u)
        return taken >> key & 1;
    taken &= ~(1u << key);
    if (!find_locked() || x->ui_state(&app, &keys) < 0 || (app != APP_SHOOT && app != APP_HALF && app != APP_SELECT))
        return 0;
    taken |= 1u << key;
    find_select_key(what[key]);
    return 1;
}

/* The shooting screen is made up, five times a second, in the GUI task: where it read setting 241 to, and where the sign's state
 * goes. The screen draws when the state changes: for another picture the sign is away once */
void controls_sign(u32 *value, u8 *state)
{
    u32 now = *(const volatile u32 *)SIGN_PICTURE, i = signs >= 0 && find_on() ? panel_index(&list, panel_value(models, find_choice())) : 0;

    if (!i || ((const volatile u32 *)IMG_TABLE)[PIC_SIGN + i - 1] == IMG_STUB)
        return;                             /* off, or its picture is not made yet */
    *state = now == PIC_SIGN + i - 1 ? SIGN_STATE : 0;
    if (!*state)
        x->word_set(signs, SIGN_PICTURE, now, PIC_SIGN + i - 1);
    *value = SIGN_NONE;
}

static const om5m2_ui_owner owner = {owned, 1 + BUTTONS, ui_read, ui_write, ui_step};

/* The button's list with Subject Detection and Subject Selection before Face & Eye Detection. 0; -1 not the list known */
static int roles_make(u32 b)
{
    u16 stock[ROLES];
    u32 i, k = 0;

    if (x->code_read(button[b].values, (u8 *)stock, button[b].n * 2))
        return -1;
    for (i = 0; i < button[b].n; i++) {
        if (stock[i] == ID_FACE) {
            roles[b][k++] = ID_SUBJECT;
            roles[b][k++] = ID_SELECT;
        }
        roles[b][k++] = stock[i];
    }
    return k == button[b].n + MORE ? 0 : -1;
}

static int bar_make(void)
{
    u32 i, v;

    if (x->code_read(BAR_ENTRIES, (u8 *)bar, BAR_N * sizeof(bar[0])))
        return -1;
    for (i = 0; i < BAR_N; i++)
        if (bar[i].key == BAR_KEY)
            return -1;
    for (i = 0; i < list.n; i++) {
        v = list.code[i];
        bar_pics[i].value = bar_titles[i].value = v;
        bar_pics[i].row = bar_titles[i].row = BAR_ROW;
        bar_pics[i].kind = ROW_PICTURE;
        bar_pics[i].number = bar_pic[v];
        bar_titles[i].kind = ROW_STRING;
        bar_titles[i].number = titles[v];
    }
    bar[BAR_N].key = BAR_KEY;
    bar[BAR_N].pics = (u32)(uptr)bar_pics;
    bar[BAR_N].titles = (u32)(uptr)bar_titles;
    bar[BAR_N].pics_n = bar[BAR_N].titles_n = list.n;
    return 0;
}

static int claim_cell(void)
{
    u32 i, v;
    int rc = x->hook_word(claim, 0x611a105c, 0x00f1000c, ID_SUBJECT << 16 | 0x000c) ||
             x->hook_word(claim, 0x611a122c, 0x000900f1, 0x00090000 | ID_SUBJECT) ||
             x->hook_word(claim, 0x60e51df0, 0xdd00f12c, 0xdd00002c | ID_SUBJECT << 8) ||
             x->hook_word(claim, 0x611b9218, TITLE_FACE, TITLE_SUBJECT) ||
             x->hook_word(claim, 0x611b9220, TITLE_FACE, TITLE_SUBJECT);

    for (i = 0; i <= PANEL_MAX; i++) {
        v = i < list.n ? list.code[i] : 0x100 + i;      /* never a value */
        rc = rc || x->hook_word(claim, STATES + 8 * i, i, v) ||
             x->hook_word(claim, cell_state[i].rear, cell_state[i].stock, cell_pic[i]) ||
             x->hook_word(claim, cell_state[i].finder, cell_state[i].stock, cell_pic[i]);
    }
    return rc;
}

/* Keys and sign, apart from the rest: without them the button and the panel are as before */
static void claim_view(void)
{
    static const u8 key[] = {0xdd, 0x5d, 0x1d, 0xfc, 0xff, 0xc0, 0x0c}, read[] = {0x4b, 0x04, 0x9c, 0x58, 0x08};
    int c = x->hook_begin(self);

    if (c >= 0 && (x->hook_jump(c, KEY_EVENT, key, sizeof(key), (void *)find_tramp_key) || x->hook_commit(c))) {
        x->hook_release(c);
        c = -1;
    }
    if (c < 0)
        api->log(self, OMK_LOG_WARN, "the arrow pad stays the camera's while a subject is locked");
    c = x->hook_begin(self);
    if (c < 0)
        return;
    if (x->hook_word(c, SIGN_PICTURE, SIGN_OFF, PIC_SIGN) || x->hook_jump(c, SIGN_READ, read, sizeof(read), (void *)find_tramp_sign) ||
        x->hook_commit(c)) {
        x->hook_release(c);
        api->log(self, OMK_LOG_WARN, "no sign on the shooting screen");
        return;
    }
    signs = c;
}

static void list_pictures(void)
{
    u32 i;

    pic_number[pic_n++] = PIC_LABEL;
    pic_number[pic_n++] = PIC_SELECT;
    for (i = 1; i < list.n; i++)
        pic_number[pic_n++] = bar_pic[list.code[i]];
    for (i = 0; cell && i < list.n; i++)
        pic_number[pic_n++] = cell_pic[i];
    for (i = 1; signs >= 0 && i < list.n; i++)
        pic_number[pic_n++] = PIC_SIGN + i - 1;
}

int controls_start(const omk_api *a, omk_mod *m, const omk_ext_api *t, const omk_engine *e, const model_name *names, u32 n,
                   u32 kept, int panel)
{
    const void *p = 0;
    u32 i;
    int rc;

    api = a, self = m, x = t, eng = e, models = names, cell = panel;
    panel_make(&list, models, n);
    if (api->svc_find(self, OM5M2_UI_VALUE_SVC, OM5M2_UI_VALUE_VERSION, &p, 0) || !p) {
        api->log(self, OMK_LOG_WARN, "core keeps no settings for us: no button, no control panel");
        return -1;
    }
    for (i = 0; i < list.n; i++)
        values[i] = list.code[i];
    rc = bar_make();
    for (i = 0; i < BUTTONS && !rc; i++)
        rc = roles_make(i);
    claim = rc ? -1 : x->hook_begin(self);
    if (claim >= 0) {
        rc = x->hook_word(claim, REC_SUBJECT + 4, STOCK_VALUES, (u32)(uptr)values) ||
             x->hook_word(claim, REC_SUBJECT + 12, 0x00010004, 0x00010000 | list.n) ||
             x->hook_word(claim, BAR, BAR_N << 16, (BAR_N + 1) << 16) ||
             x->hook_word(claim, BAR + 4, BAR_ENTRIES, (u32)(uptr)bar) ||
             x->hook_word(claim, ROLE_ROW, ROLE_ROW_ID, ID_SELECT) || x->hook_word(claim, ROLE_ROW + 4, 35, FACE_SELECT) ||
             x->hook_word(claim, ROLE_ROW + 8, 3200, ID_SELECT) ||
             x->hook_word(claim, FACE_CHECK, FACE_CHECK_FN, (u32)(uptr)find_tramp_check) ||
             x->hook_word(claim, FACE_CALL, FACE_CALL_FN, (u32)(uptr)find_tramp_face);
        for (i = 0; i < BUTTONS && !rc; i++)
            rc = x->hook_word(claim, button[i].rec + 4, button[i].values, (u32)(uptr)roles[i]) ||
                 x->hook_word(claim, button[i].rec + 12, 0x00020000 | button[i].n * 2, 0x00020000 + 2 * (button[i].n + MORE));
        rc = rc || (cell && claim_cell());
        if (!rc)
            rc = x->hook_commit(claim);
    } else {
        rc = -1;
    }
    if (rc) {
        if (claim >= 0)
            x->hook_release(claim);
        claim = -1;
        api->log(self, OMK_LOG_WARN, "the camera's lists are not as known (%d): no button, no control panel", rc);
        return -1;
    }
    /* The hooks last. Without them the camera would store the new values itself: the lists go back */
    svc = (const om5m2_ui_value *)p;
    buttons = kept & ((1u << 2 * BUTTONS) - 1);
    rc = svc->own(self, &owner);
    if (rc) {
        for (i = 0; i < BUTTONS; i++) {
            x->word_set(claim, button[i].rec + 12, 0x00020000 + 2 * (button[i].n + MORE), 0x00020000 | button[i].n * 2);
            x->word_set(claim, button[i].rec + 4, (u32)(uptr)roles[i], button[i].values);
        }
        x->word_set(claim, REC_SUBJECT + 12, 0x00010000 | list.n, 0x00010001);
        svc = 0;
        api->log(self, OMK_LOG_WARN, "another keeps the settings (%d): no button", rc);
        return -1;
    }
    claim_view();
    list_pictures();
    return 0;
}

u32 controls_buttons(void)
{
    return buttons;
}

static u32 rd32(u32 a)
{
    const volatile u8 *p = (const volatile u8 *)a;

    return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;
}

/* Picture i: the menu's two labels, the bar's, the cell's, then the shooting screen's. Its object, 0 none */
static u32 picture_make(u32 i)
{
    static u8 cv[128 * 39];                 /* the largest; in the cache, as the arena is not */
    static const u8 bar_ink[3] = {10, 11, 12}, ink[3] = {13, 14, 15};
    volatile u32 *o;
    u32 w = 80, h = 60, value = PANEL_ANY, k = i, size, off;

    if (i < 2) {
        w = 40, h = 32;
    } else if (--k < list.n) {
        value = list.code[k];
    } else if (pic_number[i] - PIC_SIGN < PANEL_MAX) {
        w = SIGN_W, h = SIGN_H;
        value = list.code[1 + pic_number[i] - PIC_SIGN];
    } else {
        k -= list.n;
        w = 128, h = 39;
        value = k ? list.code[k] : PANEL_ANY;
    }
    for (size = 0; size < w * h; size++)
        cv[size] = 0;
    if (i < 2) {
        panel_icon(cv, w, 4, 2, value, ink);
        if (i)
            panel_lock(cv, w, 26, 17, ink[0]);
        panel_outline(cv, w, h, 1, 4);
    } else if (i <= list.n) {
        panel_icon(cv, w, 24, 16, value, bar_ink);
        panel_outline(cv, w, h, 5, 0);
    } else if (w == SIGN_W) {
        panel_sign(cv, w, (SIGN_W - ICON_W) / 2, (SIGN_H - ICON_H_) / 2, value, bar_ink);
        panel_outline(cv, w, h, 2, 5);
    } else {
        if (!k) {                           /* "Off": the camera's own letters */
            off = *(const volatile u32 *)(IMG_TABLE + 4 * PIC_CELL_FACE_OFF);
            if (off != IMG_STUB && !panel_decode((const volatile u8 *)rd32(off + 16), rd32(off + 12), cv, w, h))
                for (size = 0; size < w * h; size++)
                    cv[size] = size % w < OFF_FROM ? 0 : cv[size];
        }
        panel_icon(cv, w, k ? 48 : 22, 6, value, ink);
    }
    size = panel_bytes(panel_encode(cv, w, h, 0));
    o = (volatile u32 *)eng->memory(self, 24 + size);
    if (o) {
        o[0] = 14 | w << 16;
        o[1] = h | 8u << 16;
        o[2] = 0;
        o[3] = size;
        o[4] = (u32)(uptr)o + 24;
        o[5] = 0;
        panel_encode(cv, w, h, (volatile u8 *)o + 24);
    }
    return (u32)(uptr)o;
}

void controls_tick(u32 now)
{
    static u32 last;
    u32 o;

    if (!svc)
        return;
    while (pic_made < pic_n && *(const volatile u32 *)IMG_RECORD0 == IMG_TABLE) {
        o = picture_make(pic_made);
        if (!o || svc->picture(self, pic_number[pic_made], (const void *)(uptr)o)) {
            api->log(self, OMK_LOG_WARN, "picture %u not in: its place stays empty", (u32)pic_number[pic_made]);
            if (o)
                eng->free(self, (void *)(uptr)o);
        }
        pic_made++;
    }
    if (now - last < 1000)
        return;
    last = now;
    svc->keep();
}
