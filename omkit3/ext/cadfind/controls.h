/* The subject in the camera's own controls (controls.c), between it and main.c */
#ifndef CONTROLS_H
#define CONTROLS_H

#include "omk_ext.h"
#include "omk_engine.h"
#include "model.h"

/* main.c's: the detector chosen (0 off) and the last one that was not off, both 1.. */
u32 find_choice(void);
u32 find_last(void);
void find_choose(u32 choice);
int find_works(void);                       /* 1 - a detector looks, and its frames are shown */
/* The subject selection button, in the order the camera's own Face Selection has them */
enum { SELECT_DOWN, SELECT_UP, SELECT_NEXT, SELECT_BACK, SELECT_END, SELECT_UPWARD, SELECT_DOWNWARD, SELECT_FREE };
void find_select(u32 what);
void find_select_key(u32 what);             /* the same, from the task of the keys' events */
int find_locked(void);
int find_on(void);                          /* 1 - a detector is chosen and nothing keeps it from looking: the sign is shown */

/* From ext_init, last. buttons: the button settings that had Subject Detection, and from bit 8 Subject Selection (controls_buttons, from the store). 0 in; -1
 * not (logged): the detector works as set in the INI file. panel: the Super Control Panel's cell too */
int controls_start(const omk_api *api, omk_mod *self, const omk_ext_api *x, const omk_engine *eng, const model_name *models,
                   u32 n, u32 buttons, int panel);
void controls_tick(u32 now);                /* the core task */
u32 controls_buttons(void);

#endif
