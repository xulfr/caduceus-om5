#ifndef STUDIOUI_H
#define STUDIOUI_H
#include "shelfui.h"
#include "editui.h"
#include "looks.h"
enum studio_page { ST_LIBRARY, ST_EDITOR, ST_NAME };
enum studio_tool { ST_SAT=EP_COUNT, ST_TONE, ST_CONTRAST, ST_WB, ST_TOOLS };
struct studio_style {
    enum studio_page page;
    int starred, letter, tool;
    look_t draft;
    const char *message, *draft_name;
};
u32 studio_frame(u8 *buf,u32 cap,const struct shelf *view,const char names[][SHELF_NAME+1],
                 const char *applied,const struct studio_style *style,const struct edit *edit);
#endif
