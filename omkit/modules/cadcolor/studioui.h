#ifndef STUDIOUI_H
#define STUDIOUI_H
#include "shelfui.h"
#include "editui.h"
#include "looks.h"
#include "mono.h"
#include "liblist.h"
#include "recipemix.h"
#include "workspace.h"
/* ST_DEST: opened over a mode that is no Colour Profile, OK asks which Colour Profile to choose and apply to */
/* ST_WORKSPACE: a colour recipe's tools and controls (spec 5.2); ST_EDITOR: the mono editor */
enum studio_page { ST_LIBRARY, ST_EDITOR, ST_NAME, ST_MANAGE, ST_CONFIRM, ST_DEST, ST_WORKSPACE };
/* The actions page (INFO on a library entry): the ones offered for the entry, in this order. SC_COPY is mono's edit as
 * a new copy (mono.c's Manage) */
enum studio_choice { SC_STAR, SC_COPY, SC_RENAME, SC_DELETE, SC_COUNT };
/* Sheets drawn over the library or the workspace (spec 5.3), and their rows */
enum studio_sheet { SH_NONE, SH_MORE, SH_WSMORE, SH_LEAVE, SH_DELETE };
enum sheet_row { SR_FAV, SR_UNFAV, SR_DUP, SR_RENAME, SR_DELETE, SR_SAVEAS, SR_DISCARD, SR_COMMIT, SR_STAY, SR_KEEP };
struct studio_style {
    enum studio_page page;
    int starred, letter;
    int is_copy;       /* the highlighted look is a saved copy: INFO manages it */
    int choice;        /* ST_MANAGE: the row under the cursor, of choices[0..nchoices-1] (enum studio_choice) */
    int choices[SC_COUNT], nchoices;
    int editing;       /* the saved copy (0-based) the workspace's OK replaces; -1 a new copy (OK names it) */
    int renaming;      /* ST_NAME renames the highlighted copy instead of saving the draft */
    int applied_gone;  /* the applied look was deleted; its settings stay in force */
    int no_dest;       /* opened over a mode that is no Colour Profile: no profile to apply to */
    int dest;          /* ST_DEST: the Colour Profile (0..2) under the cursor */
    look_t draft;
    const char *message, *draft_name;
    /* A Monochrome Profile's visit (mono.h): its editor rows instead of the colour instruments */
    int mono, mono_row;
    const struct mono_look *mono_draft;
    const char *summary;    /* the highlighted mono recipe's settings, under its name */
    /* The library list (ST_LIBRARY) */
    const struct lib_list *lib;
    int lib_item;           /* the selected row's item: a recipe, or LR_NEW / LR_STOCK */
    int *lib_scroll;        /* the list's scroll in pixels, kept between frames by the caller */
    int applied_item;       /* the recipe the profile holds (its gold dot): -1 none */
    struct recipe sel;      /* colour: the selected recipe's values, for its summary */
    const struct mono_look *mono_sel;  /* mono: the selected recipe */
    /* The workspace (ST_WORKSPACE) */
    const struct ws_draft *ws;
    int ws_focus;           /* 0 the tool list (navigating), 1 the tool's controls (editing) */
    int ws_tool, ws_ctl[WT_COUNT], ws_sector;
    const char *ws_title;   /* the recipe's name, or New recipe */
    const char *ws_what;    /* what OK does with it: Your recipe, Built-in: saves as a new recipe, ... */
    const char *ws_ok;      /* OK's hint on the tool list */
    const char *ws_base, *ws_blend;    /* the names of Start from and Blend with */
    /* A sheet over the page */
    int sheet, sheet_row, sheet_n, sheet_rows[6];
    const char *sheet_title, *sheet_body;
    int name_back;          /* ST_NAME: the page MENU returns to */
    int dest_draft;         /* ST_DEST: OK saves and applies the workspace's recipe (not the library's) */
};
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *view,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *style,const struct edit *edit);
#endif
