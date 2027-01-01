/* CADFIND's firmware addresses (OM-5 Mark II 1.1) */
fw_task_start = 0x60051d5c;                 /* a task made and started */
fw_frames = 0x60046a1f;                     /* a list of frames for the display's task: d0 the kind (4: AF frames), d1, a0 */
fw_frames_mask = 0x6004692e;                /* which kinds are drawn */
f_setting_read = 0x602f4c5b;                /* the raw settings read: d0 id */
fw_draw_frames = 0x60cca672;                /* AF frames onto a surface: d0, d1 the number, a0, a1 1; the first one's colour for all */
find_draw_ret = 0x60cc24b7;
find_points_ret = 0x606ddbe1;
find_away_ret = 0x606dd65c;
fw_surface = 0x60412932;                    /* a surface's pixels: d0 its number */
fw_face_check = 0x60d054bc;                 /* condition: Face & Eye Detection is on */
fw_face_select = 0x608f5b7a;                /* the shooting object's selectFace: d0 what */
find_erase_ret = 0x60cc1e2f;
fw_key_kind = 0x60cfdf32;                   /* what kind of event a key's is: d0 */
find_key_ret = 0x60d3c1dc;
find_key_drop = 0x60d3c16d;                 /* the same function's end, without a message */
find_sign_ret = 0x60ebac79;
