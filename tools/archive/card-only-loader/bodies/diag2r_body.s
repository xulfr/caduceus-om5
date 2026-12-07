/* Diagnostic body (v0.4.0-dev1 diag2r): init appends the previous start's crash record to C:\OM5MOD\CRASH.TXT.
 * Line "D<diag>" (the loader's last step word, 0xa377ff08, from the previous start), then per CPU 0..2
 * "C<n> " + the 16 words at 0x62ad5580 + 0x40 n (OM's NMI record: task, sp, psw, pc, cause, ..., regs), read
 * uncached. Built in free DRAM at 0xa3690000. init returns 0; start returns. */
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
 .text
 .global init
 .global start
init:
 movm [d2,d3,a2,a3],(sp)
 add -16,sp
 mov BUF,a2
 mov 0x44,d0                     /* 'D' */
 movbu d0,(a2)
 inc a2
 mov (0xa377ff08),d1
 HEX
 mov 13,d0
 movbu d0,(a2)
 inc a2
 mov 10,d0
 movbu d0,(a2)
 inc a2
 mov 0xa2ad5580,a3
 clr d3
cpu:
 mov 0x43,d0                     /* 'C' */
 movbu d0,(a2)
 inc a2
 mov d3,d0
 add 48,d0
 movbu d0,(a2)
 inc a2
 mov 16,d2
word:
 mov 0x20,d0
 movbu d0,(a2)
 inc a2
 mov (a3),d1
 HEX
 inc4 a3
 add -1,d2
 bne word
 mov 13,d0
 movbu d0,(a2)
 inc a2
 mov 10,d0
 movbu d0,(a2)
 inc a2
 inc d3
 cmp 3,d3
 bne cpu
 mov a2,d2
 add -BUF,d2                     /* d2 = length */
 mov path,a0
 mov mode,a1
 call fopen,[],4
 cmp 0,a0
 beq done
 mov a0,a3
 mov BUF,a0
 mov 1,d0
 mov d2,d1
 mov a3,a1
 call fwrite,[d2,d3,a2,a3],24
 mov a3,a0
 call fclose,[d2,a2,a3],16
done:
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
 .balign 4
start:
 movm [d2,d3,a2,a3],(sp)
 clr d0
 ret [d2,d3,a2,a3],16
path:
 .asciz "C:\\OM5MOD\\CRASH.TXT"
mode:
 .asciz "ab"
