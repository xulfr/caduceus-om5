/* CADDRV's firmware symbols (OM-5 Mark II 1.1) that the platform's fw.ld does not have; linked with it
 * (omkit3/build.py passes this file to the extension's link). From the Caduceus 0.2.0 queue's fw.ld. */
f_stack_rule = 0x606d550e;              /* focus stacking: may the mounted lens (stack.c) */
ui_obj_ptr = 0x61e44380;                /* the UI settings object (0x6218e9f8 once made) */
ut_timer_fw = 0x60f10fd2;               /* restart GUI timer d0 for d1 ms (the screen timeout sites call it; uitime.h) */
pm_origin_set = 0x60f14fee;             /* the picture mode screen's origin (d0) */
scp_pm_back = 0x60ecf71f;               /* the control panel's dispatcher after its Picture Mode cell's call */
pm_show_get = 0x608f0a26;               /* the object whose method 1064 the screen's constructor calls last */
pmkey_back = 0x60ed5c1d;                /* past the displaced instructions of the picture mode screen's action */
raw_shot_back = 0x614ce879;             /* the RAW edit's parameters (0x614ce7d9) past the displaced call */
raw_shot_art = 0x614cedcc;              /* ... of this: d0 a picture mode -> 1 an ART filter of some kinds */
raw_edit_get = 0x608e2f8f;              /* -> a0 the RAW edit's object (table 0x60bb5d70) */
raw_comp_get = 0x608fef69;              /* -> a0 the component behind it ... */
raw_comp_free = 0x60875492;             /* ... a0 it -> d0 1 it takes a request now */
raw_gui_get = 0x60d5a235;               /* -> a0 the GUI's common object */
raw_data_get = 0x60d42f19;              /* the GUI's shared data: d0 id, a0 to, d1 size -> d0 1 */
gui_post = 0x60f10ba8;                  /* an event to the GUI's queue, as the keys' come: d0 the event, d1 its data; any task */
raw_data_put = 0x60d42f31;              /* ... d0 id, d1 size, a0 from, a1 1 tell the screens -> d0 1 */
alloc_mode_set = 0x604131dc;            /* the image allocator's layout d0 (0xa263fbd4), under its own lock */
alloc_mode_own = 0x604262be;            /* ... by the camera's settings */
/* A photo's RAW developed while shooting (rawphoto.c) */
f_mbx_make = 0x60051ba3;                /* d0 the largest message, d1 how many, a0 name, a1 0 -> d0 id, -1 none */
f_mbx_send = 0x600514ac;                /* d0 id, d1 ms (0 no wait), a0 {address, bytes} -> d0 0; copied */
f_mbx_get = 0x600513dc;                 /* the same, received: 0, -2 none there */
f_play_take = 0x60827d48;               /* d0 a kind (0x500: a RAW and its development) -> d0 the memory's handle, 0 none */
f_play_give = 0x614e1c9b;               /* d0 the handle: all of it back */
f_play_stop = 0x614c92e1;               /* d0 1: the load under way ends at its next step */
f_play_yc = 0x614e218a;                 /* d0 the handle -> d0 its picture's buffer id */
f_play_size = 0x614e22d8;               /* ... -> a0 its picture's size: u16 w, h */
f_play_full = 0x614e251b;               /* ... -> d0 where the full development's u32 buffer id is */
f_buf_address = 0x60412932;             /* d0 a buffer id -> d0 its address */
f_dcf_index = 0x6068c01f;               /* a0 "C:\\DCIM\\...": -> d0 the place in the card's list, 0 none */
f_dcf_node = 0x6068a31c;                /* d0 drive, d1 that place -> a0 its record */
f_dcf_check = 0x6068a56f;               /* a0 the record -> d0 (u16) 0 good */
