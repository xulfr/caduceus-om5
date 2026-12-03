/* Caduceus for OM-5 Mark II (E148 1.1): GPU probe g1, the flashed half.
 * NOT tested on a camera; the GUI half is exercised in OM-Emu, which does not run the camera's second CPU.
 *
 * The colour wheel drawn by the camera's graphics engine, as OMKit (necrostaz/omkit) does it on this firmware: the
 * GUI is made to order the Color Creator drawing for our colour page, and the Color Creator renderer's entry on CPU 1
 * draws our wheel instead of the ring (research/OM5II-GPU-PROBE-G1-2026-11-29.md). Unlike OMKit, every hook here is
 * static in flash; nothing is written into the loaded image at run time.
 *
 * On whenever CADUCEUS.BIN is loaded, unless OM5MOD\GPU.TXT says 0 (dev14; until dev13 it needed GPU.TXT): off, the
 * card block never writes the shared block's magic, gpu_item writes nothing, the GUI never orders the drawing, and
 * gv_c3d always runs the native code. Without the card block the same.
 *
 * The shared block (gpu_sh, layout.ld) is in the free DRAM gap past the card block's 64 KiB, used through the
 * uncached view only: CPU 1 must not see a stale cache line. Its words: cardblock/gpu.s. */
GPU_MAGIC = 0x31555047          /* "GPU1": written by the card block (gpu_init) last, cleared at every power-on */
SH_MODE = 4                     /* byte offsets of the shared words used here */
SH_ENTRY = 8
CB_GPU_ITEM = 72                /* card block entries (cardblock/gfx.s cb_entries) */
CB_GPU_INIT = 76
CB_GPU_TONE = 80
CB_GPU_MODE = 96                /* dev13: the mode row (cardblock/gpu.s gpu_mode) */
CB_STATE = 17                   /* boot.s: P+17, CADUCEUS.BIN 1 = loaded */

/* Item 5374 (the colour editor, our colour wheel page) in the Picture Mode screen's item handler table
 * 0x611b79a8 ({item - 6, branch} x 32): its branch word, stock the stub 0x60e49e31. */
.section .item_vivid_ptr,"a"
 .long gv_item
/* Item 5375 (the tone editor: the tone, RGB curves, Color Mix and WB rows): its branch word, stock the stub
 * 0x60e49e43. */
.section .item_tone_ptr,"a"
 .long gv_tone
/* Item 5029 (Color Creator): its branch word, stock the stub 0x60e49e1f. */
.section .item_cc_ptr,"a"
 .long gv_cc
/* The Color Creator renderer's entry 0x60ccf4f7 (task C3D_MAIN, CPU 1): mov a0,a2; mov 0x60f580a8,a1 (7 bytes),
 * replaced by a jump; the two bytes after it are never run. */
.section .c3d_hook,"ax"
 jmp gv_c3d
 .fill 2,1,0xcb

/* Item 111 (the Picture Mode row, the mode strip): its branch word, stock the stub 0x60e49e05 (dev13). */
.section .item_mode_ptr,"a"
 .long gv_mode

/* Section 5: reached before arming too (the GUI runs these items and CPU 1 the renderer whenever the user asks). */
.section .ext5,"ax"
/* Jumped to by the item dispatcher's jmp (a1) at 0x60e49e03, a3 = the panel. As the stub: OM's handler, then the
 * card block's gpu_item (a0 = the panel), which publishes the wheel and writes the panel's background, then the
 * dispatcher's end. Before arming, or without the block, cb_find gives 0: the stub exactly. */
gv_item:
 mov a3,a0
 mov a0,a1
 call item_vivid_fw,[d2,d3,a2,a3],68
 mov CB_GPU_ITEM,d1
gv_tail:                         /* d1 = the block's entry (also gv_tone) */
 call cb_find,[],12
 cmp 0,a1
 beq gi_back
 mov a3,a0
 calls (a1)
gi_back:
 jmp item_back

/* Item 5029: our mode off, so the Color Creator item keeps its own ring; then its stub. */
gv_cc:
 clr d0
 mov d0,(gpu_sh_u + SH_MODE)
 jmp item_cc_stub

/* CPU 1, entered by the jump at 0x60ccf4f7 (a0 = the order's data; the caller's call ...,[d2,d3,a2,a3],212 saved
 * d2..a3; d0, d1 and a1 are written there before they are read). Reads one word through the uncached view; without
 * the magic, the two displaced instructions and back. With it, the card block's gw_draw (GCC code: a0..d1 not kept,
 * d2..a3 kept): 1 = drawn and swapped, return as the renderer does; 0 = the native code. */
gv_c3d:
 mov (gpu_sh_u),d0
 cmp GPU_MAGIC,d0
 bne gc_native
 mov (gpu_sh_u + SH_ENTRY),a1
 mov a0,a2
 add -32,sp
 calls (a1)
 add 32,sp
 mov a2,a0
 cmp 0,d0
 beq gc_native
 ret [d2,d3,a2,a3],212
gc_native:
 mov a0,a2
 mov 0x60f580a8,a1
 jmp c3d_back

/* boot.s cb_load jumps here once the block is accepted, in its frame (call cb_load,[d2,d3,a2,a3],24; a2 = P): its
 * last store (CB_STATE = 1, loaded), the block's gpu_init (the switch file, the shared block), then cb_load's
 * return. */
.global gv_init
gv_init:
 mov 1,d0
 movbu d0,(CB_STATE,a2)
 mov CB_GPU_INIT,d1
 call cb_find,[],12
 cmp 0,a1
 beq gv_init_out
 calls (a1)
gv_init_out:
 ret [d2,d3,a2,a3],24

/* Section 7 (dev13, the room the trash button's hook left), reached before arming too. Jumped to by the item
 * dispatcher's jmp (a1) at 0x60e49e03 for the mode row, a3 = the panel: as the stub 0x60e49e05 (its byte store into
 * the dispatcher's object, OM's handler), then the card block's gpu_mode through gv_item's tail (the film roll on the
 * GPU, and the Color Creator background kept on), then the dispatcher's end. Before arming, or without the block,
 * cb_find gives 0: the stub exactly. */
.section .ext7,"ax"
gv_mode:
 mov (8,sp),a0
 mov 1,d0
 movbu d0,(244,a0)
 mov a3,a0
 mov a0,a1
 call item_mode_fw,[d2,d3,a2,a3],88
 mov CB_GPU_MODE,d1
 jmp gv_tail

/* Section 2's last 20 bytes, after the WB gate (wb.ld keeps it out): item 5375 as its stub (OM's handler), then the
 * card block's gpu_tone through gv_item's tail. Before arming, or without the block: the stub exactly. */
.section .ext2d,"ax"
gv_tone:
 mov a3,a0
 mov a0,a1
 call item_tone_fw,[],4
 mov CB_GPU_TONE,d1
 jmp gv_tail
