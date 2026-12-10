#ifndef CADUCEUS_EDITOR_H
#define CADUCEUS_EDITOR_H
/* Logical 256 x 256 editor. Path coordinates are quarter pixels, y up.
 * Each op is 0 close, 2 move or 4 line. Move/line consume one x,y pair.
 * Stroke widths are quarter pixels, zero indicates a nonzero-winding fill.
 * Text coordinates are logical pixels, y down, with a baseline and cap height.
 * Both callbacks consume their buffers synchronously. Ink is RGBA8888. */
struct editor_canvas {
    void *ctx;
    void (*path)(void *ctx,const unsigned char *segments,const short *xy,unsigned nseg,
                 unsigned npoints,unsigned rgba,unsigned quarter_width);
    void (*text)(void *,int,int,int,unsigned int,const char *);
};
enum editor_kind { EDIT_WHEEL, EDIT_CURVE, EDIT_MIX, EDIT_SPLIT, EDIT_WB,
                   EDIT_SHADING, EDIT_SHARPNESS, EDIT_CONTRAST };
enum tint_axis { EDIT_SHADOWS, EDIT_HIGHLIGHTS, EDIT_BALANCE, EDIT_MIDTONES };
struct editor_scene {
    enum editor_kind kind;
    unsigned char selected; /* wheel 0..11 or 255 all; curve 0 luma, 1..3 RGB; mix 0..2 */
    unsigned char axis; /* wheel 0 saturation, 1 hue, 2 lightness; split: enum tint_axis */
    signed char wheel[12], mix_hue[3], mix_strength[3];
    unsigned char curve[49]; /* sampled heights 0..192 from the adapter */
    unsigned char tint_hue[2], tint_strength[2]; /* shadows (EDIT_MIDTONES: midtones), highlights */
    signed char balance, ab, gm, value, reset;
};
void editor_draw(const struct editor_canvas *, const struct editor_scene *);
#endif
