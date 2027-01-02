#ifndef STUDIOUI_H
#define STUDIOUI_H
#include "shelfui.h"
#include "editui.h"
#include "looks.h"
#include "mono.h"
#include "liblist.h"
#include "groups.h"
#include "recipemix.h"
#include "workspace.h"
#include "caddrv.h"
/* ST_SLOTS: Profile slots (spec 5.5): what each profile holds, and which is home for its kind */
/* ST_WORKSPACE: a colour recipe's tools and controls (spec 5.2); ST_EDITOR: the mono editor */
enum studio_page { ST_LIBRARY, ST_EDITOR, ST_NAME, ST_SLOTS, ST_WORKSPACE };
/* Sheets drawn over the library or the workspace (spec 5.3), and their rows */
/* SH_HOME: Which Colour Profile? - the first apply from a mode that is no Colour Profile (spec 6.1) */
/* SH_PASTE: Paste from - one row, the recipe chosen with Up, Down and the dials */
enum studio_sheet { SH_NONE, SH_MORE, SH_WSMORE, SH_LEAVE, SH_DELETE, SH_HOME, SH_PASTE, SH_RESET, SH_SETTINGS };
enum sheet_row { SR_FAV, SR_UNFAV, SR_DUP, SR_RENAME, SR_DELETE, SR_SAVEAS, SR_DISCARD, SR_COMMIT, SR_STAY, SR_KEEP,
                 SR_SLOTS, SR_CP1, SR_CP2, SR_CP3, SR_PASTE, SR_PASTE_FROM, SR_PALETTE, SR_RESET_TOOL,
                 SR_EDIT };
#define SLOTS 6                             /* Profile slots: Colour Profiles 1-3, then Monochrome Profiles 1-3 */
/* The stock editor as the panel shows it (cadcolor.c fills it from stockedit.c) */
#define SE_ROWS 6
struct se_view {
    int n, sel;
    const char *title;                      /* the mode's name */
    const char *name[SE_ROWS], *value[SE_ROWS];
    int pos[SE_ROWS];                       /* the knob 0..1000 */
    unsigned char sat[SE_ROWS];             /* 1 - a saturation: its bar in the mode's colour */
    unsigned char steps[SE_ROWS], at[SE_ROWS];   /* a choice (Gradation, an effect, ...): its places and the one set; 0 a bar */
    const char *choice[SE_ROWS][10];        /* the strip: a choice's places by name, and their colours (0 none) */
    const unsigned *dots[SE_ROWS];
    unsigned rgb;                           /* the mode's colour (lib_mode_rgb) */
    const char *message;                    /* a note: not written, ... */
};
/* The strip (D81, owner 2026-12-22: the redesign of studio-redesign/round2): the picture on top, one strip at the foot
 * with its sections one over the other (D336), the same keys on every screen. [CADCOLOR] ui = classic keeps the panels before it.
 * The recipe, the looks and the tool are the engine's (style, wsd, mono); this is where the strip is on them */
#define STRIP_TOOLS 10
#define STRIP_WHEEL_IN 12                   /* Colour grade's wheels: full saturation is this far inside the edge */
enum strip_sub { SB_NONE, SB_PART = 2, SB_SETTINGS, SB_NAME, SB_DELETE,     /* what an action or the tools' row opened */
                 SB_OPTIONS, SB_CARD,       /* a list's (D96): Up, what can be done with the recipe; INFO, its card */
                 SB_PHOTO,                  /* either's (D118): a saved photo in place of Live View */
                 SB_BRING,                  /* a visit's first (D272): recipes the card's file lacks */
                 SB_SETS,                   /* the groups (D430): which the one shown is in, a new one, another name, away */
                 SB_DROP };                 /* ... Delete a group? */
enum strip_item { SI_NEW, SI_UNDO = 2, SI_RECIPE, SI_FAV, SI_RENAME, SI_DELETE, SI_SETTINGS, SI_PHOTO, SI_COUNT, SI_ADD = SI_COUNT };
enum { SO_COUNT = 7 };                      /* a recipe's actions, by strip_item (so_item, stripui.h) */
extern const signed char so_item[SO_COUNT];
/* A recipe's parts, as Base has them (D434, D462; by place: np_row, toolrow.h) */
enum { NP_ALL, NP_WB, NP_TONE, NP_COLOUR, NP_GRADE, NP_FINISH, NP_ISO, NP_COUNT };
/* The groups, the films among the recipes and a recipe's parts (recgroups.h, parts.h), for the drawing. 0 in studio_style: the panels */
struct nav_view {
    const struct groups *gr;
    int stop;                               /* the dial's: a group, then gr->sets + Colour, Mono, Art, Stock */
    unsigned any;                           /* a bit for each that has something */
    int open, naming;                       /* 1 + the group the lists are on; a group's name is being written: 1 + it */
    const char *(*name)(int item);
    int (*state)(int item);                 /* 0 a recipe of their own, 1 as it came, 2 changed since; + 4 an import */
    int (*in)(int item, int set);           /* set -1: any */
    const char *(*src_name)(int s);         /* what a part can be from: 0 nothing */
    int (*src_item)(int s);
    const int *from;                        /* by part, -1 none of them */
    int part, vis_n, at;                    /* SB_PART: the part being chosen, what it can be from in the list shown, and the place in that */
    const short *vis;                       /* -1 as it is, 0 nothing, then sources */
};
enum strip_kind { SK_COLOUR, SK_MONO, SK_STOCK };
struct strip_ui {
    int on;
    int raw;                                /* over a RAW in Play (rawedit.h): a look for that photo alone, nothing saved */
    int kind;                               /* enum strip_kind: the looks' tab, or what is being edited */
    int rail;                               /* 1 - on the tools' row, at the foot; the picked one's page is over it */
    int hide;                               /* enum sk_hide: nothing drawn but the picture */
    int fold;                               /* 1 - one line, the picture clear above it */
    int more, sub;                          /* past the tools on their row: 1 Copy a tool in, 2 Undo changes; the screen up */
    int stk;                                /* Camera and Art: 0 the modes, 1 the mode's own settings, 2 Undo changes */
    int opt, opts;                          /* the action picked (-1: on the lists, left of them); 1 - the screen up was opened from the actions (MENU: back there) */
    int choice;                             /* Delete's answer (0 keep) */
    int adding;                             /* the Add list is up: 1 + the list it was opened from */
    int bring;                              /* SB_BRING: how many; -1, -2: the file was damaged (recipes_damaged) */
    const char *kept;                       /* then: the name its copy gets */
    unsigned can;                           /* what can be done now, a bit each (enum strip_item) */
    int row[2][STRIP_TOOLS], pick[2][STRIP_TOOLS], view[2][STRIP_TOOLS];    /* by colour or mono, and tool */
    int set_row;
    int drop;                               /* SB_DROP: the group */
    int last_of[2][6];                      /* by place on the tools' row (D434), 1 + the tool of it used last */
};
/* The number the front dial changes, from where the strip is: a WP_* (colour) or an MC_* (mono),
 * or -1 none here. v, l: the recipe as it is */
int strip_colour_param(int tool, int view, int row, int pick, const struct recipe *v);
int strip_mono_param(int tool, int view, int row, int pick, const struct mono_look *l);
int strip_views(int mono, int tool);        /* the tool's views, at least 1 */
int strip_rows(int mono, int tool, int view, int pick);
int strip_picks(int mono, int tool, int view, int row);     /* the places along the line the strip keeps itself; 0: the
                                                               recipe's own choice (a look, a mode, an effect), or none */
int strip_at(int v, int n);                 /* v held in 0..n-1 */
struct studio_style {
    enum studio_page page;
    struct strip_ui strip;
    const struct nav_view *nav;
    int starred, letter;
    int is_copy;       /* the highlighted look is a saved copy: INFO manages it */
    int editing;       /* the saved copy (0-based) the workspace's OK replaces; -1 a new copy (OK names it) */
    int renaming;      /* ST_NAME renames the highlighted copy instead of saving the draft */
    int applied_gone;  /* the applied look was deleted; its settings stay in force */
    int no_dest;       /* opened over a mode that is no Colour Profile: no profile to apply to */
    int home[2];       /* the home Colour and Monochrome Profile (0..2), -1 none yet */
    int slot_row;      /* ST_SLOTS: the row under the cursor (0..SLOTS-1) */
    int slot_in_use;   /* ST_SLOTS: the row of the profile the camera is on, -1 none */
    const char *slot_text[SLOTS];      /* what each profile holds (also SH_HOME's rows) */
    look_t draft;
    const char *message, *draft_name;
    /* A Monochrome Profile's visit (mono.h): its editor rows instead of the colour instruments */
    int mono;
    const struct mono_ui *mono_ui;
    /* The library list (ST_LIBRARY) */
    const struct lib_list *lib;
    int lib_item;           /* the selected row's item: a recipe, or LR_NEW / LR_STOCK / LR_MODE(k) */
    int colour_count, colour_adds;          /* the colour items, the first of which are Add's */
    const char (*colour_names)[SHELF_NAME+1], (*mono_names)[SHELF_NAME+1];
    const u8 *colour_favs, *mono_favs;  /* favourites by local index: a star on the row */
    int *lib_scroll;        /* the list's scroll in pixels, kept between frames by the caller */
    int applied_item;       /* the recipe the profile holds (its gold dot): -1 none */
    int stock_n;            /* the Camera tab: the camera's own modes (UI numbers) and whether each is offered now */
    const u8 *stock_mode, *stock_on;
    /* A stock mode's own settings being edited (owner, 2026-12-14; core API 49), over Live View: 0 - not */
    const struct se_view *stock_ed;
    struct recipe sel;      /* colour: the selected recipe's values, for its summary */
    const struct mono_look *mono_sel;  /* mono: the selected recipe */
    /* The workspace (ST_WORKSPACE) */
    const struct ws_draft *ws;
    int ws_focus;           /* 0 the tool list (navigating), 1 the tool's controls (editing) */
    int ws_tool, ws_ctl[WT_COUNT], ws_sector;
    const char *ws_title;   /* the recipe's name, or New recipe */
    const char *ws_what;    /* what OK does with it: Your recipe, Added to your recipes as edited, ... */
    const char *ws_ok;      /* OK's hint on the tool list */
    const char *ws_base, *ws_blend;    /* the names of Start from and Blend with */
    /* A sheet over the page */
    int sheet, sheet_row, sheet_n, sheet_rows[7];
    const char *sheet_title, *sheet_body;
    int name_back;          /* ST_NAME: the page MENU returns to */
    int home_draft;         /* SH_HOME: OK saves and applies the workspace's recipe (not the library's) */
    const char *paste_label, *paste_from;  /* the Paste row's label and source */
    const char *reset_label;               /* round 14: the Reset <tool> row (INFO's sheet, SH_RESET) */
    int lib_preview;        /* R5-16: the strip's highlighted look is over Live View */
    int mono_preview;       /* R4-9 experiment ([CADCOLOR] mono_preview = on): the mono draft is laid over Live View */
    int wb_pending;         /* round 13: the draft's WB goes to the camera in the next OK press */
    int wb_live;            /* R4-8: the draft's WB shows in Live View (its shift; a mode or Kelvin change as gains where
                               both temperatures are known) */
    int ws_rail;            /* R5-13: on the rail (Left from a tool's first control): Up / Down the tool */
    int ws_view[8];         /* R5-13: each tool's view over Live View (ws_views, INFO the next; Colour 1: the bars) */
    int ws_part;            /* R5-14: the part of a tool's panel the D-pad is on (WS_PART_*) */
    int ws_half;            /* R5-14: on a pair, 0 its first bar, 1 its second */
    int ws_peek;            /* R5-15: the trash button held - Live View only, no panels */
    int see_through;        /* ST_WORKSPACE adjusting: only a bar at the foot, the rest left clear for live view */   /* SR_PASTE's text ("Paste Colour from..."), SH_PASTE's recipe */
    int ui_hidden;          /* see-through: nothing drawn (Right; the dials still adjust, any other key shows it) */    /* R5-16: the library as a filmstrip over Live View */
    int lib_card;           /* INFO: the highlighted look's recipe card, until INFO again */
    const struct film *(*film)(const struct recipe *r);    /* D111: the film it is made on, 0 none */
    int (*lib_src)(int item);              /* where an item came from: LS_* bits */
    int (*lib_recipe)(int item,struct recipe *out);     /* a colour item's values: 0 given */
    const struct mono_look *(*lib_mono)(int local);     /* a mono item's (local index) */
    /* D118: a saved photo under the strip. can: there is a service for it; on: chosen; cover: on the screen, Live View's edges
       beside it are covered; its name, and a line about it */
    int photo_can, photo_on, photo_cover;
    const char *photo_name, *photo_say;
    int photo_view, photo_close;            /* 0 Live View, 1 the photo, 2 its middle at full size; whether that can be had (its RAW) */
    int photo_sign;                         /* D382: in the tools over a photo: 1 the red button updates it, 2 there is something to update */
    const char *photo_note;                 /* what the photo on the screen is made from, 0 nothing to say */
    const char *lib_dest;   /* where OK puts the look ("Colour Profile 2") */
};
/* Where an item comes from: with Studio (the starters), another camera's file, the card's film presets; or your own */
enum { LS_STARTER = 1, LS_YOURS = 2, LS_OM3 = 4, LS_EP7 = 8, LS_FILM = 16 };
/* R5-14 (owner round 15): the parts of a tool's panel, top to bottom; the D-pad moves between them, the front dial
   changes the one highlighted, the rear dial is the tool. SWITCH: the views; COLOUR: the colour (Colour); ROW: H, S, L
   as one row (Colour, all colours and wheel); CTL: a control (a pair's each bar its own, ws_half) */
enum { WS_PART_CTL, WS_PART_SWITCH, WS_PART_COLOUR, WS_PART_ROW };
/* The palette by name (OMKIT.INI [CADCOLOR] palette): navy, slate, graphite, warm; its index, -1 unknown (the default) */
#define STUDIO_PALETTES 4
#define STUDIO_PALETTE_DEFAULT 3
int studio_palette(const char *name);
int studio_palette_set(int k);           /* by index: k, or -1 (nothing changed) */
int studio_palette_now(void);
const char *studio_palette_label(int k);
/* R5-13 phase 4 (touch, R5-12): the last Live View frame's touch areas, as it drew them. studio_hit: what is at x, y
 * (HIT_PICTURE: none of them - the picture itself, or anything while the panels are hidden) */
enum st_hit_kind { HIT_NONE, HIT_PICTURE, HIT_RAIL, HIT_VIEW, HIT_SECTOR, HIT_CTL, HIT_BAR, HIT_GRID, HIT_ITEM,
                  HIT_KEY,                  /* a key's sign at the foot of the strip's lists: idx the key (OMK_KEY_*) */
                  HIT_WHEEL,                /* a grade's wheel: idx the zone; its middle x, y and its radius w */
                  HIT_ACT, HIT_HOME };      /* a recipe's action: idx in so_item; the recipe's name over its tools: back to the recipes */
struct st_hit {
    int kind, idx;          /* idx: the tool (rail), the view, the colour, or the control */
    int p, sector;          /* HIT_BAR: the parameter (-1: Base's amount, 0..100), the colour it is (-1: as now) */
    int x, w, r, lo, hi;    /* HIT_BAR: the knob travels x+r .. x+w-r over lo..hi; choice: cells of w/(hi-lo+1);
                               r < 0: upright, y from x+w+r (lo) up to x-r (hi) */
    int choice;
    int y;                  /* HIT_GRID: the WB grid's top (x its left, w its side); HIT_WHEEL: see there */
};
int studio_hit(int x,int y,struct st_hit *out);
const void *studio_hits(int *n);        /* the areas of the last frame drawn (short x, y, w, h, then a st_hit), for the emulator's runner */
int strip_rear_param(int tool, int view, int row, int pick);     /* what the rear dial changes; -1: it picks; -2: nothing */
int strip_hsl_near(const struct st_hit *h, const struct recipe *v, int x, int y);     /* HSL's wheel: the colour whose point is nearest, as neighbours' areas overlap; h's own if none is near */
int strip_hsl_at(const struct st_hit *h, int x, int y, int k, int *hue);     /* HSL's wheel: the saturation and hue of colour k at x, y */
int strip_wheel_at(const struct st_hit *h,int x,int y,int *hue);  /* HIT_WHEEL: the saturation at x, y, and the hue in tens of degrees */
int studio_hit_value(const struct st_hit *h,int x,int y);   /* HIT_BAR: the value at x (upright: y) */
/* A touch over Live View (cadcolor.c), for the core's OMK_EV_TOUCH once R5-7's log shows the gestures: a tap; a press
 * (a finger down: a slider under it is held) then drags to x, y; a swipe in from the left edge. 1: taken */
enum st_touch { ST_TAP, ST_PRESS, ST_DRAG, ST_EDGE_SWIPE };
int studio_touch(int kind,int x,int y);
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *view,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *style,const struct edit *edit);
#endif
