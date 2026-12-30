/* CADCOLOR: Caduceus's colour engine for the Color Profiles, as an OMKit module. Not a release: host tests and OM-Emu only,
 * never on a camera (research/OM5II-OMKIT-COLOUR-ENGINE-2026-12-05.md).
 *
 * The profiles themselves stay CREATPRF's (OMKit, upstream): it owns the profile service, shows Color Profile 1..3 and
 * makes the camera build the profile's colours from its 12 saturations, contrast, sharpness and tone. CADCOLOR owns the
 * ISP colour service and, while a Color Profile with any of its settings is active, publishes one block with:
 * - Hue and Lightness of each of the 12 colours: the sector shifts part (core API 22, omkit/patches/0002), the hue shift and
 *   luma addition of each record the camera built, as the legacy builder_hook wrote them;
 * - Color Mix (hue and strength of red, green, blue): the matrix part, as the legacy mix_hook's matrix;
 * - Shadow / Midtone / Highlight tints, Tone Balance, Blacks and Whites: the gamma part, the camera's own gamma (API 23,
 *   omkit/patches/0003) with the legacy deltas by output level added, as the legacy st_tint did per job. Until the camera
 *   has built a picture or live view frame its gamma is not known: the block goes without this part, and again with it
 *   once it is (the emulator never builds one).
 * Otherwise the camera's own tables. The ISP service has one owner: CADCOLOR and FILMLOOK exclude each other.
 * It follows the active profile with prof_get on core's step (only the profile owner is called on a change), so a
 * change reaches the tables within about 250 ms, a key of Studio's at once (show_soon); the gamma part changes at most once a second (OMKit's slow class).
 *
 * Settings, [CADCOLOR] in OMKIT.INI, for n = 1..3 (missing lists are 0; a bad list is ignored, all 0, with a warning):
 *   cpN_hue, cpN_light   12 steps -7..7, comma separated, in the camera's colour order
 *   cpN_mix              6 steps -7..7: hue and strength of red, green, blue
 *   cpN_tints            6 values: colour 0..11 (Yellow at the top, clockwise) and strength 0..10 of the shadow,
 *                        midtone and highlight tints (strength 0 - none)
 *   cpN_balance          -5..5: the tints' hand-over point
 *   cpN_blacks, cpN_whites  -7..7 steps
 *   scope                both (default), live, stills
 *
 * Studio (STUDIO.BIN, or LOOKS.BIN when there is none: the same OM5F bank, docs/FORMATS.md; before both an OM-3's or
 * E-P7's own file, lookbank.h) is the only interface: the
 * control panel's Picture Mode cell opens it full screen, and INFO on a Colour Profile or Color Creator on the strip too
 * (core API 27 visits, 28/30 drawing, 33 entry). Codex's first, compact shelf over the strip and its editor (shelf = on /
 * off, fullscreen, INFO stepping looks, the module store for the looks held) were removed on 2026-12-10 (owner: unused):
 * their files stay in git history. [CADCOLOR] studio = off leaves Studio out (no key or entry handler, no drawing
 * buffer, no library read): the recipes last applied keep applying from CURRENT.DAT, the camera's own screens stay.
 * Studio's monochrome library and palette are read after ready from the core loop (they are only Studio's): a visit
 * opened before shows the mono presets alone and cannot save mono recipes until the read is in.
 *
 * Color Creator as Studio's colour home (owner, 2026-12-06; research/OM5II-COLOR-CREATOR-AS-HOME-2026-12-06.md; core
 * API 35): with STUDIO.BIN and [CADCOLOR] home = cc (the default), every colour recipe goes to the camera's own Color
 * Creator, whatever mode is up: OK chooses it as the picture mode (pm_select(OMK_PROF_CC)) unless it is already, and the
 * colour tables apply while pm_mode() says Color Creator. Colour Profiles 1-3 and Monochrome Profiles are left the
 * camera's own (CREATPRF's): nothing of Studio's renders on them and no profile cell is written for a colour recipe.
 * The Color Creator recipe is kept in profile slot CC_SLOT's data (held, own, prof, stepped of index 1, Colour Profile
 * 2's in the old layout, Studio's default home), so an archive whose home was Colour Profile 2 keeps its recipe there.
 * Only the colour tables carry the recipe for now (hue, lightness, mix, split tone, black and white points), and the
 * WB shift of the white balance in use (a global camera setting). Monochrome recipes keep their Monochrome Profile home.
 * home = cp: the earlier behaviour, the recipe on the home Colour Profile with its camera cells. */
#include "caddrv.h"
#include "omk_ispb.h"
#include "omk_stillready.h"
#include "omk_folder.h"
#include "omk_photo.h"
#include "colmap.h"
#include "looks.h"
#include "shelfui.h"
#include "editui.h"
#include "studioui.h"
#include "studioarchive.h"
#include "recipemix.h"
#include "custom.h"
#include "stockedit.h"
#include "recfile.h"
#include "film.h"
#include "lookbank.h"
#include "photojpg.h"
#include "photocol.h"
#include "photonote.h"

#define PROFILES 3
#define STEP_MS 250
#define NO_GAMMA 0xffffffffu                /* the gamma id of a block without the gamma part */

typedef struct {
    signed char hue[COL_COLOURS], light[COL_COLOURS], mix[COL_MIX], tints[COL_TINTS];
    signed char balance, blacks, whites;
    struct rx_curve curve;                  /* the recipe's freeform tone curve over the camera's tone, n 0 none */
    signed char wb_ab, wb_gm;               /* Live View preview only (R4-8): the draft's WB shift less the camera's */
    short wb_kr, wb_kb;                     /* ... and the gains of R and B less 128 of its WB temperature over the camera's */
    signed char mono_on, mono_filter, mono_level;   /* R4-9 experiment: a mono draft's filter as the matrix */
    signed char base[3];                    /* R5-25: the camera base (recipemix.h RX_BASE, RX_BASE2, RX_BASE_MIX) */
    signed char rgb[RX_RGB_N];              /* the R G B curves (recipemix.h RX_RGB) */
    signed char grade[RX_GRADE_N];          /* the colour grade over the tints (recipemix.h RX_GRADE) */
    u32 film;                               /* D111: the film whose block the tables start from (film.h id), 0 none */
    signed char cells[FILM_CELLS];          /* ... and the look's camera settings that act on it */
    signed char shot_ab, shot_gm;           /* D130: the WB shift the recipe sets, for a photo's note; not in the tables */
    signed char look_x[RX_COUNT];           /* D240: the recipe's format v2 fields and Sharpness (EV_SHARP), for the note */
    signed char look_sharp;                 /* ... alone: the effects and white balance are given elsewhere */
} prof_t;

static const omk_api *api;
static omk_mod *self;
static const caddrv_ui *cad;               /* CADDRV's service (caddrv.h): profiles, visits, drawing, picture mode */
static prof_t prof[PROFILES];
/* The tables under construction. D162: this module's own memory (CPU 0's cache), not api->alloc's, which is past the cache:
 * they are read and written byte by byte by the core task alone, and core copies what it takes. So are
 * `frame`, `looks` and `film_tables` */
static u8 *block;
static u16 *camera;                         /* the camera's gamma, 3 x 256 */
static s16 (*deltas)[256];                  /* 3 x 256 */
/* [CADCOLOR] home = cc (Studio only, the default): colour recipes go to the stock Color Creator, kept in slot CC_SLOT's
 * data; home = cp: to the home Colour Profile, as before */
#define CC_SLOT 1
static int cc_home;
static u32 shown = OMK_PROF_NONE;           /* the profile whose tables are in force: the camera's own at start */
static u32 shown_gamma = NO_GAMMA;          /* and the camera gamma its gamma part was built on */
static u32 shown_tone = NO_GAMMA;           /* and the camera tone its tone part was laid over */
static u16 *tone;                           /* the camera's tone on Y (256), then the curve over it */
static volatile int dirty;                  /* the tables of a profile changed: publish again */
static int shown_partial;                   /* shown's tables wait for the camera's gamma, tone or mode (from a live view
                                               development): a part is still to come */
/* core.stills_ready (DECISIONS.md D49-D51): Color Creator's and the Colour Profiles' stills wait while the tables of the
 * mode in force are not in force yet, in full; a mode without tables of ours (a profile with nothing set, a stock mode,
 * Natural, a Monochrome Profile) never waits for CADCOLOR */
#define KEY_CC 9                            /* the stills' job keys: om5m2's OM5M2_KEY_COLOR_CREATOR, _COLOR_PROFILE */
#define KEY_CP 11
static const omk_stillready *sready;
static u32 sready_keys = ~0u;
static int key_trace;                      /* [CADCOLOR] trace = on: each library key and the camera's answers as WARN
                                               lines, which reach the card at once (R4-12: a restart left no line) */
static u32 settle_ms, settle_until;         /* [CADCOLOR] settle_ms: no tables for this long after Studio changed the
                                               picture mode (a test of the photo-crash suspect, ROADMAP bug hunt); 0 off */
static void settle(void);
/* C1..C4 recall (custom.h, core API 39): the links, the base kept on entering the custom modes, the poll's track */
static int custom_on;
static struct cm_state cm_links[CM_SLOTS], cm_base[PROFILES];
static struct cm_track cm_t;
static u8 cm_buf[CM_FILE_MAX];
static volatile int cm_job;                 /* 1: CUSTOM.DAT to be written */
static volatile int cur_job;                /* 1: CURRENT.DAT to be written (Studio: no store) */
static u8 cur_buf[CM_FILE_MAX];
static signed char own_x[PROFILES][RX_COUNT];   /* the effects last given per profile (effects_of) */
static int grain_ready;                     /* grain_types has read the card's tiles */
static s16 grain_tile[RX_GRAIN_TYPES];      /* each grain type's tile: its number in the core's grain_list, -1 not on
                                               the card (the core's first tile then) */
/* See-through's preview: the workspace draft's table part in place of profile preview_k's (-1 none). Written by the GUI
 * task between frames, read by the core task's step; a torn read lasts one step (dirty is set again after it) */
static prof_t preview;
static volatile int preview_k = -1;
static volatile int raw_on;                 /* a RAW edit in Play is under way (rawedit.h): it may hold the preview ... */
static volatile u32 raw_gen;                /* ... and its look's number at CADDRV (raw_look), 0 none */
static volatile int raw_mono_on;            /* ... a monochrome one: no tables of ours */
/* A photo's RAW being developed under Studio (photoraw.h): its look's tables in place of profile photo_k's, -1 none. The core
 * task's, which publishes; Live View is behind the photo */
static prof_t photo_p;
static int photo_k = -1;
static const prof_t *settings(u32 n)
{
    return (int)n - 1 == photo_k ? &photo_p : (int)n - 1 == preview_k ? &preview : &prof[n - 1];
}

/* Looks: the file's, and per profile the look it holds (stored as {index + 1, name}; 0 - none) */
typedef struct {
    u8 index;                               /* look + 1; 0 - none */
    char name[LOOK_NAME];
} held_t;
static look_t *looks;
static int nlooks;
static held_t held[PROFILES];
static volatile u8 stepped[PROFILES];       /* the look the last INFO wrote, + 1 (GUI task only), ahead of `held` */
static omk_store *store;                    /* never opened since 2026-12-10 (the compact shelf's looks held): Studio keeps
                                               CURRENT.DAT; left for the paths that test it */
/* Studio's visits (core API 27 visits, 28 / 30 drawing): on unless [CADCOLOR] studio = off or no drawing buffer */
static int shelf_on;
static struct shelf view;                   /* Codex's visit state (shelf.h); open while our visit is */
static u32 visit;                           /* core's generation of the open visit, 0 none */
static u32 tail;                            /* OK or MENU taken last: its release (and OK's hold) are taken too */
/* Core API 33: the control panel's Picture Mode cell opens Studio directly ([CADCOLOR] scp = on, the default with
 * STUDIO.BIN; scp = off keeps the camera's own screen there) */
static int scp_on;
static int from_scp;                        /* the open visit came from the control panel: OK applies and goes to shooting */
static int no_dest;                         /* opened over a mode that is no Colour Profile: nothing to apply to yet */
static u8 *frame;                           /* SHELF_FRAME_MAX: the display list core copies */
/* The GUI owns the current archive; the core task writes a frozen pending copy. */
static int studio_on, imported, archive_writable;
/* D111: the film presets of OMKIT\FILMLOOK (film.h) as looks of their own: after the bank's looks (0..bank_n-1), before the
 * copies (from `imported` on) */
static int bank_n;
static struct film films[FILM_MAX];
static int films_n;                         /* the files listed */
static int film_looks;                      /* ... of them shown as looks (0 with ui = classic) */
static const omk_folder *folder;            /* core.folder_read, 0 without it */
static u8 *film_tables;                     /* the block of film film_have (OMK_ISPB_SIZE) */
static u32 film_on;                         /* the film in the tables the ISP has now, 0 none (sk_probe) */
static u32 film_have, film_bad;             /* film_bad: not there or not usable, not asked again until Studio opens */
static int film_at(int i){return i>=bank_n && i<bank_n+film_looks?i-bank_n:-1;}   /* look i's place in films, -1 none */
static signed char own_shift[PROFILES][2];             /* the WB shift it sets, 0 none (photonote.h) */
static signed char own_cells[PROFILES][FILM_CELLS];    /* what each profile's look sets of FILM_CELLS */
static struct studio_archive library, pending_library;
static volatile unsigned studio_apply_job; /* index + 1 in low byte; slot in high byte; APPLY_VALUES: applied_values */
#define APPLY_VALUES 0x10000u
static struct recipe applied_values;        /* what Save and apply wrote, for the core task (with studio_apply_job) */
static char applied_name[LOOK_NAME + 1];
static signed char copy_values[STUDIO_COPIES][EV_COUNT];
static signed char copy_x[STUDIO_COPIES][RX_COUNT];    /* each copy's recipe format v2 fields (recipemix.h) */
static struct rx_curve copy_curve[STUDIO_COPIES];  /* each copy's freeform tone curve, n 0 none */
static struct recipe *bank_recipes;         /* the looks of RECIPES.TXT or of an OM-3 or E-P7 file (lookbank.h), whole recipes; 0: ours */
static struct rx_curve draft_curve;           /* the next queued copy's curve */
static signed char draft_x[RX_COUNT];       /* the next queued copy's format v2 fields, as ed.v its settings */
static volatile int archive_job; /* 0 idle, 1 queued, 2 verified, -1 failed, 3 being taken over by the core task */
static volatile int job_claim;                /* the core task looks whether to take it over: the UI task leaves it alone */
static u32 job_visit;
/* What the queued archive write does. Delete moves later copies down one index: favourites (`fav`) and each
 * profile's applied index follow them when the write is verified. An applied copy keeps its settings (own[k]) */
enum { OP_STAR, OP_COPY, OP_RENAME, OP_DELETE, OP_REPLACE, OP_HOME };
static int archive_op, op_index;
static volatile int renamed;                  /* a rename is on the card: the look's index + 1, for the core task (renamed_step) */
static char renamed_was[LOOK_NAME];
static char gone_name[PROFILES][LOOK_NAME+1]; /* the applied copy was deleted: its name, for the library (GUI task) */
/* Monochrome Profiles (mono.h, core API 32): their own library, archive and visit; nothing goes to the ISP service */
static int mono_visit, mono_writable;
static int lib_preview_on=1;               /* [CADCOLOR] lib_preview (R5-16): the strip's look over Live View */
static int mono_preview_on;                 /* [CADCOLOR] mono_preview (R4-9; on by default since 0.13, owner round 12: all live) */
static struct mono_archive mono_lib, mono_pending;
static struct mono_ui mono;
static u8 mono_applied[PROFILES];              /* list index + 1 the profile's cells match (or the last apply), 0 none */
static int mono_own[PROFILES];                 /* its cells were read and match no recipe */
static char mono_gone[PROFILES][LOOK_NAME+1];
static char mono_names[MONO_MAX][SHELF_NAME+1];
static volatile int mono_job;                  /* as archive_job */
static int mono_stay;                       /* the strip (D96): the save under way leaves its look in the tools */
static const char *mono_said;               /* what is said when that was a copy */
static u32 mono_job_visit;
static struct mono_ui mono_job_ui,mono_resume;
static int mono_saved_slot=-1,mono_keep; /* 1 interrupted, 2 applied without a verified save, 3 left unsaved */
static int mono_left;                       /* the queued save is a leave (R4-9): not applied */
static char draft_name[LOOK_NAME+1];
static int copy_origin;
static int restore_to=-1;                  /* Restore card version: the look the cursor goes back to */
static struct studio_style style;
static int paste_src = -1;                  /* SH_PASTE: the recipe whose tool settings OK pastes */
static char paste_text[32];
static struct ws_draft wsd;                 /* the workspace's recipe (workspace.h) */
static struct studio_blend save_blend;      /* what the next queued copy was blended from (on 0: a plain recipe) */
typedef char ws_adj_fits[WP_COUNT==STUDIO_ADJ?1:-1];
static struct lib_list lib;                 /* the library list (liblist.h), rebuilt before each use */
static int lib_scroll, mono_item, mono_scroll;
static int ws_keep;                         /* a changed draft waits for the next visit (spec 6.4): 1 kept, 2 applied
                                             * but not saved */
static int copy_applied = -1;               /* Save new and apply: the profile that holds the copy being saved */
/* Auto-apply and auto-save (owner round 13, 2026-12-10: "you amend stuff and it auto saves", as the camera's own menus):
 * each change to the draft is put in force on its slot at once (live: values, tables, effects, Color Creator's values;
 * the camera's WB in the next OK press, FW-4), and saved to the library when a tool is left (MENU) or the visit ends */
static volatile int live_due;               /* key -> core task: live_values for slot live_k; an apply asked for later replaces it */
static struct recipe live_values, live_now;
static u32 live_k;
static int live_on;                         /* Color Creator's values are the draft's (live_look), not the held recipe's */
static look_t live_look;
static int ws_autosave;                     /* the save under way is the workspace's own: the page stays */
static int ws_op;                           /* the save under way came from the workspace (its src follows a new copy) */
static unsigned ws_gen, commit_gen;         /* changes made; the change the save under way holds */
static unsigned ws_id, commit_id;           /* drafts opened; the draft the save under way is of */
static volatile int ws_commit_due;          /* a save waits for the card (or for the visit to end) */
static int ws_autosave_on = 1;              /* saved when a tool is left (the host tests' older flows turn it off) */
static s16 wb_sent[5] = {-1};               /* the WB last written to the camera: mode, Kelvin, on, A-B, G-M */
static char shelf_names[LOOK_MAX+FILM_MAX+STUDIO_COPIES][SHELF_NAME + 1];
static prof_t ini[PROFILES];                /* the settings OMKIT.INI gives */
/* The editor (phase 7b): INFO on the open shelf edits the profile's own settings; OK keeps them (key 4 + k in the store,
 * ahead of the look's Hue / Lightness and the INI's), until a look is applied to that profile */
typedef struct {
    u8 on;
    signed char v[EV_COUNT];
} own_t;
static own_t own[PROFILES];
static struct rx_curve own_curve[PROFILES]; /* its freeform tone curve (not in the store record: its size stays) */
static struct edit ed;                      /* the draft's settings (EV_*) */

static void read_range(u32 p, const char *what, signed char *out, u32 n, int min, int max)
{
    char key[16] = "cpN_";
    const char *text;
    u32 i;

    key[2] = (char)('1' + p);
    for (i = 0; what[i] && i < 10; i++)
        key[4 + i] = what[i];
    key[4 + i] = 0;
    text = api->cfg_str(self, key, "");
    if (col_parse_range(text, out, n, min, max))
        api->log(self, OMK_LOG_WARN, "%s = %s: not %u values %d..%d, all 0", key, text, n, min, max);
}

/* The WB shift look l sets: 0, 0 without one */
static void shift_of(const look_t *l, signed char *ab, signed char *gm)
{
    *ab = l && l->wb_on ? l->wb_ab : 0;
    *gm = l && l->wb_on ? l->wb_gm : 0;
}

/* What look l sets beside CADCOLOR's own settings, kept for profile k */
static void own_of(u32 k, const look_t *l)
{
    film_cells(l, own_cells[k]);
    shift_of(l, &own_shift[k][0], &own_shift[k][1]);
}

static int hsl_set(const prof_t *p)
{
    return col_any(p->hue, COL_COLOURS) || col_any(p->light, COL_COLOURS);
}

/* R5-25: the recipe's camera base (x: its format v2 fields, 0 none: Natural) */
static void base_from(prof_t *p, const signed char *x)
{
    for (u32 i = 0; i < 3; i++)
        p->base[i] = x ? x[RX_BASE + i] : 0;
    for (u32 i = 0; i < RX_RGB_N; i++)      /* the R G B curves too: the recipe's fields the tables use */
        p->rgb[i] = x ? x[RX_RGB + i] : 0;
    for (u32 i = 0; i < RX_GRADE_N; i++)
        p->grade[i] = x ? x[RX_GRADE + i] : 0;
    p->film = x ? film_id_get(x + RX_FILM) : 0;
}

/* D240: what the photos' note takes of a recipe beside the settings of the tables */
static void rest_from(prof_t *p, const signed char *x, int sharp)
{
    for (u32 i = 0; i < RX_COUNT; i++)
        p->look_x[i] = x ? x[i] : 0;
    p->look_sharp = (signed char)sharp;
}

/* Whether the base is not the Colour Profile's own (Natural) */
static int base_set(const prof_t *p)
{
    signed char x[RX_COUNT];

    for (u32 i = 0; i < RX_COUNT; i++)
        x[i] = 0;
    for (u32 i = 0; i < 3; i++)
        x[RX_BASE + i] = p->base[i];
    return !p->mono_on && rx_base_share(x, RXB_NATURAL) < RX_BASE_MIX_MAX;
}
/* ... and used. Round 28: not offered - Natural, whatever a recipe holds */
static int base_on(const prof_t *p)
{
    return ws_base_on && base_set(p);
}

static int tone_set(const prof_t *p)
{
    int any = col_tone_deltas(p->tints, p->grade, p->blacks, p->whites, p->balance, deltas);
    return col_rgb_deltas(p->rgb, deltas) | any;   /* the R G B curves on the same gamma part */
}

static int any_set(const prof_t *p)
{
    return hsl_set(p) || col_any(p->mix, COL_MIX) || tone_set(p) || p->curve.n || p->wb_ab || p->wb_gm || base_on(p) || p->film;
}

/* R5-25: the camera base's mode codes (core API 45) by enum rx_base */
static const u8 base_mode[RXB_COUNT] = {OMK_BASE_NATURAL, OMK_BASE_VIVID, OMK_BASE_MUTED, OMK_BASE_PORTRAIT};
static s16 base_tone[256];                  /* the base's tone over Natural's at the camera's contrast, on Y */
static u16 base_gain[2];                    /* the Cb, Cr gains it gives: the camera's own x the base's over Natural's */
static u32 base_logged;                     /* the job's mode code last logged */

/* The camera base of p as base_tone and base_gain (core API 45: the camera's own choice for its last job, Natural's and
 * the base's modes, their shares blended): an id of it, or NO_GAMMA - none, or not known yet (no job seen) */
static u32 camera_base(const prof_t *p)
{
    static u16 t[3][256];                   /* static: the core task's stack */
    u16 g[3][4];
    u32 code = 0, id = 0x9e3779b9u, kind = OMK_ISP_STILLS;
    int m = p->base[2], rc, k;

    if (!base_on(p))
        return NO_GAMMA;
    rc = api->isp_mode_base(self, kind, OMK_BASE_NATURAL, t[0], g[0], &code);
    if (rc) {
        kind = OMK_ISP_LIVE;
        rc = api->isp_mode_base(self, kind, OMK_BASE_NATURAL, t[0], g[0], &code);
    }
    if (!rc)
        rc = api->isp_mode_base(self, kind, base_mode[p->base[0] % RXB_COUNT], t[1], g[1], 0);
    if (!rc)
        rc = api->isp_mode_base(self, kind, base_mode[p->base[1] % RXB_COUNT], t[2], g[2], 0);
    if (code != base_logged) {
        base_logged = code;
        api->log(self, OMK_LOG_INFO, "camera base: the camera's mode %u, code %d", code, rc);
    }
    if (rc || !g[0][0] || !g[0][1])
        return NO_GAMMA;
    m = m < 0 ? 0 : m > RX_BASE_MIX_MAX ? RX_BASE_MIX_MAX : m;
    for (u32 i = 0; i < 256; i++) {
        s32 d = (RX_BASE_MIX_MAX - m) * ((s32)t[1][i] - t[0][i]) + m * ((s32)t[2][i] - t[0][i]);
        base_tone[i] = (s16)(d >= 0 ? (d + 5) / 10 : -((-d + 5) / 10));
        id = (id ^ (u16)base_tone[i]) * 16777619u;
    }
    for (k = 0; k < 2; k++) {
        u32 own = (u32)((RX_BASE_MIX_MAX - m) * g[1][k] + m * g[2][k]);
        u32 v = g[0][2 + k];                /* the camera's own gain of this job */
        v = (v * own + 5u * g[0][k]) / (10u * g[0][k]);
        base_gain[k] = (u16)(v < 64 ? 64 : v > 1023 ? 1023 : v);
        id = (id ^ base_gain[k]) * 16777619u;
    }
    return id == NO_GAMMA ? 0 : id;
}

/* The camera tone's id for the tone part (the camera base and the curve laid over it in `tone`), or NO_GAMMA: neither,
 * or the camera's tone not known yet (core API 37): without it the part would replace the camera's contrast, so none
 * is sent. based: camera_base gave base_tone */
static u32 camera_tone(const prof_t *p, int based)
{
    static u16 nodes[256];                  /* static: the core task's stack */
    int curve = p->curve.n && !rc_check(&p->curve);
    u32 id;

    if (!curve && !based)
        return NO_GAMMA;
    if (api->isp_camera_tone(self, OMK_ISP_STILLS, tone, &id) && api->isp_camera_tone(self, OMK_ISP_LIVE, tone, &id))
        return NO_GAMMA;
    if (based)
        for (u32 i = 0; i < 256; i++) {
            s32 v = (s32)tone[i] + base_tone[i];
            tone[i] = (u16)(v < 0 ? 0 : v > 1023 ? 1023 : v);
        }
    if (curve) {
        rc_nodes(&p->curve, tone, nodes);
        for (u32 i = 0; i < 256; i++)
            tone[i] = nodes[i];
    }
    return id == NO_GAMMA ? 0 : id;
}

/* The picture mode the tables follow: the active profile; home = cc, Color Creator while it is stored (core API 35) */
static u32 mode_now(void)
{
    return cc_home ? cad->pm_mode() : api->prof_get();
}

/* The slot (0-based) whose settings a mode's tables come from: Color Creator's are CC_SLOT's */
static u32 slot_of(u32 mode)
{
    return mode == OMK_PROF_CC ? CC_SLOT : OMK_PROF_NUM(mode) - 1;
}

/* The profile (or Color Creator) whose settings apply, or OMK_PROF_NONE. home = cc: only Color Creator, the Colour
 * Profiles render as the camera's own */
static u32 target(u32 active)
{
    u32 n;

    if (photo_k >= 0)
        return OMK_PROF_COLOR((u32)photo_k + 1);
    if (preview_k >= 0)                     /* see-through: the draft over the mode in use, whichever it is */
        return cc_home ? OMK_PROF_CC : OMK_PROF_COLOR((u32)preview_k + 1);
    if (cc_home)
        return active == OMK_PROF_CC && any_set(settings(CC_SLOT + 1)) ? active : OMK_PROF_NONE;
    if (active == OMK_PROF_NONE || active == OMK_PROF_CC || OMK_PROF_IS_MONO(active))
        return OMK_PROF_NONE;
    n = OMK_PROF_NUM(active);
    if (n < 1 || n > PROFILES || !any_set(settings(n)))
        return OMK_PROF_NONE;
    return active;
}

/* The camera gamma's id for the gamma part (and the tables in `camera`), or NO_GAMMA: no tone, or not known yet */
static u32 camera_gamma(const prof_t *p)
{
    u32 id;

    if (!tone_set(p))
        return NO_GAMMA;
    if (api->isp_camera_gamma(self, OMK_ISP_STILLS, camera, &id) &&
        api->isp_camera_gamma(self, OMK_ISP_LIVE, camera, &id))
        return NO_GAMMA;
    return id == NO_GAMMA ? 0 : id;
}

/* The stills of `wanted` wait while its tables are not in force in full (core.stills_ready); 0 - none wait */
static void ready_hold(u32 wanted)
{
    u32 keys = 0;

    if (!sready)
        return;
    if (wanted != OMK_PROF_NONE && (wanted != shown || dirty || shown_partial))
        keys = OMK_STILLREADY_KEY(wanted == OMK_PROF_CC ? KEY_CC : KEY_CP);
    if (keys != sready_keys && !sready->hold(self, keys))
        sready_keys = keys;
}

static void publish_tables(u32 wanted);
static int tables_refused;                  /* the last ones given: the camera's own are in force */
static void note_put(u32 wanted);

/* Publish for `wanted` unless it is in force; a refusal as too soon (-2) is tried again at the next step. Then the
 * stills' hold follows. The photos' note (D130) goes first: a still that starts now waits for these tables */
static void publish(u32 wanted)
{
    note_put(wanted);
    publish_tables(wanted);
    ready_hold(wanted);
    note_put(wanted);                       /* the tables refused, or a film that could not be read: known now */
}

/* The card is not ours to read now: a picture is being written. Not while a still waits for these tables (core.stills_ready):
 * it counts as one being written and would wait for the film, the film for it (core's own rule, stillready_card_wait) */
static int film_card_wait(void)
{
    omk_stillready_state s;

    if (!api->card_busy())
        return 0;
    if (!sready || !sready->state)
        return 1;
    s.waiting = 0;
    sready->state(&s);
    return !s.waiting;
}

/* Core task: film id's block into film_tables. 1 - there; 0 - none (not on the card, not usable: logged once); -1 - later */
static int film_get(u32 id)
{
    const char *why = "not on the card";
    const u8 *b = 0;
    omk_file *f;
    int at;

    if (!id || film_bad == id)
        return 0;
    if (film_have == id)
        return 1;
    at = film_find(films, films_n, id);
    if (at >= 0 && film_card_wait())
        return -1;
    if (!film_tables) {
        static u32 film_mem[OMK_ISPB_SIZE / 4];
        film_tables = (u8 *)film_mem;
    }
    if (at >= 0 && (f = folder->open(self, FILM_FOLDER, films[at].file)) != 0) {
        u32 n = api->file_read(f, rec_buf, FILM_FILE_MAX < REC_BUF ? FILM_FILE_MAX : REC_BUF);
        api->file_close(f);
        b = film_block(rec_buf, n, &why);
    }
    if (!b) {
        film_bad = id;
        api->log(self, OMK_LOG_WARN, "film %s (%08x): %s; the camera's own colours under the recipe",
                 at >= 0 ? films[at].file : "?", id, why);
        return 0;
    }
    for (u32 i = 0; i < OMK_ISPB_SIZE; i++)
        film_tables[i] = b[i];
    film_have = id;
    return 1;
}

/* The film's block with p's settings over it, whole: nothing of it waits for the camera's own tables */
static void film_put(const prof_t *p)
{
    static u16 nodes[256];                  /* static: the core task's stack */
    s16 m[9];
    int mix;

    for (u32 i = 0; i < OMK_ISPB_SIZE; i++)
        block[i] = 0;
    mix = col_put_mix_wb_k(block, p->mix, p->wb_ab, p->wb_gm, 128 + p->wb_kr, 128 + p->wb_kb);
    for (u32 i = 0; i < 9; i++)
        m[i] = (s16)omk_ispb_u16(block, OMK_ISPB_MATRIX + 2 * i);
    for (u32 i = 0; i < OMK_ISPB_SIZE; i++)
        block[i] = film_tables[i];
    if (mix)
        film_matrix(block, m);
    film_tone(block, p->cells);             /* on the film's gamma: before the tints change it */
    if (p->curve.n && !rc_check(&p->curve)) {
        film_tone_get(block, tone);
        rc_nodes(&p->curve, tone, nodes);
        col_put_tone(block, nodes);
    }
    film_sectors(block, p->hue, p->light, p->cells);
    if (tone_set(p)) {                      /* fills `deltas` */
        film_gamma_get(block, camera);
        col_put_gamma(block, camera, (const s16 (*)[256])deltas);
    }
}

static void publish_tables(u32 wanted)
{
    const prof_t *p = 0;
    u32 gamma = NO_GAMMA, tone_id = NO_GAMMA, based = NO_GAMMA, i;
    int rc, film = 0, changed = dirty;

    if (changed)                            /* taken before the settings are read (D160): a key's change from here on is */
        dirty = 0;                          /* the next step's, not lost with this one's */
    __asm__ volatile("" ::: "memory");
    if (wanted != OMK_PROF_NONE) {
        p = settings(slot_of(wanted) + 1);
        film = p->film && !p->mono_on ? film_get(p->film) : 0;
    }
    if (film < 0) {                         /* the card is busy: the next step */
        dirty = 1;
        return;
    }
    if (film)
        gamma = tone_id = p->film == NO_GAMMA ? 0 : p->film;
    else if (p) {
        gamma = camera_gamma(p);            /* also fills `deltas` and `camera` */
        based = camera_base(p);             /* R5-25: also fills base_tone and base_gain */
        tone_id = camera_tone(p, based != NO_GAMMA);   /* also fills `tone` */
        if (tone_id != NO_GAMMA && based != NO_GAMMA)
            tone_id = (tone_id ^ based) == NO_GAMMA ? 0 : tone_id ^ based;
    }
    if (wanted == shown && gamma == shown_gamma && tone_id == shown_tone && !changed)
        return;
    if (settle_until && (int)(api->ms() - settle_until) < 0) {   /* held back after a mode change: the next step */
        dirty = 1;
        return;
    }
    settle_until = 0;
    if (!p) {
        rc = api->isp_override(self, 0, 0);
    } else if (film) {
        film_put(p);
        rc = api->isp_override(self, block, OMK_ISPB_SIZE);
    } else {
        for (i = 0; i < OMK_ISPB_SIZE; i++)
            block[i] = 0;
        if (hsl_set(p))
            col_put_hsl(block, p->hue, p->light);
        if (p->mono_on)
            col_put_mono(block, p->mono_filter, p->mono_level);
        else
            col_put_mix_wb_k(block, p->mix, p->wb_ab, p->wb_gm, 128 + p->wb_kr, 128 + p->wb_kb);
        if (gamma != NO_GAMMA) {
            tone_set(p);
            col_put_gamma(block, camera, (const s16 (*)[256])deltas);
        }
        if (tone_id != NO_GAMMA)
            col_put_tone(block, tone);
        if (based != NO_GAMMA && !p->mono_on)
            col_put_gains(block, base_gain[0], base_gain[1]);
        rc = block[OMK_ISPB_PRESENT] ? api->isp_override(self, block, OMK_ISPB_SIZE) : api->isp_override(self, 0, 0);
    }
    if (rc == -2) {
        dirty = 1;
        return;
    }
    if (rc)
        api->log(self, OMK_LOG_ERROR, "colour tables refused, code %d", rc);
    else if (!p)
        api->log(self, OMK_LOG_INFO, "the camera's own colour tables");
    else if (film)
        api->log(self, OMK_LOG_INFO, "color profile %u: colour tables on, film %08x", slot_of(wanted) + 1, p->film);
    else
        api->log(self, OMK_LOG_INFO, "%s %u: colour tables on%s%s%s", wanted == OMK_PROF_CC ? "color creator, slot" :
                 "color profile", slot_of(wanted) + 1,
                 gamma != NO_GAMMA ? ", with tone" : tone_set(p) ? ", tone when the camera's gamma is known" : "",
                 tone_id != NO_GAMMA ? ", with curve" : p->curve.n ? ", curve when the camera's tone is known" : "",
                 based != NO_GAMMA ? ", on a camera base" : base_on(p) ? ", base when the camera's mode is known" : "");
    tables_refused = rc != 0;
    shown = wanted;                         /* a refusal is not tried again for the same profile and gamma */
    film_on = !rc && p && film ? p->film : 0;
    shown_gamma = gamma;
    shown_tone = tone_id;
    shown_partial = !rc && p && !film && ((gamma == NO_GAMMA && tone_set(p)) || (tone_id == NO_GAMMA && p->curve.n) ||
                                 (based == NO_GAMMA && base_on(p)));
}

/* A profile's settings as the editor's draft, and back */
static void pack(const prof_t *p, signed char v[EV_COUNT])
{
    u32 i;

    for (i = 0; i < COL_COLOURS; i++) {
        v[EV_HUE + i] = p->hue[i];
        v[EV_LIGHT + i] = p->light[i];
    }
    for (i = 0; i < COL_MIX; i++)
        v[EV_MIX + i] = p->mix[i];
    for (i = 0; i < COL_TINTS; i++)
        v[EV_TINTS + i] = p->tints[i];
    v[EV_BALANCE] = p->balance;
    v[EV_BLACKS] = p->blacks;
    v[EV_WHITES] = p->whites;
}

static void unpack(const signed char v[EV_COUNT], prof_t *p)
{
    u32 i;

    for (i = 0; i < COL_COLOURS; i++) {
        p->hue[i] = v[EV_HUE + i];
        p->light[i] = v[EV_LIGHT + i];
    }
    for (i = 0; i < COL_MIX; i++)
        p->mix[i] = v[EV_MIX + i];
    for (i = 0; i < COL_TINTS; i++)
        p->tints[i] = v[EV_TINTS + i];
    p->balance = v[EV_BALANCE];
    p->blacks = v[EV_BLACKS];
    p->whites = v[EV_WHITES];
}

/* Profile k's settings: its own (the editor's), else the INI's with its look's Hue and Lightness */
/* R5-9 experiment ([CADCOLOR] cc_mono = red, ...; off by default): Color Creator rendered as monochrome through Studio's
 * own tables (the filter as the matrix's grey rows, col_put_mono), whatever recipe it holds - does the stock Color
 * Creator's still stay clean fully desaturated? -1 off, else the filter's value (mono.c) */
static int cc_mono = -1;
/* R5-9 ([CADCOLOR] mono_home = cc, under home = cc): a Monochrome recipe applied to Color Creator. mono_of: what each
 * profile holds (CURRENT.DAT keeps it); next_mono: given with the next apply_recipe, applied_mono: the one queued */
static int mono_cc;
static struct cm_mono mono_of[PROFILES], next_mono, applied_mono;
static const signed char tone_colour[5] = {0, 1, 7, 5, 10};   /* None, Sepia, Blue, Purple, Green on the wheel */
static void cc_mono_over(u32 k)
{
    prof[k].mono_on = 0;                    /* only ever set here: a colour recipe after a mono one is colour again */
    if (k != CC_SLOT || !cc_home)
        return;
    if (mono_of[k].on) {                    /* the filter as the grey rows, the toning as the tints (as the preview) */
        int t = mono_of[k].toning;
        prof[k].mono_on = 1;
        prof[k].mono_filter = mono_of[k].filter;
        prof[k].mono_level = mono_of[k].level;
        for (int i = 0; i < 3; i++) {
            prof[k].tints[2 * i] = t > 0 && t < 5 ? tone_colour[t] : 0;
            prof[k].tints[2 * i + 1] = t > 0 && t < 5 ? 3 : 0;
        }
    } else if (cc_mono >= 0) {
        prof[k].mono_on = 1;
        prof[k].mono_filter = (signed char)cc_mono;
        prof[k].mono_level = 2;
    }
}
static void look_wb_of(int i, signed char *x);
static void use_look(u32 k)
{
    u32 i;

    if (own[k].on) {
        unpack(own[k].v, &prof[k]);
        prof[k].curve = own_curve[k];
        base_from(&prof[k], own_x[k]);
        for (i = 0; i < FILM_CELLS; i++)
            prof[k].cells[i] = own_cells[k][i];
        prof[k].shot_ab = own_shift[k][0];
        prof[k].shot_gm = own_shift[k][1];
        rest_from(&prof[k], own_x[k], own[k].v[EV_SHARP]);
        cc_mono_over(k);
        return;
    }
    prof[k] = ini[k];
    if (held[k].index && held[k].index <= (u32)nlooks)
        for (i = 0; i < COL_COLOURS; i++) {
            prof[k].hue[i] = looks[held[k].index - 1].hue[i];
            prof[k].light[i] = looks[held[k].index - 1].light[i];
        }
    if (held[k].index && held[k].index <= (u32)nlooks) {
        const look_t *l = &looks[held[k].index - 1];
        signed char x[RX_COUNT];

        shift_of(l, &prof[k].shot_ab, &prof[k].shot_gm);
        film_cells(l, prof[k].cells);       /* no film: the tables have none of them */
        for (i = 0; i < RX_COUNT; i++)
            x[i] = 0;
        look_wb_of(held[k].index - 1, x);
        rest_from(&prof[k], x, l->sharpness);
    }
    cc_mono_over(k);
}

static int same_name(const char *a, const char *b)
{
    u32 i;

    for (i = 0; i < LOOK_NAME; i++)
        if (a[i] != b[i])
            return 0;
        else if (!a[i])
            return 1;
    return 1;
}

#include "notes.h"

/* A slot's name from t, without the blanks a name being typed or made up is filled with (D163): with them a recipe just
 * saved was not found by its name at the next start, and its profile was no longer said to hold it */
static void held_name(char *to, const char *t)
{
    u32 n = 0;

    while (n < LOOK_NAME && t[n])
        n++;
    while (n && t[n - 1] == ' ')
        n--;
    for (u32 i = 0; i < LOOK_NAME; i++)
        to[i] = i < n ? t[i] : 0;
}

/* What a slot is called in the log: Color Creator's under home = cc */
static const char *dest_word(void)
{
    return cc_home ? "color creator, slot" : "color profile";
}

/* The stills' Sharpness below -2 for slot k (core API 29), 0 to clear. None under home = cc: the slot is Color
 * Creator's, whose Sharpness is not written, and the Colour Profiles keep the camera's own */
/* Halation, glow and grain of the recipe slot k holds (x: its format v2 fields, 0 none), on that picture mode's stills
 * (core API 38): Color Creator's under home = cc, else Colour Profile k + 1's. Radius and threshold as steps over
 * OMKIT.INI's [optics]; grain with its colour noise on the first tile */
static void fx_send(u32 k, const signed char *x);
static void effects_of(u32 k, const signed char *x)
{
    if (k < PROFILES)
        for (u32 i = 0; i < RX_COUNT; i++)
            own_x[k][i] = x ? x[i] : 0;
    fx_send(k, x);
}

/* The effects of x (0: none) as CADDRV takes them */
static omk_prof_fx fx_of(const signed char *x)
{
    omk_prof_fx fx;

    for (u32 i = 0; i < sizeof(fx); i++)
        ((u8 *)&fx)[i] = 0;
    fx.tile = -1;
    if (x && ws_effects_on) {               /* round 28: the stills-only effects off unless [CADCOLOR] effects = on */
        fx.optics[OMK_OPTICS_HALATION] = (u8)(x[RX_HALATION] < 0 ? 0 : x[RX_HALATION] > 5 ? 5 : x[RX_HALATION]);
        fx.optics[OMK_OPTICS_BLOOM] = (u8)(x[RX_GLOW] < 0 ? 0 : x[RX_GLOW] > 5 ? 5 : x[RX_GLOW]);
        for (u32 i = 0; i < 2; i++) {       /* radius and threshold steps over OMKIT.INI [optics]'s */
            int g = x[RX_GLOW + 1 + i], h = x[RX_HALATION + 1 + i];
            fx.shape[i] = (signed char)(g < -RX_SHAPE ? -RX_SHAPE : g > RX_SHAPE ? RX_SHAPE : g);
            fx.shape[2 + i] = (signed char)(h < -RX_SHAPE ? -RX_SHAPE : h > RX_SHAPE ? RX_SHAPE : h);
        }
        fx.clarity = (signed char)(x[RX_CLARITY] < -RX_CLARITY_MAX ? -RX_CLARITY_MAX :
                                   x[RX_CLARITY] > RX_CLARITY_MAX ? RX_CLARITY_MAX : x[RX_CLARITY]);
    }
    if (x) {                                /* R5-42: the vignette and the ND show in Live View too (core 0073) */
        fx.shading = (signed char)(x[RX_SHADING] < -RX_CLARITY_MAX ? -RX_CLARITY_MAX :
                                   x[RX_SHADING] > RX_CLARITY_MAX ? RX_CLARITY_MAX : x[RX_SHADING]);
        if (x[RX_GND] && !rx_check(x)) {  /* core API 42 (0034): the graduated ND */
            int a = x[RX_GND] < 0 ? -x[RX_GND] : x[RX_GND];
            fx.gnd = (u8)(a | (x[RX_GND] < 0 ? 0x80 : 0));
            fx.gnd_line = (u8)(50 + 5 * x[RX_GND_LINE]);
            fx.gnd_shape = (u8)(x[RX_GND_EDGE] | ((u32)(2 * x[RX_GND_TILT]) << 2 & 0xfc));
        }
        /* core API 50 (0074): the ART filters' Pin Hole and White Edge */
        fx.pinhole = (u8)(x[RX_PINHOLE] < 0 ? 0 : x[RX_PINHOLE] > RX_ART_MAX ? RX_ART_MAX : x[RX_PINHOLE]);
        fx.white_edge = (u8)(x[RX_WHITE_EDGE] < 0 ? 0 : x[RX_WHITE_EDGE] > RX_ART_MAX ? RX_ART_MAX : x[RX_WHITE_EDGE]);
        /* core API 51; round 49: art_effects only; rounds 53/54: all but Star Light always (core 0080, 0081) */
        fx.art = (u8)(x[RX_ART] <= 0 || x[RX_ART] > RX_ART_EFFECTS || (!ws_art_on && ws_art_we(x[RX_ART]) >= WE_GATED) ? 0 :
                      x[RX_ART]);
    }
    if (x) {
        if (x[RX_GRAIN] > 0 && x[RX_GRAIN] <= RX_GRAIN_MAX) {     /* film grain: no colour noise (owner, round 22; a
                                                                     recipe's RX_GRAIN_COLOUR is kept, not sent) */
            fx.grain = (u8)x[RX_GRAIN];
            if (grain_ready && x[RX_GRAIN_TYPE] >= 0 && x[RX_GRAIN_TYPE] < RX_GRAIN_TYPES)
                fx.tile = grain_tile[x[RX_GRAIN_TYPE]];
        }
    }
    return fx;
}

/* Round 49: the effects of x on slot k's picture mode, own_x not changed (a preview's, effects_of's) */
static void fx_send(u32 k, const signed char *x)
{
    omk_prof_fx fx = fx_of(x);
    int rc;

    rc = cad->prof_effects(self, cc_home ? OMK_PROF_CC : OMK_PROF_COLOR(k + 1), &fx);
    if (rc && (fx.optics[0] || fx.optics[1] || fx.grain || fx.clarity || fx.shading || fx.gnd || fx.pinhole || fx.white_edge || fx.art))
        api->log(self, OMK_LOG_WARN, "%s %u: effects kept, not rendered (%d)", dest_word(), k + 1, rc);
}

/* Two tile file names the same up to the extension, any case ("CLASS400.GRN", "class400") */
static int same_tile(const char *a, const char *b)
{
    for (u32 i = 0; i < 13; i++) {
        char x = a[i] == '.' ? 0 : a[i], y = b[i] == '.' ? 0 : b[i];
        if (x >= 'a' && x <= 'z')
            x = (char)(x - 32);
        if (y >= 'a' && y <= 'z')
            y = (char)(y - 32);
        if (x != y)
            return 0;
        if (!x)
            return 1;
    }
    return 1;
}

/* The grain types' tiles (round 21): the card's OMKIT/GRAIN by name. Takes the grain service (module_init only) */
static void grain_types(void)
{
    static char files[OMK_GRAIN_TILES][13];
    u32 n = api->grain_list(self, files, OMK_GRAIN_TILES), found = 0;

    for (u32 t = 0; t < RX_GRAIN_TYPES; t++) {
        grain_tile[t] = -1;
        for (u32 i = 0; i < n && i < OMK_GRAIN_TILES; i++)
            if (same_tile(files[i], rx_grain_files[t])) {
                grain_tile[t] = (s16)i;
                found++;
                break;
            }
        if (grain_tile[t] < 0 && n)
            api->log(self, OMK_LOG_INFO, "grain type %s: %s not in OMKIT\\GRAIN, the first tile instead",
                     rx_grain_names[t], rx_grain_files[t]);
    }
    grain_ready = 1;
    api->log(self, OMK_LOG_INFO, "effects on stills: grain service taken, %u grain tiles, %u of %u grain types", n,
             found, RX_GRAIN_TYPES);
}

static void sharp_of(u32 k, int v)
{
    if (!cc_home)
        cad->prof_sharp(self, OMK_PROF_COLOR(k + 1), v < -2 ? v : 0);
}

/* C1..C4 recall (custom.h). Profile k's CADCOLOR state, and back (core task) */
static void state_get(u32 k, struct cm_state *s)
{
    s->used = 1;
    s->k = (u8)k;
    s->on = own[k].on;
    s->index = held[k].index;
    for (u32 i = 0; i < LOOK_NAME; i++)
        s->name[i] = held[k].name[i];
    for (u32 i = 0; i < EV_COUNT; i++)
        s->v[i] = own[k].v[i];
    cm_x_set(s, own_x[k]);
    for (u32 i = 0; i < FILM_CELLS; i++)
        s->cells[i] = own_cells[k][i];
    s->curve = own_curve[k];
    s->mono = mono_of[k];
}

/* home = cc (core API 41): the camera settings of the recipe Color Creator holds - its 12 saturations, Contrast, Sharpness
 * and tone - go to the stock Color Creator's own renderer, as a Colour Profile takes them from its cells; CP1-3 stay the
 * camera's. Given at each apply, at a C1-C4 recall and at the start (core does not keep them over a power-off) */
static void cc_give(const look_t *l)
{
    (void)l;                                /* the 0.3.0 line hosts no Color Creator (omkit3/DECISIONS.md D8): cc_home is 0 */
}
static void cc_give_held(void)
{
    u32 i = held[CC_SLOT].index;

    if (i && i <= (u32)nlooks)
        cc_give(&looks[i - 1]);
}

static int stand_in(int i);
/* A film's name changes when a look of that name comes on the card ("Portra 400 2") or goes: the same but for the number */
static int film_named(const char *a, const char *b)
{
    int n[2] = {0, 0};
    const char *t[2] = {a, b};

    for (int j = 0; j < 2; j++) {
        while (n[j] < LOOK_NAME && t[j][n[j]])
            n[j]++;
        if (n[j] > 2 && t[j][n[j] - 2] == ' ' && t[j][n[j] - 1] >= '2' && t[j][n[j] - 1] <= '9')
            n[j] -= 2;
        if (n[j] > LOOK_NAME - 2)
            n[j] = LOOK_NAME - 2;
    }
    for (int i = 0; i < n[0] || i < n[1]; i++)
        if (i >= n[0] || i >= n[1] || a[i] != b[i])
            return 0;
    return 1;
}
/* D114: state s sits on a film, and by its name slot k found a look of the bank, or nothing: the film itself, or the
 * recipe standing in for it */
static void film_held(u32 k, const struct cm_state *s)
{
    signed char x[RX_COUNT];
    u32 id;
    int at;

    cm_x_get(s, x);
    id = film_id_get(x + RX_FILM);
    if (!s->on || !s->index || !id || held[k].index > bank_n)
        return;
    at = film_find(films, film_looks, id);
    if (at < 0 || !film_named(s->name, films[at].name))
        return;
    at += bank_n;
    if (stand_in(at) >= 0)
        at = stand_in(at);
    held[k].index = (u8)(at + 1);
    for (u32 i = 0; i < LOOK_NAME; i++)
        held[k].name[i] = looks[at].name[i];
}

static void state_put(const struct cm_state *s)
{
    u32 k = s->k;

    if (!s->used || k >= PROFILES)
        return;
    held[k].index = s->index;
    held_name(held[k].name, s->name);
    if (held[k].index && (held[k].index > (u32)nlooks || !same_name(held[k].name, looks[held[k].index - 1].name))) {
        held[k].index = 0;                  /* the library changed since: found again by its name, else gone */
        for (int i = 0; i < nlooks && s->index; i++)
            if (same_name(held[k].name, looks[i].name)) {
                held[k].index = (u8)((stand_in(i) >= 0 ? stand_in(i) : i) + 1);     /* its edit has its name, and its place */
                break;
            }
    }
    film_held(k, s);
    stepped[k] = held[k].index;             /* Studio's "in use" follows it */
    own[k].on = s->on;
    for (u32 i = 0; i < EV_COUNT; i++)
        own[k].v[i] = s->v[i];
    own_curve[k] = s->curve;
    for (u32 i = 0; i < FILM_CELLS; i++)
        own_cells[k][i] = s->cells[i];
    shift_of(held[k].index ? &looks[held[k].index - 1] : 0, &own_shift[k][0], &own_shift[k][1]);   /* its file has none */
    mono_of[k] = s->on ? s->mono : (struct cm_mono){0, 0, 0, 0};
    {
        signed char x[RX_COUNT];
        cm_x_get(s, x);
        effects_of(k, s->on ? x : 0);
    }
    sharp_of(k, s->on ? own[k].v[EV_SHARP] : 0);
    use_look(k);
    if (k == CC_SLOT)
        cc_give_held();
    dirty = 1;
}

/* Core task, deferred: CUSTOM.DAT as the links are now */
static void custom_write(void *arg)
{
    omk_file *f;
    u32 n = cm_pack(cm_links, cm_buf), w = 0;

    (void)arg;
    cm_job = 0;
    f = api->file_open(self, CM_FILE, "w");
    if (f) {
        w = api->file_write(f, cm_buf, n);
        api->file_close(f);
    }
    if (w != n)
        api->log(self, OMK_LOG_WARN, "custom: %s not written (%u of %u bytes)", CM_FILE, w, n);
}

/* The palette chosen in the camera (More > Studio colours): STYLE.DAT, "CSP1" and its index; over OMKIT.INI's palette.
 * Written by the core task once the visit is over (a write during a visit could refuse the photographer's own save) */
static int pal_dirty;
static void palette_write(void *arg)
{
    u8 b[5]={'C','S','P','1',0};
    omk_file *f;u32 w=0;
    (void)arg;
    b[4]=(u8)studio_palette_now();
    f=api->file_open(self,CM_STYLE,"w");
    if(f){w=api->file_write(f,b,5);api->file_close(f);}
    if(w!=5)api->log(self,OMK_LOG_WARN,"studio: %s not written",CM_STYLE);
}
/* Core task: the palette chosen in the camera (STYLE.DAT), -1 none */
static int palette_file(void)
{
    u8 b[8];u32 n=0;
    omk_file *f=api->file_open(self,CM_STYLE,"r");
    if(!f)return -1;
    n=api->file_read(f,b,sizeof(b));api->file_close(f);
    return n==5&&b[0]=='C'&&b[1]=='S'&&b[2]=='P'&&b[3]=='1'?b[4]:-1;
}
/* Core task, deferred: CURRENT.DAT, each profile's state as applied (Studio keeps no store) */
static void current_write(void *arg)
{
    struct cm_state cur[PROFILES];
    omk_file *f;
    u32 n, w = 0;

    (void)arg;
    cur_job = 0;
    for (u32 k = 0; k < PROFILES; k++)
        state_get(k, &cur[k]);
    n = cm_pack_n(cur, PROFILES, CM_KIND_CURRENT, cur_buf);
    f = api->file_open(self, CM_CURRENT, "w");
    if (f) {
        w = api->file_write(f, cur_buf, n);
        api->file_close(f);
    }
    if (w != n)
        api->log(self, OMK_LOG_WARN, "studio: %s not written (%u of %u bytes)", CM_CURRENT, w, n);
}

static int boot_there(const char *path);

/* Boot, Studio: each profile's state as last applied (CURRENT.DAT) */
static void current_read(void)
{
    struct cm_state cur[PROFILES];
    omk_file *f = boot_there(CM_CURRENT) ? api->file_open(self, CM_CURRENT, "r") : 0;
    u32 n = 0, k, got = 0;

    if (!f)
        return;
    n = api->file_read(f, cur_buf, sizeof(cur_buf));
    api->file_close(f);
    if (cm_parse_n(cur_buf, n, CM_KIND_CURRENT, PROFILES, PROFILES, cur)) {
        api->log(self, OMK_LOG_WARN, "studio: %s not read (%u bytes)", CM_CURRENT, n);
        return;
    }
    for (k = 0; k < PROFILES; k++)
        if (cur[k].used && cur[k].k == k && !edit_check(cur[k].v)) {
            state_put(&cur[k]);
            got++;
        }
    api->log(self, OMK_LOG_INFO, "studio: %u profiles as last applied", got);
}

static void custom_queue(void);
/* After an apply to profile k: while the dial's custom mode n is in force, n keeps it */
static void custom_link(u32 k)
{
    u32 n = cm_t.last;

    if (!custom_on || !n || n > CM_SLOTS || k >= PROFILES)
        return;
    state_get(k, &cm_links[n - 1]);
    cm_t.touched = 1;
    api->log(self, OMK_LOG_INFO, "custom: C%u keeps %s %u (%s)", n, dest_word(), k + 1,
             cm_links[n - 1].index ? shelf_names[cm_links[n - 1].index - 1] : "own settings");
    custom_queue();
}
static void custom_queue(void)
{
    if (!cm_job) {
        cm_job = 1;
        if (api->defer(self, custom_write, 0)) {
            cm_job = 0;
            api->log(self, OMK_LOG_WARN, "custom: %s not queued", CM_FILE);
        }
    }
}

/* The step: the dial's custom mode now; on a change keep, restore or put on (custom.h) */
static void custom_poll(void)
{
    u32 now = cad->pm_custom(), was = cm_t.last, k;
    unsigned act = cm_seen(&cm_t, now, now >= 1 && now <= CM_SLOTS && cm_links[now - 1].used);

    if (now == was || (now > CM_SLOTS && !was))
        return;
    api->log(self, OMK_LOG_INFO, "custom: mode C%u -> C%u%s%s%s", was, cm_t.last, act & CM_SAVE_BASE ? ", base kept" : "",
             act & CM_RESTORE ? ", base back" : "", act & CM_APPLY ? ", its link on" : "");
    if (act & CM_SAVE_BASE)
        for (k = 0; k < PROFILES; k++)
            state_get(k, &cm_base[k]);
    if (act & (CM_RESTORE | CM_APPLY))     /* a link on top of the base, never of another link */
        for (k = 0; k < PROFILES; k++)
            state_put(&cm_base[k]);
    if (act & CM_APPLY)
        state_put(&cm_links[cm_t.last - 1]);
}

/* After an apply to profile k: the C mode in force keeps it; outside them, Studio's CURRENT.DAT */
/* R2-2 (core API 40): the camera's name for the mode that holds a recipe is the recipe's - the control panel's Picture Mode
 * cell, the caption over the strip. Slot k names Colour Profile k+1, or Color Creator for the home slot with home = cc; a
 * slot without a recipe gives the camera's own name back. Polled from the core loop: every path that changes a slot's
 * recipe (Studio, INFO, a C1-C4 recall, the library) is seen */
static u8 names_on;
static char mode_named[PROFILES + 1][LOOK_NAME];   /* what each mode was given: CP1..3, then Color Creator; "" the camera's */

static void name_give(u32 m, const char *t)
{
    u32 prof = m == PROFILES ? OMK_PROF_CC : OMK_PROF_COLOR(m + 1);

    char z[LOOK_NAME + 1];                  /* a name of all LOOK_NAME characters has no 0 of its own */

    if (same_name(mode_named[m], t))
        return;
    for (u32 i = 0; i < LOOK_NAME; i++)
        z[i] = t[i];
    z[LOOK_NAME] = 0;
    if (cad->pm_name(self, prof, z[0] ? z : 0)) {
        names_on = 0;                       /* refused (the table, the owner): the camera's names from here on */
        return;
    }
    for (u32 i = 0; i < LOOK_NAME; i++)
        mode_named[m][i] = t[i];
}

static void names_poll(void)
{
    static const char none[LOOK_NAME];

    for (u32 k = 0; k < PROFILES && names_on; k++) {
        const char *t = held[k].name[0] ? held[k].name : none;

        if (cc_home && k == CC_SLOT) {
            name_give(PROFILES, t);
            t = none;
        }
        if (names_on)
            name_give(k, t);
    }
    if (!cc_home && names_on)
        name_give(PROFILES, none);
}

static void current_queue(void)
{
    if (studio_on && !store && !(custom_on && cm_t.last) && !cur_job) {
        cur_job = 1;
        if (api->defer(self, current_write, 0)) {
            cur_job = 0;
            api->log(self, OMK_LOG_WARN, "studio: %s not queued", CM_CURRENT);
        }
    }
}

static void applied_done(u32 k)
{
    custom_link(k);
    current_queue();
}

/* D203, core task: what is kept of a renamed recipe has its new name too - CURRENT.DAT for the next start, the links of C1..C4 and
 * the state under them. A recipe is found again by its name there: under the old one its profile was no longer said to hold it */
static void renamed_step(void)
{
    int at = renamed - 1, links = 0;
    u32 i;

    if (at < 0)
        return;
    renamed = 0;
    if (at >= nlooks)
        return;
    for (i = 0; i < CM_SLOTS + PROFILES; i++) {
        struct cm_state *s = i < CM_SLOTS ? &cm_links[i] : &cm_base[i - CM_SLOTS];

        if (!s->used || !s->index || !same_name(s->name, renamed_was))
            continue;
        held_name(s->name, looks[at].name);
        links |= i < CM_SLOTS;
    }
    if (links)
        custom_queue();
    for (i = 0; i < PROFILES; i++)
        if ((int)held[i].index - 1 == at) {
            current_queue();
            break;
        }
}

/* D47: the effects of ours each Monochrome Profile holds - its look's halation, glow, Pin Hole and White Edge (mono.h,
 * not cells), and its shading for the masks - given to CADDRV (prof_effects: core's still effects, key 12) and kept
 * over a power-off in MONOFX.DAT ("MFX1", then a row of MFX_N bytes a profile). Not linked to C1..C4. D70: "MFX2"
 * adds Clarity and the Effects tab's ART effect (an "MFX1" file still read: those two 0) */
#define MFX_FILE "MONOFX.DAT"
enum { MFX_HALATION, MFX_GLOW, MFX_PINHOLE, MFX_WEDGE, MFX_SHADING, MFX_V1, MFX_CLARITY = MFX_V1, MFX_ART, MFX_N };
static signed char mono_fx[PROFILES][MFX_N];
static volatile int mfx_job;

static omk_prof_fx mono_fx_of(const signed char m[MFX_N])
{
    omk_prof_fx fx;

    for (u32 i = 0; i < sizeof(fx); i++)
        ((u8 *)&fx)[i] = 0;
    fx.tile = -1;
    if (mono_effects_on) {                  /* round 28: the stills-only effects with [CADCOLOR] effects = on */
        fx.optics[OMK_OPTICS_HALATION] = (u8)m[MFX_HALATION];
        fx.optics[OMK_OPTICS_BLOOM] = (u8)m[MFX_GLOW];
        fx.clarity = m[MFX_CLARITY];        /* D70 */
    }
    /* D70: the ART effect as a Colour Profile's (Soft Focus, Blur, Star Light only with art_effects) */
    fx.art = (u8)(m[MFX_ART] <= 0 || m[MFX_ART] > RX_ART_EFFECTS || (!ws_art_on && ws_art_we(m[MFX_ART]) >= WE_GATED) ? 0 :
                  m[MFX_ART]);
    fx.pinhole = (u8)m[MFX_PINHOLE];
    fx.white_edge = (u8)m[MFX_WEDGE];
    fx.shading = m[MFX_SHADING];            /* CADDRV gives it only with a mask: alone it is the camera's own */
    return fx;
}

static void mono_fx_send(u32 k)
{
    omk_prof_fx fx = mono_fx_of(mono_fx[k]);
    int rc;

    rc = cad->prof_effects ? cad->prof_effects(self, OMK_PROF_MONO(k + 1), &fx) : -2;
    if (rc && (fx.optics[0] || fx.optics[1] || fx.clarity || fx.pinhole || fx.white_edge || fx.art))
        api->log(self, OMK_LOG_WARN, "monochrome profile %u: effects kept, not rendered (%d)", k + 1, rc);
}

static void mono_fx_write(void *arg)
{
    u8 b[4 + PROFILES * MFX_N] = {'M', 'F', 'X', '2'};
    omk_file *f;
    u32 w = 0;

    (void)arg;
    mfx_job = 0;
    for (u32 k = 0; k < PROFILES; k++)
        for (u32 i = 0; i < MFX_N; i++)
            b[4 + k * MFX_N + i] = (u8)mono_fx[k][i];
    f = api->file_open(self, MFX_FILE, "w");
    if (f) {
        w = api->file_write(f, b, sizeof(b));
        api->file_close(f);
    }
    if (w != sizeof(b))
        api->log(self, OMK_LOG_WARN, "studio: %s not written", MFX_FILE);
}

static void mono_fx_values(const struct mono_look *l, signed char v[MFX_N])
{
    v[MFX_HALATION] = l->v[MC_HALATION];
    v[MFX_GLOW] = l->v[MC_GLOW];
    v[MFX_PINHOLE] = l->v[MC_PINHOLE];
    v[MFX_WEDGE] = l->v[MC_WEDGE];
    v[MFX_SHADING] = l->v[MC_SHADING];
    v[MFX_CLARITY] = l->v[MC_CLARITY];
    v[MFX_ART] = l->v[MC_ART];
}

/* After an apply of look l to Monochrome Profile k: its effects, given and kept when they change */
static void mono_fx_set(u32 k, const struct mono_look *l)
{
    signed char v[MFX_N];
    int same = 1;

    if (k >= PROFILES || !l)
        return;
    mono_fx_values(l, v);
    for (u32 i = 0; i < MFX_N; i++) {
        same &= mono_fx[k][i] == v[i];
        mono_fx[k][i] = v[i];
    }
    if (same)
        return;
    mono_fx_send(k);
    if (!mfx_job) {
        mfx_job = 1;
        if (api->defer(self, mono_fx_write, 0)) {
            mfx_job = 0;
            api->log(self, OMK_LOG_WARN, "studio: %s not queued", MFX_FILE);
        }
    }
}

static int boot_there(const char *path);

/* Boot: the Monochrome Profiles' effects as last applied */
static void mono_fx_read(void)
{
    u8 b[4 + PROFILES * MFX_N];
    omk_file *f = boot_there(MFX_FILE) ? api->file_open(self, MFX_FILE, "r") : 0;
    u32 n = 0, k, i, got = 0, row;

    if (!f)
        return;
    n = api->file_read(f, b, sizeof(b));
    api->file_close(f);
    row = n == 4 + PROFILES * MFX_N && b[3] == '2' ? MFX_N : n == 4 + PROFILES * MFX_V1 && b[3] == '1' ? MFX_V1 : 0;
    if (!row || b[0] != 'M' || b[1] != 'F' || b[2] != 'X') {
        api->log(self, OMK_LOG_WARN, "studio: %s not read (%u bytes)", MFX_FILE, n);
        return;
    }
    for (k = 0; k < PROFILES; k++) {
        signed char v[MFX_N];
        int ok = 1, any = 0;

        for (i = 0; i < MFX_N; i++)
            v[i] = i < row ? ((const signed char *)b)[4 + k * row + i] : 0;
        for (i = 0; i < MFX_SHADING; i++)
            ok &= v[i] >= 0 && v[i] <= 5;
        ok &= v[MFX_SHADING] >= -5 && v[MFX_SHADING] <= 5;
        ok &= v[MFX_CLARITY] >= -5 && v[MFX_CLARITY] <= 5;
        ok &= v[MFX_ART] >= 0 && v[MFX_ART] <= RX_ART_EFFECTS;
        for (i = 0; i < MFX_N; i++)
            any |= i != MFX_SHADING && v[i] != 0;
        if (!ok)
            continue;
        for (i = 0; i < MFX_N; i++)
            mono_fx[k][i] = v[i];
        if (any) {
            mono_fx_send(k);
            got++;
        }
    }
    if (got)
        api->log(self, OMK_LOG_INFO, "studio: %u monochrome profiles' effects as last applied", got);
}

/* Core task, after the INFO press: profile k now holds look index (0-based), already in its cells */
static void resolve(int i,struct recipe *r);
static void look_done(void *arg)
{
    u32 k = (u32)(uptr)arg & 0xff, index = (u32)(uptr)arg >> 8, i;

    held[k].index = (u8)(index + 1);
    for (i = 0; i < LOOK_NAME; i++)
        held[k].name[i] = looks[index].name[i];
    if (store && api->store_set(store, (u16)(k + 1), &held[k], sizeof(held[k]), OMK_STORE_PERSIST))
        api->log(self, OMK_LOG_WARN, "color profile %u: look not stored", k + 1);
    if (studio_on && (index >= (u32)bank_n || bank_recipes)) {   /* a copy, a film or another camera's look: its own settings */
        static struct recipe r;             /* static: the core task's stack */
        resolve((int)index,&r);
        for (i=0;i<EV_COUNT;i++) own[k].v[i]=r.v[i];
        own_curve[k]=r.curve;
        own_of(k,&looks[index]);
        effects_of(k,r.x);
        own[k].on=1;
        sharp_of(k,own[k].v[EV_SHARP]);
        if(store)api->store_set(store,(u16)(4+k),&own[k],sizeof(own[k]),OMK_STORE_PERSIST);
    } else if (own[k].on) {                        /* a look replaces the profile's own settings */
        own[k].on = 0;
        effects_of(k, 0);
        sharp_of(k, 0);
        if (store)
            api->store_del(store, (u16)(4 + k));
    }
    use_look(k);
    dirty = 1;
    api->log(self, OMK_LOG_INFO, "%s %u: look %u, %s", dest_word(), k + 1, index + 1, looks[index].name);
    applied_done(k);
    publish(target(mode_now()));
}

static signed char look_wb[LOOK_MAX][2];   /* R5-3: each look's WB mode + 1 (0 none) and Kelvin step (looks_wb) */
/* The shelf's panel for the open visit: drawn by core after this key */
static void ws_texts(void);
static void slots_fill(void);
static void slots_open(void);
/* Favourites: the archive keeps the bank's looks at 0..LOOK_MAX-1 and the copies from LOOK_MAX; the list counts the
 * looks imported, then the films (none kept: an edited one, a copy, can be), then the copies */
static u8 *colour_fav(struct studio_archive *a,int i)
{
    static u8 none;
    none=0;
    if(i>=0 && i<bank_n)return &a->fav[i];
    if(i>=imported && i-imported<STUDIO_COPIES)return &a->fav[LOOK_MAX+i-imported];
    return &none;
}
static const u8 *colour_favs(void)
{
    static u8 f[LOOK_MAX+FILM_MAX+STUDIO_COPIES];
    for(int i=0;i<nlooks;i++)f[i]=*colour_fav(&library,i);
    return f;
}
/* The colour list from the library as it is; a recipe row follows view.cursor */
static int tab_item[LIB_TABS_ALL]={-100,-100,-100,-100,-100};   /* the frame each tab was left on (coming back to
                                                   it); -100: its first look (R5-16: not New, the strip's first frame) */
/* The camera's own picture modes (core API 36) for the Camera tab: their UI numbers and whether the camera offers each
 * now. Asked again at each key of the library (the firmware's own rules answer only during a key), kept for the
 * drawings between keys */
static u8 stock_mode[LIB_STOCK_MAX],stock_on[LIB_STOCK_MAX],stock_hidden[LIB_STOCK_MAX];
static int stocks;
/* R4-12 (round 10's log: both crashes scrolling Looks, each key having asked the firmware about all 42 stock modes,
 * twice a move): asked once a visit, and only when the Camera or Art page is built; the offer does not change while
 * Studio is up */
static int stock_seen;
static void stock_scan(void)
{
    u32 p;
    int n=0,rc;
    if(stock_seen)return;
    stock_seen=1;
    /* round 33: one line before, not one a mode - 42 of them filled the 20 lines a restart kept of the run before */
    if(key_trace)api->log(self,OMK_LOG_WARN,"trace: stock modes asked");
    while(n<LIB_STOCK_MAX){
        if((rc=cad->pm_stock((u32)n,&p))<0)break;
        /* D117 (a tester of the alpha): a mode unticked in the camera's menu is not listed; not known - it is */
        stock_mode[n]=(u8)OMK_PROF_STOCK_MODE(p);stock_on[n]=rc>0;stock_hidden[n]=cad->pm_listed && !cad->pm_listed(p);n++;
    }
    if(key_trace)api->log(self,OMK_LOG_WARN,"trace: %d stock modes answered",n);
    stocks=n;
    lib_stock_mode=stock_mode;              /* the Camera and Art pages (R4-10) */
    lib_stock_hidden=stock_hidden;
}
/* D117: with every ART filter unticked there is no Art list. Known before the Art page is built (its name stands beside
 * the other lists'), from the ticks alone: the firmware's rules are not asked (R4-12) */
static int art_seen;
static void art_scan(void)
{
    if(art_seen)return;
    art_seen=1;lib_no_art=0;
    if(!cad->pm_listed)return;
    for(u32 m=0;m<=63;m++)if(lib_mode_art(m) && cad->pm_listed(OMK_PROF_STOCK(m)))return;
    lib_no_art=1;
}
/* R5-16: the kinds as the library lists them. A copy stands in for the card look it was edited from while that look is
 * still there under the same name (a changed LOOKS.BIN leaves it a recipe of its own) */
static signed char colour_origin_v[LOOK_MAX+FILM_MAX+STUDIO_COPIES];
static int origin_of(int i)
{
    if(i<imported || i>=nlooks)return 0;
    const struct studio_copy *c=&library.copies[i-imported];
    int o=c->origin;
    if(o==ORIGIN_FILM){                     /* a film, by its file's name: the folder's order is not kept */
        for(int f=0;f<film_looks;f++)if(same_name(films[f].stem,c->origin_name))return bank_n+f+1;
        return 0;
    }
    if(o<=0 || o>bank_n)return 0;
    for(int j=0;j<=LOOK_NAME;j++){
        if(looks[o-1].name[j]!=c->origin_name[j])return 0;
        if(!c->origin_name[j])break;
    }
    return o;
}
/* The recipe standing in for card look i (0..imported-1), -1 none */
static int stand_in(int i)
{
    for(int j=imported;j<nlooks;j++)if(origin_of(j)==i+1)return j;
    return -1;
}
/* D111: the Film tab's: the films, the recipes standing in for one, the recipes of their own made on one */
static void lib_films_set(void)
{
    static u8 f[LOOK_MAX+FILM_MAX+STUDIO_COPIES];
    for(int i=0;i<nlooks;i++){
        int o=origin_of(i);
        f[i]=(u8)(film_at(o?o-1:i)>=0 || (!o && i>=imported && film_id_get(copy_x[i-imported]+RX_FILM)) ||
                  (bank_recipes && i<bank_n && film_id_get(bank_recipes[i].x+RX_FILM)));   /* RECIPES.TXT (D242) */
    }
    lib_films=film_looks?f:0;lib_films_n=nlooks;
}
static void lib_kinds(struct lib_kind *c,struct lib_kind *m)
{
    lib_films_set();
    for(int i=0;i<nlooks;i++)colour_origin_v[i]=(signed char)origin_of(i);
    c->n=nlooks;c->looks=imported;c->fav=colour_favs();c->origin=colour_origin_v;
    static signed char mono_origin_v[MONO_MAX];
    for(int i=0;i<MONO_PRESETS+(int)mono_lib.count && i<MONO_MAX;i++)mono_origin_v[i]=(signed char)mono_origin(&mono_lib,i);
    m->n=MONO_PRESETS+(int)mono_lib.count;m->looks=MONO_PRESETS;m->fav=mono_lib.fav;m->origin=mono_origin_v;
}
static void lib_tab_put(int t)
{
    struct lib_kind c,m;
    art_scan();
    if(t==LT_STOCK || t==LT_ART)stock_scan();            /* lazily: only Stock lists the camera's modes */
    lib_split=style.strip.on;               /* the strip: Camera and Art apart (D96) */
    lib_kinds(&c,&m);
    lib_build(&lib,t,&c,&m,stocks);
}
static void lib_tab_build(int item)
{
    lib_split=style.strip.on;
    lib_films_set();
    int t=lib_tab_of(item,nlooks);
    if(item==LR_SETTINGS)t=lib.tab==LT_MONO?LT_MONO:LT_COLOUR;     /* the last frame of Colour and Mono */
    lib_tab_put(t);
}
static void lib_sync(void)
{
    if(view.cursor>=0 && view.cursor<imported){int j=stand_in(view.cursor);if(j>=0)view.cursor=j;}   /* R5-16 */
    if(style.lib_item>=0)style.lib_item=view.cursor;
    lib_tab_build(style.lib_item);
    if(lib_find(&lib,style.lib_item)<0){style.lib_item=view.cursor;lib_tab_build(style.lib_item);}
}
/* R5-16: the next tab (Up/Down, the front dial), back on the frame it was left on, else its first */
static int lib_tab_turn(int item,int dir,int half)
{
    int t=lib.tab,want,from=lib.tab;
    (void)half;
    tab_item[lib.tab]=item;
    for(int i=0;i<LIB_TABS_ALL;i++){        /* an empty tab is passed */
        t=lib_tab_next(t,dir);
        if(t==from)break;
        lib_tab_put(t);
        if(lib.n)break;
    }
    if(t==from||!lib.n){lib_tab_put(from);return item;}
    want=tab_item[lib.tab];
    if(lib_find(&lib,want)<0){
        want=lib.row[lib_step(&lib,0,0)];
        for(int r=0;r<lib.n;r++)if(lib.row[r]>=0 || LR_IS_MODE(lib.row[r])){want=lib.row[r];break;}
    }
    return want;
}
/* The dot and header follow the camera while the cursor moves between recipe kinds. */
/* R5-16: the filmstrip's questions about an item */
static int lib_src_cb(int it)
{
    if(it<0)return 0;
    if(it>=nlooks)return it-nlooks<MONO_PRESETS?LS_BUILTIN:mono_origin(&mono_lib,it-nlooks)?LS_BUILTIN|LS_EDITED:LS_CAMERA;
    if(it<imported)return film_at(it)>=0?LS_CARD|LS_FILM:LS_CARD;
    int o=origin_of(it);
    return !o?LS_CAMERA:film_at(o-1)>=0?LS_CARD|LS_FILM|LS_EDITED:LS_CARD|LS_EDITED;
}
static int lib_recipe_cb(int it,struct recipe *out)
{
    if(it<0 || it>=nlooks)return -1;
    resolve(it,out);
    return 0;
}
/* The film a recipe is made on: 0 none; one not on the card (or not readable) under that name */
static const struct film *lib_film_cb(const struct recipe *r)
{
    static const struct film gone={.name="Not on card",.rgb=0x5a5c62u};
    u32 id=film_id_get(r->x+RX_FILM);
    int at=film_find(films,films_n,id);
    return !id?0:at<0 || film_bad==id?&gone:&films[at];
}
static const struct mono_look *lib_mono_cb(int local)
{
    return local>=0 && local<MONO_PRESETS+(int)mono_lib.count?mono_at(&mono_lib,local):0;
}
/* Round 30: the trash button (ws_trash) */
static int trash_down,trash_held;
static struct{signed char part,half,ctl,band,point;}trash_was;
static void put_text(char *t,u32 cap,u32 *n,const char *s);
/* Where OK puts the highlighted look */
/* R5-16 (owner): a mono look chosen over Colour Profile n goes to Monochrome Profile n; over any other mode (Natural,
 * Color Creator, home = cc's camera-own Colour Profiles too) to the mono home, -1 not yet asked */
static int mono_target(void)
{
    u32 p=api->prof_get(),n=OMK_PROF_NUM(p);
    if(!no_dest)return mono.slot;
    if(!cc_home && p!=OMK_PROF_NONE && !OMK_PROF_IS_MONO(p) && n>=1 && n<=PROFILES)return (int)n-1;
    return style.home[1];
}
static const char *lib_dest_text(int mono_item)
{
    static char t[24];
    u32 q=0;
    int k;
    t[0]=0;
    if(cc_home && !mono_item)return "Color Creator";
    k=mono_item?mono_target():no_dest?style.home[0]:view.slot;
    if(mono_visit && !no_dest)k=mono.slot;
    if(k<0 || k>=PROFILES)return no_dest?"OK asks which profile":0;
    put_text(t,sizeof(t),&q,mono_item?"Monochrome Profile 1":"Colour Profile 1");
    t[q-1]=(char)('1'+k);
    return t;
}
static const char *library_status(struct studio_style *s)
{
    s->lib_src=lib_src_cb;s->lib_recipe=lib_recipe_cb;s->film=lib_film_cb;s->lib_mono=lib_mono_cb;s->lib_card=style.lib_card;
    s->lib_dest=lib_dest_text(s->lib_item>=nlooks || s->lib_item==LR_NEW_MONO);
    static const char *const slots[SLOTS]={"Colour Profile 1","Colour Profile 2","Colour Profile 3",
                                           "Monochrome 1","Monochrome 2","Monochrome 3"};
    u32 p=mode_now(), n=OMK_PROF_NUM(p);
    s->colour_count=nlooks;s->colour_names=shelf_names;s->mono_names=mono_names;
    s->colour_favs=colour_favs();s->mono_favs=mono_lib.fav;
    s->stock_n=stocks;s->stock_mode=stock_mode;s->stock_on=stock_on;
    s->applied_item=-1;
    s->held_item=cc_home && p!=OMK_PROF_CC && !OMK_PROF_IS_MONO(p) && stepped[CC_SLOT] && stepped[CC_SLOT]<=nlooks?
                 stepped[CC_SLOT]-1:-1;    /* R2-3: what OK would bring back, marked even over another mode */
    if(p==OMK_PROF_CC){                     /* home = cc: Color Creator holds Studio's colour recipe */
        if(!stepped[CC_SLOT] || stepped[CC_SLOT]>nlooks)return "Color Creator";
        s->applied_item=stepped[CC_SLOT]-1;
        return shelf_names[s->applied_item];
    }
    if(p==OMK_PROF_NONE || n<1 || n>PROFILES)return "No profile";
    int k=(int)n-1;
    if(cc_home && !OMK_PROF_IS_MONO(p))return slots[k];     /* the camera's own Colour Profile */
    if(OMK_PROF_IS_MONO(p)){
        if(!mono_applied[k])return slots[PROFILES+k];
        s->applied_item=nlooks+mono_applied[k]-1;
        return mono_names[mono_applied[k]-1];
    }
    if(!stepped[k] || stepped[k]>nlooks)return slots[k];
    s->applied_item=stepped[k]-1;
    return shelf_names[s->applied_item];
}
/* Debug cards: each frame's size, so a restart's log ends on the last frame drawn (2026-12-07: an unexplained restart
 * while editing, round 4b) */
/* A frame to the screen, and the debug log's line for it: its size and how long it took to build (from t0, when the
 * draw began) and to show (ui_draw), for the camera's frame times (the home list's scrolling). 0, or ui_draw's code */
static int frame_show(u32 n, u32 t0, const char *who)
{
    u32 t1 = api->ms ? api->ms() : 0, t2;
    int rc = n ? cad->ui_draw(self, visit, frame, n) : -1;

    t2 = api->ms ? api->ms() : 0;
    if (n && studio_on)
        api->log(self, OMK_LOG_DEBUG, "studio: frame page %d tool %d focus %d view %d sheet %d mono %d: %u bytes, %u records; "
                 "built in %u ms, shown in %u ms", style.page, style.ws_tool, style.ws_focus,
                 style.see_through + style.ui_hidden, style.sheet, mono_visit, n - 64, (u32)(frame[8] | frame[9] << 8),
                 t1 - t0, t2 - t1);
    if (rc && rc != -3)
        api->log(self, OMK_LOG_WARN, "%s: frame not shown (%u bytes), code %d", who, n, rc);
    return rc;
}
static void strip_prepare(void);
static void strip_open(void);
static void sk_probe(void);
static int shelf_draw(void)
{
    strip_prepare();
    /* Round 20 (owner: no tools list between the library and a tool): the workspace is always over Live View; out of a
       tool's controls the D-pad is on the rail (ws_focus 0), the tool's panel shown beside it as it stands */
    if (studio_on && style.page == ST_WORKSPACE && !mono_visit) {
        style.see_through = 1;
        style.ws_rail = !style.ws_focus;
    }
    u32 t0 = api->ms ? api->ms() : 0, k = (u32)view.slot, n;
    unsigned active=studio_on?stepped[k]:held[k].index;
    const char *applied = active && active <= (u32)nlooks ? shelf_names[active - 1] : "None";
    int rc;

    {
        style.applied_gone=!active && gone_name[k][0];
        if(style.applied_gone)applied=gone_name[k];
        style.is_copy=view.cursor>=imported;
        style.starred=*colour_fav(&library,view.cursor);
        style.draft_name=draft_name;
        style.no_dest=no_dest;
        lib_sync();
        if(style.page==ST_LIBRARY || style.strip.on)applied=library_status(&style);
        style.lib=&lib;style.lib_scroll=&lib_scroll;
        resolve(view.cursor,&style.sel);
        style.paste_from=paste_src>=0&&paste_src<nlooks?shelf_names[paste_src]:"";
        if(style.page==ST_WORKSPACE)ws_texts();
        slots_fill();
        n=studio_frame(frame,SHELF_FRAME_MAX,&view,shelf_names,applied,&style,&ed);
    }
    rc = frame_show(n, t0, "shelf");
    if(style.strip.on)sk_probe();
    return rc == -3 ? 0 : rc;
}

/* Look l's cells into Color Profile k during this press - its 17 cells, and the A-B / G-M shift of the white balance in
 * use when the look has one (the shift cells of that WB mode, as CADWB and the legacy wb.s place them). 0 - written;
 * else nothing was.
 * home = cc: slot k is Color Creator's and the 17 cells (Sharpness 904..906, Contrast 908..910, the saturations
 * 928..963, tone 976..984) are Colour Profile 1-3's, which stay the camera's own: only the WB shift (the camera's global
 * white balance) is written, and nothing at all for a look without one. The cells stay in the recipe (the library entry,
 * applied_values) and go to the stock Color Creator through core API 41 (cc_give): it has no cells of its own for them */
/* wb: the recipe's WB mode as the camera's number (setting 1578), -1 to keep the mode in use; kelvin: setting 1632 for
 * the custom mode (9), 0 to leave it. A mode given is written first in the same press and the shift goes into that
 * mode's cells */
static void wb_written(int wb, int kelvin, const look_t *l);
/* Round 24: a preview's cells in a Colour Profile (cp_preview, below) */
static int lib_cells_on=1;
static int cp_k=-1;                      /* the Colour Profile holding a preview's cells, -1 none */
/* Round 25: every camera setting a preview wrote - the 17 cells, and the white balance (mode 1578, Kelvin 1632, the
 * shift of the look's WB mode, 1580 + i / 1593 + i): its own value (read before the first write) and the one it has now */
#define CP_MAX 48
static u16 cp_cell[CP_MAX];
static s16 cp_own[CP_MAX],cp_now[CP_MAX];
static int cp_n;
static int cp_due;                       /* cp_own not back yet (a write refused): logged once */
static int cp_writing;                   /* 1 during a preview's write (the tests tell it from an apply's) */
static int cp_item=-1;                    /* round 28: the strip's look whose settings the preview wrote whole, -1 none */
static int cp_whole;                      /* the last cp_preview of a look wrote all it needed */
#define STOCK_KEY 10
static int sp_active;                       /* a stock mode is shown, sp_from to go back to */
static u32 sp_from,sp_mode;                 /* the mode the visit found (an OMK_PROF_*), the stock mode shown (UI number) */
static u8 last_stock;                       /* UI number + 1 of the stock mode last chosen in Studio, 0 none */
static int land_item;                       /* the frame the next library_open lands on (a Stock one), 0 its own */
static int cp_preview(const look_t *l,int k,int wb,int kelvin);
static void last_stock_put(u32 mode)
{
    last_stock=(u8)(mode+1);
    if(store)api->store_set(store,STOCK_KEY,&last_stock,1,OMK_STORE_PERSIST);
}
static int cp_mono;                       /* round 28: the table holds a Monochrome Profile's preview (cp_k its number) */
static int mp_item=-1;                    /* the mono strip's look the preview wrote whole, -1 none */
static void mp_adopt(void);
static void mp_applied(u32 k);
static int cp_lent=-1;                      /* round 27: plain Natural lent to profile cp_lent for a preview, -1 not */
/* Round 49 (owner: opened from a stock mode, the Effects page showed nothing; from the profile it did): the draft's
 * effects on the lent profile while the workspace shows over it (lend_on), its own back after. lend_x/lend_k/lend_due
 * from the UI task (preview_follow), lend_on the core task's */
static signed char lend_x[RX_COUNT];
static int lend_k=-1,lend_due,lend_on=-1;
static u32 cp_lent_from=OMK_PROF_NONE;      /* round 33: the mode lent from (Natural, a stock mode, Color Creator) */
static int cp_lent_mono;                    /* round 31: to Monochrome Profile cp_lent (the mono strip), else Colour */
static int adopt_on=1;                      /* [CADCOLOR] half_press_keeps (round 28), default on */
static int stock_live_on=1;                 /* [CADCOLOR] stock_live (round 28), default on */
static u32 lent_prof(void)
{
    return cp_lent_mono?OMK_PROF_MONO((u32)cp_lent+1):OMK_PROF_COLOR((u32)cp_lent+1);
}
/* The active profile as the user chose it: Natural while it is lent to a preview */
static u32 lent_get(void)
{
    u32 p=api->prof_get();
    return cp_lent>=0 && p==lent_prof()?OMK_PROF_NONE:p;
}
/* Round 33d (owner, after rounds 33-33c each fixed one more case: "can we not review the code to make sure switching
 * between all types is going to work"): the mode the user is on - while a profile is lent for a preview, the mode it was
 * lent from (Natural, a stock mode, Color Creator or a profile of the other kind), else the profile in force. A lend
 * the camera no longer holds is dropped */
static int lend_held(void)
{
    if(cp_lent<0)return 0;
    if(api->prof_get()!=lent_prof()){cp_lent=-1;return 0;}
    return 1;
}
static u32 found_mode(void)
{
    return lend_held()?cp_lent_from:api->prof_get();
}
static void cp_applied(u32 k,const u16 *cells,u32 n);
static int cp_own_of(u16 cell,s16 *v);
static int write_look(u32 k, const look_t *l, int wb, int kelvin)
{
    static const u16 wb_order[13] = {0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9};
    u16 cells[LOOK_CELLS + 4], mode_cell = 1578;
    s16 values[LOOK_CELLS + 4], mode = 0;
    u32 n = cc_home ? 0 : LOOK_CELLS, m;
    int rc;

    if (!cc_home)
        look_cells(l, k, cells, values);
    else
        cc_give(l);                         /* core API 41: Color Creator's own camera settings */
    if (wb >= 0) {
        cells[n] = mode_cell;
        values[n++] = (s16)wb;
        if (kelvin > 0) {
            cells[n] = 1632;
            values[n++] = (s16)kelvin;
        }
    }
    if (l->wb_on) {
        rc = wb >= 0 ? (mode = (s16)wb, 0) : cad->prof_read(self, &mode_cell, &mode, 1);
        for (m = 0; !rc && m < 13 && wb_order[m] != (u16)mode; m++)
            ;
        if (rc || m == 13) {
            if(studio_on)return -1;
            api->log(self, OMK_LOG_WARN, "shelf: the white balance in use not read (%d, mode %d): the look's shift "
                     "not written", rc, mode);
        } else {
            cells[n] = (u16)(1580 + m);
            values[n++] = l->wb_ab;
            cells[n] = (u16)(1593 + m);
            values[n++] = l->wb_gm;
        }
    }
    rc = n ? cad->prof_write(self, cells, values, n) : 0;
    if (!rc && !cc_home)
        cp_applied(k, cells, n);                      /* round 24: the profile's cells are this look's now, no preview's */
    if (!rc) {                              /* what the camera's WB now is, as far as Studio wrote it */
        wb_sent[0] = (s16)wb;
        wb_sent[1] = (s16)kelvin;
        wb_sent[2] = (s16)l->wb_on;
        wb_sent[3] = l->wb_ab;
        wb_sent[4] = l->wb_gm;
        wb_written(wb, kelvin, l);
    }
    if (!rc && wb >= 0) {                   /* round 13: "WB does not change": what the camera holds after the write */
        s16 got = -1;
        int rr = cad->prof_read(self, &mode_cell, &got, 1);
        api->log(self, OMK_LOG_INFO, "wb: mode %d written, the camera reads %d (%d)%s", wb, got, rr,
                 l->wb_on ? ", with the look's shift" : "");
    }
    return rc;
}

/* OK on the shelf: look i into Color Profile k during this press. 0 - written; else nothing was */
static int shelf_apply(u32 k, u32 i)
{
    int rc;

    if(studio_on && studio_apply_job)return -1;
    live_on=0;                              /* a library recipe: Color Creator's values are the held one's again */
    {   /* the entry's own WB (a look: Daylight, owner round 12), as Save and apply gives it */
        struct recipe r;
        int wb;
        resolve((int)i, &r);
        wb = rx_wb_camera(r.x[RX_WB]);
        rc = write_look(k, &looks[i], wb, wb >= 0 && r.x[RX_WB] == RXW_KELVIN ? rx_kelvin(r.x[RX_KELVIN]) : 0);
    }
    if (rc)
        return rc;
    stepped[k] = (u8)(i + 1);
    mono_of[k].on = 0;                      /* R5-9: a colour entry */
    if(studio_on){gone_name[k][0]=0;live_due=0;studio_apply_job=(k<<8)|(i+1);return 0;}
    if (api->defer(self, look_done, (void *)(uptr)(k | i << 8)))
        api->log(self, OMK_LOG_WARN, "color profile %u: look %u written, its hue and lightness not (queue full)", k + 1,
                 i + 1);
    return 0;
}

/* Save and apply: recipe r (the workspace's values) into Color Profile k during this press, its camera cells now and
 * CADCOLOR's settings on the core task. index: the library entry it is saved as, -1 none (yet). 0 - written */
static int apply_recipe(u32 k, const struct recipe *r, int index, const char *name)
{
    int rc;

    if(studio_apply_job)return -1;
    /* The recipe's WB mode and Kelvin in this press with its cells (not RXW_CAMERA): setting 1578 = rx_wb_camera(mode)
     * (the numbers are inferred from the shift table, a camera check) and, for RXW_KELVIN, 1632 = its Kelvin; the
     * look's A-B / G-M shift then goes into that mode's shift cells. CADWB keeps it as the profile's WB from there */
    {
        int mode=r->x[RX_WB],wb=rx_wb_camera(mode);
        rc=write_look(k,&r->look,wb,wb>=0 && mode==RXW_KELVIN?rx_kelvin(r->x[RX_KELVIN]):0);
    }
    if(rc){next_mono.on=0;return rc;}
    applied_values=*r;
    applied_mono=next_mono;next_mono.on=0;  /* R5-9: colour unless a Monochrome recipe gave it */
    held_name(applied_name,name);
    applied_name[LOOK_NAME]=0;
    stepped[k]=(u8)(index+1);
    gone_name[k][0]=0;
    live_due=0;studio_apply_job=APPLY_VALUES|(k<<8)|(u32)(index+1);
    return 0;
}

/* Core task, after Save and apply: profile k's own settings are applied_values; held names the saved entry */
static void values_done(u32 k, int index)
{
    held[k].index=(u8)(index+1);
    for(int i=0;i<LOOK_NAME;i++)held[k].name[i]=applied_name[i];
    if(store)api->store_set(store,(u16)(k+1),&held[k],sizeof(held[k]),OMK_STORE_PERSIST);
    for(int i=0;i<EV_COUNT;i++)own[k].v[i]=applied_values.v[i];
    own_curve[k]=applied_values.curve;
    own_of(k,&applied_values.look);
    mono_of[k]=applied_mono;
    effects_of(k,applied_values.x);
    own[k].on=1;
    sharp_of(k,own[k].v[EV_SHARP]);
    if(store)api->store_set(store,(u16)(4+k),&own[k],sizeof(own[k]),OMK_STORE_PERSIST);
    use_look(k);
    dirty=1;
    api->log(self,OMK_LOG_INFO,"%s %u: recipe %s saved and applied",dest_word(),k+1,applied_name);
    applied_done(k);
    publish(target(mode_now()));
}

/* Core task, auto-apply: the draft's values in force on profile k now (its tables, effects, sharpening); not stored -
 * the save that follows (values_done) stores them */
static void live_done(u32 k, const struct recipe *r)
{
    for(int i=0;i<EV_COUNT;i++)own[k].v[i]=r->v[i];
    own_curve[k]=r->curve;
    own_of(k,&r->look);
    mono_of[k].on=0;                        /* the colour workspace's draft */
    effects_of(k,r->x);
    own[k].on=1;
    sharp_of(k,own[k].v[EV_SHARP]);
    use_look(k);
    dirty=1;
}

/* A home chosen in this visit and not yet on the card: written on its own once the visit is over and no other write is
 * under way (a write during the visit would refuse the photographer's own save). Otherwise it goes with the next write */
static void persist_library(void *arg);
static void mono_persist(void *arg);
/* The home Colour and Monochrome Profile (owner, 2026-12-12: Profile 1 of each kind, the recipes on a Colour Profile -
 * the camera's own colour, Natural's weights with the profile's saturations - not on Color Creator, whose hue and
 * vividness tint everything; was Profile 2). An archive that holds a home keeps it: More > Profile slots moves it */
#define HOME_DEFAULT 0
static int home_of(signed char stored){return stored>=0 && stored<PROFILES?stored:HOME_DEFAULT;}
static signed char home_put(int k){return (signed char)(k>=0 && k<PROFILES?k:-1);}
static void homes_persist(void)
{
    if(archive_writable && !archive_job && studio_on && home_of(library.home)!=style.home[0]){
        pending_library=library;pending_library.home=home_put(style.home[0]);
        archive_op=OP_HOME;op_index=-1;job_visit=0;archive_job=1;
        if(api->defer(self,persist_library,0))archive_job=0;
        return;                             /* one job at a time: the other kind at the next visit's end */
    }
    if(mono_writable && !mono_job && home_of(mono_lib.home)!=style.home[1]){
        mono_pending=mono_lib;mono_pending.home=home_put(style.home[1]);
        mono_job_ui=mono;mono_job_ui.op=MO_HOME;mono_job_visit=0;mono_saved_slot=-1;mono_job=1;
        if(api->defer(self,mono_persist,0))mono_job=0;
    }
}
/* Round 28 (owner, round 27: scrolling to Gold and half-pressing shot Gold, but Studio still said Kodachrome): the
 * screen left by a half-press (or its timeout) over a look the strip shows whole keeps that look, as OK would - its
 * camera settings are in the profile already (the preview wrote them); the rest (the look's name and own settings, its
 * tables) on the core task as after OK. Round 33d: sleep and power-off too (one rule for every way out but MENU) */
static void cp_adopt(void)
{
    int i=cp_item,k=cp_k;
    struct recipe r;
    look_t l;
    int wb,kelvin;
    cp_item=-1;
    /* the strip (D83): a look only looked at with the rail (its tools seen, nothing changed) is a look highlighted */
    int seen=style.strip.on && style.page==ST_WORKSPACE && !wsd.dirty && wsd.src==i;
    if(!studio_on||mono_visit||cc_home||k<0||i<0||i>=nlooks||cp_due||studio_apply_job||(style.page!=ST_LIBRARY && !seen)||
       style.sheet||api->prof_get()!=OMK_PROF_COLOR((u32)k+1))
        return;
    cp_k=-1;cp_n=0;                         /* the shown settings are the profile's own now */
    if(cp_lent>=0){
        api->log(self,OMK_LOG_INFO,"studio: Colour Profile %d chosen over mode %x (half-press)",cp_lent+1,cp_lent_from);
        cp_lent=-1;
    }
    if(!no_dest && view.slot==k && view.applied==i)return;   /* the look it held: nothing changes */
    resolve(i,&r);
    l=looks[i];
    wb=rx_wb_camera(r.x[RX_WB]);
    kelvin=wb>=0 && r.x[RX_WB]==RXW_KELVIN?rx_kelvin(r.x[RX_KELVIN]):0;
    wb_sent[0]=(s16)wb;wb_sent[1]=(s16)kelvin;wb_sent[2]=(s16)l.wb_on;wb_sent[3]=l.wb_ab;wb_sent[4]=l.wb_gm;
    wb_written(wb,kelvin,&l);
    live_on=0;
    stepped[k]=(u8)(i+1);
    mono_of[k].on=0;
    gone_name[k][0]=0;
    live_due=0;
    if(archive_job && archive_op==OP_DELETE){
        /* D166: a recipe is being deleted, and every index after it is about to change: kept by its values and name. By
           its index the profile could take another recipe's settings, or one past the list's end */
        applied_values=r;applied_mono.on=0;
        held_name(applied_name,l.name);applied_name[LOOK_NAME]=0;
        stepped[k]=0;
        studio_apply_job=APPLY_VALUES|((u32)k<<8);
    }else studio_apply_job=((u32)k<<8)|(u32)(i+1);
    if(no_dest){style.home[0]=k;no_dest=0;}
    view.slot=k;view.applied=(int)stepped[k]-1;view.cursor=i;
    api->log(self,OMK_LOG_INFO,"studio: the screen left over look %d: Colour Profile %d keeps it, as OK",i+1,k+1);
}
/* Core ended the visit (the screen closed, a half-press, sleep, power-off) */
static void se_left(void);
static void shelf_over(u32 gen, u32 reason, void *ctx)
{
    (void)ctx;
    /* round 33d (the switch review): one rule for every way out but MENU - a half-press, OK's timeout, sleep and
       power-off all keep what is highlighted, as a stock mode shown stays (below); power-off loses Studio's memory, so a
       lend left there could never be given back, and the profile would keep the preview's settings unrecorded */
    if (gen == visit && reason >= OMK_VISIT_END_LEAVE && reason <= OMK_VISIT_END_OFF && adopt_on) {
        int k = cp_k, item = cp_mono ? mp_item : cp_item, due = cp_due;
        cp_mono ? mp_adopt() : cp_adopt();
        /* D71 (2026-12-18 log, run CAB66961): a lend the adopt did not take (no look shown whole, a preview still
           being written) was left held - the camera on the lent profile, Studio's destination Natural - so every
           later visit opened with "no profile to apply to" and nothing applied, its effects (glow, halation) never
           given. One rule for every way out but MENU: the profile the camera is on is chosen */
        if (lend_held()) {
            api->log(self, OMK_LOG_INFO, "studio: the visit ended with %s Profile %d lent from mode %x (preview %d item %d "
                     "due %d): it stays chosen", cp_lent_mono ? "Monochrome" : "Colour", cp_lent + 1, cp_lent_from, k,
                     item, due);
            style.home[cp_lent_mono ? 1 : 0] = cp_lent;
            if (cp_lent_mono) {
                mono.slot = cp_lent;
                mono_fx_send((u32)cp_lent);
            }
            cp_lent = -1;
            no_dest = 0;
        }
    }
    if (gen == visit)
        se_left();                          /* a stock mode's settings: written as they changed - they stay */
    if (gen == visit && sp_active) {        /* round 28: the screen left over a stock mode shown - it stays */
        sp_active = 0;
        cp_lent = -1;
        last_stock_put(sp_mode);
        api->log(self, OMK_LOG_INFO, "studio: the screen left over stock mode %u: it stays", sp_mode);
    }
    if (gen == visit) {
        if(mono_visit && mono.page==MP_EDITOR && mono.dirty){
            mono_resume=mono;mono_keep=1;
        }
        if(studio_on && !mono_visit && style.page==ST_WORKSPACE){   /* half-press, timeout: back to it next visit */
            ws_keep=1;
            if(wsd.dirty)ws_commit_due=2;  /* and saved (the core task's step) */
        }
        style.sheet=SH_NONE;
        style.ws_peek=0;                    /* the trash button's release goes to the camera's screen */
        visit = 0;
        view.open = 0;
        tail = 0;
        mono_visit = 0;
        homes_persist();
        if(pal_dirty && !api->defer(self,palette_write,0))pal_dirty=0;
        from_scp = 0;
        no_dest = 0;
        if(style.strip.on)sk_probe();
    }
}

/* ---- Monochrome Profiles ---- */

static void mono_sync(void)
{
    for (int i = 0; i < MONO_PRESETS + (int)mono_lib.count; i++)
        for (int j = 0; j <= SHELF_NAME; j++)
            mono_names[i][j] = j < LOOK_NAME ? mono_at(&mono_lib, i)->name[j] : 0;
}
/* The mono list; a recipe row follows mono.cursor */
static void mono_lib_sync(void)
{
    if (mono.cursor >= 0 && mono.cursor < MONO_PRESETS) {   /* R5-16: a preset's stand-in is drawn in its place */
        int j = mono_stand_in(&mono_lib, mono.cursor);
        if (j >= 0)
            mono.cursor = j;
    }
    if (mono_item >= 0)
        mono_item = mono.cursor;
    lib_tab_build(mono_item >= 0 ? nlooks + mono_item : mono_item);
    if (lib_find(&lib, mono_item >= 0 ? nlooks + mono_item : mono_item) < 0) {
        mono_item = mono.cursor;
        lib_tab_build(nlooks + mono_item);
    }
}
static int mono_draw(void)
{
    static struct studio_style ms;
    strip_prepare();
    if (mono.page == MP_EDITOR) {           /* round 20: no tools list - over Live View, out of a tool on the rail */
        mono.live = 1;
        mono.rail = !mono.focus;
    }
    struct shelf mv = {1, mono.slot, mono.count, -1, mono.cursor, 0};
    u32 t0 = api->ms ? api->ms() : 0, k = (u32)mono.slot, n = 0;
    const struct mono_look *l = mono_at(&mono_lib, mono.cursor);
    const char *applied = mono_applied[k] ? mono_names[mono_applied[k] - 1] : mono_gone[k][0] ? mono_gone[k] :
                          mono_own[k] ? "Profile's own settings" : "None";
    for (u32 i = 0; i < sizeof(ms); i++)
        ((u8 *)&ms)[i] = 0;
    ms.page = mono.page == MP_EDITOR ? ST_EDITOR : mono.page == MP_NAME ? ST_NAME : ST_LIBRARY;
    ms.mono = 1;
    ms.mono_ui = &mono;
    ms.strip = style.strip;
    ms.ws_peek = style.ws_peek;            /* R5-15 */
    ms.stock_ed = style.stock_ed;          /* a stock mode's own settings */
    ms.photo_can = style.photo_can;ms.photo_on = style.photo_on;ms.photo_cover = style.photo_cover;
    ms.photo_name = style.photo_name;ms.photo_say = style.photo_say;ms.photo_note = style.photo_note;
    ms.photo_view = style.photo_view;ms.photo_close = style.photo_close;
    if(mono.page==MP_EDITOR){
        ms.ws_base=mono_names[mono.base];
        ms.ws_blend=mono.mixb>=0?mono_names[mono.mixb]:"None";
        ms.mono_names=mono_names;ms.lib_mono=lib_mono_cb;   /* round 31: Base's strips */
    }
    ms.message = mono.message;
    ms.draft_name = mono.name;
    ms.letter = mono.letter;
    ms.renaming = mono.renaming;
    if(mono.page==MP_MANAGE){
        static const int action[MM_COUNT]={SR_FAV,SR_DUP,SR_RENAME,SR_DELETE,SR_SLOTS,SR_EDIT,SR_RESTORE};
        int rows[MM_COUNT];
        ms.sheet=SH_MORE;ms.sheet_title=mono_names[mono.cursor];ms.restore_builtin=1;
        ms.sheet_n=mono_manage_rows(&mono,&mono_lib,rows);ms.sheet_row=mono.choice;
        for(int i=0;i<ms.sheet_n;i++){
            ms.sheet_rows[i]=action[rows[i]];
            if(rows[i]==MM_STAR&&mono.cursor>=0&&mono.cursor<MONO_MAX&&mono_lib.fav[mono.cursor])ms.sheet_rows[i]=SR_UNFAV;
        }
    }else if(mono.page==MP_CONFIRM){
        ms.sheet=SH_DELETE;ms.sheet_title="Delete this saved copy?";
        ms.sheet_body=mono.message?mono.message:"A profile using it keeps its settings.";
        ms.sheet_n=2;ms.sheet_row=mono.choice;ms.sheet_rows[0]=SR_KEEP;ms.sheet_rows[1]=SR_DELETE;
    }
    ms.editing = -1;
    ms.is_copy = mono.cursor >= MONO_PRESETS;
    ms.starred = mono.cursor >= 0 && mono.cursor < MONO_MAX && mono_lib.fav[mono.cursor];
    ms.applied_gone = !mono_applied[k] && mono_gone[k][0];
    mono_lib_sync();
    ms.lib = &lib;
    ms.lib_item = mono_item>=0?nlooks+mono_item:mono_item;
    if(ms.page==ST_LIBRARY || ms.strip.on)applied=library_status(&ms);
    ms.no_dest=no_dest;
    ms.home[1]=style.home[1];
    if(ms.strip.on){                        /* More's Settings */
        slots_fill();ms.home[0]=style.home[0];
        for(int i=0;i<SLOTS;i++)ms.slot_text[i]=style.slot_text[i];
    }
    if(style.sheet){
        ms.sheet=style.sheet;ms.sheet_row=style.sheet_row;ms.sheet_n=style.sheet_n;
        ms.sheet_title=style.sheet==SH_HOME?"Which Monochrome Profile?":style.sheet_title;ms.sheet_body=style.sheet_body;ms.paste_label=style.paste_label;
        for(int i=0;i<ms.sheet_n;i++)ms.sheet_rows[i]=style.sheet_rows[i];
        for(int i=0;i<SLOTS;i++)ms.slot_text[i]=style.slot_text[i];
    }
    ms.lib_scroll = &mono_scroll;
    ms.mono_sel = l;
    if(style.page==ST_SLOTS)slots_fill();
    n = studio_frame(frame, SHELF_FRAME_MAX, &mv, (const char (*)[SHELF_NAME + 1])mono_names, applied, style.page==ST_SLOTS?&style:&ms, 0);
    int rc = frame_show(n, t0, "mono");
    if(style.strip.on)sk_probe();
    return rc == -3 ? 0 : rc;
}
/* During the INFO or OK press: which recipe Monochrome Profile k now holds, from its own cells */
static void mono_match(u32 k)
{
    u16 cells[MONO_CELLS];
    s16 now[MONO_CELLS], want[MONO_CELLS];

    mono_cells(&mono_presets[0], k, cells, want);
    if (cad->prof_read(self, cells, now, MONO_CELLS))
        return;                             /* not readable here: keep this session's record */
    mono_applied[k] = 0;
    mono_own[k] = 1;
    for (int i = 0; i < MONO_PRESETS + (int)mono_lib.count; i++) {
        int same = 1;
        mono_cells(mono_at(&mono_lib, i), k, cells, want);
        for (int j = 0; j < MONO_CELLS; j++)
            same &= now[j] == want[j];
        if (same) {
            mono_applied[k] = (u8)(i + 1);
            mono_own[k] = 0;
            mono_gone[k][0] = 0;
            return;
        }
    }
}
/* D167: a save asked for while the camera uses the card (photos still being written) waits for it, the job still under way:
 * the write would refuse, and the recipe was "not saved". The core task's step does it then (save_waits) */
static int persist_due, mono_due;
static void mono_persist(void *arg)
{
    (void)arg;
    mono_due = api->card_busy() != 0;
    if (mono_due)
        return;
    mono_job = mono_write(api, self, &mono_pending) ? 2 : -1;
}
static void mono_collect(void)
{
    int state = mono_job;
    static struct mono_archive old;

    if (state != 2 && state != -1)
        return;
    int same_visit=mono_visit && visit && visit==mono_job_visit;
    if (state == 2) {
        old = mono_lib;
        mono_lib = mono_pending;
        mono_commit(&mono_job_ui, &old, &mono_lib, mono_applied, mono_gone);
        if(mono_stay){                      /* the strip: still in its tools, renamed from More or a copy just made */
            const char *said=mono_job_ui.op==MO_COPY?mono_said:0;
            mono_job_ui.page=MP_EDITOR;
            if(said){
                mono_job_ui.editing=mono_job_ui.source=mono_job_ui.base=mono_job_ui.cursor;
                mono_job_ui.dirty=0;mono_job_ui.message=said;
                if(same_visit)mono_item=mono_job_ui.cursor;
            }
        }
        if(same_visit)mono=mono_job_ui;
        else mono.count=MONO_PRESETS+(int)mono_lib.count;
        if(mono_job_ui.op==MO_REPLACE){
            for(int k=0;k<PROFILES;k++){
                if(mono_applied[k]==mono_job_ui.op_index+1){
                    mono_applied[k]=0;mono_own[k]=1;
                }
            }
        }
        if(mono_saved_slot>=0){
            mono_applied[mono_saved_slot]=(u8)(mono_job_ui.cursor+1);
            mono_own[mono_saved_slot]=0;
        }
        mono_sync();
    }
    mono_stay=0;
    if(state==-1 && mono_saved_slot>=0){mono_resume=mono_job_ui;mono_keep=2;}
    if(state==-1 && mono_left){mono_resume=mono_job_ui;mono_resume.page=MP_EDITOR;mono_keep=3;}
    mono_left=0;
    mono_saved_slot=-1;
    if (state == -1 && same_visit)
        mono.message = "Card write failed";
    mono_job = 0;
}
static void cp_give_back(void);
static void mono_end(void)
{
    cp_give_back();                         /* round 28: MENU over a stock mode shown - the mode found back */
    cad->visit_end(self, visit);
    visit = 0;
    mono_visit = 0;
    from_scp = 0;
    homes_persist();
}
/* Monochrome Profile k's library in a new visit (INFO on its strip, or the control panel's cell): 1 - open and drawn */
static void late_take(void);
static int ws_commit(int stay);
static int mono_visit_open(u32 k,int nodest)
{
    late_take();
    mono_collect();
    if(ws_commit_due)ws_commit(1);          /* D165: a colour draft the last visit left, not saved yet (a photo was being
                                               written): queued now - this visit can open another recipe in its place */
    style.page=ST_LIBRARY;style.sheet=SH_NONE;no_dest=nodest;
    if(!nodest)mono_match(k);
    mono_open(&mono, &mono_lib, (int)k, (int)mono_applied[k] - 1);
    int restore=mono_keep && !mono_job;
    if(restore){
        mono=mono_resume;mono.slot=(int)k;
        mono.message=mono_keep==2?"Applied, not saved":mono_keep==3?"Not saved":0;
    }
    mono_item = mono.cursor;
    mono_scroll = 0;
    stock_seen = art_seen = 0;    /* a fresh look at the stock modes each visit */
    film_bad = 0;                 /* and at a film that was not there */
    visit = cad->visit_begin(self, OMK_UI_PICTMODE, shelf_over, 0);
    if (!visit)
        return 0;
    mono_visit = 1;
    if (lend_held() && (!nodest || !cp_lent_mono))
        cp_give_back();                     /* round 33d: as library_open */
    strip_open();
    if (mono_draw()) {                      /* not shown: the camera's screen stays usable */
        mono_end();
        return 0;
    }
    if(restore)mono_keep=0;
    return 1;
}
/* Round 28 (owner: "selecting Natural, Vivid, an Art filter from Stock, Live View doesn't update"; and Studio opened
 * over Natural landed on a look, not on Natural): a stock mode highlighted is the camera's mode at once (core API 47,
 * pm_select in any key of the visit), as the camera's own strip does; MENU puts back the mode the visit found, OK and a
 * half-press keep it. last_stock (stored, key STOCK_KEY) is the stock mode last chosen through Studio: a visit opened over
 * a stock mode lands on it (Natural is known for sure from pm_natural) */
/* The mode in force as pm_select takes it, ~0u not known (round 31: core API 48 knows the stock mode whoever chose it;
 * last_stock is the fallback when the camera's UI has not read it yet) */
#define STOCK_CC 21u                        /* Color Creator's number in the stock list (pm_select's OMK_PROF_CC) */
static u32 lent_get(void);
static u32 mode_in_force(void)
{
    u32 p=lent_get();
    if(p!=OMK_PROF_NONE)return p;
    if(cad->pm_mode()==OMK_PROF_CC)return OMK_PROF_CC;
    if(cp_lent>=0)return cp_lent_from;      /* round 33: lent from it for a preview */
    if(cad->pm_natural && cad->pm_natural())return OMK_PROF_NONE;
    if(cad->pm_stock_now){                  /* round 31 (core API 48): whoever chose it - the camera's strip, its panel */
        u32 s=cad->pm_stock_now();
        if(s)return OMK_PROF_STOCK_MODE(s)==1u?OMK_PROF_NONE:s;
    }
    return last_stock && last_stock-1u!=1u?OMK_PROF_STOCK((u32)last_stock-1u):~0u;
}
/* The stock mode in force, as a Stock frame (LR_MODE(k)); 0 none known */
static int stock_item_now(void)
{
    u32 p=mode_in_force(),m;
    if(p==OMK_PROF_NONE)m=1;                /* Natural */
    else if(p==OMK_PROF_CC)m=STOCK_CC;      /* round 33 (owner: "it dropped me onto Portra 400 when I'd last been on one
                                               of the Stock profiles" - Color Creator, chosen in Stock) */
    else if(p!=~0u && OMK_PROF_IS_STOCK(p))m=OMK_PROF_STOCK_MODE(p);
    else return 0;
    stock_scan();
    for(int k=0;k<stocks;k++)if(stock_mode[k]==m)return stock_hidden[k]?0:LR_MODE(k);
    return 0;
}
static void sp_back(void)
{
    int rc;
    if(!sp_active || !visit)return;
    rc=cad->pm_select(self,sp_from);
    if(rc){api->log(self,OMK_LOG_WARN,"studio: stock preview: the mode found not back (%d)",rc);return;}
    settle();
    sp_active=0;
    api->log(self,OMK_LOG_INFO,"studio: stock preview over, the mode found back");
}
static void sp_follow(int item)
{
    int k,rc;
    u32 from;
    if(!stock_live_on || !visit)return;
    if(!LR_IS_MODE(item)){sp_back();return;}
    k=LR_MODE_INDEX(item);
    if(k<0||k>=stocks||!stock_on[k])return;
    if(sp_active && sp_mode==stock_mode[k])return;
    from=sp_active?sp_from:mode_in_force();
    if(from==~0u)return;                    /* the mode found is not known: nothing to go back to - OK only */
    if(!sp_active && (from==OMK_PROF_STOCK(stock_mode[k]) || (from==OMK_PROF_CC && stock_mode[k]==STOCK_CC)))
        return;                             /* the mode in force */
    if(!sp_active && from==OMK_PROF_NONE && stock_mode[k]==1)return;
    if(cp_k>=0)cp_preview(0,-1,-1,0);       /* a look's cells back first */
    if(cp_lent>=0 && cp_k<0){cp_lent=-1;}   /* Natural is from (lent_get): it goes back with MENU */
    rc=cad->pm_select(self,OMK_PROF_STOCK(stock_mode[k]));
    if(rc){api->log(self,OMK_LOG_WARN,"studio: stock mode %u not shown (%d)",(u32)stock_mode[k],rc);return;}
    settle();
    sp_from=from;sp_mode=stock_mode[k];sp_active=1;
}
/* Moving between kinds changes only the editor context. Camera selection waits for OK. */
static void library_focus(int item)
{
    u32 p=found_mode(), n=OMK_PROF_NUM(p);
    int valid=p<0x20u && n>=1 && n<=PROFILES;
    int kind=item>=0?item>=nlooks:item==LR_NEW_MONO?1:item==LR_NEW?0:item==LR_SETTINGS?mono_visit:valid && OMK_PROF_IS_MONO(p);
    if(kind!=mono_visit){
        mono_visit=kind;
        no_dest=!valid || !!OMK_PROF_IS_MONO(p)!=mono_visit;
        if(!no_dest && cp_lent>=0)cp_give_back();   /* round 33d: back on the found profile's kind - it, not a lend */
        int slot=no_dest?0:(int)n-1;
        if(cc_home && !mono_visit){no_dest=mode_now()!=OMK_PROF_CC;slot=CC_SLOT;}   /* colour: always Color Creator */
        if(mono_visit){
            mono_open(&mono,&mono_lib,slot,-1);
            mono_scroll=lib_scroll;
        }else{
            view.open=1;view.slot=slot;view.count=nlooks;
            if(view.cursor<0 || view.cursor>=nlooks)view.cursor=0;
            view.applied=no_dest?-1:(int)stepped[slot]-1;
            style.page=ST_LIBRARY;style.sheet=SH_NONE;lib_scroll=mono_scroll;
        }
    }
    if(mono_visit){
        mono_item=item>=0?item-nlooks:item;
        if(item>=0)mono.cursor=mono_item;
        mono.message=0;
    }else{
        style.lib_item=item;
        if(item>=0)view.cursor=item;
        style.message=0;view.apply_failed=0;
    }
    sp_follow(item);
    if(style.strip.on)return;               /* drawn once, at the key's end */
    if(mono_visit)mono_draw();else shelf_draw();
}

static int mono_queue_save(void)
{
    if(!mono_writable){mono.message="Library read only";return 0;}
    if(!mono_prepare(&mono,&mono_lib,&mono_pending))return 0;
    mono_pending.home=home_put(style.home[1]);
    mono_job_ui=mono;mono_job_visit=visit;mono_job=1;
    if(api->defer(self,mono_persist,0)){
        mono_job=0;mono.message="Busy - try again";return 0;
    }
    return 1;
}

static void neutral(struct recipe *r);
/* R5-9: Monochrome recipe l as Color Creator's (mono_home = cc): its look (Contrast, Sharpness, the tone points), grain
 * and shading as the recipe's, the filter and toning as Studio's tables (cc_mono_over); written during this press. 0 */
static void mono_look_of(const struct mono_look *l,look_t *o)
{
    for(u32 j=0;j<sizeof(*o);j++)((u8 *)o)[j]=0;
    o->contrast=l->v[MC_CONTRAST];
    o->sharpness=l->v[MC_SHARP];
    o->highlights=l->v[MC_HIGH];
    o->midtones=l->v[MC_MID];
    o->shadows=l->v[MC_SHADOW];
}
static int mono_to_cc(const struct mono_look *l,const char *name)
{
    struct recipe r;
    int rc;
    neutral(&r);
    mono_look_of(l,&r.look);
    for(int j=0;j<LOOK_NAME && name[j];j++)r.look.name[j]=name[j];
    r.v[EV_SHARP]=l->v[MC_SHARP];
    r.x[RX_GRAIN]=l->v[MC_GRAIN];
    r.x[RX_SHADING]=l->v[MC_SHADING];
    r.x[RX_HALATION]=l->v[MC_HALATION];   /* D47: its effects of ours, as a colour recipe's */
    r.x[RX_GLOW]=l->v[MC_GLOW];
    r.x[RX_PINHOLE]=l->v[MC_PINHOLE];
    r.x[RX_WHITE_EDGE]=l->v[MC_WEDGE];
    r.x[RX_CLARITY]=l->v[MC_CLARITY];      /* D70 */
    r.x[RX_ART]=l->v[MC_ART];
    if(mode_now()!=OMK_PROF_CC){             /* FW-4: in this OK press */
        rc=cad->pm_select(self,OMK_PROF_CC);
        if(rc){mono.message=rc==-4?"Not in this shooting mode":"Picture mode not changed";return rc;}
        settle();
    }
    next_mono.on=1;
    next_mono.filter=l->v[MC_FILTER];
    next_mono.level=l->v[MC_LEVEL];
    next_mono.toning=l->v[MC_TONING];
    live_on=0;
    rc=apply_recipe(CC_SLOT,&r,-1,name);
    if(rc)mono.message=rc<0?"Saving to card - OK again":"Apply failed - retry OK";
    return rc;
}

static int mono_apply(omk_ev_pm_key *d,u32 k)
{
    u16 cells[MONO_CELLS];
    s16 values[MONO_CELLS];
    int chosen=0;                           /* the camera's mode changed in this press */
    if(mono_cc){
        int draft=mono.page==MP_EDITOR, save=draft && mono.dirty;
        chosen=mode_now()!=OMK_PROF_CC;
        const struct mono_look *look=draft?&mono.draft:mono_at(&mono_lib,mono.cursor);
        if(mono_to_cc(look,draft?look->name:mono_names[mono.cursor])){mono_draw();return 0;}
        no_dest=0;
        if(save){
            mono.op=mono.editing>=0?MO_REPLACE:MO_COPY;
            mono.op_index=mono.editing>=0?mono.editing:mono.cursor;
            if(!mono_queue_save()){mono_resume=mono;mono_keep=2;}
        }
        api->log(self,OMK_LOG_INFO,"color creator: monochrome %s",save?"draft":mono_names[mono.cursor]);
        mono_end();
        d->leave=from_scp || chosen?OMK_PM_LEAVE_SHOOTING:0;   /* round 33d: as below */
        return 1;
    }
    if(no_dest){
        int rc=cad->pm_select(self,OMK_PROF_MONO(k+1));
        if(rc){
            mono.message=rc==-4?"Not in this shooting mode":"Picture mode not changed";
            mono_draw();
            return 0;
        }
        settle();
        if(cp_lent>=0){                     /* round 31: chosen - Natural is not given back */
            api->log(self,OMK_LOG_INFO,"studio: Monochrome Profile %u chosen over Natural",k+1);
            cp_lent=-1;
        }
        mono.slot=(int)k;style.home[1]=(int)k;no_dest=0;
        chosen=1;
    }
    int draft=mono.page==MP_EDITOR, save=draft && mono.dirty;
    const struct mono_look *look=draft?&mono.draft:mono_at(&mono_lib,mono.cursor);
    mono_cells(look,k,cells,values);
    if (cad->prof_write(self, cells, values, MONO_CELLS)) {
        mono.message = "Apply failed - retry OK";
        mono_draw();
        return 0;
    }
    mp_applied(k);
    mono_fx_set(k, look);                   /* D47: its effects of ours */
    mono_applied[k] = save?0:(u8)(mono.cursor+1);
    mono_own[k] = save;
    if(save){
        mono.op=mono.editing>=0?MO_REPLACE:MO_COPY;
        mono.op_index=mono.editing>=0?mono.editing:mono.cursor;
        if(mono_queue_save())mono_saved_slot=(int)k;
        else{mono_resume=mono;mono_keep=2;}
    }
    mono_gone[k][0] = 0;
    api->log(self, OMK_LOG_INFO, "monochrome profile %u: %s", k + 1, save?"draft":mono_names[mono.cursor]);
    if (from_scp || chosen) {           /* opened from the control panel: back to shooting, as the camera's OK; round
                                           33d: from INFO on the camera's strip with the mode changed too - the strip's
                                           own highlight is the old mode's, and its OK would put that back */
        mono_end();
        d->leave = OMK_PM_LEAVE_SHOOTING;
        return 1;
    }
    mono_end();
    d->leave=0;return 1;
}

/* OK on one of the camera's own picture modes (the Camera tab): chosen as the strip's OK chooses it (core API 36), the
 * visit over and back to shooting, as home_apply. 1 - chosen (d->leave set); 0 - not (*message says why) */
static int stock_choose(omk_ev_pm_key *d,int it,const char **message)
{
    int k=LR_MODE_INDEX(it),rc;
    const char *name;
    if(k<0||k>=stocks)return 0;
    if(!stock_on[k]){*message="Not available now";return 0;}
    rc=sp_active && sp_mode==stock_mode[k]?0:cad->pm_select(self,OMK_PROF_STOCK(stock_mode[k]));
    if(rc){*message=rc==-4?"Not in this shooting mode":rc==-5?"Not available now":"Picture mode not changed";return 0;}
    settle();
    sp_active=0;cp_lent=-1;
    last_stock_put(stock_mode[k]);
    name=lib_mode_name(stock_mode[k]);
    api->log(self,OMK_LOG_INFO,"studio: picture mode %s (%u)",name?name:"?",(u32)stock_mode[k]);
    tab_item[lib_tab_of(it,nlooks)]=it;
    view.open=0;
    cad->visit_end(self,visit);
    visit=0;mono_visit=0;from_scp=0;no_dest=0;
    style.page=ST_LIBRARY;
    homes_persist();
    d->leave=OMK_PM_LEAVE_SHOOTING;
    return 1;
}
/* A stock mode's own settings (owner, 2026-12-14; core API 49): Down on a Stock frame. The camera's own values, read
 * when it opens and written as each changes - no card copy, the camera without Studio shows them too. MENU puts back
 * the values it found, INFO the camera's defaults, OK keeps them (back to the strip); a half-press keeps them too */
static struct {
    int open, n, sel, k;
    u32 mode;
    struct se_ctl c[SE_MAX];
    s16 own[SE_MAX], now[SE_MAX];
    const char *message;
} se;
static struct se_view se_v;
static char se_buf[SE_MAX][8];
static void se_fill(void)
{
    se_v.n=se.n;se_v.sel=se.sel;se_v.title=lib_mode_name(se.mode);se_v.rgb=lib_mode_rgb(se.mode);
    se_v.message=se.message;
    for(int i=0;i<se.n;i++){
        int n=se_count(&se.c[i]),p=se_place(&se.c[i],se.now[i]);
        se_v.name[i]=se_name(&se.c[i]);se_v.value[i]=se_text(&se.c[i],se.now[i],se_buf[i]);
        se_v.pos[i]=n>1&&p>=0?p*1000/(n-1):500;
        se_v.sat[i]=se.c[i].kind==SE_SLIDER&&se.c[i].what==2;
        se_v.steps[i]=se.c[i].kind==SE_SLIDER?0:(unsigned char)n;se_v.at[i]=(unsigned char)(p<0?0:p);
        {   /* the strip: each choice by name */
            static const unsigned filter[5]={0,0xe8c840u,0xe89040u,0xe0483fu,0x4cb060u},toning[5]={0,0xb08a5cu,0x5a80c8u,0x9068b8u,0x5ca070u};
            static char none[8];
            s32 v=se_step(&se.c[i],se.now[i],-16);
            for(int q=0;q<10;q++){
                se_v.choice[i][q]=q<n && se.c[i].kind!=SE_SLIDER?se_text(&se.c[i],v,none):"";
                v=se_step(&se.c[i],v,1);
            }
            se_v.dots[i]=se.c[i].kind==SE_FILTER?filter:se.c[i].kind==SE_TONING?toning:0;
        }
    }
    style.stock_ed=se.open?&se_v:0;
}
static void se_draw(void){se_fill();if(mono_visit)mono_draw();else shelf_draw();}
/* Writes settings i0..i1-1 with the values in v: 0 written (se.now then holds them) */
static int se_write(int i0,int i1,const s16 *v)
{
    u16 cells[SE_MAX];
    int n=0,rc;
    for(int i=i0;i<i1;i++)cells[n++]=se.c[i].cell;
    if(!n)return 0;
    rc=cad->prof_write(self,cells,v+i0,(u32)n);
    if(rc){
        se.message=rc==-3?"Needs a newer core":"Not written - try again";
        api->log(self,OMK_LOG_WARN,"studio: stock mode %u: settings not written (%d)",se.mode,rc);
        return rc;
    }
    for(int i=i0;i<i1;i++)se.now[i]=v[i];
    se.message=0;
    return 0;
}
/* Opens the editor on Stock frame it: 1 - open */
static int se_open(int it,const char **message)
{
    u16 cells[SE_MAX]={0};
    int k=LR_MODE_INDEX(it),n,rc;
    if(k<0||k>=stocks)return 0;
    n=se_controls(stock_mode[k],se.c);
    if(!n){*message="No settings of its own";return 0;}
    for(int i=0;i<n;i++)cells[i]=se.c[i].cell;
    rc=cad->prof_read(self,cells,se.own,(u32)n);
    if(rc){*message=rc==-3||rc==-1?"Needs a newer core":"Not readable now";
        api->log(self,OMK_LOG_WARN,"studio: stock mode %u: settings not read (%d)",(u32)stock_mode[k],rc);return 0;}
    for(int i=0;i<n;i++){
        if(!se_valid(&se.c[i],se.own[i]))se.own[i]=(s16)se_default(&se.c[i]);   /* shown at its default; written only when changed */
        se.now[i]=se.own[i];
    }
    se.open=1;se.n=n;se.sel=0;se.k=k;se.mode=stock_mode[k];se.message=0;
    api->log(self,OMK_LOG_INFO,"studio: stock mode %s (%u): its settings open",lib_mode_name(se.mode)?lib_mode_name(se.mode):"?",se.mode);
    return 1;
}
static void se_close(void){se.open=0;se.message=0;style.stock_ed=0;}
static void se_left(void)
{
    if(!se.open)return;
    api->log(self,OMK_LOG_INFO,"studio: the screen left in stock mode %u's settings: they stay",se.mode);
    se_close();
}
/* The keys while it is open: always taken */
static int se_key(omk_ev_pm_key *d)
{
    u32 key=d->key;
    int steps=(int)d->steps;
    s16 v[SE_MAX];
    d->leave=0;
    for(int i=0;i<se.n;i++)v[i]=se.now[i];
    if(key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_REAR){
        int to=se.sel+(key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:steps);
        se.sel=to<0?0:to>=se.n?se.n-1:to;
    }else if(key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT || key==OMK_KEY_DIAL_FRONT){
        int i=se.sel,delta=key==OMK_KEY_LEFT?-1:key==OMK_KEY_RIGHT?1:steps;
        v[i]=(s16)se_step(&se.c[i],se.now[i],delta);
        if(v[i]!=se.now[i])se_write(i,i+1,v);
    }else if(key==OMK_KEY_INFO){         /* the camera's defaults */
        for(int i=0;i<se.n;i++)v[i]=(s16)se_default(&se.c[i]);
        se_write(0,se.n,v);
    }else if(key==OMK_KEY_MENU){         /* the values it found back */
        int same=1;
        for(int i=0;i<se.n;i++)same&=se.now[i]==se.own[i];
        tail=OMK_KEY_MENU;
        if(!same && se_write(0,se.n,se.own)){se_draw();return 1;}   /* not written: stays open, says so */
        api->log(self,OMK_LOG_INFO,"studio: stock mode %u: its settings as they were",se.mode);
        se_close();
    }else if(key==OMK_KEY_OK){           /* kept: they are the camera's already */
        tail=OMK_KEY_OK;
        api->log(self,OMK_LOG_INFO,"studio: stock mode %u: its settings kept",se.mode);
        se_close();
    }else if(key==OMK_KEY_DELETE){       /* held: Live View only, as in a tool */
        style.ws_peek=1;
    }else if(key==OMK_KEY_DELETE_UP){
        style.ws_peek=0;
    }else if(key==OMK_KEY_OTHER)return 0;
    se_draw();
    return 1;
}
static void sheet_open(int kind);
static void edit_selected(void);
static int sheet_key(omk_ev_pm_key *d);
static int studio_edit_key(omk_ev_pm_key *d);
/* The keys of a Monochrome Profile's visit, and INFO opening it: 1 - taken */
static void preview_follow(void);
static int lib_move(int row,int delta);
static int mono_keys(omk_ev_pm_key *d)
{
    if (!visit) {
        if (!mono_visit_open(OMK_PROF_NUM(api->prof_get()) - 1,0))
            return 0;
        d->leave = 0;
        return 1;
    }
    if(style.page==ST_SLOTS){d->leave=0;return studio_edit_key(d);}
    if(style.sheet){d->leave=0;return sheet_key(d);}
    if (mono_job == 1) {                    /* the card write is under way: only MENU leaves */
        if (d->key == OMK_KEY_OTHER)
            return 0;
        if (d->key == OMK_KEY_MENU) {
            tail = OMK_KEY_MENU;
            mono_end();
        } else {
            mono.message = "Saving to card";
            mono_draw();
        }
        d->leave = 0;
        return 1;
    }
    /* MENU acts on its press (round 14, as colour); Reset is on INFO's sheet */
    if ((d->key == OMK_KEY_OK && !(mono.page == MP_EDITOR && mono.focus)) || d->key == OMK_KEY_MENU)
        tail = d->key;                      /* OK on a control: its hold resets (mono_key) */
    if (mono.page == MP_LIBRARY) {          /* the list (spec 5.1), as library_key */
        int key = d->key, row, it;
        if (key_trace)
            api->log(self, OMK_LOG_WARN, "trace: mono library key %x steps %d, tab %d item %d", (u32)key, (int)d->steps,
                     lib.tab, mono_item);
        mono_lib_sync();
        row = lib_find(&lib, mono_item>=0?nlooks+mono_item:mono_item);
        if (row < 0)
            row = lib_step(&lib, 0, 1);
        it = lib.row[row];
        /* R5-16, as library_key: the strip; Down edits (the editor's Right), Up its More (INFO), INFO the card */
        if (key == OMK_KEY_DIAL_REAR) {     /* round 20: the rear dial the tabs, the front along the strip */
            if (d->steps)
                library_focus(lib_tab_turn(it, d->steps, 0));
            d->leave = 0;
            return 1;
        }
        if (key == OMK_KEY_LEFT || key == OMK_KEY_RIGHT || key == OMK_KEY_DIAL_FRONT) {
            int delta = key == OMK_KEY_LEFT ? -1 : key == OMK_KEY_RIGHT ? 1 : d->steps;
            if (delta)
                library_focus(lib.row[lib_move(row, delta)]);
            d->leave = 0;
            return 1;
        }
        if (key == OMK_KEY_INFO) {
            if (lib.tab != LT_STOCK) {      /* round 28: Stock has no card */
                style.lib_card = !style.lib_card;
                mono_draw();
            }
            d->leave = 0;
            return 1;
        }
        if (key == OMK_KEY_UP) {
            if (it < 0) {
                d->leave = 0;
                return 1;
            }
            key = d->key = OMK_KEY_INFO;    /* mono_key: its More */
        } else if (key == OMK_KEY_DOWN) {
            if (it == LR_STOCK || LR_IS_MODE(it)) {
                if (LR_IS_MODE(it)) {       /* a stock mode's own settings */
                    if (se_open(it, &mono.message))
                        se_draw();
                    else
                        mono_draw();
                }
                d->leave = 0;
                return 1;
            }
            key = d->key = OMK_KEY_RIGHT;   /* mono_key: edit */
        }
        if (LR_IS_MODE(it) && key == OMK_KEY_OK) {
            tail = OMK_KEY_OK;
            if (stock_choose(d, it, &mono.message))
                return 1;
            mono_draw();
            d->leave = 0;
            return 1;
        }
        if (it == LR_STOCK && key == OMK_KEY_OK) {
            mono_end();
            d->leave = 0;
            return 1;
        }
        if (it == LR_SETTINGS && (key == OMK_KEY_OK || key == OMK_KEY_RIGHT || key == OMK_KEY_INFO)) {
            sheet_open(SH_SETTINGS);
            mono_draw();
            d->leave = 0;
            return 1;
        }
        if (it == LR_NEW_MONO && (key == OMK_KEY_OK || key == OMK_KEY_RIGHT || key == OMK_KEY_INFO)) {
            if (key != OMK_KEY_INFO)
                mono_edit(&mono, &mono_lib, mono_writable, -1);
            mono_draw();
            d->leave = 0;
            return 1;
        }
    }
    if (mono.page == MP_EDITOR && mono.focus && mono.live) {   /* R5-15: the trash button held - Live View only */
        if (d->key == OMK_KEY_DELETE || d->key == OMK_KEY_DELETE_UP) {
            trash_down = trash_held = style.ws_peek = 0;   /* round 33d: as colour's ws_trash - a press nothing here
                                                          (no subheadings), no held Live View (no release comes) */
            mono_draw();
            d->leave = 0;
            return 1;
        }
    }
    style.ws_peek = 0;
    trash_down = 0;
    switch (mono_key(&mono, &mono_lib, mono_writable, d->key, d->steps)) {
    case MA_PASS:
        return 0;
    case MA_LEAVE:
        mono_end();
        break;
    case MA_MORE:
        sheet_open(SH_WSMORE);mono_draw();break;
    case MA_LEAVE_DRAFT:                    /* R4-9: leaving saves the changes, as colour (no Keep these changes?) */
        mono.op=mono.editing>=0?MO_REPLACE:MO_COPY;
        mono.op_index=mono.editing>=0?mono.editing:mono.cursor;
        if(!mono_writable){mono_resume=mono;mono_keep=3;mono.page=MP_LIBRARY;}
        else{
            mono.page=MP_LIBRARY;
            if(mono_queue_save())mono_left=1;else mono.page=MP_EDITOR;
        }
        mono_draw();break;
    case MA_COMMIT:
    case MA_APPLY: {
        if(mono_target()<0){
            sheet_open(SH_HOME);
            mono_draw();
        }else if(mono_apply(d,(u32)mono_target()))return 1;
        break;
    }
    case MA_SLOTS:
        slots_open();mono_draw();break;
    case MA_SAVE:
        mono_queue_save();
        mono_draw();
        break;
    default:
        mono_draw();
    }
    d->leave = 0;
    return 1;
}

static void sync_copies(void)
{
    for (u32 i=0;i<library.count;i++) {    /* all of them: a rename or delete changes earlier copies */
        for(int j=0;j<EV_COUNT;j++)copy_values[i][j]=library.copies[i].values[j];
        for(int j=0;j<RX_COUNT;j++)copy_x[i][j]=library.copies[i].x[j];
        copy_curve[i]=library.copies[i].curve;
        looks[imported+i]=library.copies[i].look;
        for(int j=0;j<=LOOK_NAME;j++)shelf_names[imported+i][j]=looks[imported+i].name[j];
    }
    nlooks=imported+(int)library.count;
}
static void persist_library(void *arg)
{
    (void)arg;
    persist_due=api->card_busy()!=0;
    if(persist_due)return;
    archive_job=studio_write(api,self,&pending_library)?2:-1;
}
static void collect_job_as(int state)
{
    if(state==2){
        library=pending_library;
        if(archive_op==OP_DELETE)
            for(u32 k=0;k<PROFILES;k++){
                /* No apply can be pending: delete is refused while one is, and no key applies before this */
                int at=(int)stepped[k]-1;
                if(at==op_index){
                    for(int j=0;j<=LOOK_NAME;j++)gone_name[k][j]=shelf_names[at][j];
                    stepped[k]=0;
                }else if(at>op_index)stepped[k]--;
                at=(int)held[k].index-1;
                if(at==op_index)held[k].index=0;
                else if(at>op_index)held[k].index--;
            }
        if(archive_op==OP_RENAME){
            held_name(renamed_was,shelf_names[op_index]);
            renamed=op_index+1;
            for(u32 k=0;k<PROFILES;k++)
                if((int)held[k].index-1==op_index)
                    for(int j=0;j<LOOK_NAME;j++)held[k].name[j]=library.copies[op_index-imported].look.name[j];
        }
        sync_copies();
        if(view.open){
            view.count=nlooks;
            view.applied=view.slot>=0&&stepped[view.slot]?(int)stepped[view.slot]-1:-1;
            if(view.cursor>=nlooks)view.cursor=nlooks-1;
        }
        if(archive_op==OP_COPY && copy_applied>=0 && !stepped[copy_applied] && !held[copy_applied].index){
            /* Save new and apply: the profile holds the new copy, unless another recipe was put on it since (D164) */
            stepped[copy_applied]=(u8)nlooks;held[copy_applied].index=(u8)nlooks;
        }
        int drafts=!ws_op || commit_id==ws_id;  /* of the draft open now, not of one before it */
        if(ws_op && drafts && archive_op==OP_COPY)wsd.src=nlooks-1;    /* auto-save: the draft is the new recipe from here */
        if(archive_op==OP_COPY || archive_op==OP_REPLACE){
            if(!ws_autosave)ws_keep=0;
            if(drafts && (!ws_op || ws_gen==commit_gen))wsd.dirty=0;   /* changed since: the next save takes them */
        }
        if(archive_op==OP_DELETE && restore_to>=0 && view.open){view.cursor=restore_to;style.lib_item=restore_to;}
        if(visit && visit==job_visit && archive_op!=OP_STAR && !ws_autosave){
            if(archive_op==OP_COPY)view.cursor=nlooks-1;
            if(!(style.strip.on && archive_op==OP_RENAME && style.page==ST_WORKSPACE))   /* renamed from its More: still there */
                style.page=ST_LIBRARY;
            style.renaming=0;style.editing=-1;
        }
    }
    if(state==-1 && (archive_op==OP_COPY || archive_op==OP_REPLACE) && copy_applied>=-1 && wsd.dirty)
        ws_keep=2;                          /* Applied, not saved: the draft waits for the next visit */
    copy_applied=-1;
    if(ws_autosave && visit && visit==job_visit){if(state!=2)style.message="Not saved: card write failed";}
    else if(visit && visit==job_visit){
        static const char *const done[]={"Favourite updated","Copy saved","Renamed","Deleted","Copy updated","Home saved"};
        style.message=state==2?(archive_op==OP_DELETE && restore_to>=0?"Card version restored":done[archive_op]):"Card write failed";
    }
    restore_to=-1;
    ws_autosave=ws_op=0;
    __asm__ volatile("" ::: "memory");      /* all of it before the job is free: the UI task may queue the next one at once */
    archive_job=0;
}
static void collect_job(void)
{
    int state=archive_job;
    if(job_claim || (state!=2 && state!=-1))return;
    if(copy_applied>=0 && studio_apply_job)return;  /* Save new and apply: the core task's held first, then the new index */
    collect_job_as(state);
}
#ifndef CLAIM_CUT
#define CLAIM_CUT()                         /* tests/test_tasks.c comes in with a key here */
#endif
/* D200, core task, Studio closed: the end of a save is taken over in a key, and with none to come the change that waits behind it
 * stayed unsaved until Studio was opened again, or was lost with the camera switched off. Taken over here then; a key that comes
 * meanwhile finds the job still under way (3) */
static void collect_left(void)
{
    int state;
    job_claim=1;                            /* the UI task cuts in whole: from here to the 3 it does not collect the same end */
    __asm__ volatile("" ::: "memory");
    state=archive_job;
    if(visit || !ws_commit_due || (state!=2 && state!=-1) || (copy_applied>=0 && studio_apply_job)){job_claim=0;return;}
    CLAIM_CUT();
    archive_job=3;
    __asm__ volatile("" ::: "memory");
    job_claim=0;
    collect_job_as(state);
}
/* draft_name, trimmed, into name: 0 - empty or taken by another look than `self` (-1 none) */
static int take_name(char name[LOOK_NAME+1],int self)
{
    int length=LOOK_NAME;
    while(length && draft_name[length-1]==' ')length--;
    if(!length){style.message="Choose a name";return 0;}
    for(int j=0;j<=LOOK_NAME;j++)name[j]=j<length?draft_name[j]:0;
    for(int j=0;j<nlooks;j++)if(j!=self && same_name(name,shelf_names[j])){
        style.message="Name already in use";return 0;
    }
    return 1;
}
static void queue_library(int op)
{
    int at=view.cursor,c0=at-imported;
    if(!archive_writable){style.message="Library read only";return;}
    if(archive_job){style.message="Saving to card";return;}
    struct studio_blend blend=save_blend;
    save_blend.on=0;                        /* one queue only: a later save sets it again */
    pending_library=library;
    pending_library.home=home_put(style.home[0]);   /* the home travels with every write (archive v2 header) */
    if(op==OP_COPY){
        if(library.count>=STUDIO_COPIES){style.message="Not saved: too many recipes";return;}
        struct studio_copy *c=&pending_library.copies[pending_library.count];
        int origin=copy_origin;
        copy_origin=0;
        c->look=style.draft;
        if(!take_name(c->look.name,origin-1))return;
        int film=film_at(origin-1);
        c->origin=(signed char)(film>=0?ORIGIN_FILM:origin);
        for(int j=0;j<=LOOK_NAME;j++)c->origin_name[j]=film>=0?films[film].stem[j]:origin?looks[origin-1].name[j]:0;
        for(int j=0;j<EV_COUNT;j++)c->values[j]=ed.v[j];
        for(int j=0;j<RX_COUNT;j++)c->x[j]=draft_x[j];
        c->curve=draft_curve;
        for(int j=0;j<12;j++){c->look.hue[j]=ed.v[EV_HUE+j];c->look.light[j]=ed.v[EV_LIGHT+j];}
        c->look.sharpness=ed.v[EV_SHARP]<-2?-2:ed.v[EV_SHARP];
        pending_library.blends[pending_library.count]=blend;
        pending_library.count++;
    }else if(op==OP_REPLACE){               /* the copy being edited, in place: its name, index and favourite stay */
        c0=style.editing;at=imported+c0;
        if(c0<0 || c0>=(int)library.count){style.message="Not a saved copy";return;}
        struct studio_copy *c=&pending_library.copies[c0];
        char name[LOOK_NAME+1];
        for(int j=0;j<=LOOK_NAME;j++)name[j]=c->look.name[j];
        c->look=style.draft;
        for(int j=0;j<=LOOK_NAME;j++)c->look.name[j]=name[j];
        for(int j=0;j<EV_COUNT;j++)c->values[j]=ed.v[j];
        for(int j=0;j<RX_COUNT;j++)c->x[j]=draft_x[j];
        c->curve=draft_curve;
        for(int j=0;j<12;j++){c->look.hue[j]=ed.v[EV_HUE+j];c->look.light[j]=ed.v[EV_LIGHT+j];}
        c->look.sharpness=ed.v[EV_SHARP]<-2?-2:ed.v[EV_SHARP];
        pending_library.blends[c0]=blend;
    }else if(op==OP_RENAME){
        if(c0<0 || c0>=(int)library.count){style.message="Not a saved copy";return;}
        if(!take_name(pending_library.copies[c0].look.name,at))return;
        if(same_name(pending_library.copies[c0].look.name,shelf_names[at])){
            style.page=ST_LIBRARY;style.renaming=0;style.message="Name unchanged";return;
        }
    }else if(op==OP_DELETE){
        if(c0<0 || c0>=(int)library.count){style.message="Not a saved copy";return;}
        /* Applying a look moves through the core task: delete waits for it, so its index cannot be renumbered */
        if(studio_apply_job){style.message="Applying - try again";return;}
        for(u32 j=(u32)c0;j+1<library.count;j++){
            pending_library.copies[j]=library.copies[j+1];pending_library.blends[j]=library.blends[j+1];
        }
        pending_library.count--;
        pending_library.blends[pending_library.count].on=0;
        for(int j=0;j<EV_COUNT;j++)pending_library.copies[pending_library.count].values[j]=0;
        for(int j=0;j<RX_COUNT;j++)pending_library.copies[pending_library.count].x[j]=0;
        {
            struct studio_copy *z=&pending_library.copies[pending_library.count];
            for(u32 j=0;j<sizeof(z->look);j++)((u8 *)&z->look)[j]=0;
            z->origin=0;
            for(int j=0;j<=LOOK_NAME;j++)z->origin_name[j]=0;
        }
        for(int j=LOOK_MAX+c0;j+1<LOOK_MAX+STUDIO_COPIES;j++)pending_library.fav[j]=library.fav[j+1];
        pending_library.fav[LOOK_MAX+STUDIO_COPIES-1]=0;
    }else *colour_fav(&pending_library,at)^=1;
    archive_op=op;op_index=at;job_visit=visit;archive_job=1;
    if(api->defer(self,persist_library,0)){archive_job=0;style.message="Busy - try again";}
    else style.message="Saving to card";
}
/* Library entry i as a recipe: a saved copy's own values; a built-in look over the destination profile's INI settings with
 * the look's Hue, Lightness and Sharpness (what applying it gives the profile) */
static void look_wb_of(int i,signed char *x)
{
    int m=i<bank_n?look_wb[i][0]-1:-1,k=i<bank_n?look_wb[i][1]:0;
    x[RX_WB]=RXW_DAYLIGHT;
    if(m>=0 && m<RXW_COUNT && (m!=RXW_KELVIN || (k>=RX_KELVIN_LO && k<=RX_KELVIN_HI))){
        x[RX_WB]=(signed char)m;
        if(m==RXW_KELVIN)x[RX_KELVIN]=(signed char)k;
    }
}
static void resolve(int i,struct recipe *r)
{
    if(bank_recipes && i<bank_n){*r=bank_recipes[i];return;}  /* another camera's look: all its values are its own */
    r->look=looks[i];
    for(int j=0;j<RX_COUNT;j++)r->x[j]=i>=imported?copy_x[i-imported][j]:0;   /* a look: no effects */
    if(i<imported){                         /* owner, round 12: a look comes with its own WB, not the camera's: LOOKS.BIN's
                                               (R5-3, bytes 39 and 40), else Daylight (the films are daylight stock) */
        look_wb_of(i,r->x);
        if(film_at(i)>=0)film_id_put(r->x+RX_FILM,films[film_at(i)].id);
    }
    if(i>=imported)r->curve=copy_curve[i-imported];else for(u32 j=0;j<sizeof(r->curve);j++)((u8 *)&r->curve)[j]=0;
    if(i>=imported)for(int j=0;j<EV_COUNT;j++)r->v[j]=copy_values[i-imported][j];
    else if(film_at(i)>=0)for(int j=0;j<EV_COUNT;j++)r->v[j]=0;    /* the film as it is */
    else{
        pack(&ini[view.slot],r->v);
        for(int j=0;j<12;j++){r->v[EV_HUE+j]=looks[i].hue[j];r->v[EV_LIGHT+j]=looks[i].light[j];}
        r->v[EV_SHARP]=looks[i].sharpness;
    }
}
/* draft_name: "<prefix> NN", the first number no look's name uses (after deletes too), past 99 while it fits LOOK_NAME;
 * the prefix is the first word of p, at most 8 characters */
/* R5-16: a card look's edit is saved under its own name, standing in for it (copy_origin: the look + 1 for the next
 * new copy, 0 a recipe of its own) */
static void default_name(const char *prefix);
static const char *ws_prefix(void);
/* A name after another: "Portra 400 2", the next number free. A name that is a number of one still there counts on from it */
static void name_after(char out[LOOK_NAME+1],const char *from,const char (*names)[SHELF_NAME+1],int count)
{
    int len=0,cut;
    char base[LOOK_NAME+1];
    while(len<LOOK_NAME && from[len])len++;
    while(len && from[len-1]==' ')len--;
    for(cut=len;cut>0 && len-cut<2 && from[cut-1]>='0' && from[cut-1]<='9';)cut--;
    if(cut>1 && cut<len && from[cut-1]==' ')
        for(int i=0;i<count;i++){
            int j=0;
            while(j<cut-1 && names[i][j]==from[j])j++;
            if(j==cut-1 && !names[i][j]){len=cut-1;break;}
        }
    for(int j=0;j<=LOOK_NAME;j++)base[j]=j<len?from[j]:0;
    for(int n=2;n<100;n++){
        int digits=n<10?1:2,end=len,used=0;
        if(end>LOOK_NAME-1-digits){         /* no room: shorter, and not in the middle of a number */
            end=LOOK_NAME-1-digits;
            if(base[end]>='0' && base[end]<='9')while(end>1 && base[end-1]>='0' && base[end-1]<='9')end--;
        }
        while(end>1 && base[end-1]==' ')end--;
        for(int j=0;j<LOOK_NAME;j++)out[j]=j<end?base[j]:' ';
        out[LOOK_NAME]=0;
        if(n>9)out[end+1]=(char)('0'+n/10);
        out[end+digits]=(char)('0'+n%10);
        for(int i=0;i<count && !used;i++){
            int j=0;
            while(j<=end+digits && names[i][j]==out[j])j++;
            used=j>end+digits && (j==LOOK_NAME || !names[i][j]);
        }
        if(!used)return;
    }
}
static char ws_named[LOOK_NAME+1];          /* the name the draft not saved yet is to have (a copy: name_after), "" its own */
static void new_name(void)
{
    copy_origin=0;
    if(wsd.src<0 && ws_named[0]){for(int j=0;j<=LOOK_NAME;j++)draft_name[j]=ws_named[j];return;}
    if(wsd.src>=0 && wsd.src<imported && stand_in(wsd.src)<0){
        int j=0;
        for(;j<LOOK_NAME && shelf_names[wsd.src][j];j++)draft_name[j]=shelf_names[wsd.src][j];
        for(;j<LOOK_NAME;j++)draft_name[j]=' ';
        draft_name[LOOK_NAME]=0;
        copy_origin=wsd.src+1;
        return;
    }
    default_name(ws_prefix());
}
static void default_name(const char *prefix)
{
    int p=0;
    for(int j=0;j<LOOK_NAME;j++)draft_name[j]=' ';
    draft_name[LOOK_NAME]=0;
    while(prefix[p] && prefix[p]!=' ' && p<8){draft_name[p]=prefix[p];p++;}
    for(int n=1;n<1000;n++){
        int used=0,digits=n<100?2:3,end=p+1+digits;
        if(end>LOOK_NAME)break;
        for(int q=0;q<digits;q++)draft_name[end-1-q]=(char)('0'+(q==0?n%10:q==1?n/10%10:n/100));
        for(int j=0;j<nlooks && !used;j++){
            int same=1;
            for(int q=0;q<end;q++)if(shelf_names[j][q]!=draft_name[q])same=0;
            used=same && !shelf_names[j][end];
        }
        if(!used)return;
        for(int q=p+1;q<LOOK_NAME;q++)draft_name[q]=' ';
    }
}
static void put_text(char *t,u32 cap,u32 *n,const char *s)
{
    while(*s && *n+1<cap)t[(*n)++]=*s++;
    t[*n]=0;
}
static int copy_room(void)
{
    if(!archive_writable){style.message="Library read only";return 0;}
    if(library.count>=STUDIO_COPIES){style.message="Not saved: too many recipes";return 0;}
    return 1;
}
/* The Colour Profile's settings as they are now (Base: Start from Colour n now): its camera cells (saturations,
 * Contrast, Sharpness, tone) read through the cell reader, and CADCOLOR's settings in force for it (own, else INI and
 * look). Not the WB shift, which is no profile cell. 0; -1 not read (style.message says why) */
static int capture_recipe(struct recipe *r)
{
    u32 k=(u32)view.slot;
    u16 cells[LOOK_CELLS];s16 got[LOOK_CELLS];
    if(no_dest || k>=PROFILES){style.message="No Colour Profile to capture";return -1;}
    for(u32 j=0;j<sizeof(*r);j++)((u8 *)r)[j]=0;
    if(cc_home){                            /* Color Creator: its tables, the camera settings of the recipe it holds */
        unsigned at=stepped[k]?stepped[k]:held[k].index;
        if(at && at<=(unsigned)nlooks)r->look=looks[at-1];
        for(int j=0;j<LOOK_NAME;j++)r->look.name[j]=0;
        pack(&prof[k],r->v);
        for(int j=0;j<12;j++){r->look.hue[j]=r->v[EV_HUE+j];r->look.light[j]=r->v[EV_LIGHT+j];}
        r->v[EV_SHARP]=own[k].on?own[k].v[EV_SHARP]:r->look.sharpness;
        if(recipe_check(r)){style.message="Settings out of range";return -1;}
        return 0;
    }
    look_cells(&r->look,k,cells,got);
    if(cad->prof_read(self,cells,got,LOOK_CELLS)){style.message="Camera settings not read";return -1;}
    for(int j=0;j<LOOK_CELLS;j++)cp_own_of(cells[j],&got[j]);   /* round 24: a preview's over them: their own */
    for(int j=0;j<12;j++)r->look.sat[j]=(signed char)got[j];
    r->look.contrast=(signed char)got[12];r->look.sharpness=(signed char)got[13];
    r->look.highlights=(signed char)got[14];r->look.midtones=(signed char)got[15];r->look.shadows=(signed char)got[16];
    pack(&prof[k],r->v);
    for(int j=0;j<12;j++){r->look.hue[j]=r->v[EV_HUE+j];r->look.light[j]=r->v[EV_LIGHT+j];}
    film_id_put(r->x+RX_FILM,prof[k].film);
    r->v[EV_SHARP]=r->look.sharpness;
    if(r->look.sharpness==-2 && own[k].on && own[k].v[EV_SHARP]<-2)r->v[EV_SHARP]=own[k].v[EV_SHARP];
    if(recipe_check(r)){style.message="Camera settings out of range";return -1;}
    return 0;
}
static void neutral(struct recipe *r){for(u32 j=0;j<sizeof(*r);j++)((u8 *)r)[j]=0;}
static void ws_texts(void);
/* A name for a blend's part: the text the workspace shows, within LOOK_NAME */
static void part_name(struct studio_copy *c,const char *name)
{
    int j=0;
    for(;j<LOOK_NAME && name[j];j++)c->look.name[j]=name[j];
    for(;j<=LOOK_NAME;j++)c->look.name[j]=0;
}
/* The workspace's blend for the next save (MIGRATION.md step 9): base and B as values, their names, amount, adjustments */
static void ws_blend_out(void)
{
    save_blend.on=0;
    if(wsd.blend==WS_OFF)return;
    ws_texts();
    for(int j=0;j<EV_COUNT;j++){save_blend.base.values[j]=wsd.base.v[j];save_blend.b.values[j]=wsd.b.v[j];}
    for(int j=0;j<RX_COUNT;j++){save_blend.base.x[j]=wsd.base.x[j];save_blend.b.x[j]=wsd.b.x[j];}
    save_blend.base.curve=wsd.base.curve;save_blend.b.curve=wsd.b.curve;save_blend.curve_own=(u8)wsd.curve_own;
    save_blend.base.look=wsd.base.look;save_blend.b.look=wsd.b.look;
    part_name(&save_blend.base,wsd.base_src==WS_NEUTRAL?"":wsd.base_src==WS_KEPT?wsd.base.look.name:style.ws_base);
    part_name(&save_blend.b,style.ws_blend);
    save_blend.share=(u8)wsd.share;
    for(int p=0;p<WP_COUNT;p++)save_blend.adj[p]=wsd.adj[p];
    save_blend.on=1;
}
/* The workspace on a recipe: src the library index (-1 a new recipe), starting from base_src's values */
static void ws_open(int src,int base_src,const struct recipe *base)
{
    ws_id++;ws_commit_due=0;ws_named[0]=0;  /* a save waiting was the draft before this one */
    for(u32 j=0;j<sizeof(wsd);j++)((u8 *)&wsd)[j]=0;
    wsd.src=src;wsd.base_src=base_src;wsd.base=*base;wsd.blend=-1;wsd.share=50;
    style.page=ST_WORKSPACE;style.ws_focus=0;style.ws_tool=WT_BASE;style.ws_sector=0;style.message=0;ws_channel=0;ws_zone=2;
    for(int t=0;t<WT_COUNT;t++)style.ws_ctl[t]=0;
}
static void open_new(void){struct recipe r;neutral(&r);ws_open(-1,WS_NEUTRAL,&r);}
/* The workspace on library entry i; a recipe saved from a blend opens as that blend, if it still gives the saved values */
static void ws_open_entry(int i)
{
    struct recipe r,v;
    resolve(i,&r);
    ws_open(i,i,&r);
    if(i<imported || i>=nlooks || !library.blends[i-imported].on)return;
    const struct studio_blend *b=&library.blends[i-imported];
    static struct ws_draft kept;       /* static: the UI task's stack is small */
    kept=wsd;
    kept.base.look=b->base.look;kept.b.look=b->b.look;
    for(int j=0;j<EV_COUNT;j++){kept.base.v[j]=b->base.values[j];kept.b.v[j]=b->b.values[j];}
    for(int j=0;j<RX_COUNT;j++){kept.base.x[j]=b->base.x[j];kept.b.x[j]=b->b.x[j];}
    kept.base.curve=b->base.curve;kept.b.curve=b->b.curve;
    kept.curve_own=b->curve_own;kept.curve=r.curve;
    kept.base_src=kept.blend=WS_KEPT;kept.share=b->share;
    for(int p=0;p<WP_COUNT;p++)kept.adj[p]=b->adj[p];
    ws_value(&kept,&v);
    for(int j=0;j<EV_COUNT;j++)if(v.v[j]!=r.v[j])return;   /* not what was saved: open the values alone */
    for(int j=0;j<RX_COUNT;j++)if(v.x[j]!=r.x[j])return;
    wsd=kept;
}
/* The workspace's texts for the frame */
/* What OK does with the workspace's recipe (spec 6.2): apply it unchanged (or, on a read only card, unsaved), save
 * your recipe in place, or save a new one; each then applied */
enum { WC_APPLY, WC_SAVE, WC_SAVE_NEW };
static int ws_commit_kind(void)
{
    if((!wsd.dirty && wsd.src>=0) || !archive_writable)return WC_APPLY;
    return wsd.src>=imported && wsd.src<nlooks?WC_SAVE:WC_SAVE_NEW;
}
/* A new recipe's automatic name comes from its base (spec 6.2) */
static const char *ws_prefix(void)
{
    return wsd.blend!=WS_OFF?"Mix":wsd.base_src==WS_CAPTURE?"Capture":wsd.base_src>=0&&wsd.base_src<nlooks?
           shelf_names[wsd.base_src]:wsd.base_src==WS_KEPT&&wsd.base.look.name[0]?wsd.base.look.name:"New";
}
static void ws_texts(void)
{
    static char what[40],base[20],title[40];
    u32 n=0;
    style.ws=&wsd;
    style.lib_recipe=lib_recipe_cb;style.film=lib_film_cb;style.colour_count=nlooks;style.colour_names=shelf_names;   /* round 30: Base's strips */
    style.ws_title=wsd.src>=imported&&wsd.src<nlooks?shelf_names[wsd.src]:"New recipe";
    if(wsd.src>=0&&wsd.src<imported){        /* R5-16: a card look is edited in place (a copy stands in for it) */
        put_text(title,sizeof(title),&n,shelf_names[wsd.src]);
        style.ws_title=title;n=0;
    }
    if(wsd.base_src==WS_NEUTRAL)style.ws_base="Neutral";
    else if(wsd.base_src==WS_CAPTURE){
        n=0;put_text(base,sizeof(base),&n,cc_home?"Color Creator now":"Colour 1 now");
        if(!cc_home)base[7]=(char)('1'+view.slot);
        style.ws_base=base;
    }
    else if(wsd.base_src==WS_KEPT)style.ws_base=wsd.base.look.name[0]?wsd.base.look.name:"Neutral";
    else style.ws_base=wsd.base_src<nlooks?shelf_names[wsd.base_src]:"?";
    style.ws_blend=wsd.blend>=0&&wsd.blend<nlooks?shelf_names[wsd.blend]:wsd.blend==WS_KEPT?wsd.b.look.name:"Off";
    n=0;what[0]=0;
    if(!archive_writable)put_text(what,sizeof(what),&n,"Card read only");
    else if(wsd.src<0){put_text(what,sizeof(what),&n,"From ");put_text(what,sizeof(what),&n,style.ws_base);}
    else if(wsd.src<imported)put_text(what,sizeof(what),&n,"From card: saved as edited");
    else put_text(what,sizeof(what),&n,"Your recipe");
    style.ws_what=what;
    {
        style.ws_ok="Done";                 /* round 13: in force and saved as you go; OK sets the WB and leaves */
    }
}
/* Base's Start from and Blend with: the next choice steps away (Neutral, Colour n now, then the library; Off, then the
 * library) */
static void ws_cycle(int blend,int steps)
{
    int first=blend?-1:no_dest?-1:-2,count=nlooks-first,cur=blend?wsd.blend:wsd.base_src;
    if(!blend && cur==WS_CAPTURE && no_dest)cur=WS_NEUTRAL;
    if(cur==WS_KEPT)cur=first;              /* a saved blend's own values: the choices start over */
    int at=((cur-first+steps)%count+count)%count+first;
    if(!blend && at==-2)at=WS_CAPTURE;
    struct recipe r;
    if(blend){
        if(at>=0){resolve(at,&wsd.b);if(wsd.blend==WS_OFF)wsd.share=50;}
        wsd.blend=at;
    }else{
        if(at==WS_NEUTRAL)neutral(&r);
        else if(at==WS_CAPTURE){if(capture_recipe(&r))return;}
        else resolve(at,&r);
        wsd.base=r;wsd.base_src=at;
    }
    wsd.dirty=1;
}
/* A dial on control c */
/* R5-14: the front dial on a control (a pair: the bar highlighted, half 1 the second); the rear dial is the tool */
static void ws_dial(const struct ws_ctl *c,int half,int steps)
{
    switch(c->kind){
    case CK_NUM:ws_step(&wsd,c->front,steps);break;
    case CK_KELVIN:{
        struct recipe v;
        ws_value(&wsd,&v);
        if(ws_ctl_on(c,&v))ws_step(&wsd,c->front,steps);
        else ws_set(&wsd,WP_WBMODE,RXW_KELVIN);  /* R5-15 (owner): the dial on Kelvin makes it the mode */
        break;}
    case CK_PAIR:{
        struct recipe v;
        int second=half&&c->rear>=0,p=second?c->rear:c->front;
        ws_value(&wsd,&v);
        ws_step(&wsd,p,steps);
        /* owner 2026-12-14: a band's colour turned no longer sets its strength (it jumped from Off to 3) */
        if(!second && c->front==WP_BASE2 && !ws_get(&v,WP_BASE_MIX))ws_set(&wsd,WP_BASE_MIX,3);   /* R5-25: seen */
        break;}
    case CK_START:ws_cycle(0,steps);break;
    case CK_BLEND:ws_cycle(1,steps);break;
    case CK_AMOUNT:
        if(wsd.blend!=WS_OFF){
            int w=wsd.share+5*steps;        /* 5 % a click: the rear dial's 10 is the tool's now */
            wsd.share=w<0?0:w>MIX_MAX?MIX_MAX:w;wsd.dirty=1;
        }
        break;
    }
}
/* R5-14 (owner round 15: "the rear dial should be reserved for changing the control screens", and the D-pad could not
   reach some parts): a tool's panel as a list of stops, top to bottom, where Up/Down go */
struct ws_stop{signed char part,ctl,half;};
static int tone_pt=2;                   /* R5-39: the Tone curve's point (0 black .. 4 white) while on Contrast */
/* R5-39: the tools with a column down the left (Colour All and Wheel: H S L; Colour grade: the zones) */
/* The Tone curve's channel steps (RGB, R, G, B round): the D-pad's point kept, Contrast's place the midtones */
static void tone_channel(int steps)
{
    ws_channel=((ws_channel+steps)%WS_CHANNELS+WS_CHANNELS)%WS_CHANNELS;
    if(style.ws_ctl[WT_TONE]>4)style.ws_ctl[WT_TONE]=ws_channel?tone_pt:style.ws_ctl[WT_TONE];
}
/* The grade's zones down its column: Highlights, Midtones, Shadows, All (owner: Highlights at the top) */
static const signed char zone_order[WS_ZONES]={2,1,0,3};
static int zone_row(int z){for(int i=0;i<WS_ZONES;i++)if(zone_order[i]==z)return i;return 0;}
static void grade_zone(int steps)
{
    ws_zone=zone_order[((zone_row(ws_zone)+steps)%WS_ZONES+WS_ZONES)%WS_ZONES];
    if(style.ws_ctl[WT_SPLIT]>2 && ws_zone==3)style.ws_ctl[WT_SPLIT]=0;   /* All: no Blending or Balance */
}
static int ws_has_column(int t,int view,int n){(void)n;return (t==WT_COLOUR&&view%3!=0)||t==WT_SPLIT||t==WT_TONE;}   /* Tone: RGB R G B; grade: H M S All */
static int ws_stops(int t,int view,const struct ws_ctl *c,int n,struct ws_stop *out)
{
    int k=0;
    (void)ws_views;                         /* R5-15: no stop for the views' switch - INFO cycles them */
    /* R5-39 (owner, mock-ups 2026-12-14): Colour's H S L (All, Wheel) and Colour grade's zones are a column down the
       panel's left, not a stop: Left onto it, Up/Down along it (ws_column_key) */
    if(t==WT_COLOUR){
        out[k].part=WS_PART_COLOUR;out[k].ctl=0;out[k++].half=0;
        if(view%3==0)for(int i=0;i<n;i++){out[k].part=WS_PART_CTL;out[k].ctl=(signed char)i;out[k++].half=0;}
        return k;
    }
    if(t==WT_SPLIT && view==1 && n>=3){     /* the grade's wheel: the zone's dot one stop (the rear dial its hue round
                                               the wheel, the front its saturation, owner round 22), its Luminance */
        out[k].part=WS_PART_CTL;out[k].ctl=0;out[k++].half=0;
        out[k].part=WS_PART_CTL;out[k].ctl=2;out[k++].half=0;
        return k;
    }
    if(t==WT_TONE && view==0 && n>=5){   /* R G B: five points, no Contrast */      /* R5-39 (owner: "the dpad move down from the curve to the contrast"): the
                                               curve one stop, its point the rear dial's; then Contrast */
        int s=style.ws_ctl[WT_TONE];
        if(s>=0&&s<5)tone_pt=s;
        out[k].part=WS_PART_CTL;out[k].ctl=(signed char)tone_pt;out[k++].half=0;
        for(int i=5;i<n;i++){out[k].part=WS_PART_CTL;out[k].ctl=(signed char)i;out[k++].half=0;}
        return k;
    }
    if(t==WT_WB && view==1){                /* R5-39: the grid's Kelvin above it, then the grid (both dials its two
                                               axes); the mode is on the sliders */
        for(int i=0;i<n;i++){
            if(c[i].kind!=CK_KELVIN && c[i].kind!=CK_PAIR)continue;
            out[k].part=WS_PART_CTL;out[k].ctl=(signed char)i;out[k++].half=0;
        }
        return k;
    }
    struct recipe v;
    ws_value(&wsd,&v);
    for(int i=0;i<n;i++){
        if((t==WT_DETAIL||t==WT_FX) && ws_ctl_hidden(c,i,&v))continue;     /* R5-15: an effect's shape while it is off */
        out[k].part=WS_PART_CTL;out[k].ctl=(signed char)i;out[k++].half=0;
        if(c[i].kind==CK_PAIR){out[k].part=WS_PART_CTL;out[k].ctl=(signed char)i;out[k++].half=1;}
    }
    return k;
}
/* The stop the D-pad is on (one that is not there any more, after a view change: the first below the switch) */
static int ws_stop_at(const struct ws_stop *st,int k,int sel)
{
    for(int i=0;i<k;i++){
        if(st[i].part!=style.ws_part)continue;
        if(st[i].part!=WS_PART_CTL || (st[i].ctl==sel && st[i].half==style.ws_half))return i;
    }
    for(int i=0;i<k;i++)if(st[i].part!=WS_PART_SWITCH)return i;
    return 0;
}
static void ws_stop_go(const struct ws_stop *st)
{
    style.ws_part=st->part;
    style.ws_half=st->half;
    if(st->part==WS_PART_CTL)style.ws_ctl[style.ws_tool]=st->ctl;
}
/* Keep the D-pad on a stop the panel has (after a view, a tool or a touch changed what is shown) */
static void ws_stop_fix(void)
{
    struct ws_ctl c[WS_CTLS];
    struct ws_stop st[2*WS_CTLS+2];
    int t=style.ws_tool,n=ws_controls(t,style.ws_sector,c),k,*sel=&style.ws_ctl[t];
    if(*sel<0||*sel>=n)*sel=0;
    k=ws_stops(t,style.ws_view[t]%ws_views(t),c,n,st);
    if(style.ws_part==WS_PART_ROW && ws_has_column(t,style.ws_view[t]%ws_views(t),n))return;   /* on the column */
    {   /* the ctl of a ROW stop is the ws_ctl kept (H, S or L) */
        int i=ws_stop_at(st,k,*sel),keep=*sel;
        ws_stop_go(&st[i]);
        if(st[i].part!=WS_PART_CTL)*sel=keep;
    }
    if(style.ws_half && c[*sel].kind!=CK_PAIR)style.ws_half=0;
}
static void ws_reset_ctl(const struct ws_ctl *c)
{
    struct recipe r;
    switch(c->kind){
    case CK_NUM:case CK_KELVIN:ws_reset(&wsd,c->front);break;
    case CK_PAIR:ws_reset(&wsd,c->front);ws_reset(&wsd,c->rear);break;
    case CK_START:
        if(wsd.src>=0){resolve(wsd.src,&r);wsd.base_src=wsd.src;}else{neutral(&r);wsd.base_src=WS_NEUTRAL;}
        wsd.base=r;wsd.dirty=1;break;
    case CK_BLEND:if(wsd.blend!=WS_OFF){wsd.blend=WS_OFF;wsd.dirty=1;}break;
    case CK_AMOUNT:if(wsd.blend!=WS_OFF){wsd.share=50;wsd.dirty=1;}break;
    }
}
/* Every control of tool t back to where the recipe opened (Colour: all twelve colours) */
static void ws_reset_tool(int t)
{
    struct ws_ctl c[WS_CTLS];
    int keep=ws_channel,keepz=ws_zone;
    for(int k=0;k<(t==WT_COLOUR?12:t==WT_TONE?WS_CHANNELS:t==WT_SPLIT?WS_ZONES:1);k++){   /* Tone: RGB and each channel;
                                                                                          the grade: each zone */
        if(t==WT_TONE)ws_channel=k;
        if(t==WT_SPLIT)ws_zone=k;
        int n=ws_controls(t,k,c);
        for(int i=0;i<n;i++)ws_reset_ctl(&c[i]);
    }
    ws_channel=keep;ws_zone=keepz;
}
static void default_name(const char *prefix);
static int copy_room(void);
static void ws_blend_out(void);
/* OK on the tool list, or Save and apply on Keep these changes?: the recipe applied to the visit's Colour Profile in
 * this press, then saved by the archive job (spec 6.2). A failed save keeps the draft for the next visit. 1 - applied,
 * the visit is over (d->leave set); 0 - not (a message says why), or Apply to asks where first */
static int home_apply(omk_ev_pm_key *d,u32 k,int draft);
static void sheet_open(int kind);
static void edit_selected(void);
static int ws_save_apply(omk_ev_pm_key *d)
{
    u32 k=(u32)view.slot;
    struct recipe v;
    int kind=ws_commit_kind(),rc,index=-1;
    const char *name;
    if(archive_job){style.message="Saving to card - OK again";return 0;}
    ws_value(&wsd,&v);
    if(recipe_check(&v)){style.message="Settings out of range";return 0;}
    if(no_dest){                            /* no Colour Profile under this visit: home, else ask once (spec 6.1) */
        if(cc_home)return home_apply(d,CC_SLOT,1);     /* Color Creator, never asked */
        if(style.home[0]>=0)return home_apply(d,(u32)style.home[0],1);
        sheet_open(SH_HOME);style.home_draft=1;return 0;
    }
    if(kind==WC_APPLY && !wsd.dirty)rc=shelf_apply(k,(u32)wsd.src);
    else{
        if(kind==WC_SAVE){index=wsd.src;name=shelf_names[wsd.src];}
        else if(kind==WC_SAVE_NEW){new_name();name=draft_name;}
        else name=wsd.src>=0?shelf_names[wsd.src]:"Unsaved";
        rc=apply_recipe(k,&v,index,name);
        if(!rc){
            style.draft=v.look;
            for(int j=0;j<EV_COUNT;j++)ed.v[j]=v.v[j];
            for(int j=0;j<RX_COUNT;j++)draft_x[j]=v.x[j];
            draft_curve=v.curve;
            ws_keep=2;                      /* until the archive job says it is saved */
            if(kind!=WC_APPLY)ws_blend_out();
            if(kind==WC_SAVE){style.editing=wsd.src-imported;view.cursor=wsd.src;queue_library(OP_REPLACE);}
            else if(kind==WC_SAVE_NEW){copy_applied=(int)k;queue_library(OP_COPY);}
            if(kind==WC_APPLY || archive_job!=1){copy_applied=-1;}
            else{ws_op=1;ws_autosave=0;commit_gen=ws_gen;commit_id=ws_id;}  /* D164: the workspace's own save, as ws_commit's. Studio opened
                                               again before its end: what is changed there meanwhile stays unsaved until
                                               the next save, and the draft is the new recipe, not one more of the look */
            if(kind!=WC_APPLY && archive_job!=1)
                api->log(self,OMK_LOG_WARN,"studio: applied, not saved (%s)",style.message?style.message:"");
        }
    }
    if(rc){view.apply_failed=1;style.message="Not applied - OK to try again";return 0;}
    if(wsd.src>=0){view.cursor=wsd.src;style.lib_item=wsd.src;}
    style.page=ST_LIBRARY;style.sheet=SH_NONE;style.editing=-1;
    shelf_applied(&view);
    cad->visit_end(self,visit);
    visit=0;
    if(from_scp){from_scp=0;no_dest=0;d->leave=OMK_PM_LEAVE_SHOOTING;}
    return 1;
}
/* Auto-apply: the slot the workspace's recipe goes to (Color Creator; else the visit's Colour Profile). 0 - none */
static int live_slot(u32 *k)
{
    if(cc_home){*k=CC_SLOT;return 1;}
    if(no_dest || view.slot<0 || view.slot>=PROFILES)return 0;
    *k=(u32)view.slot;return 1;
}
/* The camera's WB the draft wants, as write_look records it */
static void ws_wb_want(const struct recipe *v,s16 w[5])
{
    int mode=v->x[RX_WB],wb=rx_wb_camera(mode);
    w[0]=(s16)wb;w[1]=(s16)(wb>=0 && mode==RXW_KELVIN?rx_kelvin(v->x[RX_KELVIN]):0);
    w[2]=(s16)v->look.wb_on;w[3]=v->look.wb_ab;w[4]=v->look.wb_gm;
}
/* 1 - the draft's WB is not the camera's yet (it goes in the next OK press) */
static int ws_wb_pending(void)
{
    struct recipe v;
    s16 w[5];
    u32 k;
    if(mono_visit || !live_slot(&k))return 0;
    ws_value(&wsd,&v);
    ws_wb_want(&v,w);
    if(w[0]<0 && !w[2])return 0;            /* the camera's own WB, no shift: nothing to write */
    for(int i=0;i<5;i++)if(w[i]!=wb_sent[i])return 1;
    return 0;
}
/* In an OK or INFO press (FW-4: the camera takes its settings then): the draft's WB mode, Kelvin and shift, as Save
 * and apply writes them; on a Colour Profile home its cells too */
static void ws_wb_flush(void)
{
    struct recipe v;
    s16 w[5];
    u32 k;
    if(!ws_autosave_on || !ws_wb_pending() || !live_slot(&k))return;
    ws_value(&wsd,&v);
    if(recipe_check(&v))return;
    ws_wb_want(&v,w);
    if(write_look(k,&v.look,w[0],w[1]))api->log(self,OMK_LOG_WARN,"studio: the draft's WB not written");
}
/* A change to the draft: in force on its slot now (the core task's live_done; Color Creator's values here) */
static void ws_live(void)
{
    u32 k;
    ws_gen++;
    if(mono_visit || !visit || !live_slot(&k))return;
    ws_value(&wsd,&live_values);
    if(recipe_check(&live_values))return;
    live_look=live_values.look;
    live_look.sharpness=(signed char)(live_values.v[EV_SHARP]<-2?-2:live_values.v[EV_SHARP]);
    if(cc_home){live_on=1;if(cad->pm_mode()==OMK_PROF_CC)cc_give(&live_look);}
    live_k=k;
    __asm__ volatile("" ::: "memory");      /* all of it before the flag the core task reads */
    live_due=1;
}
/* Auto-save (1 - under way; 0 - nothing to save; -1 - refused: the message says why) - the draft as the slot's recipe (stored, as Save and apply stores it, its camera settings aside) and in the
 * library - your recipe in place, a look's changes as a new recipe under its automatic name, which the draft then is.
 * stay: the workspace stays open (a tool left); else it is being left for the library. 1 - under way */
static int ws_commit(int stay)
{
    struct recipe v;
    int kind=ws_commit_kind(),index=-1;
    u32 k;
    const char *name;
    unsigned gen=ws_gen,id=ws_id;           /* before the draft is read: a key in the middle of the core task's save is a later change */
    __asm__ volatile("" ::: "memory");
    if(!wsd.dirty){ws_commit_due=0;return 0;}
    if(mono_visit && !ws_commit_due)return 0;    /* there only the draft left before (D165) */
    if(stay && !ws_autosave_on && visit)return 0;
    if(archive_job || studio_apply_job){if(stay)ws_commit_due=2;return 0;}   /* again when the card is free */
    ws_commit_due=0;
    ws_value(&wsd,&v);
    if(recipe_check(&v)){style.message="Settings out of range";return 0;}
    int refused=0;
    if(kind==WC_SAVE_NEW && !copy_room()){kind=WC_APPLY;refused=1;}  /* no room: in force, not saved (the message says) */
    if(kind==WC_SAVE){index=wsd.src;name=shelf_names[wsd.src];}
    else if(kind==WC_SAVE_NEW){new_name();name=draft_name;}
    else name=wsd.src>=0?shelf_names[wsd.src]:"Unsaved";
    if(live_slot(&k)){
        applied_values=v;
        held_name(applied_name,name);
        applied_name[LOOK_NAME]=0;
        stepped[k]=(u8)(index+1);
        gone_name[k][0]=0;
        live_due=0;studio_apply_job=APPLY_VALUES|(k<<8)|(u32)(index+1);
    }else k=(u32)-1;
    if(kind==WC_APPLY)return refused?-1:0;
    style.draft=v.look;
    for(int j=0;j<EV_COUNT;j++)ed.v[j]=v.v[j];
    for(int j=0;j<RX_COUNT;j++)draft_x[j]=v.x[j];
    draft_curve=v.curve;
    ws_blend_out();
    copy_applied=kind==WC_SAVE_NEW && k!=(u32)-1?(int)k:-1;
    if(kind==WC_SAVE){style.editing=wsd.src-imported;view.cursor=wsd.src;queue_library(OP_REPLACE);}
    else queue_library(OP_COPY);
    if(archive_job!=1){
        copy_applied=-1;
        api->log(self,OMK_LOG_WARN,"studio: in force, not saved (%s)",style.message?style.message:"");
        return -1;
    }
    ws_autosave=stay;ws_op=1;commit_gen=gen;commit_id=id;
    if(stay)style.message=0;               /* saved quietly: the picture is what matters */
    return 1;
}
/* The draft back to what it was opened on, on the same tool */
static void ws_discard(void)
{
    int t=style.ws_tool;
    if(wsd.src>=0)ws_open_entry(wsd.src);else open_new();
    style.ws_tool=t;ws_keep=0;
}
/* Sheets (spec 5.3): rows for the kind, the cursor on the first (Keep on Delete?) */
/* The next recipe for Paste from: not the one being edited */
static int paste_next(int i,int dir)
{
    for(int k=0;k<nlooks;k++){
        i=((i+dir)%nlooks+nlooks)%nlooks;
        if(i!=wsd.src)return i;
    }
    return i;
}
static void sheet_open(int kind)
{
    {   /* the Reset <tool> row's label, wherever the row is */
        static char reset_text[32];
        u32 q=0;
        reset_text[0]=0;put_text(reset_text,sizeof(reset_text),&q,"Reset ");
        put_text(reset_text,sizeof(reset_text),&q,mono_visit?mono_tools[mono.tool]:ws_tool_names[style.ws_tool]);
        style.reset_label=reset_text;
    }
    static char title[24];
    static char body[40];
    int n=0;u32 q=0;
    style.sheet=kind;style.sheet_row=0;style.sheet_body=0;style.message=0;
    if(kind==SH_MORE){                     /* R5-16: what can be done to a look */
        int copy=view.cursor>=imported,stands=origin_of(view.cursor);
        style.sheet_rows[n++]=SR_EDIT;
        if(archive_writable)style.sheet_rows[n++]=SR_DUP;
        if(copy&&archive_writable)style.sheet_rows[n++]=SR_RENAME;
        style.sheet_rows[n++]=*colour_fav(&library,view.cursor)?SR_UNFAV:SR_FAV;
        if(copy&&archive_writable)style.sheet_rows[n++]=stands?SR_RESTORE:SR_DELETE;
        style.sheet_title=shelf_names[view.cursor];
    }else if(kind==SH_SETTINGS){           /* R4-6: Studio's own settings, not the item's */
        style.sheet_rows[n++]=SR_SLOTS;
        if(archive_writable)style.sheet_rows[n++]=SR_PALETTE;
        style.sheet_title="Settings";
    }else if(kind==SH_WSMORE && mono_visit){
        style.sheet_rows[n++]=SR_RESET_TOOL;     /* round 14: Reset here (hold MENU never reached Studio) */
        if(mono_writable)style.sheet_rows[n++]=SR_SAVEAS;
        if(mono.dirty)style.sheet_rows[n++]=SR_DISCARD;
        style.sheet_title="Monochrome recipe";
    }else if(kind==SH_WSMORE){
        style.sheet_rows[n++]=SR_RESET_TOOL;     /* round 14: Reset here (hold MENU never reached Studio) */
        if(archive_writable)style.sheet_rows[n++]=SR_SAVEAS;
        if(wsd.dirty)style.sheet_rows[n++]=SR_DISCARD;
        if(archive_writable&&wsd.src>=imported&&wsd.src<nlooks)style.sheet_rows[n++]=SR_RENAME;
        if(style.ws_tool!=WT_BASE && nlooks>1){
            u32 q=0;
            paste_text[0]=0;put_text(paste_text,sizeof(paste_text),&q,"Paste ");
            put_text(paste_text,sizeof(paste_text),&q,ws_tool_names[style.ws_tool]);put_text(paste_text,sizeof(paste_text),&q," from");
            style.paste_label=paste_text;style.sheet_rows[n++]=SR_PASTE;
        }
        style.sheet_title=style.ws_title;
    }else if(kind==SH_PASTE){
        style.sheet_rows[n++]=SR_PASTE_FROM;
        if(paste_src<0||paste_src>=nlooks||paste_src==wsd.src)paste_src=paste_next(wsd.base_src>=0?wsd.base_src-1:-1,1);
        style.sheet_title=paste_text;
        style.sheet_body="Up, Down or a dial: the recipe. OK pastes.";
    }else if(kind==SH_HOME){                /* Colour Profile 1 by default (owner, 2026-12-12) */
        for(int k=0;k<PROFILES;k++)style.sheet_rows[n++]=SR_CP1+k;
        style.sheet_row=HOME_DEFAULT;
        style.sheet_title="Which Colour Profile?";
        style.sheet_body="Studio remembers it as home.";
        slots_fill();
    }else if(kind==SH_RESET){             /* hold MENU in a recipe (R4-4): this tool, or every change since it opened */
        style.sheet_rows[n++]=SR_RESET_TOOL;
        if(mono_visit?mono.dirty:wsd.dirty)style.sheet_rows[n++]=SR_DISCARD;
        style.sheet_title=mono_visit?"Monochrome recipe":style.ws_title;
    }else if(kind==SH_LEAVE){
        style.sheet_rows[n++]=SR_COMMIT;style.sheet_rows[n++]=SR_DISCARD;style.sheet_rows[n++]=SR_STAY;
        style.sheet_title="Keep these changes?";
    }else{
        style.sheet_rows[n++]=SR_KEEP;style.sheet_rows[n++]=SR_DELETE;
        title[0]=0;put_text(title,sizeof(title),&q,"Delete ");put_text(title,sizeof(title),&q,shelf_names[view.cursor]);
        put_text(title,sizeof(title),&q,"?");
        style.sheet_title=title;
        for(u32 k=0;k<PROFILES;k++)
            if((int)stepped[k]-1==view.cursor){
                q=0;
                if(cc_home && k==CC_SLOT)put_text(body,sizeof(body),&q,"Color Creator keeps its settings.");
                else{put_text(body,sizeof(body),&q,"Colour Profile 1 keeps its settings.");body[15]=(char)('1'+k);}
                style.sheet_body=body;break;
            }
    }
    style.sheet_n=n;
    if(!n)style.sheet=SH_NONE;
}
static void name_open(int renaming,int back)
{
    if(renaming){
        const char *name=shelf_names[view.cursor];
        int end=0;
        for(int j=0;j<LOOK_NAME;j++){if(!name[j])end=1;draft_name[j]=end?' ':name[j];}
        draft_name[LOOK_NAME]=0;
    }
    style.renaming=renaming;style.letter=0;style.page=ST_NAME;style.name_back=back;
}
/* A sheet's keys: Up, Down and the dials choose; OK acts; MENU and Left close it and do nothing else */
static int sheet_key(omk_ev_pm_key *d)
{
    int key=d->key,kind=style.sheet;
    if(key==OMK_KEY_OK_UP || key==OMK_KEY_OK_HOLD || key==OMK_KEY_MENU_UP)return 1;
    if(key==OMK_KEY_OTHER)return 0;
    if(kind==SH_PASTE && (key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR)){
        int delta=key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps;
        for(int k=delta<0?-delta:delta;k>0;k--)paste_src=paste_next(paste_src,delta<0?-1:1);
    }else if(key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR){
        int n=style.sheet_n,delta=key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps%n;
        style.sheet_row=((style.sheet_row+delta)%n+n)%n;
    }else if(key==OMK_KEY_MENU || key==OMK_KEY_LEFT || key==OMK_KEY_INFO){     /* INFO closes what INFO opened (R4-5) */
        if(key==OMK_KEY_MENU)tail=OMK_KEY_MENU;
        style.sheet=SH_NONE;
    }else if(key==OMK_KEY_OK){
        int row=style.sheet_rows[style.sheet_row];
        struct recipe r;
        tail=OMK_KEY_OK;style.sheet=SH_NONE;
        if(mono_visit && (kind==SH_LEAVE || kind==SH_WSMORE || kind==SH_RESET)){
            if(row==SR_RESET_TOOL){mono_reset_tool(&mono);mono.message="Reset";}
            if(row==SR_SAVEAS){mono_new_name(&mono,&mono_lib);mono.page=MP_NAME;mono.renaming=0;mono.letter=0;}   /* R5-16: a variant */
            if(row==SR_DISCARD){
                if(kind==SH_LEAVE){mono.page=MP_LIBRARY;mono.dirty=0;}
                else{
                    int editing=mono.editing;
                    mono_edit_from(&mono,&mono_lib,mono.source);
                    mono.editing=editing;
                }
            }
            if(row==SR_COMMIT){
                if(mono_target()<0)sheet_open(SH_HOME);
                else if(mono_apply(d,(u32)mono_target()))return 1;
            }
            mono_draw();return 1;
        }
        switch(row){
        case SR_FAV:case SR_UNFAV:queue_library(OP_STAR);break;
        case SR_DUP:
            resolve(view.cursor,&r);style.draft=r.look;
            for(int j=0;j<EV_COUNT;j++)ed.v[j]=r.v[j];
            for(int j=0;j<RX_COUNT;j++)draft_x[j]=r.x[j];
            draft_curve=r.curve;
            save_blend.on=0;
            if(view.cursor>=imported && view.cursor<nlooks)save_blend=library.blends[view.cursor-imported];
            default_name(shelf_names[view.cursor]);queue_library(OP_COPY);break;
        case SR_RENAME:
            if(kind==SH_WSMORE)view.cursor=wsd.src;
            name_open(1,kind==SH_WSMORE?ST_WORKSPACE:ST_LIBRARY);break;
        case SR_DELETE:
            if(kind==SH_MORE)sheet_open(SH_DELETE);else queue_library(OP_DELETE);
            break;
        case SR_EDIT:edit_selected();if(style.page!=ST_LIBRARY)style.lib_item=view.cursor;break;
        case SR_RESTORE:{                   /* R5-16: the card's version back - the copy standing in for it goes */
            int o=origin_of(view.cursor);
            if(!o)break;
            restore_to=o-1;
            queue_library(OP_DELETE);
            if(archive_job!=1)restore_to=-1;
            break;}
        case SR_SAVEAS:
            ws_value(&wsd,&r);
            if(recipe_check(&r)){style.message="Settings out of range";break;}
            if(!copy_room())break;
            style.draft=r.look;
            for(int j=0;j<EV_COUNT;j++)ed.v[j]=r.v[j];
            for(int j=0;j<RX_COUNT;j++)draft_x[j]=r.x[j];
            draft_curve=r.curve;
            default_name(ws_prefix());name_open(0,ST_WORKSPACE);break;
        case SR_DISCARD:
            ws_discard();
            if(kind==SH_LEAVE){style.page=ST_LIBRARY;if(wsd.src>=0){view.cursor=wsd.src;style.lib_item=wsd.src;}}
            break;
        case SR_COMMIT:
            if(ws_save_apply(d))return 1;
            break;
        case SR_RESET_TOOL:ws_reset_tool(style.ws_tool);style.message="Reset";break;
        case SR_SLOTS:slots_open();break;
        case SR_PALETTE:{                   /* the next palette, at once; the sheet stays on the row */
            int i=style.sheet_row;
            studio_palette_set((studio_palette_now()+1)%STUDIO_PALETTES);pal_dirty=1;
            sheet_open(SH_SETTINGS);if(i<style.sheet_n)style.sheet_row=i;
            break;}
        case SR_PASTE:sheet_open(SH_PASTE);break;
        case SR_PASTE_FROM:
            resolve(paste_src,&r);
            style.message=ws_paste(&wsd,style.ws_tool,&r)?"Pasted":"Already the same";
            break;
        case SR_CP1:case SR_CP2:case SR_CP3:{
            int draft=style.home_draft;
            style.home_draft=0;
            if(mono_visit){mono_apply(d,(u32)(row-SR_CP1));return 1;}
            if(home_apply(d,(u32)(row-SR_CP1),draft))return 1;
            break;}
        default:break;                      /* Keep editing, Keep */
        }
    }else return 1;                         /* taken: a sheet leaves only by its rows, MENU or Left */
    if(mono_visit)mono_draw();else shelf_draw();
    return 1;
}
/* See-through's preview follows the draft while it is on, over a Colour Profile; off, the profile's own again */
/* R4-8: the draft's A-B / G-M over Live View, as the difference from the shift the camera has in force for its WB
 * mode (cells 1580 + m and 1593 + m, as write_look writes them). A change of mode or Kelvin is the camera's to make on
 * Save; until then Live View shows it as the gains of R and B from the temperature in force to the draft's, where both
 * are known (Daylight, Shade, Cloudy, Kelvin; not Auto or the other presets: "Shows after Save") */
static const u16 wb_order[13] = {0, 18, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9};
/* The camera's WB as last read in an OK or INFO press (the only time the camera lets its settings be read, FW-4; round 14:
 * read at every key, each refused and logged): its mode (1578), Kelvin (1632) and each mode's shift (1580 + i, 1593 + i).
 * Kept up to date by what Studio writes (write_look) */
static struct { int ok, mode, kelvin; s16 ab[13], gm[13]; } cam_wb;
static void wb_snapshot(void)               /* in an OK or INFO press */
{
    u16 cell = 1578, cells[2];
    s16 v[2] = {0, 0}, m = 0, k = 0;
    if (!cad->prof_read || cad->prof_read(self, &cell, &m, 1))
        return;
    cp_own_of(1578, &m);                    /* round 25: a preview's WB over the camera's: its own */
    cell = 1632;
    if (cad->prof_read(self, &cell, &k, 1))
        k = 0;
    cp_own_of(1632, &k);
    for (u32 i = 0; i < 13; i++) {
        cells[0] = (u16)(1580 + i);
        cells[1] = (u16)(1593 + i);
        v[0] = v[1] = 0;
        if (cad->prof_read(self, cells, v, 2))
            return;
        cp_own_of(cells[0], &v[0]);
        cp_own_of(cells[1], &v[1]);
        cam_wb.ab[i] = v[0];
        cam_wb.gm[i] = v[1];
    }
    cam_wb.mode = m;
    cam_wb.kelvin = k;
    cam_wb.ok = 1;
}
static int wb_index(int mode)
{
    u32 i;
    for (i = 0; i < 13 && wb_order[i] != (u16)mode; i++)
        ;
    return i == 13 ? -1 : (int)i;
}
static void wb_written(int wb, int kelvin, const look_t *l)   /* what write_look gave the camera */
{
    int i;
    if (!cam_wb.ok)
        return;
    if (wb >= 0)
        cam_wb.mode = wb;
    if (kelvin > 0)
        cam_wb.kelvin = kelvin;
    i = wb_index(cam_wb.mode);
    if (l->wb_on && i >= 0) {
        cam_wb.ab[i] = l->wb_ab;
        cam_wb.gm[i] = l->wb_gm;
    }
}
static int wb_cells(int mode, int *ab, int *gm)    /* the shift the camera keeps for WB mode `mode` */
{
    int i = wb_index(mode);
    if (i < 0 || !cam_wb.ok)
        return -1;
    *ab = cam_wb.ab[i];
    *gm = cam_wb.gm[i];
    return 0;
}
static int wb_shift_in_force(int *mode, int *ab, int *gm)
{
    if (!cam_wb.ok)
        return -1;
    *mode = cam_wb.mode;
    return wb_cells(cam_wb.mode, ab, gm);
}
static int wb_kelvin_in_force(int mode)     /* the temperature of the camera's WB mode, 0 not known */
{
    if (mode == 6)
        return 5300;                        /* the presets as rx_wb_kelvin gives them (the manual's) */
    if (mode == 8)
        return 7500;
    if (mode == 7)
        return 6000;
    if (mode == 9 && cam_wb.ok)
        return cam_wb.kelvin;
    return 0;
}
static void preview_wb(const struct recipe *r)
{
    int mode = 0, ab = 0, gm = 0, want = rx_wb_camera(r->x[RX_WB]), from, to, kr, kb, nab, ngm;

    preview.wb_ab = preview.wb_gm = 0;
    preview.wb_kr = preview.wb_kb = 0;
    style.wb_live = 0;
    if (wb_shift_in_force(&mode, &ab, &gm))
        return;
    if (want >= 0 && (want != mode || r->x[RX_WB] == RXW_KELVIN)) {
        from = wb_kelvin_in_force(mode);
        to = rx_wb_kelvin(r->x[RX_WB], r->x[RX_KELVIN]);
        if (!from || !to || col_wb_kelvin_gains(from, to, &kr, &kb))
            return;                         /* Auto or a preset without a temperature: shown after Save */
        if (r->look.wb_on) {                /* the new mode's shift: the recipe's, or the one the camera keeps for it */
            nab = r->look.wb_ab;
            ngm = r->look.wb_gm;
        } else if (want == mode) {
            nab = ab;
            ngm = gm;
        } else if (wb_cells(want, &nab, &ngm)) {
            return;
        }
        preview.wb_kr = (short)(kr - 128);
        preview.wb_kb = (short)(kb - 128);
        preview.wb_ab = (signed char)(nab - ab);
        preview.wb_gm = (signed char)(ngm - gm);
        style.wb_live = 1;
        return;
    }
    style.wb_live = 1;
    if (r->look.wb_on) {
        preview.wb_ab = (signed char)(r->look.wb_ab - ab);
        preview.wb_gm = (signed char)(r->look.wb_gm - gm);
    }
}

/* Owner, round 12: every setting live, no "Shows after Save". On Color Creator the draft's camera settings (saturations,
   Contrast, Sharpness, Highlights / Midtones / Shadows) go to its renderer while the draft is shown (cc_values, as an
   apply gives them); the held recipe's come back when the preview ends */
static int cc_draft;
static void cc_preview(const look_t *l)
{
    if(!cc_home)return;
    if(l){
        if(cad->pm_mode()!=OMK_PROF_CC)return;
        cc_give(l);cc_draft=1;style.cc_live=1;
    }else if(cc_draft){
        cc_draft=0;style.cc_live=0;
        if(live_on)cc_give(&live_look);else if(held[CC_SLOT].index)cc_give_held();else cc_give(0);
    }
}
/* Round 23 (owner: "scrolling the film carousel doesn't update the live view - I have to press OK"): on a Colour Profile
 * home the strip's look had only its tables over Live View; its camera settings (the 12 saturations, Contrast,
 * Sharpness, Highlights / Midtones / Shadows - most of a look) are the profile's own cells, which only a write gives.
 * Core API 46: prof_write during any key of a visit. The highlighted look's (or the draft's) 17 cells go into the
 * profile in use while it is shown; the profile's own, read before the first, go back when the preview ends without an
 * apply. An end outside a write window (a half-press, sleep, power-off) leaves them due: back at the next window (the
 * next key of a visit or OK / INFO on the screen), logged. [CADCOLOR] lib_cells = off: the tables only, as before */
static int cp_put(const u16 *c,const s16 *v,u32 n);
static int cp_preview(const look_t *l,int k,int wb,int kelvin);
/* An apply wrote cells[0..n) into Colour Profile k (in its press): those are the profile's own now; a setting the preview
 * changed and the apply did not write (the look keeps the camera's WB) gets its own back in the same press */
static void cp_applied(u32 k,const u16 *cells,u32 n)
{
    u16 c[CP_MAX];s16 w[CP_MAX];u32 m=0,j;
    if(cp_k>=0 && cp_k!=(int)k){cp_preview(0,-1,-1,0);return;}   /* the preview was in another profile: its own back */
    if(cp_k!=(int)k)return;
    for(int i=0;i<cp_n;i++){
        for(j=0;j<n && cells[j]!=cp_cell[i];j++)
            ;
        if(j==n && cp_own[i]!=cp_now[i]){c[m]=cp_cell[i];w[m++]=cp_own[i];}
    }
    if(m && cp_put(c,w,m))
        api->log(self,OMK_LOG_WARN,"studio: Colour Profile %u: %u settings of the preview not put back",k+1,m);
    cp_k=-1;cp_n=0;cp_due=0;cp_item=-1;
}
/* The preview's pairs to the camera, at most 32 a call; cp_now follows what was written. 0, else the first refusal */
static int cp_put(const u16 *c,const s16 *v,u32 n)
{
    int rc=0;
    for(u32 at=0;at<n && !rc;at+=32){
        u32 m=n-at<32?n-at:32;
        cp_writing=1;rc=cad->prof_write(self,c+at,v+at,m);cp_writing=0;
        for(u32 j=0;!rc && j<m;j++)for(int i=0;i<cp_n;i++)if(cp_cell[i]==c[at+j])cp_now[i]=v[at+j];
    }
    return rc;
}
static int cp_at(u16 cell)                  /* cell's place in the table, read first if new; -1 not read (or full) */
{
    s16 v;
    for(int i=0;i<cp_n;i++)if(cp_cell[i]==cell)return i;
    if(cp_n==CP_MAX || cad->prof_read(self,&cell,&v,1))return -1;
    cp_cell[cp_n]=cell;cp_own[cp_n]=cp_now[cp_n]=v;
    return cp_n++;
}
/* Look l (its cells; the WB mode wb >= 0 and Kelvin kelvin > 0 as an apply writes them; its shift) shown in Colour
 * Profile k, or (l 0) the profile's own back. 1 - the look's white balance is the camera's now (Live View needs no WB
 * gains of ours for it) */
static int cp_preview(const look_t *l,int k,int wb,int kelvin)
{
    u16 cells[LOOK_CELLS+4],c[CP_MAX];s16 v[LOOK_CELLS+4],w[CP_MAX],want[CP_MAX];
    u32 n,m=0;
    int rc,wbi=-1;
    if(cc_home||!cad->prof_write||!cad->prof_read)return 0;
    if(cp_k>=0 && (!l || k!=cp_k || !lib_cells_on || cp_mono)){   /* back to the profile's own */
        for(int i=0;i<cp_n;i++)if(cp_own[i]!=cp_now[i]){c[m]=cp_cell[i];w[m++]=cp_own[i];}
        rc=m?cp_put(c,w,m):0;
        if(rc){
            if(!cp_due)api->log(self,OMK_LOG_WARN,"studio: Colour Profile %d's own camera settings not back yet (%d): at "
                                "the next key",cp_k+1,rc);
            cp_due=1;
            return 0;
        }
        if(cp_due)api->log(self,OMK_LOG_INFO,"studio: Colour Profile %d's own camera settings back",cp_k+1);
        cp_due=0;cp_k=-1;cp_n=0;cp_item=-1;cp_mono=0;mp_item=-1;
    }
    cp_whole=0;
    if(!l||!lib_cells_on||k<0||k>=PROFILES||api->prof_get()!=OMK_PROF_COLOR((u32)k+1))return 0;
    if(cp_k<0)cp_n=0;
    cp_mono=0;
    look_cells(l,(u32)k,cells,v);
    n=LOOK_CELLS;
    {   /* the white balance as write_look gives it: the mode, the Kelvin, the shift into that mode's cells */
        int mi=cp_at(1578),mode;
        if(mi<0)return 0;                   /* not in a window: the tables only */
        mode=wb>=0?wb:cp_own[mi];
        if(wb>=0){cells[n]=1578;v[n++]=(s16)wb;if(kelvin>0){cells[n]=1632;v[n++]=(s16)kelvin;}}
        if(l->wb_on && (wbi=wb_index(mode))>=0){
            cells[n]=(u16)(1580+wbi);v[n++]=l->wb_ab;cells[n]=(u16)(1593+wbi);v[n++]=l->wb_gm;
        }
    }
    for(u32 j=0;j<n;j++)if(cp_at(cells[j])<0)return 0;
    cp_k=k;cp_due=0;                        /* shown: nothing due until it ends */
    for(int i=0;i<cp_n;i++)want[i]=cp_own[i];   /* a setting this look leaves alone: its own again */
    for(u32 j=0;j<n;j++)want[cp_at(cells[j])]=v[j];
    for(int i=0;i<cp_n;i++)if(want[i]!=cp_now[i]){c[m]=cp_cell[i];w[m++]=want[i];}   /* only those that change */
    if(m && cp_put(c,w,m))return 0;
    cp_whole=1;
    return wb>=0 || wbi>=0;
}
/* Round 28 (owner: scrolling the mono strip, Sepia still showed black and white until OK; a half-press did not keep
 * the highlighted look): a mono look's (or the mono draft's) 10 cells into Monochrome Profile k while it is shown, as
 * cp_preview does for a Colour Profile - the filter, toning and the rest are the profile's own settings, which the
 * camera's mono pass reads. l 0: the profile's own back. 1 - shown whole */
static int mp_preview(const struct mono_look *l,int k)
{
    u16 cells[MONO_CELLS],c[CP_MAX];s16 v[MONO_CELLS],w[CP_MAX];
    u32 m=0;
    if(!cad->prof_write||!cad->prof_read)return 0;
    if(cp_k>=0 && (!l || k!=cp_k || !cp_mono || !lib_cells_on)){
        cp_preview(0,-1,-1,0);
        if(cp_k>=0)return 0;                /* not back yet: at the next key */
    }
    if(!l||!lib_cells_on||k<0||k>=PROFILES||api->prof_get()!=OMK_PROF_MONO((u32)k+1))return 0;
    if(cp_k<0)cp_n=0;
    mono_cells(l,(u32)k,cells,v);
    for(u32 j=0;j<MONO_CELLS;j++)if(cp_at(cells[j])<0)return 0;
    cp_k=k;cp_mono=1;cp_due=0;
    for(u32 j=0;j<MONO_CELLS;j++){int i=cp_at(cells[j]);if(cp_now[i]!=v[j]){c[m]=cells[j];w[m++]=v[j];}}
    if(m && cp_put(c,w,m))return 0;
    return 1;
}
/* A mono apply wrote all of Monochrome Profile k's cells: the table is its own now (another profile's back first) */
static void mp_applied(u32 k)
{
    if(cp_k>=0 && (!cp_mono || cp_k!=(int)k)){cp_preview(0,-1,-1,0);return;}
    cp_k=-1;cp_n=0;cp_due=0;cp_mono=0;mp_item=-1;
}
/* The screen left by a half-press over a mono strip look shown whole: Monochrome Profile k keeps it, as OK */
static void mp_adopt(void)
{
    int i=mp_item,k=cp_k;
    mp_item=-1;
    if(!cp_mono||k<0||i<0||i>=MONO_PRESETS+(int)mono_lib.count||cp_due||
       (mono.page!=MP_LIBRARY && !(style.strip.on && mono.page==MP_EDITOR && !mono.dirty && mono.source==i))||style.sheet||
       api->prof_get()!=OMK_PROF_MONO((u32)k+1))
        return;
    cp_k=-1;cp_n=0;cp_mono=0;
    if(cp_lent>=0){                         /* round 31: lent from Natural - chosen now, home */
        api->log(self,OMK_LOG_INFO,"studio: Monochrome Profile %d chosen over mode %x (half-press)",cp_lent+1,cp_lent_from);
        cp_lent=-1;style.home[1]=k;no_dest=0;
    }
    if(mono_applied[k]==(u8)(i+1))return;
    mono_applied[k]=(u8)(i+1);mono_own[k]=0;mono_gone[k][0]=0;
    mono_fx_set((u32)k,mono_at(&mono_lib,i));   /* D47 */
    mono.slot=k;
    api->log(self,OMK_LOG_INFO,"studio: the screen left over mono look %d: Monochrome Profile %d keeps it, as OK",i+1,k+1);
}
/* A setting's own value while a preview holds it: 1 and *v */
static int cp_own_of(u16 cell,s16 *v)
{
    if(cp_k<0)return 0;
    for(int i=0;i<cp_n;i++)if(cp_cell[i]==cell){*v=cp_own[i];return 1;}
    return 0;
}
/* Round 27 (owner: "the live view wasn't applying the profiles while scrolling ... selecting one of them worked"): a
 * fresh card has no saved profile, so the camera starts on plain Natural, and a visit opened over it had no Colour
 * Profile to show a look's camera settings in - only its tables - until the first OK. Core API 47: pm_select during any
 * key of the visit. The first preview over plain Natural chooses the home Colour Profile (Colour Profile 1 until one is
 * chosen) for it; the visit still has no profile to apply to (OK goes home or asks, as before). Left for the stock
 * modes (MENU): the profile's own settings back, then Natural, in that key. A visit ended outside Studio's keys (a
 * half-press) cannot choose: cp_adopt keeps the look there; a lend left behind (a write refused) is the mode lent from
 * at the next visit (found_mode, round 33d), given back as it opens unless the strip lends it again. 1 - lent */
static int cp_lend(int mono)
{
    int k,rc;
    const char *kind=mono?"Monochrome":"Colour";
    k=mono?style.home[1]:style.home[0];
    if(k<0 || k>=PROFILES)k=HOME_DEFAULT;
    if(cp_lent>=0){
        if(api->prof_get()!=lent_prof())cp_lent=-1;   /* the mode changed some other way: nothing to give back */
        else if(cp_lent_mono==mono && cp_lent==k){preview_k=cp_lent;return 1;}
        /* another home chosen since (Settings): the preview moves there, as from one kind to the other below. Left on the
           first one, a half-press kept the look on it and made it the home again (D90) */
    }
    /* round 31 (owner: the mono strip showed nothing over plain Natural until OK): the mono strip's preview borrows
       the home Monochrome Profile the same way; from one kind to the other, the shown settings back first */
    if(!no_dest||cc_home||mono_visit!=mono||!visit||!lib_cells_on||!cad->pm_natural)return 0;
    if(cp_lent<0){
        /* round 33 (owner: on i-Enhance, the mono strip's Sepia did not show in Live View and a half-press went back
           to i-Enhance): lent from any mode the visit can give back - Natural, a stock mode, Color Creator - not
           only plain Natural. A stock mode shown from Stock: the mode found is the one to give back */
        u32 from=sp_active?sp_from:mode_in_force();
        /* round 33c (owner: on Portra 400 in Colour Profile 1, Hard Mono highlighted in the mono strip, a half-press
           went back to Portra 400): from a profile of the other kind too - the mono strip over a Colour Profile, the
           colour strip over a Monochrome Profile */
        int other=from<0x20u && OMK_PROF_NUM(from)>=1 && OMK_PROF_NUM(from)<=PROFILES &&
                  !!OMK_PROF_IS_MONO(from)!=!!mono;
        if(!other && from!=OMK_PROF_NONE && from!=OMK_PROF_CC && (from==~0u || !OMK_PROF_IS_STOCK(from)))return 0;
        cp_lent_from=from;
    }
    if(cp_lent>=0 && cp_k>=0){cp_preview(0,-1,-1,0);if(cp_k>=0)return 0;}
    rc=cad->pm_select(self,mono?OMK_PROF_MONO((u32)k+1):OMK_PROF_COLOR((u32)k+1));
    if(rc){
        static int told;
        if(!told++)api->log(self,OMK_LOG_WARN,"studio: Natural not lent to %s Profile %d for the preview (%d)",kind,k+1,rc);
        return 0;
    }
    settle();
    sp_active=0;                            /* a stock mode shown: cp_lent_from has the mode found */
    cp_lent=k;cp_lent_mono=mono;preview_k=k;
    api->log(self,OMK_LOG_INFO,"studio: mode %x lent to %s Profile %d for the preview",cp_lent_from,kind,k+1);
    return 1;
}
/* Leaving the visit without an apply, in its key and before visit_end: the lent profile's own settings back, then
 * Natural (both need the visit) */
static void cp_give_back(void)
{
    int rc;
    sp_back();                              /* round 28: a stock mode shown - the mode found back */
    if(cp_lent<0 || !visit)return;
    if(cp_k>=0)cp_preview(0,-1,-1,0);
    if(cp_k>=0)return;                      /* not back: the profile is kept until the next visit's key */
    if(api->prof_get()!=lent_prof()){cp_lent=-1;return;}
    rc=cad->pm_select(self,cp_lent_from);   /* round 33: the mode it was lent from */
    if(rc){
        static int told;
        if(!told++)api->log(self,OMK_LOG_WARN,"studio: Natural not back yet (%d): at the next key",rc);
        return;
    }
    settle();
    api->log(self,OMK_LOG_INFO,"studio: mode %x back (%s Profile %d was lent for the preview)",cp_lent_from,
             cp_lent_mono?"Monochrome":"Colour",cp_lent+1);
    cp_lent=-1;
}
/* The shown recipe's camera settings (l, 0 none) in the profile preview_k is, its WB with them; where the camera's WB
 * is not the recipe's, Live View's WB gains from the one in force (R4-8) */
static void preview_cells(const look_t *l,const struct recipe *r)
{
    int wb=rx_wb_camera(r->x[RX_WB]),kelvin=wb>=0 && r->x[RX_WB]==RXW_KELVIN?rx_kelvin(r->x[RX_KELVIN]):0;
    if(cp_preview(l,preview_k,wb,kelvin)){   /* round 25: the camera's own WB is the recipe's now */
        preview.wb_ab=preview.wb_gm=0;preview.wb_kr=preview.wb_kb=0;style.wb_live=1;
    }else preview_wb(r);
}
static void preview_follow(void)
{
    {   /* auto-apply: a change to the draft (a key, a sheet's Reset, a discard back to the saved) in force at once */
        static struct ws_draft seen;
        static int live_dirty;
        const u8 *a=(const u8 *)&wsd,*b=(const u8 *)&seen;
        u32 i=0;
        while(i<sizeof(wsd) && a[i]==b[i])i++;
        if(i<sizeof(wsd)){
            if(style.page==ST_WORKSPACE && !mono_visit && visit && (wsd.dirty || live_dirty)){ws_live();live_dirty=wsd.dirty;}
            seen=wsd;
        }
        /* a tool is shown over Live View only (owner round 13: no full-screen panel, after a half-press too) */
        if(style.page==ST_WORKSPACE && !mono_visit)style.see_through=1;   /* round 20: the rail too */
        style.wb_pending=style.page==ST_WORKSPACE && style.ws_focus && ws_wb_pending();
    }
    /* Also over a mode that is not the home (no_dest): OK always shows the picture, and the draft's tables are laid
       over whatever mode is in use while it is on (owner, 2026-12-07: OK on Base did nothing opened from Natural) */
    if(style.see_through && style.page==ST_WORKSPACE && !mono_visit && visit){   /* round 20: on the rail too */
        struct recipe r;
        ws_value(&wsd,&r);
        unpack(r.v,&preview);
        preview.mono_on=0;
        preview.curve=r.curve;
        base_from(&preview,r.x);
        film_cells(&r.look,preview.cells);
        shift_of(&r.look,&preview.shot_ab,&preview.shot_gm);
        rest_from(&preview,r.x,r.v[EV_SHARP]);
        preview_k=cc_home?CC_SLOT:view.slot>=0&&view.slot<PROFILES?view.slot:(style.home[0]>=0?style.home[0]:HOME_DEFAULT);
        {look_t l=r.look;l.sharpness=(signed char)(r.v[EV_SHARP]<-2?-2:r.v[EV_SHARP]);cc_preview(&l);   /* as Save */
         preview_cells(no_dest && !cp_lend(0)?0:&l,&r);}
        if(no_dest && !cc_home && cp_lent>=0 && !cp_lent_mono && cp_lent==preview_k && preview_k<PROFILES){   /* round 49 */
            int same=lend_k==preview_k;
            for(int j=0;j<RX_COUNT && same;j++)same=lend_x[j]==r.x[j];
            if(!same){for(int j=0;j<RX_COUNT;j++)lend_x[j]=r.x[j];lend_k=preview_k;lend_due=1;}
        }
        cp_item=-1;                         /* a draft: only Save and apply makes it the profile's */
        if(style.strip.on && !wsd.dirty && wsd.src>=0 && cp_whole && cp_k==preview_k)cp_item=wsd.src;   /* D83: as saved */
        dirty=1;
    }else if(lib_preview_on && studio_on && visit && !mono_visit && style.page==ST_LIBRARY && !style.sheet &&
             style.lib_item>=0 && style.lib_item<nlooks){
        /* R5-16: the strip's highlighted look over Live View, full screen, as the workspace shows a draft; nothing
           written - the profile keeps what it holds, and leaving the strip ends the preview */
        struct recipe r;
        resolve(style.lib_item,&r);
        unpack(r.v,&preview);
        preview.mono_on=0;
        preview.curve=r.curve;
        base_from(&preview,r.x);
        film_cells(&r.look,preview.cells);
        shift_of(&r.look,&preview.shot_ab,&preview.shot_gm);
        rest_from(&preview,r.x,r.v[EV_SHARP]);
        preview_k=cc_home?CC_SLOT:view.slot>=0&&view.slot<PROFILES?view.slot:(style.home[0]>=0?style.home[0]:HOME_DEFAULT);
        {look_t l=r.look;l.sharpness=(signed char)(r.v[EV_SHARP]<-2?-2:r.v[EV_SHARP]);cc_preview(&l);
         preview_cells(no_dest && !cp_lend(0)?0:&l,&r);}   /* round 23: its camera settings too; 27: over Natural */
        cp_item=cp_whole && cp_k==preview_k?style.lib_item:-1;
        style.lib_preview=1;style.see_through=0;
        dirty=1;
        return;
    }else if(mono_preview_on && mono_visit && visit && ((mono.page==MP_EDITOR && mono.live) ||
             (lib_preview_on && mono.page==MP_LIBRARY && mono_item>=0 &&
              mono_item<MONO_PRESETS+(int)mono_lib.count))){
        /* R4-9 experiment: the mono draft's filter (as the matrix) and toning (as the tints) over Live View. Whether the
           camera's own mono pass keeps them over a Monochrome Profile is what the camera answers. R5-16: the strip's
           highlighted mono look the same way */
        const struct mono_look *ml=mono.page==MP_EDITOR?&mono.draft:mono_at(&mono_lib,mono_item);
        int t=ml->v[MC_TONING];
        for(u32 i=0;i<sizeof(preview);i++)((u8 *)&preview)[i]=0;
        preview.mono_on=1;
        preview.mono_filter=ml->v[MC_FILTER];
        preview.mono_level=ml->v[MC_LEVEL];
        if(t>0&&t<5)for(int i=0;i<3;i++){preview.tints[2*i]=tone_colour[t];preview.tints[2*i+1]=3;}
        style.mono_preview=1;
        if(mono_cc)cp_preview(0,-1,-1,0);
        else{   /* round 28: its cells in the Monochrome Profile in use */
            int k=no_dest?(cp_lend(1)?cp_lent:-1):mono.slot,whole=mp_preview(ml,k);
            mp_item=whole && mono.page==MP_LIBRARY?mono_item:-1;
            if(whole && style.strip.on && mono.page==MP_EDITOR && !mono.dirty)mp_item=mono.source;   /* D83 */
        }
        if(mono_cc){look_t l;mono_look_of(ml,&l);cc_preview(&l);}   /* R5-9: on Color Creator, its tone live too */
        if(preview_k<0)dirty=1;
        {int k=mono_target();preview_k=cc_home?CC_SLOT:(k>=0&&k<PROFILES?k:HOME_DEFAULT);}
        dirty=1;
        return;
    }else{
        style.see_through=0;
        cc_preview(0);
        cp_preview(0,-1,-1,0);
        if(preview_k>=0){preview_k=-1;dirty=1;}
    }
    style.lib_preview=0;
    style.mono_preview=0;
    if(!style.see_through)style.ui_hidden=0;
}
static int ok_wait;                     /* an OK inside a tool, its release or hold to come */
/* The workspace's keys (spec 3.1): the gold bar is where the D-pad acts */
/* Round 30 (owner: "use the trash button to cycle Hue / Saturation / Lightness", then: "on ... where you have H S L as
 * subheadings, not for cycling down the sliders"): a press of the trash button is the next subheading tab, going round -
 * Colour's All and Wheel views their H, S, L; Colour grade its zones. Elsewhere (sliders only) a press does nothing. Held
 * (the camera repeats a held key) it is R5-15's Live View only, as before: the press's step undone, the panels hidden
 * until it is let go */
static void ws_trash(int key,int t,int view,const struct ws_ctl *c,int n,const struct ws_stop *st,int k,int at)
{
    /* Round 33d (owner: "trash button does nothing on the colour settings, should scroll through H S L - both for the
       sliders and the wheel"): the key never reached Studio until core 0069, and its release still does not come, so
       a hold cannot be told from presses - every press is a step (R5-15's held Live View is gone with it). Colour: One
       view the highlight down H, S, L (on the sliders); All and Wheel their H S L tabs; Colour grade its zones */
    int *sel=&style.ws_ctl[t];
    style.ws_peek=0;trash_down=trash_held=0;
    if(key!=OMK_KEY_DELETE)return;
    /* R5-39 (owner: "do we need the H S L side trash thing" on one colour): nothing there - the D-pad has the rows */
    if(t==WT_COLOUR && view!=0)*sel=(*sel+1)%(n<3?(n>0?n:1):3);   /* the H S L tabs; the D-pad stays */
    else if(t==WT_SPLIT)grade_zone(1);   /* down the column - Highlights, Midtones, Shadows, All, round */
    else if(t==WT_TONE)tone_channel(1);   /* owner 2026-12-14: RGB, R, G, B, round */
    (void)st;(void)k;(void)at;(void)c;(void)trash_was;
}
static int workspace_key(omk_ev_pm_key *d)
{
    struct ws_ctl c[WS_CTLS];
    int key=d->key,t=style.ws_tool,n=ws_controls(t,style.ws_sector,c),*sel=&style.ws_ctl[t],tap=0,hold=0;
    /* OK inside a tool acts on its release, so that a hold can be its own action (reset, as the camera's own hold of
       OK resets): none of them writes the camera, only the draft (FW-4's limit is for pm_select and the writes) */
    if(ok_wait && style.ws_focus && (key==OMK_KEY_OK_UP || key==OMK_KEY_OK_HOLD)){
        tap=key==OMK_KEY_OK_UP;hold=!tap;ok_wait=0;
        if(hold)tail=OMK_KEY_OK;            /* its release is taken, and nothing more */
        key=OMK_KEY_OK;
    }else if(key==OMK_KEY_OK_UP || key==OMK_KEY_OK_HOLD || key==OMK_KEY_MENU_UP)return 1;
    /* MENU acts on its press (round 14: on its release it did nothing on the camera - the release is not known to reach
       Studio); Reset is on INFO's sheet from the tools */
    else ok_wait=0;
    if(key==OMK_KEY_OTHER)return 0;
    if(*sel<0||*sel>=n)*sel=0;
    style.message=0;
    if(!style.ws_focus){
        if(key==OMK_KEY_UP || key==OMK_KEY_DOWN)
            style.ws_tool=(t+WT_COUNT+(key==OMK_KEY_UP?-1:1))%WT_COUNT;
        /* into the tool: Live View from the start (owner, 2026-12-07: no OK back and forth to see the picture; Base
           too, R3-1); INFO is the full panel. Monochrome: the panel (no Live View yet) */
        else if(key==OMK_KEY_RIGHT){style.ws_focus=1;style.see_through=!mono_visit;}
        else if(key==OMK_KEY_DIAL_REAR)     /* R5-14: the rear dial is the tool, everywhere */
            style.ws_tool=((t+d->steps)%WT_COUNT+WT_COUNT)%WT_COUNT;
        else if(key==OMK_KEY_DIAL_FRONT){   /* into the tool, its first control changed */
            style.ws_focus=1;*sel=0;style.ws_part=WS_PART_CTL;style.ws_half=0;style.see_through=!mono_visit;
            if(t!=WT_COLOUR)ws_dial(&c[0],0,d->steps);    /* Colour: in, on its first colour, nothing moved */
        }else if(key==OMK_KEY_OK){tail=OMK_KEY_OK;if(ws_save_apply(d))return 1;}
        else if(key==OMK_KEY_INFO)sheet_open(SH_WSMORE);
        else if(key==OMK_KEY_MENU){         /* round 20: MENU on the rail leaves; Left there does nothing */
            tail=OMK_KEY_MENU;
            /* no Keep these changes? sheet: in force already, and saved as they are (R4-4, round 13); the save's end
               shows the library on the recipe (a look's changes: the new one) */
            /* round 14: MENU from the tools while the tool's own save runs did nothing ("Saving to card"). That save
               holds every change: it ends in the library as a leave's would. Only changes after it wait */
            if(archive_job==1 && ws_op && ws_gen==commit_gen)ws_autosave=0;
            else if(wsd.dirty && (archive_job || studio_apply_job)){style.message="Saving to card";shelf_draw();return 1;}
            if(ws_commit(0)<0 && archive_writable && style.message){shelf_draw();return 1;}   /* not saved: say why, stay */
            ws_keep=0;
            style.page=ST_LIBRARY;style.editing=-1;
            if(wsd.src>=0){view.cursor=wsd.src;style.lib_item=wsd.src;}
        }
    }else{
        /* A tool's keys, over Live View only, every change in force at once and saved when the tool is left. R5-15
           (owner, 2026-12-11, after R5-14: "INFO to cycle through the tab options, D pad never changes values only
           navigates, rear dial moves around quickly (or around the wheel), front dial is the only one that changes
           values"):
           D-pad      moves only. Up/Down the part of the panel, top to bottom (ws_stops): the colour, each control, a
                      pair's each bar on its own; stopping at the ends. Left/Right along a row (the colours, H S L);
                      Left where there is no row, or at its start: onto the rail of tools (there Up/Down the tool,
                      Right, OK or the front dial back)
           rear dial  moves quickly: Colour - the colour, round the wheel; Colour grade - the zone's hue, round the
                      wheel (owner round 22; the D-pad picks the band); Points mode - the point; on the rail - the
                      tool; else the parts of the panel, as Up/Down
           front dial the only one that changes a value: the one highlighted (a pair: its bar highlighted; all
                      colours and the wheel: the H, S or L chosen at the colour). On the colour itself (one colour) it
                      does nothing
           INFO       the tool's next view; the press also gives the camera the draft's WB
           OK         on the Points row: Points mode; in Points mode: add or remove a point; else back to the tools.
                      Held: the control as the recipe opened. The press also gives the camera the draft's WB (FW-4)
           MENU       (on its press) back: out of Points mode, else to the tools, saved
           trash      held: Live View only, no panels, until it is let go
           Points mode: Left/Right or the rear dial the point; Up/Down which way the front dial moves it (up and
                      down, across) */
        struct ws_stop st[2*WS_CTLS+2];
        int view=style.ws_view[t]%ws_views(t),k=ws_stops(t,view,c,n,st),at=ws_stop_at(st,k,*sel);
        int part=st[at].part,half=st[at].half;
        if(key==OMK_KEY_DELETE || key==OMK_KEY_DELETE_UP){ws_trash(key,t,view,c,n,st,k,at);shelf_draw();return 1;}
        style.ws_peek=0;trash_down=0;       /* its release lost: any other key shows the panels again */
        if(style.ui_hidden && key!=OMK_KEY_DIAL_FRONT && key!=OMK_KEY_DIAL_REAR){
            style.ui_hidden=0;
            if(key==OMK_KEY_OK)tail=key;    /* its release shows, and does nothing more */
        }
        else if(key==OMK_KEY_OK && !tap && !hold){ws_wb_flush();ok_wait=1;return 1;}   /* wait: a tap or a hold */
        else if(style.ws_rail && key!=OMK_KEY_MENU && key!=OMK_KEY_INFO){
            /* R5-13 (idea 11): on the rail Up/Down or the rear dial is the tool, its name beside the rail; Right, OK
               or the front dial back into its controls (the dial changes the one adjusted) */
            if(key==OMK_KEY_UP || key==OMK_KEY_DOWN)
                style.ws_tool=(t+WT_COUNT+(key==OMK_KEY_UP?-1:1))%WT_COUNT;
            else if(key==OMK_KEY_DIAL_REAR)style.ws_tool=((t+d->steps)%WT_COUNT+WT_COUNT)%WT_COUNT;
            else if(key==OMK_KEY_RIGHT || tap)style.ws_rail=0;
            else if(key==OMK_KEY_DIAL_FRONT){
                style.ws_rail=0;
                if(part==WS_PART_CTL)ws_dial(&c[*sel],half,d->steps);
            }
        }
        else if(hold)ws_reset_ctl(&c[*sel]);         /* hold OK: reset the control */
        else if(key==OMK_KEY_INFO){
            ws_wb_flush();
            style.ws_view[t]=(style.ws_view[t]+1)%ws_views(t);   /* R5-13: the next view */
        }
        else if(key==OMK_KEY_MENU){tail=key;style.ws_focus=0;ws_commit(1);}   /* round 20: back to the rail */
        else if(key==OMK_KEY_OK){style.ws_focus=0;ws_commit(1);}     /* OK: done, back to the rail */
        else if((key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR) && t==WT_WB && view==1 && c[*sel].kind==CK_PAIR)
            ws_dial(&c[*sel],key==OMK_KEY_DIAL_REAR,d->steps);   /* owner, 2026-12-14: on the grid the front dial is
                                                                   A-B, the rear G-M - not the stops */
        else if(style.ws_part==WS_PART_ROW && ws_has_column(t,view,n) && key!=OMK_KEY_DIAL_REAR && key!=OMK_KEY_DIAL_FRONT){
            /* R5-39: on the column (H S L; Colour grade's zones, Highlights at the top): Up/Down along it, Right back
               to the panel, Left to the rail */
            if(key==OMK_KEY_UP || key==OMK_KEY_DOWN){
                int dn=key==OMK_KEY_DOWN;
                if(t==WT_COLOUR){int s2=*sel+(dn?1:-1);if(s2>=0&&s2<3)*sel=s2;}
                else if(t==WT_TONE){if(ws_channel+(dn?1:-1)>=0&&ws_channel+(dn?1:-1)<WS_CHANNELS)tone_channel(dn?1:-1);}
                else if(t==WT_SPLIT){int at2=zone_row(ws_zone)+(dn?1:-1);if(at2>=0&&at2<WS_ZONES)grade_zone(dn?1:-1);}
            }
            else if(key==OMK_KEY_LEFT)style.ws_focus=0;
            else if(key==OMK_KEY_RIGHT && k){int keep=*sel;ws_stop_go(&st[0]);if(st[0].part!=WS_PART_CTL)*sel=keep;}
        }
        else if((key==OMK_KEY_DIAL_REAR || key==OMK_KEY_DIAL_FRONT) && t==WT_FX){
            /* round 51 (owner): on Effects the rear dial changes the effect, the front its strength (where it has one) */
            struct recipe v;
            int i=1;
            if(key==OMK_KEY_DIAL_REAR)ws_step(&wsd,WP_EFFECT,d->steps);
            ws_value(&wsd,&v);
            while(i<n && ws_ctl_hidden(c,i,&v))i++;
            if(key==OMK_KEY_DIAL_FRONT){if(i<n)ws_dial(&c[i],0,d->steps);}
            else if(*sel>0)*sel=i<n?i:0;    /* on a strength: the new effect's (none: the effect row) */
        }
        else if(key==OMK_KEY_DIAL_REAR && t==WT_TONE && view==0 && *sel<5){   /* R5-39: the curve's points */
            int p=*sel+d->steps;
            *sel=tone_pt=p<0?0:p>4?4:p;
        }
        else if(key==OMK_KEY_DIAL_REAR && t==WT_COLOUR)  /* round the wheel */
            style.ws_sector=((style.ws_sector+d->steps)%12+12)%12;
        else if(key==OMK_KEY_DIAL_REAR && t==WT_SPLIT && (style.ws_part==WS_PART_ROW || *sel<3))
            ws_dial(&c[0],0,d->steps);  /* owner round 22: round the wheel - the zone's hue */
        else if(key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_REAR){
            int to=at+(key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps);
            to=to<0?0:to>=k?k-1:to;
            if(k)ws_stop_go(&st[to]);
        }
        else if(key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT){
            int dir=key==OMK_KEY_LEFT?-1:1,rail=0;
            if(part==WS_PART_COLOUR){
                int s2=style.ws_sector%12+dir;
                if(s2<0)rail=1;else if(s2<12)style.ws_sector=s2;
            }else if(part==WS_PART_ROW){
                int s2=*sel+dir;
                if(s2<0)rail=1;else if(s2<n)*sel=s2;
            }else rail=dir<0;               /* the WB modes too: a value, the front dial's (R5-15) */
            if(rail && ws_has_column(t,view,n)){   /* R5-39: onto the column first */
                style.ws_part=WS_PART_ROW;style.ws_half=0;
                if(t==WT_COLOUR&&(*sel<0||*sel>2))*sel=0;
            }
            else if(rail)style.ws_focus=0;  /* R5-13: onto the rail (round 20: the rail is out of the tool) */
        }
        else if(key==OMK_KEY_DIAL_FRONT){
            if(part==WS_PART_COLOUR && view==0){}           /* one colour: the colour is the D-pad's and the rear's */
            else if(t==WT_SPLIT && (style.ws_part==WS_PART_ROW || (view==1 && *sel==0)))
                ws_dial(&c[1],0,d->steps);  /* round 22: the zone's saturation, the rear its hue */
            else ws_dial(&c[*sel],part==WS_PART_CTL?half:0,d->steps);
        }
        ws_stop_fix();
    }
    style.ws_rail=style.page==ST_WORKSPACE && !mono_visit && !style.ws_focus;   /* round 20: the rail, out of a tool */
    preview_follow();
    shelf_draw();
    return 1;
}
/* R5-13 phase 4 (touch, R5-12, idea 11's touch notes): over a tool's Live View, as keys would. Tap an icon: that tool;
 * swipe in from the left edge: the rail and its names; tap or drag a slider, a swatch, a colour's row: that control,
 * the value under the finger; tap a tab, the switch, a card: that one; tap the picture: the panels off, any touch on.
 * Called from touch_key (API 44's OMK_KEY_TOUCH, R5-7's gestures). Runs where the keys do */
static struct st_hit touch_held;
static int touch_holding;
int studio_touch(int kind,int x,int y)
{
    struct st_hit h;
    struct ws_ctl c[WS_CTLS];
    if(style.page!=ST_WORKSPACE || !style.see_through || style.sheet)return 0;   /* round 20: the rail too */
    int t=style.ws_tool;
    if(kind==ST_DRAG){if(!touch_holding)return 1;h=touch_held;}
    else{
        touch_holding=0;
        if(kind==ST_EDGE_SWIPE){style.ui_hidden=0;style.ws_focus=0;goto done;}   /* the rail */
        studio_hit(x,y,&h);
        if(style.ui_hidden){style.ui_hidden=0;goto done;}       /* any touch: the panels again */
        switch(h.kind){
        case HIT_PICTURE:if(kind==ST_TAP)style.ui_hidden=1;goto done;
        case HIT_RAIL:style.ws_tool=h.idx;style.ws_focus=1;goto done;   /* that tool, in it */
        case HIT_VIEW:style.ws_view[t]=h.idx;goto done;     /* R5-15: a view, as INFO; the D-pad stays where it was */
        case HIT_SECTOR:style.ws_sector=h.idx;style.ws_focus=1;style.ws_part=WS_PART_COLOUR;goto done;
        case HIT_CTL:   /* R5-14: the D-pad then on what was touched */
            if(t==WT_TONE && h.idx>=100){   /* the column: that channel */
                tone_channel(h.idx-100-ws_channel);style.ws_focus=1;style.ws_part=WS_PART_ROW;style.ws_half=0;goto done;}
            if(t==WT_SPLIT && h.idx>=110){  /* the column, or a zone's dot on the wheel: that zone */
                grade_zone(zone_row(h.idx-110)-zone_row(ws_zone));style.ws_focus=1;style.ws_half=0;
                style.ws_part=h.sector==1?WS_PART_CTL:WS_PART_ROW;if(h.sector==1)style.ws_ctl[t]=0;goto done;}
            style.ws_ctl[t]=h.idx;style.ws_focus=1;style.ws_part=t==WT_COLOUR?WS_PART_ROW:WS_PART_CTL;style.ws_half=0;
            if(t==WT_BASE && h.idx<2 && (h.sector==99 || h.sector==101) && kind==ST_TAP)
                ws_cycle(h.idx,h.sector-100);   /* round 31: Base's strips - the frame tapped */
            if(t==WT_DETAIL && h.p==WP_GRAIN_TYPE){   /* owner 2026-12-14: the grain's tiles - on them; beside, one step */
                style.ws_half=1;
                if(kind==ST_TAP && h.sector!=100)ws_step(&wsd,WP_GRAIN_TYPE,h.sector-100);
            }
            if(t==WT_FX && h.p==WP_EFFECT && kind==ST_TAP && h.sector!=100)
                ws_step(&wsd,WP_EFFECT,h.sector-100);   /* the effects' tiles: one beside, one step */
            goto done;
        case HIT_GRID:  /* R5-15: the WB shift where the finger is, and as it moves */
            style.ws_focus=1;style.ws_ctl[t]=h.idx;style.ws_part=WS_PART_CTL;style.ws_half=0;
            touch_held=h;touch_holding=kind==ST_PRESS;
            break;
        case HIT_BAR:
            style.ws_focus=1;style.ws_ctl[t]=h.idx;
            if(h.sector>=0)style.ws_sector=h.sector;
            {
                int n=ws_controls(t,style.ws_sector,c);
                style.ws_part=t==WT_COLOUR&&h.sector>=0?WS_PART_COLOUR:WS_PART_CTL;
                style.ws_half=h.idx>=0&&h.idx<n&&c[h.idx].kind==CK_PAIR&&h.p>=0&&h.p==c[h.idx].rear;
            }
            touch_held=h;touch_holding=kind==ST_PRESS;
            break;
        default:return 1;
        }
    }
    if(h.kind==HIT_GRID && h.w>0){
        int ab=(x-h.x-h.w/2)*16/h.w,gm=(h.y+h.w/2-y)*16/h.w;
        ab=ab<ws_lo(WP_AB)?ws_lo(WP_AB):ab>ws_hi(WP_AB)?ws_hi(WP_AB):ab;
        gm=gm<ws_lo(WP_GM)?ws_lo(WP_GM):gm>ws_hi(WP_GM)?ws_hi(WP_GM):gm;
        struct recipe v;ws_value(&wsd,&v);
        if(ws_get(&v,WP_AB)!=ab)ws_set(&wsd,WP_AB,ab);
        if(ws_get(&v,WP_GM)!=gm)ws_set(&wsd,WP_GM,gm);
        goto done;
    }
    {   /* the value under the finger, as the dial would set it (only where the dial would: Kelvin in Kelvin mode, a
           blend before its amount) */
        int n=ws_controls(t,style.ws_sector,c),k=h.idx,val=studio_hit_value(&h,x,y);
        struct recipe v;
        if(k<0||k>=n)goto done;
        ws_value(&wsd,&v);
        if(h.p<0){if(wsd.blend!=WS_OFF && wsd.share!=val){wsd.share=val;wsd.dirty=1;}}
        else if(c[k].kind!=CK_KELVIN || ws_ctl_on(&c[k],&v)){
            if(ws_get(&v,h.p)!=val)ws_set(&wsd,h.p,val);
        }
    }
done:
    ws_stop_fix();
    preview_follow();
    shelf_draw();
    return 1;
}
/* API 44 (R5-7): the core's gestures over Studio's whole-screen visit, as studio_touch's: a tap a tap; a slide from a
   press (the press at its first point, then the drags); a slide from the left edge, once 30 px in, the rail. A press
   alone does nothing until it slides or lifts as a tap (a press on the picture would otherwise show the panels the tap
   then hides). Always taken: a touch here is never the camera's */
#define TOUCH_EDGE_X 24
#define TOUCH_EDGE_IN 30
static int touch_x0,touch_y0,touch_slid,touch_edge;
/* R5-16: a tap on the strip highlights that frame (and shows it over Live View), on a tab goes to that tab; OK still
 * shoots and Down still edits - a tap chooses nothing */
static int lib_touch(int x,int y)
{
    struct st_hit h;
    int now=mono_visit?(mono_item>=0?nlooks+mono_item:mono_item):style.lib_item;
    studio_hit(x,y,&h);
    if(h.kind==HIT_SECTOR && h.idx>=0 && h.idx<lib.n)library_focus(lib.row[h.idx]);
    else if(h.kind==HIT_VIEW && h.idx>=0 && h.idx<LIB_TABS){
        for(int i=0;i<LIB_TABS && lib.tab!=h.idx;i++){
            int was=lib.tab;
            library_focus(now=lib_tab_turn(now,1,0));
            if(lib.tab==was)break;         /* the others empty */
        }
    }else return 0;
    if(visit)preview_follow();
    return 1;
}
static int touch_key(omk_ev_pm_key *d)
{
    int x=(int)d->x,y=(int)d->y;
    d->leave=0;
    if(se.open){                            /* the stock editor: a bar tapped is that setting */
        struct st_hit h;
        if((u32)d->steps==OMK_TOUCH_TAP || (u32)d->steps==OMK_TOUCH_DOUBLE){
            studio_hit(x,y,&h);
            if(h.kind==HIT_BAR && h.idx>=0 && h.idx<se.n){se.sel=h.idx;se_draw();}
        }
        return 1;
    }
    if(studio_on && visit && !style.sheet && (mono_visit?mono.page==MP_LIBRARY:style.page==ST_LIBRARY)){
        if((u32)d->steps==OMK_TOUCH_TAP || (u32)d->steps==OMK_TOUCH_DOUBLE)lib_touch(x,y);
        return 1;
    }
    if(studio_on && visit && mono_visit && !style.sheet && mono.page==MP_EDITOR && mono.tool==MT_BASE &&
       ((u32)d->steps==OMK_TOUCH_TAP || (u32)d->steps==OMK_TOUCH_DOUBLE)){
        struct st_hit h;            /* round 31 (R5-7): the mono Base strips' frames beside the middle, one step */
        studio_hit(x,y,&h);
        if(h.kind==HIT_CTL && h.idx>=0 && h.idx<2 && (h.sector==99 || h.sector==101)){
            omk_ev_pm_key k=*d;
            mono.focus=1;mono.live=1;mono.rail=0;mono.row[MT_BASE]=h.idx;
            k.key=OMK_KEY_DIAL_FRONT;k.steps=h.sector-100;
            mono_keys(&k);
        }
        return 1;
    }
    if(studio_on && visit && mono_visit && !style.sheet && mono.page==MP_EDITOR && mono.tool==MT_FX &&
       ((u32)d->steps==OMK_TOUCH_TAP || (u32)d->steps==OMK_TOUCH_DOUBLE)){
        struct st_hit h;            /* D70: the Effects tiles beside the middle, one step (as colour's) */
        studio_hit(x,y,&h);
        if(h.kind==HIT_CTL && (h.sector==99 || h.sector==101)){
            omk_ev_pm_key k=*d;
            mono.focus=1;mono.live=1;mono.rail=0;mono.row[MT_FX]=0;
            k.key=OMK_KEY_DIAL_REAR;k.steps=h.sector-100;
            mono_keys(&k);
        }
        return 1;
    }
    if(!studio_on || !visit || mono_visit)return 1;
    switch((u32)d->steps){
    case OMK_TOUCH_PRESS:touch_x0=x;touch_y0=y;touch_slid=0;touch_edge=x<TOUCH_EDGE_X;break;
    case OMK_TOUCH_TAP:case OMK_TOUCH_DOUBLE:studio_touch(ST_TAP,x,y);break;
    case OMK_TOUCH_SLIDE:
        if(touch_edge){
            if(x-touch_x0>=TOUCH_EDGE_IN){touch_edge=0;touch_slid=2;studio_touch(ST_EDGE_SWIPE,x,y);}
            break;
        }
        if(touch_slid==2)break;             /* the edge swipe's own slide */
        if(!touch_slid){touch_slid=1;studio_touch(ST_PRESS,touch_x0,touch_y0);}
        studio_touch(ST_DRAG,x,y);
        break;
    default:break;                          /* lift-off: the drag ends with it (the next press starts anew) */
    }
    return 1;
}
/* Profile slots (spec 5.5): what each profile holds, as far as this session knows */
static const char *colour_holds(int k)
{
    return stepped[k]&&stepped[k]<=(u8)nlooks?shelf_names[stepped[k]-1]:gone_name[k][0]?gone_name[k]:
           own[k].on?"Its own settings":0;
}
/* home = cc: the Colour Profiles are the camera's own; Color Creator (style.cc_text) holds Studio's colour recipe */
static void slots_fill(void)
{
    u32 p=mode_now();
    const char *cc=colour_holds(CC_SLOT);
    style.cc=cc_home;
    style.cc_text=cc?cc:"Camera's own";
    for(int k=0;k<PROFILES;k++){
        const char *t=colour_holds(k);
        style.slot_text[k]=cc_home?"Camera's own":t?t:"Not known";
        style.slot_text[3+k]=mono_applied[k]?mono_names[mono_applied[k]-1]:mono_gone[k][0]?mono_gone[k]:
                             mono_own[k]?"Its own settings":"Not known";
    }
    style.slot_in_use=p==OMK_PROF_CC?SLOT_CC:p==OMK_PROF_NONE||OMK_PROF_NUM(p)<1||OMK_PROF_NUM(p)>PROFILES?-1:
                      (OMK_PROF_IS_MONO(p)?3:0)+(int)OMK_PROF_NUM(p)-1;
}
static void slots_open(void)
{
    style.page=ST_SLOTS;style.message=0;
    style.slot_row=mono_visit*PROFILES+(style.home[mono_visit]>=0?style.home[mono_visit]:HOME_DEFAULT);
}
/* Studio changed the picture mode: the tables wait settle_ms (0: not) */
static void settle(void)
{
    if (settle_ms) {
        settle_until = (api->ms() + settle_ms) | 1;
        api->log(self, OMK_LOG_INFO, "studio: tables held %u ms after the mode change", settle_ms);
    }
}
/* The home Colour Profile k chosen as the camera's picture mode (core API 34, as the strip's OK) and the library's
 * recipe (draft: the workspace's, saved too) applied to it, both in this press; then back to shooting. 1 - applied (the
 * visit is over, d->leave set); 0 - not (a message says why; when the mode changed but the apply failed, the visit
 * carries on over that profile). home = cc: Color Creator chosen (core API 35), k is CC_SLOT, the home is not changed */
static int home_apply(omk_ev_pm_key *d,u32 k,int draft)
{
    int rc;
    if(k>=PROFILES)return 0;
    rc=cad->pm_select(self,cc_home?OMK_PROF_CC:OMK_PROF_COLOR(k+1));
    if(rc){style.message=rc==-4?"Not in this shooting mode":"Picture mode not changed";return 0;}
    settle();
    if(cp_lent>=0){                         /* round 27: chosen - Natural is not given back */
        api->log(self,OMK_LOG_INFO,"studio: Colour Profile %u chosen over Natural",k+1);
        cp_lent=-1;
    }
    if(!cc_home){
        if(style.home[0]!=(int)k)api->log(self,OMK_LOG_INFO,"studio: Colour Profile %u is home",k+1);
        style.home[0]=(int)k;
    }
    no_dest=0;view.slot=(int)k;            /* from here the visit is over Colour Profile k */
    if(draft){
        if(ws_save_apply(d))return 1;
        style.page=ST_WORKSPACE;return 0;
    }
    rc=shelf_apply(k,(u32)view.cursor);
    if(rc){view.apply_failed=1;style.page=ST_LIBRARY;style.message="Apply failed - retry OK";return 0;}
    shelf_applied(&view);
    cad->visit_end(self,visit);
    visit=0;from_scp=0;
    style.page=ST_LIBRARY;
    d->leave=OMK_PM_LEAVE_SHOOTING;
    return 1;
}
static int studio_edit_key(omk_ev_pm_key *d)
{
    static const char letters[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
    int key=d->key;
    if(style.page==ST_WORKSPACE)return workspace_key(d);
    if(key==OMK_KEY_OK_UP || key==OMK_KEY_OK_HOLD || key==OMK_KEY_MENU_UP)return 1;
    if(key==OMK_KEY_MENU || (key==OMK_KEY_LEFT && style.page==ST_SLOTS)){
        if(key==OMK_KEY_MENU)tail=OMK_KEY_MENU;
        style.message=0;
        if(style.page==ST_NAME)style.page=style.name_back==ST_WORKSPACE?ST_WORKSPACE:ST_LIBRARY;
        else style.page=ST_LIBRARY;
        if(style.page!=ST_NAME)style.renaming=0;
    }else if(style.page==ST_SLOTS){
        static const char *const confirmation[SLOTS]={
            "Colour Profile 1 is home","Colour Profile 2 is home","Colour Profile 3 is home",
            "Monochrome Profile 1 is home","Monochrome Profile 2 is home","Monochrome Profile 3 is home"
        };
        if(key==OMK_KEY_OTHER)return 0;
        if(key==OMK_KEY_OK){
            tail=OMK_KEY_OK;
            int kind=style.slot_row/PROFILES,slot=style.slot_row%PROFILES;
            if(cc_home && !kind)style.message="Colour recipes go to Color Creator";   /* no colour home to choose */
            else{
                style.message=confirmation[style.slot_row];
                if(style.home[kind]!=slot)
                    api->log(self,OMK_LOG_INFO,"studio: %s",style.message);
                style.home[kind]=slot;
            }
        }else if(key==OMK_KEY_UP || key==OMK_KEY_DOWN || key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR){
            int delta=key==OMK_KEY_UP?-1:key==OMK_KEY_DOWN?1:d->steps%SLOTS;
            style.slot_row=(style.slot_row+SLOTS+delta)%SLOTS;style.message=0;
        }else return 1;
    }else if(key==OMK_KEY_OK){tail=OMK_KEY_OK;style.message=0;
        if(!style.renaming && style.name_back==ST_WORKSPACE)ws_blend_out();
        queue_library(style.renaming?OP_RENAME:OP_COPY);
    }else if(style.page==ST_NAME){
        if(key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT)
            style.letter=(style.letter+LOOK_NAME+(key==OMK_KEY_LEFT?-1:1))%LOOK_NAME;
        else if(key==OMK_KEY_DIAL_FRONT || key==OMK_KEY_DIAL_REAR || key==OMK_KEY_UP || key==OMK_KEY_DOWN){
            int n=sizeof(letters)-1,j=0;
            while(j<n && letters[j]!=draft_name[style.letter])j++;
            int delta=key==OMK_KEY_UP?1:key==OMK_KEY_DOWN?-1:d->steps%n;
            draft_name[style.letter]=letters[(j+n+delta)%n];
        }else return 0;
    }else return 0;
    if(mono_visit)mono_draw();else shelf_draw();
    return 1;
}

/* Right on a recipe: edit it, in place for a saved copy on a writable card, else as a new copy */
static void edit_selected(void)
{
    ws_open_entry(view.cursor);
}
/* Leave for the camera's own Picture Mode screen (MENU, or OK on Picture modes) */
static void stock_modes(void)
{
    cp_give_back();
    view.open=0;
    cad->visit_end(self,visit);
    visit=0;from_scp=0;no_dest=0;
}
/* R5-16: a move along the strip (or Stock's list), stopping at the ends */
static int lib_move(int row,int delta)
{
    int to=row+delta;
    if(to<0)to=0;
    if(to>=lib.n)to=lib.n-1;
    while(to>0 && !lib_selectable(lib.row[to]))to--;
    return to<0?row:to;
}
/* The library's keys (R5-16, the filmstrip; round 20 the dials swapped): Left/Right or the front dial along the looks,
 * the rear dial the tab,
 * Down edits, Up its More, INFO the recipe card, OK shoots (the caller's, on a look). Stock: the D-pad round its list.
 * 1 - handled here (taken, d->leave 0); 0 - the caller's (OK on a look, MENU) */
static int library_key(omk_ev_pm_key *d)
{
    int key=d->key,row,it;
    if(key_trace)api->log(self,OMK_LOG_WARN,"trace: library key %x steps %d, tab %d item %d",(u32)key,(int)d->steps,
                          lib.tab,style.lib_item);
    lib_sync();
    row=lib_find(&lib,style.lib_item);
    if(row<0)row=lib_step(&lib,0,1);
    it=lib.row[row];
    if(key==OMK_KEY_DIAL_REAR){             /* round 20 (owner): the rear dial the tabs, the front along the strip */
        if(d->steps)library_focus(lib_tab_turn(it,d->steps,0));
        d->leave=0;return 1;
    }
    if(key==OMK_KEY_LEFT || key==OMK_KEY_RIGHT || key==OMK_KEY_DIAL_FRONT){
        int delta=key==OMK_KEY_LEFT?-1:key==OMK_KEY_RIGHT?1:d->steps;
        if(delta)library_focus(lib.row[lib_move(row,delta)]);
        d->leave=0;return 1;
    }
    if(key==OMK_KEY_INFO){
        if(lib.tab!=LT_STOCK){style.lib_card=!style.lib_card;shelf_draw();}   /* round 28: Stock has no card */
        d->leave=0;return 1;
    }
    if(key==OMK_KEY_UP){
        if(it>=0){style.message=0;sheet_open(SH_MORE);shelf_draw();}
        d->leave=0;return 1;
    }
    if(key==OMK_KEY_DOWN || (key==OMK_KEY_OK && it<0)){
        if(key==OMK_KEY_OK)tail=OMK_KEY_OK;
        style.message=0;
        if(it==LR_SETTINGS){sheet_open(SH_SETTINGS);shelf_draw();d->leave=0;return 1;}
        if(it==LR_STOCK){
            if(key==OMK_KEY_OK)stock_modes();
            d->leave=0;return 1;
        }
        if(LR_IS_MODE(it)){
            if(key==OMK_KEY_OK && stock_choose(d,it,&style.message))return 1;
            if(key==OMK_KEY_DOWN && se_open(it,&style.message)){se_draw();d->leave=0;return 1;}
            shelf_draw();d->leave=0;return 1;
        }
        if(it==LR_NEW)open_new();
        else edit_selected();
        if(style.page!=ST_LIBRARY)style.lib_item=view.cursor;
    }else return 0;
    shelf_draw();
    d->leave=0;
    return 1;
}

/* The shelf's keys (as Codex's tools/shelf/visit.c pm_event): 1 - taken */
/* The colour library in a new visit, for Colour Profile k (none: nodest, k 0 only for the editor's base): 1 - open and
 * drawn. From INFO on a Colour Profile's strip or from the control panel's cell */
static int library_open(u32 k, int nodest)
{
    late_take();
    view.open = 0;
    style.editing = -1;
    int bank = studio_on ? bank_n : nlooks;

    if (!shelf_open(&view, (int)k, bank > LOOK_OM5_MAX ? LOOK_OM5_MAX : bank, !nodest && held[k].index ? held[k].index - 1 : -1))
        return 0;
    if(studio_on){
        view.count=nlooks;                  /* the shelf's own limit is an OM5F file's 10 */
        view.applied=(!nodest || cc_home) && stepped[k]?(int)stepped[k]-1:-1;   /* home = cc: Color Creator's, over any mode */
        view.cursor=view.applied>=0?view.applied:0;
        style.page=ST_LIBRARY;style.message=0;
        style.lib_item=view.cursor;lib_scroll=0;style.sheet=SH_NONE;style.home_draft=0;
        if(land_item){style.lib_item=land_item;lib_tab_build(land_item);}   /* round 28: the stock mode in force */
        land_item=0;
        collect_job();
        if(ws_keep){   /* the workspace as it was left (spec 6.4; round 13: over Live View, as it was) */
            style.page=ST_WORKSPACE;style.message=ws_keep==2 && archive_job!=1?"Not saved":0;ws_keep=0;
        }
    }
    stock_seen = art_seen = 0;    /* a fresh look at the stock modes each visit */
    film_bad = 0;                 /* and at a film that was not there */
    visit = cad->visit_begin(self, OMK_UI_PICTMODE, shelf_over, 0);
    if (!visit) {
        view.open = 0;
        return 0;
    }
    no_dest = nodest;
    if (lend_held() && (!nodest || cp_lent_mono || LR_IS_MODE(style.lib_item)))
        cp_give_back();                     /* round 33d: a lend the last visit left (power-off, a refused write) - the
                                               mode found back, unless the colour strip lends it again at once */
    strip_open();
    if (shelf_draw()) {                     /* not shown: the camera's screen stays usable */
        cad->visit_end(self, visit);
        shelf_over(visit, 0, 0);
        return 0;
    }
    if (studio_on)
        preview_follow();                   /* R5-16: the highlighted look over Live View from the first frame */
    return 1;
}

#include "photoshow.h"
#include "stripkeys.h"
/* D161: the picture follows a key at once, not at the core task's next step (up to STEP_MS later): the shown recipe's
 * tables alone, published by the core task as soon as the key is done. Refused as too soon after the last ones (the
 * ISP's own limits), the step publishes them as before. A film not in memory yet is the step's too: its file is read
 * once the dial rests, not at every film passed */
static volatile int show_job;
static void raw_publish(u32 wanted);
static void show_now(void *arg)
{
    (void)arg;
    show_job=0;
    if(visit && preview_k>=0 && dirty)raw_publish(target(mode_now()));
}
static void show_soon(void)
{
    if(!visit || preview_k<0 || !dirty || show_job || (preview.film && !preview.mono_on && preview.film!=film_have))return;
    show_job=1;
    if(api->defer(self,show_now,0))show_job=0;
}
static int shelf_keys_in(omk_ev_pm_key *d);
/* R5-16: the strip's preview ends with the visit at once (not at the core task's next step): a look applied, a stock
 * mode chosen or the screen left, the camera's own again from the next frame */
static int shelf_keys(omk_ev_pm_key *d)
{
    /* Round 20 (owner: the front dial ran backwards "a lot"): the firmware counts the front dial the other way from the
       rear - turned right it gives minus (0.14 had turned only the library's pages round). One place for all of Studio:
       + is right, as the rear; given back as it came when the camera gets the key */
    int front=d->key==OMK_KEY_DIAL_FRONT;
    if(front)d->steps=-d->steps;
    int taken=shelf_keys_in(d);
    if(front)d->steps=-d->steps;
    if(!visit && preview_k>=0){preview_k=-1;dirty=1;}
    if(!visit && cp_k>=0)cp_preview(0,-1,-1,0);  /* round 24: the left visit's preview cells back (its own key's window) */
    show_soon();
    return taken;
}
/* OK on the library's look: into the profile, the visit over. 1 - so (d->leave set); 0 - not (a message says why, or
 * Which Colour Profile? is open) */
static int look_ok(omk_ev_pm_key *d)
{
    d->leave = 0;
    if (no_dest) {                          /* no Colour Profile under this visit: never CP1 by default - ask */
        style.message=0;
        if(cc_home)return home_apply(d,CC_SLOT,0);
        if(style.home[0]>=0)return home_apply(d,(u32)style.home[0],0);
        sheet_open(SH_HOME);style.home_draft=0;
        return 0;
    }
    if (shelf_apply((u32)view.slot, (u32)view.cursor)) {
        view.apply_failed = 1;
        if(studio_on)style.message="Apply failed - retry OK";
        return 0;
    }
    shelf_applied(&view);
    cad->visit_end(self, visit);
    visit = 0;
    homes_persist();
    if (from_scp) {                         /* opened from the control panel: back to shooting, as the camera's OK */
        from_scp = 0;
        no_dest = 0;
        d->leave = OMK_PM_LEAVE_SHOOTING;
    }
    return 1;
}
static int shelf_keys_in(omk_ev_pm_key *d)
{
    u32 p, k;
    int delta;

    int completed=studio_on && (archive_job==2 || archive_job==-1) && visit && visit==job_visit && !ws_autosave;
    int mono_done=studio_on && (mono_job==2 || mono_job==-1) && visit && visit==mono_job_visit;
    int ack=!style.strip.on;                /* the strip acknowledges in its own keys (sk_ack) */
    if(studio_on){collect_job();mono_collect();}
    if(key_trace && d->key!=OMK_KEY_OTHER && d->key!=OMK_KEY_WAKE)   /* a wake comes many times a second; round 19's crash: which key, where */
        api->log(self,OMK_LOG_WARN,"trace: key %x steps %d: page %d tool %d focus %d view %d part %d ctl %d rail %d "
                 "sheet %d mono %d visit %u",(u32)d->key,(int)d->steps,style.page,style.ws_tool,style.ws_focus,
                 style.ws_view[style.ws_tool%WT_COUNT],style.ws_part,style.ws_ctl[style.ws_tool%WT_COUNT],style.ws_rail,
                 style.sheet,mono_visit,visit);
    if(d->key==OMK_KEY_WAKE)return studio_on?strip_wake(d):1;      /* D118, D150: a photo's work, a write's end */
    if(d->key==OMK_KEY_TOUCH)return style.strip.on && studio_on?strip_touch(d):touch_key(d);   /* API 44: never the camera's */
    if(studio_on && (d->key==OMK_KEY_OK || d->key==OMK_KEY_OK_HOLD || d->key==OMK_KEY_INFO))
        wb_snapshot();                      /* the camera's WB, readable in this press only (FW-4) */
    if(mono_done && mono_visit && cad->visit_now(self)==visit){
        mono_draw();
        if(ack && d->key==OMK_KEY_OK){tail=OMK_KEY_OK;d->leave=0;return 1;}   /* acknowledging Save never applies */
    }
    if(completed && cad->visit_now(self)==visit){
        shelf_draw();
        /* A second OK intended to acknowledge Save must never apply the copy. */
        if(ack && d->key==OMK_KEY_OK){tail=OMK_KEY_OK;d->leave=0;return 1;}
    }
    if (tail) {                             /* the release and the hold after a taken OK or MENU */
        if ((tail == OMK_KEY_OK && (d->key == OMK_KEY_OK_UP || d->key == OMK_KEY_OK_HOLD)) ||
            (tail == OMK_KEY_MENU && d->key == OMK_KEY_MENU_UP)) {
            if (d->key != OMK_KEY_OK_HOLD)
                tail = 0;
            d->leave = 0;
            return 1;
        }
        tail = 0;
    }
    if (visit && cad->visit_now(self) != visit)
        shelf_over(visit, 0, 0);            /* defensive: core no longer has it */
    if (studio_on && visit && style.strip.on)
        return strip_keys(d);
    if (studio_on && visit && se.open && !style.sheet)
        return se_key(d);                   /* a stock mode's own settings */
    if (studio_on && visit && mono_visit) {
        int taken = mono_keys(d);
        preview_follow();               /* R4-9 experiment: the mono draft over Live View follows its keys */
        return taken;
    }
    if (!visit) {
        p = api->prof_get();
        if (d->key == OMK_KEY_INFO && d->item == OMK_PM_ITEM_STRIP && lend_held()) {
            api->log(self, OMK_LOG_INFO, "studio: mode %x not back - INFO on the camera's strip keeps %x", cp_lent_from, p);
            cp_lent = -1;                   /* round 33d: chosen on the camera's own strip */
        }
        if (studio_on && d->key == OMK_KEY_INFO && d->item == OMK_PM_ITEM_STRIP && p != OMK_PROF_NONE &&
            OMK_PROF_IS_MONO(p) && OMK_PROF_NUM(p) >= 1 && OMK_PROF_NUM(p) <= PROFILES)
            return mono_keys(d);
        if (cc_home && d->key == OMK_KEY_INFO && d->item == OMK_PM_ITEM_STRIP && p == OMK_PROF_NONE &&
            mode_now() == OMK_PROF_CC) {        /* home = cc: INFO on Color Creator opens its library */
            if (!library_open(CC_SLOT, 0))
                return 0;
            d->leave = 0;
            return 1;
        }
        if (d->key != OMK_KEY_INFO || d->item != OMK_PM_ITEM_STRIP || p == OMK_PROF_NONE || OMK_PROF_IS_MONO(p) ||
            OMK_PROF_NUM(p) < 1 || OMK_PROF_NUM(p) > PROFILES)
            return 0;
        k = OMK_PROF_NUM(p) - 1;
        if (!(cc_home ? library_open(CC_SLOT, 1) : library_open(k, 0)))   /* home = cc: applies to Color Creator */
            return 0;
        d->leave = 0;
        return 1;
    }
    if(studio_on && ws_commit_due && visit && !archive_job && !studio_apply_job && style.page==ST_WORKSPACE)ws_commit(1);
    if(studio_on && archive_job==1 && !(ws_autosave && style.page==ST_WORKSPACE)){
        if(d->key==OMK_KEY_OTHER)return 0;
        if(d->key==OMK_KEY_MENU){
            tail=OMK_KEY_MENU;
            cp_give_back();
            view.open=0;
            cad->visit_end(self,visit);
            visit=0;
            d->leave=0;
            return 1;
        }
        style.message="Saving to card";shelf_draw();d->leave=0;return 1;
    }
    if(studio_on && style.sheet){
        d->leave=0;
        int taken=sheet_key(d);
        if(visit && style.page==ST_LIBRARY && !mono_visit)
            preview_follow();               /* R5-16: a sheet over the strip ends its preview; closed, back again */
        return taken;
    }
    if(studio_on && style.page!=ST_LIBRARY){
        d->leave=0;
        return studio_edit_key(d);
    }
    if(library_key(d)){if(visit)preview_follow();return 1;}   /* R5-16: the strip's look follows the cursor */
    switch (d->key) {
    case OMK_KEY_INFO:
        sheet_open(SH_MORE);
        shelf_draw();
        break;
    case OMK_KEY_LEFT:
    case OMK_KEY_RIGHT:
    case OMK_KEY_DIAL_FRONT:
    case OMK_KEY_DIAL_REAR:
        if(studio_on)style.message=0;
        delta = d->key == OMK_KEY_LEFT ? -1 : d->key == OMK_KEY_RIGHT ? 1 : d->steps % view.count;
        view.cursor = (view.cursor + view.count + delta) % view.count;
        if (delta)
            view.apply_failed = 0;
        shelf_draw();
        break;
    case OMK_KEY_OK:
        tail = OMK_KEY_OK;
        if (look_ok(d))
            return 1;
        if (visit)
            shelf_draw();
        break;
    case OMK_KEY_MENU:                      /* Stock modes: the camera's own screen, open as it is */
        tail = OMK_KEY_MENU;
        cp_give_back();
        view.open = 0;
        cad->visit_end(self, visit);
        visit = 0;
        from_scp = 0;
        no_dest = 0;
        homes_persist();
        break;
    case OMK_KEY_OK_UP:
    case OMK_KEY_MENU_UP:
    case OMK_KEY_OK_HOLD:
        break;
    case OMK_KEY_UP:
    case OMK_KEY_DOWN:                      /* Studio's list takes them (library_key); the compact shelf has no use */
        break;
    default:
        return 0;                           /* the firmware's: the screen may close (core then ends the visit) */
    }
    d->leave = 0;
    return 1;
}

/* Studio's keys on the picture mode screen (registered only with Studio on) */
static void on_key(omk_ev *ev, void *data, void *ctx)
{
    (void)ctx;
    if (!shelf_keys(data))
        api->next(ev);
}

/* Core API 33: the control panel's Picture Mode cell opened the screen. Studio takes it over whichever mode is in use:
 * a Colour Profile's library, a Monochrome Profile's, or (Natural, the other camera modes, ART) the colour library to
 * browse, with no profile to apply to. Not taken (the camera's screen) when Studio is off, the visit or its first frame
 * fails. The OK that opened the screen has its release and hold to come: taken (tail) */
static void on_entry(omk_ev *ev, void *data, void *ctx)
{
    omk_ev_pm_entry *d = data;
    u32 p = found_mode(), n = OMK_PROF_NUM(p);   /* round 33d: a lend left by sleep or power-off: the mode lent from */
    int ok;

    (void)ctx;
    if (!scp_on || !shelf_on || visit || d->from != OMK_PM_FROM_SCP) {
        api->next(ev);
        return;
    }
    mono_collect();
    int valid=p<0x20u && n>=1 && n<=PROFILES;
    if(mono_keep && !mono_job){
        int same=valid && OMK_PROF_IS_MONO(p);
        ok=mono_visit_open(same?n-1:0,!same);
    }else if(ws_keep){
        int same=valid && !OMK_PROF_IS_MONO(p);
        ok=cc_home?library_open(CC_SLOT,cad->pm_mode()!=OMK_PROF_CC):library_open(same?n-1:0,!same);
    }else if(cc_home && !(valid && OMK_PROF_IS_MONO(p)))   /* home = cc: colour recipes go to Color Creator */
        ok=library_open(CC_SLOT,cad->pm_mode()!=OMK_PROF_CC);
    else if(valid)
        ok = OMK_PROF_IS_MONO(p) ? mono_visit_open(n - 1,0) : library_open(n - 1, 0);
    else {
        land_item = cc_home || !stock_live_on ? 0 : stock_item_now();   /* round 28: over a stock mode, on it in Stock */
        ok = library_open(0, 1);
    }
    if (!ok) {
        api->log(self, OMK_LOG_WARN, "control panel entry: Studio not opened, the camera's screen");
        api->next(ev);
        return;
    }
    from_scp = 1;
    tail = OMK_KEY_OK;
    api->log(self, OMK_LOG_INFO, "control panel entry: %s library (visit %u)%s", mono_visit ? "mono" : "colour", visit,
             !no_dest ? "" : cc_home && !mono_visit ? ", OK chooses Color Creator" : ", no profile to apply to");
}

/* [CADCOLOR] home: 1 for exactly cc (not hosted on the 0.3.0 line: refused with a warning), else 0 */
static int home_cc(const char *h)
{
    return h[0]=='c' && h[1]=='c' && !h[2];
}

/* Boot: the module folder listed once, so a file that is not there is not opened (an open of a missing file costs about
 * 5 ms on the camera, a listing about one). Off (every file opened) without file_list or with more files than fit */
#define BOOT_NAMES 32
static char (*boot_names)[13];
static u32 boot_count;

static int boot_absent(const char *path)
{
    for (u32 i = 0; i < boot_count; i++) {
        u32 k = 0;
        while (k < 12 && boot_names[i][k] && boot_names[i][k] == path[k])
            k++;
        if (boot_names[i][k] == path[k])    /* both ended (names are at most 12 characters and a NUL) */
            return 0;
    }
    return 1;
}

static void boot_list(void)
{
    if (!api->file_list || !(boot_names = api->alloc(self, BOOT_NAMES * 13)))
        return;
    boot_count = api->file_list(self, "*.*", boot_names, BOOT_NAMES);
    if (boot_count < BOOT_NAMES)
        rec_absent = boot_absent;
}

static void boot_list_done(void)
{
    rec_absent = 0;
    if (boot_names)
        api->free(self, boot_names);
    boot_names = 0;
    boot_count = 0;
}

static int boot_there(const char *path)
{
    return !rec_absent || !rec_absent(path);
}

/* D81: the strip; ui = classic keeps the panels before it */
static int strip_ui(void)
{
    const char *ui = api->cfg_str(self, "ui", "strip");
    return !(ui[0] == 'c' && ui[1] == 'l');
}

/* D111: the films on the card as looks after the bank's. Only the folder is read here: a film's file when its colours are
 * needed. Names differ from the bank's and from the recipes' (an edit of the film itself keeps its name) */
static int film_name_taken(const char *t, const struct film *f, int before)
{
    for (int j = 0; j < before; j++)
        if (same_name(t, looks[j].name))
            return 1;
    for (u32 j = 0; j < library.count; j++) {
        const struct studio_copy *c = &library.copies[j];
        if (!(c->origin == ORIGIN_FILM && same_name(c->origin_name, f->stem)) && same_name(t, c->look.name))
            return 1;
    }
    return 0;
}

static void load_films(void)
{
    static char names[FILM_MAX][OMK_NAME_MAX];
    const void *t = 0;
    u32 size = 0;

    if (!api->svc_find || !api->cfg_bool(self, "films", 1))
        return;
    if (api->svc_find(self, OMK_FOLDER_SVC, OMK_FOLDER_VERSION, &t, &size) || size < sizeof(omk_folder)) {
        api->log(self, OMK_LOG_WARN, "no folder service: no film looks");
        return;
    }
    folder = t;
    films_n = film_list((const char (*)[FILM_FILE_NAME])names, folder->list(self, FILM_FOLDER, "*.ISP", names, FILM_MAX),
                        films);
    film_looks = strip_ui() ? films_n : 0;  /* the old panels have no list for them */
    for (int i = 0; i < film_looks; i++) {
        look_t *l = &looks[bank_n + i];
        char *n = films[i].name;
        int len = 0;

        for (u32 j = 0; j < sizeof(*l); j++)
            ((u8 *)l)[j] = 0;
        while (len < LOOK_NAME && n[len])
            len++;
        len = len > LOOK_NAME - 2 ? LOOK_NAME - 2 : len;
        for (int d = 2; d < 10 && film_name_taken(n, &films[i], bank_n + i); d++) {
            n[len] = ' ';
            n[len + 1] = (char)('0' + d);
            n[len + 2] = 0;
        }
        for (int j = 0; j < LOOK_NAME; j++)
            l->name[j] = shelf_names[bank_n + i][j] = n[j];
    }
    imported = bank_n + film_looks;
    if (films_n)
        api->log(self, OMK_LOG_INFO, "%d films in OMKIT\\%s", films_n, FILM_FOLDER);
}

/* The looks of RECIPES.TXT or of the OM-3 or E-P7 file `path` (bank_open's) into bank_recipes, their number in nlooks and the file's CRC in
 * *bank_id. films: it is a FILMS.BIN, whose own part goes before curves, the CURVES.BIN beside
 * it (0 none), as on the OM-3. 1 - looks came from it */
static int bank_load(const char *path, int films, const char *curves, u8 *buf, u32 *bank_id)
{
    u32 len = bank_file(api, self, path, "LOOKS.BIN", buf, BANK_FILE_MAX), clen = 0;
    int kind = bank_kind(buf, len), n, skipped;

    if (kind != BANK_OM3 && kind != BANK_EP7 && kind != BANK_NOTES) {
        if (!same_name(path, "LOOKS.BIN") && (rec_absent || !same_name(path, "FILMS.BIN")))  /* the first may be our own
                                               bank: read after STUDIO.BIN, as ever; the other is known to be there */
            api->log(self, OMK_LOG_WARN, "%s: no looks read from it", path);
        return 0;
    }
    if (kind == BANK_OM3 && films)
        clen = bank_file(api, self, path, "CURVES.BIN", buf + BANK_FILE_MAX, BANK_CURVES);
    if (kind == BANK_OM3 && !clen && curves)
        clen = bank_file(api, self, curves, "CURVES.BIN", buf + BANK_FILE_MAX, BANK_CURVES);
    if (!bank_recipes)
        bank_recipes = api->alloc(self, LOOK_MAX * sizeof(struct recipe));
    if (!bank_recipes)
        return 0;
    n = bank_parse(buf, len, buf + BANK_FILE_MAX, clen, bank_recipes, &skipped);
    if (kind == BANK_NOTES)
        api->log(self, n > 0 && !skipped ? OMK_LOG_INFO : OMK_LOG_WARN, "%s: %d recipes, %d lines not read", path, n, skipped);
    else if (n < 0)
        api->log(self, OMK_LOG_WARN, "%s: invalid %s file (%u bytes)", path, kind == BANK_OM3 ? "OM-3" : "E-P7", len);
    else
        api->log(self, OMK_LOG_INFO, "%s: %d looks from the %s, %d left out (monochrome or Channel Swap)", path, n,
                 kind == BANK_OM3 ? "OM-3" : "E-P7", skipped);
    if (n <= 0)
        return 0;
    nlooks = n;
    *bank_id = looks_crc32(buf, len);
    for (int j = 0; j < n; j++)
        looks[j] = bank_recipes[j].look;
    return 1;
}

/* D140: the look file where the other camera has it, at the top of the card: \OM3MOD, then \EP7MOD ([CADCOLOR] other_looks =
 * auto; om3 or ep7 - that one only; off - neither). Read only. A folder is listed once: most cards have neither. Each name
 * looked for is watched, there or not: one that a computer changes while the camera stays on restarts it (core.card_read) */
static const char *folder_looks(u8 *buf, u32 *bank_id)
{
    static const struct {
        const char *dir, *file, *path, *curves;
        char key;
    } from[] = {{"OM3MOD", "FILMS.BIN", "OM3MOD\\FILMS.BIN", "OM3MOD\\CURVES.BIN", 'o'},
                {"OM3MOD", "LOOKS.BIN", "OM3MOD\\LOOKS.BIN", "OM3MOD\\CURVES.BIN", 'o'},
                {"EP7MOD", "LOOKS.BIN", "EP7MOD\\LOOKS.BIN", 0, 'e'}};
    static char names[BOOT_NAMES][13];
    const char *want = api->cfg_str(self, "other_looks", "auto"), *listed = 0;
    const omk_cardread *cr;
    const void *t = 0;
    u32 size = 0, n = 0;

    if (same_name(want, "off") || !api->svc_find)
        return 0;
    if (!same_name(want, "auto") && !same_name(want, "om3") && !same_name(want, "ep7"))
        api->log(self, OMK_LOG_WARN, "other_looks = %s: not auto, om3, ep7 or off, auto", want);
    if (api->svc_find(self, OMK_CARDREAD_SVC, OMK_CARDREAD_VERSION, &t, &size) || size < sizeof(omk_cardread)) {
        api->log(self, OMK_LOG_WARN, "no card service: the other cameras' folders are not read");
        return 0;
    }
    cr = t;
    bank_cards_use(cr);
    for (u32 i = 0; i < sizeof(from) / sizeof(from[0]); i++) {
        int there, curves;

        if ((same_name(want, "om3") && from[i].key != 'o') || (same_name(want, "ep7") && from[i].key != 'e'))
            continue;
        if (listed != from[i].dir) {
            listed = from[i].dir;
            n = cr->list(self, listed, "*.BIN", names, BOOT_NAMES);
        }
        there = curves = n == BOOT_NAMES;   /* more than fit: then by opening */
        for (u32 j = 0; j < n; j++) {
            there |= same_name(names[j], from[i].file);
            curves |= same_name(names[j], "CURVES.BIN");
        }
        cr->watch(self, from[i].dir, from[i].file);
        if (from[i].curves && there)
            cr->watch(self, from[i].dir, "CURVES.BIN");
        if (there && bank_load(from[i].path, from[i].file[0] == 'F', curves ? from[i].curves : 0, buf, bank_id))
            return from[i].path;
    }
    return 0;
}

/* The looks of RECIPES.TXT or of an OM-3 or E-P7 file (lookbank.h). One in our own folder is there on purpose (no card of ours has one), so it
 * goes before the other cameras' folders, which are then not even listed, and those before STUDIO.BIN (D113, D140). The name of the
 * file the looks came from; 0 - none */
static const char *foreign_looks(u32 *bank_id)
{
    u8 *buf = api->alloc(self, BANK_FILE_MAX + BANK_CURVES);
    const char *from = 0;

    if (!buf)
        return 0;
    if (boot_there("RECIPES.TXT") && bank_load("RECIPES.TXT", 0, 0, buf, bank_id))
        from = "RECIPES.TXT";               /* D242: LookLab's for this camera, with all of our settings */
    else if (boot_there("FILMS.BIN") && bank_load("FILMS.BIN", 1, boot_there("CURVES.BIN") ? "CURVES.BIN" : 0, buf, bank_id))
        from = "FILMS.BIN";
    else if (boot_there("LOOKS.BIN") && bank_load("LOOKS.BIN", 0, boot_there("CURVES.BIN") ? "CURVES.BIN" : 0, buf, bank_id))
        from = "LOOKS.BIN";
    else
        from = folder_looks(buf, bank_id);
    api->free(self, buf);
    if (!from && bank_recipes) {
        api->free(self, bank_recipes);
        bank_recipes = 0;
    }
    return from;
}

/* The card's looks from the module folder, and the looks the profiles held */
static void load_looks(void)
{
    style.home[0]=style.home[1]=-1;          /* asked once, the first time it is needed; then read from the archives */
    omk_file *f;
    u8 *buf;
    u32 len, k;

    buf = api->alloc(self, LOOK_FILE_MAX + 1);
    {
        static look_t looks_mem[LOOK_MAX+FILM_MAX+STUDIO_COPIES];
        looks = looks_mem;
    }
    if (!buf)
        return;
    const char *const banks[] = {"STUDIO.BIN", "LOOKS.BIN"};
    u32 bank_id = 0;
    const char *from = foreign_looks(&bank_id);
    studio_on = from != 0;
    for (unsigned candidate = 0; candidate < 2 && !from; candidate++) {
        f = boot_there(banks[candidate]) ? api->file_open(self, banks[candidate], "r") : 0;
        if (!f)
            continue;
        len = api->file_read(f, buf, LOOK_FILE_MAX + 1);
        api->file_close(f);
        nlooks = looks_parse(buf, len, looks);
        if (nlooks > 0) {
            looks_wb(buf, nlooks, look_wb);
            studio_on = 1;                  /* LOOKS.BIN alone is the same bank (2026-12-10: no compact shelf any more) */
            from = banks[candidate];
            bank_id = looks_crc32(buf, len);
            break;
        }
        api->log(self, OMK_LOG_WARN, "%s: invalid OM5F file (%u bytes)", banks[candidate], len);
        nlooks = 0;
    }
    api->free(self, buf);
    if (!nlooks)
        return;
    bank_n=imported=nlooks;
    studio_bank=from;
    if(studio_on){
        archive_writable=studio_read(api,self,bank_id,&library);
        load_films();
        ph_find_service();
        sync_copies();   /* the photo path: copies held */
        mono_sync();                        /* the presets now; the library after ready (mono_late) */
        /* The working profile of each kind: Colour and Monochrome Profile 1 (owner, 2026-12-12; was 2) unless changed
           under Profile slots, never asked. Kept across power-off */
        style.home[0]=home_of(library.home);
        style.home[1]=home_of(-1);          /* the mono library's own home once it is read (mono_late) */
        /* Colour recipes' home: cp - the home Colour Profile (owner, 2026-12-12: the default again; Color Creator's own
           hue and vividness tinted every recipe green), cc - the camera's Color Creator (2026-12-06..11). The
           archive's colour home is kept either way */
        const char *h=api->cfg_str(self,"home","cp");
        cc_home=0;                          /* 0.3.0 line: no Color Creator hosting (omkit3/DECISIONS.md D8) */
        if(home_cc(h))
            api->log(self,OMK_LOG_WARN,"home = cc: no Color Creator hosting on this line, cp");
        else if(!(h[0]=='c' && h[1]=='p' && !h[2]))
            api->log(self,OMK_LOG_WARN,"home = %s: not cc or cp, cp",h);
        style.cc=cc_home;
    }
    for (k = 0; k < (u32)nlooks; k++)
        for (len = 0; len < SHELF_NAME + 1; len++)
            shelf_names[k][len] = len < LOOK_NAME ? looks[k].name[len] : 0;
    if ((shelf_on = api->cfg_bool(self, "studio", 1)) != 0) {
        static u32 frame_mem[SHELF_FRAME_MAX / 4];
        frame = (u8 *)frame_mem;
    }
    scp_on = shelf_on && api->cfg_bool(self, "scp", 1);
    style.strip.on = strip_ui();
    mono_preview_on = shelf_on && api->cfg_bool(self, "mono_preview", 1);
    lib_preview_on = shelf_on && api->cfg_bool(self, "lib_preview", 1);
    lib_cells_on = api->cfg_bool(self, "lib_cells", 1);
    if (store)
        api->store_get(store, STOCK_KEY, &last_stock, 1);
    adopt_on = api->cfg_bool(self, "half_press_keeps", 1);
    stock_live_on = api->cfg_bool(self, "stock_live", 1);
    ws_base_on = api->cfg_bool(self, "camera_base", 0);
    ws_effects_on = api->cfg_bool(self, "effects", 0);
    ws_art_on = ws_effects_on;              /* round 57 (core 0084) kept Soft Focus, Blur and Star Light off: the planner's
                                               stills hung. 0.3.0 (omkit3 D65): core makes them in the phase `raw`
                                               (core.stills_fx version 3), not the planner - stills only, with the other
                                               stills-only effects ([CADCOLOR] effects = on) */
    mono_effects_on = ws_effects_on;
    {   /* R5-9 experiment: Color Creator as monochrome (the filter's name; off) */
        static const char *const f[9] = {"none", "yellow", "orange", "red", "green", "yellow-green", "magenta", "blue",
                                         "cyan"};
        const char *t = api->cfg_str ? api->cfg_str(self, "cc_mono", "off") : "off";
        for (int i = 0; i < 9 && cc_mono < 0; i++) {
            int j = 0;
            while (f[i][j] && (t[j] | 32) == f[i][j])
                j++;
            if (!f[i][j] && !t[j])
                cc_mono = i;
        }
        if (cc_mono >= 0)
            api->log(self, OMK_LOG_INFO, "studio: experiment: Color Creator in monochrome, filter %s", f[cc_mono]);
    }
    {   /* R5-9: Monochrome recipes go to Color Creator too ([CADCOLOR] mono_home = cc; home = cc only) */
        const char *t = api->cfg_str ? api->cfg_str(self, "mono_home", "mono") : "mono";
        mono_cc = cc_home && (t[0] | 32) == 'c' && (t[1] | 32) == 'c' && !t[2];
        if (mono_cc)
            api->log(self, OMK_LOG_INFO, "studio: Monochrome recipes apply to Color Creator");
    }
    api->log(self, OMK_LOG_INFO, "%s: %d looks, %u recipes; Studio %s", from, bank_n,
             library.count, shelf_on ? "on" : "off ([CADCOLOR] studio = off)");
}

/* Studio's monochrome library and palette, off the photo path (2026-12-10, docs/BOOT-PRIORITY-PLAN.md): read by the
 * core task at the end of module_init (or after ready, when the camera uses the card then) into late_mono / late_pal, taken by the GUI task when a visit opens (the library and the style
 * are the GUI's while a visit is open, so the core task never writes them). Until then a mono visit has the presets and
 * cannot save (mono_writable 0), and Studio draws in the INI's palette */
static struct mono_archive *late_mono;
static int late_writable, late_pal = -1;
static volatile int late_state;             /* 0 to read; 1 read, for the GUI task; 2 taken or nothing to read */
static int late_go;                         /* module_init has returned: step() runs from the core loop */

static void late_read(void)
{
    if (late_state == 2 && late_mono) {     /* taken: the core task frees what it allocated */
        api->free(self, late_mono);
        late_mono = 0;
    }
    if (!late_go || late_state || api->card_busy())
        return;
    if (!studio_on || !shelf_on) {
        late_state = 2;
        return;
    }
    late_mono = api->alloc(self, sizeof(*late_mono));
    if (!late_mono) {
        api->log(self, OMK_LOG_WARN, "studio: no memory for the mono library, it stays read only");
        late_state = 2;
        return;
    }
    late_writable = mono_read(api, self, late_mono);
    late_pal = palette_file();
    __asm__ volatile("" ::: "memory");      /* all of it before the flag the GUI task reads */
    late_state = 1;
    OMK_LOG_D(api, self, "studio: mono library (%u recipes) and palette read", late_mono->count);
}

/* GUI task, at the start of a visit */
static void late_take(void)
{
    if (late_state != 1)
        return;
    __asm__ volatile("" ::: "memory");
    mono_lib = *late_mono;
    mono_writable = late_writable;
    style.home[1] = home_of(mono_lib.home);
    mono_sync();
    if (late_pal >= 0 && studio_palette_set(late_pal) >= 0)
        api->log(self, OMK_LOG_INFO, "studio: palette %s (chosen in the camera)", studio_palette_label(late_pal));
    __asm__ volatile("" ::: "memory");
    late_state = 2;
}

/* Round 65 (owner: a half-press leave from Studio renamed the profile in the control panel 3-7 s later - 67.4 s -> 71.0 s
 * in log c4ad3027 - while OK inside Studio was instant): the apply job below waits for the card, and that wait held the
 * slot and its name too. The slot (held[]) and the camera's name for it are this module's memory and the firmware's name
 * table, no card: they follow the visit's end at once. The tables, the stores and the files still wait for the card */
static unsigned held_job;                   /* the apply job whose slot is already committed (0 none) */
static void held_commit(unsigned job)
{
    u32 k=(job>>8)&255;
    int index=(int)(job&255)-1;
    const char *name=job&APPLY_VALUES?applied_name:index>=0 && index<nlooks?looks[index].name:0;

    if(job==held_job || k>=PROFILES || !name)return;
    held_job=job;
    held[k].index=(u8)(index+1);
    char z[LOOK_NAME+1];
    for(int i=0;i<LOOK_NAME;i++)z[i]=held[k].name[i]=name[i];
    z[LOOK_NAME]=0;
    api->log(self,OMK_LOG_INFO,"%s %u: holds %s now; its tables and files once the card is free",dest_word(),k+1,z);
}

#include "rawedit.h"

static void save_waits(void)
{
    if((persist_due || mono_due) && api->card_busy())return;
    if(persist_due)persist_library(0);
    if(mono_due)mono_persist(0);
}

static void step(void *ctx)
{
    (void)ctx;
    late_read();
    save_waits();
    if(visit?ph_waits():ph.shown||ph.f||ph.state||pr.open)ph_work();     /* the visit over: the photo off; else for a wake that did not come */
    /* round 33d (owner: a power-off hung with the screen on; run 6D719B4C): a recipe saved and applied here while the
       camera was going down (0x200c), and it slept and woke instead of going off. The jobs that write - an apply's
       tables and store, the draft's save - wait while the camera is busy or going down (core 0068: card_busy), as
       core's own writes do; power-off drops them. Round 65: the slot and its name do not wait (held_commit) */
    if((studio_apply_job || (!visit && ws_commit_due)) && api->card_busy()){
        if(studio_apply_job)held_commit(studio_apply_job);
        if(names_on)names_poll();
        return;
    }
    if(renamed && !api->card_busy())renamed_step();
    held_job=0;
    unsigned job=studio_apply_job;
    if(job&APPLY_VALUES){
        values_done((job>>8)&255,(int)(job&255)-1);
        studio_apply_job=0;
        return;
    }
    if(job){
        unsigned k=job>>8,index=(job&255)-1;
        look_done((void *)(uptr)(k|(index<<8)));
        studio_apply_job=0;
        return;  /* look_done already published this step */
    }
    if(live_due){                           /* auto-apply: the draft's values in force */
        live_due=0;                         /* first (D160): a key that writes them meanwhile asks for them again */
        __asm__ volatile("" ::: "memory");
        live_now=live_values;
        live_done(live_k,&live_now);
    }
    if(lend_due){                           /* round 49: the draft's effects on the lent profile */
        lend_due=0;
        if(lend_k>=0 && lend_k<PROFILES){fx_send((u32)lend_k,lend_x);lend_on=lend_k;}
    }else if(lend_on>=0 && !studio_apply_job && !ws_commit_due &&   /* round 50: a draft being saved: its effects stay */
             (!visit || mono_visit || !no_dest || cp_lent!=lend_on || style.page!=ST_WORKSPACE)){
        u32 k=(u32)lend_on;                 /* the lend or the workspace over: the profile's own effects back */
        lend_on=-1;lend_k=-1;
        fx_send(k,own[k].on?own_x[k]:0);
    }
    collect_left();
    if(!visit && ws_commit_due && !archive_job)ws_commit(1);   /* the visit ended with changes unsaved: saved now */
    if(!visit && !raw_on && preview_k>=0){preview_k=-1;dirty=1;}   /* see-through's preview ends with the visit */
    if(!visit && cp_k>=0 && !cp_due){      /* a half-press, sleep: no window to put the profile's own back */
        api->log(self,OMK_LOG_WARN,"studio: the visit ended over a preview: Colour Profile %d keeps its camera settings "
                 "until the next key",cp_k+1);
        cp_due=1;
        if(cp_lent>=0)api->log(self,OMK_LOG_WARN,"studio: and the camera stays on it (lent from Natural) until then");
    }
    if(custom_on && !visit && !raw_on)custom_poll();   /* not under a visit: its draft and preview stay as they are */
    if(names_on)names_poll();
    raw_publish(target(mode_now()));
}

int module_init(const omk_api *a, omk_mod *m)
{
    const char *scope;
    signed char one[1];
    u32 colors = 0, monos = 0, p, isp_scope = OMK_ISP_LIVE | OMK_ISP_STILLS;
    int rc;

    if (a->version < OMK_API_VERSION || a->size < sizeof(*a))
        return 1;                           /* OMKit without the registry, named events or the ISP extras (API 25) */
    api = a;
    self = m;
    OMK_MODULE_KIND(api, self);
    cad = caddrv_find(api, self);
    if (!cad) {
        api->log(self, OMK_LOG_ERROR, "no CADDRV (OMKIT\\EXT\\CADDRV.OMX, [extensions] CADDRV = on): nothing to do");
        return 9;
    }
    if (!api->prof_count(&colors, &monos) || !colors) {
        api->log(self, OMK_LOG_WARN, "this camera has no colour profiles, nothing to do");
        return 2;
    }
    {
        static u32 block_mem[OMK_ISPB_SIZE / 4];
        static u16 camera_mem[3 * 256], tone_mem[256];
        static s16 deltas_mem[3][256];
        block = (u8 *)block_mem;
        camera = camera_mem;
        deltas = deltas_mem;
        tone = tone_mem;
    }
    for (p = 0; p < PROFILES; p++) {
        read_range(p, "hue", ini[p].hue, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "light", ini[p].light, COL_COLOURS, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "mix", ini[p].mix, COL_MIX, -COL_STEP_MAX, COL_STEP_MAX);
        read_range(p, "tints", ini[p].tints, COL_TINTS, 0, 11);
        read_range(p, "balance", one, 1, -5, 5);
        ini[p].balance = one[0];
        read_range(p, "blacks", one, 1, -COL_STEP_MAX, COL_STEP_MAX);
        ini[p].blacks = one[0];
        read_range(p, "whites", one, 1, -COL_STEP_MAX, COL_STEP_MAX);
        ini[p].whites = one[0];
        for (rc = 1; rc < COL_TINTS; rc += 2)
            if (ini[p].tints[rc] > 10) {
                api->log(self, OMK_LOG_WARN, "cp%u_tints: a strength over 10, that tint off", p + 1);
                ini[p].tints[rc] = 0;
            }
    }
    boot_list();
    load_looks();
    for (p = 0; p < PROFILES; p++) {
        int c = held[p].index ? (int)held[p].index - 1 - imported : -1;
        if (studio_on && own[p].on && c >= 0 && c < (int)library.count) {   /* the copy it holds: curve and effects */
            own_curve[p] = copy_curve[c];
            own_of(p, &looks[imported + c]);
            effects_of(p, copy_x[c]);
        }
        use_look(p);
        if (own[p].on && own[p].v[EV_SHARP] < -2)   /* core keeps it only while the stored Sharpness is -2 */
            cad->prof_sharp(self, OMK_PROF_COLOR(p + 1), own[p].v[EV_SHARP]);
    }
    if (studio_on && !store)
        current_read();                     /* after the copies' curves and effects above: the state as applied wins */
    mono_fx_read();                         /* D47: the Monochrome Profiles' effects */
    cc_give_held();                         /* home = cc: Color Creator's camera settings (core API 41) */
    if (shelf_on && api->on_named(self, CADDRV_EV_PM_KEY, OMK_PH_REPLACE, 0, on_key, 0))
        api->log(self, OMK_LOG_WARN, "the picture mode key event is not available: Studio opens from the control panel only");
    if (scp_on && api->on_named(self, CADDRV_EV_PM_ENTRY, OMK_PH_REPLACE, 0, on_entry, 0)) {
        api->log(self, OMK_LOG_WARN, "the control panel entry is not available: Studio opens with INFO only");
        scp_on = 0;
    }
    if (studio_on && cad->raw_look && api->on_named(self, CADDRV_EV_RAW_EDIT, OMK_PH_REPLACE, 0, on_raw, 0))
        api->log(self, OMK_LOG_WARN, "the RAW edit event is not available: no recipes on a RAW in Play");
    scope = api->cfg_str(self, "scope", "both");
    if (scope[0] == 'l')
        isp_scope = OMK_ISP_LIVE;
    else if (scope[0] == 's')
        isp_scope = OMK_ISP_STILLS;
    rc = api->isp_scope(self, isp_scope);   /* takes the ISP service: from module_init only */
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "the ISP colour service is not available, code %d", rc);
        boot_list_done();
        return 4;
    }
    if ((isp_scope & OMK_ISP_STILLS) && api->cfg_bool(self, "stills_ready", 1)) {
        const void *t = 0;
        u32 size = 0;
        u32 keys = OMK_STILLREADY_KEY(KEY_CC) | OMK_STILLREADY_KEY(KEY_CP);

        if (api->svc_find(self, OMK_STILLREADY_SVC, OMK_STILLREADY_VERSION, &t, &size) || size < sizeof(omk_stillready) ||
            ((const omk_stillready *)t)->join(self, keys))
            api->log(self, OMK_LOG_WARN, "no stills ready service: a still right after power-on may lack the colour "
                     "tables");
        else {
            sready = t;
            sready_keys = keys;             /* until the first step says what the mode in force needs */
        }
    }
    /* The picture mode's effects (prof_effects, API 38) run on the grain service's route: its hooks go in when a module
     * asks for the grain containers from module_init. CADCOLOR asks (FILMLOOK may have already); without containers in
     * OMKIT\GRAIN glow, halation, clarity and shading still run (core 0025), grain does not */
    names_on = cad->pm_name && api->cfg_bool(self, "names", 1);
    custom_on = cad->pm_custom && api->cfg_bool(self, "custom", 1);
    if (custom_on) {
        omk_file *f = boot_there(CM_FILE) ? api->file_open(self, CM_FILE, "r") : 0;
        u32 n = 0, used = 0;

        if (f) {
            n = api->file_read(f, cm_buf, sizeof(cm_buf));
            api->file_close(f);
            if (cm_parse(cm_buf, n, PROFILES, cm_links))
                api->log(self, OMK_LOG_WARN, "custom: %s not read (%u bytes)", CM_FILE, n);
        }
        for (p = 0; p < CM_SLOTS; p++) {
            if (cm_links[p].used && edit_check(cm_links[p].v))
                cm_links[p].used = 0;
            used += cm_links[p].used;
        }
        api->log(self, OMK_LOG_INFO, "custom: C1-C4 recall on, %u linked", used);
    }
    boot_list_done();                       /* from here every file is opened as asked */
    {   /* the drawing's palette (owner, 2026-12-07): navy by default */
        const char *pn = api->cfg_str ? api->cfg_str(self, "palette", "navy") : "navy";
        if (studio_palette(pn) < 0)
            api->log(self, OMK_LOG_WARN, "palette \"%s\" not known: navy (or slate, graphite, warm)", pn);
        /* the palette chosen in the camera wins: read after ready (late_read) */
    }
    note_on = api->exif_comment && api->cfg_bool(self, "remember", 1);
    if (cad->raw_note) {                    /* how ours start: also one from an earlier day is taken out of a new JPEG */
        cad->raw_note(self, PN_TAG ":");
        cad->raw_note(self, "");
    }
    settle_ms = (u32)(api->cfg_int ? api->cfg_int(self, "settle_ms", 0) : 0);
    key_trace = api->cfg_bool(self, "trace", 0);
    if (settle_ms > 5000)
        settle_ms = 5000;
    if (!api->cfg_bool(self, "effects", 1))  /* [CADCOLOR] effects = off: the stills stay the camera's own */
        api->log(self, OMK_LOG_INFO, "effects on stills: off ([CADCOLOR] effects)");
    else if (api->grain_list)
        grain_types();
    if (api->every(self, STEP_MS, step, 0))
        return 5;
    for (p = 0; p < PROFILES; p++)
        if (any_set(&prof[p]))
            api->log(self, OMK_LOG_INFO, "color profile %u:%s%s%s", p + 1, hsl_set(&prof[p]) ? " hue / lightness" : "",
                     col_any(prof[p].mix, COL_MIX) ? " colour mix" : "", tone_set(&prof[p]) ? " tone" : "");
    step(0);                                /* the photo path is complete: the tables given, its stills released */
    late_go = 1;
    late_read();                            /* 0037: three small files, before Studio can open - a visit takes them at its
                                               start alone, so one opened first had no Monochrome recipes until the next */
    return 0;
}
