/* diag2s: an empty table; init does OMKit's drv_code_jump write itself, from the card body (cached DRAM gap, as
 * OMKit's core): f_lock (d0 = 0), check the byte at 0x61234410 (uncached) is 0x18, write it back unchanged through
 * the uncached alias, f_unlock. 2k's byte, written by card code instead of the flashed engine. */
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
 cmp 0x18,d0
 bne skip
 movbu d0,(a0)
skip:
 mov (4,sp),d0
 call f_unlock,[d2],8
 add 16,sp
 clr d0
 ret [d2,d3,a2,a3],16
 .balign 4
start:
 movm [d2,d3,a2,a3],(sp)
 clr d0
 ret [d2,d3,a2,a3],16
