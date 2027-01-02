/* The picture mode screen's events on E148 1.100 (drv.c, event OMK_EV_PM_KEY): the firmware's event numbers as the
 * screen's action 0x60ed5c18 gets them, to OMKit's keys. Traced at the action's entry in OM-Emu on stock firmware (the
 * Caduceus project, omkit/emu); the same numbers its legacy line hooked there. A press comes as an even number, its
 * release as the next odd one; only OK and MENU have a meaning for their release. The dials give their steps in a1:
 * the emulator's "main" (front) dial is 0x9032, a turn to + gives -1; "sub" (rear) is 0x9031, a turn to - gives +1.
 * Plain C, also run by the host tests (tests/host/test_pmkey.c) */
#ifndef PMKEY_H
#define PMKEY_H

#include "omk_types.h"
#include "caddrv.h"

#define PMK_ACTION 0x60ed5c18               /* the action; its pointer is at 0x61234410 (state 0x418) */
#define PMK_ITEM_NOW 2148                   /* the screen's item under the cursor (111 the strip; pictprof.c ID_ITEM_NOW) */
#define PMK_FRONT 0x9032
#define PMK_REAR 0x9031
#define PMK_PLAY 0x9010                     /* the Play button; OM-Emu, traced at the action */
#define PMK_PLAY_UP 0x9011                  /* ... sent in Play alone: pmkey.c play_deliver */
#define PMK_PLAY_CODE 0x87                  /* the button for the firmware's key state (cad_key_up) */
#define PMK_TIMEOUT 0x972b                  /* the screen's inactivity timer (event 500) fired: d1 1. OM-Emu, traced at the action */

static const struct {
    u16 code, key;
} pmk_keys[] = {
    {0x900c, OMK_KEY_OK}, {0x900d, OMK_KEY_OK_UP}, {0xf802, OMK_KEY_OK_HOLD}, {0x900e, OMK_KEY_MENU},
    {0x900f, OMK_KEY_MENU_UP}, {0x9014, OMK_KEY_INFO}, {0x9008, OMK_KEY_LEFT}, {0x900a, OMK_KEY_RIGHT},
    {0x9004, OMK_KEY_UP}, {0x9006, OMK_KEY_DOWN}, {PMK_FRONT, OMK_KEY_DIAL_FRONT}, {PMK_REAR, OMK_KEY_DIAL_REAR},
    {0x9016, OMK_KEY_DELETE}, {0x9017, OMK_KEY_DELETE_UP},   /* API 44; research OM5II-PICTURE-MODE-SCREEN.md */
    {PMK_PLAY, OMK_KEY_PLAY}, {PMK_PLAY_UP, OMK_KEY_PLAY_UP},
    {0x9012, OMK_KEY_REC},                  /* state 0x418 gives it to the action as it does every key but Delete */
};

/* "s1_api" (the firmware's 0x60323a64) comes with a half-press, but not only then: 26 callers, most of them the shooting
 * states' own preparations (static), and on a camera it came with the shutter not touched (log of 2026-12-22). Does it end
 * a visit? Yes when the picture mode screen is gone, or the shutter is held (keys: x->ui_state's, bit 1 set while it is
 * not; rc < 0 - not readable: taken as held). Else no: 0 */
#define PMK_KEYS_S1_UP 0x02

static inline int pmk_s1_leaves(int screen_up, int rc, u32 keys)
{
    return !screen_up || rc < 0 || !(keys & PMK_KEYS_S1_UP);
}

static inline u32 pmk_key(u32 code)
{
    u32 i;

    for (i = 0; i < sizeof(pmk_keys) / sizeof(pmk_keys[0]); i++)
        if (pmk_keys[i].code == (code & 0xffff))
            return pmk_keys[i].key;
    return OMK_KEY_OTHER;
}

/* Color Profile values a module may write while the user presses OK on the picture mode screen (API 25, prof_write):
 * the stock settings the camera's own Color Profile editor writes, with the ranges of their stock descriptors (table
 * 0x6050dad4, static): Sharpness 904..906 and Contrast 908..910 -2..2, the 12 saturations of profiles 1..3 928..963
 * -5..5, Highlights / Midtones / Shadows 976..984 -7..7. Shading 912..914 has no stock descriptor: not writable. */
#define PMK_WRITE_MAX 32

/* Monochrome Profiles 1..3 (API 32): the stock settings the camera's own refresh copies into the shooting cells for
 * picture mode 111 = 57 + p (E148 caller 0x602e082f; the sidebar's row resolver 0x60e3ccba and its tables at
 * 0x6119ff50.. give the same ids), with their stock descriptors' values (table 0x6050dad4, static):
 * Sharpness 990..992 and Contrast 994..996 -2..2, Film Grain 999..1001 0..3 (Off, Low, Standard, High), Toning
 * 1003..1005 0..4, Color Filter 1007..1009 0..8 (the descriptor's list 5, 0, 1, 2, 3, 6, 7, 8, 4), its level
 * 1012..1014 0..3, Shading 1017..1019 -5..5, Highlights / Midtones / Shadows 1021..1029 -7..7 (three per profile) */
#define PMK_MONO_SHARP 990
#define PMK_MONO_CONTRAST 994
#define PMK_MONO_GRAIN 999
#define PMK_MONO_TONING 1003
#define PMK_MONO_FILTER 1007
#define PMK_MONO_LEVEL 1012
#define PMK_MONO_SHADING 1017
#define PMK_MONO_TONE 1021

/* lo..hi of the Monochrome Profile setting `cell`; 0 - not one */
static inline int pmk_mono_range(u32 cell, s32 *lo, s32 *hi)
{
    static const struct { u16 first, last; s16 lo, hi; } mono[] = {
        {PMK_MONO_SHARP, PMK_MONO_SHARP + 2, -2, 2}, {PMK_MONO_CONTRAST, PMK_MONO_CONTRAST + 2, -2, 2},
        {PMK_MONO_GRAIN, PMK_MONO_GRAIN + 2, 0, 3}, {PMK_MONO_TONING, PMK_MONO_TONING + 2, 0, 4},
        {PMK_MONO_FILTER, PMK_MONO_FILTER + 2, 0, 8}, {PMK_MONO_LEVEL, PMK_MONO_LEVEL + 2, 0, 3},
        {PMK_MONO_SHADING, PMK_MONO_SHADING + 2, -5, 5}, {PMK_MONO_TONE, PMK_MONO_TONE + 8, -7, 7}};
    u32 i;

    for (i = 0; i < sizeof(mono) / sizeof(mono[0]); i++)
        if (cell >= mono[i].first && cell <= mono[i].last) {
            *lo = mono[i].lo;
            *hi = mono[i].hi;
            return 1;
        }
    return 0;
}

/* White balance (API 26), the stock descriptors again: the WB mode 1578 (its 13 values), the Kelvin of the custom WB 1632
 * (its 56 values), the A-B shift 1580..1592 and G-M shift 1593..1605 of each WB mode, -7..7 */
static const u16 pmk_wb_modes[] = {0, 6, 8, 7, 1, 3, 18, 17, 13, 14, 15, 16, 9};
static const u16 pmk_kelvin[] = {
    2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800, 2900, 3000,
    3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000, 5200, 5400, 5600, 5800,
    6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800, 10000, 11000, 12000, 13000, 14000};
#define PMK_WB_MODE 1578
#define PMK_WB_KELVIN 1632
#define PMK_WB_AB 1580                      /* + the mode's place in the shifts' order: the firmware's table 0x6123536c */
#define PMK_WB_GM 1593                      /* (Auto -> 1580, 18 -> 1581, 3, 1, 6, 17, 7, 8, 13, 14, 15, 16, 9 -> 1592) */

static inline int pmk_in(const u16 *list, u32 n, s32 v)
{
    u32 i;

    for (i = 0; i < n; i++)
        if ((s32)list[i] == v)
            return 1;
    return 0;
}

/* API 49: the stock picture modes' own settings (E148 1.1). The picture mode builder's handler of each mode reads them
 * (dispatcher 0x602e010d, jump table 0x60499718; static) and the wrapper 0x602e082f writes what it read into the
 * effective settings the shot and live view use (8 contrast, 7 sharpness, 59 saturation, 105 gradation, 306 the
 * i-Enhance effect, 130 / 131 filter and toning, 867 the ART effect). Values from their stock descriptors (table
 * 0x6050dad4): Contrast / Sharpness / Saturation -2..2 - i-Enhance 295..297, Vivid 117..119, Natural 120..122, Muted
 * 123..125, Portrait 181..183, Monotone 126 / 127 (contrast, sharpness); Gradation 310..315 (i-Enhance, Vivid, Natural,
 * Muted, Portrait, Monotone), a group of the level and its Auto flag read and written as 0 Low Key, 1 Normal, 2 High Key,
 * 3 Auto; the i-Enhance effect 298 -1..1 (Low, Standard, High); Monotone's filter 128 and toning 129 0..4, and those
 * of Grainy Film I / II (460 / 462, 882 / 884) and Dramatic Tone I / II (461 / 463, 883 / 885). The ART effect of each
 * ART filter and variant, as a set of the converter's codes (0x6042394c: 1 Soft Focus, 2 Pin Hole, 3 Frame, 4 White Edge,
 * 5 Star Light, 6 / 7 Blur, 8 / 9 Shade) */
static const struct { u16 first, last; s16 lo, hi; u16 set; } pmk_stock[] = {
    {117, 125, -2, 2, 0}, {126, 127, -2, 2, 0}, {181, 183, -2, 2, 0}, {295, 297, -2, 2, 0},
    {310, 315, 0, 3, 0}, {298, 298, -1, 1, 0}, {128, 129, 0, 4, 0}, {460, 463, 0, 4, 0}, {882, 885, 0, 4, 0},
    {369, 369, 0, 9, 0xff}, {868, 868, 0, 9, 0xff},             /* Pop Art I, II */
    {373, 373, 0, 9, 0x31},                                       /* Soft Focus */
    {374, 374, 0, 9, 0xdf}, {869, 869, 0, 9, 0xdf},             /* Pale & Light Color I, II */
    {377, 377, 0, 9, 0xc9},                                       /* Light Tone */
    {370, 370, 0, 9, 0x1d}, {870, 870, 0, 9, 0x1d},             /* Grainy Film I, II */
    {371, 371, 0, 9, 0x09}, {871, 872, 0, 9, 0x09},             /* Pin Hole I, II, III */
    {378, 378, 0, 9, 0x09}, {873, 873, 0, 9, 0x09},             /* Diorama I, II */
    {375, 375, 0, 9, 0xdd}, {874, 874, 0, 9, 0xdd},             /* Cross Process I, II */
    {376, 376, 0, 9, 0xdf},                                       /* Gentle Sepia */
    {372, 372, 0, 9, 0xfd}, {875, 875, 0, 9, 0xfd},             /* Dramatic Tone I, II */
    {379, 379, 0, 9, 0x3f}, {876, 876, 0, 9, 0x3f},             /* Key Line I, II */
    {466, 466, 0, 9, 0x1f}, {877, 877, 0, 9, 0x1f},             /* Watercolor I, II */
    {659, 659, 0, 9, 0x3ff}, {878, 879, 0, 9, 0x3ff},           /* Vintage I, II, III */
    {661, 661, 0, 9, 0xff}, {880, 881, 0, 9, 0xff},             /* Partial Color I, II, III */
    {1461, 1462, 0, 9, 0x3ff}, {1475, 1475, 0, 9, 0x3ff},       /* Bleach Bypass I, II; Instant Film */
};

/* 1 - `cell` is a stock mode's own setting (API 49); with v, also 1 only if v is one of its values */
static inline int pmk_stock_cell(u32 cell, const s32 *v)
{
    u32 i;

    for (i = 0; i < sizeof(pmk_stock) / sizeof(pmk_stock[0]); i++)
        if (cell >= pmk_stock[i].first && cell <= pmk_stock[i].last) {
            if (!v)
                return 1;
            if (*v < pmk_stock[i].lo || *v > pmk_stock[i].hi)
                return 0;
            return !pmk_stock[i].set || (pmk_stock[i].set >> *v & 1);
        }
    return 0;
}

/* 1 - the cell is one prof_read / prof_write know (any value) */
static inline int pmk_cell_known(u32 cell)
{
    s32 lo, hi;

    return pmk_stock_cell(cell, 0) || pmk_mono_range(cell, &lo, &hi) || (cell >= 904 && cell <= 906) || (cell >= 908 && cell <= 910) || (cell >= 928 && cell <= 963) ||
           (cell >= 976 && cell <= 984) || cell == PMK_WB_MODE || cell == PMK_WB_KELVIN ||
           (cell >= PMK_WB_AB && cell <= PMK_WB_GM + 12);
}

static inline int pmk_cell_ok(u32 cell, s32 v)
{
    s32 lim, lo;

    if (cell == PMK_WB_MODE)
        return pmk_in(pmk_wb_modes, sizeof(pmk_wb_modes) / sizeof(pmk_wb_modes[0]), v);
    if (cell == PMK_WB_KELVIN)
        return pmk_in(pmk_kelvin, sizeof(pmk_kelvin) / sizeof(pmk_kelvin[0]), v);
    if (pmk_mono_range(cell, &lo, &lim))
        return v >= lo && v <= lim;
    if (pmk_stock_cell(cell, 0))
        return pmk_stock_cell(cell, &v);
    if ((cell >= 904 && cell <= 906) || (cell >= 908 && cell <= 910))
        lim = 2;
    else if (cell >= 928 && cell <= 963)
        lim = 5;
    else if ((cell >= 976 && cell <= 984) || (cell >= PMK_WB_AB && cell <= PMK_WB_GM + 12))
        lim = 7;
    else
        return 0;
    return v >= -lim && v <= lim;
}

/* 0 - every pair may be written; -1 - none may (no pairs, too many, or one cell or value outside the list) */
static inline int pmk_cells_ok(const u16 *cells, const s16 *values, u32 n)
{
    u32 i;

    if (!cells || !values || !n || n > PMK_WRITE_MAX)
        return -1;
    for (i = 0; i < n; i++)
        if (!pmk_cell_ok(cells[i], values[i]))
            return -1;
    return 0;
}

/* 1 - one of the pairs is a stock mode's own setting: the picture mode is rebuilt after the write (API 49) */
static inline int pmk_cells_stock(const u16 *cells, u32 n)
{
    u32 i;

    for (i = 0; i < n; i++)
        if (pmk_stock_cell(cells[i], 0))
            return 1;
    return 0;
}

#endif
