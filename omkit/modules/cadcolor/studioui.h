#ifndef STUDIOUI_H
#define STUDIOUI_H
#include "shelfui.h"
#include "editui.h"
#include "looks.h"
#include "mono.h"
#include "liblist.h"
#include "recipemix.h"
/* ST_MIX_PICK: recipe B for a mix with the highlighted A; ST_MIX: B's share, then the editor inspects the result */
/* ST_DEST: opened over a mode that is no Colour Profile, OK asks which Colour Profile to choose and apply to */
enum studio_page { ST_LIBRARY, ST_EDITOR, ST_NAME, ST_MANAGE, ST_CONFIRM, ST_MIX_PICK, ST_MIX, ST_DEST };
/* The actions page (INFO on a library entry): the ones offered for the entry, in this order. SC_EDIT changes a saved
 * copy in place (its name, place and favourite kept); SC_COPY edits any entry into a new copy; SC_MIX blends it with a
 * second recipe; SC_NEW starts from neutral settings; SC_CAPTURE reads the Colour Profile's own camera settings and
 * CADCOLOR's settings in force for it into a draft */
enum studio_choice { SC_STAR, SC_EDIT, SC_COPY, SC_MIX, SC_RENAME, SC_DELETE, SC_NEW, SC_CAPTURE, SC_COUNT };
enum studio_tool { ST_SAT=EP_COUNT, ST_TONE, ST_CONTRAST, ST_WB, ST_TOOLS };
struct studio_style {
    enum studio_page page;
    int starred, letter, tool;
    int is_copy;       /* the highlighted look is a saved copy: INFO manages it */
    int choice;        /* ST_MANAGE: the row under the cursor, of choices[0..nchoices-1] (enum studio_choice) */
    int choices[SC_COUNT], nchoices;
    int editing;       /* ST_EDITOR: the saved copy (0-based) OK replaces; -1 a new copy (OK names it) */
    int mix_a, mix_b, mix_share;   /* ST_MIX_PICK / ST_MIX: library indices and B's share 0..100 % */
    char mix_text[3][40];          /* ST_MIX: the result's settings in short */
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
};
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *view,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *style,const struct edit *edit);
#endif
