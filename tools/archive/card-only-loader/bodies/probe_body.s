/* The probe base's card body (firmware/om5ii-probe; a camera diagnostic). init clears the probe words (0xa377ff20..
 * 0xa377ff2b, uncached DRAM gap) so a value left from an earlier start cannot be read as this one's, and returns 0.
 * start, reached after the loader's f_unlock, appends one line to C:\OM5MOD\PROBE.TXT:
 *   "P<the loader's step word from the previous start> D|W T<t0> <t1> R<attempts left>"
 *   D: the table's first entry has PR_DRY (no store), W: it is written. t0 / t1: OMKit's microsecond down-counter
 *   (0x9890014c) after f_lock and before f_unlock on the last attempt; the lock was held (t0 - t1) & 0x3fffffff us.
 *   R: d2 left of 250 (250 - R attempts waited 20 ms for a busy stack). Card I/O only here, after the lock.
 * Line buffer: free DRAM at 0xa3690000 (diag2r's). */
BUF = 0xa3690000
.macro HEX
 .irp sh,28,24,20,16,12,8,4,0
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
 .text
 .global init
 .global start
init:
 movm [d2,d3,a2,a3],(sp)
 add -16,sp
 clr d0
 mov d0,(0xa377ff20)
 mov d0,(0xa377ff24)
 mov d0,(0xa377ff28)
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
 .balign 4
start:
 movm [d2,d3,a2,a3],(sp)
 add -16,sp
 mov BUF,a2
 CH 0x50                         /* 'P' */
 mov (0xa377ff08),d1
 HEX
 CH 0x20
 movbu (0xa3600047),d0           /* the first entry's flags (header 64 bytes, then u32 u16 u8 u8) */
 and 0x80,d0
 mov 0x57,d1                     /* 'W' */
 cmp 0,d0
 beq 2f
 mov 0x44,d1                     /* 'D' */
2:
 movbu d1,(a2)
 inc a2
 CH 0x20
 CH 0x54                         /* 'T' */
 mov (0xa377ff20),d1
 HEX
 CH 0x20
 mov (0xa377ff24),d1
 HEX
 CH 0x20
 CH 0x52                         /* 'R' */
 mov (0xa377ff28),d1
 HEX
 CH 13
 CH 10
 mov a2,d2
 add -BUF,d2
 mov path,a0
 mov mode,a1
 call fopen,[],4
 cmp 0,a0
 beq 9f
 mov a0,a3
 mov BUF,a0
 mov 1,d0
 mov d2,d1
 mov a3,a1
 call fwrite,[d2,d3,a2,a3],24
 mov a3,a0
 call fclose,[d2,a2,a3],16
9:
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
path:
 .asciz "C:\\OM5MOD\\PROBE.TXT"
mode:
 .asciz "ab"
