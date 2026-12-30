/* The word stack.c changes, for the code and tests/test_claims.c. Bytes at 0x606d5524: c9 04 bne 0x606d5528, 8a 01 mov 1,d2 */
#ifndef STACK_H
#define STACK_H

#define STACK_WORD 0x606d5524u
#define STACK_STOCK 0x018a04c9u
#define STACK_ANY 0x018acbcbu               /* cb cb: nop, nop; mov 1,d2 as it was */

#endif
