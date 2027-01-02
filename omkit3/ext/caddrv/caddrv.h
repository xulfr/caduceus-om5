/* CADDRV: Caduceus's platform extension for OMKit 0.3.0 on OM-5 Mark II 1.1 (OMKIT\EXT\CADDRV.OMX). The public side
 * for modules: the service "caddrv.ui" (svc_find) and the named events "caddrv.pm_key", "caddrv.pm_entry",
 * "caddrv.prof_change" and "caddrv.raw_edit" (on_named).
 *
 * Everything here is what the Caduceus queue on OMKit 0.2.0 added to core as API 21..51 (omkit/patches 0001..0094 on the
 * claude/gracious-hawking-m2yccw line), moved out of core into a card file: the same functions, the same arguments,
 * codes and rules (the 0.2.0 line's omk_api.h keeps the full text of each). Where a rule says "core" it is CADDRV now.
 * Version 1 of the table; a function this firmware cannot serve answers -3. */
#ifndef CADDRV_H
#define CADDRV_H

#include "omk_api.h"

#define CADDRV_SVC "caddrv.ui"
#define CADDRV_SVC_VERSION 15               /* 2: prof_effects; 3: visit_wake; 4: pm_listed; 5: raw_look, raw_ready; 6: raw_note;
                                               7: raw_photo_*; 8: omk_prof_fx border;
                                               9: iso_get, iso_set; 10: no crop_set, crop_state (the
                                               camera's own Image Aspect has the crops); 11: OMK_KEY_REC;
                                               12: visits over the RAW edit in Play (OMK_UI_RAWEDIT, OMK_RAW_KEY); 13: touch there; 14: OMK_RAW_SHOWN, OMK_NAME_RAW_CURRENT;
                                               15: OMK_KEY_PLAY, OMK_KEY_PLAY_UP */
#define CADDRV_EV_PM_KEY "caddrv.pm_key"
#define CADDRV_EV_PM_ENTRY "caddrv.pm_entry"
#define CADDRV_EV_PROF_CHANGE "caddrv.prof_change"
#define CADDRV_EV_RAW_EDIT "caddrv.raw_edit"

#ifndef OMK_PROF_CC
#define OMK_PROF_CC 0x20                    /* the stock Color Creator (pm_select, pm_mode, pm_name) */
#define OMK_PROF_STOCK(m) (0x100u | ((m) & 0xffu))
#define OMK_PROF_IS_STOCK(p) (((p) & ~0xffu) == 0x100u)
#define OMK_PROF_STOCK_MODE(p) ((p) & 0xffu)
#define OMK_VISIT_END_LEAVE 1               /* the screen closed: MENU, the firmware's OK, a half-press, its timeout */
#define OMK_VISIT_END_SLEEP 2               /* the camera goes to sleep */
#define OMK_VISIT_END_OFF 3                 /* power-off */
typedef void (*omk_visit_fn)(u32 gen, u32 reason, void *ctx);
#define OMK_SHARP_MIN -5
#define OMK_DRAW_RECORDS 512
#define OMK_DRAW_BYTES 98304
#define OMK_UI_PICTMODE 1                   /* the picture mode screen: its strip, column and editors (stock 8 s) */
#define OMK_UI_SCREENS 2                    /* ids 1..OMK_UI_SCREENS-1 */
#endif

#define OMK_UI_RAWEDIT 2                    /* service version 12: the Yes / No over the preview of Play's RAW Data Edit, "Current" */

#ifndef OMK_KEY_OK
/* A key or dial on the picture mode screen (the direct selection screen of the picture mode, OM-5 Mark II 1.1: its
 * state's action), in the GUI task. NOTIFY_BEFORE sees every one; a REPLACE handler that does not call next takes the
 * key: the firmware never sees it, and `leave` is what the screen does (0 - it stays). NOTIFY_AFTER sees the outcome:
 * `leave` not 0 - the screen is closing (to another screen, back, or its timeout).
 * `key` is one of OMK_KEY_*, `code` the firmware's own event number (for logs). Phases: NOTIFY_BEFORE, REPLACE,
 * NOTIFY_AFTER. Event "caddrv.pm_key" */
#define OMK_KEY_OTHER 0                     /* anything else: timers, the shutter, keys of no meaning here */
#define OMK_KEY_OK 1
#define OMK_KEY_OK_UP 2
#define OMK_KEY_OK_HOLD 3
#define OMK_KEY_MENU 4
#define OMK_KEY_MENU_UP 5
#define OMK_KEY_INFO 6
#define OMK_KEY_LEFT 7
#define OMK_KEY_RIGHT 8
#define OMK_KEY_UP 9
#define OMK_KEY_DOWN 10
#define OMK_KEY_DIAL_FRONT 11               /* `steps`: + one way, - the other, as the firmware counts them */
#define OMK_KEY_DIAL_REAR 12
/* API 44 */
#define OMK_KEY_DELETE 13                   /* the trash (delete) button's press; a hold repeats it */
#define OMK_KEY_DELETE_UP 14                /* its release */
/* API 44: a touch over a module's whole-screen visit (only then: elsewhere every touch is the camera's). The camera never
 * sees it ([core] touch = hold). It comes in the GUI task like a key, at most TOUCH_POLL_MS (40 ms) after the gesture:
 * `steps` the gesture (OMK_TOUCH_*), `x`, `y` the point on the 720 x 480 screen (the vari-angle screen's turns already
 * undone). A REPLACE handler takes it; nobody's, it is dropped (the firmware never sees it). `leave` is not read */
#define OMK_KEY_TOUCH 15
#define OMK_TOUCH_LIFT 0x1                  /* the finger up after a slide */
#define OMK_TOUCH_PRESS 0x10                /* the finger down */
#define OMK_TOUCH_TAP 0x20                  /* up again where it went down */
#define OMK_TOUCH_DOUBLE 0x40               /* a second tap */
#define OMK_TOUCH_SLIDE 0x100               /* moved: its point now, about every 16 ms (some may be merged) */
/* Service version 3: the time a module asked for with visit_wake is over. Comes in the GUI task like a key, to the visit
 * that asked and to nobody else; the drawing may change in it. Nobody's, it is dropped. `leave` is not read */
#define OMK_KEY_WAKE 16
/* Service version 11: the press of the record (movie) button. Nobody's, it is the camera's as before */
#define OMK_KEY_REC 17
/* Service version 15: the Play button's press and its release. Nobody's, they are the camera's as before: it leaves the picture
 * mode screen with the press, the RAW edit's Yes / No with the release. Held, the button gives nothing of its own */
#define OMK_KEY_PLAY 18
#define OMK_KEY_PLAY_UP 19
typedef struct {
    u32 key;                                /* OMK_KEY_* */
    u32 code;                               /* the firmware's event number */
    s32 steps;                              /* dials only, else 0 */
    u32 leave;                              /* outcome: 0 - the screen stays; else it closes */
    u32 item;                               /* the item under the cursor as the firmware records it: OMK_PM_ITEM_STRIP - the
                                               picture mode strip; else the column's row (a firmware item number) */
    u32 x, y;                               /* API 44: OMK_KEY_TOUCH only, else 0 */
} omk_ev_pm_key;
#define OMK_PM_ITEM_STRIP 111
/* API 33: a `leave` a REPLACE handler may give besides 0: the screen closes back to shooting, as the camera's own OK on
 * the strip does. The screen stays for that key (a full drawing goes down, the screen draws itself again) and its own
 * timeout then closes it about 0.3 s later, the camera's way to shooting; the visit ends at once */
#define OMK_PM_LEAVE_SHOOTING 0x80000001u

/* The picture profile changed by a write of the picture mode (the picture mode screen's strip, the super control panel,
 * the menu), in the GUI task on CPU 0, after the firmware's own setter returned and the picture mode was rebuilt. `from`
 * and `to` are OMK_PROF_* (OMK_PROF_NONE: a stock picture mode or the film look). A change the driver finds only on a
 * read (a reset, a custom mode recalled) is not an event. Nothing to replace: NOTIFY_BEFORE and NOTIFY_AFTER come in turn;
 * during both, prof_read and prof_write (white balance included) may be called. Event "caddrv.prof_change" */
typedef struct {
    u32 from;                               /* the profile before the write */
    u32 to;                                 /* the profile now */
} omk_ev_prof_change;

/* Event "caddrv.pm_entry". The picture mode screen was opened from the super control panel's Picture Mode cell (OM-5 Mark II 1.1: the
 * panel's item 111, with OK or a touch), in the GUI task once the screen is built and drawn, before its first key.
 * A REPLACE handler that does not call next takes the screen: during that call it may begin a visit (visit_begin) and
 * draw (ui_draw); the screen is drawn again after the handlers. No profile write (prof_write) during it. The OK that
 * opened the screen still has its release (and perhaps its hold) to come: OMK_KEY_OK_UP / OMK_KEY_OK_HOLD. Every
 * other way into the screen (the menu, a custom mode, the screen's own return) is no event. `taken`: outcome, 1 - a
 * REPLACE handler took it (NOTIFY_AFTER). Phases: NOTIFY_BEFORE, REPLACE, NOTIFY_AFTER */
#define OMK_PM_FROM_SCP 1
typedef struct {
    u32 from;                               /* OMK_PM_FROM_SCP */
    u32 item;                               /* the item under the cursor as the screen opened (as omk_ev_pm_key) */
    u32 taken;                              /* outcome */
} omk_ev_pm_entry;

#endif

#ifndef OMK_ART_MAX
/* Effects on a profile's pictures (0.2.0 API 38, 42, 50, 51), CADDRV's prof_effects. */
#define OMK_GRAIN_CHROMA_MAX 1024
typedef struct omk_prof_fx {
    u8 optics[2];                           /* by row, OMK_OPTICS_BLOOM (glow), OMK_OPTICS_HALATION: 0 (off)..5, as the
                                               look's rows (their radius and threshold: OMKIT.INI [optics]'s, moved by
                                               shape below) */
    u8 grain;                               /* the grain's strength 0..3: Off, Low, Med, High (the tile's gains) */
    signed char clarity;                    /* -5..5: local contrast against the layer's blur (the ISP's reduction of the
                                               picture, about sigma 70 px on a 5184 still): + crisper, - softer; on a job
                                               without glow and halation only, and only on the PAIR route */
    s16 tile;                               /* the grain tile, its number in grain_list; -1 (or a tile gone) - the
                                               first (glow or halation without grain: it carries the route, not
                                               blended) */
    u16 chroma;                             /* colour noise in the grain, 0..OMK_GRAIN_CHROMA_MAX (0 - luma grain only;
                                               about 100: 4 levels of chroma deviation, OMKit's camera measure) */
    signed char shape[4];                   /* -2..2 steps over OMKIT.INI [optics]: Bloom's radius, its threshold,
                                               Halation's radius, its threshold (a radius step scales the sigmas by a
                                               quarter, a threshold step moves it 16 codes of Y); 0 - [optics]'s */
    signed char shading;                    /* -5..5: the firmware's own shading (the monochrome profile's), dark corners
                                               - to light +; a still whose list ends in the plain pass (Bloom or Halation
                                               on it: the layer's own pass) keeps none */
    /* API 42: a graduated ND on the stills (the firmware's band shading with a mask of our own); 0 - none, and the
     * value older modules give. It takes the place of the shading above when both are set */
    u8 gnd;                                 /* bits 0-1 the strength: 0 none, 1..3 stops; bit 7 darkens below the line
                                               (else above it); other bits 0 */
    u8 gnd_line;                            /* 0..100: the line's place, % of the height from the top (in the middle of
                                               the width; landscape: the sensor's frame) */
    u8 gnd_shape;                           /* bits 0-1 the transition: 0 soft (20 % of the height), 1 medium (10 %), 2
                                               hard (5 %); bits 2-7 the tilt, signed, -18..18 x 5 degrees, + clockwise */
    /* API 50: the ART filters' Pin Hole and White Edge, in Live View and on the stills (masks of the core's own on the
     * Live View development and on the still's pass to the outputs, not with Bloom or Halation); read from modules
     * built for API 50 or later only */
    u8 pinhole;                             /* 0 none, 1..5: a round dark fall-off, stronger and closer in */
    u8 white_edge;                          /* 0 none, 1..5: the frame's edges to white (in place of the gains above in
                                               Live View) */
    /* API 51: one of the ART filters' own effects (OMK_ART_*), made by the firmware's effect passes in Live View and on
     * the stills; 0 none. With one, the stills have no film grain, and the shading, ND, Pin Hole and White Edge above
     * are not used. Read from modules built for API 51 or later only. Core 0080: Shade and Frame are masks of the core's
     * own instead (gndmask.h), in Live View and on the stills, multiplied with the vignette and Pin Hole */
    u8 art;
    /* Service version 8 (core.stills_fx version 4): a border on the picture, in Live View and on the JPEG: -5..-1 black,
     * 1..5 white, the wider the further from 0; 0 none */
    signed char border;
} omk_prof_fx;
#define OMK_ART_SOFT 1                      /* Soft Focus */
#define OMK_ART_STAR 2                      /* Star Light */
#define OMK_ART_BLUR_TB 3                   /* Blur Effect, top and bottom (Diorama's tilt-shift band) */
#define OMK_ART_BLUR_LR 4                   /* Blur Effect, left and right */
#define OMK_ART_SHADE_TB 5                  /* Shade Effect, top and bottom */
#define OMK_ART_SHADE_LR 6                  /* Shade Effect, left and right */
#define OMK_ART_FRAME 7                     /* Frame */
#define OMK_ART_MAX 7
#endif

/* The camera's own RAW editing in Play (RAW Data Edit, Current: a new JPEG from a RAW with the camera's settings), service
 * version 5. Its Yes / No preview is made with the picture profile in force, or with the look a module gives (raw_look).
 * Event "caddrv.raw_edit": OPEN - it starts, before its first preview; DIAL - a dial turned on the Yes / No preview: a
 * REPLACE handler that does not call next takes it, and the camera makes the preview again with the look given by then
 * (nobody's: the camera moves its Yes / No); CLOSE - it is over (saved, left, the shutter, power off): the look is
 * dropped. OPEN and DIAL come in the GUI task, CLOSE there or in the core task (both CPU 0). Phases: REPLACE
 *
 * Service version 12: KEY - a key of that screen, `key` one of OMK_KEY_*: without a visit INFO and the record button alone,
 * the camera's own unless taken. DIAL and KEY are where a visit over that screen begins (visit_begin, OMK_UI_RAWEDIT):
 * ui_draw then draws over the preview, the whole screen only, in place of the camera's Yes / No and heading, and every key
 * and dial comes here as KEY (`steps`: + is to the right for both dials), none to the camera. visit_end brings the Yes / No
 * back as it was. The preview is made again only where a handler gave a look (raw_look) during the event. busy: the one before is
 * still being made, raw_look is refused. A half-press, sleep or power-off ends such a visit as any other (CLOSE comes too).
 * Service version 13: during a visit a finger comes as KEY too, `key` OMK_KEY_TOUCH, `steps` the gesture, x and y as omk_ev_pm_key;
 * of a slide's points only the newest. Without a visit a tap on the photo comes so (x, y 0), as INFO does */
#define OMK_RAW_OPEN 1
#define OMK_RAW_DIAL 2
#define OMK_RAW_CLOSE 3
#define OMK_RAW_KEY 4
#define OMK_RAW_SHOWN 5                     /* service version 14: once an edit, its first preview is made and the Yes / No is up: a visit may begin */
#define OMK_NAME_RAW_CURRENT 0x100          /* pm_name's prof: the item "Current" of the RAW Data Edit list */
typedef struct {
    u32 what;                               /* OMK_RAW_* */
    u32 key;                                /* DIAL: OMK_KEY_DIAL_FRONT or _REAR; KEY: OMK_KEY_*; else 0 */
    s32 steps;                              /* as omk_ev_pm_key */
    u32 busy;                               /* 1 - a preview is being made */
    u32 x, y;                               /* OMK_KEY_TOUCH only, else 0 */
} omk_ev_raw_edit;
/* A look for a RAW edit: a Colour or Monochrome Profile's shot with these values in place of the profile's own cells,
 * which are not touched. Values as the cells hold them (prof_write) */
typedef struct caddrv_raw {
    u32 prof;                               /* OMK_PROF_COLOR(n) or OMK_PROF_MONO(n): its kind and number. raw_photo_look:
                                               OMK_PROF_NONE too, a stock mode as it is (stock) */
    s16 sat[12], contrast, sharp;           /* sharp: OMK_SHARP_MIN.. for a Colour Profile */
    s16 high, mid, shadow;
    s16 filter, toning, level, grain, shading;  /* Monochrome only, else 0 */
    s16 wb;                                 /* white balance as setting 1578; -1 the camera's own, shift included */
    s16 kelvin;                             /* with wb 9 */
    s16 wb_shift, wb_ab, wb_gm;             /* wb_shift 1: this shift, whatever wb is; 0 the camera's */
    omk_prof_fx fx;                         /* the effects (prof_effects) */
    u32 stock;                              /* with OMK_PROF_NONE: OMK_BASE_VIVID .. OMK_BASE_PORTRAIT, else 0 */
} caddrv_raw;

/* A photo's RAW developed by the camera under a visit (service version 7), beside Live View: what raw_photo_state tells */
enum { OMK_RAWPH_NONE,                      /* nothing, or all of it given back */
       OMK_RAWPH_WAIT,                      /* asked for: the camera's memory not free yet, or a photo under way */
       OMK_RAWPH_LOAD,                      /* read from the card */
       OMK_RAWPH_HELD,                      /* there: a look may be given, or its picture is made */
       OMK_RAWPH_MAKE,                      /* a look on its way: its tables, then the development */
       OMK_RAWPH_FAILED,                    /* not possible, see why */
       OMK_RAWPH_END };                     /* being given back */
enum { OMK_RAWPH_OK, OMK_RAWPH_NO_FILE,     /* not in the camera's list as this file, or none */
       OMK_RAWPH_LARGE,                     /* a High Res Shot's: another way of the firmware, not done */
       OMK_RAWPH_MEMORY, OMK_RAWPH_READ,    /* the camera could not read it */
       OMK_RAWPH_DEVELOP };                 /* ... or not develop it */
typedef struct {
    u32 state, why;
    u32 code;                               /* the firmware's answer that went with why, for the log */
    u32 look;                               /* the look the picture below is made with, 0 none there */
    u32 load_ms, make_ms;                   /* how long the reading took, and the last development */
    /* the picture, turned as the sensor has it, 2 bytes a pixel: Y, Cb, Y, Cr. Addresses for core.photo's image() */
    u32 at, pitch;                          /* the camera's own reduction for its screen ... */
    u16 w, h;
    u32 full_at, full_pitch;                /* ... and the development itself */
    u16 full_w, full_h;
} caddrv_raw_photo;

typedef struct caddrv_ui {
    u32 version, size;
    /* 0.2.0 API 21: how long the picture mode screen stays open after its last input (ms 1000..32767, 0 the camera's) */
    int (*ui_timeout)(omk_mod *m, u32 screen, u32 ms);
    /* API 25/26/32/46/49: Color Profile, Monochrome Profile, white balance and stock mode settings, in a key's window */
    int (*prof_write)(omk_mod *m, const u16 *cells, const s16 *values, u32 n);
    int (*prof_read)(omk_mod *m, const u16 *cells, s16 *values, u32 n);
    /* API 27: visits over the picture mode screen */
    u32 (*visit_begin)(omk_mod *m, u32 screen, omk_visit_fn end, void *ctx);
    int (*visit_end)(omk_mod *m, u32 gen);
    u32 (*visit_now)(omk_mod *m);
    /* API 28/30: a visit's drawing on the strip (256 x 256) or the whole screen (720 x 480) */
    int (*ui_draw)(omk_mod *m, u32 gen, const void *cani, u32 size);
    /* API 29: a colour profile's stills sharpness below -2 */
    int (*prof_sharp)(omk_mod *m, u32 prof, s32 value);
    /* API 34/35/36/39/40/47/48: the picture mode chosen from a visit, the mode in force, the stock list, the custom
     * mode, the mode names */
    int (*pm_select)(omk_mod *m, u32 prof);
    u32 (*pm_mode)(void);
    int (*pm_stock)(u32 i, u32 *prof);
    u32 (*pm_custom)(void);
    int (*pm_name)(omk_mod *m, u32 prof, const char *text);
    int (*pm_natural)(void);
    u32 (*pm_stock_now)(void);
    /* Version 2 (0.2.0 API 38/42/50/51): the effects of a Colour or Monochrome Profile's pictures (fx copied; all 0 and
     * tile -1 - none). 0; -1 bad; -3 an effect this line cannot make yet (the rest are kept) */
    int (*prof_effects)(omk_mod *m, u32 prof, const omk_prof_fx *fx);
    /* Version 3: one OMK_KEY_WAKE to visit gen about ms after now (up to 40 ms late), in place of the one asked for
     * before; ms 0: none. From the visit's keys, while its whole-screen drawing is up. 0; -1 not this visit's, or not
     * from a key */
    int (*visit_wake)(omk_mod *m, u32 gen, u32 ms);
    /* Version 4: whether stock mode prof is ticked in the camera's Picture Mode Settings (pm_stock says 0 both for an
     * unticked mode and for one the shooting mode refuses). 1 ticked (Natural always); 0 not; -1 no such mode; -2 not
     * on CPU 0; -3 the firmware's table is not as we know it */
    int (*pm_listed)(u32 prof);
    /* Version 5: the RAW edit under way takes look r (copied; 0 - the profile in force again) and shows title (0 or "" -
     * the camera's) in its heading. From the event "caddrv.raw_edit" (OPEN, DIAL, KEY) only. The look's number (> 0): the
     * camera develops with it once raw_ready says that the module's colour tables for it are in force; 0 refused (not in
     * such an event, no such profile, not hooked) */
    u32 (*raw_look)(omk_mod *m, const caddrv_raw *r, const char *title);
    /* Core task: the colour tables that look `gen` needs are in force (or it needs none) */
    void (*raw_ready)(omk_mod *m, u32 gen);
    /* Version 6, core task: the EXIF UserComment (up to 117 characters, printable ASCII) of the JPEGs the RAW edit makes
     * with the profile in force or with the look given: exif_comment's text for photos does not reach them. "" - none.
     * Kept until the next call; for a look, given before its raw_ready. A JPEG made without a profile's look loses the
     * text its RAW brought from the shot when it is one of the same module (it starts with the same word) */
    void (*raw_note)(omk_mod *m, const char *text);
    /* Version 7, all from the core task. The RAW of a photo (DCIM\folder\name.ORF) read once and developed with one look
     * after another. No camera setting changes, nothing is written. Everything is asked for and answered through
     * raw_photo_state, which also takes the work on; it goes on by itself too, slower. What was asked is always given
     * back whole: after raw_photo_close a reading or a development under way ends first (OMK_RAWPH_END), then
     * OMK_RAWPH_NONE. raw_photo_open: 0; -1 bad; -2 the one before is not given back yet; -3 not here (core.photo) */
    int (*raw_photo_open)(omk_mod *m, const char *folder, const char *name);
    /* The next picture's look, from OMK_RAWPH_HELD or _MAKE: a development under way ends first, and its picture is not
     * told of. The camera begins once raw_ready has come for the number given back. 0 refused */
    u32 (*raw_photo_look)(omk_mod *m, const caddrv_raw *r);
    int (*raw_photo_state)(omk_mod *m, caddrv_raw_photo *s);    /* the state too; a picture stays until the next look or the end */
    void (*raw_photo_close)(omk_mod *m);
    /* Version 9: the stills' ISO as the camera counts it: 0 Auto, 1109 L64, 1280 L100, 1536 ISO 200, then thirds of a stop
     * (256 a stop, rounded down) to 3328, ISO 25600. iso_get: the value now, or the one on its way; -1 in a movie or an automatic mode, whose ISO
     * is not this one. iso_set, core task: written by the GUI task as the camera's own dial does, within about 0.2 s of
     * the shooting screen or of a whole-screen visit (in a movie or an automatic mode: once a stills mode is back), and
     * only while the custom mode is `custom` (pm_custom's); a call takes the place of the one before, value -1 calls it
     * off. 0; -1 not a value of the camera's; -2 not on CPU 0 */
    int (*iso_get)(void);
    int (*iso_set)(omk_mod *m, u32 custom, int value);
} caddrv_ui;

/* A module's way to the table, from module_init (CADDRV loads before every module): 0 - no CADDRV on the card, or an
 * OMKit without the service registry and named events (API 24) */
static inline const caddrv_ui *caddrv_find(const omk_api *api, omk_mod *self)
{
    const void *t = 0;
    u32 size = 0;

    if (api->version < 24 || api->size < __builtin_offsetof(omk_api, on_named) + sizeof(api->on_named) ||
        api->svc_find(self, CADDRV_SVC, CADDRV_SVC_VERSION, &t, &size) || size < sizeof(caddrv_ui))
        return 0;
    return (const caddrv_ui *)t;
}

#endif
