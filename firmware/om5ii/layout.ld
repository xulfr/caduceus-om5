/* OM-5 Mark II 1.1 (E148 build 1100) runtime addresses. */
SECTIONS {
 .label_hook 0x60e4ade9 : { *(.label_hook) }
 .container_pointer 0x611a0c54 : { *(.container_pointer) }
 .reset_hook 0x60e9e0f4 : { *(.reset_hook) }
 .read_hook 0x6091c668 : { *(.read_hook) }
 .write_hook 0x6091c6b8 : { *(.write_hook) }
 .display_hook 0x60a33ea3 : { *(.display_hook) }
 .builder_hook 0x603e7eb0 : { *(.builder_hook) }
 .parent_hook 0x60ea0180 : { *(.parent_hook) }
 .paint_pointer 0x610c1540 : { *(.paint_pointer) }
 .tone_pointer 0x610d6600 : { *(.tone_pointer) }
 .filter_pointer 0x610d9bc0 : { *(.filter_pointer) }
 .cp_any_hook 0x60d22357 : { *(.cp_any_hook) }
 .pages_hook 0x60dad5f5 : { *(.pages_hook) }
 .ext2 0x605af4b0 : { *(.ext2) }
 .ext6 0x60ca7b00 : { *(.ext6) }
 .ext7 0x612a4b98 : { *(.ext7) }
 .arm_hook 0x602f0b95 : { *(.arm_hook) }
 .extvec 0x613f2ffc : { *(.extvec) }
 .refresh_hook 0x602e0826 : { *(.refresh_hook) }
 .creset_hook 0x602db531 : { *(.creset_hook) }
 .refresh_cases 0x604997f0 : { *(.refresh_cases) }
 .pm_s1 0x602e0f82 : { *(.pm_s1) }
 .pm_s2 0x602e1119 : { *(.pm_s2) }
 .pm_s4 0x602e0fe8 : { *(.pm_s4) }
 .pm_s5 0x602e11f5 : { *(.pm_s5) }
 .ext8 0x613f2b80 : { *(.ext8) }
 .ext5 0x60845a00 : { *(.ext5) }
 .hook_str 0x60d52ed5 : { *(.hook_str) }
 .ext10 0x6169c820 : { *(.ext10) }
 .st_hook 0x603e6974 : { *(.st_hook) }
 .gs_hook 0x603e6a3b : { *(.gs_hook) }
 .tone_info_ptr 0x61210790 : { *(.tone_info_ptr) }
 .tone_info_ptr2 0x612107c8 : { *(.tone_info_ptr2) }
 .tone_info_ptr3 0x61210800 : { *(.tone_info_ptr3) }
 .tv_call1 0x60df85f3 : { *(.tv_call1) }
 .tv_call2 0x60df8626 : { *(.tv_call2) }
 .ext3 0x60621e80 : { *(.ext3) }
 .ext9 0x615ee5c8 : { *(.ext9) }
 .ext2b 0x604ef120 : { *(.ext2b) }
 .ext2c 0x604ef064 : { *(.ext2c) }
 .bg_site 0x601b1362 : { *(.bg_site) }
 .def_pointer 0x60bb6b68 : { *(.def_pointer) }
 .cursor_pointer 0x61211cf4 : { *(.cursor_pointer) }
 .value_pointer 0x61211cf0 : { *(.value_pointer) }
 .cp_rows_ptr 0x60e376c5 : { *(.cp_rows_ptr) }
 .cp_rows_count 0x60e376ca : { *(.cp_rows_count) }
 .row_match_hook 0x60e377e9 : { *(.row_match_hook) }
 .col_paint_ptr 0x610c53e0 : { *(.col_paint_ptr) }
 .col_icon_ptr 0x611b7bec : { *(.col_icon_ptr) }
 .view_upd_ptr 0x610c1630 : { *(.view_upd_ptr) }
 .pm_act_ptr 0x61234410 : { *(.pm_act_ptr) }
 .rev_act_ptr 0x61234370 : { *(.rev_act_ptr) }
 .col_icon2_ptr 0x611b7bf4 : { *(.col_icon2_ptr) }
 .mix_hook 0x603e8ff3 : { *(.mix_hook) }
 .sharp_d1 0x605122cc : { *(.sharp_d1) }
 .sharp_d2 0x605122e0 : { *(.sharp_d2) }
 .sharp_d3 0x605122f4 : { *(.sharp_d3) }
 .sharp_style_hook 0x60e4b030 : { *(.sharp_style_hook) }
 .sharp_label_hook 0x60e4b0a1 : { *(.sharp_label_hook) }
 .sharp_knob_hook 0x60e4aa91 : { *(.sharp_knob_hook) }
 .item_vivid_ptr 0x611b7a6c : { *(.item_vivid_ptr) }
 .item_cc_ptr 0x611b7aa4 : { *(.item_cc_ptr) }
 .item_mode_ptr 0x611b79f4 : { *(.item_mode_ptr) }
 .c3d_hook 0x60ccf4f7 : { *(.c3d_hook) }
 .item_tone_ptr 0x611b7a74 : { *(.item_tone_ptr) }
 .ext2d 0x605af7ec : { *(.ext2d) }
}
screen_forward = 0x60ed5c18;
stock_container = 0x60e3ca0a;
row_match_back = 0x60e377f2;    /* column builder: movhu d1,(94,a0), the remembered row */
row_match_skip = 0x60e377f5;
col_paint_stock = 0x60d47232;   /* the left column's paint method (vtable 0x610c5340 + 0xa0): a0 the column, a1 the context; calls */
col_icon_stock = 0x60e4a3e0;    /* Picture Mode column: item 5374's row (image from the record's +28) */
col_icon_set = 0x60e417b8;
col_icon_tone = 0x60e4a41a;     /* Picture Mode column: item 5375's row (the tone-shape icon) */      /* column: d0 = the row's image slot, a1 = descriptor, a0 = panel */
col_next = 0x60e4a517;
view_upd_stock = 0x60df1217;
matrix_build = 0x603e509a;      /* colour matrix S+80: build (a0 = S+80; called by the colour builder at 0x603e8ff3) */
mix_back = 0x603e8ff8;          /* colour builder after that call */
mat_mul = 0x603e4cad;           /* 3x3 s16: a0 = (a1 x d0) >> 8; call ...,[d2,d3,a2,a3],116 */
mat_rows = 0x603e4f0c;          /* 3x3: a0 = a1 with each row brought to 128; call ...,[d2,a2,a3],12 */    /* colour view: data-model handler (labels' images and visibility); calls */          /* column loop: the row is done */    /* column builder: the next row */
stock_value = 0x60e9c0a2;       /* colour editor vtable 0x61211c90 +96: the value dial (event 0x9032); entered by calls */
stock_cursor = 0x60e9c0d8;      /* colour editor vtable 0x61211c90 +100: the colour dial (event 0x9031); entered by calls */
label_resume = 0x60e4adf3;
row_table = 0x611b50f8;         /* 17 Picture Mode row records x 40 */
row_slider_widget = 0x60e49fdf; /* row-widget handler of the slider rows (table 0x611b7aa8) */
row_slider = 0x60e3cd53;
row_widget_back = 0x60e49f4d;   /* row-widget lookup after add -6,d1; mov table,a1 */
gs_back = 0x603e6a41;          /* gamma stage after the replaced cache test (gs_hook) */
gs_miss_back = 0x603e6aa3;     /* gamma stage: the cache-miss path */
setter_back = 0x603e6979;       /* R/G/B curve setter after its first 5 bytes (st_hook) */
tone_info_stock = 0x60e9e8ff;   /* tone editor (type 0x1531) INFO handler, entered by calls */
tone_view_stock = 0x60df862e;   /* the tone view's label update (a0 = view) */
st_tint = 0x6082976c;           /* wb.s .st_tint (fixed in wb.ld) */
knob_shading = 0x60e4aa19;      /* slider knob: Shading's case (effective 1016, -5..+5) */
knob_none = 0x60e4aa37;
cell_back = 0x60e4a37f;         /* panel row handler after mov 1016,d0; calls (a2) */
knob_store = 0x60e4aa35;        /* slider knob: store max d0 at (4,sp), min in a3 */
sharp_knob_back = 0x60e4aa99;  /* slider knob: after the 5-step x (mov (8,sp),a0 done; hsl.s sharp_knob) */
settings_obj = 0x608eedd3;      /* -> a0 = settings object (vtable +8: value getter) */
bw_style_back = 0x60e4b035;     /* slider style lookup after the replaced exthu / cmp 7 / beq (target +0x22) */
bw_label_back = 0x60e4b0a6;     /* slider value-label lookup after the replaced exthu / cmp 7 / beq (target +0x22) */        /* resolver: d0 = setting -> slider row (Sharpness / Contrast path) */
rfa_back = 0x60e49d87;          /* after the record loop at 0x60e49d6f */
rfb_back = 0x60e4a1ba;          /* after the record loop at 0x60e4a1a4 */          /* tone-curve modifier after the 5 hooked bytes (bw_hook) */
label_format = 0x611b5af0;
reset_resume = 0x60e9e0fa;
parent_resume = 0x60ea0185;
read_resume = 0x6091c674;
write_resume = 0x6091c6c4;
stock_display_next = 0x6092bbfc;
display_resume = 0x60a33eb3;
display_copy = 0x47001048;    /* the SRAM copy the display tail calls before display_hook (d0 18) */
pm_s5_back = 0x602e1203;      /* the custom-mode copy after the replaced call (pm_s5) */
builder_resume = 0x603e7eb5;
stock_get = 0x602d000d;
stock_ui_write = 0x60855cdc;
active_read = 0x602f50f8;
active_write = 0x602f5121;
color_builder = 0x603e7c3f;
stock_paint = 0x60d47237;
stock_font = 0x60d51f07;
stock_text = 0x60d4b7bc;
stock_font_release = 0x60d529eb;
direct_layout = 0x60f05251;
direct_ret = 0x60dad5fc;
child_get = 0x60dad302;
set_visible = 0x60f04d10;
label_index = 0x60f04d34; /* a0 label, d0 image index: show it; call ...,[d2,a2],12 */
label_img = 0x60f04d5e;   /* a0 label, d0 slot, d1 image id: set and repaint; call ...,[d2,a2],12 */
img_draw = 0x60d4e3c0;    /* d0 image id, d1 x, a1 y, a0 paint context, (4,sp) w, (8,sp) h; call ...,[d2,d3,a2,a3],32 (label paint 0x60d8e673) */
img_look = 0x60d52e84;    /* d0 image id -> a0 = its entry (the descriptor pointer; +2 width, +4 height); call ...,[],0 */
grey_map = 0x61137d18;    /* a paint context's +680 palette map while OM greys a label group (Mid off its page); 0x61137d54 lit */
refresh_get = 0x602d2fc2;
refresh_set = 0x602d2fdb;
raw_get = 0x602f4c5b;
refresh_default = 0x602e06ca;
creset_resume = 0x602db536;
/* Completed initialization, not the asynchronous load-submission word at +4. */
loaded_bits = 0xa26e2694;
prop_byte = 0x602bbed5;
wc_set = 0x602f5173;
wc_get = 0x602f514d;
/* Heap state block (hsl.s .ext2). The handle is the padding halfword after the
 * HLS event manager's task id (object 0x6218c250, id at +0xac, next field +0xb0). */
st_handle = 0x6218c2fe;
st_handle_u = 0xa218c2fe;   /* the same halfword in RAM, past any CPU's cache */
hls_tid = 0x6218c2fc;
ST_POOL = 0xa1e27d80;      /* class-1 heap pool 0xa1e27d80..0xa1e32ac0 (free wrapper 0x6002384a; see research/OM5II-HEAP-ALLOCATOR-2026-11-18.md on codex/space-map-tooling) */
ST_HANDLE_MAX = 42241;     /* last class-1 block: 20 strides of 2112 bytes + 1 */
trig = 0x602f0cc2;
trig_resume = 0x602f0b9a;
get_tid = 0x600317b4;
malloc = 0x60023818;
pm_refresh = 0x602e082f;   /* d0 context; call ...,[d2],88 (wb.s uses the same) */
/* films.s */
str_lang = 0x60d52eec;
str_back = 0x60d52edb;
fopen = 0x606aa3bd;        /* a0 path, a1 mode -> a0 handle or 0; call ...,[],4 */
fclose = 0x606aa3c6;       /* a0 handle; call ...,[d2,a2,a3],16 */
fread = 0x606aa54e;        /* a0 buffer, d0 item size, d1 count, a1 handle -> d0 items; call ...,[d2,d3,a2,a3],24 */
MS_A = 0x61e43b88;         /* medium status words: 0xf000 = MOUNT OK */
MS_B = 0x61e43b90;
MS_C = 0x61e43b98;
act_pm_stock = 0x60ed5c18;  /* state 0x418 Picture Mode: OM's action (calls; d0 event, a0 machine) -> next state */
act_rev_stock = 0x60ed2557; /* state 0x408 the WB grid editor: OM's action */
scr_obj = 0x61e588f4;      /* the direct-setting screen object; +4 = its panel updater (vtable entry 0) */
ui_timer = 0x60f10fd2;     /* restart GUI timer d0 for d1 ms (cancel 0x60d534c8, start 0x60d53421); call ...,[d2,d3],12 */
desc_find = 0x602e1edb;    /* setting id d0 -> a0 descriptor or 0 (RAM hash 0x620dc288); call ...,[],0 */
desc_buckets = 0x620dc288; /* 128 bucket heads, RAM (.bss) */
cp_nd_desc = 0x604f24f0;   /* data edit cp_nd_descriptors: 2217, 2218, 912..914, 907, 911, 915 */
pen_color = 0x60d51e2c;   /* a0 dc, d0 colour; call ...,[d2,d3,a2,a3],16 */
pen_size = 0x60d51eed;    /* a0 dc, d0 width, d1 height; call ...,[d2,d3],8 */
move_to = 0x60d519e7;     /* a0 dc, d0 x, d1 y; call ...,[],4 */
line_to = 0x60d51774;     /* a0 dc, d0 x, d1 y; call ...,[d2,d3,a2,a3],32 */
cp_ticked = 0x60d223d5;   /* d0 = CP item k (table 0x60f7f57c) -> d0 1 if ticked; call ...,[],4 */
ui_invalidate = 0x60d49294; /* a0 widget, d0 1, a1 rect or 0 (whole widget); call ...,[],4 */
/* boot.s: FastEndCb hook and the kernel calls of a task (addresses as OMKit's loader uses them) */
fastend_resume = 0x601b1367; /* FastEndCb after its first two instructions (movm [a2],(sp); add -4,sp) */
acre_task = 0x60051d5c;    /* acre_Task: d0 2, d1 0, a0 name, a1 entry, (4,sp) prio, (8,sp) stack, (12,sp) 0; call ...,[d2,d3,a2,a3],56 */
dly_tsk = 0x60051a2b;      /* sleep d0 ms; call ...,[d2],8 */
ext_tsk = 0x6003167e;      /* end the calling task; call ...,[a2],8 */
key_up = 0x60130fb8;       /* d0 key code (4 = OK) -> 0 while held; call ...,[d2,d3,a2,a3],24 */
stock_default = 0x608ef2b4; /* settings object vtable +152 (table 0x60bb6ad0): d0 id, a1 out -> d0 0; entered by calls */
/* gpu.s: GPU probe g1 (research/OM5II-GPU-PROBE-G1-2026-11-29.md; OMKit's sites, src/platform/om5m2/fw1100/fw.ld) */
item_vivid_fw = 0x60e4ac9b;    /* item 5374's handler, as its dispatcher stub 0x60e49e31 calls it */
item_back = 0x60e49e4a;        /* the item dispatcher after the handlers */
item_tone_fw = 0x60e4b018;     /* item 5375's handler, as its dispatcher stub 0x60e49e43 calls it */
item_cc_stub = 0x60e49e1f;     /* item 5029's dispatcher stub (Color Creator) */
item_mode_fw = 0x60e4a60d;     /* item 111's (the mode row's) handler, as its dispatcher stub 0x60e49e05 calls it */
c3d_back = 0x60ccf4fe;         /* the Color Creator renderer past mov a0,a2; mov 0x60f580a8,a1 */
gpu_sh_u = 0xa3710040;         /* the shared block, uncached view only (free DRAM gap past CB_BUF + CB_MAX) */
gpu_work_u = 0xa3710100;       /* the renderer's path data */
gpu_diag_u = 0xa37100c0;       /* gpu_init's diagnostic record (tag, step), past the shared block's 32 words */
/* cardblock/gpu.s: the firmware's OpenVG 1.1 / EGL, the entries past their movm / add (OMKit's fw.ld) */
vg_create_path = 0x613dab09;
vg_clear_path = 0x613dab37;
vg_append = 0x613dabd5;
vg_draw_path = 0x613dacf8;
vg_destroy_path = 0x613dab53;
vg_create_paint = 0x613dad41;
vg_set_color = 0x613dadc0;
vg_set_paint = 0x613dad89;
vg_destroy_paint = 0x613dad5a;
vg_seti = 0x613da315;
vg_setfv = 0x613da331;
vg_setf = 0x613da2f9;
vg_load_identity = 0x613da235;
vg_clear = 0x613daad8;
c3d_swap = 0x60ccf0f8; /* the C3D renderers' eglSwapBuffers(display, surface) */
ASSERT(SIZEOF(.c3d_hook) == 5, "c3d_hook writes its jmp only (7 bytes displaced; c3d_back = site + 7)")
ASSERT(ADDR(.ext2d) + SIZEOF(.ext2d) <= 0x605af800, ".ext2d leaves section 2")
ASSERT(ADDR(.ext7) + SIZEOF(.ext7) <= 0x612a5000, ".ext7 leaves section 7")
ASSERT(SIZEOF(.cp_any_hook) == 7, "cp_any_hook replaces 7 bytes")
ASSERT(SIZEOF(.bg_site) == 5, "bg_site replaces 5 bytes")
ASSERT(ADDR(.ext5) + SIZEOF(.ext5) <= 0x60846000, ".ext5 leaves section 5")
ASSERT(ADDR(.ext10) + SIZEOF(.ext10) <= 0x6169d000, ".ext10 leaves section 10")
ASSERT(ADDR(.ext3) + SIZEOF(.ext3) <= 0x60622000, ".ext3 leaves section 3")
ASSERT(ADDR(.ext9) + SIZEOF(.ext9) <= 0x615ee800, ".ext9 leaves section 9")
ASSERT(ADDR(.ext2b) + SIZEOF(.ext2b) <= 0x604ef520, ".ext2b leaves the old 111 record table (color_profiles.py OLD_REC)")
ASSERT(ADDR(.ext2c) + SIZEOF(.ext2c) <= 0x604ef120, ".ext2c runs into .ext2b")
ASSERT(st_ptr == 0x605af4b0, "wb.ld binds st_ptr")
ASSERT(ADDR(.ext2) + SIZEOF(.ext2) <= 0x605af780, ".ext2 runs into the WB gate")
ASSERT(ADDR(.ext8) + SIZEOF(.ext8) <= 0x613f2f20, ".ext8 runs into the WB profile helper")
