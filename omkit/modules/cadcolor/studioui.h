#ifndef STUDIOUI_H
#define STUDIOUI_H
#include "shelfui.h"
#include "editui.h"
#include "looks.h"
#include "mono.h"
enum studio_page { ST_LIBRARY, ST_EDITOR, ST_NAME, ST_MANAGE, ST_CONFIRM };
/* The Manage page's choices, for a saved copy (INFO on a copy in the library) */
enum studio_choice { SC_EDIT, SC_RENAME, SC_DELETE, SC_COUNT };
enum studio_tool { ST_SAT=EP_COUNT, ST_TONE, ST_CONTRAST, ST_WB, ST_TOOLS };
struct studio_style {
    enum studio_page page;
    int starred, letter, tool;
    int is_copy;       /* the highlighted look is a saved copy: INFO manages it */
    int choice;        /* ST_MANAGE: enum studio_choice */
    int renaming;      /* ST_NAME renames the highlighted copy instead of saving the draft */
    int applied_gone;  /* the applied look was deleted; its settings stay in force */
    look_t draft;
    const char *message, *draft_name;
    /* A Monochrome Profile's visit (mono.h): its editor rows instead of the colour instruments */
    int mono, mono_row;
    const struct mono_look *mono_draft;
    const char *summary;    /* the highlighted mono recipe's settings, under its name */
};
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *view,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *style,const struct edit *edit);
#endif
