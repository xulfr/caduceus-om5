/* CADDRV's firmware symbols (OM-5 Mark II 1.1) that the platform's fw.ld does not have; linked with it
 * (omkit3/build.py passes this file to the extension's link). From the Caduceus 0.2.0 queue's fw.ld. */
f_setting_get = 0x602d000d;             /* the settings getter (prof_read; also the WB shifts) */
cad_f_setter = 0x60855cdc;              /* the setter the camera's own editors call: d0 id, d1 value (signed), a0 1 (0.3.0 core's f_setting_write is the settings server 0x602cfd76, another call) */
ui_obj_ptr = 0x61e44380;                /* the UI settings object (0x6218e9f8 once made) */
ut_timer_fw = 0x60f10fd2;               /* restart GUI timer d0 for d1 ms (the screen timeout sites call it; uitime.h) */
pm_origin_set = 0x60f14fee;             /* the picture mode screen's origin (d0) */
scp_pm_back = 0x60ecf71f;               /* the control panel's dispatcher after its Picture Mode cell's call */
pm_show_get = 0x608f0a26;               /* the object whose method 1064 the screen's constructor calls last */
pmkey_back = 0x60ed5c1d;                /* past the displaced instructions of the picture mode screen's action */
