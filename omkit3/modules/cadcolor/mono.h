/* Monochrome recipes for CADCOLOR: native Monochrome Profile settings only (core API 32, prof_write).
 * A mono recipe never touches the ISP service: CADCOLOR publishes nothing for a monochrome profile (target()).
 * Plain C, also built on the host (tests/test_studioflow.c). */
#ifndef MONO_H
#define MONO_H
#include "caddrv.h"
#include "looks.h"

#define MONO_PRESETS 6
#ifndef MONO_COPIES
#define MONO_COPIES 100                     /* the module's RAM ceiling, as STUDIO_COPIES */
#endif
#define MONO_MAX (MONO_PRESETS + MONO_COPIES)
#define MONO_CELLS 10

/* The editor's rows, also the order of a recipe's values: the ten stock settings (MONO_CELLS, the profile's cells),
 * then the effects of ours (DECISIONS.md D47: made by CADDRV through core's still effects, not cells) - halation and
 * glow 0..5 (stills only, with [CADCOLOR] effects = on), Pin Hole and White Edge 0..5 */
/* D70: then Clarity (-5..5, stills only) and the Effects tab's ART effect (RX_ART's values, 0 none: Soft Focus, Star
 * Light, Blur, Shade, Frame), one effect at a time as a Colour Profile's (mono_effect_set) */
enum mono_control { MC_FILTER, MC_LEVEL, MC_TONING, MC_GRAIN, MC_CONTRAST, MC_SHARP, MC_SHADING, MC_HIGH, MC_MID,
                    MC_SHADOW, MC_HALATION, MC_GLOW, MC_PINHOLE, MC_WEDGE, MC_CLARITY, MC_ART,
                    MC_BORDER,              /* -5..-1 black, 1..5 white (RX_BORDER) */
                    MC_ISO, /* D230: RX_ISO's values */
                    MC_COUNT };
#define MONO_PAYLOAD_V3 (LOOK_NAME + 1 + MC_BORDER)    /* a record with the effects, no border and no ISO */
#define MONO_PAYLOAD_V2 (LOOK_NAME + 1 + MONO_CELLS)   /* a record without the effects (23 bytes): they read as 0 */

struct mono_look {
    char name[LOOK_NAME + 1];
    signed char v[MC_COUNT];
};

/* The mono library as the module holds it, from MONO2A/B.DAT (recfile.h). fav: one byte per list index (presets first). crc: the file's */
struct mono_archive {
    u32 generation, count;
    signed char home;                       /* the home Monochrome Profile 0..2, -1 none */
    u8 fav[MONO_MAX];
    struct mono_look copies[MONO_COPIES];
    u32 crc;
};

extern const struct mono_look mono_presets[MONO_PRESETS];

int mono_valid(const struct mono_look *l);
/* 1 - l has a field after the stock settings, an effect of ours or an ISO (the archive is then written as version 3 or 6,
 * recfile.h) */
int mono_has_fx(const struct mono_look *l);
/* A and B mixed, B's share w of MIX_MAX (recipemix.h): the filter with its level and the toning are discrete, taken
 * whole from the larger share (B's when w > 50, a tie A's); grain, Contrast, Sharpness, Shading and the tone points
 * blend by share (mix_value). The name is A's */
void mono_mix(const struct mono_look *a, const struct mono_look *b, int w, struct mono_look *out);
/* Look l as Monochrome Profile p's (0..2) ten stock settings (the effects are not cells) */
extern int mono_effects_on;     /* round 28: [CADCOLOR] effects - halation and glow rows on Detail */
void mono_cells(const struct mono_look *l, u32 p, u16 cells[MONO_CELLS], s16 values[MONO_CELLS]);
const char *mono_label(int control);
void mono_range(int control, int *lo, int *hi);   /* a value's limits (MC_FILTER: a value, not its place in the order) */
int mono_filter_place(int value);                  /* the filter's place in the camera's order, 0..8 */
/* The value as the camera names it ("Red", "Sepia", "+2"); buf of 8 for numbers */
const char *mono_text(int control, int value, char buf[8]);
/* One step of the dial on a row: the camera's own order for the filter */
int mono_step(int control, int value, int delta);

/* Newest valid generation; 1 - read (or none on the card: empty, writable), 0 - an unreadable
 * pair: left as it is, read only */
int mono_read(const omk_api *api, omk_mod *m, struct mono_archive *out);
/* next must carry the generation and CRC read back from the card; 1 - written and verified */
int mono_write(const omk_api *api, omk_mod *m, struct mono_archive *next);

/* The visit's state and its keys. Every result that needs the card or the camera is an action for the caller. */
enum mono_page { MP_LIBRARY, MP_EDITOR, MP_NAME, MP_MANAGE, MP_CONFIRM };
enum mono_op { MO_STAR, MO_COPY, MO_RENAME, MO_DELETE, MO_REPLACE, MO_HOME };
enum mono_action { MA_PASS, MA_DRAW, MA_APPLY, MA_SAVE, MA_COMMIT, MA_MORE, MA_LEAVE_DRAFT, MA_SLOTS, MA_LEAVE };
/* The Manage rows (More on a library entry, R5-16 as colour's): Edit, Duplicate, a saved copy's Rename, the favourite,
 * then a saved copy's Delete - or Restore built-in version for one standing in for a preset */
enum mono_manage { MM_STAR, MM_COPY, MM_RENAME, MM_DELETE, MM_SLOTS, MM_EDIT, MM_RESTORE, MM_COUNT };
enum mono_tool { MT_BASE, MT_FILTER, MT_TONING, MT_TONE, MT_DETAIL, MT_FX, MT_ISO, MT_COUNT };
enum { MC_BASE=MC_COUNT, MC_MIXB, MC_SHARE, MC_FX_PICK, MC_FX_STRENGTH, MC_EFFECT_OFF };   /* Base's rows: Start from,
                                    Mix with, B's share; Effects' rows: the effect (WE_*), its strength */
/* D70: the Effects tab as a Colour Profile's - the effect in force (WE_*, workspace.h), and the choice e: the others' values
 * 0, its own kept (else a middle strength); the strength's control (MC_SHADING, MC_PINHOLE, MC_WEDGE) or -1 none */
int mono_effect(const struct mono_look *l);
void mono_effect_set(struct mono_look *l, int e);
int mono_strength_control(const struct mono_look *l);
extern const char *const mono_tools[MT_COUNT];
int mono_rows(int tool);
int mono_control_at(int tool, int row);
int mono_enabled(const struct mono_look *look, int control);

struct mono_ui {
    int page, cursor, count, choice, letter, renaming, slot;
    int tool, focus, row[MT_COUNT], base, editing, source, dirty;
    int live;                               /* adjusting over Live View (R4-9, as colour's R4-7): chips, Left / Right the control */
    int rail;                               /* R5-13: on the rail of tools (Left from the first control): Up / Down the tool */
    int mixb, share;                        /* Mix with: a list index, -1 none; B's share 0..100 in tens */
    int op, op_index;                       /* MA_SAVE: what and on which list index */
    int origin;                             /* R5-16: the preset + 1 the draft's new copy stands in for, 0 none */
    int tone_pt;                            /* D76: Tone curve's point (0 shadows .. 2 highlights) while on Contrast */
    struct mono_look draft;
    char name[LOOK_NAME + 1];
    const char *message;
};
/* List index i (presets, then the archive's copies) */
const struct mono_look *mono_at(const struct mono_archive *a, int i);
void mono_open(struct mono_ui *ui, const struct mono_archive *a, int slot, int applied);
int mono_manage_rows(const struct mono_ui *ui, const struct mono_archive *a, int rows[MM_COUNT]);
/* R5-16: a saved copy named as a preset stands in for it (an edit of the preset, saved under its name): list index i's
 * preset + 1 (0 none); the copy standing in for preset p, -1 none */
int mono_origin(const struct mono_archive *a, int i);
void mono_new_name(struct mono_ui *ui, const struct mono_archive *a);   /* "Mono NN", standing in for none */
int mono_stand_in(const struct mono_archive *a, int p);
/* The editor on list index i (-1: neutral settings) for a new copy: 0 - refused (ui->message says why) */
void mono_edit_from(struct mono_ui *ui, const struct mono_archive *a, int i);
int mono_edit(struct mono_ui *ui, const struct mono_archive *a, int writable, int i);
/* Hold MENU, Reset <tool> (R4-9): the tool's controls to neutral (Base's choices stay) */
void mono_reset_tool(struct mono_ui *ui);
/* keys are OMK_KEY_*; writable 0 - the archive is read only */
enum mono_action mono_key(struct mono_ui *ui, const struct mono_archive *a, int writable, u32 key, s32 steps);
/* The archive the queued op makes from a; 0 - refused (ui->message says why) */
int mono_prepare(struct mono_ui *ui, const struct mono_archive *a, struct mono_archive *next);
/* After a verified write: next is the card's; each profile's applied index (+1, 0 none) follows a delete */
void mono_commit(struct mono_ui *ui, const struct mono_archive *old, const struct mono_archive *next, u8 applied[3],
                 char gone[3][LOOK_NAME + 1]);

#endif
