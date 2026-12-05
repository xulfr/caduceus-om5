#ifndef SHELF_DISPLAY_H
#define SHELF_DISPLAY_H
#include "editor.h"
#include <stdint.h>
/* Storage is supplied by the publisher. A failed frame has no publishable bytes. */
struct display_list {
    uint8_t *data;
    unsigned capacity, used, records;
    int failed;
    unsigned width, height;
};
void display_begin_full(struct display_list *, uint8_t *, unsigned);
void display_begin(struct display_list *, uint8_t *, unsigned);
unsigned display_finish(struct display_list *);
void display_path(void *, const unsigned char *, const short *, unsigned, unsigned, unsigned, unsigned);
void display_label(void *, int, int, int, unsigned, const char *);
void display_type(struct display_list *, int x, int baseline, int cap, int width,
                  int centred, unsigned rgba, const char *);
#endif
