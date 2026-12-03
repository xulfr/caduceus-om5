/* Caduceus for OM-5 Mark II (E148 1.1): the flashed base's own data, besides the loader (loader.s) and the settings
 * schema edits (patch.json data_edits: color_profiles.py, the 2228 and 1710 lists, nd_step_selector).
 * NOT tested on a camera; exercised in OM-Emu only.
 *
 * Sharpness -5..+2 on Color Profiles (roadmap phase 4, as the OM-3 v0.22's Sharp). The stills read sharpness through
 * key 0x8119 (0x6034138d), which gives the profile's own value (904 + p -> effective 7, OM-Emu); the detail block's
 * gain index is sharpness + 5 clamped to 0..10, and -5 gives gain 0, off (FUN_603e39a6,
 * research/OM5II-SHARPNESS-COLORMIX-TRACE-2026-11-28.md). Only the range is new: the descriptors of 904..906 (stock
 * list 0x6050ccf4, -2..+2) take this list. A stored -3..-5 must stay valid with no card, so this is part of the
 * settings schema and stays flashed (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §3.4). Until dev14 in hsl.s. */
.section .base_data,"a"
.balign 2
.global sharp_values
sharp_values:
 .hword -5, -4, -3, -2, -1, 0, 1, 2
.section .sharp_d1,"a"
 .long sharp_values
 .long 0
 .hword 16
.section .sharp_d2,"a"
 .long sharp_values
 .long 0
 .hword 16
.section .sharp_d3,"a"
 .long sharp_values
 .long 0
 .hword 16
