/* OMKit public API for modules. The table only grows; a module checks version and size.
 * The only header a module sees: it has nothing from the driver or the firmware.
 * Almost every function takes the module handle that core passed to module_init: through it core knows whose memory,
 * config section, store and folder are involved. */
#ifndef OMK_API_H
#define OMK_API_H

#include "omk_types.h"
#include "omk_events.h"

#define OMK_API_VERSION 51

#define OMK_LOG_OFF 0
#define OMK_LOG_ERROR 1
#define OMK_LOG_WARN 2
#define OMK_LOG_INFO 3
#define OMK_LOG_DEBUG 4
/* A module's line of the debug level: OMK_LOG_D(api, self, "text %u", n). It is compiled into a debug build of the module
 * only (OMK_DEBUG, make BUILD=debug); a release build has neither the call nor its text, and its arguments are not
 * evaluated. A release core keeps no line of the debug level, whoever sends it */
#ifdef OMK_DEBUG
#define OMK_LOG_D(api, self, ...) ((api)->log((self), OMK_LOG_DEBUG, __VA_ARGS__))
#else
#define OMK_LOG_D(api, self, ...) ((void)0)
#endif
/* In module_init, once api and self are known: a debug build of the module says so (a line of the debug level).
 * tools/buildcheck.py tells a module file's kind by this line's text */
#define OMK_MODULE_KIND(api, self) OMK_LOG_D(api, self, "a debug build of the module")

#define OMK_STORE_PERSIST 1

#define OMK_RES_USER_MAX 0x7fff             /* module resource types: 1..0x7fff */
typedef struct omk_mod omk_mod;
typedef struct omk_store omk_store;
typedef struct omk_file omk_file;
typedef struct omk_ev omk_ev;               /* event invocation: for api->next */

/* Power states (API 5). The handler runs in the core task, short and without sleeping; while the
 * state is not "running" the card is not available (file functions refuse) and core runs no deferred work */
#define OMK_POWER_OFF 1                     /* power-off began: stop, put what must survive into the store (core saves it) */
#define OMK_POWER_RESUME 2                  /* the power-off did not happen: carry on; the card may be gone for a while */
#define OMK_POWER_SLEEP 3                   /* the camera goes to sleep: stop loops and timers, every task freezes soon */
#define OMK_POWER_WAKE 4                    /* back from sleep (or sleep did not happen): carry on; time and card may differ */
typedef void (*omk_power_fn)(u32 event, void *ctx);

/* Picture profiles (API 6): the camera's colour and monochrome profiles. The stored picture mode
 * stays a stock one; core shows the profile in the picture mode screen and applies it to shooting from memory only.
 * A profile: OMK_PROF_COLOR(n) or OMK_PROF_MONO(n), n from 1; OMK_PROF_NONE - a stock picture mode */
#define OMK_PROF_NONE 0
#define OMK_PROF_COLOR(n) (n)
#define OMK_PROF_MONO(n) (0x10 | (n))
#define OMK_PROF_IS_MONO(p) (((p) & 0x10) != 0)
#define OMK_PROF_NUM(p) ((p) & 0x0f)
/* API 35. The stock Color Creator, a real picture mode (not a profile): pm_select chooses it, pm_mode reports it */
#define OMK_PROF_CC 0x20
#define OMK_CC_VALUES 17                    /* API 41: 12 saturations, Contrast, Sharpness, Highlights, Midtones, Shadows */
/* API 36. One of the camera's own picture modes, m as its UI numbers them (pm_stock lists them): pm_select chooses it */
#define OMK_PROF_STOCK(m) (0x100u | ((m) & 0xffu))
#define OMK_PROF_IS_STOCK(p) (((p) & ~0xffu) == 0x100u)
#define OMK_PROF_STOCK_MODE(p) ((p) & 0xffu)
/* API 45. The camera's picture modes as a base (isp_mode_base): the firmware's own mode codes */
#define OMK_BASE_VIVID 1
#define OMK_BASE_NATURAL 2
#define OMK_BASE_MUTED 3
#define OMK_BASE_PORTRAIT 4
#define OMK_BASE_MONOTONE 5
#define OMK_BASE_EPORTRAIT 8
#define OMK_BASE_UNDERWATER 10
#define OMK_BASE_OK(m) ((m) >= 1 && (m) <= 10 && (m) != 6 && (m) != 7 && (m) != 9)

/* API 38. Halation, glow and grain on the stills of a Color Profile or of Color Creator (prof_effects) */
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
} omk_prof_fx;
#define OMK_ART_SOFT 1                      /* Soft Focus */
#define OMK_ART_STAR 2                      /* Star Light */
#define OMK_ART_BLUR_TB 3                   /* Blur Effect, top and bottom (Diorama's tilt-shift band) */
#define OMK_ART_BLUR_LR 4                   /* Blur Effect, left and right */
#define OMK_ART_SHADE_TB 5                  /* Shade Effect, top and bottom */
#define OMK_ART_SHADE_LR 6                  /* Shade Effect, left and right */
#define OMK_ART_FRAME 7                     /* Frame */
#define OMK_ART_MAX 7
/* The user picked a profile, or left it for a stock mode (OMK_PROF_NONE); runs in the core task */
typedef void (*omk_prof_fn)(u32 prof, void *ctx);

/* The film look (API 14): events in the core task */
#define OMK_LOOK_OFF 0                      /* the user left the look for another picture mode (arg 0) */
#define OMK_LOOK_ON 1                       /* the user chose the look; arg: the chosen entry */
#define OMK_LOOK_ENTRY 2                    /* a dial chose another entry; arg: its index */
#define OMK_LOOK_EDIT 3                     /* API 16: an editor of the look's column changed a value; arg: OMK_EDIT_EVENT */
#define OMK_LOOK_MAX 64                     /* entries */
#define OMK_NAME_MAX 40                     /* API 15: a long file name of the module folder with its terminator */
typedef void (*omk_look_fn)(u32 event, u32 arg, void *ctx);

/* API 16. The editors of the look's column for the chosen entry (look_edits) and their events (OMK_LOOK_EDIT) */
#define OMK_EDIT_TONE 0                     /* the tone curve: index 0 shadows, 1 middle, 2 highlights; value -7..7 */
#define OMK_EDIT_VIVID 1                    /* Color/Vivid: index 0..11 a sector of the entry; value -5..5, its shift from the
                                               entry's own saturation, 0.05 a step */
#define OMK_EDIT_LEVEL 2                    /* Color/Level: index 0 the filter 0..8 (0 - the entry's own), 1 the level 1..3 */
#define OMK_EDIT_GROUPS 3
#define OMK_EDIT_GRAIN 3                    /* API 17: the grain item. In look_edits' groups: the item is shown. Events: index 0
                                               - the grain tile, value its number in grain_list; index 1 - the strength 0..3
                                               (Off, Low, Med, High); a long OK on the item: index 1, value 0 */
#define OMK_GRAIN_LEVELS 4                  /* Off, Low, Med, High */
#define OMK_GRAIN_TILES 32                  /* grain tile containers at most */
#define OMK_EDIT_OPTICS 4                   /* API 20: the optics rows (Bloom, Halation) after the grain item. In
                                               look_edits' groups: the rows are shown. Events: index OMK_OPTICS_* - the
                                               row, value its strength 0..OMK_OPTICS_MAX; a long OK on a row: value 0 */
#define OMK_OPTICS_BLOOM 0
#define OMK_OPTICS_HALATION 1
#define OMK_OPTICS_ROWS 2
#define OMK_OPTICS_MAX 5                    /* strengths 0 (off) .. 5 */
#define OMK_EDIT_RESET 0x80                 /* with a group: the group back to the entry's own values (index, value 0) */
#define OMK_EDIT_EVENT(group, index, value) ((u32)(group) << 24 | (u32)(index) << 16 | ((u32)(value) & 0xffff))
#define OMK_EDIT_GROUP_OF(arg) ((arg) >> 24 & 0x7f)
#define OMK_EDIT_IS_RESET(arg) ((arg) >> 31 & 1)
#define OMK_EDIT_INDEX_OF(arg) ((arg) >> 16 & 0xff)
#define OMK_EDIT_VALUE_OF(arg) ((s32)(s16)((arg) & 0xffff))
typedef struct omk_look_edits {
    u32 groups;                             /* bits 1 << OMK_EDIT_*: the items shown after the look's own; 0 - none */
    u32 edited;                             /* bits 1 << OMK_EDIT_*: changed from the entry's own values */
    u32 entry;                              /* the entry these values are of (its index in look_list): the UI may have moved
                                               on to another one meanwhile, then they are not shown */
    signed char tone[3];                    /* the values shown */
    signed char vivid[12];
    u8 filter, level;
    u8 curve[64];                           /* the curve drawn: output 0..255 at the inputs k / 63 */
    u16 vivid_mask;                         /* bit i: sector i can be edited (the others are drawn at 0, skipped) */
    u16 vivid_hue[12];                      /* a vertex's hue, degrees 0..359 */
    u8 vivid_rgb[12][3];                    /* a vertex's colour, sRGB */
    signed char vivid_base[12];             /* a sector's own saturation in the entry, 0.05 a step (rounded, -127..127):
                                               the vertex is drawn at vivid_base + vivid */
} omk_look_edits;
/* The look's pictures, in meaning values as the profiles' (OMK_ICON_*) */
#define OMK_LOOK_PIC_MODE 0                 /* the picture mode strip, 66 x 50 */
#define OMK_LOOK_PIC_LARGE 1                /* the large one, 80 x 60 */
#define OMK_LOOK_PIC_LABEL 2                /* the menu line "Picture Mode", up to 124 x 39 */
#define OMK_LOOK_PIC_PANEL 3                /* the control panel cell, up to 128 x 39 */
#define OMK_LOOK_PIC_SHOOT 4                /* the shooting screen sign, up to 80 x 36 */
#define OMK_LOOK_PIC_ITEM 5                 /* the editor column's item, 66 x 50 */
#define OMK_LOOK_PIC_PREV 6                 /* the rear dial's label over the editor ("Prev"), up to 56 x 24 */
#define OMK_LOOK_PIC_NEXT 7                 /* the front dial's label ("Next"), up to 56 x 24 */
#define OMK_LOOK_PIC_LEVEL 8                /* API 16: the editor column's Color/Level item of a black-and-white entry, 66 x 50 */
#define OMK_LOOK_PIC_GRAIN 9                /* API 17: the editor column's grain item, 66 x 50 */
#define OMK_LOOK_PIC_TYPE 10                /* API 17: the grain item's label over the dial that changes the tile, up to 56 x 24 */
#define OMK_LOOK_PIC_STRENGTH 11            /* API 17: ... over the dial that changes the strength, up to 56 x 24 (core 1.29;
                                               116 and 104 before) */
#define OMK_LOOK_PIC_BLOOM 12               /* API 20: the optics rows' signs in the editor column's left cell, 46 x 46, */
#define OMK_LOOK_PIC_HALATION 13            /* left of the camera's own number (without them: the camera's "S") */
#define OMK_LOOK_PICTURES 14

/* Event handler: data is the event structure from omk_events.h, ctx is what the module passed at registration */
typedef void (*omk_handler)(omk_ev *ev, void *data, void *ctx);

/* API 27: why core ended a visit (visit_begin's end callback) */
#define OMK_VISIT_END_LEAVE 1               /* the screen closed: MENU, the firmware's OK, a half-press, its timeout */
#define OMK_VISIT_END_SLEEP 2               /* the camera goes to sleep */
#define OMK_VISIT_END_OFF 3                 /* power-off */
typedef void (*omk_visit_fn)(u32 gen, u32 reason, void *ctx);

typedef struct {
    u32 used, peak, allocs, fails, limit, fw_used;
} omk_mem_info;

typedef struct {
    u32 version, size;

    /* Log: a line with the module name. Format %s %c %d %u %x %X, zero-padded width: %08x. Callable from any task on CPU 0 */
    void (*log)(omk_mod *m, int level, const char *fmt, ...);

    /* Config: section [MODULE_NAME] in OMKIT.INI */
    const char *(*cfg_str)(omk_mod *m, const char *key, const char *def);
    int (*cfg_int)(omk_mod *m, const char *key, int def);
    int (*cfg_bool)(omk_mod *m, const char *key, int def);
    int (*cfg_size)(omk_mod *m, const char *key, u32 *out);     /* 1 - present, 0 - absent, -1 - not a size; suffixes K, M */

    /* Memory: only through core. 0 - out of memory, reason in the log; the module must survive this */
    void *(*alloc)(omk_mod *m, u32 size);
    void (*free)(omk_mod *m, void *p);
    void (*mem_info)(omk_mod *m, omk_mem_info *out);

    /* Module store: open it once in module_init, size is the space for records */
    omk_store *(*store_open)(omk_mod *m, u32 size);
    int (*store_get)(omk_store *s, u16 key, void *buf, u32 max);
    int (*store_set)(omk_store *s, u16 key, const void *data, u32 len, u32 flags);
    int (*store_del)(omk_store *s, u16 key);

    /* Files in the module folder on the card, 8.3 name without directories. Only from module_init and the core task: the card is slow */
    /* A file of the module folder: an 8.3 name, "r" or "w" (w starts the file empty); from API 15 also a long name as
     * file_list_long gives it (up to OMK_NAME_MAX - 1 printable characters), "r" only */
    omk_file *(*file_open)(omk_mod *m, const char *name, const char *mode);
    u32 (*file_read)(omk_file *f, void *buf, u32 len);
    u32 (*file_write)(omk_file *f, const void *buf, u32 len);
    void (*file_close)(omk_file *f);

    /* Module resources from its file. Types 1..OMK_RES_USER_MAX are the module's own, the rest are reserved by core.
     * res: pointer to the data in memory; 0 - no such resource, or it is on-demand (size is filled in anyway).
     * res_read: an on-demand resource (res/disk/ at build time) is read from the card: bytes read, 0 - error.
     * Only from module_init and the core task: the card is slow */
    const void *(*res)(omk_mod *m, u32 type, u32 id, u32 *size);
    u32 (*res_read)(omk_mod *m, u32 type, u32 id, u32 offset, void *buf, u32 len);

    /* Module strings from res/strings.txt: English only, printable ASCII. Ids are STR_NAME from res_strings.h,
     * which the build generates. No such string - "" */
    const char *(*str)(omk_mod *m, u32 id);

    /* Time */
    void (*sleep)(u32 ms);                  /* only in module_init and the core task */
    u32 (*ms)(void);                        /* milliseconds since camera start */

    /* Events (omk_events.h). Registration only in module_init; the hooks are installed once all modules are loaded.
     * priority: higher runs earlier; OMKIT.INI [NAME] event_<event name> = off | number overrides it or disables the handler.
     * 0 - accepted; -1 - no such event on this firmware; -2 - phase not allowed; -3 - not from module_init; -4 - no free slots.
     * The handler runs in a firmware task: keep it short, no card and no sleep; long work goes through defer */
    int (*on)(omk_mod *m, u32 event, u32 phase, int priority, omk_handler fn, void *ctx);
    void (*next)(omk_ev *ev);               /* REPLACE phase only: the rest of the chain and the original function */
    int (*defer)(omk_mod *m, void (*fn)(void *arg), void *arg);   /* run in the core task; 0, or -1: the queue is full */

    /* Removed in core 0.94: always -1. The slot keeps the table layout */
    int (*overlay_removed)(omk_mod *m, const char *text, u32 ms);

    /* API 4. core version as a string, e.g. "0.55": for display and the log. Compatibility is checked by version only */
    const char *core_version;

    /* API 5. Power states (OMK_POWER_*): one handler per module, only from module_init; a new call replaces it, fn 0 removes.
     * Order: power-off and sleep - the last loaded module first; resume and wake - load order. 0 or -3: not from module_init */
    int (*on_power)(omk_mod *m, omk_power_fn fn, void *ctx);

    /* API 6. Picture profiles (OMK_PROF_*), one module owns them.
     * prof_count: how many colour and monochrome profiles this camera has; 0 - none (no support in this firmware).
     * prof_enable: take the service, only from module_init; fn gets the user's choices. 0; -1 not supported or hooks failed;
     * -2 another module owns it; -3 not from module_init.
     * prof_set: the active profile (OMK_PROF_NONE - stock). 0; -1 no such profile or not the owner; -4 the stored picture
     * mode is not the base one (the user changed it without OMKit): the profile is not applied.
     * prof_get: the active profile */
    int (*prof_count)(u32 *colors, u32 *monos);
    int (*prof_enable)(omk_mod *m, omk_prof_fn fn, void *ctx);
    int (*prof_set)(omk_mod *m, u32 prof);
    u32 (*prof_get)(void);

    /* API 8 (replaces API 7's prof_icon). Pictures of profiles in the UI: OMK_PIC_* ids.
     * The module gives them in meaning values (OMK_ICON_*), 4 bits per pixel, the high nibble first, each row a whole number
     * of bytes; core shows them in the firmware's own style.
     * prof_picture_size: the height and the largest width this camera takes for a picture; a mode icon must be exactly that
     * wide, a label may be narrower. 0; -1 no such picture here.
     * prof_picture: only from the owner; the pixels may be freed after the call. An edited variant that is not set shows the
     * plain one (the large mode icon, the not-edited label, panel and shooting sign). 0; -1 not the owner, bad id or size;
     * -2 no memory; -3 the firmware's table is not as expected; -4 (API 47) not now: a screen of the camera is over
     * shooting (the control panel, the picture mode screen, a menu) or a visit is open - try again later */
    int (*prof_picture_size)(u32 pic, u32 *w, u32 *h);
    int (*prof_picture)(omk_mod *m, u32 pic, u32 w, u32 h, const u8 *pixels);

    /* API 10. The colour filter of monochrome profiles: the camera's 3x3 matrix (nine signed 16-bit values in its own fixed
     * point) for a filter 1..8 at a level 1..3, only from the owner; 0 matrix - back to the camera's own. 0; -1 not the owner
     * or bad arguments; -3 the firmware's table is not as expected */
    int (*prof_mono_matrix)(omk_mod *m, u32 filter, u32 level, const s16 *matrix);

    /* API 13. The ISP colour tables: one module owns the service; its first call only from
     * module_init (the hooks go in then). isp_override: the platform's ISP block - for OM5M2 the ISPB section of an .isp
     * file (OMKit/docs/formats/isp.md, section 5), copied, may be freed after the call; 0 - back to the camera's own tables.
     * A change of the gamma or the sector weight tables (another preset) once a second at most; from core 1.02 a change
     * of only the matrix, Cb/Cr, the sector records or the tone (an edit) every 40 ms, at once in live view. From API 22 a
     * block may carry only the sector records' hue shifts and luma additions (OMK_ISPB_P_SHIFTS) over the camera's own. isp_census: the jobs of the colour path to the log at debug level (1 on, 0 off).
     * 0; -1 a bad block; -2 too soon; -3 no service (other firmware, hooks failed); -4 the first call not from module_init;
     * -5 another module owns it */
    int (*isp_override)(omk_mod *m, const void *block, u32 size);
    int (*isp_census)(omk_mod *m, int on);
    /* Which jobs get the tables: OMK_ISP_LIVE (live view, also what the camera meters and focuses on) and/or OMK_ISP_STILLS;
     * the default is OMK_ISP_STILLS. Call before isp_override. 0 or as above */
    int (*isp_scope)(omk_mod *m, u32 scope);

    /* API 14. The film look, one module owns it. A stock picture mode of the picture mode
     * screen - the slot: ienhance, vivid, muted, portrait, monotone or underwater - shows the look instead: the module's
     * pictures (OMK_LOOK_PIC_*) and an editor column of one item, drawn where the native Color Creator item draws - a
     * rectangle with the chosen entry's name; the dials step through the module's entries at once. While the look is
     * active the stored picture mode stays Natural and shooting gets Natural: the colour is the module's (API 13).
     * look_enable: only from module_init; fn gets the events in the core task. 0; -1 no such slot (the log lists them) or
     * no service here; -2 another module owns it; -3 not from module_init.
     * look_list: the entries - names of up to 31 printable characters, at most OMK_LOOK_MAX - and the chosen one; copied.
     * 0; -1 not the owner or bad; -2 no memory.
     * look_set: on or off without the UI (the power-on restore). 0; -1 not the owner; -4 the stored picture mode is not
     * Natural (the look is not turned on). look_get: 1 - active.
     * look_picture_size, look_picture: as prof_picture_size and prof_picture, for OMK_LOOK_PIC_* */
    int (*look_enable)(omk_mod *m, const char *slot, omk_look_fn fn, void *ctx);
    int (*look_list)(omk_mod *m, const char *const *names, u32 count, u32 current);
    int (*look_set)(omk_mod *m, int on);
    int (*look_get)(void);
    int (*look_picture_size)(u32 pic, u32 *w, u32 *h);
    int (*look_picture)(omk_mod *m, u32 pic, u32 w, u32 h, const u8 *pixels);

    /* API 14. fn(ctx) in the core task about every ms milliseconds (the core loop's step, 250 ms, at the finest), from the
     * next step on; one per module, a new call replaces it, ms 0 removes it. Not while the camera is off or asleep (the
     * card is not there). 0; -1 bad arguments */
    int (*every)(omk_mod *m, u32 ms, void (*fn)(void *ctx), void *ctx);

    /* API 14. A text for the EXIF UserComment of the pictures taken from now on (JPEG and ORF; not the in-camera RAW
     * development): up to 117 printable ASCII characters, 0 - the camera's own (spaces). Needs the profiles or the film
     * look service in place (their shooting hook writes it). 0; -1 not available */
    int (*exif_comment)(omk_mod *m, const char *text);

    /* API 14. The files of the module folder matching pattern (8.3 with * and ?, e.g. "*.ISP"), at most max names of 13
     * bytes into names, upper case; folders, empty files and names that are not 8.3 (long names, macOS "._" files) are
     * skipped. Only from module_init and the core task. The number of names; 0 also when the folder is missing */
    u32 (*file_list)(omk_mod *m, const char *pattern, char (*names)[13], u32 max);

    /* API 14. The look's name in the UI where the slot's mode name was (the caption over the picture mode strip and every
     * other use of that string), in every language: up to 23 printable ASCII characters. Only the owner of the look.
     * 0; -1 not the owner or bad; -2 no memory; -3 the firmware's string table is not as expected */
    int (*look_name)(omk_mod *m, const char *text);

    /* API 14. The cassette picture of entry `index` (the CANI section of its .isp file, OMKit/docs/formats/isp.md): drawn in
     * the editor instead of the rectangle with the name. Checked (version 1, a drawing of up to 64 records and 6144 bytes,
     * every record's operation, segments and coordinates) and copied. Only the owner of the look. 0; -1 not the owner,
     * bad index or a section that does not pass the checks (the log says why); -2 no memory */
    int (*look_art)(omk_mod *m, u32 index, const void *data, u32 size);

    /* API 15. As file_list, with long names too: at most max names of OMK_NAME_MAX bytes, an 8.3 name in upper case, a
     * long one (FAT LFN) as on the card. Skipped: folders, empty files, names starting with a dot, names longer than
     * OMK_NAME_MAX - 1 or with other than printable ASCII. file_open opens every name it gives */
    u32 (*file_list_long)(omk_mod *m, const char *pattern, char (*names)[OMK_NAME_MAX], u32 max);

    /* API 16. The editors shown after the look's item in its column and their values, for the chosen entry: the tone
     * curve, Color/Vivid, Color/Level, as e->groups says (0 - only the look's item). The UI shows a dial's change at once
     * and sends OMK_LOOK_EDIT with the new value; a long OK on an editor sends its group's reset. The module applies the
     * change and calls this again with what is to be shown (the curve). Only the owner of the look; copied.
     * 0; -1 not the owner or bad; -2 the editors are not available on this firmware */
    int (*look_edits)(omk_mod *m, const omk_look_edits *e);

    /* API 17. Film grain of the look's stills: core owns the grain tile containers (OMKIT\GRAIN\*.GRN, by file name, at
     * most OMK_GRAIN_TILES; checked at boot) and puts the grain on the stills of the look; the owner of the look chooses.
     * grain_list: the containers' 8.3 file names in their order (a tile's number is its index here), the number of them;
     * the first call (only from module_init) takes the grain service: the hooks go in then, the grain item can be shown
     * (OMK_EDIT_GRAIN in look_edits). 0 - no containers or no service here (the log says why).
     * look_grain: the tile (its number; -1 - none, its file is gone) and the strength 0..3 of entry `entry`, the one the UI
     * shows: the grain item shows them, and the stills of the look get them while the strength is not Off (core loads the
     * tile from the card when it changes; a still taken before it is ready has no grain). Only the owner of the look.
     * 0; -1 not the owner or bad; -2 no grain service */
    u32 (*grain_list)(omk_mod *m, char (*files)[13], u32 max);
    int (*look_grain)(omk_mod *m, u32 entry, s32 tile, u32 level);

    /* API 18. The camera's own colour filter matrix of monochrome profiles (as prof_mono_matrix takes it) for a filter
     * 1..8 at a level 1..3 - also while prof_mono_matrix replaces it. Read only, any module.
     * 0; -1 bad arguments; -3 the firmware's table is not as expected */
    int (*prof_mono_matrix_get)(u32 filter, u32 level, s16 *matrix);

    /* API 19. Whether the card may be written now: 0 - free; 1 - the camera is writing a picture (or has just written
     * one), a module defers its own writes as core does; -1 - not available (power-off or sleep: file_open refuses).
     * Any module, from its periodic call or an event handler; cheap (two reads of the firmware's state) */
    int (*card_busy)(void);

    /* API 20. The optics rows of the look's column (OMK_EDIT_OPTICS in look_edits' groups): the strengths 0..OMK_OPTICS_MAX
     * of entry `entry`, the one the UI shows, by row (OMK_OPTICS_BLOOM, OMK_OPTICS_HALATION; count OMK_OPTICS_ROWS). The rows
     * show them, a dial's change comes back as OMK_LOOK_EDIT (OMK_EDIT_OPTICS); core keeps the chosen entry's strengths for
     * the look's stills. The rows keep every entry's strengths given and show them at once when a dial chooses that entry
     * (the column is drawn then, before the module answers): a module gives all entries' at its start, the chosen entry's
     * last - core takes the last ones given as the chosen entry's. Only the owner of the look; copied. 0; -1 not the owner
     * or bad; -2 the rows are not available on this firmware; -3 no optics layer ([optics] layer off): no rows */
    int (*look_optics)(omk_mod *m, u32 entry, const u8 *strength, u32 count);

    /* API 21. How long a screen of the camera stays open after its last input (OMK_UI_*): ms 1000..32767, 0 - the
     * camera's own again. One owner per screen, the first module that sets it; the time goes back to the camera's own
     * when the owner fails module_init. Only from module_init and the core task. The camera may keep the old time a
     * little while (the instruction cache). 0; -1 not the owner or bad; -2 not available on this firmware (the places
     * that arm the screen's timer are not as expected: nothing was written) */
    int (*ui_timeout)(omk_mod *m, u32 screen, u32 ms);

    /* API 23. The camera's own gamma R, G, B (3 x 256 u16, 0..4095, gamma[256 * channel + node]) of the last live view
     * (OMK_ISP_LIVE) or still (OMK_ISP_STILLS) development job, as the camera built it before any override: the base for
     * a module's own curves over the camera's (for example a tint added to the camera's tone response). *id names those
     * tables: another id - the camera now uses other ones. Only the ISP service's owner (as isp_override).
     * 0; -1 bad arguments; -2 no such job seen yet (no picture or live view since start; the emulator never has one);
     * -3, -4, -5 as isp_override */
    int (*isp_camera_gamma)(omk_mod *m, u32 kind, u16 *gamma, u32 *id);

    /* API 25. Write Color Profile values the way the camera's own editor does, during the user's own press: only from a
     * REPLACE handler of OMK_EV_PM_KEY for OMK_KEY_OK, OMK_KEY_OK_HOLD or OMK_KEY_INFO, in that call. n pairs cells[i] = values[i],
     * at most 32, each one of the Color Profile settings a module may write (OM-5 Mark II 1.1: Sharpness 904..906 and
     * Contrast 908..910 -2..2, the 12 saturations of profiles 1..3 928..963 -5..5, Highlights / Midtones / Shadows
     * 976..984 -7..7, as the camera's own ranges). API 32: Monochrome Profiles 1..3 too, p = 0..2: Sharpness 990 + p and
     * Contrast 994 + p -2..2, Film Grain 999 + p 0..3, Toning 1003 + p 0..4, Color Filter 1007 + p 0..8 and its level
     * 1012 + p 0..3, Shading 1017 + p -5..5, Highlights / Midtones / Shadows 1021 + 3p.. -7..7. All pairs are checked
     * before any is written: one bad pair, none.
     * The values are ordinary stock settings: they stay after a power-off and the camera without OMKit shows them as an
     * edited profile. 0; -1 bad arguments or a pair outside the list; -2 not during such a press on the picture mode
     * screen; -3 not available on this firmware.
     * API 46: also from a handler of OMK_EV_PM_KEY for any key while a module's visit is up (ui_visit_begin), in that
     * call: a visit may preview a profile's settings as the user moves through its own list. The values stay as written
     * whatever the visit does next: a module puts the profile's own values back itself when the user leaves without
     * choosing (prof_read, prof_write, the same window).
     * API 49: also the stock picture modes' own settings, the camera's own values for each mode (OM-5 Mark II 1.1:
     * Contrast / Sharpness / Saturation -2..2 of i-Enhance 295..297, Vivid 117..119, Natural 120..122, Muted 123..125,
     * Portrait 181..183, Monotone 126..127; Gradation 310..315 in that order 0 Low Key, 1 Normal, 2 High Key, 3 Auto;
     * i-Enhance's effect 298 -1..1; filter / toning 0..4 of Monotone 128 / 129, Grainy Film I / II 460 / 462, 882 / 884,
     * Dramatic Tone I / II 461 / 463, 883 / 885; each ART filter's effect, one of the codes its own list allows: 1 Soft
     * Focus, 2 Pin Hole, 3 Frame, 4 White Edge, 5 Star Light, 6 / 7 Blur, 8 / 9 Shade - docs/platform/om5m2/
     * picture-modes.md). After such a write the camera rebuilds the picture mode, so the mode in force shoots and shows
     * them at once. They are the stock settings the camera's own editors change and stay as written. */
    int (*prof_write)(omk_mod *m, const u16 *cells, const s16 *values, u32 n);

    /* API 26. During OMK_EV_PROF_CHANGE (both phases, in that call) prof_write also may be called, and then also takes the
     * white balance: the WB mode 1578 (one of 0, 6, 8, 7, 1, 3, 18, 17, 13, 14, 15, 16, 9), the custom WB's Kelvin 1632
     * (one of the camera's 56 steps, 2000..14000), the A-B shift 1580..1592 and G-M shift 1593..1605 of each WB mode
     * (1580 + k, 1593 + k, k the mode's place in 0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9) -7..7; so may an OK or
     * INFO press. prof_read reads any setting prof_write knows, in the same calls, as the camera's own screens read it.
     * 0; -1 bad arguments or a setting outside the list; -2 not in such a call; -3 not available on this firmware */
    int (*prof_read)(omk_mod *m, const u16 *cells, s16 *values, u32 n);

    /* API 27. A visit: a module's modal view over a camera screen (OMK_UI_PICTMODE: a view over the picture mode screen,
     * such as a look browser opened with INFO on the strip). Begun only from the module's own handler of OMK_EV_PM_KEY
     * (GUI task), in that call; one visit at a time in the whole camera. The answer is the visit's generation (never 0):
     * whatever the module later does for the visit carries it, and core refuses a generation that is no longer open, so
     * a late call from an ended visit changes nothing. Core ends the visit by itself when the screen closes (MENU, OK of
     * the firmware, a half-press, its timeout), when the camera goes to sleep and when it powers off:
     * end(gen, reason, ctx) is called once, in the task that ended it (keep it short: no card, no sleep), and not when the
     * module ends the visit itself. API 33: also from the module's REPLACE handler of OMK_EV_PM_ENTRY, in that call.
     * visit_begin: 0 - refused (not in such a call, a visit is open, bad arguments).
     * visit_end: 0; -1 not the module's open visit. visit_now: the module's open visit's generation, 0 none */
    u32 (*visit_begin)(omk_mod *m, u32 screen, omk_visit_fn end, void *ctx);
    int (*visit_end)(omk_mod *m, u32 gen);
    u32 (*visit_now)(omk_mod *m);
    /* API 28: the module's drawing during its visit on the picture mode screen's strip (the 256 x 256 surface of the
     * Color Creator; editors/drawing as for look_art: a CANI drawing, version 1, kind 1, 256 x 256, points in quarter
     * pixels from the surface's bottom left, y up) of at most OMK_DRAW_RECORDS records and OMK_DRAW_BYTES after its header. Core
     * checks it whole and copies it; the GUI shows it in the strip's place from then on, until the visit ends. Called in
     * the module's handler of OMK_EV_PM_KEY, the screen is drawn again after the handler; elsewhere the drawing waits for
     * the screen's next redraw. 0; -1 bad arguments or the drawing refused (the log says why); -2 not the module's open
     * visit; -3 the screen is still drawing the frame before the last one: call again at the next key; -4 not on this
     * firmware or no memory.
     * API 30: also a 720 x 480 drawing (header 720 x 480, points 0..2880 x 0..1920): the whole screen. The strip's surface
     * then covers the screen during the visit and the screen's own widgets are hidden; on the camera's EVF and HDMI
     * outputs the surface may be 640 x 480 (the drawing centred: keep what matters within x 40..680). Limits for both
     * sizes: OMK_DRAW_RECORDS, OMK_DRAW_BYTES (raised in API 30 from 320, 65536) */
    int (*ui_draw)(omk_mod *m, u32 gen, const void *cani, u32 size);
    /* API 29. Sharpness below the camera's range for a colour profile's stills: prof OMK_PROF_COLOR(n), value
     * OMK_SHARP_MIN..-3 (OM-5 Mark II 1.1: -5 turns the detail enhancement off, -4 and -3 weaker than -2), or 0 to clear.
     * It applies while the profile's stored Sharpness is -2, the stand-in (write it with prof_write in the same press):
     * a Sharpness changed on the camera's own screens takes over again. Live view keeps the stand-in. Not kept over a
     * power-off: the module gives it again at its start. Any task. 0; -1 bad arguments; -3 not on this firmware */
    int (*prof_sharp)(omk_mod *m, u32 prof, s32 value);
    /* API 31. Live ND32 / ND64 in place of ND16: step 5 (ND32) or 6 (ND64) - while the camera's Live ND is ND16, its
     * shots use this step (the exposure and the frame count, both); 0 - ND16 again. Core patch 0021 on: the shooting screen's
     * Live ND mark reads ND32 / ND64 (the menus still say ND16). OM-5 Mark II 1.1: the shooting parameters' Live ND (property 7745) read through the property reader's
     * word, and the step selector taking steps 1..6 (E147's values). Not kept over a power-off. Any task. 0; -1 bad
     * arguments; -3 not on this firmware */
    int (*nd_ext)(omk_mod *m, u32 step);
    /* API 34. Choose the camera's picture mode from a visit, as the picture mode strip's own OK does: the UI settings
     * object's checked write of the picture mode (and of the control panel's recent mode), so the profile service, its
     * profile change event (OMK_EV_PROF_CHANGE, in this call) and the firmware's own rebuild run as for the strip. prof:
     * OMK_PROF_COLOR(n), OMK_PROF_MONO(n), or OMK_PROF_NONE for Natural. Only the module whose visit is open, from its
     * REPLACE handler of OMK_EV_PM_KEY for OMK_KEY_OK (API 47: for any key while its visit is up), in that call
     * (prof_write may follow in the same call); not while a profile change is being made (-2), nor while
     * the camera's mode keeps its own picture mode (movie variants, scene modes). 0; -1 bad arguments or no visit of the
     * module's; -2 not in such a call; -3 not on this firmware (or the profile service is not in place) */
    int (*pm_select)(omk_mod *m, u32 prof);
    /* API 35. pm_select also takes OMK_PROF_CC: the stock Color Creator stored as the picture mode (no profile active).
     * pm_mode: the picture mode for a module that renders over it - the active profile (as prof_get), else OMK_PROF_CC
     * while the stored picture mode is Color Creator, else OMK_PROF_NONE (another stock mode). Any task */
    u32 (*pm_mode)(void);
    /* API 36. The camera's own picture modes, as its picture mode screen lists them (the profiles not among them; OM-5
     * Mark II 1.1: i-Enhance 7, Vivid 0, Natural 1, Muted 2, Portrait 5, Monotone 3, Custom 6, e-Portrait 20, Underwater
     * 28, Color Creator 21, then the 31 ART filters and variants, 29 .. 63). pm_stock(i): entry i as OMK_PROF_STOCK(m)
     * in *prof; 1 the camera lets the user choose it now, 0 not now (the shooting mode keeps its own picture mode, or the
     * firmware's rules refuse it). The firmware's own rules are asked only in a module's OMK_EV_PM_KEY handler (GUI task);
     * elsewhere only the shooting mode is. -1 past the end (or prof 0); -2 not on CPU 0; -3 not on this firmware.
     * pm_select takes OMK_PROF_STOCK(m) for a mode of this list: as the strip's OK chooses it, stored as itself (no
     * profile active); -1 not in the list, -4 as for the profiles, -5 the firmware's rules refuse it now. The names are
     * the module's (the camera's UI strings are in its language and font) */
    int (*pm_stock)(u32 i, u32 *prof);
    /* API 37. The camera's own tone on Y (256 u16, 0..1023, node i at Y = i / 256: the ISPB tone part's form) of the last
     * live view (OMK_ISP_LIVE) or still (OMK_ISP_STILLS) development job, as the camera built it before any override (its
     * picture mode's contrast, gradation, highlights and shadows, the ISO remap); the tone off - the linear tone. The base
     * for a module's own tone curve laid over the camera's (OMK_ISPB_P_TONE replaces the tone outright). *id names the
     * table: another id - the camera now uses another one. Only the ISP service's owner (as isp_override); the twin of
     * isp_camera_gamma (API 23). 0; -1 bad arguments; -2 no such job seen yet (the emulator never has one); -3, -4, -5 as
     * isp_override */
    int (*isp_camera_tone)(omk_mod *m, u32 kind, u16 *tone, u32 *id);
    /* API 38. Halation, glow and grain on the stills of a Color Profile (OMK_PROF_COLOR(n)) or of the stock Color
     * Creator (OMK_PROF_CC), as the film look's stills get them: the profile's job key (11) takes the look's route (the
     * monochrome profile's list with the mask development, the optics layer's steps after it) while pm_mode is that
     * profile, the film look is not active and fx has an effect. fx 0 or all zero: none for prof. The first module that
     * gives effects owns them (until it fails module_init); copied, kept per profile, not over a power-off. Needs the
     * grain service (grain_list, API 17, from some module's module_init: it may be this module's) and, for glow and
     * halation, the optics layer ([optics] layer). A still gets nothing - the profile's own picture - whenever the route
     * cannot run: no tile loaded, the allocator not yet in its large layout, the mask table not in place, [grain] mask
     * off. Stills only; never live view or video. Any task. 0; -1 bad arguments or not the owner; -2 no grain service
     * (kept all the same) */
    int (*prof_effects)(omk_mod *m, u32 prof, const omk_prof_fx *fx);
    /* API 39. The custom mode in force: 1..4 while the mode dial's C1..C4 recall is in force (OM-5 Mark II 1.1: setting
     * 41, written by the dial's recall, 0x602d0279), 0 none. A recall from the menu (0x602d0345) puts the old value back,
     * so it is not seen here. Poll it: the dial's recall has no event. Any task */
    u32 (*pm_custom)(void);
    /* API 40. The name the camera's UI gives Color Creator (OMK_PROF_CC) or Colour Profile 1..3 (OMK_PROF_COLOR(1..3)):
     * the mode's own string (the super control panel's Picture Mode cell, the caption over the picture mode strip and every
     * other use of it), in every language: up to 23 printable ASCII characters ('@' shown as '?'); 0 or "" puts the
     * camera's own back. The first module that names one owns them. 0; -1 bad or not the owner; -2 no memory; -3 the
     * firmware's string table or its list of mode names is not as expected. Any task on CPU 0 */
    int (*pm_name)(omk_mod *m, u32 prof, const char *text);
    /* API 41. The stock Color Creator's camera settings, as a colour profile's cells: v[OMK_CC_VALUES] - the 12
     * saturations (-2..2), Contrast (-2..2), Sharpness (-2..2; OMK_SHARP_MIN..-3 for stills only, as prof_sharp), then
     * Highlights, Midtones, Shadows (-7..7) - the values a module writes into a Colour Profile's cells. Color Creator (stored raw
     * 9; the profiles' renderer is raw 11) then takes them in live view and stills while it is the stored picture mode and no
     * profile is active, as a colour profile takes its cells (saturation 0 and gradation normal, as for the profiles);
     * Color Creator's hue and vividness stay its own. 0 - the camera's own again. Not kept over a power-off: give them at
     * the start. The first module that gives them owns them. 0; -1 bad or not the owner; -3 no profile service */
    int (*cc_values)(omk_mod *m, const s16 *v);
    /* API 43. A submodule (proposal to OMKit, 2026-12-10): MODULES\<this module>\<name>.OMM, loaded for this module only,
     * when it asks (at its module_init, after ready, on first use). Its entry is its module_init with two more arguments
     *     int module_init(const omk_api *api, omk_mod *self, const void *mine, const void **theirs)
     * with mine the parent's table for it, and it puts its own in *theirs; both are whatever the two agree on (start
     * them with a version word). A submodule registers no events and opens no store, power handler or service owned at
     * module_init: its parent does, and passes on what it wants. [<this module>] <name> = off leaves it out;
     * <name>_memory = limits its memory, kept apart from the parent's. If the parent's init fails the submodule stops
     * with it. Asked again, the first answer. Core task. 0, *theirs set; -1 off in OMKIT.INI; -2 no file, or damaged;
     * -3 no module or memory slot; -4 its init failed (it is not loaded again); -5 not a name, or the caller is a
     * submodule */
    int (*sub_load)(omk_mod *m, const char *name, const void *mine, const void **theirs);
    /* API 45. A picture mode of the camera's as a base for a module's look (Caduceus R5-25: a Colour Profile on Vivid's,
     * Muted's or Portrait's tone and saturation). The camera's own choice of the tone and of the Cb/Cr gains (OM-5
     * Mark II 1.1: 0x603e7f72, 0x603e6f79) for the last live view (OMK_ISP_LIVE) or still (OMK_ISP_STILLS) development
     * job's block as it was, with picture mode `mode` (OMK_BASE_*) in place of its own: that job's contrast, gradation
     * and saturation stay. tone: 256 u16, the ISPB tone part's form, the mode's curve before the camera's highlights and
     * shadows; gains[0], [1]: the mode's Cb, Cr gains (256 - 1x); gains[2], [3]: the camera's own Cb, Cr of that job
     * before any override (S+124, S+126); *code (may be 0): that job's own mode (2000..2003 the Colour Profiles' and
     * Color Creator's). The differences between two modes are what a look lays over the camera's own: the sector tables
     * (Muted's own hues) are not given. Only the ISP service's owner (as isp_override). 0; -1 bad arguments; -2 no such
     * job seen yet (the emulator never has one); -3, -4, -5 as isp_override; -6 that job's mode is no picture mode */
    int (*isp_mode_base)(omk_mod *m, u32 kind, u32 mode, u16 *tone, u16 *gains, u32 *code);
    /* API 47. pm_natural: 1 - the stored picture mode is Natural and no profile is active (prof_get OMK_PROF_NONE): plain
     * Natural, which pm_select(OMK_PROF_NONE) gives back. Any task. Also from API 47: pm_select may be called from a
     * handler of OMK_EV_PM_KEY for any key while the module's visit is up, in that call (not only OK): a visit may show
     * a profile as the user moves through its list (Caduceus: a look over Natural shown on its Colour Profile) and choose
     * the mode it found back when the user leaves without choosing */
    int (*pm_natural)(void);
    /* API 48. pm_stock_now: the camera's stock picture mode in force as OMK_PROF_STOCK(m), m its number in the UI's
     * stock list (as pm_stock gives them; 0 Vivid, 1 Natural) - whoever chose it, the strip, the control panel or a
     * module. 0: a profile is active, or not known (off CPU 0 only when the camera's UI has not read the mode since it
     * was stored; on CPU 0 the firmware's own read of the mode answers then - core 0066). Any task */
    u32 (*pm_stock_now)(void);
} omk_api;

#define OMK_SHARP_MIN -5

#define OMK_DRAW_RECORDS 512
#define OMK_DRAW_BYTES 98304

#define OMK_UI_PICTMODE 1                   /* the picture mode screen: its strip, column and editors (stock 8 s) */
#define OMK_UI_SCREENS 2                    /* ids 1..OMK_UI_SCREENS-1 */

#define OMK_ISP_LIVE 1
#define OMK_ISP_STILLS 2

/* Pictures of profiles (API 8). prof: OMK_PROF_COLOR(n) or OMK_PROF_MONO(n) */
#define OMK_PROF_ICON_NORMAL 0              /* mode icon: the picture mode strip */
#define OMK_PROF_ICON_LARGE 1
#define OMK_PROF_ICON_LARGE_EDITED 2        /* the large one for a profile changed from its defaults */
#define OMK_PROF_ICON_VARIANTS 3
#define OMK_PIC_MODE(prof, variant) (0x100 | (prof) << 2 | (variant))
#define OMK_PIC_LABEL(prof, edited) (0x200 | (prof) << 1 | (edited))   /* the menu line "Picture Mode" */
#define OMK_PIC_PANEL(prof, edited) (0x300 | (prof) << 1 | (edited))   /* API 9: the picture mode cell of the control panel */
#define OMK_PIC_SHOOT(prof, edited) (0x400 | (prof) << 1 | (edited))   /* API 9: the picture mode sign of the shooting screen */
/* API 11: pictures of the profile editor that the camera does not have (the rest are its own) */
#define OMK_PIC_EDITOR(what) (0x500 | (what))
#define OMK_EDITOR_COLOR_LEVEL 0            /* the item "Color / Level" */
#define OMK_EDITOR_GRAIN(level) (1 + (level))   /* the item "Grain" at Off, Low, Medium, High (0..3) */
#define OMK_EDITOR_GRAIN_BAR(level) (5 + (level))   /* the same in the bar of choices */
#define OMK_EDITOR_LABEL_FILTER 9           /* API 12: the dial labels of the item "Color / Level": "Color Filter" (<= 116x24;
                                               not shown since core 1.29: the camera's own "Color" stands there) */
#define OMK_EDITOR_LABEL_LEVEL 10           /* and "Level" (<= 56x24) */
#define OMK_EDITOR_PICTURES 11
/* Pixel meanings: the sign, its outline and the shades between them and around */
#define OMK_ICON_CLEAR 0
#define OMK_ICON_SIGN 1
#define OMK_ICON_OUTLINE 2
#define OMK_ICON_EDGE_IN 3                  /* between the sign and the outline, nearer the sign */
#define OMK_ICON_EDGE_OUT 4                 /* nearer the outline */
#define OMK_ICON_OUTLINE_EDGE 5             /* outside the outline */
#define OMK_ICON_HALO 6                     /* the faint rim around everything */

/* Module entry. 0 - the module runs; otherwise core unloads it and logs the reason */
int module_init(const omk_api *api, omk_mod *self);

#endif
