/* Caduceus for OM-5 Mark II (E148 1.1): Picture Mode's detail pages, armed only (card block).
 * NOT tested on a camera; exercised in OM-Emu only.
 *
 * Moved unchanged from hsl.s .ext6 (2026-11-28) to free section-6 room for the WB Compensation row's
 * pre-arm-safe stubs. Entered from hsl.s pages_hook (entry +64) by jmp with its frame: d2 = the screen's
 * data struct, a3 = the direct-screen controller; ends at OM's direct_ret. */
.section .text,"ax"
.global pages_armed_b
pages_armed_b:
 mov 111,d0
 call stock_get,[],4
 sub 54,d0
 cmp 6,d0
 bcc pages_off
 /* E147 shows child 5/4/3/2 from +276..+279 (E148 +244..+247); the
  * Monochrome Profile items use 5 and 3, Color Profile 4 and 2. */
 mov d2,a0
 movbu (244,a0),d0
 mov 5,d1
 call show_page,[d2,d3,a2,a3],24
 mov d2,a0
 movbu (245,a0),d0
 mov 4,d1
 call show_page,[d2,d3,a2,a3],24
 mov d2,a0
 movbu (246,a0),d0
 mov 3,d1
 call show_page,[d2,d3,a2,a3],24
 mov d2,a0
 movbu (247,a0),d0
 mov 2,d1
 call show_page,[d2,d3,a2,a3],24
 call pg_rows,[d2,d3,a2,a3],24
 call pg_axis,[d2,d3,a2,a3],24
 jmp direct_ret
pages_off:
 clr d0
 mov 5,d1
 call show_page,[d2,d3,a2,a3],24
 clr d0
 mov 4,d1
 call show_page,[d2,d3,a2,a3],24
 clr d0
 mov 3,d1
 call show_page,[d2,d3,a2,a3],24
 clr d0
 mov 2,d1
 call show_page,[d2,d3,a2,a3],24
 jmp direct_ret

/* The colour page's view paints the axis title and the wheel, the tone page's
 * the curve, and OM invalidates neither when a value, the selected colour or
 * the axis changes (only the label that changed). Each panel layout that
 * shows one of them (flag +245 colour, +247 tone, +246 Monochrome colour
 * filter) invalidates that page (child 4 / 2 / 3) with OM's widget invalidate (d0 = 1, a1 = 0: the
 * widget's whole area, as a label does in 0x60d8df09..0x60d8df13). The layout
 * runs once per consumed command. d2 = data struct, a3 = controller.
 * call pg_axis,[d2,d3,a2,a3],24 */
pg_axis:
 mov d2,a0
 movbu (245,a0),d0
 mov 4,d1
 cmp 1,d0
 beq pg_inval
 movbu (247,a0),d0
 mov 2,d1
 cmp 1,d0
 beq pg_tone
 movbu (246,a0),d0               /* Monochrome colour filter page */
 mov 3,d1
 cmp 1,d0
 bne pg_axis_out
pg_inval:
 mov a3,a0
 mov d1,d0
 call child_get,[],0
 cmp 0,a0
 beq pg_axis_out
 mov 0,a1
 mov 1,d0
 call ui_invalidate,[],4
pg_axis_out:
 ret [d2,d3,a2,a3],24
pg_tone:                         /* the tone page: its labels follow the Black / White state */
 mov a3,a0
 mov 2,d0
 call child_get,[],0
 cmp 0,a0
 beq pg_axis_out
 call tone_labels,[d2,d3,a2,a3],24
 mov 2,d1
 bra pg_inval

/* d0 = flag byte, d1 = child index, a3 = controller */
show_page:
 mov d0,d2
 cmp 1,d2
 beq show_on
 clr d2
show_on:
 mov a3,a0
 mov d1,d0
 call child_get,[],0
 cmp 0,a0
 beq show_done
 mov a0,a2
 cmp 0,d2
 beq show_set
 call page_layout,[d2,d3,a2,a3],24
show_set:
 mov a2,a0
 mov d2,d0
 call set_visible,[d2,d3,a2],16
show_done:
 ret [d2,d3,a2,a3],24

/* The pages carry the OM-1/OM-3 layout (900x600 content on an 800x600 page).
 * E148's panels are 720x480, exactly 4/5 of it: scale the page and its view,
 * and move each label so its centre scales (its size and font stay). Runs once
 * per page: a scaled page is at most 720 wide. a0 = page. */
page_layout:
 mov a0,a2
 mov (36,a2),a3
 cmp 0,a3
 beq layout_done
 mov 12,d2
 mov (a3),d0
 cmp 0x610c14a0,d0
 beq layout_view
 mov 18,d2
 cmp 0x610d6560,d0
 beq layout_view
 /* Monochrome Profile pages: child 3 (colour filter, labels 1..9) and
  * child 5 (labels 1..2); same 900x600 OM-1/OM-3 layout */
 mov 10,d2
 cmp 0x610d9b20,d0
 beq layout_view
 mov 3,d2
 cmp 0x610dd9f8,d0
 bne layout_done
layout_view:
 movhu (12,a2),d0
 cmp 720,d0
 bls layout_done
 movhu (12,a3),d1
 cmp d1,d0
 bcc layout_w
 mov d1,d0
layout_w:
 call scale,[],4
 movhu d0,(12,a2)
 movhu (14,a2),d0
 movhu (14,a3),d1
 cmp d1,d0
 bcc layout_h
 mov d1,d0
layout_h:
 call scale,[],4
 movhu d0,(14,a2)
 mov a2,a1
 call scale_pos,[],4
 mov a3,a1
 call scale_pos,[],4
 movhu (12,a3),d0
 call scale,[],4
 movhu d0,(12,a3)
 movhu (14,a3),d0
 call scale,[],4
 movhu d0,(14,a3)
 clr d3
layout_child:
 mov a3,a0
 add 792,a0
 mov d3,d0
 asl2 d0
 mov (d0,a0),a1
 cmp 0,a1
 beq layout_next
 call centre1,[],4
 add 2,a1
 call centre1,[],4
layout_next:
 inc d3
 cmp d2,d3
 bcs layout_child
layout_done:
 ret [d2,d3,a2,a3],24

/* a1 = view: scale x, y */
scale_pos:
 movhu (8,a1),d0
 call scale,[],4
 movhu d0,(8,a1)
 movhu (10,a1),d0
 call scale,[],4
 movhu d0,(10,a1)
 ret [],4

/* a1 -> position at (8,a1), size at (12,a1): keep size, scale the centre */
centre1:
 movhu (8,a1),d0
 exth d0
 add d0,d0
 movhu (12,a1),d1
 add d1,d0
 call scale,[],4
 movhu (12,a1),d1
 sub d1,d0
 asr 1,d0
 movhu d0,(8,a1)
 ret [],4

