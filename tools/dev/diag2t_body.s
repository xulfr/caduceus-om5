/* diag2t: diag2s with a per-boot record. An empty table (the flashed engine writes nothing). init makes 2k's
 * no-change write OMKit's way, exactly as diag2s does (f_lock d0 = 0; read the byte at 0xa1234410; if it is 0x18,
 * write it back through the uncached alias; f_unlock). The outcome is kept on the stack; only after f_unlock has
 * returned does init append one line to C:\OM5MOD\DIAG2T.TXT:
 *   "P<the loader's step word from the previous start, 0xa377ff08> B<the byte read> S|X"
 *   S = compared 0x18, stored, and f_unlock returned; X = the compare mismatched, nothing stored.
 * start appends "T" (start reached). No card I/O under the lock. Line buffer: free DRAM at 0xa3690000 (diag2r's). */
BUF = 0xa3690000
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
/* append d2 bytes at a2's buffer address \src to the log file */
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
 mov 0xa1234410,a0
 movbu (a0),d0
 mov 0x58,d1                     /* 'X' */
 cmp 0x18,d0
 bne skip
 movbu d0,(a0)
 mov 0x53,d1                     /* 'S' */
skip:
 mov d0,(8,sp)
 mov d1,(12,sp)
 mov (4,sp),d0
 call f_unlock,[d2],8
 mov BUF,a2
 CH 0x50                         /* 'P' */
 mov (0xa377ff08),d1
 HEX 28,24,20,16,12,8,4,0
 CH 0x20
 CH 0x42                         /* 'B' */
 mov (8,sp),d1
 HEX 4,0
 CH 0x20
 mov (12,sp),d0
 movbu d0,(a2)
 inc a2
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
 LOG tline
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
tline:
 .ascii "T\r\n"
path:
 .asciz "C:\\OM5MOD\\DIAG2T.TXT"
mode:
 .asciz "ab"
