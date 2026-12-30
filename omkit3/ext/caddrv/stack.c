/* Focus stacking with autofocus lenses that are not on the camera's list (D250; research/OM5II-FOCUS-STACKING-LENSES-2026-12-30.md).
 * The camera's rule, 0x606d550e: the lens is not one of those left out (0x60219fdf: none mounted, the manual focus clutch, lenses that
 * cannot autofocus to a position) and its flag for the breathing table is 1 (0x60223174). Everything that asks, the menus and the
 * switch, goes through this one routine. Here only its second answer no longer counts: the branch on it becomes two NOPs, the
 * branch on the first stays. The flag itself is not touched: the still's own code reads it before the table, and a lens
 * without a table gets no breathing correction there, a scale of exactly 1 (0x60424435).
 * The menus read the answer from setting 1355, which the camera writes anew whenever shooting starts (power-on, a menu or Play left,
 * another lens). When that ran before this file was in, the first menu would still show the camera's own answer: once, in the GUI
 * task, the setting is written as the camera writes it (0x60d0716d).
 * [CADDRV] focus_stack = off: the camera's own rule */
#include "cad.h"
#include "stack.h"

#define ID_STACK_LENS 1355                  /* MODE_FOCUS_STACKING_ENABLED_LENS */

static int in;                              /* the word is claimed */

int cad_stack_reserve(void)
{
    if (!api->cfg_bool(self, "focus_stack", 1)) {
        LOG(OMK_LOG_INFO, "focus stacking: the camera's own list of lenses (focus_stack = off)");
        return 0;
    }
    if (x->hook_word(cad_claim, STACK_WORD, STACK_STOCK, STACK_ANY))
        return 1;
    in = 1;
    return 0;
}

/* The GUI task, at the UI's reads of the picture mode ("om5m2.ui_read"); the first one after the claim is in does it all. A lens
 * that is not known yet has the camera's own write to come, by the new rule */
void cad_stack_gui(void)
{
    if (!in || !cad_ready || x->cpu() != 0 || !cad_ui_object_ok())
        return;
    in = 0;
    if (cad_setting_read(ID_STACK_LENS) || !cad_stack_rule())
        return;
    cad_ui_call_write(ID_STACK_LENS, 1);
    LOG(OMK_LOG_INFO, "focus stacking: open to the lens on the camera");
}
