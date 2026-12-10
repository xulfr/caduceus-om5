/* CADCOLOR's full-screen frames (core API 30): a 256 x 256 CANI drawing (the shelf, an editor page) laid onto the whole
 * screen, until Codex's own 720 x 480 layouts (docs/CODEX-FULLSCREEN-HANDOFF.md): an opaque background over the screen,
 * then the drawing scaled 15/8 (256 -> 480 px high) and centred (x 120..600, inside the 640 x 480 surface of the EVF and
 * HDMI outputs too). Plain C, also built on the host (tests/test_editui.c) */
#ifndef FULLSCREEN_H
#define FULLSCREEN_H

#include "omk_types.h"

#define FULL_BACK 0x141614ffu               /* the background's RGBA */
#define FULL_EXTRA 40                       /* the background record's bytes */

/* The drawing of n bytes in buf (cap bytes) made a 720 x 480 one in place: its new size; 0 - not a 256 x 256 drawing or
 * no room */
u32 full_frame(u8 *buf, u32 n, u32 cap);

#endif
