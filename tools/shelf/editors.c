/* Display adapter for the editor proof sheet. The graph and every character
 * run the card renderer. Only its OpenVG path submission goes to Canvas. */
#define UNCACHED 0u
#include "../../firmware/om5ii/cardblock/c/gpu_wheel.c"

__attribute__((import_module("env"),import_name("path")))
void preview_path(const u8 *segments, const s16 *points, int count, u32 rgba, u32 width);

static const u8 *segments;
static const s16 *points;
static u32 count, colour, width;
void cb_vg_clear_path(u32 path, u32 caps) { (void)path; (void)caps; }
void cb_vg_append(u32 path, u32 n, const u8 *seg, const void *xy)
{
    (void)path;
    count = n;
    segments = seg;
    points = xy;
}
void cb_vg_set_color(u32 paint_id, u32 rgba) { (void)paint_id; colour = rgba; }
void cb_vg_setf(u32 type, u32 value) { (void)type; width = value; }
void cb_vg_draw_path(u32 path, u32 mode)
{
    (void)path;
    preview_path(segments, points, count, colour, mode == VG_FILL_PATH ? 0 : width);
}

/* Return the exact logical input layout used by editor(): 3 packed words,
 * then the 13 words of curve samples. */
static u32 scene[16];
u32 *editor_data(void) { return scene; }
void editor_preview(int mode, u32 cur)
{
    u8 ops[MAX_SEG];
    s16 xy[2*MAX_PTS];
    pen p = {.seg = ops, .xy = xy, .start = 1, .cx = 128*Q, .cy = 128*Q};
    for (u32 i = 0; i < SIN_N; i++)
        p.sin[i] = sin_q[i];
    editor(&p, mode, scene, cur, scene+3);
}
