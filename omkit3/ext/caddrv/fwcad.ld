/* CADDRV's firmware symbols (OM-5 Mark II 1.1) that the platform's fw.ld does not have; linked with it
 * (omkit3/build.py passes this file to the extension's link). From the Caduceus 0.2.0 queue's fw.ld. */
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
raw_data_put = 0x60d42f31;              /* ... d0 id, d1 size, a0 from, a1 1 tell the screens -> d0 1 */
alloc_mode_set = 0x604131dc;            /* the image allocator's layout d0 (0xa263fbd4), under its own lock */
alloc_mode_own = 0x604262be;            /* ... by the camera's settings */
