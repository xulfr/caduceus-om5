/* The word "Lock" by a locked subject's frame, as the OM-3 has it: straight into the AF frames' own surface, a byte a pixel.
 * Plain C, host-tested. The includer has omk_types.h */
#ifndef LABEL_H
#define LABEL_H

#define LABEL_W 29                          /* with its black edge of a pixel */
#define LABEL_H_ 11
#define LABEL_BLACK 1u

/* Whether the word has a pixel here, x, y from its corner within the edge */
static inline int label_ink(int x, int y)
{
    static const char *const rows[LABEL_H_ - 2] = {
        "##...................##....",
        "##...................##....",
        "##...................##....",
        "##......####...####..##..##",
        "##.....##..##.##..##.##.##.",
        "##.....##..##.##.....####..",
        "##.....##..##.##.....####..",
        "######.##..##.##..##.##.##.",
        "######..####...####..##..##"};

    return x >= 0 && x < LABEL_W - 2 && y >= 0 && y < LABEL_H_ - 2 && rows[y][x] == '#';
}

/* Above the frame at x, y of a surface w x h, or in it where there is no room above. edge: LABEL_BLACK, or 0 with colour 0 to
 * take it away again */
static inline void label_draw(u8 *surface, int stride, int w, int h, int x, int y, u8 colour, u8 edge)
{
    int i, k, dx, dy, near;

    if (w < LABEL_W || h < LABEL_H_ || w > stride)
        return;
    y = y >= LABEL_H_ + 1 ? y - LABEL_H_ - 1 : y + 3;
    x = x < 0 ? 0 : x > w - LABEL_W ? w - LABEL_W : x;
    y = y < 0 ? 0 : y > h - LABEL_H_ ? h - LABEL_H_ : y;
    for (k = 0; k < LABEL_H_; k++)
        for (i = 0; i < LABEL_W; i++) {
            if (label_ink(i - 1, k - 1)) {
                surface[(y + k) * stride + x + i] = colour;
                continue;
            }
            near = 0;
            for (dy = -1; dy <= 1; dy++)
                for (dx = -1; dx <= 1; dx++)
                    near |= label_ink(i - 1 + dx, k - 1 + dy);
            if (near)
                surface[(y + k) * stride + x + i] = edge;
        }
}

#endif
