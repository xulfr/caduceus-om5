/* CADDRV: the stills' ISO for a module (service version 8, D232). The value is written as the camera's own ISO dial writes it:
 * through the UI settings object's method (core's wrapper in front of it), in the GUI task - its observers redraw the screen
 * in the caller's task, so it is never done from the core task. Asked for from the core task, done at the GUI's next
 * read of the picture mode (every 200 ms on the shooting screen, OM-Emu) or, under a visit, at the screen's timer */
#include "cad.h"

#define ID_ISO 1701                         /* the stills' own; a movie's is 1702; the one in use, 6, follows by itself */

static struct {
    volatile int value;                     /* asked for, -1 nothing */
    u32 custom;                             /* in this custom mode only (cad_pm_custom), 0 none */
} ask = {-1, 0};

/* The camera's own list: Auto, L64, L100, then 200 to 25600 in thirds of a stop (256 a stop, ISO 100 is 1280) */
int cad_iso_listed(int v)
{
    int i;

    if (v == 0 || v == 1109 || v == 1280)
        return 1;
    for (i = 6; i <= 27; i++)
        if (v == 1024 + 256 * i / 3)
            return 1;
    return 0;
}

static int iso_now(void)
{
    return cad_still_iso_now() ? (int)(cad_setting_read(ID_ISO) & 0xffff) : -1;
}

int cad_iso_get(void)
{
    int now = iso_now(), v = ask.value;

    return now >= 0 && v >= 0 && ask.custom == cad_pm_custom() ? v : now;   /* one on its way counts as there */
}

int cad_iso_set(omk_mod *m, u32 custom, int value)
{
    if (!m || (value != -1 && !cad_iso_listed(value)))
        return -1;
    if (x->cpu() != 0)
        return -2;
    ask.value = -1;                         /* the GUI task goes before this one: never the old value for the new mode */
    __asm__ volatile("" ::: "memory");
    ask.custom = custom;
    __asm__ volatile("" ::: "memory");
    ask.value = value;
    return 0;
}

/* GUI task, CPU 0 */
void cad_iso_gui(void)
{
    int v = ask.value, was;

    if (v < 0 || x->cpu() != 0)
        return;
    if (cad_pm_custom() != ask.custom) {    /* the dial went on: the module asks again for the mode there now */
        ask.value = -1;
        return;
    }
    was = iso_now();
    if (was < 0)                            /* a movie or an automatic mode: once the stills' are back */
        return;
    ask.value = -1;                         /* first: the write reads the picture mode in turn */
    if (was == v)
        return;
    if (cad_ui_write_value(ID_ISO, (u32)v))
        LOG(OMK_LOG_WARN, "iso: the camera's settings are not as expected: ISO left alone");
    else
        LOG(OMK_LOG_INFO, "iso: %d -> %d", was, iso_now());
}
