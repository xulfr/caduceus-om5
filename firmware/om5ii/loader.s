/* Caduceus for OM-5 Mark II (E148 1.1): the flashed card loader and patch engine (card format 2).
 * NOT tested on a camera; exercised in OM-Emu only (tests/run_loader.py).
 * Design: research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §4 and the owner's decisions of 2026-12-03.
 *
 * FastEndCb (0x601b1362; OMKit's loader site, the dev1..dev14 site) only creates one low-priority task. The task:
 *  1. waits until every section is initialised (loaded_bits = 0x3ff, up to 30 s);
 *  2. reads the install marker: if the last power-on crashed between `init` and the end of `start`, it clears the
 *     marker and loads nothing this power-on (stock + base). No OK-held bypass (owner, 2026-12-03);
 *  3. waits up to 10 s for a mounted medium;
 *  4. does nothing while OM's update file C:\DCOLYMP\E1489999.BIN is on the card: OM's OK-held card updater needs
 *     that file, so the loader never runs alongside the updater, whether or not FastEndCb runs in the updater;
 *  5. reads C:\OM5MOD\CADUCEUS.BIN (at most 512 KiB) into LD_BUF through the uncached view and accepts it only whole:
 *     magic, format (ABI) 2, this base's id, lengths, body address, entry points, CRC-32 of everything after the
 *     CRC word, and every patch-table entry well formed, inside the main image, outside this loader, a hook entry
 *     inside one 16-byte line, and the image holding the entry's recorded stock bytes. Any failure: nothing is
 *     written, nothing of the card is run;
 *  6. sets the install marker and calls the card's `init` (cached view, CPU 0; it allocates the state block);
 *  7. drops this CPU's data-cache lines for the header and table (from here they are read through the cached view),
 *     copies the hook entries' sites into cached memory (LD_MAP_C, LD_SITE_C) before the lock, then, under the
 *     firmware lock (OMKit's drv_lock), once no other CPU-0 task's saved stack holds an address inside a hook site
 *     (tested against the cached copy: the camera showed 14 ms under the lock when this read the table uncached,
 *     research/OM5II-LOADER-LOCK-DIAGNOSIS-2026-12-03.md), checks every entry's stock bytes again and writes the table
 *     through the uncached alias: the data entries (then their data-cache lines are dropped, 0x608442e6), then the
 *     hooks, each hook's first byte last. The lock's last attempt is timed (LD_T0_U..LD_TRY_U, after f_unlock);
 *  8. calls the card's `start`, clears the install marker, ends.
 * The image is written once per power-on, only here, only at the table's addresses, only through 0xa... (owner,
 * 2026-12-03). LD_DIAG (uncached) holds the last step reached, for a debug read; nothing reads it.
 *
 * Frames follow the firmware's: `call f,[regs],N` writes the return address at the caller's (0,sp), so a function
 * that calls keeps (0..3,sp) free. */
LD_BUF_U  = 0xa3600000           /* the card file, uncached view (DRAM gap past resource record 0, OMKit's tested */
LD_BUF_C  = 0x63600000           /* 0xa3470000..0xa3780000); the body runs through the cached view */
LD_MAX    = 0x80000              /* 512 KiB; the GPU shared blocks stay at 0xa3710040 */
LD_MAGIC  = 0x42444143           /* 'CADB' */
LD_ABI    = 2
LD_HDR    = 64                   /* fixed header; the patch table follows it */
LD_MARK_U = 0xa377ff00           /* install marker: LD_MARK, ~LD_MARK (free gap, inside OMKit's tested range) */
LD_DIAG_U = 0xa377ff08           /* the last step reached (diagnostic only) */
LD_MARK   = 0x54534e49           /* 'INST' */
LD_UNC    = 0x40000000           /* cached address + this = the same memory past the data cache */
IMG_LO    = 0x60021020           /* the expanded main image */
IMG_HI    = 0x617e1020
KCB_PTR   = 0x8ff00004           /* CPU 0's kernel control block pointer (OMKit kernel.c) */
KCB_CPU0  = 0x60041cf4
/* The lock's last attempt, timed with OMKit's microsecond down-counter (drv_ticks: 0x3fffffff - (0x9890014c)), read
 * once after f_lock returns and once before f_unlock; stored after f_unlock with the attempts left (d2, from 250).
 * Held for (t0 - t1) & 0x3fffffff us. Diagnostic only (the probe base's words; a card body may log them). */
LD_TICKS  = 0x9890014c
LD_T0_U   = 0xa377ff20           /* the counter after f_lock (the last attempt) */
LD_T1_U   = 0xa377ff24           /* the counter before f_unlock */
LD_TRY_U  = 0xa377ff28           /* d2: attempts left of 250 */
/* The hook sites for ld_busy, in cached memory (the old card-block place 0xa3700000, free since the buffer moved; inside
 * OMKit's tested gap, below the GPU shared block at 0xa3710040), written by ld_sites before the lock:
 *  LD_MAP_C: one byte per 16-byte line, indexed by (address >> 4) & LD_MAP_MASK, non-zero for a line a site's busy
 *            range [start + 1, start + 15] touches (at most two lines; another line may share a byte: a false hit
 *            only walks the list);
 *  LD_END_C: the end of the list; LD_SITE_C: start + 1 of each hook entry, at most LD_SITES. */
LD_MAP_C  = 0x63700000
LD_MAP_MASK = 0x1fff             /* 8 KiB */
LD_MAP_WORDS = 0x800
LD_END_C  = 0x63702000
LD_SITE_C = 0x63702010
LD_SITES  = 512                  /* to 0x63702810 */
.ifdef LD_PROBE
/* The probe base only (firmware/om5ii-probe, a camera diagnostic; never a release): an entry with flag PR_DRY is
 * traversed and its new bytes read, but the image store is skipped. */
PR_DRY    = 0x80
.endif
LD_PRIO   = 66                   /* below every firmware service task (OMKit's OMK_LOAD) */
LD_STACK  = 0x800

/* Header fields (u32, little-endian) */
H_ABI = 4
H_BASE = 8
H_HLEN = 12                      /* header + table length: LD_HDR.., a multiple of 64 */
H_BLEN = 16                      /* body length */
H_CRC = 20                       /* CRC-32 (zlib) of the file from offset 24 to its end */
H_BODY = 24                      /* body address, cached view: LD_BUF_C + H_HLEN */
H_INIT = 28                      /* entry points (cached view, inside the body), entered by calls */
H_START = 32
H_COUNT = 36                     /* table entries; then 40: release string (16), 56: card build id, 60: 0 */
/* Table entry: u32 address (cached view), u16 length, u8 kind (0 data, 1 hook), u8 flags, stock[length],
 * new[length], padded to 4 bytes. */

/* FastEndCb's first two instructions (movm [a2],(sp); add -4,sp), replaced; the same 5 bytes as dev1..dev14. */
.section .bg_site,"ax"
 jmp ldr_hook

/* Reached at FastEndCb (sections 1, 8, 2, 3, 4 and 5 loaded): its arguments are in d0, d1, a0, a1 and its return
 * address in mdr / (sp). Keep them all, start the task, then run the two displaced instructions and go on. */
.section .ldr_hook,"ax"
ldr_hook:
 add -24,sp
 mov d0,(4,sp)
 mov d1,(8,sp)
 mov a0,(12,sp)
 mov a1,(16,sp)
 mov mdr,d0
 mov d0,(20,sp)
 call ldr_start,[],16
 mov (20,sp),d0
 mov d0,mdr
 mov (4,sp),d0
 mov (8,sp),d1
 mov (12,sp),a0
 mov (16,sp),a1
 add 24,sp
 movm [a2],(sp)
 add -4,sp
 jmp fastend_resume

/* acre_Task(start d0 = 2, d1 = 0, name a0, entry a1; (4,sp) priority, (8,sp) stack size from the kernel pool,
 * (12,sp) 0). call ldr_start,[],16. Tests start the task here (OM-Emu does not run FastEndCb). */
.global ldr_start
ldr_start:
 mov LD_PRIO,d0
 mov d0,(4,sp)
 mov LD_STACK,d0
 mov d0,(8,sp)
 clr d0
 mov d0,(12,sp)
 mov 2,d0
 clr d1
 mov ldr_name,a0
 mov ldr_task,a1
 call acre_task,[d2,d3,a2,a3],56
 ret [],16
ldr_name:
 .asciz "CAD_LDR"

.section .ldr_task,"ax"
/* The task. d3 = the step reached (stored in LD_DIAG at the end); ends with ext_tsk on every path.
 * Locals: (4) file handle, (8) the file's length. */
ldr_task:
 add -12,sp
 mov 1,d3                        /* 1: started; the sections, up to 30 s */
 mov 300,d2
lt_sec:
 mov (loaded_bits),d0
 and 1023,d0
 cmp 1023,d0
 beq lt_ready
 call lt_sleep100,[d2],8
 add -1,d2
 bne lt_sec
 bra lt_end
lt_ready:
 mov 2,d3                        /* 2: the last start crashed while installing: skip the card once */
 mov LD_MARK_U,a2
 mov (a2),d0
 mov (4,a2),d1
 clr d2
 mov d2,(a2)
 mov d2,(4,a2)
 cmp LD_MARK,d0
 bne lt_mount
 not d1
 cmp LD_MARK,d1
 beq lt_end
lt_mount:
 mov 3,d3                        /* 3: no medium mounted within 10 s */
 mov 100,d2
lt_mnt:
 mov 61440,d1                    /* MOUNT OK, as films.s fl_entry checks */
 mov (MS_A),d0
 cmp d1,d0
 beq lt_card
 mov (MS_B),d0
 cmp d1,d0
 beq lt_card
 mov (MS_C),d0
 cmp d1,d0
 beq lt_card
 call lt_sleep100,[d2],8
 add -1,d2
 bne lt_mnt
 bra lt_end
lt_card:
 mov 4,d3                        /* 4: OM's update file is on the card: leave the card alone */
 mov ld_upd_path,a0
 call lt_open,[],4
 cmp 0,a0
 beq lt_read
 call fclose,[d2,a2,a3],16
 bra lt_end
lt_read:
 mov 5,d3                        /* 5: no CADUCEUS.BIN */
 mov ld_path,a0
 call lt_open,[],4
 cmp 0,a0
 beq lt_end
 mov a0,(4,sp)
 mov a0,a1
 mov LD_BUF_U,a0
 mov 1,d0
 mov LD_MAX + 1,d1
 call fread,[d2,d3,a2,a3],24
 mov d0,(8,sp)
 mov (4,sp),a0
 call fclose,[d2,a2,a3],16
 mov 6,d3                        /* 6: size, magic, format */
 mov (8,sp),d2
 cmp LD_HDR,d2
 bcs lt_end
 cmp LD_MAX,d2
 bhi lt_end
 mov LD_BUF_U,a2
 mov (a2),d0
 cmp LD_MAGIC,d0
 bne lt_end
 mov (H_ABI,a2),d0
 cmp LD_ABI,d0
 bne lt_end
 mov 7,d3                        /* 7: made for another base */
 mov (H_BASE,a2),d0
 cmp BASE_ID,d0
 bne lt_end
 mov 8,d3                        /* 8: lengths, body address, entry points */
 mov (H_HLEN,a2),d0
 mov d0,d1
 and 63,d1
 bne lt_end
 cmp LD_HDR,d0
 bcs lt_end
 cmp d2,d0
 bhi lt_end
 mov d2,d1
 sub d0,d1                       /* d1 = the body's length */
 mov (H_BLEN,a2),a0
 cmp a0,d1
 bne lt_end
 add LD_BUF_C,d0                 /* d0 = the body's address */
 mov (H_BODY,a2),a0
 cmp a0,d0
 bne lt_end
 mov (H_INIT,a2),a0
 mov a0,d2
 sub d0,d2
 cmp d1,d2
 bcc lt_end
 mov (H_START,a2),a0
 mov a0,d2
 sub d0,d2
 cmp d1,d2
 bcc lt_end
 mov 9,d3                        /* 9: CRC-32 */
 mov a2,a0
 add H_CRC + 4,a0
 mov (8,sp),d1
 add -(H_CRC + 4),d1
 call ld_crc,[d2,d3],12
 mov (H_CRC,a2),d1
 cmp d1,d0
 bne lt_end
 mov 10,d3                       /* 10: the table is malformed, the image does not hold its stock bytes, or more */
 mov LD_BUF_C,d0                 /* than LD_SITES hooks. From here the header and table are read through the cached */
 mov (H_HLEN,a2),d1              /* view, so the locked part makes no uncached table read: first drop any line this */
 call f_dcache_inv,[d2,d3,a2,a3],28 /* CPU holds for them (fread wrote them uncached). A stale line could only fail */
 call ld_check,[d2,d3,a2,a3],32  /* the stock-byte check: nothing written */
 cmp 0,d0
 bne lt_end
 call ld_sites,[d2,d3,a2,a3],28
 cmp 0,d0
 bne lt_end
 mov 11,d3                       /* 11: the card's init refused (marker set from here to the end of start) */
 mov LD_MARK,d0
 mov d0,(LD_MARK_U)
 not d0
 mov d0,(LD_MARK_U + 4)
 mov (H_INIT,a2),a0
 calls (a0)
 cmp 0,d0
 bne lt_clear
 mov 12,d3                       /* 12: no quiet moment (a task stopped inside a site) within 5 s, or the image */
 mov 250,d2                      /* changed meanwhile: nothing written, start not called */
lt_try:
 clr d0
 call f_lock,[d2],8
 mov d0,(4,sp)
 mov (LD_TICKS),a2
 call ld_busy,[d2,d3,a2,a3],28
 cmp 0,d0
 bne lt_wait
 call ld_check,[d2,d3,a2,a3],32
 cmp 0,d0
 bne lt_unlock
 clr d0
 call ld_write,[d2,d3,a2,a3],32
 mov 13,d3                       /* 13: installed; start running */
lt_unlock:
 mov (LD_TICKS),a3
 mov (4,sp),d0
 call f_unlock,[d2],8
 mov a2,(LD_T0_U)
 mov a3,(LD_T1_U)
 mov d2,(LD_TRY_U)
 cmp 13,d3
 bne lt_clear
 mov 2,d0                        /* the data entries' cache lines */
 call ld_write,[d2,d3,a2,a3],32
 mov LD_BUF_U,a2
 mov (H_START,a2),a0
 calls (a0)
 mov 14,d3                       /* 14: done */
 bra lt_clear
lt_wait:
 mov (4,sp),d0
 call f_unlock,[d2],8
 mov 20,d0
 call dly_tsk,[d2],8
 add -1,d2
 bne lt_try
lt_clear:
 clr d0
 mov d0,(LD_MARK_U)
 mov d0,(LD_MARK_U + 4)
lt_end:
 mov d3,(LD_DIAG_U)
 call ext_tsk,[a2],8

/* call lt_sleep100,[d2],8 */
lt_sleep100:
 mov 100,d0
 call dly_tsk,[d2],8
 ret [d2],8

/* a0 = path -> a0 = handle or 0. call lt_open,[],4 */
lt_open:
 mov ld_mode,a1
 call fopen,[],4
 ret [],4

ld_path:
 .asciz "C:\\OM5MOD\\CADUCEUS.BIN"
ld_upd_path:
 .asciz "C:\\DCOLYMP\\E1489999.BIN"
ld_mode:
 .asciz "rb"

/* ---- The engine: the checks and the writes. */
.section .ldr_engine,"ax"
/* a0 = bytes, d1 = length (> 0) -> d0 = CRC-32 (zlib). call ld_crc,[d2,d3],12 */
ld_crc:
 mov -1,d0
lc_byte:
 movbu (a0),d2
 xor d2,d0
 mov 8,d3
lc_bit:
 mov d0,d2
 and 1,d2
 lsr 1,d0
 cmp 0,d2
 beq lc_skip
 xor 0xedb88320,d0
lc_skip:
 add -1,d3
 bne lc_bit
 inc a0
 add -1,d1
 bne lc_byte
 not d0
 ret [d2,d3],12

/* Walk the table at LD_BUF_C (cached: its lines were dropped after the CRC, see ldr_task): every entry well formed
 * and the image (uncached) holding its stock bytes.
 * -> d0 = 0 (all good) or 1. call ld_check,[d2,d3,a2,a3],32. Locals: (4) entries left, (8) table end. */
ld_check:
 mov LD_BUF_C,a2
 mov (H_COUNT,a2),d0
 mov d0,(4,sp)
 mov (H_HLEN,a2),d0
 add LD_BUF_C,d0
 mov d0,(8,sp)
 add LD_HDR,a2
lk_next:
 mov (4,sp),d0
 cmp 0,d0
 beq lk_good
 add -1,d0
 mov d0,(4,sp)
 mov (8,sp),d2                   /* d2 = the table's end */
 mov a2,d0
 add 8,d0
 cmp d2,d0
 bhi lk_bad
 movhu (4,a2),d1                 /* d1 = length, 1..255 */
 cmp 0,d1
 beq lk_bad
 cmp 255,d1
 bhi lk_bad
 add d1,d0
 add d1,d0
 cmp d2,d0
 bhi lk_bad
 movbu (6,a2),d0                 /* kind 0 or 1 */
 cmp 1,d0
 bhi lk_bad
 mov (a2),d2                     /* d2 = address, d3 = its end */
 mov d2,d3
 add d1,d3
 cmp IMG_LO,d2
 bcs lk_bad
 cmp IMG_HI,d3
 bhi lk_bad
 cmp ldr_hi,d2                   /* not this loader (its two regions; base.ld) */
 bcc lk_ours
 cmp ldr_lo,d3
 bhi lk_bad
lk_ours:
 cmp ldr2_hi,d2
 bcc lk_ours2
 cmp ldr2_lo,d3
 bhi lk_bad
lk_ours2:
 cmp 0,d0
 beq lk_stock
 mov d3,d0                       /* a hook: one 16-byte line */
 add -1,d0
 xor d2,d0
 cmp 16,d0
 bcc lk_bad
lk_stock:
 mov d2,a0
 add LD_UNC,a0
 mov a2,a1
 add 8,a1
lk_byte:
 movbu (a0),d0
 movbu (a1),d3
 cmp d3,d0
 bne lk_bad
 inc a0
 inc a1
 add -1,d1
 bne lk_byte
 movhu (4,a2),d1                 /* next: past stock and new, 4-aligned */
 add d1,a1
 mov a1,d0
 add 3,d0
 and -4,d0
 mov d0,a2
 bra lk_next
lk_good:
 clr d0
 ret [d2,d3,a2,a3],32
lk_bad:
 mov 1,d0
 ret [d2,d3,a2,a3],32

/* Write the (checked) table through the uncached alias: pass 0 the data entries, pass 1 the hooks, each entry's
 * bytes 1.. first and byte 0 last. d0 = 0: passes 0 and 1 (under the lock). d0 = 2: pass 2 only, after the lock:
 * drop the data entries' lines from this CPU's data cache (0x608442e6 stalls under the lock in OM-Emu; OMKit
 * calls it outside the lock too). call ld_write,[d2,d3,a2,a3],32. Locals: (4) entries left, (8) the pass,
 * (12) the entry's start. */
ld_write:
 mov d0,(8,sp)
lw_pass:
 mov LD_BUF_C,a2                 /* the table, cached; the image, uncached */
 mov (H_COUNT,a2),d0
 mov d0,(4,sp)
 add LD_HDR,a2
lw_next:
 mov (4,sp),d0
 cmp 0,d0
 beq lw_done
 add -1,d0
 mov d0,(4,sp)
 mov a2,(12,sp)
 movhu (4,a2),d1                 /* d1 = length */
 movbu (6,a2),d0
 mov (8,sp),d2
 cmp 2,d2                        /* pass 2: the data entries' lines, nothing written */
 bne lw_kind
 clr d2
 cmp d2,d0
 bne lw_skip
 mov (12,sp),a2
 mov (a2),d0
 call f_dcache_inv,[d2,d3,a2,a3],28
 bra lw_skip
lw_kind:
 cmp d2,d0
 bne lw_skip
 mov (a2),a0
 add LD_UNC,a0                   /* a0 = the image, uncached; a1 = the new bytes */
 mov a2,a1
 add 8,a1
 add d1,a1
 mov 1,d3
.ifdef LD_PROBE
 movbu (7,a2),d2                 /* d2 = PR_DRY: no store */
 and PR_DRY,d2
.endif
lw_byte:
 cmp d1,d3
 bcc lw_first
 movbu (d3,a1),d0
.ifdef LD_PROBE
 cmp 0,d2
 bne lw_dry
.endif
 movbu d0,(d3,a0)
.ifdef LD_PROBE
lw_dry:
.endif
 inc d3
 bra lw_byte
lw_first:
 movbu (a1),d0                   /* byte 0 last */
.ifdef LD_PROBE
 cmp 0,d2
 bne lw_skip
.endif
 movbu d0,(a0)
lw_skip:
 mov (12,sp),a2
 movhu (4,a2),d1
 mov a2,a1
 add 8,a1
 add d1,a1
 add d1,a1
 mov a1,d0
 add 3,d0
 and -4,d0
 mov d0,a2
 bra lw_next
lw_done:
 mov (8,sp),d0
 inc d0
 mov d0,(8,sp)
 cmp 2,d0
 bcs lw_pass
 ret [d2,d3,a2,a3],32

/* Under the lock: d0 = 1 when a CPU-0 task other than this one has, in the 512 bytes above its saved sp, a word
 * inside a hook entry's first 16 bytes after its start (a task stopped there would resume into the new bytes); also 1
 * when the kernel block is not this firmware's. A false match only delays the install. A task whose saved sp is not
 * a DRAM word (0x6..., or its 0xa... alias) is not scanned. Reads ld_sites' cached copy, never the uncached table:
 * per word one map byte, and the site list only on a map hit.
 * call ld_busy,[d2,d3,a2,a3],28. Locals: (4) TCBs left, (8) the TCB pointer array. */
ld_busy:
 mov (KCB_PTR),a0
 cmp KCB_CPU0,a0
 bne lb_yes
 mov (60,a0),a1                  /* the {static, max} pairs; the task kind's max */
 movhu (2,a1),d0
 mov d0,(4,sp)
 mov (204,a0),d0                 /* -> the TCB pointers */
 mov d0,(8,sp)
lb_task:
 mov (4,sp),d0
 cmp 0,d0
 beq lb_no
 add -1,d0
 mov d0,(4,sp)
 mov (8,sp),a0
 asl2 d0
 mov (d0,a0),a0                  /* a0 = a TCB, or 0 */
 cmp 0,a0
 beq lb_task
 movhu (16,a0),d0                /* in use */
 cmp 0,d0
 beq lb_task
 movhu (12,a0),d0                /* not running (this task), not dormant */
 btst 1,d0
 bne lb_task
 cmp 16,d0
 beq lb_task
 mov (24,a0),d2                  /* d2 = its saved sp; a stack this check cannot read is skipped: blocking on it */
 btst 3,d2                       /* would mean never installing (OM-Emu's host task has one outside DRAM) */
 bne lb_task
 mov d2,d0
 and 0xf0000000,d0
 cmp 0xa0000000,d0               /* the uncached view of DRAM: read it through the cached one */
 bne lb_cached
 add -LD_UNC,d2
lb_cached:
 cmp 0x60000000,d2
 bcs lb_task
 cmp 0x63fffe00,d2
 bcc lb_task
 mov 128,d3                      /* 128 words */
lb_word:
 mov d2,a0
 mov (a0),d1                     /* d1 = the word: its line's map byte, then (on a hit) the site list */
 mov d1,d0
 lsr 4,d0
 and LD_MAP_MASK,d0
 mov LD_MAP_C,a1
 movbu (d0,a1),d0
 cmp 0,d0
 beq lb_word_next
 mov LD_SITE_C,a2
 mov (LD_END_C),a3
lb_site:
 cmp a3,a2
 beq lb_word_next
 mov (a2),d0                     /* start + 1 */
 inc4 a2
 mov d1,a1
 sub d0,a1                       /* word - (start + 1) < 15 */
 cmp 15,a1
 bcs lb_yes
 bra lb_site
lb_word_next:
 add 4,d2
 add -1,d3
 bne lb_word
 bra lb_task
lb_no:
 clr d0
 ret [d2,d3,a2,a3],28
lb_yes:
 mov 1,d0
 ret [d2,d3,a2,a3],28

/* Before the lock, after ld_check: the hook entries' sites into LD_MAP_C / LD_END_C / LD_SITE_C (cached view, this
 * CPU; read back by ld_busy on the same CPU). -> d0 = 0, or 1 when the table holds more than LD_SITES hooks.
 * call ld_sites,[d2,d3,a2,a3],28 */
ld_sites:
 mov LD_MAP_C,a0
 mov LD_MAP_WORDS,d0
 clr d1
ls_zero:
 mov d1,(a0)
 inc4 a0
 add -1,d0
 bne ls_zero
 mov LD_SITE_C,a1
 mov LD_MAP_C,a0
 mov 1,d2
 mov LD_BUF_C,a2
 mov (H_COUNT,a2),d3
 add LD_HDR,a2
ls_entry:
 cmp 0,d3
 beq ls_done
 add -1,d3
 movbu (6,a2),d0
 cmp 0,d0
 beq ls_next
 cmp LD_SITE_C + 4 * LD_SITES,a1
 bcc ls_full
 mov (a2),d0
 inc d0                          /* start + 1 */
 mov d0,(a1)
 inc4 a1
 mov d0,d1
 lsr 4,d1
 and LD_MAP_MASK,d1
 movbu d2,(d1,a0)
 add 14,d0                       /* start + 15 */
 lsr 4,d0
 and LD_MAP_MASK,d0
 movbu d2,(d0,a0)
ls_next:
 movhu (4,a2),d0
 add d0,a2
 add d0,a2
 add 8 + 3,a2
 mov a2,d0
 and -4,d0
 mov d0,a2
 bra ls_entry
ls_done:
 mov a1,(LD_END_C)
 clr d0
 ret [d2,d3,a2,a3],28
ls_full:
 mov 1,d0
 ret [d2,d3,a2,a3],28

