/* Caduceus for OM-5 Mark II (E148 1.1): arm in the background after start-up.
 * NOT tested on a camera; exercised in OM-Emu only.
 *
 * Since the card-only loader (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md, owner's decisions of 2026-12-03) this
 * file is card code: the flashed loader (loader.s) owns FastEndCb's hook and the task, reads OM5MOD\CADUCEUS.BIN and
 * calls the two entries below, as dev1..dev14's flashed bg_task ran the same steps:
 *
 *  1. FastEndCb (0x601b1362), once per power-on about 1.2 s in, after the live view, creates the loader's task
 *     (OMKit's loader site, camera-run there; see research/OM5II-BACKGROUND-ARM-2026-11-27.md).
 *  2. The task waits until every section is initialised (loaded_bits, the finaliser's word 0xa26e2694, not the
 *     submission word +4) and a medium is mounted, and accepts the card file whole.
 *  3. card_init, before any hook is written: allocates the state block P (hsl.s arm_alloc: memory only, no setting
 *     is written) and marks the start-up refresh as pending. If the HLS event manager is not set up within 10 s it
 *     arms nothing; the half-press arms then, as before. There is no OK-held bypass any more (owner): recovery is
 *     removing the card.
 *  4. The loader writes the hooks and UI words, then card_start: links the extra setting descriptors and reads
 *     LOOKS.BIN (films.s fl_entry: RAM structures and a file read; no setting is written), then publishes the card
 *     block's entry table (cb_load) and runs its gpu_init.
 *  5. The profile refresh (hsl.s arm_refresh) writes settings, the work that froze OM-3 builds at power-on, so it
 *     stays with the user: it runs at the first half-press (hp_entry), in the HLS_EVENT task, as before.
 *
 * Frames follow the firmware's: `call f,[regs],N` writes the return address at the caller's (0,sp), so a function
 * that calls keeps (0..3,sp) free. */
ST_PEND  = 16                   /* P+16: 1 = armed in the background, the start-up refresh not yet run */
CB_STATE = 17                   /* P+17: the card block 0 not published, 1 published */
ST_WBPM  = 18                   /* P+18: cardblock/wbrow.s, 1 while the WB grid editor runs from Picture Mode */
CB_TAB   = 20                   /* P+20: the block's entry table (cardblock/gfx.s cb_entries), 0 = none */

/* The loader's entries (the card file's header: init, start), entered by calls in the loader's task (CPU 0,
 * priority 66). card_init returns d0 = 0: go on (the loader refuses the card on anything else). */
.section .card_entry,"ax"
.global card_init
card_init:
 movm [d2,d3,a2,a3],(sp)
 add -8,sp                       /* (0..3,sp): the return slot of every call below */
 clr d0                          /* gpu.s: no GPU drawing until this power-on's card block says so (a word in */
 mov d0,(gpu_sh_u)               /* free DRAM, uncached; it may hold the last power-on's magic) */
 mov 100,d2                      /* the HLS event manager holds the handle word: */
ci_hls:                          /* wait until it is set up, as arm_gate checks */
 movhu (hls_tid),d1
 cmp 0,d1
 beq ci_hls_wait
 btst 0x8000,d1
 beq ci_arm
ci_hls_wait:
 mov 100,d0
 call dly_tsk,[d2],8
 add -1,d2
 bne ci_hls
 bra ci_out                      /* not armed: the half-press arms, as before */
ci_arm:
 call st_ptr,[],8
 cmp 0,a0
 bne ci_out
 call arm_alloc,[d2,d3,a2,a3],36
 call st_ptr,[],8
 cmp 0,a0
 beq ci_out
 mov 1,d0
 movbu d0,(ST_PEND,a0)
ci_out:
 clr d0
 ret [d2,d3,a2,a3],24

/* Every hook written. Armed in the background: the looks and the card block now (dev14's bg_task after the medium);
 * not armed: the first half-press does both (hp_entry). */
.global card_start
card_start:
 movm [d2,d3,a2,a3],(sp)
 add -8,sp
 call st_ptr,[],8
 cmp 0,a0
 beq cs_out
 calls fl_entry                  /* descriptors, then LOOKS.BIN once per power-on */
 call cb_load,[d2,d3,a2,a3],24   /* then the card block */
cs_out:
 ret [d2,d3,a2,a3],24

/* ---- Armed only (every section initialised): section 10's tail, so section 2 keeps
 * its room for code that runs before arming. */
.section .ext10,"ax"
/* hsl.s arm_ext: the half-press extension (entered by calls, every
 * half-press once armed). Run the start-up refresh the background arm left
 * pending, then the films' entry as before. */
.global hp_entry
hp_entry:
 movm [d2,d3,a2,a3],(sp)
 add -8,sp
 call st_ptr,[],8
 cmp 0,a0
 beq hp_films
 movbu (ST_PEND,a0),d0
 cmp 0,d0
 beq hp_films
 clr d0
 movbu d0,(ST_PEND,a0)
 call arm_refresh,[d2,d3],16
hp_films:
 calls fl_entry
 call cb_load,[d2,d3,a2,a3],24   /* no-op once tried */
 ret [d2,d3,a2,a3],24

/* Publish the card block's entry table once per power-on (armed): CB_TAB, then gpu.s gv_init (CB_STATE = 1 and the
 * block's gpu_init). Until dev14 this read the block from the card; it is now part of the card file, which the
 * loader has accepted whole. call cb_load,[d2,d3,a2,a3],24 */
cb_load:
 call st_ptr,[],8
 cmp 0,a0
 beq cl_out
 mov a0,a2
 movbu (CB_STATE,a2),d0
 cmp 0,d0
 bne cl_out
 mov cb_entries,a0
 mov a0,(CB_TAB,a2)
 jmp gv_init                     /* gpu.s: CB_STATE = 1 (loaded), the block's gpu_init, this function's return */
cl_out:
 ret [d2,d3,a2,a3],24

/* hsl.s's graphics stubs: d1 = entry offset -> a1 = the block's entry, or 0
 * when no block is loaded or before arming. Keeps a0 and d0. In section 2:
 * pre-arm stubs (ui_read's rd_get, view_upd, the tone INFO) call it.
 * call cb_find,[],12 */
.section .ext2b,"ax"
.global cb_find
cb_find:
 mov a0,(8,sp)
 call st_ptr,[],8
 cmp 0,a0
 beq cf_none
 mov (CB_TAB,a0),a1
 cmp 0,a1
 beq cf_none
 add d1,a1
 mov (a1),a1
 bra cf_out
cf_none:
 mov 0,a1
cf_out:
 mov (8,sp),a0
 ret [],12

