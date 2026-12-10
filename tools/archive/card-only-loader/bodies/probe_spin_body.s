/* "Long lock, card store" (diag2u on the dev1 base; probe-spin on the probe base: the same body, only the header's base
 * id differs). Assembled with --defsym NOSTORE=1 it is diag2v: the same lock and spin, the byte read and compared,
 * the store skipped ("N" instead of "S"). An empty table, so the
 * flashed engine writes nothing and holds its lock only briefly. init does diag2t's store, but inside a lock held as
 * long as the engine's (about 14 ms on the camera, PROBE.TXT 2026-12-03): f_lock (d0 = 0); t0 = OMKit's down-counter
 * (0x9890014c); spin until 13900 us have passed; read the byte at 0xa1234410 (uncached), and if it is 0x18 write it
 * back through the uncached alias; t1 = the counter; f_unlock. Only then it appends to C:\OM5MOD\PROBE.TXT
 *   "P<the loader's step word from the previous start> L B<byte> S|X T<t0> <t1>"
 * and start appends "E" (start reached). No card I/O under the lock. Line buffer: free DRAM at 0xa3690000. */
BUF = 0xa3690000
TICKS = 0x9890014c
SPIN_US = 13900
.macro HEX shifts:vararg
 .irp sh,\shifts
 mov d1,d0
 lsr \sh,d0
 and 15,d0
 cmp 10,d0
 bcs 1f
 add 7,d0
1:
 add 48,d0
 movbu d0,(a2)
 inc a2
 .endr
.endm
.macro CH c
 mov \c,d0
 movbu d0,(a2)
 inc a2
.endm
.macro LOG src
 mov path,a0
 mov mode,a1
 call fopen,[],4
 cmp 0,a0
 beq 9f
 mov a0,a3
 mov \src,a0
 mov 1,d0
 mov d2,d1
 mov a3,a1
 call fwrite,[d2,d3,a2,a3],24
 mov a3,a0
 call fclose,[d2,a2,a3],16
9:
.endm
 .text
 .global init
 .global start
init:
 movm [d2,d3,a2,a3],(sp)
 add -16,sp
 clr d0
 call f_lock,[d2],8
 mov d0,(4,sp)
 mov (TICKS),a2                  /* t0 */
spin:
 mov (TICKS),d0
 mov a2,d1
 sub d0,d1                       /* down-counter: t0 - now */
 and 0x3fffffff,d1
 cmp SPIN_US,d1
 bcs spin
 mov 0xa1234410,a0
 movbu (a0),d0
 mov 0x58,d1                     /* 'X' */
 cmp 0x18,d0
 bne skip
.ifdef NOSTORE
 mov 0x4e,d1                     /* 'N': matched, not stored */
.else
 movbu d0,(a0)
 mov 0x53,d1                     /* 'S' */
.endif
skip:
 mov d0,(8,sp)
 mov d1,(12,sp)
 mov (TICKS),a3                  /* t1 */
 mov (4,sp),d0
 call f_unlock,[d2],8
 mov a2,d3                       /* t0 (a2 becomes the line pointer) */
 mov BUF,a2
 CH 0x50                         /* 'P' */
 mov (0xa377ff08),d1
 HEX 28,24,20,16,12,8,4,0
 CH 0x20
 CH 0x4c                         /* 'L' */
 CH 0x20
 CH 0x42                         /* 'B' */
 mov (8,sp),d1
 HEX 4,0
 CH 0x20
 mov (12,sp),d0
 movbu d0,(a2)
 inc a2
 CH 0x20
 CH 0x54                         /* 'T' */
 mov d3,d1
 HEX 28,24,20,16,12,8,4,0
 CH 0x20
 mov a3,d1
 HEX 28,24,20,16,12,8,4,0
 CH 13
 CH 10
 mov a2,d2
 add -BUF,d2
 LOG BUF
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
 .balign 4
start:
 movm [d2,d3,a2,a3],(sp)
 add -16,sp
 mov 3,d2
 LOG eline
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
eline:
 .ascii "E\r\n"
path:
 .asciz "C:\\OM5MOD\\PROBE.TXT"
mode:
 .asciz "ab"
