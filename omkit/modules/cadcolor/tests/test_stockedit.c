/* stockedit.c: the stock picture modes' own settings (OMKit picture-modes.md 4.5) */
#include <stdio.h>
#include <string.h>
#include "../stockedit.c"

static int failed;
#define CHECK(x) do{if(!(x)){printf("%s:%d: %s\n",__FILE__,__LINE__,#x);failed=1;}}while(0)

int main(void)
{
    struct se_ctl c[SE_MAX];
    char b[8];
    int n;

    /* i-Enhance: its effect, then Contrast, Sharpness, Saturation, Gradation */
    n = se_controls(7, c);
    CHECK(n == 5 && c[0].cell == 298 && c[0].kind == SE_ENHANCE && c[1].cell == 295 && c[4].cell == 310);
    CHECK(!strcmp(se_name(&c[0]), "Effect") && !strcmp(se_text(&c[0], -1, b), "Low") && se_count(&c[0]) == 3);
    CHECK(se_step(&c[0], 0, 5) == 1 && se_step(&c[0], 0, -5) == -1);
    /* the colour modes */
    CHECK(se_controls(0, c) == 4 && c[0].cell == 117 && c[1].cell == 118 && c[2].cell == 119 && c[3].cell == 311);
    CHECK(se_controls(1, c) == 4 && c[0].cell == 120 && c[3].cell == 312);
    CHECK(se_controls(2, c) == 4 && c[0].cell == 123 && c[3].cell == 313);
    CHECK(se_controls(5, c) == 4 && c[0].cell == 181 && c[2].cell == 183 && c[3].cell == 314);
    CHECK(!strcmp(se_name(&c[0]), "Contrast") && !strcmp(se_name(&c[1]), "Sharpness") && !strcmp(se_name(&c[2]), "Saturation"));
    CHECK(!strcmp(se_text(&c[0], -2, b), "-2") && !strcmp(se_text(&c[0], 0, b), "0") && !strcmp(se_text(&c[0], 1, b), "+1"));
    CHECK(se_step(&c[0], 2, 1) == 2 && se_step(&c[0], -1, -3) == -2 && se_place(&c[0], 0) == 2);
    /* Gradation as the camera lists it: Auto, Normal, High Key, Low Key; default Normal */
    CHECK(se_count(&c[3]) == 4 && se_default(&c[3]) == 1 && se_place(&c[3], 3) == 0 && se_place(&c[3], 0) == 3);
    CHECK(se_step(&c[3], 1, -1) == 3 && se_step(&c[3], 1, 1) == 2 && se_step(&c[3], 2, 1) == 0 && se_step(&c[3], 0, 1) == 0);
    CHECK(!strcmp(se_text(&c[3], 0, b), "Low Key") && !strcmp(se_text(&c[3], 3, b), "Auto") && !se_valid(&c[3], 4));
    /* Monotone: filter, toning, Contrast, Sharpness, Gradation */
    n = se_controls(3, c);
    CHECK(n == 5 && c[0].cell == 128 && c[1].cell == 129 && c[2].cell == 126 && c[3].cell == 127 && c[4].cell == 315);
    CHECK(!strcmp(se_text(&c[0], 3, b), "Red") && !strcmp(se_text(&c[1], 1, b), "Sepia") && se_step(&c[1], 4, 1) == 4);
    /* ART filters: the effect, the codes the filter offers in the camera's order (White Edge before Frame) */
    n = se_controls(33, c);                 /* Grainy Film I: 0, 2, 4, 3; filter and toning */
    CHECK(n == 3 && c[0].cell == 370 && c[0].kind == SE_EFFECT && c[1].cell == 460 && c[2].cell == 462);
    CHECK(se_count(&c[0]) == 4 && se_step(&c[0], 0, 1) == 2 && se_step(&c[0], 2, 1) == 4 && se_step(&c[0], 4, 1) == 3);
    CHECK(se_step(&c[0], 3, 1) == 3 && !se_valid(&c[0], 1) && !strcmp(se_text(&c[0], 4, b), "White Edge"));
    CHECK(se_controls(9, c) == 1 && c[0].cell == 373 && se_count(&c[0]) == 3 && se_step(&c[0], 0, 1) == 4);   /* Soft Focus */
    CHECK(se_controls(43, c) == 3 && c[0].cell == 875 && c[1].cell == 883 && c[2].cell == 885);   /* Dramatic Tone II */
    CHECK(se_controls(42, c) == 1 && c[0].cell == 372);
    CHECK(se_controls(50, c) == 1 && c[0].cell == 879 && se_count(&c[0]) == 10);   /* Vintage III */
    CHECK(se_controls(63, c) == 1 && c[0].cell == 1475 && !strcmp(se_text(&c[0], 5, b), "Star Light"));
    CHECK(se_controls(37, c) == 1 && c[0].cell == 872 && se_count(&c[0]) == 2 && se_step(&c[0], 0, 1) == 3);   /* Pin Hole III: Frame */
    /* no settings of their own here */
    CHECK(!se_controls(6, c) && !se_controls(20, c) && !se_controls(21, c) && !se_controls(28, c) && !se_controls(54, c));
    if (!failed)
        printf("ok\n");
    return failed;
}
